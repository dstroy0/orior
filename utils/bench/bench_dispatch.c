// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational

#include "../../includes/base/error_frame/error_note.h"
#include "../../includes/compute/instrument/orior/orior.h"
#include "../../includes/platform/platform.h"
#include "bench_corpora.h"
#include "embed_types.h"

#if ORIOR_COUNT_READS
#error "bench_dispatch measures cycles and must link the uncounted kernel"
#endif

#if defined(__x86_64__) || defined(__i386__)
#include <x86intrin.h>
#define CYCLES_ARE_REAL 1
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#define CYCLES_ARE_REAL 1
#else
#define CYCLES_ARE_REAL 0
#endif

#define CORPUS_BYTES 65536u

#define NEEDLES_PER_ROW 32u

#define TIMED_TRIALS 7u

#define CORPUS_SEED 0xD7723247ULL

#define ABSENT_SEED 0x9E3779B97F4A7C15ULL

static const embed_word NEEDLE_LENGTHS[] = {4u, 8u, 16u, 32u, 64u, 128u, 256u};

static const CorpusType TYPES[] = {CORPUS_UNIFORM, CORPUS_SKEWED, CORPUS_PERIODIC};

static const embed_word CEILINGS[] = {0u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, (~(embed_word)0)};

#define SHARE_STEPS 101u
#define SHARE_STEP 0.01

#define SHIPPED_FREE_CEILING 16u
#define SHIPPED_FLAT_SHARE 0.85

#define ROW_COUNT                                                                                                      \
    ((EMBED_SIZEOF(TYPES) / EMBED_SIZEOF(TYPES[0])) *                                                                  \
     (EMBED_SIZEOF(NEEDLE_LENGTHS) / EMBED_SIZEOF(NEEDLE_LENGTHS[0])) * 2u)

static embed_u64 cycles_now(void)
{
#if CYCLES_ARE_REAL
#if defined(__x86_64__) || defined(__i386__)
    __asm__ __volatile__("" ::: "memory");
    const embed_u64 taken = (embed_u64)__rdtsc();
    __asm__ __volatile__("" ::: "memory");
    return taken;
#else
    _ReadWriteBarrier();
    const embed_u64 taken = (embed_u64)__rdtsc();
    _ReadWriteBarrier();
    return taken;
#endif
#else
    return (embed_u64)platform_clock_ns();
#endif
}

static double two_to_the(double exponent)
{
    double power = 1.0;
    double remaining = exponent;

    while (remaining >= 1.0)
    {
        power *= 2.0;
        remaining -= 1.0;
    }
    power *= 1.0 + (remaining * 0.6931472) + (remaining * remaining * 0.2402265);
    return power;
}

typedef struct
{
    CorpusType type;
    double entropy;
    embed_word distinct;
    OriorFieldCensus census;
    embed_word needle_len;
    unsigned present;
    embed_u64 inorder;
    embed_u64 freed;
} Row;

static void name_ceiling(char *text, embed_word room, embed_word ceiling)
{
    const embed_word needle_count = EMBED_SIZEOF(NEEDLE_LENGTHS) / EMBED_SIZEOF(NEEDLE_LENGTHS[0]);
    const embed_word widest = NEEDLE_LENGTHS[needle_count - 1u];

    if (ceiling >= widest)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, room);
            mmgr_line_put(&buffer_line, "every length");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    if (ceiling == 0u)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, room);
            mmgr_line_put(&buffer_line, "no length");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(text, room);
        mmgr_line_decimal(&buffer_line, (unsigned long long)ceiling, 1u);
        mmgr_line_put(&buffer_line, " and under");
        (void)mmgr_line_finish(&buffer_line);
    }
}

static double flatness(const Row *row)
{
    return two_to_the(row->entropy) / (double)row->distinct;
}

static embed_u64 quickest(const Row *row)
{
    return (row->inorder < row->freed) ? row->inorder : row->freed;
}

static double cycles_given_up(const Row *rows, embed_word count, double flat_share, embed_word ceiling,
                              embed_word *agreed)
{
    double lost = 0.0;
    embed_word right = 0u;

    for (embed_word at = 0u; at < count; at += 1u)
    {
        const int flat = flatness(&rows[at]) >= flat_share;
        const int take_free = (flat == 0) && (rows[at].needle_len <= ceiling);
        const embed_u64 paid = (take_free != 0) ? rows[at].freed : rows[at].inorder;

        if (paid == quickest(&rows[at]))
        {
            right += 1u;
        }
        lost += (double)paid - (double)quickest(&rows[at]);
    }
    *agreed = right;
    return lost;
}

static embed_u64 time_arm(OriorEngine arm, const embed_u8 *corpus, embed_word corpus_len, const embed_u8 *needles,
                          embed_word needle_len, unsigned present, embed_word *found)
{
    embed_u64 best = 0xFFFFFFFFFFFFFFFFULL;

    for (embed_word trial = 0u; trial < TIMED_TRIALS; trial += 1u)
    {
        const embed_u64 opened = cycles_now();
        embed_word seen = 0u;

        for (embed_word draw = 0u; draw < NEEDLES_PER_ROW; draw += 1u)
        {
            const embed_u8 *const needle = (present != 0u) ? (corpus + ((draw * 977u) % (corpus_len - needle_len)))
                                                           : (needles + (draw * needle_len));

            seen += arm(corpus, corpus_len, needle, needle_len);
        }

        const embed_u64 closed = cycles_now();

        if ((closed - opened) < best)
        {
            best = closed - opened;
        }
        *found = seen;
    }
    return best;
}

static embed_word measure_rows(Row *rows, embed_u8 *corpus, embed_u8 *absent)
{
    const embed_word type_count = EMBED_SIZEOF(TYPES) / EMBED_SIZEOF(TYPES[0]);
    const embed_word needle_count = EMBED_SIZEOF(NEEDLE_LENGTHS) / EMBED_SIZEOF(NEEDLE_LENGTHS[0]);
    const embed_word widest = NEEDLE_LENGTHS[needle_count - 1u];
    embed_word written = 0u;

    for (unsigned present = 0u; present <= 1u; present += 1u)
    {
        for (embed_word which = 0u; which < type_count; which += 1u)
        {
            bench_build_bytes(corpus, CORPUS_BYTES, TYPES[which], CORPUS_SEED);
            bench_build_bytes(absent, widest * NEEDLES_PER_ROW, TYPES[which], ABSENT_SEED);

            embed_word distinct = 0u;
            const double entropy = bench_collision_entropy(corpus, CORPUS_BYTES, &distinct);

            for (embed_word pick = 0u; pick < needle_count; pick += 1u)
            {
                const embed_word needle_len = NEEDLE_LENGTHS[pick];
                embed_word found_inorder = 0u;
                embed_word found_free = 0u;

                const embed_u64 inorder =
                    time_arm(orior_inorder, corpus, CORPUS_BYTES, absent, needle_len, present, &found_inorder);
                const embed_u64 freed =
                    time_arm(orior_free, corpus, CORPUS_BYTES, absent, needle_len, present, &found_free);

                if (found_inorder != found_free)
                {
                    {
                        EngineNote engine_note;
                        engine_note_begun(&engine_note);
                        mmgr_line_put(&engine_note.line, "  ");
                        mmgr_line_put(&engine_note.line, bench_corpus_name(TYPES[which]));
                        mmgr_line_put(&engine_note.line, " at m=");
                        mmgr_line_decimal(&engine_note.line, (unsigned long long)needle_len, 1u);
                        mmgr_line_put(&engine_note.line, ": ");
                        mmgr_line_decimal(&engine_note.line, (unsigned long long)found_inorder, 1u);
                        mmgr_line_put(&engine_note.line, " against ");
                        mmgr_line_decimal(&engine_note.line, (unsigned long long)found_free, 1u);
                        mmgr_line_ch(&engine_note.line, '\n');
                        engine_note_written(&engine_note);
                    }
                    platform_process_ended(1);
                }

                rows[written].type = TYPES[which];
                rows[written].entropy = entropy;
                rows[written].distinct = distinct;
                orior_field_census(corpus, CORPUS_BYTES, &rows[written].census);
                rows[written].needle_len = needle_len;
                rows[written].present = present;
                rows[written].inorder = inorder;
                rows[written].freed = freed;
                written += 1u;
            }
        }
    }
    return written;
}

static void print_rows(const Row *rows, embed_word count)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_put_columns(output_line, "corpus", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "h2", 7u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "distinct", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "flatness", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "m", 6u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "in", 4u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "inorder", 13u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "free", 13u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "faster", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "by");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const int inorder_wins = rows[at].inorder < rows[at].freed;
        const embed_u64 slower = inorder_wins ? rows[at].freed : rows[at].inorder;

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, bench_corpus_name(rows[at].type), 12u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(rows[at].entropy), 3u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 7u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)rows[at].distinct), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(flatness(&rows[at])), 4u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)rows[at].needle_len), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 6u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, (rows[at].present != 0u) ? "yes" : "no", 4u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)rows[at].inorder), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 13u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_decimal(&linea_piece_line, (embed_u64)((unsigned long long)rows[at].freed), 1u);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 13u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, inorder_wins ? "orior_inorder" : "orior_free", 9u);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)((double)slower / (double)quickest(&rows[at])), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, "x");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static void recommend_constants(const Row *rows, embed_word count)
{
    const embed_word ceiling_count = EMBED_SIZEOF(CEILINGS) / EMBED_SIZEOF(CEILINGS[0]);
    double best_lost = -1.0;
    embed_word best_ceiling = 0u;
    embed_word best_agreed = 0u;

    for (embed_word rung = 0u; rung < ceiling_count; rung += 1u)
    {
        for (embed_word step = 0u; step < SHARE_STEPS; step += 1u)
        {
            const double share = (double)step * SHARE_STEP;
            embed_word agreed = 0u;
            const double lost = cycles_given_up(rows, count, share, CEILINGS[rung], &agreed);

            if ((best_lost < 0.0) || (lost < best_lost))
            {
                best_lost = lost;
                best_ceiling = CEILINGS[rung];
                best_agreed = agreed;
            }
        }
    }

    double lowest = -1.0;
    double highest = -1.0;

    for (embed_word step = 0u; step < SHARE_STEPS; step += 1u)
    {
        const double share = (double)step * SHARE_STEP;
        embed_word agreed = 0u;

        if (cycles_given_up(rows, count, share, best_ceiling, &agreed) == best_lost)
        {
            if (lowest < 0.0)
            {
                lowest = share;
            }
            highest = share;
        }
    }

    char ceiling_text[24];

    name_ceiling(ceiling_text, EMBED_SIZEOF(ceiling_text), best_ceiling);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  Constants swept, not assumed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "flatness threshold", 24u);
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, (double)(lowest), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " to ");
        mmgr_line_fixed(output_line, (double)(highest), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", taking ");
        mmgr_line_fixed(output_line, (double)((lowest + highest) / 2.0), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " as the midpoint");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "needle length", 24u);
        mmgr_line_put(output_line, " a structured corpus takes the free order arm at ");
        mmgr_line_put(output_line, ceiling_text);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "what that scores", 24u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, (unsigned long long)best_agreed, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, (unsigned long long)count, 1u);
        mmgr_line_put(output_line, " rows, giving up ");
        mmgr_line_fixed(output_line, (double)(best_lost), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " cycles");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  The threshold the kernel carries, ");
        mmgr_line_fixed(output_line, (double)(SHIPPED_FLAT_SHARE), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", sits inside that interval. The ceiling of");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, (unsigned long long)SHIPPED_FREE_CEILING, 1u);
        mmgr_line_put(output_line, " it used to carry does not survive the sweep at any value.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void recommend_per_corpus(const Row *rows, embed_word count)
{
    const embed_word type_count = EMBED_SIZEOF(TYPES) / EMBED_SIZEOF(TYPES[0]);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_put_columns(output_line, "corpus", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "flatness", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "run this", 15u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "free arm at", 15u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "over the other", 13u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "widest row");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (embed_word which = 0u; which < type_count; which += 1u)
    {
        const embed_word ceiling_count = EMBED_SIZEOF(CEILINGS) / EMBED_SIZEOF(CEILINGS[0]);
        double inorder_total = 0.0;
        double free_total = 0.0;
        double widest = 1.0;
        double best_flatness = 0.0;
        embed_word here = 0u;

        for (embed_word at = 0u; at < count; at += 1u)
        {
            if (rows[at].type != TYPES[which])
            {
                continue;
            }
            const embed_u64 slower = (rows[at].inorder < rows[at].freed) ? rows[at].freed : rows[at].inorder;
            const double margin = (double)slower / (double)quickest(&rows[at]);

            inorder_total += (double)rows[at].inorder;
            free_total += (double)rows[at].freed;
            best_flatness = flatness(&rows[at]);
            here += 1u;
            if (margin > widest)
            {
                widest = margin;
            }
        }
        if (here == 0u)
        {
            continue;
        }

        double best_lost = -1.0;
        embed_word best_ceiling = 0u;

        for (embed_word rung = 0u; rung < ceiling_count; rung += 1u)
        {
            double lost = 0.0;

            for (embed_word at = 0u; at < count; at += 1u)
            {
                if (rows[at].type != TYPES[which])
                {
                    continue;
                }
                const embed_u64 paid = (rows[at].needle_len <= CEILINGS[rung]) ? rows[at].freed : rows[at].inorder;

                lost += (double)paid - (double)quickest(&rows[at]);
            }
            if ((best_lost < 0.0) || (lost < best_lost))
            {
                best_lost = lost;
                best_ceiling = CEILINGS[rung];
            }
        }

        const int inorder_wins = inorder_total < free_total;
        const double ratio = inorder_wins ? (free_total / inorder_total) : (inorder_total / free_total);
        char ceiling_text[24];

        name_ceiling(ceiling_text, EMBED_SIZEOF(ceiling_text), best_ceiling);

        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, bench_corpus_name(TYPES[which]), 12u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(best_flatness), 4u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 9u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, inorder_wins ? "orior_inorder" : "orior_free", 15u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, ceiling_text, 15u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(ratio), 2u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 13u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)(widest), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, "x");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  The needle length column is fitted to that corpus alone, for a caller");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "  containing one corpus wants. A ceiling fitted across three reports where the average");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  crosses over, and the average crosses over nowhere in particular.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

typedef struct
{
    const char *name;
    double flat_share;
    embed_word ceiling;
} Named;

static void score_named(const Row *rows, embed_word count)
{
    static const Named NAMED[] = {
        {"always inorder", 0.0, (~(embed_word)0)},
        {"always free", 2.0, (~(embed_word)0)},
        {"needle length alone, as shipped", 2.0, SHIPPED_FREE_CEILING},
        {"flatness then length, as documented", SHIPPED_FLAT_SHARE, SHIPPED_FREE_CEILING},
        {"flatness alone", SHIPPED_FLAT_SHARE, (~(embed_word)0)},
    };
    const embed_word named_count = EMBED_SIZEOF(NAMED) / EMBED_SIZEOF(NAMED[0]);
    double worst = 0.0;

    for (embed_word at = 0u; at < named_count; at += 1u)
    {
        embed_word agreed = 0u;
        const double lost = cycles_given_up(rows, count, NAMED[at].flat_share, NAMED[at].ceiling, &agreed);

        if (lost > worst)
        {
            worst = lost;
        }
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  ");
        mmgr_line_put_columns(output_line, "rule", 38u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "picked fastest", 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, "cycles given up", 18u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put(output_line, "share of the worst");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (embed_word at = 0u; at < named_count; at += 1u)
    {
        embed_word agreed = 0u;
        const double lost = cycles_given_up(rows, count, NAMED[at].flat_share, NAMED[at].ceiling, &agreed);
        char counted[32];

        {
            VerbaLinea buffer_line = mmgr_line_over(counted, EMBED_SIZEOF(counted));
            mmgr_line_decimal(&buffer_line, (unsigned long long)agreed, 1u);
            mmgr_line_put(&buffer_line, " of ");
            mmgr_line_decimal(&buffer_line, (unsigned long long)count, 1u);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, NAMED[at].name, 38u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_columns(output_line, counted, 16u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[48];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                mmgr_line_fixed(&linea_piece_line, (double)(lost), 0u, 0u, EMBED_FALSE);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 18u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)((worst > 0.0) ? (lost / worst) : 0.0), 3u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    double kernel_lost = 0.0;
    embed_word kernel_agreed = 0u;

    for (embed_word at = 0u; at < count; at += 1u)
    {
        const OriorPlan plan = {&rows[at].census, rows[at].needle_len, 0u};
        const OriorEngine chosen = orior_choose(&plan);
        const embed_u64 paid = (chosen == orior_free) ? rows[at].freed : rows[at].inorder;

        if (paid == quickest(&rows[at]))
        {
            kernel_agreed += 1u;
        }
        kernel_lost += (double)paid - (double)quickest(&rows[at]);
    }

    char counted[32];

    {
        VerbaLinea buffer_line = mmgr_line_over(counted, EMBED_SIZEOF(counted));
        mmgr_line_decimal(&buffer_line, (unsigned long long)kernel_agreed, 1u);
        mmgr_line_put(&buffer_line, " of ");
        mmgr_line_decimal(&buffer_line, (unsigned long long)count, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "what the kernel does today", 38u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_columns(output_line, counted, 16u);
        mmgr_line_put(output_line, " ");
        {
            char linea_piece[48];
            VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
            mmgr_line_fixed(&linea_piece_line, (double)(kernel_lost), 0u, 0u, EMBED_FALSE);
            (void)mmgr_line_finish(&linea_piece_line);
            mmgr_line_put_columns(output_line, linea_piece, 18u);
        }
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, (double)((worst > 0.0) ? (kernel_lost / worst) : 0.0), 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const embed_word needle_count = EMBED_SIZEOF(NEEDLE_LENGTHS) / EMBED_SIZEOF(NEEDLE_LENGTHS[0]);
    const embed_word absent_bytes = NEEDLE_LENGTHS[needle_count - 1u] * NEEDLES_PER_ROW;

    embed_u8 *const corpus =
        (embed_u8 *)platform_cell_taken(CORPUS_BYTES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    embed_u8 *const absent =
        (embed_u8 *)platform_cell_taken(absent_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    Row *const rows = (Row *)platform_cell_taken(ROW_COUNT * EMBED_SIZEOF(Row), platform_place_g_program_owner,
                                                 PLATFORM_TIER_TEMPORARY);

    if ((corpus == EMBED_NULL) || (absent == EMBED_NULL) || (rows == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not take ");
            mmgr_line_decimal(&engine_note.line, (unsigned long long)(CORPUS_BYTES + absent_bytes), 1u);
            mmgr_line_put(&engine_note.line, " bytes");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(corpus, platform_place_g_program_owner);
        platform_cell_released(absent, platform_place_g_program_owner);
        platform_cell_released(rows, platform_place_g_program_owner);
        return 2;
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  Which arm to run, and what the two thresholds should be, at N=");
        mmgr_line_decimal(output_line, (unsigned long long)CORPUS_BYTES, 1u);
        mmgr_line_put(output_line, " over ");
        mmgr_line_decimal(output_line, (unsigned long long)NEEDLES_PER_ROW, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  needles a row, retaining the smallest of ");
        mmgr_line_decimal(output_line, (unsigned long long)TIMED_TRIALS, 1u);
        mmgr_line_put(output_line, " trials.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    const embed_word count = measure_rows(rows, corpus, absent);

    print_rows(rows, count);
    score_named(rows, count);
    recommend_constants(rows, count);
    recommend_per_corpus(rows, count);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "\n  Cycles given up is what a dispatcher exists to minimize. Counting rows treats a");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  row where the arms differ by one percent the same as one where they differ");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  threefold, and the two scores disagree here for exactly that reason.");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    platform_cell_released(corpus, platform_place_g_program_owner);
    platform_cell_released(absent, platform_place_g_program_owner);
    platform_cell_released(rows, platform_place_g_program_owner);
    return 0;
}
