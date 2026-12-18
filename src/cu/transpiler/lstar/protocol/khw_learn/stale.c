// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stale.c: the stale pass. Two blocks write a word each to the shared region and read the word of the other block. The
// pass counts the reads that come back before the other block wrote its word, through each load, over a delay. A
// question of two reads reads the word before the delay and after it. A question of one read reads it after the delay
// alone. The pass counts the stale reads of each block
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/parsers/who.h"
#include "../../../../../../includes/platform/platform.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// the shape of a stale question: the threads of a block, its two blocks and a case for each thread. Then the bytes of
// the shared region, a word of eight bytes for each block
#define KHW_STALE_THREADS 32u
#define KHW_STALE_BLOCKS 2u
#define KHW_STALE_CASES (KHW_STALE_THREADS * KHW_STALE_BLOCKS)
#define KHW_STALE_SHARED 16u

// the most counts of links that the pass puts
#define KHW_STALE_COUNTS 16u

// the questions at each count of links: each of the two loads with one read and with two reads
#define KHW_STALE_ASKS 4u

// The last count of links that the pass reaches by steps of 1. The part answers stale at 2 links and fresh at 4. Thus
// the pass asks each count up to 4, and doubles the count after it
#define KHW_STALE_STEPS 4u

// the two loads, by the names of their forms in the ruleset
static const char *const s_stale_load[2] = {"global_load_word", "global_load_constant_word"};

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_stale_piece[KHW_STALE_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_stale_places[KHW_STALE_TEXTS];

// the code of a stale question, at the bound of the code of a costs question
static unsigned char s_stale_code[(KHW_PLACES + KHW_COST_COPIES) * KHW_INSTRUCTION];

// The registers that a stale question declares. The code names up to R(KHW_STALE_REGISTERS - 1). At each count that it
// declares, a container reaches `register past <count>` registers less than that count, as the part answers (ksc.h).
// The pass reads that answer from the .ksc before its questions
static unsigned int s_stale_registers;

// the code of the text `text` put at the place `place` of the stale code. The result is the place after it
static unsigned int khw_stale_put(unsigned int place, unsigned int text)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_stale_code[place * KHW_INSTRUCTION], .src = s_stale_piece[text],
               .bytes = (size_t)s_stale_places[text] * KHW_INSTRUCTION);
    return place + s_stale_places[text];
}

// The places from the probe on that a stale question of `links` links composes. `twice` is 1 where it reads the word
// before the delay too
static unsigned int khw_stale_composed(unsigned int links, unsigned int twice)
{
    return s_stale_places[KHW_STALE_HEAD] + (twice * s_stale_places[KHW_STALE_FIRST]) +
           s_stale_places[KHW_STALE_START] + (links * s_stale_places[KHW_STALE_LINK]) +
           s_stale_places[KHW_STALE_SECOND];
}

// A stale question put: the head, the first read through the load `load` where `twice` is 1, the start, `links` links
// and the second read through the same load. The kernel's places come before the probe and after it. The count of
// reads that answered goes in `*reads`. Those that read the fill word go in `stale`, a count for each block. Those
// that read neither word go in `*other`. The result is 1 where the part answered
static int khw_stale_asked(unsigned int load, unsigned int links, unsigned int twice,
                           unsigned int stale[KHW_STALE_BLOCKS], unsigned int *reads, unsigned int *other)
{
    static RunQuestion s_stale_question;
    static RunRows s_rows;
    const unsigned int after = s_kernel_places - s_probe_place - 1u;
    const unsigned int first = (load == 0u) ? (unsigned int)KHW_STALE_FIRST : (unsigned int)KHW_STALE_FIRST_CONSTANT;
    const unsigned int second = (load == 0u) ? (unsigned int)KHW_STALE_SECOND : (unsigned int)KHW_STALE_SECOND_CONSTANT;
    khw_kernel_put(s_stale_code);
    unsigned int place = khw_stale_put(s_probe_place, KHW_STALE_HEAD);
    if (twice != 0u)
    {
        place = khw_stale_put(place, first);
    }
    place = khw_stale_put(place, KHW_STALE_START);
    for (unsigned int link = 0u; link < links; link += 1u)
    {
        place = khw_stale_put(place, KHW_STALE_LINK);
    }
    place = khw_stale_put(place, second);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_stale_code[place * KHW_INSTRUCTION],
               .src = &s_kernel_text[(s_probe_place + 1u) * KHW_INSTRUCTION], .bytes = (size_t)after * KHW_INSTRUCTION);
    place += after;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_stale_question, .bytes = sizeof(s_stale_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rows.word, .bytes = sizeof(s_rows.word[0]) * KHW_STALE_CASES, .val = 0);
    s_stale_question.word = s_rows.word;
    s_stale_question.answered = s_rows.answered;
    s_stale_question.code = s_stale_code;
    s_stale_question.code_size = (unsigned long long)place * KHW_INSTRUCTION;
    s_stale_question.registers = (s_registers > s_stale_registers) ? s_registers : s_stale_registers;
    s_stale_question.cases = KHW_STALE_CASES;
    s_stale_question.place = s_probe_place;
    s_stale_question.launches = 1u;
    s_stale_question.threads = KHW_STALE_THREADS;
    s_stale_question.blocks = KHW_STALE_BLOCKS;
    s_stale_question.shared_bytes = KHW_STALE_SHARED;
    s_stale_question.composed_places = khw_stale_composed(links, twice);
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_stale_question);
    khw_round_printed(1u, before);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stale, .bytes = sizeof(stale[0]) * KHW_STALE_BLOCKS, .val = 0);
    *reads = 0u;
    *other = 0u;
    if (!answered)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: ");
        mmgr_line_put(output_line, s_stale_load[load]);
        mmgr_line_put(output_line, " over ");
        mmgr_line_decimal(output_line, links, 1u);
        mmgr_line_put(output_line, " links, ");
        mmgr_line_decimal(output_line, twice + 1u, 1u);
        mmgr_line_put(output_line, " read(s), not answered: ");
        mmgr_line_put(output_line, s_stale_question.refused);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    // block b reads the word b + 1 of the other block: block 0 reads 2, and block 1 reads 1
    for (unsigned int item = 0u; item < KHW_STALE_CASES; item += 1u)
    {
        const unsigned int word = (unsigned int)(s_rows.answered[item] & 0xffffffffULL);
        const unsigned int block = item / KHW_STALE_THREADS;
        const unsigned int wanted = KHW_STALE_BLOCKS - block;
        *reads += 1u;
        stale[block] += (word == RUN_UNWRITTEN_WORD) ? 1u : 0u;
        *other += ((word != RUN_UNWRITTEN_WORD) && (word != wanted)) ? 1u : 0u;
    }
    return 1;
}

// The rows `rows`, `count` of them, put in the .ksc of the part at `path` in place of every stale row that it kept.
// The rows that the call lets go go in the .krf beside it, as khw_costs_queried records its own
static void khw_stale_written(const char *path, const char *const *rows, unsigned int count)
{
    static KscFile s_file;
    KfileLineTable removed = {0};
    const Who who = WHO_HERE;
    const int written = (count != 0u) && ksc_read(&s_file, path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", "stale", rows, count, who, &removed) &&
                        ksc_write_by(&s_file, path, who);
    if ((count != 0u) && !written)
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
            mmgr_line_put(output_line, " stale rows let go from ");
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

// The stale questions put. The counts of links go up by 1 from 0 to KHW_STALE_STEPS. Each count after that doubles the
// count before it. The last count is the most that fits in the code of a question of two reads. The pass stops after a
// count where no question reads a stale word.
//
// Each answered question is a row of the .ksc at `path`: `run answers <stale> stale <load> <links> <reads> <first>
// <stale 0> <stale 1>`. Its numbers are in hex, as in every run row. The result is the count of rows
static unsigned int khw_stale_queried(const char *path, const char *krs_path, const char *schema_path)
{
    static char s_texts[KHW_STALE_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    static char s_rows[KHW_STALE_COUNTS * KHW_STALE_ASKS][128];
    static const char *s_row[KHW_STALE_COUNTS * KHW_STALE_ASKS];
    const unsigned char *ruleset = NULL;
    unsigned long long ruleset_size = 0ULL;
    const unsigned char *schema = NULL;
    unsigned long long schema_size = 0ULL;
    if (!qry_member_file_blob(krs_path, &ruleset, &ruleset_size) ||
        !qry_member_file_blob(schema_path, &schema, &schema_size) ||
        !khw_stale_texts((const char *)ruleset, (size_t)ruleset_size, (const char *)schema, (size_t)schema_size,
                         s_texts))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: ");
        mmgr_line_put(output_line, krs_path);
        mmgr_line_put(output_line, " with the fixed registers of ");
        mmgr_line_put(output_line, schema_path);
        mmgr_line_put(output_line, " composes no stale question, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    if (!khw_texts_assembled(s_texts, KHW_STALE_TEXTS, s_stale_piece, s_stale_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: the vendor's writer did not assemble the texts (" ASSEMBLED_BLOB_REASON
                                   "), and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    // The question declares the least count that the part answered and whose code reaches R(KHW_STALE_REGISTERS - 1).
    // Where no answered count reaches it, the question declares only the registers that it names, and the gate holds
    // it (rule 6)
    const unsigned int reaching = run_channel_registers_reaching(KHW_STALE_REGISTERS - 1u);
    s_stale_registers = (reaching != 0u) ? reaching : KHW_STALE_REGISTERS;
    // the counts of links, each one whose question fits the code
    const unsigned int after = s_kernel_places - s_probe_place - 1u;
    unsigned int links[KHW_STALE_COUNTS];
    unsigned int counts = 0u;
    for (unsigned int count = 0u;
         (counts < KHW_STALE_COUNTS) &&
         ((s_probe_place + khw_stale_composed(count, 1u) + after) <= (KHW_PLACES + KHW_COST_COPIES));
         count = (count < KHW_STALE_STEPS) ? (count + 1u) : (count * 2u))
    {
        links[counts] = count;
        counts += 1u;
    }
    khw_plan_passed("stale", (unsigned long long)counts * KHW_STALE_ASKS);
    unsigned int rows = 0u;
    int fresh = 0;
    for (unsigned int each = 0u; (each < counts) && !fresh; each += 1u)
    {
        unsigned int answered = 0u;
        unsigned int stale_reads = 0u;
        for (unsigned int ask = 0u; ask < KHW_STALE_ASKS; ask += 1u)
        {
            // each load asked with one read, then with two
            const unsigned int load = ask / 2u;
            const unsigned int twice = ask % 2u;
            unsigned int stale[KHW_STALE_BLOCKS];
            unsigned int reads = 0u;
            unsigned int other = 0u;
            if (!khw_stale_asked(load, links[each], twice, stale, &reads, &other))
            {
                continue;
            }
            const unsigned int stale_all = stale[0] + stale[1];
            answered += 1u;
            stale_reads += stale_all;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  stale: ");
                mmgr_line_put(output_line, s_stale_load[load]);
                mmgr_line_put(output_line, " over ");
                mmgr_line_decimal(output_line, links[each], 1u);
                mmgr_line_put(output_line, " links, ");
                mmgr_line_decimal(output_line, twice + 1u, 1u);
                mmgr_line_put(output_line, " read(s), ");
                mmgr_line_decimal(output_line, stale_all, 1u);
                mmgr_line_put(output_line, " of ");
                mmgr_line_decimal(output_line, reads, 1u);
                mmgr_line_put(output_line, " reads stale (block 0 ");
                mmgr_line_decimal(output_line, stale[0], 1u);
                mmgr_line_put(output_line, ", block 1 ");
                mmgr_line_decimal(output_line, stale[1], 1u);
                mmgr_line_put(output_line, "), ");
                mmgr_line_decimal(output_line, other, 1u);
                mmgr_line_put(output_line, " of neither word");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            VerbaLinea row = mmgr_line_over(s_rows[rows], sizeof(s_rows[rows]));
            mmgr_line_put(&row, "run answers ");
            mmgr_line_hex(&row, stale_all, 8u);
            mmgr_line_put(&row, " stale ");
            mmgr_line_put(&row, s_stale_load[load]);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, links[each], 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, reads, 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, twice, 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, stale[0], 8u);
            mmgr_line_ch(&row, ' ');
            mmgr_line_hex(&row, stale[1], 8u);
            (void)mmgr_line_finish(&row);
            s_row[rows] = s_rows[rows];
            rows += 1u;
        }
        fresh = (answered == KHW_STALE_ASKS) && (stale_reads == 0u);
    }
    khw_stale_written(path, s_row, rows);
    return rows;
}

// the forms of the machine file that the pass keeps, put in the working set where it does not hold them. The gate's
// file then holds every form that a stale question names. The result is the count put in
static unsigned int khw_stale_forms_named(void)
{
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
    return named;
}

int khw_stale_run(const char *ksc_path, const char *krs_path, const char *schema_path)
{
    // The gate's file holds the kernel's places and every form of the machine file, and the writer assembles against
    // it. After the questions, the working set goes back as the pass read it. The writer then arranges the machine
    // file from it, as the costs pass leaves it
    const unsigned int working = s_names;
    const unsigned int named = khw_stale_forms_named();
    if (!khw_answers_written() || !khw_vendor_run("costs", KHW_FORMS_NAME))
    {
        s_names = working;
        run_channel_close();
        return 1;
    }
    const unsigned int rows = khw_stale_queried(ksc_path, krs_path, schema_path);
    run_channel_close();
    s_names = working;
    if (!khw_answers_written() || !khw_vendor_run("final", KHW_FORMS_NAME))
    {
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  stale: ");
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
