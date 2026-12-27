// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_precision_cuda.cu
 * @brief Four arms that read one invariant. Thus their disagreement measures only the arithmetic.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * WHAT THE BENCH MEASURES
 *
 * Power per harmonic degree, P_l, is invariant under every rotation, because the degree-l subspace
 * carries a unitary irreducible representation of the rotation group. On a ring placement turned by
 * whole steps, the statement is tighter. Each point slides along its own ring. The turned
 * configuration is the same set of directions with new labels. Each coefficient pair rotates
 * rigidly, and the sum of their squares cannot move.
 *
 * Thus the residual is exactly zero, and no measurement is necessary to know it. Whatever a program
 * reports above zero is its arithmetic. Thus this is a calibrated null in the strict sense. The
 * predicted value comes from a law, and not from a model, and the reported number is the gap.
 *
 * FOUR ARMS
 *
 * Host float, host double, device float, device double. Two of the four differ only in where they
 * run. Thus their disagreement isolates the device from the width. Two differ only in width. Thus
 * their disagreement isolates the width from the device. Together they separate the two causes that
 * a single arm confounds.
 *
 * @note ONE IMPLEMENTATION, TEMPLATED. Everything below exists once, and instantiates at both widths
 *       and on both sides. A second copy of a statistic is failure mode fifteen. This bench compares
 *       arithmetic. Thus two sources would put the measured difference into the sources themselves.
 * @note THE SUMMATION ORDER DOES NOT CHANGE. One thread owns one coefficient entry, and walks the lit
 *       set in index order. Thus the code uses no atomic, shuffle or tree reduction anywhere. A device
 *       reduction would reassociate the sum. The reported divergence would then be a fact about the
 *       reduction, and not about the arithmetic of the device. This costs throughput, and buys the
 *       only comparison worth a print.
 * @note WHAT THE DEVICE DOES AND DOES NOT DO. The device sums coefficients. The host forms P_l and the
 *       relative residual at the matching width. They are eighty-one squares and nine sums. On the
 *       device, they would add a second reassociation, for no measurable gain.
 * @note The problem is deliberately small. Eighty-one entries over a placement of 256 is not a
 *       throughput test. A report of it as one would be dishonest. @ref main prints a wall
 *       time. Thus the reader can see that launch overhead dominates it.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../includes/platform/platform_device.h"
#include "verba_scribo/verba_linea.h"
/* The placement, ceiling and rotations that `examples/proofing/precision_floor.py` runs. Thus the
 * numbers printed here sit on the same axis as the arbitrary-precision ladder of that tool. */
#define PLACEMENT_RINGS 8
#define PLACEMENT_WIDTH 32
#define PLACEMENT_TOTAL (PLACEMENT_RINGS * PLACEMENT_WIDTH)
#define DEGREE_CEILING 8
#define COEFFICIENT_COUNT ((DEGREE_CEILING + 1) * (DEGREE_CEILING + 1))

/* Rotations in whole ring steps. Each is an exact new label of the placement. */
static const int ROTATION_STEPS[] = {0, 1, 5, 13, 31};
#define ROTATION_COUNT ((int)(EMBED_SIZEOF(ROTATION_STEPS) / EMBED_SIZEOF(ROTATION_STEPS[0])))

/**
 * @brief Pi at the working width, written out past double so the float case rounds and does not truncate.
 * @return Pi as T.
 */
template <typename T> EMBED_HOST_DEVICE static inline T pi_of(void)
{
    return (T)3.14159265358979323846264338327950288;
}

/**
 * @brief Normalized associated Legendre values for one order, every degree up to the ceiling.
 * @param top    Degree ceiling.
 * @param order  The order, non-negative.
 * @param x      Cosine of the colatitude.
 * @param out    Buffer of top+1 values the caller owns, written in full.
 *
 * Climbs the diagonal and then recurs in degree. That keeps every intermediate at unit scale. The
 * factorial form overflows above degree 150, and loses digits long before that. It loses them
 * quietly: the low degrees stay right, and only the fine structure goes wrong.
 */
// The root, the sine and the cosine in the width T: the math of the device in the device pass, and arith on the host
template <typename T> EMBED_HOST_DEVICE static inline T bench_root(T value)
{
#if defined(__CUDA_ARCH__)
    return sqrt(value);
#else
    // Explicit casts take the value to the width of the call of arith and back, which holds it whole
    return (EMBED_SIZEOF(T) == EMBED_SIZEOF(float)) ? (T)arith_root_f32((float)value) : (T)arith_root((double)value);
#endif
}
template <typename T> EMBED_HOST_DEVICE static inline T bench_sine(T angle)
{
#if defined(__CUDA_ARCH__)
    return sin(angle);
#else
    // Explicit casts take the angle to the width of the call of arith and back, which holds it whole
    return (EMBED_SIZEOF(T) == EMBED_SIZEOF(float)) ? (T)arith_sin_f32((float)angle) : (T)arith_sin((double)angle);
#endif
}
template <typename T> EMBED_HOST_DEVICE static inline T bench_cosine(T angle)
{
#if defined(__CUDA_ARCH__)
    return cos(angle);
#else
    // Explicit casts take the angle to the width of the call of arith and back, which holds it whole
    return (EMBED_SIZEOF(T) == EMBED_SIZEOF(float)) ? (T)arith_cos_f32((float)angle) : (T)arith_cos((double)angle);
#endif
}

template <typename T> EMBED_HOST_DEVICE static void legendre_column(int top, int order, T x, T *out)
{
    for (int entry = 0; entry <= top; entry++)
    {
        out[entry] = (T)0;
    }

    const T flat = (T)1 - x * x;
    const T sine = bench_root<T>(flat > (T)0 ? flat : (T)0);
    T value = bench_root<T>((T)1 / ((T)4 * pi_of<T>()));

    for (int step = 1; step <= order; step++)
    {
        value *= bench_root<T>((T)(2 * step + 1) / (T)(2 * step)) * sine;
    }
    if (order <= top)
    {
        out[order] = value;
    }
    if (order + 1 <= top)
    {
        out[order + 1] = bench_root<T>((T)(2 * order + 3)) * x * value;
    }
    for (int degree = order + 2; degree <= top; degree++)
    {
        const T lead = bench_root<T>((T)(4 * degree * degree - 1) / (T)(degree * degree - order * order));
        const T trail =
            bench_root<T>((T)((degree - 1) * (degree - 1) - order * order) / (T)(4 * (degree - 1) * (degree - 1) - 1));
        out[degree] = lead * (x * out[degree - 1] - trail * out[degree - 2]);
    }
}

/**
 * @brief One coefficient of the boundary reading, summed over the lit set in index order.
 * @param entry       Flattened coefficient index. Degree l occupies the run from l squared.
 * @param live        Lit indices into the placement.
 * @param live_count  How many are lit.
 * @param steps       Rotation in whole ring steps applied to every lit point.
 * @return The coefficient at that entry.
 *
 * The basis is real. An order above zero carries a cosine part at the +order entry, and a sine part
 * at the -order entry. Under a rotation, those two turn into each other rigidly: the invariance that
 * this bench nulls against.
 */
template <typename T> EMBED_HOST_DEVICE static T coefficient_at(int entry, const int *live, int live_count, int steps)
{
    int degree = 0;
    while ((degree + 1) * (degree + 1) <= entry)
    {
        degree++;
    }
    const int order = entry - degree * degree - degree;
    const int magnitude = order < 0 ? -order : order;

    T column[DEGREE_CEILING + 1];
    T total = (T)0;
    const T pi = pi_of<T>();
    const T root_two = bench_root<T>((T)2);

    for (int at = 0; at < live_count; at++)
    {
        const int ring = live[at] / PLACEMENT_WIDTH;
        const int step = (live[at] % PLACEMENT_WIDTH + steps) % PLACEMENT_WIDTH;

        const T colatitude = pi * (T)(2 * ring + 1) / (T)(2 * PLACEMENT_RINGS);
        legendre_column<T>(DEGREE_CEILING, magnitude, bench_cosine<T>(colatitude), column);

        const T longitude = (T)2 * pi * (T)step / (T)PLACEMENT_WIDTH;
        if (order == 0)
        {
            total += column[degree];
        }
        else if (order > 0)
        {
            total += column[degree] * root_two * bench_cosine<T>((T)magnitude * longitude);
        }
        else
        {
            total += column[degree] * root_two * bench_sine<T>((T)magnitude * longitude);
        }
    }
    return total;
}

/**
 * @brief One block per rotation, one thread per coefficient entry.
 * @param out         Coefficients, rotation-major.
 * @param live        Lit indices.
 * @param live_count  How many are lit.
 * @param rotations   Rotation amounts in whole ring steps.
 */
#if defined(__CUDACC__)
template <typename T>
static __device__ void read_boundary(T *out, const int *live, int live_count, const int *rotations)
{
    const int entry = (int)threadIdx.x;
    if (entry >= COEFFICIENT_COUNT)
    {
        return;
    }
    out[blockIdx.x * COEFFICIENT_COUNT + entry] = coefficient_at<T>(entry, live, live_count, rotations[blockIdx.x]);
}
#endif

// the reading of the boundary in each width of the bench
PLATFORM_DEVICE_KERNEL(read_boundary_float_kernel, float *out, const int *live, int live_count, const int *rotations)
#if defined(__CUDACC__)
{
    read_boundary<float>(out, live, live_count, rotations);
}
#endif

PLATFORM_DEVICE_KERNEL(read_boundary_double_kernel, double *out, const int *live, int live_count, const int *rotations)
#if defined(__CUDACC__)
{
    read_boundary<double>(out, live, live_count, rotations);
}
#endif

/**
 * @brief The same reading on the host, for the arm that the device compares against.
 */
template <typename T> static void read_boundary_host(T *out, const int *live, int live_count, const int *rotations)
{
    for (int turn = 0; turn < ROTATION_COUNT; turn++)
    {
        for (int entry = 0; entry < COEFFICIENT_COUNT; entry++)
        {
            out[turn * COEFFICIENT_COUNT + entry] = coefficient_at<T>(entry, live, live_count, rotations[turn]);
        }
    }
}

/**
 * @brief Power per degree from the coefficients of one rotation.
 * @param coefficients  The entries of one rotation.
 * @param out           Degree ceiling plus one values.
 */
template <typename T> static void power_per_degree(const T *coefficients, T *out)
{
    for (int degree = 0; degree <= DEGREE_CEILING; degree++)
    {
        T total = (T)0;
        for (int entry = degree * degree; entry < (degree + 1) * (degree + 1); entry++)
        {
            total += coefficients[entry] * coefficients[entry];
        }
        out[degree] = total;
    }
}

/**
 * @brief Worst relative change in power per degree across every rotation, against the unturned read.
 * @param coefficients  The entries of every rotation, rotation-major. Rotation zero has no turn.
 * @return The residual, in the units of the reading, as a double for the print only.
 *
 * @warning The function widens the return to double for the report. The comparison itself happens
 *          at T. Thus the residual of a float arm is truly that, and not a double subtraction of two
 *          floats.
 */
template <typename T> static double worst_relative(const T *coefficients)
{
    T base[DEGREE_CEILING + 1];
    T moved[DEGREE_CEILING + 1];
    power_per_degree<T>(coefficients, base);

    T worst = (T)0;
    for (int turn = 1; turn < ROTATION_COUNT; turn++)
    {
        power_per_degree<T>(coefficients + turn * COEFFICIENT_COUNT, moved);
        for (int degree = 0; degree <= DEGREE_CEILING; degree++)
        {
            const T scale = base[degree] < (T)0 ? -base[degree] : base[degree];
            const T gap = moved[degree] - base[degree];
            const T size = gap < (T)0 ? -gap : gap;
            const T relative = size / (scale > (T)0 ? scale : (T)1);
            if (relative > worst)
            {
                worst = relative;
            }
        }
    }
    return (double)worst;
}

/**
 * @brief Largest gap between the coefficients of two arms, against the largest coefficient present.
 * @param first   The coefficients of one arm, every rotation.
 * @param second  The coefficients of the other arm, same layout.
 * @return The gap as a fraction of the own scale of the reading.
 *
 * @warning THE PER-COEFFICIENT RELATIVE FORM IS WRONG HERE. It reports 2.727e-03 for float32 and
 *          3.629e-12 for float64, both about two hundred times the residual beside them. That is
 *          backwards: two arms of the same width should agree with each other better than either
 *          agrees with zero.
 *
 *          The cause is the spread of the coefficients. A ring placement puts most of its power in
 *          a few entries. These run about six orders of magnitude from the largest to the smallest. Thus a division of
 * each gap by its own coefficient lets the smallest entries set the answer, and inflates it by roughly that ratio.
 *
 * @note    The cause is not that most entries are exactly zero by symmetry. The function
 *          @ref slots_near_zero puts that claim in the output as a number, and the number is zero of 405: no entry is
 *          anywhere near zero. The small denominators are small, and not absent. That is a
 *          different defect with the same symptom. The count stays in the report as the evidence.
 *
 *          Thus the scale is the largest coefficient in the reading: the right size to judge a gap
 *          against.
 */
template <typename T> static double worst_between(const T *first, const T *second)
{
    double scale = 0.0;
    for (int entry = 0; entry < ROTATION_COUNT * COEFFICIENT_COUNT; entry++)
    {
        if (arith_abs((double)first[entry]) > scale)
        {
            scale = arith_abs((double)first[entry]);
        }
    }
    if (scale <= 0.0)
    {
        scale = 1.0;
    }

    double worst = 0.0;
    for (int entry = 0; entry < ROTATION_COUNT * COEFFICIENT_COUNT; entry++)
    {
        const double gap = arith_abs((double)second[entry] - (double)first[entry]) / scale;
        if (gap > worst)
        {
            worst = gap;
        }
    }
    return worst;
}

/**
 * @brief How many entries sit under a fraction of the largest, and how far the entries spread.
 * @param values   The coefficients of one arm, every rotation.
 * @param share    The fraction of the largest below which an entry counts as empty.
 * @param spread   Receives the ratio of the largest entry to the smallest.
 * @return The count under `share`.
 *
 * The bench prints both numbers. Thus the warning on @ref worst_between is arithmetic in the output,
 * and not a claim in a comment. The count tests whether entries vanish, and the spread tests whether
 * they are merely small. Those are the two candidate causes of the same symptom.
 */
template <typename T> static int slots_near_zero(const T *values, double share, double *spread)
{
    double largest = 0.0;
    double smallest = 0.0;
    for (int entry = 0; entry < ROTATION_COUNT * COEFFICIENT_COUNT; entry++)
    {
        const double size = arith_abs((double)values[entry]);
        if (size > largest)
        {
            largest = size;
        }
        if (entry == 0 || size < smallest)
        {
            smallest = size;
        }
    }
    *spread = smallest > 0.0 ? largest / smallest : 0.0;

    int counted = 0;
    for (int entry = 0; entry < ROTATION_COUNT * COEFFICIENT_COUNT; entry++)
    {
        if (arith_abs((double)values[entry]) < share * largest)
        {
            counted++;
        }
    }
    return counted;
}

/**
 * @brief Runs one width on both sides and prints the three numbers that width supplies.
 * @param name       The width's name, for the report.
 * @param digits     Decimal digits the width carries, for the plot's axis.
 * @param live       Lit indices on the host.
 * @param live_count How many are lit.
 * @param on_device  Lit indices already on the device.
 * @param rotations  Rotation amounts already on the device.
 * @return Zero on success.
 */
template <typename T>
static int run_width(const char *name, double digits, const int *live, int live_count, const int *on_device,
                     const int *rotations)
{
    const embed_word bytes = (embed_word)ROTATION_COUNT * COEFFICIENT_COUNT * EMBED_SIZEOF(T);
    T *host = (T *)platform_cell_taken(bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    T *back = (T *)platform_cell_taken(bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    T *device = EMBED_NULL;
    if (!host || !back)
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "out of host memory\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }
    if (!platform_device_room_taken(bytes, platform_place_g_program_owner, 1, (void **)&device))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "the pool of the device refused the cell\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }

    read_boundary_host<T>(host, live, live_count, ROTATION_STEPS);

    if constexpr (EMBED_SIZEOF(T) == EMBED_SIZEOF(float))
    {
        PLATFORM_DEVICE_LAUNCH(read_boundary_float_kernel, ROTATION_COUNT, COEFFICIENT_COUNT, 0u, device, on_device,
                               live_count, rotations);
    }
    else
    {
        PLATFORM_DEVICE_LAUNCH(read_boundary_double_kernel, ROTATION_COUNT, COEFFICIENT_COUNT, 0u, device, on_device,
                               live_count, rotations);
    }
    if (!platform_device_waited())
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "kernel failed\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }
    if (!platform_device_crossed_out(back, device, bytes))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "copy back failed\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }

    mmgr_line_put(platform_line_out(), name);
    mmgr_line_put(platform_line_out(), "\thost\t");
    mmgr_line_fixed(platform_line_out(), (double)(digits), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\t");
    mmgr_line_exponent(platform_line_out(), (double)(worst_relative<T>(host)), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), name);
    mmgr_line_put(platform_line_out(), "\tdevice\t");
    mmgr_line_fixed(platform_line_out(), (double)(digits), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\t");
    mmgr_line_exponent(platform_line_out(), (double)(worst_relative<T>(back)), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), name);
    mmgr_line_put(platform_line_out(), "\tbetween\t");
    mmgr_line_fixed(platform_line_out(), (double)(digits), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\t");
    mmgr_line_exponent(platform_line_out(), (double)(worst_between<T>(host, back)), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    double spread = 0.0;
    const int quiet = slots_near_zero<T>(host, 1e-6, &spread);
    mmgr_line_put(platform_line_out(), "# ");
    mmgr_line_put(platform_line_out(), name);
    mmgr_line_put(platform_line_out(), "\t");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(quiet));
    mmgr_line_put(platform_line_out(), " of ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(ROTATION_COUNT * COEFFICIENT_COUNT));
    mmgr_line_put(platform_line_out(), " slots under a millionth of the largest\tspread largest to smallest ");
    mmgr_line_exponent(platform_line_out(), (double)(spread), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");

    platform_device_given(device, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    platform_cell_released(back, platform_place_g_program_owner);
    return 0;
}

/**
 * @brief Prints a tab separated table of width, arm, decimal digits and residual.
 *
 * Machine readable, because `examples/proofing/precision_plot.py` reads it, and puts it on one axis
 * with the arbitrary-precision ladder. For prose, run that tool.
 */
int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int live[PLACEMENT_TOTAL];
    int live_count = 0;

    /* The same lit set as the harness and the ladder: about half weight, and no structure that
     * anybody chose. The same set is in three places. That duplication is real. This tree has no
     * header that a .py and a .cu can share. */
    for (int k = 0; k < PLACEMENT_TOTAL; k++)
    {
        if ((k * 7 + k / 5) % 3)
        {
            live[live_count++] = k;
        }
    }

    int *on_device = EMBED_NULL;
    int *rotations = EMBED_NULL;
    if (!platform_device_room_taken(EMBED_SIZEOF(live), platform_place_g_program_owner, 1, (void **)&on_device) ||
        !platform_device_room_taken(EMBED_SIZEOF(ROTATION_STEPS), platform_place_g_program_owner, 1,
                                    (void **)&rotations))
    {
        {
            char error_text[512];
            VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
            mmgr_line_put(&error_line, "the pool of the device refused the cell\n");
            platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        }
        return 1;
    }
    (void)platform_device_crossed_into(on_device, live, EMBED_SIZEOF(live));
    (void)platform_device_crossed_into(rotations, ROTATION_STEPS, EMBED_SIZEOF(ROTATION_STEPS));

    mmgr_line_put(platform_line_out(), "# placement\t");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(PLACEMENT_RINGS));
    mmgr_line_put(platform_line_out(), " rings by ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(PLACEMENT_WIDTH));
    mmgr_line_put(platform_line_out(), "\tdegree ceiling ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(DEGREE_CEILING));
    mmgr_line_put(platform_line_out(), "\t");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(COEFFICIENT_COUNT));
    mmgr_line_put(platform_line_out(), " coefficients\t");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(live_count));
    mmgr_line_put(platform_line_out(), " lit\n");
    mmgr_line_put(platform_line_out(), "# the law puts every residual below at exactly zero\n");
    mmgr_line_put(platform_line_out(), "width\tarm\tdigits\tresidual\n");

    /* Decimal digits of the mantissa: 24 bits and 53 bits over log2(10). */
    int failed = run_width<float>("float32", 24.0 / 3.321928094887362, live, live_count, on_device, rotations);
    failed |= run_width<double>("float64", 53.0 / 3.321928094887362, live, live_count, on_device, rotations);

    platform_device_given(on_device, platform_place_g_program_owner);
    platform_device_given(rotations, platform_place_g_program_owner);
    return failed;
}
