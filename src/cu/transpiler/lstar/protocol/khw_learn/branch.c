// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// branch.c: the branch pass. A whole code sets R0 to the first word and branches with no guard. The place after the
// branch sets R0 to the second word. Each thread stores R0. A branch that goes over that place leaves the first word,
// and a branch to that place leaves the second. Where both answers agree with the `measuring_stick`, the machine file
// takes the branch form, relation frame.branch
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// The shape of a branch question: the threads of a block, its blocks, and a case for each thread
#define KHW_BRANCH_THREADS 32u
#define KHW_BRANCH_BLOCKS 8u
#define KHW_BRANCH_CASES (KHW_BRANCH_THREADS * KHW_BRANCH_BLOCKS)

// the registers that a branch question names, R0 to R11, as many as a late question names
#define KHW_BRANCH_REGISTERS 12u

// the word that R0 holds before the branch, and the word that the place after the branch sets
#define KHW_BRANCH_BEFORE 2u
#define KHW_BRANCH_BEFORE_TEXT "0x2"
#define KHW_BRANCH_OVER 3u
#define KHW_BRANCH_OVER_TEXT "0x3"

// the texts of a branch question, each a piece of its code. They are the head before the branch, the place that the
// branch can go over, and the tail. The branch itself is no text. The pass writes its word from the self branch of the
// `measuring_stick`
typedef enum
{
    KHW_BRANCH_HEAD,
    KHW_BRANCH_SKIP,
    KHW_BRANCH_TAIL,
    KHW_BRANCH_TEXTS
} KhwBranchText;

// The forms of a branch question. R3 is the index of the thread over the launch. R0 holds the first word before the
// branch, and the place after the branch sets the second. The tail copies R0 to R6, and R7 is 0. The store writes R6
// and R7 to the record of the thread. The records start at the second parameter of the launch, 0x160 + 0x8, and each
// is sixteen bytes
static const KhwComposedForm s_branch_forms[] = {
    {KHW_BRANCH_HEAD, "block_idx_x", {"R2"}, 1u},
    {KHW_BRANCH_HEAD, "block_dim_x", {"R3"}, 1u},
    {KHW_BRANCH_HEAD, "word_mul", {"R4", "R2", "R3"}, 3u},
    {KHW_BRANCH_HEAD, "thread_idx_x", {"R2"}, 1u},
    {KHW_BRANCH_HEAD, "word_add", {"R3", "R4", "R2"}, 3u},
    {KHW_BRANCH_HEAD, "word_set", {"R0", KHW_BRANCH_BEFORE_TEXT}, 2u},
    {KHW_BRANCH_SKIP, "word_set", {"R0", KHW_BRANCH_OVER_TEXT}, 2u},
    {KHW_BRANCH_TAIL, "word_add", {"R6", "R0", "RZ"}, 3u},
    {KHW_BRANCH_TAIL, "word_set", {"R7", "0x0"}, 2u},
    {KHW_BRANCH_TAIL, "parameter_load_word", {"R8", "0x8"}, 2u},
    {KHW_BRANCH_TAIL, "parameter_load_word", {"R9", "0xc"}, 2u},
    {KHW_BRANCH_TAIL, "word_set", {"R4", "0x10"}, 2u},
    {KHW_BRANCH_TAIL, "wide_mul_word_add", {"R10", "R3", "R4", "R8"}, 4u},
    {KHW_BRANCH_TAIL, "global_store_wide", {"R10", "0x0", "R6"}, 3u},
    {KHW_BRANCH_TAIL, "return", {NULL}, 0u},
};

#define KHW_BRANCH_FORMS (sizeof(s_branch_forms) / sizeof(s_branch_forms[0]))

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_branch_piece[KHW_BRANCH_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_branch_places[KHW_BRANCH_TEXTS];

// the code of a branch question: its three texts at their bound, and the branch
static unsigned char s_branch_code[((KHW_BRANCH_TEXTS * KHW_COMPOSED_PLACES) + 1u) * KHW_INSTRUCTION];

// The branch word with the distance `distance` in bytes, through `low` and `high`. It is the self branch of the
// `measuring_stick` with its distance set. Its schedule is that of a safe word: the longest stall, no yield, no
// barrier, a wait on every barrier, and no reuse
static void khw_branch_word(unsigned long long distance, unsigned long long *low, unsigned long long *high)
{
    const unsigned long long steps =
        (distance / (unsigned long long)SASS_BRANCH_STEP) & ((1ULL << SASS_BRANCH_BITS) - 1ULL);
    const unsigned long long low_bits = ~0ULL << SASS_BRANCH_FIRST;
    const unsigned long long high_bits = (1ULL << (SASS_BRANCH_FIRST + SASS_BRANCH_BITS - 64u)) - 1ULL;
    const unsigned long long schedule = ~0ULL << (SASS_STALL_FIRST - 64u);
    *low = (CUBIN_BRANCH_STICK_LOW & ~low_bits) | (steps << SASS_BRANCH_FIRST);
    *high = (CUBIN_BRANCH_STICK_HIGH & ~(high_bits | schedule)) | (steps >> (64u - SASS_BRANCH_FIRST)) |
            ((unsigned long long)SASS_STALL_MAX_LEN << (SASS_STALL_FIRST - 64u)) |
            ((unsigned long long)SASS_BARRIER_NONE << (SASS_WRITE_BARRIER_FIRST - 64u)) |
            ((unsigned long long)SASS_BARRIER_NONE << (SASS_READ_BARRIER_FIRST - 64u)) |
            ((unsigned long long)SASS_WAIT_EVERY << (SASS_WAIT_FIRST - 64u));
}

// The branch question put with the distance `distance` in bytes. The code is whole: the head, the branch, the place
// that the branch can go over, and the tail. The count of reads that answered goes in `*reads`, and of those that gave
// the first word in `*taken`. The result is 1 where the part answered
static int khw_branch_asked(unsigned long long distance, unsigned int *taken, unsigned int *reads)
{
    static RunQuestion s_branch_question;
    static RunRows s_rows;
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    khw_branch_word(distance, &low, &high);
    unsigned int place = 0u;
    for (unsigned int text = 0u; text < KHW_BRANCH_TEXTS; text += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[place * KHW_INSTRUCTION], .src = s_branch_piece[text],
                   .bytes = (size_t)s_branch_places[text] * KHW_INSTRUCTION);
        place += s_branch_places[text];
        if (text == KHW_BRANCH_HEAD)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[place * KHW_INSTRUCTION], .src = &low,
                       .bytes = sizeof(low));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[(place * KHW_INSTRUCTION) + 8u], .src = &high,
                       .bytes = sizeof(high));
            place += 1u;
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_branch_question, .bytes = sizeof(s_branch_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_BRANCH_CASES, .val = 0);
    s_branch_question.word = s_rows.word;
    s_branch_question.answered = s_rows.answered;
    s_branch_question.code = s_branch_code;
    s_branch_question.code_size = (unsigned long long)place * KHW_INSTRUCTION;
    s_branch_question.registers = KHW_BRANCH_REGISTERS;
    // The code names up to R(KHW_BRANCH_REGISTERS - 1). The gate blocks it under rule 6 until the part answers the
    // reach, and its conference can admit it
    s_branch_question.reach = KHW_BRANCH_REGISTERS;
    s_branch_question.cases = KHW_BRANCH_CASES;
    s_branch_question.place = RUN_PLACE_NONE;
    s_branch_question.launches = 1u;
    s_branch_question.threads = KHW_BRANCH_THREADS;
    s_branch_question.blocks = KHW_BRANCH_BLOCKS;
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_branch_question);
    khw_round_printed(1u, before);
    *taken = 0u;
    *reads = 0u;
    if (!answered)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: distance 0x");
        mmgr_line_hex(output_line, distance, 1u);
        mmgr_line_put(output_line, " not answered: ");
        mmgr_line_put(output_line, s_branch_question.refused);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    for (unsigned int item = 0u; item < KHW_BRANCH_CASES; item += 1u)
    {
        // Explicit cast keeps the low word of the record, the word that the thread stored from R0
        const unsigned int word = (unsigned int)(s_rows.answered[item] & 0xffffffffULL);
        *reads += 1u;
        *taken += (word == KHW_BRANCH_BEFORE) ? 1u : 0u;
    }
    return 1;
}

// The row `row` put in the .ksc of the part at `path` in place of every row of the question `question`. The rows that
// the call lets go go in the .krf beside it, as khw_late_written records its own
static void khw_branch_written(const char *path, const char *question, const char *row)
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
            mmgr_line_put(output_line, " branch rows let go from ");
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

// The texts of the branch question composed from the ruleset and assembled. The result is 1, or 0 with the reason
// printed
static int khw_branch_composed(const char *ruleset, size_t ruleset_size, const char *schema, size_t schema_size)
{
    static char s_texts[KHW_BRANCH_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    if (!khw_forms_composed(ruleset, ruleset_size, schema, schema_size, s_branch_forms, (unsigned int)KHW_BRANCH_FORMS,
                            s_texts, KHW_BRANCH_TEXTS))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: the ruleset composes no branch question, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    if (!khw_texts_assembled(s_texts, KHW_BRANCH_TEXTS, s_branch_piece, s_branch_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: the vendor's writer did not assemble the texts (" ASSEMBLED_BLOB_REASON
                                   "), and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    return 1;
}

// The branch questions put: a distance of 0, and a distance over the place after the branch. Each answered question
// is a row of the .ksc at `path`: `run answers <taken> branch <distance> <reads>`, each number in hex as every run row
// writes it. The result is the count of rows. `*agreed` is 1 where both questions answered as the `measuring_stick`
// says. At a distance of 0, no read gives the first word. At the distance over the place, every read gives it
static unsigned int khw_branch_queried(const char *path, const char *krs_path, const char *schema_path, int *agreed)
{
    *agreed = 0;
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " or ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " did not read, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    if (!khw_branch_composed((const char *)ruleset, (size_t)ruleset_size, (const char *)schema, (size_t)schema_size))
    {
        return 0u;
    }
    // the distance that goes to the place after the branch, and the distance that goes over that place
    const unsigned long long distances[2] = {0ULL,
                                             (unsigned long long)s_branch_places[KHW_BRANCH_SKIP] * KHW_INSTRUCTION};
    khw_plan_passed("branch", 2ULL);
    unsigned int rows = 0u;
    unsigned int alike = 0u;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        unsigned int taken = 0u;
        unsigned int reads = 0u;
        if (!khw_branch_asked(distances[at], &taken, &reads))
        {
            continue;
        }
        alike += ((reads == KHW_BRANCH_CASES) && (taken == ((at == 0u) ? 0u : reads))) ? 1u : 0u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  branch: distance 0x");
            mmgr_line_hex(output_line, distances[at], 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, taken, 1u);
            mmgr_line_put(output_line, " of ");
            mmgr_line_decimal(output_line, reads, 1u);
            mmgr_line_put(output_line, " reads went over the place after the branch");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        char question[64];
        VerbaLinea question_line = mmgr_line_over(question, sizeof(question));
        mmgr_line_put(&question_line, "branch ");
        mmgr_line_hex(&question_line, distances[at], 8u);
        (void)mmgr_line_finish(&question_line);
        char row[128];
        VerbaLinea row_line = mmgr_line_over(row, sizeof(row));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, taken, 8u);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_put(&row_line, question);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_hex(&row_line, reads, 8u);
        (void)mmgr_line_finish(&row_line);
        khw_branch_written(path, question, row);
        rows += 1u;
    }
    *agreed = (alike == 2u);
    return rows;
}

// The branch form put in the working set, for the final mode to write into the machine file. It is the branch word at
// a distance of 0, as the part ran it. Its one run is the distance, from bit SASS_BRANCH_FIRST, at its place in the
// tuple of the branch. The text of the form is then `BRA 0x0`. The result is 1 where the working set holds the form
static int khw_branch_named(void)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    khw_branch_word(0ULL, &low, &high);
    if (khw_named_already(low, high))
    {
        return 1;
    }
    if (s_names >= KHW_FORMS)
    {
        return 0;
    }
    KhwAnswered *const form = &s_named[s_names];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = sizeof(*form), .val = 0);
    form->low = low;
    form->high = high;
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_BRANCH;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->runs = 1u;
    form->first[0] = SASS_BRANCH_FIRST;
    form->last[0] = SASS_BRANCH_FIRST + SASS_BRANCH_BITS - 1u;
    form->place[0] = frame_place_number((unsigned int)FRAME_BRANCH);
    form->type[0] = KHW_TYPE_IMMEDIATE;
    form->survivors = 1u;
    form->phase = KHW_PHASE_CLASSIFIED;
    s_names += 1u;
    return 1;
}

int khw_branch_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The gate's file holds the kernel's places and every form of the machine file, as the late pass puts them
    // (khw_late_run). The writer assembles against it. After the questions, the working set goes back as the pass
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
    int agreed = 0;
    const unsigned int rows = khw_branch_queried(ksc_path, krs_path, schema_path, &agreed);
    run_channel_close();
    s_names = working;
    // where the part answered as the `measuring_stick` says, the final mode writes the branch form
    const int put = agreed && khw_branch_named();
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: ");
        mmgr_line_decimal(output_line, rows, 1u);
        mmgr_line_put(output_line, " question(s) answered, ");
        mmgr_line_put(output_line, put ? "the branch form written as frame.branch, "
                                       : "no branch form written, the answers not those of the stick, ");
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
