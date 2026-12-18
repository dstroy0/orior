// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// late.c: the late pass. A whole code fills a register, loads into it, and reads it as data after the longest stall,
// with no barrier on the load. Each thread stores what it read. A read that gives the fill word came before the load
// was back, and the load is late
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// The shape of a late question: the threads of a block, its blocks, and a case for each thread. A block is one warp,
// and each block of the eight starts on a multiprocessor with no load of the launch before it
#define KHW_LATE_THREADS 32u
#define KHW_LATE_BLOCKS 8u
#define KHW_LATE_CASES (KHW_LATE_THREADS * KHW_LATE_BLOCKS)

// the registers that a late question names, R0 to R11, as many as the codes of pairs past that the part answers. R0 and
// R1 take the load
#define KHW_LATE_REGISTERS 12u

// the word that R0 holds before the load. No address of the part has 1 as its low word
#define KHW_LATE_FILL 1u
#define KHW_LATE_FILL_TEXT "0x1"

// the texts of a late question, each a piece of its code: the head before the load, the load, and the tail after it
typedef enum
{
    KHW_LATE_HEAD,
    KHW_LATE_LOAD,
    KHW_LATE_TAIL,
    KHW_LATE_TEXTS
} KhwLateText;

// The forms of a late question around its load. R3 is the index of the thread over the launch. R0 holds the fill word
// before the load. R6 reads R0 as data right after the load, and R7 is 0. The store writes R6 and R7 to the record of
// the thread. The records start at the second parameter of the launch, 0x160 + 0x8, and each is sixteen bytes
static const KhwComposedForm s_late_forms[] = {
    {KHW_LATE_HEAD, "block_idx_x", {"R2"}, 1u},
    {KHW_LATE_HEAD, "block_dim_x", {"R3"}, 1u},
    {KHW_LATE_HEAD, "word_mul", {"R4", "R2", "R3"}, 3u},
    {KHW_LATE_HEAD, "thread_idx_x", {"R2"}, 1u},
    {KHW_LATE_HEAD, "word_add", {"R3", "R4", "R2"}, 3u},
    {KHW_LATE_HEAD, "word_set", {"R0", KHW_LATE_FILL_TEXT}, 2u},
    {KHW_LATE_TAIL, "word_add", {"R6", "R0", "RZ"}, 3u},
    {KHW_LATE_TAIL, "word_set", {"R7", "0x0"}, 2u},
    {KHW_LATE_TAIL, "parameter_load_word", {"R8", "0x8"}, 2u},
    {KHW_LATE_TAIL, "parameter_load_word", {"R9", "0xc"}, 2u},
    {KHW_LATE_TAIL, "word_set", {"R4", "0x10"}, 2u},
    {KHW_LATE_TAIL, "wide_mul_word_add", {"R10", "R3", "R4", "R8"}, 4u},
    {KHW_LATE_TAIL, "global_store_wide", {"R10", "0x0", "R6"}, 3u},
    {KHW_LATE_TAIL, "return", {NULL}, 0u},
};

#define KHW_LATE_FORMS (sizeof(s_late_forms) / sizeof(s_late_forms[0]))

// The loads that the pass asks, each a form of the ruleset with its arguments. Each writes R0 from the first parameter
// of the launch, an address, which no fill word equals
static const KhwComposedForm s_late_loads[] = {
    {KHW_LATE_LOAD, "parameter_load_wide", {"R0", "0x0"}, 2u},
};

#define KHW_LATE_LOADS (sizeof(s_late_loads) / sizeof(s_late_loads[0]))

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_late_piece[KHW_LATE_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_late_places[KHW_LATE_TEXTS];

// the code of a late question: its three texts, each at its bound
static unsigned char s_late_code[KHW_LATE_TEXTS * KHW_COMPOSED_PLACES * KHW_INSTRUCTION];

// The operation of the load text `text`, its first word, into `operation` of `room` bytes. The result is 1, or 0 where
// the text has no word or the word passes the room
static int khw_late_operation(const char *text, char *operation, size_t room)
{
    const size_t space =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    const size_t word = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[space],
                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
    if ((word == 0u) || (word >= room))
    {
        return 0;
    }
    VerbaLinea operation_line = mmgr_line_over(operation, room);
    mmgr_line_put_max(&operation_line, &text[space], word);
    const int fits = mmgr_line_ok(&operation_line);
    (void)mmgr_line_finish(&operation_line);
    return fits;
}

// 1 where the .ksc at `path` answers `operation` late: a row `run answers <late> late <operation> ...` whose answer is
// not 0
static int khw_late_answered(const char *path, const char *operation)
{
    static KscFile s_file;
    static KscRow s_row;
    char question[64];
    VerbaLinea question_line = mmgr_line_over(question, sizeof(question));
    mmgr_line_put(&question_line, "late ");
    mmgr_line_put(&question_line, operation);
    mmgr_line_ch(&question_line, ' ');
    if (!mmgr_line_ok(&question_line))
    {
        return 0;
    }
    (void)mmgr_line_finish(&question_line);
    int late = 0;
    ksc_read(&s_file, path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&s_file, &walk, at), "run", &s_row) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "answers", .ci = EMBED_FALSE) &&
            EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = question, .ci = EMBED_FALSE))
        {
            late = (s_row.value != 0ULL) ? 1 : late;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return late;
}

// Each instruction of the load piece set to stall the longest and to set no write barrier. A reader after the load
// then waits on nothing, and the stall is the most that the scheduler gives it
static void khw_late_unbarred(void)
{
    const unsigned long long stall = 0xfULL << (SASS_STALL_FIRST - 64u);
    const unsigned long long barrier = 7ULL << (SASS_WRITE_BARRIER_FIRST - 64u);
    for (unsigned int place = 0u; place < s_late_places[KHW_LATE_LOAD]; place += 1u)
    {
        unsigned char *const word = &s_late_piece[KHW_LATE_LOAD][(place * KHW_INSTRUCTION) + 8u];
        unsigned long long high = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &high, .src = word, .bytes = sizeof(high));
        high = (high & ~(stall | barrier)) | ((unsigned long long)SASS_STALL_MAX_LEN << (SASS_STALL_FIRST - 64u)) |
               ((unsigned long long)SASS_BARRIER_NONE << (SASS_WRITE_BARRIER_FIRST - 64u));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = &high, .bytes = sizeof(high));
    }
}

// The late question put for the operation `operation`: the head, the load and the tail, as one whole code. The count
// of reads that answered goes in `*reads`, and of those that gave the fill word in `*late`. The result is 1 where the
// part answered
static int khw_late_asked(const char *operation, unsigned int *late, unsigned int *reads)
{
    static RunQuestion s_late_question;
    static RunRows s_rows;
    unsigned int place = 0u;
    for (unsigned int text = 0u; text < KHW_LATE_TEXTS; text += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_late_code[place * KHW_INSTRUCTION], .src = s_late_piece[text],
                   .bytes = (size_t)s_late_places[text] * KHW_INSTRUCTION);
        place += s_late_places[text];
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_late_question, .bytes = sizeof(s_late_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_LATE_CASES, .val = 0);
    s_late_question.word = s_rows.word;
    s_late_question.answered = s_rows.answered;
    s_late_question.code = s_late_code;
    s_late_question.code_size = (unsigned long long)place * KHW_INSTRUCTION;
    s_late_question.registers = KHW_LATE_REGISTERS;
    // The code names up to R(KHW_LATE_REGISTERS - 1). The gate blocks it under rule 6 until the part answers the
    // reach, and its conference can admit it
    s_late_question.reach = KHW_LATE_REGISTERS;
    s_late_question.cases = KHW_LATE_CASES;
    s_late_question.place = RUN_PLACE_NONE;
    // The carrier reads the answer of the first launch, before the launch that it times. A timed question is never
    // answered from R
    s_late_question.launches = 1u;
    s_late_question.threads = KHW_LATE_THREADS;
    s_late_question.blocks = KHW_LATE_BLOCKS;
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_late_question);
    khw_round_printed(1u, before);
    *late = 0u;
    *reads = 0u;
    if (!answered)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_put(output_line, operation);
        mmgr_line_put(output_line, " not answered: ");
        mmgr_line_put(output_line, s_late_question.refused);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    for (unsigned int item = 0u; item < KHW_LATE_CASES; item += 1u)
    {
        const unsigned int word = (unsigned int)(s_rows.answered[item] & 0xffffffffULL);
        *reads += 1u;
        *late += (word == KHW_LATE_FILL) ? 1u : 0u;
    }
    return 1;
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `late <operation>`. The
// rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
static void khw_late_written(const char *path, const char *operation, const char *row)
{
    static KscFile s_file;
    char prefix[64];
    VerbaLinea prefix_line = mmgr_line_over(prefix, sizeof(prefix));
    mmgr_line_put(&prefix_line, "late ");
    mmgr_line_put(&prefix_line, operation);
    (void)mmgr_line_finish(&prefix_line);
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const char *const rows[1] = {row};
    const int written = ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", prefix, rows, 1u, who, &removed) &&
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
            mmgr_line_put(output_line, " late rows let go from ");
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

// The texts of the late question of the load `load` composed and assembled, with its operation in `operation` of
// `room` bytes. The result is 1, or 0 with the reason printed
static int khw_late_composed(const char *ruleset, size_t ruleset_size, const char *schema, size_t schema_size,
                             unsigned int load, char *operation, size_t room)
{
    static char s_texts[KHW_LATE_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    static KhwComposedForm s_forms[KHW_LATE_FORMS + 1u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_forms, .src = s_late_forms, .bytes = sizeof(s_late_forms));
    s_forms[KHW_LATE_FORMS] = s_late_loads[load];
    if (!khw_forms_composed(ruleset, ruleset_size, schema, schema_size, s_forms, (unsigned int)(KHW_LATE_FORMS + 1u),
                            s_texts, KHW_LATE_TEXTS) ||
        !khw_late_operation(s_texts[KHW_LATE_LOAD], operation, room))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_put(output_line, s_late_loads[load].name);
        mmgr_line_put(output_line, " composes no late question from the ruleset, and nothing is asked of it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    if (!khw_texts_assembled(s_texts, KHW_LATE_TEXTS, s_late_piece, s_late_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: the vendor's writer did not assemble the texts of ");
        mmgr_line_put(output_line, s_late_loads[load].name);
        mmgr_line_put(output_line, " (" ASSEMBLED_BLOB_REASON "), and nothing is asked of it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    khw_late_unbarred();
    return 1;
}

// The late questions put, one for each load that the .ksc at `path` does not answer late yet. Each answered question
// is a row of that .ksc: `run answers <late> late <operation> <reads>`, each number in hex as every run row writes it.
// The result is the count of rows
static unsigned int khw_late_queried(const char *path, const char *krs_path, const char *schema_path)
{
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " or ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " did not read, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    khw_plan_passed("late", (unsigned long long)KHW_LATE_LOADS);
    unsigned int rows = 0u;
    for (unsigned int load = 0u; load < KHW_LATE_LOADS; load += 1u)
    {
        char operation[SASS_MACHINE_TOKEN];
        unsigned int late = 0u;
        unsigned int reads = 0u;
        if (!khw_late_composed((const char *)ruleset, (size_t)ruleset_size, (const char *)schema, (size_t)schema_size,
                               load, operation, sizeof(operation)))
        {
            continue;
        }
        if (khw_late_answered(path, operation))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  late: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " answers ");
            mmgr_line_put(output_line, operation);
            mmgr_line_put(output_line, " late already, and it is not asked again");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
            continue;
        }
        if (!khw_late_asked(operation, &late, &reads))
        {
            continue;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  late: ");
            mmgr_line_put(output_line, operation);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, late, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, reads, 1u);
            mmgr_line_put(output_line, " reads before the load was back");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        char row[128];
        VerbaLinea row_line = mmgr_line_over(row, sizeof(row));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, late, 8u);
        mmgr_line_put(&row_line, " late ");
        mmgr_line_put(&row_line, operation);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_hex(&row_line, reads, 8u);
        (void)mmgr_line_finish(&row_line);
        khw_late_written(path, operation, row);
        rows += 1u;
    }
    return rows;
}

int khw_late_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The gate's file holds the kernel's places and every form of the machine file, as the stale pass puts them
    // (khw_stale_run). The writer assembles against it. After the questions, the working set goes back as the pass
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
    const unsigned int rows = khw_late_queried(ksc_path, krs_path, schema_path);
    run_channel_close();
    s_names = working;
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  late: ");
        mmgr_line_decimal(output_line, rows, 1u);
        mmgr_line_put(output_line, " question(s) answered, ");
        mmgr_line_decimal(output_line, named, 1u);
        mmgr_line_put(output_line, " form(s) of the machine file put in the gate's file, ");
        mmgr_line_decimal(output_line, s_query_count, 1u);
        mmgr_line_put(output_line, " queries; stored in ");
        mmgr_line_put(output_line, ksc_path);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}
