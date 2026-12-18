// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reach.c: the reach pass. A whole code of the fewest registers sets one register to a word, and each thread stores
// that word. The pass declares a count of registers and walks the register of the word down from the count. The
// highest register that answers the word is the reach of the count. The pass asks each count below the least count
// that the part answered
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// The shape of a reach question: one block of one warp, and a case for each thread
#define KHW_REACH_THREADS 32u
#define KHW_REACH_BLOCKS 1u
#define KHW_REACH_CASES (KHW_REACH_THREADS * KHW_REACH_BLOCKS)

// The word that each thread stores. No record of the part holds 5 before the launch
#define KHW_REACH_WORD 5ULL
#define KHW_REACH_WORD_TEXT "0x5"

// The highest register of the smallest code. R2 and R3 hold the address of the record, and R0 and R1 the stored pair.
// A code whose word goes in R(n) names R(n) for n past this register
#define KHW_REACH_LEAST 3u

// the one text of a reach question
#define KHW_REACH_TEXT 0u
#define KHW_REACH_TEXTS 1u

// The forms of a reach question before the word. R0 is the index of the thread. R2 and R3 take the address of the
// records from the second parameter of the launch, 0x160 + 0x8. Each record is sixteen bytes
static const KhwComposedForm s_reach_head[] = {
    {KHW_REACH_TEXT, "thread_idx_x", {"R0"}, 1u},
    {KHW_REACH_TEXT, "parameter_load_word", {"R2", "0x8"}, 2u},
    {KHW_REACH_TEXT, "parameter_load_word", {"R3", "0xc"}, 2u},
    {KHW_REACH_TEXT, "word_set", {"R1", "0x10"}, 2u},
    {KHW_REACH_TEXT, "wide_mul_word_add", {"R2", "R0", "R1", "R2"}, 4u},
};

// The forms after the word. R1 is 0, and the store writes R0 and R1 to the record of the thread
static const KhwComposedForm s_reach_tail[] = {
    {KHW_REACH_TEXT, "word_set", {"R1", "0x0"}, 2u},
    {KHW_REACH_TEXT, "global_store_wide", {"R2", "0x0", "R0"}, 3u},
    {KHW_REACH_TEXT, "return", {NULL}, 0u},
};

#define KHW_REACH_HEAD (sizeof(s_reach_head) / sizeof(s_reach_head[0]))
#define KHW_REACH_TAIL (sizeof(s_reach_tail) / sizeof(s_reach_tail[0]))
// the head, the two forms of the word, and the tail
#define KHW_REACH_FORMS (KHW_REACH_HEAD + 2u + KHW_REACH_TAIL)

// the code of the question as the vendor's writer assembled it, and its count of places
static unsigned char s_reach_piece[KHW_REACH_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_reach_places[KHW_REACH_TEXTS];

// The texts of the reach question whose word goes in R`named`, composed from the ruleset and assembled. Past
// KHW_REACH_LEAST, R`named` takes the word and R0 copies it. At KHW_REACH_LEAST, R0 takes the word. The result is 1,
// or 0 with the reason printed
static int khw_reach_composed(const char *ruleset, size_t ruleset_size, const char *schema, size_t schema_size,
                              unsigned int named)
{
    static char s_texts[KHW_REACH_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    static KhwComposedForm s_forms[KHW_REACH_FORMS];
    static char s_register[16];
    VerbaLinea register_line = mmgr_line_over(s_register, sizeof(s_register));
    mmgr_line_ch(&register_line, 'R');
    mmgr_line_decimal(&register_line, named, 1u);
    (void)mmgr_line_finish(&register_line);
    unsigned int forms = 0u;
    for (unsigned int at = 0u; at < KHW_REACH_HEAD; at += 1u)
    {
        s_forms[forms] = s_reach_head[at];
        forms += 1u;
    }
    const KhwComposedForm word_set = {KHW_REACH_TEXT, "word_set", {s_register, KHW_REACH_WORD_TEXT}, 2u};
    const KhwComposedForm word_copy = {KHW_REACH_TEXT, "word_add", {"R0", s_register, "RZ"}, 3u};
    const KhwComposedForm word_least = {KHW_REACH_TEXT, "word_set", {"R0", KHW_REACH_WORD_TEXT}, 2u};
    if (named > KHW_REACH_LEAST)
    {
        s_forms[forms] = word_set;
        s_forms[forms + 1u] = word_copy;
        forms += 2u;
    }
    else
    {
        s_forms[forms] = word_least;
        forms += 1u;
    }
    for (unsigned int at = 0u; at < KHW_REACH_TAIL; at += 1u)
    {
        s_forms[forms] = s_reach_tail[at];
        forms += 1u;
    }
    if (!khw_forms_composed(ruleset, ruleset_size, schema, schema_size, s_forms, forms, s_texts, KHW_REACH_TEXTS))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: the ruleset composes no reach question that names ");
        mmgr_line_put(output_line, s_register);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    if (!khw_texts_assembled(s_texts, KHW_REACH_TEXTS, s_reach_piece, s_reach_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: the vendor's writer did not assemble the question that names ");
        mmgr_line_put(output_line, s_register);
        mmgr_line_put(output_line, " (" ASSEMBLED_BLOB_REASON ")");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    return 1;
}

// The reach question put as composed. It declares `count` registers, and its code names up to R`named`. The result is
// 1 where the part answered and every thread stored the word
static int khw_reach_asked(unsigned int count, unsigned int named)
{
    static RunQuestion s_reach_question;
    static RunRows s_rows;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_reach_question, .bytes = sizeof(s_reach_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_REACH_CASES, .val = 0);
    s_reach_question.word = s_rows.word;
    s_reach_question.answered = s_rows.answered;
    s_reach_question.code = s_reach_piece[KHW_REACH_TEXT];
    s_reach_question.code_size = (unsigned long long)s_reach_places[KHW_REACH_TEXT] * KHW_INSTRUCTION;
    s_reach_question.registers = count;
    // The question asks the reach of a code that names up to R(named). The gate blocks it under rule 6 until the part
    // answers the reach at its count, and its conference can admit it
    s_reach_question.reach = named + 1u;
    s_reach_question.cases = KHW_REACH_CASES;
    s_reach_question.place = RUN_PLACE_NONE;
    s_reach_question.launches = 1u;
    s_reach_question.threads = KHW_REACH_THREADS;
    s_reach_question.blocks = KHW_REACH_BLOCKS;
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_reach_question);
    khw_round_printed(1u, before);
    unsigned int stored = 0u;
    for (unsigned int item = 0u; answered && (item < KHW_REACH_CASES); item += 1u)
    {
        stored += (s_rows.answered[item] == KHW_REACH_WORD) ? 1u : 0u;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  reach: declaring ");
    mmgr_line_decimal(output_line, count, 1u);
    mmgr_line_put(output_line, ", naming R");
    mmgr_line_decimal(output_line, named, 1u);
    mmgr_line_put(output_line, ": ");
    if (answered)
    {
        mmgr_line_decimal(output_line, stored, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, KHW_REACH_CASES, 1u);
        mmgr_line_put(output_line, " threads stored the word");
    }
    else
    {
        mmgr_line_put(output_line, "not answered: ");
        mmgr_line_put(output_line, s_reach_question.refused);
    }
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return answered && (stored == KHW_REACH_CASES);
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_branch_written records its own
static void khw_reach_written(const char *path, const char *question, const char *row)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", question, rows, 1u, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if (!written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(path, krf, sizeof(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " reach rows let go from ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
}

// The reach questions put at each count below `below`, from one past KHW_REACH_LEAST. At each count the register of
// the word walks down from one less than the count to KHW_REACH_LEAST. The first register that every thread answers
// is the highest that the count reaches. Each answered count is a row of the .ksc at `path`:
// `run answers <past> register past <count>`, the past in hex and the count in decimal, as pairs past writes it. The
// result is the count of rows
static unsigned int khw_reach_queried(const char *path, const char *krs_path, const char *schema_path,
                                      unsigned int below)
{
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " or ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " did not read, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    // each count asks at max one question for each register from KHW_REACH_LEAST to one less than the count
    unsigned long long planned = 0ULL;
    for (unsigned int count = KHW_REACH_LEAST + 1u; count < below; count += 1u)
    {
        planned += (unsigned long long)(count - KHW_REACH_LEAST);
    }
    khw_plan_passed("reach", planned);
    unsigned int rows = 0u;
    for (unsigned int count = KHW_REACH_LEAST + 1u; count < below; count += 1u)
    {
        unsigned int reached = 0u;
        for (unsigned int named = count - 1u; (reached == 0u) && (named >= KHW_REACH_LEAST); named -= 1u)
        {
            reached = (khw_reach_composed((const char *)ruleset, (size_t)ruleset_size, (const char *)schema,
                                          (size_t)schema_size, named) &&
                       khw_reach_asked(count, named))
                          ? named
                          : 0u;
        }
        if (reached == 0u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  reach: declaring ");
            mmgr_line_decimal(output_line, count, 1u);
            mmgr_line_put(output_line, ", no code of the pass answers, and the count keeps no answer");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
            continue;
        }
        char question[64];
        VerbaLinea question_line = mmgr_line_over(question, sizeof(question));
        mmgr_line_put(&question_line, "register past ");
        mmgr_line_decimal(&question_line, count, 1u);
        (void)mmgr_line_finish(&question_line);
        char row[128];
        VerbaLinea row_line = mmgr_line_over(row, sizeof(row));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, count - reached, 8u);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_put(&row_line, question);
        (void)mmgr_line_finish(&row_line);
        khw_reach_written(path, question, row);
        rows += 1u;
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: declaring ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " reaches R");
        mmgr_line_decimal(output_line, reached, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, count - reached, 1u);
        mmgr_line_put(output_line, " past");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return rows;
}

int khw_reach_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The least count that the part answered, as the channel read the .ksc. The pass asks each count below it. Where
    // the part answered no count, pairs past asks them first
    const unsigned int below = run_channel_registers_reaching(0u);
    if (below == 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  reach: ");
        mmgr_line_put(output_line, ksc_path);
        mmgr_line_put(output_line, " answers no count of registers, and pairs past asks them first");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        run_channel_close();
        return 1;
    }
    // The gate's file holds the kernel's places and every form of the machine file, as the branch pass puts them
    // (khw_branch_run). The writer assembles against it. After the questions, the working set goes back as the pass
    // read it
    const unsigned int working = s_names;
    unsigned int named = 0u;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while ((s_names < KHW_FORMS) && khw_form_kept_next(&at, &kept))
    {
        if (khw_named_already(kept.low, kept.high))
        {
            continue;
        }
        s_named[s_names] = kept;
        s_names += 1u;
        named += 1u;
    }
    if (!khw_answers_written() || !khw_vendor_run("costs", KHW_FORMS_NAME))
    {
        s_names = working;
        run_channel_close();
        return 1;
    }
    const unsigned int rows = khw_reach_queried(ksc_path, krs_path, schema_path, below);
    run_channel_close();
    s_names = working;
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  reach: ");
    mmgr_line_decimal(output_line, rows, 1u);
    mmgr_line_put(output_line, " count(s) below ");
    mmgr_line_decimal(output_line, below, 1u);
    mmgr_line_put(output_line, " answered, ");
    mmgr_line_decimal(output_line, named, 1u);
    mmgr_line_put(output_line, " form(s) of the machine file put in the gate's file, ");
    mmgr_line_decimal(output_line, s_query_count, 1u);
    mmgr_line_put(output_line, " queries; stored in ");
    mmgr_line_put(output_line, ksc_path);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}
