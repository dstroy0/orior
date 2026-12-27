// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-027
/**
 * @file exact_zeta_lobes.c
 * @brief The two device stages of exact_zeta_lobes.cu over one cell: the curves of R, and the logarithm of the phase.
 *
 * @note The curve stage gives the curves that the remainder R of Riemann-Siegel holds at every point. The log stage
 *       gives the logarithm by which the phase of the main sum turns. Each point is one lane. The host checks each
 *       stage against the device word for word, and each output against the exact value that it stands for.
 * @note Run build_exact_zeta.sh lobes [binary], beside this file. Without a binary, it builds one through
 *       examples/0_experimental/exact_zeta_lobes.sh.
 * @note This reads no corpus. It sits in 0_experimental, and is an entry in the workbook of analytic number theory,
 *       on its rail. It claims nothing about the Riemann hypothesis.
 * @note The cell: lane l is at x = nu + l / 2^b over a cell of 2^b + 1 points. Here X = nu 2^b + l, and
 *       z = 1 - 2 p = Zt / 2^b with Zt = 2^b - 2 l. The sign is s = (-1)^(nu - 1).
 * @note The curve stage: C_n(z) is the sum over j of g_(n,j) z^j. Each g is a Taylor coefficient of C_n, an integer
 *       at the binary scale 2^E. The rule of Horner reads it as H_n = sum over j of g_(n,j) Zt^j 2^(b (J_n - 1 - j)).
 * @note The part of curve n in R x^(1/2) is s C_n(z) x^(-n). Over the common denominator X^K it is the integer
 *       T_n = s H_n 2^(b n) X^(K - n), each output at its own binary exponent.
 * @note The coefficients come from the generator of Gabcke in zeta_riemann_siegel.c, trimmed where they fall below
 *       the scale. The check holds the C_n(z) of each lane, read back from the device, against the exact rational of
 *       rs_c_at.
 * @note The log stage: A = ln(X / (nu 2^b)) = 2 artanh(l / D), D = 2 nu 2^b + l, one series a lane. Let
 *       c_k = Lambda / (2k + 1), with Lambda the least common multiple of the odd numbers below 2L.
 * @note The first L terms sum to 2 l S / (Lambda D^(2L - 1)), with S = sum over k < L of c_k l^(2k) D^(2(L - 1 - k)).
 *       The stage outputs the four integers l S, D^(2L - 1), l^(2L + 1) and D^2 - l^2.
 * @note A lies at or above 2 l S / (Lambda D^(2L - 1)), and below that plus the tail
 *       2 l^(2L + 1) / ((2L + 1) D^(2L - 1) (D^2 - l^2)). The check holds the bracket of each lane against the exact
 *       2 artanh(l / D).
 */
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "zeta_riemann_siegel.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/** @brief The cell, its bits, and its points. */
#define NU 2
#define B 9
#define LANES ((1 << B) + 1)

/** @brief The lanes that the host checks against the device. */
#define CHECKED 64

/** @brief The last curve. */
#define CURVES 3

/** @brief The binary scale of the coefficients. */
#define SCALE_BITS 256

/** @brief The terms of the logarithm. */
#define LOG_TERMS 48

/** @brief The most Taylor coefficients of a curve. */
#define TERMS_MAX 160

/** @brief The places of the coefficients, of the check of the curves, and of the check of the logarithm. */
#define GAMMA_DIGITS 100
#define CURVE_DIGITS 50
#define LOG_DIGITS 200

/** @brief The device program, and its two sources. */
#define LOBES_BUILD "examples/0_experimental/exact_zeta_lobes.sh"
#define LOBES_SOURCE "examples/0_experimental/exact_zeta_lobes.cu"

/**
 * @brief The text of a truth value, as Python prints it.
 *
 * @param[in] value The value.
 * @return          "True" or "False".
 */
static const char *truth(int value)
{
    return value ? "True" : "False";
}

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *lobes_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/**
 * @brief The quotient of two integers, rounded toward zero.
 *
 * @param[in]  a      The dividend [BORROWS].
 * @param[in]  b      The divisor [BORROWS].
 * @param[out] result The quotient [BORROWS].
 */
static void toward_zero(const OriorExactInteger *a, const OriorExactInteger *b, OriorExactInteger *result)
{
    OriorExactInteger top;
    OriorExactInteger under;
    z_abs(a, &top);
    z_abs(b, &under);
    z_floor_div(&top, &under, result);
    if ((a->sign >= 0) != (b->sign > 0))
    {
        z_neg(result, result);
    }
}

/**
 * @brief The Taylor coefficients of C_0 through C_K, each at the binary scale 2^E, trimmed past the last that the
 *        scale still resolves.
 *
 * @param[out] gammas The coefficients of each curve [BORROWS]. The caller frees each.
 */
static void curve_coefficients(ZetaRow gammas[CURVES + 1])
{
    // The curve and the raw coefficients last for this call alone: the temporary tier
    ZetaCurve curve;
    rs_curve_begin(&curve, GAMMA_DIGITS, CURVES, TERMS_MAX, PLATFORM_TIER_TEMPORARY);
    OriorExactInteger decimal;
    z_ten_to(GAMMA_DIGITS, &decimal);
    OriorExactInteger power;
    z_two_to(SCALE_BITS, &power);
    for (embed_i64 n = 0; n <= CURVES; n += 1)
    {
        ZetaRow raw;
        rs_curve_gamma(&curve, n, TERMS_MAX, &raw, PLATFORM_TIER_TEMPORARY);
        embed_word last = 0u;
        OriorExactInteger *const binary = (OriorExactInteger *)lobes_memory(platform_cell_taken(
            raw.count * EMBED_SIZEOF(*binary), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word j = 0u; j < raw.count; j += 1u)
        {
            OriorExactInteger shifted;
            z_mul(&raw.values[j], &power, &shifted);
            toward_zero(&shifted, &decimal, &binary[j]);
            last = (binary[j].sign != 0) ? j : last;
        }
        // The coefficients last past this call until main gives them back. No call below main holds that life: the
        // persistent tier
        row_taken(&gammas[n], last + 1u, PLATFORM_TIER_PERSISTENT);
        for (embed_word j = 0u; j <= last; j += 1u)
        {
            row_push(&gammas[n], &binary[j]);
        }
        platform_cell_released(binary, platform_place_g_program_owner);
        row_free(&raw);
    }
    rs_curve_free(&curve);
}

/**
 * @brief Lambda, the least common multiple of the odd numbers below 2L, and c_k = Lambda / (2k + 1) for k < L.
 *
 * @param[out] lambda The multiple [BORROWS].
 * @param[out] cs     The constants [BORROWS].
 */
static void log_constants(OriorExactInteger *lambda, OriorExactInteger cs[LOG_TERMS])
{
    z_set(lambda, 1);
    for (embed_i64 odd = 1; odd < (2 * LOG_TERMS); odd += 2)
    {
        // The multiple times the odd number over their divisor.
        OriorExactInteger value;
        z_set(&value, odd);
        OriorExactInteger divisor;
        z_gcd(lambda, &value, &divisor);
        z_mul(lambda, &value, lambda);
        z_div_exact(lambda, &divisor, lambda);
    }
    for (embed_i64 k = 0; k < LOG_TERMS; k += 1)
    {
        OriorExactInteger odd;
        z_set(&odd, (2 * k) + 1);
        z_floor_div(lambda, &odd, &cs[k]);
    }
}

/**
 * @brief Writes an integer as the device reads it: a count of limbs, the limbs of the magnitude, and the sign.
 *
 * @param[in] handle The file [BORROWS].
 * @param[in] value  The integer [BORROWS].
 * @note Zero writes no limbs.
 */
static void put_mantissa(PlatformFile *handle, const OriorExactInteger *value)
{
    const embed_i64 count = (z_bit_length(value) + 31) / 32;
    platform_file_write_items(&count, EMBED_SIZEOF(embed_i64), 1u, handle);
    if (count > 0)
    {
        // The limb count is within the width.
        platform_file_write_items(value->limb, EMBED_SIZEOF(embed_u32), (embed_word)count, handle);
    }
    const embed_i64 sign = value->sign;
    platform_file_write_items(&sign, EMBED_SIZEOF(embed_i64), 1u, handle);
}

// the newest device program in the folders of the build, of the names that a search seeks
typedef struct
{
    char *binary;              // The path of the newest program so far, 512 bytes [BORROWS].
    unsigned long long newest; // The time of its last write, in microseconds of the calendar.
    const char *tail;          // The end of the name of each folder that holds a program [BORROWS].
    const char *const *names;  // The two names of the program [BORROWS].
} BinarySearch;

// One entry of the folder of the build heard. In a folder whose name ends in the tail, a program of either name can
// be newer than the newest so far. That program becomes the newest
static void binary_heard(void *context, const char *name, int folder)
{
    BinarySearch *const search = (BinarySearch *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word tail_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = search->tail, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (!folder || (length < tail_length) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name + length - tail_length, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = search->tail, .ci = EMBED_FALSE))
    {
        return;
    }
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        char path[512];
        VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&path_line, "build/");
        mmgr_line_put_max(&path_line, name, 200u);
        mmgr_line_put(&path_line, "/");
        mmgr_line_put(&path_line, search->names[which]);
        (void)mmgr_line_finish(&path_line);
        unsigned long long stamp = 0ULL;
        if (platform_file_modified(path, &stamp) && (stamp > search->newest))
        {
            search->newest = stamp;
            VerbaLinea binary_line = mmgr_line_over(search->binary, 512u);
            mmgr_line_put(&binary_line, path);
            (void)mmgr_line_finish(&binary_line);
        }
    }
}

/**
 * @brief The path of the newest device program newer than its sources, else the one that exact_zeta_lobes.sh builds.
 *
 * @param[out] binary The path [BORROWS]. 512 bytes.
 */
static void lobes_build(char binary[512])
{
    unsigned long long newest_source = 0ULL;
    unsigned long long stamp = 0ULL;
    if (platform_file_modified(LOBES_BUILD, &stamp))
    {
        newest_source = stamp;
    }
    if (platform_file_modified(LOBES_SOURCE, &stamp) && (stamp > newest_source))
    {
        newest_source = stamp;
    }
    binary[0] = '\0';
    static const char *const names[2] = {"exact_zeta_lobes.exe", "exact_zeta_lobes"};
    BinarySearch search = {binary, 0ULL, "_exact_zeta_lobes", names};
    (void)platform_folder_listed("build", binary_heard, &search);
    const unsigned long long newest = search.newest;
    if ((binary[0] != '\0') && (newest > newest_source))
    {
        return;
    }
    binary[0] = '\0';
    // the build writes its output to a log, and the last line of it names the program
    const char *const build[3] = {"bash", LOBES_BUILD, EMBED_NULL};
    const long built = platform_program_run_in(build, EMBED_NULL, "build/exact_zeta_lobes_build.txt",
                                               "build/exact_zeta_lobes_build_errors.txt", 0);
    PlatformFile *const made = platform_file_open("build/exact_zeta_lobes_build.txt", "r");
    if (made == EMBED_NULL)
    {
        zeta_stop("cannot run the build of the device program");
    }
    char line[512];
    while (platform_file_text_read(line, EMBED_SIZEOF(line), made) != EMBED_NULL)
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        if (line[0] != '\0')
        {
            VerbaLinea buffer_line = mmgr_line_over(binary, 512u);
            mmgr_line_put(&buffer_line, line);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    if ((platform_file_close(made) != 0) || (built != 0) || (binary[0] == '\0'))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the build failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_process_ended(1);
    }
}

/** @brief One output of a stage: its name, offset and bits. */
typedef struct
{
    char name[32];    /**< The field. */
    embed_i64 offset; /**< Its offset in the word. */
    embed_i64 bits;   /**< Its bits. */
} StageOutput;

/** @brief One stage of the device: its outputs, a word a lane, and the check of the host. */
typedef struct
{
    StageOutput outputs[16]; /**< The outputs. */
    embed_word output_count; /**< How many. */
    OriorExactInteger *rows; /**< The word of each lane [OWNS]. */
    int host;                /**< 1 where the host equals the device. */
} Stage;

/**
 * @brief Reads the stages of the output of the device.
 *
 * @param[in]  path   The output [BORROWS].
 * @param[out] curves The curve stage [BORROWS].
 * @param[out] logs   The log stage [BORROWS].
 */
static void parse(const char *path, Stage *curves, Stage *logs)
{
    PlatformFile *const handle = platform_file_open(path, "r");
    if (handle == EMBED_NULL)
    {
        zeta_stop("the device wrote no output");
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = curves, .bytes = EMBED_SIZEOF(*curves), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = logs, .bytes = EMBED_SIZEOF(*logs), .val = 0);
    static char line[1 << 20];
    while (platform_file_text_read(line, EMBED_SIZEOF(line), handle) != EMBED_NULL)
    {
        char name[64] = {0};
        long long out_limbs = 0;
        PlatformFields scanned;
        if (!(platform_fields_text(&scanned, line) && platform_field_text(&scanned, "stage ") &&
              platform_field_word(&scanned, name, 64u) && platform_field_word(&scanned, EMBED_NULL, 0u) &&
              platform_field_i64(&scanned, &out_limbs)))
        {
            continue;
        }
        Stage *const stage = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "curves", .ci = EMBED_FALSE))
                                 ? curves
                                 : logs;
        // The rows last past this call until program_main gives them back. No call below the caller holds that life:
        // the persistent tier
        stage->rows = (OriorExactInteger *)lobes_memory(platform_cell_cleared(
            LANES, EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
        while (platform_file_text_read(line, EMBED_SIZEOF(line), handle) != EMBED_NULL)
        {
            char field[32] = {0};
            long long offset = 0;
            long long bits = 0;
            if (!(platform_fields_text(&scanned, line) && platform_field_text(&scanned, "output ") &&
                  platform_field_word(&scanned, field, 32u) && platform_field_i64(&scanned, &offset) &&
                  platform_field_i64(&scanned, &bits)))
            {
                break;
            }
            if (stage->output_count < 16u)
            {
                StageOutput *const output = &stage->outputs[stage->output_count];
                {
                    VerbaLinea buffer_line = mmgr_line_over(output->name, EMBED_SIZEOF(output->name));
                    mmgr_line_put(&buffer_line, field);
                    (void)mmgr_line_finish(&buffer_line);
                }
                output->offset = offset;
                output->bits = bits;
                stage->output_count += 1u;
            }
        }
        for (int lane_index = 0; lane_index < LANES; lane_index += 1)
        {
            if ((lane_index > 0) && (platform_file_text_read(line, EMBED_SIZEOF(line), handle) == EMBED_NULL))
            {
                zeta_stop("the device output is short");
            }
            OriorExactInteger *const word = &stage->rows[lane_index];
            orior_exact_zero(word);
            char *cursor = line;
            for (long long limb = 0; (limb < out_limbs) && (limb < (long long)ORIOR_EXACT_LIMBS); limb += 1)
            {
                word->limb[limb] = (embed_u32)(unsigned long)EMBED_CALL(
                    cellul.to_ulong_in, TransfiguroCfg, .src = cursor, .end = (const char **)(&cursor), .base = 16);
                if (word->limb[limb] != 0u)
                {
                    word->sign = 1;
                }
            }
        }
        if (platform_file_text_read(line, EMBED_SIZEOF(line), handle) != EMBED_NULL)
        {
            int host = 0;
            if (platform_fields_text(&scanned, line) && platform_field_text(&scanned, "host ") &&
                platform_field_i32(&scanned, &host))
            {
                stage->host = host;
            }
        }
    }
    platform_file_close(handle);
}

/**
 * @brief The signed field of a word.
 *
 * @param[in]  stage  The stage [BORROWS].
 * @param[in]  lane   The lane.
 * @param[in]  name   The name of the field [BORROWS].
 * @param[out] result The value [BORROWS].
 */
static void lane_field(const Stage *stage, int lane_index, const char *name, OriorExactInteger *result)
{
    for (embed_word at = 0u; at < stage->output_count; at += 1u)
    {
        const StageOutput *const output = &stage->outputs[at];
        if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = output->name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = name, .ci = EMBED_FALSE))
        {
            continue;
        }
        OriorExactInteger power;
        z_two_to(output->offset, &power);
        OriorExactInteger shifted;
        z_floor_div(&stage->rows[lane_index], &power, &shifted);
        OriorExactInteger modulus;
        z_two_to(output->bits, &modulus);
        z_mod(&shifted, &modulus, result);
        OriorExactInteger high;
        z_two_to(output->bits - 1, &high);
        if (z_cmp(result, &high) >= 0)
        {
            z_sub(result, &modulus, result);
        }
        return;
    }
    zeta_stop("the stage has no such field");
}

/**
 * @brief Whether a lane is among the samples: every eighth lane, and the last.
 *
 * @param[in] lane The lane.
 * @return         1 where it is.
 */
static int sampled(int lane_index)
{
    return ((lane_index % 8) == 0) || (lane_index == (LANES - 1));
}

/**
 * @brief The largest gap between the C_n of each sampled lane, read back from the device, and the exact rational.
 *
 * @param[in] stage  The curve stage [BORROWS].
 * @param[in] gammas The coefficients [BORROWS].
 * @return           The gap.
 * @note Its floor across the cell is the truncation of the device at 160 terms, widest where z reaches the ends of
 *       the cell.
 */
static ZetaRational check_curves(const Stage *stage, const ZetaRow gammas[CURVES + 1])
{
    const int sign = ((((NU - 1) % 2) + 2) % 2 == 0) ? 1 : -1;
    ZetaRational worst;
    rational_small(0, 1, &worst);
    OriorExactInteger den;
    z_set(&den, 1 << B);
    for (int lane_index = 0; lane_index < LANES; lane_index += 1)
    {
        if (!sampled(lane_index))
        {
            continue;
        }
        const embed_i64 big_x = ((embed_i64)NU << B) + lane_index;
        OriorExactInteger z_num;
        z_set(&z_num, (1 << B) - (2 * lane_index));
        for (embed_i64 n = 0; n <= CURVES; n += 1)
        {
            char name[16];
            {
                VerbaLinea buffer_line = mmgr_line_over(name, EMBED_SIZEOF(name));
                mmgr_line_put(&buffer_line, "curve");
                mmgr_line_decimal_signed(&buffer_line, (long long)n);
                (void)mmgr_line_finish(&buffer_line);
            }
            OriorExactInteger value;
            lane_field(stage, lane_index, name, &value);
            z_mul_small(&value, sign, &value);
            OriorExactInteger under;
            // The coefficient count of a curve is at most 160.
            z_two_to(SCALE_BITS + (B * ((embed_i64)gammas[n].count - 1)), &under);
            for (embed_i64 at = 0; at < (CURVES - n); at += 1)
            {
                z_mul_small(&under, big_x, &under);
            }
            ZetaRational device_value;
            rational_make(&value, &under, &device_value);
            OriorExactInteger exact_value;
            rs_c_at(n, &z_num, &den, CURVE_DIGITS, &exact_value);
            OriorExactInteger places;
            z_ten_to(CURVE_DIGITS + ZETA_GUARD, &places);
            ZetaRational exact;
            rational_make(&exact_value, &places, &exact);
            ZetaRational gap;
            rational_sub(&device_value, &exact, &gap);
            if (gap.top.sign < 0)
            {
                gap.top.sign = 1;
            }
            if (rational_cmp(&gap, &worst) > 0)
            {
                worst = gap;
            }
        }
    }
    return worst;
}

/**
 * @brief Whether the bracket of each sampled lane on A holds the exact 2 artanh(l / D), and the widest bracket.
 *
 * @param[in]  stage  The log stage [BORROWS].
 * @param[in]  lambda The multiple [BORROWS].
 * @param[out] widest The widest bracket [BORROWS].
 * @return            1 where every bracket holds.
 */
static int check_logs(const Stage *stage, const OriorExactInteger *lambda, ZetaRational *widest)
{
    OriorExactInteger scale;
    z_ten_to(LOG_DIGITS, &scale);
    OriorExactInteger slack_under;
    z_ten_to(190, &slack_under);
    OriorExactInteger one;
    z_set(&one, 1);
    ZetaRational slack;
    rational_make(&one, &slack_under, &slack);
    int held = 1;
    rational_small(0, 1, widest);
    for (int lane_index = 1; lane_index < LANES; lane_index += 1)
    {
        if (!sampled(lane_index))
        {
            continue;
        }
        OriorExactInteger numerator;
        OriorExactInteger power;
        OriorExactInteger tail_value;
        OriorExactInteger gap;
        lane_field(stage, lane_index, "numerator", &numerator);
        lane_field(stage, lane_index, "power", &power);
        lane_field(stage, lane_index, "tail", &tail_value);
        lane_field(stage, lane_index, "gap", &gap);
        OriorExactInteger top;
        OriorExactInteger under;
        z_mul_small(&numerator, 2, &top);
        z_mul(lambda, &power, &under);
        ZetaRational lower;
        rational_make(&top, &under, &lower);
        z_mul_small(&tail_value, 2, &top);
        z_mul_small(&power, (2 * LOG_TERMS) + 1, &under);
        z_mul(&under, &gap, &under);
        ZetaRational tail;
        rational_make(&top, &under, &tail);
        OriorExactInteger l;
        OriorExactInteger big_d;
        z_set(&l, lane_index);
        z_set(&big_d, ((embed_i64)2 * NU << B) + lane_index);
        OriorExactInteger artanh;
        zeta_artanh(&l, &big_d, &scale, &artanh);
        z_mul_small(&artanh, 2, &artanh);
        ZetaRational exact;
        rational_make(&artanh, &scale, &exact);
        ZetaRational floor_bound;
        ZetaRational ceiling_bound;
        rational_sub(&lower, &slack, &floor_bound);
        rational_add(&lower, &tail, &ceiling_bound);
        rational_add(&ceiling_bound, &slack, &ceiling_bound);
        held = held && (rational_cmp(&floor_bound, &exact) <= 0) && (rational_cmp(&exact, &ceiling_bound) <= 0);
        if (rational_cmp(&tail, widest) > 0)
        {
            *widest = tail;
        }
    }
    return held;
}

int program_main(int argument_count, char **arguments)
{
    char binary[512];
    if (argument_count > 1)
    {
        VerbaLinea buffer_line = mmgr_line_over(binary, EMBED_SIZEOF(binary));
        mmgr_line_put(&buffer_line, arguments[1]);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        lobes_build(binary);
    }
    ZetaRow gammas[CURVES + 1];
    curve_coefficients(gammas);
    OriorExactInteger lambda;
    static OriorExactInteger cs[LOG_TERMS];
    log_constants(&lambda, cs);
    const char *const given = "build/lobes_in.bin";
    const char *const taken = "build/lobes_out.txt";
    PlatformFile *const handle = platform_file_open(given, "wb");
    if (handle == EMBED_NULL)
    {
        zeta_stop("cannot write the input of the device");
    }
    const embed_i64 words[7] = {LANES, CHECKED, NU, B, CURVES, SCALE_BITS, LOG_TERMS};
    platform_file_write_items(words, EMBED_SIZEOF(embed_i64), 7u, handle);
    for (int n = 0; n <= CURVES; n += 1)
    {
        // The coefficient count of a curve is at most 160.
        const embed_i64 count = (embed_i64)gammas[n].count;
        platform_file_write_items(&count, EMBED_SIZEOF(embed_i64), 1u, handle);
    }
    for (int n = 0; n <= CURVES; n += 1)
    {
        for (embed_word at = 0u; at < gammas[n].count; at += 1u)
        {
            put_mantissa(handle, &gammas[n].values[at]);
        }
    }
    for (int k = 0; k < LOG_TERMS; k += 1)
    {
        put_mantissa(handle, &cs[k]);
    }
    platform_file_close(handle);
    // the device program keeps the PTX of each record that it compiles
    (void)platform_environment_set("CYCLE_RECORD_RETAIN_PTX", "1");
    const char *const run[4] = {binary, given, taken, EMBED_NULL};
    if ((int)platform_program_run(run, "build/lobes_device.txt") != 0)
    {
        PlatformFile *const log = platform_file_open("build/lobes_device.txt", "r");
        if (log != EMBED_NULL)
        {
            static char text[4096];
            const embed_word length = platform_file_read_items(text, 1u, EMBED_SIZEOF(text) - 1u, log);
            platform_file_close(log);
            text[length] = '\0';
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, text);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the device run failed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    Stage curves;
    Stage logs;
    parse(taken, &curves, &logs);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  cell: nu = ");
        mmgr_line_decimal_signed(output_line, NU);
        mmgr_line_put(output_line, ", b = ");
        mmgr_line_decimal_signed(output_line, B);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal_signed(output_line, LANES);
        mmgr_line_put(output_line, " points; curves C_0 .. C_");
        mmgr_line_decimal_signed(output_line, CURVES);
        mmgr_line_put(output_line, " at 2^-");
        mmgr_line_decimal_signed(output_line, SCALE_BITS);
        mmgr_line_put(output_line, "; the logarithm by ");
        mmgr_line_decimal_signed(output_line, LOG_TERMS);
        mmgr_line_put(output_line, " terms");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  coefficients a curve: ");
        platform_line_out_ended();
    }
    for (int n = 0; n <= CURVES; n += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (n > 0) ? ", " : "");
        mmgr_line_decimal(output_line, (unsigned long long)gammas[n].count, 1u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const int host = (curves.host == 1) && (logs.host == 1);
    const ZetaRational worst = check_curves(&curves, gammas);
    OriorExactInteger tolerance_under;
    z_ten_to(18, &tolerance_under);
    OriorExactInteger one;
    z_set(&one, 1);
    ZetaRational tolerance;
    rational_make(&one, &tolerance_under, &tolerance);
    const int curves_ok = rational_cmp(&worst, &tolerance) <= 0;
    ZetaRational widest;
    const int logs_ok = check_logs(&logs, &lambda, &widest);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the curves: C_n read back from the device meets c_at's exact rational to ");
        mmgr_line_exponent(output_line, (double)(rational_to_double(&worst)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " across the cell, the residual the 160-term truncation at z = +-1, inside ");
        mmgr_line_exponent(output_line, (double)(rational_to_double(&tolerance)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ": ");
        mmgr_line_put(output_line, truth(curves_ok));
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the logarithm: every bracket holds zz's exact 2 artanh(l / D), the widest ");
        mmgr_line_exponent(output_line, (double)(rational_to_double(&widest)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " wide: ");
        mmgr_line_put(output_line, truth(logs_ok));
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the host's records ");
        mmgr_line_put(output_line, host ? "equal" : "differ from");
        mmgr_line_put(output_line, " the device's word for word");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const int good = host && curves_ok && logs_ok;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, good ? "  both stages check out" : "  a stage does not check out");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (int n = 0; n <= CURVES; n += 1)
    {
        row_free(&gammas[n]);
    }
    platform_cell_released(curves.rows, platform_place_g_program_owner);
    platform_cell_released(logs.rows, platform_place_g_program_owner);
    return good ? 0 : 1;
}
