// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// branch_pass.c: the branch pass (passes.h)
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "lines_written.h"
#include "memoria_operor/memoria_operor.h"
#include "passes.h"
#include "runs_cases.h"

// The branch pass. A whole code sets R0 to the first word and branches with no guard. The place after the
// branch sets R0 to the second word. Each thread stores R0. A branch that goes over that place leaves the first word,
// and a branch to that place leaves the second. Where both answers agree with the `measuring_stick`, the machine file
// takes the branch form, relation frame.branch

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
    {KHW_BRANCH_TAIL, "return", {EMBED_NULL}, 0u},
};

#define KHW_BRANCH_FORMS (EMBED_SIZEOF(s_branch_forms) / EMBED_SIZEOF(s_branch_forms[0]))

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_branch_piece[KHW_BRANCH_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_branch_places[KHW_BRANCH_TEXTS];

// the code of a branch question: its three texts at their bound, and the branch
static unsigned char s_branch_code[((KHW_BRANCH_TEXTS * KHW_COMPOSED_PLACES) + 1u) * KHW_INSTRUCTION];

// The branch question put with the distance `distance` in bytes. The code is whole: the head, the branch, the place
// that the branch can go over, and the tail. The count of reads that answered goes in `*reads`, and of those that gave
// the first word in `*taken`. The result is 1 where the part answered
static int khw_branch_asked(const KhwPassCfg *args, unsigned long long distance, unsigned int *taken,
                            unsigned int *reads)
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
                   .bytes = (embed_word)s_branch_places[text] * KHW_INSTRUCTION);
        place += s_branch_places[text];
        if (text == KHW_BRANCH_HEAD)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[place * KHW_INSTRUCTION], .src = &low,
                       .bytes = EMBED_SIZEOF(low));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_branch_code[(place * KHW_INSTRUCTION) + 8u], .src = &high,
                       .bytes = EMBED_SIZEOF(high));
            place += 1u;
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_branch_question, .bytes = EMBED_SIZEOF(s_branch_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = EMBED_SIZEOF(s_rows.word[0]) * KHW_BRANCH_CASES,
               .val = 0);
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
    *args->query_count += 1ULL;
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

// The texts of the branch question composed from the ruleset and assembled. The result is 1, or 0 with the reason
// printed
static int khw_branch_composed(const KhwPassCfg *args, const char *ruleset, embed_word ruleset_size, const char *schema,
                               embed_word schema_size)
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
    if (!khw_texts_assembled(args->writer_read, s_texts, KHW_BRANCH_TEXTS, s_branch_piece, s_branch_places))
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

unsigned int khw_branch_queried(const KhwPassCfg *args)
{
    *args->agreed = 0;
    const unsigned char *ruleset = EMBED_NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = EMBED_NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(args->krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(args->schema_path, &schema, &schema_size))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  branch: ");
        mmgr_line_put(output_line, args->krs_path);
        mmgr_line_put(output_line, " or ");
        mmgr_line_put(output_line, args->schema_path);
        mmgr_line_put(output_line, " did not read, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    if (!khw_branch_composed(args, (const char *)ruleset, (embed_word)ruleset_size, (const char *)schema,
                             (embed_word)schema_size))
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
        if (!khw_branch_asked(args, distances[at], &taken, &reads))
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
        VerbaLinea question_line = mmgr_line_over(question, EMBED_SIZEOF(question));
        mmgr_line_put(&question_line, "branch ");
        mmgr_line_hex(&question_line, distances[at], 8u);
        (void)mmgr_line_finish(&question_line);
        char row[128];
        VerbaLinea row_line = mmgr_line_over(row, EMBED_SIZEOF(row));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, taken, 8u);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_put(&row_line, question);
        mmgr_line_ch(&row_line, ' ');
        mmgr_line_hex(&row_line, reads, 8u);
        (void)mmgr_line_finish(&row_line);
        khw_branch_written(args->ksc_path, question, row);
        rows += 1u;
    }
    *args->agreed = (alike == 2u);
    return rows;
}

void khw_branch_form(KhwAnswered *form)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    khw_branch_word(0ULL, &low, &high);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = EMBED_SIZEOF(*form), .val = 0);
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
}
