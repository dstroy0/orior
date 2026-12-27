// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../includes/base/exact_types/integers/exact_integer.h"
#include "../../includes/platform/platform.h"
#include "embed_types.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static const char *const SUBJECTS[] = {
    "4.76050",
    "0.35216",
    "10.1000",
    "8.6633",
    "14.0574",
    "0",
    "1",
    "-1",
    "0.000001",
    "999999999.999999999",
    "3.1049",
    "-11.4085",
    "0.5",
    "2",
    "4.76050(5)",
    "1000000000000",

    "1.2300",
    "1.0000000000000000000000000",
    "4.7605000000000000000000000",
    "1.",
    ".5",
    "-0",
    "0.000000000000000000000000000",
    "1.0000000000000000000000001",
    ".",
    "1.2.3",
    "1e6",

    ".000",
    ".000(1)",
    "-.000(1)",
    "1.2(3)4",
    "1.23 xyz",
    "1.23(",
    "1.23(4)junk",
    " 1.5 ",
    "\n1.5\r\n",
    "1.23()",
    "(3)",
    "5.(3)",
    "- 5",
    "+.5",
    "++1",
    "1.5\v",
    "\xef\xbc\x91",
    "\xd9\xa3",
    "\t-4.76050(5) ",
    ".(3)",
    "1.23)",
    "1(",

    "1.2300(5)",
    "1.230(10)",
    "137(2)",
    "7.2973525643(11)",
    "0.000000000000000000000001(1)",
    "1.00000000000000000000000000(1)",
    "1(0)",
};

#define SUBJECT_COUNT (EMBED_SIZEOF(SUBJECTS) / EMBED_SIZEOF(SUBJECTS[0]))

#define PLACES_EXACT ((((unsigned long long)ORIOR_EXACT_BITS - 5ULL) * 30102ULL) / 100000ULL)

#define PLACES ((PLACES_EXACT < 24ULL) ? (embed_u32)PLACES_EXACT : 24u)

#if defined(__cplusplus)
static_assert(PLACES_EXACT >= 2ULL, "the narrowest width must fit the two places a quarter step takes");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(PLACES_EXACT >= 2ULL, "the narrowest width must fit the two places a quarter step takes");
#else
typedef char bench_exact_places_fit_a_quarter[(PLACES_EXACT >= 2ULL) ? 1 : -1];
#endif

#define WIDE_DIGITS ((((unsigned long long)ORIOR_EXACT_BITS * 30103ULL) / 100000ULL) + 2ULL)

#define SCALE_PAST_WIDTH ((embed_u32)WIDE_DIGITS)

static void emit_text(const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (embed_word at = 0u; at < length; at++)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_hex(output_line, (unsigned int)(unsigned char)text[at], 2u);
        platform_line_out_ended();
    }
}

static void emit_limbs(const OriorExactInteger *value)
{
    embed_word used = (embed_word)ORIOR_EXACT_LIMBS;
    while ((used > 0u) && (value->limb[used - 1u] == 0u))
    {
        used--;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, (int)value->sign);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, (unsigned)used, 1u);
        platform_line_out_ended();
    }
    for (embed_word at = 0u; at < used; at++)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_hex(output_line, value->limb[at], 8u);
        platform_line_out_ended();
    }
}

static void emit(const char *label, const OriorExactInteger *value)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, label);
        platform_line_out_ended();
    }
    emit_limbs(value);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void emit_status(const char *label, OriorExactStatus status)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, label);
    mmgr_line_put(output_line, " errored ");
    mmgr_line_decimal_signed(output_line, (int)status);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

static void set_sentinel(OriorExactInteger *value)
{
    orior_exact_zero(value);
    for (embed_word at = 0u; at < (embed_word)ORIOR_EXACT_LIMBS; at++)
    {
        value->limb[at] = 0x5A5A5A5Au ^ (embed_u32)at;
    }
    value->sign = -1;
}

static void read_subject(embed_word index, const char *text, OriorExactInteger *subject)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);

    static OriorExactInteger sentinel;
    set_sentinel(&sentinel);
    static OriorExactInteger value;
    set_sentinel(&value);
    const OriorExactStatus status = orior_exact_from_decimal(text, length, PLACES, &value);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "read ");
        mmgr_line_decimal(output_line, (unsigned)index, 1u);
        mmgr_line_put(output_line, " ");
        platform_line_out_ended();
    }
    emit_text(text);
    if (status != ORIOR_EXACT_OK)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " errored ");
            mmgr_line_decimal_signed(output_line, (int)status);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "same read ");
            mmgr_line_decimal(output_line, (unsigned)index, 1u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_signed(output_line, (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &value, .other = &sentinel,
                                                              .bytes = EMBED_SIZEOF(value)) == 0)
                                                      ? 1
                                                      : 0);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        orior_exact_zero(subject);
    }
    else
    {
        emit_limbs(&value);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        *subject = value;
    }

    static OriorExactInteger measured;
    static OriorExactInteger uncertainty;
    int carried = 7;
    set_sentinel(&measured);
    set_sentinel(&uncertainty);
    const OriorExactStatus measured_status =
        orior_exact_from_measured(text, length, PLACES, &measured, &uncertainty, &carried);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "meas ");
        mmgr_line_decimal(output_line, (unsigned)index, 1u);
        mmgr_line_put(output_line, " ");
        platform_line_out_ended();
    }
    emit_text(text);
    if (measured_status != ORIOR_EXACT_OK)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " errored ");
            mmgr_line_decimal_signed(output_line, (int)measured_status);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        const int unchanged = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &measured, .other = &sentinel,
                                          .bytes = EMBED_SIZEOF(measured)) == 0) &&
                              (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &uncertainty, .other = &sentinel,
                                          .bytes = EMBED_SIZEOF(uncertainty)) == 0) &&
                              (carried == 7);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "same meas ");
            mmgr_line_decimal(output_line, (unsigned)index, 1u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_signed(output_line, unchanged ? 1 : 0);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_signed(output_line, carried);
            platform_line_out_ended();
        }
        emit_limbs(&measured);
        emit_limbs(&uncertainty);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static void run_arithmetic(void)
{
    static char wide[WIDE_DIGITS + 1ULL];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = wide, .bytes = (embed_word)WIDE_DIGITS, .val = '9');
    wide[WIDE_DIGITS] = '\0';

    const embed_word total = SUBJECT_COUNT + 1u;
    static OriorExactInteger subjects[SUBJECT_COUNT + 1u];
    char label[128];

    for (embed_word at = 0u; at < SUBJECT_COUNT; at++)
    {
        read_subject(at, SUBJECTS[at], &subjects[at]);
    }
    read_subject(SUBJECT_COUNT, wide, &subjects[SUBJECT_COUNT]);

    for (embed_word low = 0u; low < total; low++)
    {
        for (embed_word high = 0u; high < total; high++)
        {
            static OriorExactInteger result;

            {
                VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&buffer_line, "add ");
                mmgr_line_decimal(&buffer_line, (unsigned)low, 1u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_decimal(&buffer_line, (unsigned)high, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            OriorExactStatus status = orior_exact_add(&subjects[low], &subjects[high], &result);
            if (status == ORIOR_EXACT_OK)
            {
                emit(label, &result);
            }
            else
            {
                emit_status(label, status);
            }

            {
                VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&buffer_line, "sub ");
                mmgr_line_decimal(&buffer_line, (unsigned)low, 1u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_decimal(&buffer_line, (unsigned)high, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            status = orior_exact_subtract(&subjects[low], &subjects[high], &result);
            if (status == ORIOR_EXACT_OK)
            {
                emit(label, &result);
            }
            else
            {
                emit_status(label, status);
            }

            {
                VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&buffer_line, "mul ");
                mmgr_line_decimal(&buffer_line, (unsigned)low, 1u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_decimal(&buffer_line, (unsigned)high, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            status = orior_exact_multiply(&subjects[low], &subjects[high], &result);
            if (status == ORIOR_EXACT_OK)
            {
                emit(label, &result);
            }
            else
            {
                emit_status(label, status);
            }

            {
                VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
                mmgr_line_put(&buffer_line, "cmp ");
                mmgr_line_decimal(&buffer_line, (unsigned)low, 1u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_decimal(&buffer_line, (unsigned)high, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, label);
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal_signed(output_line, orior_exact_compare(&subjects[low], &subjects[high]));
                mmgr_line_put(output_line, " ");
                mmgr_line_decimal_signed(output_line, orior_exact_equal(&subjects[low], &subjects[high]));
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
}

static void run_errors(void)
{
    static OriorExactInteger seven;
    (void)orior_exact_from_decimal("7", 1u, 0u, &seven);
    static OriorExactInteger scaled;
    scaled = seven;
    const OriorExactStatus scale_status = orior_exact_scale_by_ten(&scaled, SCALE_PAST_WIDTH);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "same scale ");
        mmgr_line_decimal_signed(output_line, (int)scale_status);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, ((scale_status != ORIOR_EXACT_OK) &&
                                               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &scaled, .other = &seven,
                                                           .bytes = EMBED_SIZEOF(scaled)) == 0))
                                                  ? 1
                                                  : 0);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    static OriorExactInteger largest;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = largest.limb, .bytes = EMBED_SIZEOF(largest.limb), .val = 0xFF);
    largest.sign = 1;

    static OriorExactInteger sentinel;
    set_sentinel(&sentinel);
    static OriorExactInteger result;
    set_sentinel(&result);
    const OriorExactStatus add_status = orior_exact_add(&largest, &largest, &result);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "same add ");
        mmgr_line_decimal_signed(output_line, (int)add_status);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, ((add_status != ORIOR_EXACT_OK) &&
                                               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &result, .other = &sentinel,
                                                           .bytes = EMBED_SIZEOF(result)) == 0))
                                                  ? 1
                                                  : 0);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    set_sentinel(&result);
    const OriorExactStatus multiply_status = orior_exact_multiply(&largest, &largest, &result);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "same mul ");
        mmgr_line_decimal_signed(output_line, (int)multiply_status);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, ((multiply_status != ORIOR_EXACT_OK) &&
                                               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &result, .other = &sentinel,
                                                           .bytes = EMBED_SIZEOF(result)) == 0))
                                                  ? 1
                                                  : 0);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void run_agreement(void)
{
    enum
    {
        PLACES_IN_RUN = 64
    };
    static OriorExactInteger positions[PLACES_IN_RUN];
    embed_u64 values[PLACES_IN_RUN];
    char label[128];

    for (embed_word at = 0u; at < (embed_word)PLACES_IN_RUN; at++)
    {
        char text[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_decimal(&buffer_line, (unsigned)(at / 4u), 1u);
            mmgr_line_put(&buffer_line, ".");
            mmgr_line_decimal(&buffer_line, (unsigned)((at % 4u) * 25u), 2u);
            (void)mmgr_line_finish(&buffer_line);
        }
        const OriorExactStatus status = orior_exact_from_decimal(
            text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR), PLACES,
            &positions[at]);
        if (status != ORIOR_EXACT_OK)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "run errored at ");
                mmgr_line_decimal(output_line, (unsigned)at, 1u);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return;
        }
        values[at] = (embed_u64)(at % 4u);
    }

    for (unsigned step = 1u; step <= 12u; step++)
    {
        char text[64];
        static OriorExactInteger lag;
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_decimal(&buffer_line, step / 4u, 1u);
            mmgr_line_put(&buffer_line, ".");
            mmgr_line_decimal(&buffer_line, (step % 4u) * 25u, 2u);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (orior_exact_from_decimal(
                text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR), PLACES,
                &lag) != ORIOR_EXACT_OK)
        {
            continue;
        }
        const embed_word agreed = orior_exact_agreement(positions, values, (embed_word)PLACES_IN_RUN, &lag);
        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "agree ");
            mmgr_line_put(&buffer_line, text);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, label);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, (unsigned)agreed, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static const char *const REPEATED_POSITIONS[] = {
    "2.00", "0.25", "1.00", "0.25", "0.50", "2.00", "1.25", "0.75", "1.00", "0.00", "1.50", "0.50",
};

static const embed_u64 REPEATED_VALUES[] = {1u, 2u, 3u, 4u, 1u, 2u, 3u, 4u, 1u, 2u, 3u, 4u};

static void run_repeated_agreement(void)
{
    enum
    {
        ENTRIES = EMBED_SIZEOF(REPEATED_POSITIONS) / EMBED_SIZEOF(REPEATED_POSITIONS[0])
    };
    static OriorExactInteger positions[ENTRIES];
    for (embed_word at = 0u; at < (embed_word)ENTRIES; at++)
    {
        if (orior_exact_from_decimal(REPEATED_POSITIONS[at],
                                     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = REPEATED_POSITIONS[at],
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR),
                                     PLACES, &positions[at]) != ORIOR_EXACT_OK)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "repeated run errored at ");
                mmgr_line_decimal(output_line, (unsigned)at, 1u);
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return;
        }
    }

    for (unsigned step = 0u; step <= 8u; step++)
    {
        char text[64];
        static OriorExactInteger lag;
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_decimal(&buffer_line, step / 4u, 1u);
            mmgr_line_put(&buffer_line, ".");
            mmgr_line_decimal(&buffer_line, (step % 4u) * 25u, 2u);
            (void)mmgr_line_finish(&buffer_line);
        }
        if (orior_exact_from_decimal(
                text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR), PLACES,
                &lag) != ORIOR_EXACT_OK)
        {
            continue;
        }
        const embed_word agreed = orior_exact_agreement(positions, REPEATED_VALUES, (embed_word)ENTRIES, &lag);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "agreerep ");
            mmgr_line_put(output_line, text);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal(output_line, (unsigned)agreed, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "limbs ");
        mmgr_line_decimal(output_line, (unsigned)ORIOR_EXACT_LIMBS, 1u);
        mmgr_line_put(output_line, " places ");
        mmgr_line_decimal(output_line, (unsigned)PLACES, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    run_arithmetic();
    run_errors();
    run_agreement();
    run_repeated_agreement();
    return 0;
}
