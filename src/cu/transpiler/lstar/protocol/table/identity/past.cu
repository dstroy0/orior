// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// past.cu: how far a container's code reaches past the highest register it names, walked at each count of registers
// that the container declares
#include "../../../../../../../includes/platform/platform.h"
#include "identity_internal.h"

// the chains the walk queries at max, and the first registers of a chain's sets at max
#define PAST_CHAINS 3u
#define PAST_FIRSTS 256u

// the places of the cases the walk goes over
static unsigned int s_past_places[RUN_CASES_MAX];

// The code of the chain `number` that the engine wrote from the first register `first`, into `code`. Every stall is
// the longest, `longest` in the field `stall`. The highest register that the fields `registers` name goes in `named`,
// R`highest` excepted. The engine files the set of a first register past 2 as <number>.first_<three digits>.bin. 1, or
// 0 where the run contains no code of the set
static int past_code_read(const char *engine, const char *number, unsigned int first, StallField stall,
                          unsigned long long longest, const StallField registers[3], unsigned int highest,
                          IdentityCode *code, unsigned int *named)
{
    char path[PLATFORM_PATH_BYTES];
    VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&path_line, engine);
    mmgr_line_ch(&path_line, '/');
    mmgr_line_put(&path_line, number);
    mmgr_line_put(&path_line,
                  (first == 2u) ? "" : ((first < 10u) ? ".first_00" : ((first < 100u) ? ".first_0" : ".first_")));
    if (first != 2u)
    {
        mmgr_line_decimal(&path_line, first, 1u);
    }
    mmgr_line_put(&path_line, ".bin");
    const unsigned char *binary = EMBED_NULL;
    unsigned long long size = 0ULL;
    if ((mmgr_line_finish(&path_line) == 0ULL) || !qry_member_file_blob(path, &binary, &size) || (size == 0ULL) ||
        !platform_array_counted(code, size))
    {
        return 0;
    }
    // the run's blob of a file is at max the buffer's bytes, which an embed_word counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code->cell, .src = binary, .bytes = (embed_word)size);
    *named = 0u;
    for (unsigned long long index = 0ULL; index < (code->count / 16ULL); index += 1ULL)
    {
        stall_bits_write(code, index, stall, longest);
        for (unsigned int field = 0u; field < 3u; field += 1u)
        {
            // a register number is below 2^32
            const unsigned int number_named = (unsigned int)stall_bits(code, index, registers[field]);
            *named = ((number_named != highest) && (number_named > *named)) ? number_named : *named;
        }
    }
    return 1;
}

// The rows of the counts `first` to `last` put in the .ksc at `ksc`. A count whose row, row_of[count], is EMBED_NULL
// has no answer of the walk, and it keeps the rows that it has. Each count is its own question, `register past
// <count>`. Thus a count that the walk does not answer keeps the row that another pass wrote (khw_reach_run). The rows
// let go go in the .krf beside the .ksc. The result is 1, or 0 where the .ksc did not read or write
static int past_rows_written(const char *ksc, unsigned int first, unsigned int last, const char *const *row_of)
{
    KscFile file = {};
    const Who who = WHO_HERE;
    char krf[1200];
    krf_path_beside(ksc, krf, EMBED_SIZEOF(krf));
    int written = ksc_read(&file, ksc);
    for (unsigned int count = first; written && (count <= last); count += 1u)
    {
        if (row_of[count] == EMBED_NULL)
        {
            continue;
        }
        char question[64];
        VerbaLinea question_line = mmgr_line_over(question, EMBED_SIZEOF(question));
        mmgr_line_put(&question_line, "register past ");
        mmgr_line_decimal(&question_line, count, 1u);
        (void)mmgr_line_finish(&question_line);
        const char *const rows[1] = {row_of[count]};
        KfileLineTable removed = {};
        written = ksc_rows_replaced_traced_by(&file, "run", question, rows, 1u, who, &removed);
        if (written && (removed.lines != 0u) &&
            !krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            walk_said("past", ": the rows let go could not be recorded in ", krf, "");
        }
        kfile_line_table_free(&removed);
    }
    written = written && ksc_write_by(&file, ksc, who);
    ksc_free(&file);
    return written;
}

// How far a container's code reaches, queried of the part at each count it declares (P11 Step 9, the fewest
// registers). A container that declares d registers gives code R0 through R(d - past) and no other. One past that
// faults the part with a register out of range (sass_machine.h, `register past <count>`). The past can differ from
// one count to the next.
//
// The engine writes each chain of ours again from each first register past 2, as a set (measuring_stick_engine.cpp).
// The chain at a higher first register names a higher register n, and the host computes the same answer for each.
// The walk takes the sets of up to three chains, with every stall the longest.
//
// The walk asks each count d, from one past the fewest registers that a set names, up to R(highest). At d it puts the
// chain that names n, from n = d - 1 downward. It stops at the first n where every chain answers alike with the host.
// The past at d is then d less n. A count where no n answers alike keeps no answer.
//
// The gate blocks a register past the reach that the .ksc gives at the question's count (rule 6). Each question
// carries the reach that it asks, and a conference admits it to the part (overseer_reach_admission). A count that
// faults the part ends its carrier, and the channel carries the questions before it again on a new one
// (run_channel.h).
//
// Each answered count goes to the .ksc as `run answers <past> register past <count>`. The rows replace the rows of the
// counts that the walk answers, and no other (past_rows_written). The run's blob past.txt contains every query with
// what came back
int identity_past(const char *engine, const char *answers, const char *ksc, const char *folder,
                  const char *const *carrier)
{
    static const char *const s_names[3] = {"rd", "ra", "rb"};
    StallField stall = {0u, 0u};
    StallField registers[3] = {{0u, 0u}, {0u, 0u}, {0u, 0u}};
    if (!walk_fields(ksc, "past", s_names, " gives no stall field or not every register field", &stall, registers))
    {
        return 1;
    }
    const unsigned long long longest = (1ULL << stall.bits) - 1ULL;
    // a register field is far below 32 bits, and its highest number below PAST_FIRSTS
    const unsigned int highest = (unsigned int)((1ULL << registers[0].bits) - 1ULL);
    if (highest >= PAST_FIRSTS)
    {
        walk_said("past", ": a register field names more registers than the walk holds", "", "");
        return 1;
    }
    HostAnswers host;
    if (!host_answers_read(answers, 1, &host))
    {
        walk_said("past", ": the pool cannot meet the host's answers", "", "");
        return 1;
    }
    IdentityCode code;
    identity_code_begun(&code, PLATFORM_TIER_TEMPORARY);
    // for each chain, the first register of the set that names each register n, 0 where no set names n
    static unsigned char s_first_of[PAST_CHAINS][PAST_FIRSTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_first_of, .bytes = EMBED_SIZEOF(s_first_of), .val = 0);
    const HostCases *chains[PAST_CHAINS] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    unsigned int chain_count = 0u;
    unsigned int fewest = highest;
    unsigned int most = 0u;
    for (unsigned long long entry_at = 0ULL; (entry_at < host.count) && (chain_count < PAST_CHAINS); entry_at += 1ULL)
    {
        const HostCases *const entry = &host.chain[entry_at];
        unsigned int named = 0u;
        unsigned int sets = 0u;
        for (unsigned int first = 2u;
             (first < PAST_FIRSTS) &&
             past_code_read(engine, entry->number.text, first, stall, longest, registers, highest, &code, &named);
             first += 1u)
        {
            // a first register is below PAST_FIRSTS, which an unsigned char counts
            s_first_of[chain_count][named] =
                (s_first_of[chain_count][named] == 0u) ? (unsigned char)first : s_first_of[chain_count][named];
            fewest = ((named != 0u) && (named < fewest)) ? named : fewest;
            most = (named > most) ? named : most;
            sets += (named != 0u) ? 1u : 0u;
        }
        chains[chain_count] = entry;
        chain_count += (sets != 0u) ? 1u : 0u;
    }
    if ((chain_count == 0u) || !run_channel_open(carrier, 60000000ULL))
    {
        walk_said("past", (chain_count == 0u) ? ": the engine wrote no set of a chain the host answers" : "", "", "");
        platform_array_ended(&code);
        host_answers_ended(&host);
        return 1;
    }
    record_open(ksc, "past");
    RunWritten table;
    run_written_begun(&table, identity_path_joined(folder, "/past.txt").text, 0);
    // a chain of ours contains no probe place, and the cross reads it whole (measuring_stick_query.c)
    static RunQuestion s_question;
    static RunRows s_question_rows;
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    s_question.place = RUN_PLACE_NONE;
    stall_cases(&s_question, s_past_places);
    unsigned long long queries = 0ULL;
    // the chain `chain` from the set that names R`named`. It declares `count` registers, has no timer, and runs in the
    // carrier's own block. The result is 1 where it answers alike with the host
    const auto declaring_alike = [&](unsigned int chain, unsigned int named, unsigned int count) -> int {
        unsigned int read_named = 0u;
        const unsigned int first = s_first_of[chain][named];
        if (!past_code_read(engine, chains[chain]->number.text, first, stall, longest, registers, highest, &code,
                            &read_named))
        {
            return 0;
        }
        // The question asks the reach of a code that names up to R(named). The gate blocks it under rule 6 until the
        // part answers the reach at its count, and its conference can admit it
        s_question.registers = count;
        s_question.reach = named + 1u;
        s_question.launches = 0u;
        const int alike = question_alike(&code, chains[chain], s_past_places, &s_question, &queries);
        VerbaLinea *const line = &table.text.line;
        mmgr_line_put(line, chains[chain]->number.text);
        mmgr_line_put(line, " from R");
        mmgr_line_decimal(line, first, 1u);
        mmgr_line_put(line, " names R");
        mmgr_line_decimal(line, named, 1u);
        mmgr_line_put(line, ", declaring ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, ": ");
        mmgr_line_put(line, alike ? "alike" : "apart");
        mmgr_line_put(line, alike ? "" : ", ");
        mmgr_line_put(line, alike ? "" : s_question.refused);
        mmgr_line_ch(line, '\n');
        return alike;
    };
    // the row of each count that the walk answers, by count, and EMBED_NULL at a count with no answer
    static char s_rows[PAST_FIRSTS][64];
    static const char *s_row_of[PAST_FIRSTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_row_of, .bytes = EMBED_SIZEOF(s_row_of), .val = 0);
    unsigned int rows = 0u;
    for (unsigned int count = fewest + 1u; count <= highest; count += 1u)
    {
        unsigned int reached = 0u;
        for (unsigned int named = ((count - 1u) < most) ? (count - 1u) : most; (reached == 0u) && (named >= fewest);
             named -= 1u)
        {
            int alike = 1;
            for (unsigned int chain = 0u; alike && (chain < chain_count); chain += 1u)
            {
                alike = (s_first_of[chain][named] != 0u) && declaring_alike(chain, named, count);
            }
            reached = alike ? named : 0u;
        }
        if (reached == 0u)
        {
            continue;
        }
        VerbaLinea row_line = mmgr_line_over(s_rows[count], EMBED_SIZEOF(s_rows[count]));
        mmgr_line_put(&row_line, "run answers ");
        mmgr_line_hex(&row_line, count - reached, 8u);
        mmgr_line_put(&row_line, " register past ");
        mmgr_line_decimal(&row_line, count, 1u);
        (void)mmgr_line_finish(&row_line);
        s_row_of[count] = s_rows[count];
        rows += 1u;
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  declaring ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, ": every chain answers alike naming R");
        mmgr_line_decimal(output_line, reached, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, count - reached, 1u);
        mmgr_line_put(output_line, " past");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_array_ended(&code);
    host_answers_ended(&host);
    if (!run_closed(&table))
    {
        walk_said("past", ": ", folder, "/past.txt could not be written");
    }
    run_written_ended(&table);
    run_channel_close();
    if (rows == 0u)
    {
        walk_said("past", ": no chain answers alike declaring any count, and no answer", "", "");
        return 1;
    }
    if (!past_rows_written(ksc, fewest + 1u, highest, s_row_of))
    {
        walk_said("past", ": ", ksc, " could not be written");
        return 1;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line,
                  "orior_klq_identity past: a container's code reaches past the highest register it names at ");
    mmgr_line_decimal(output_line, rows, 1u);
    mmgr_line_put(output_line, " counts, over ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries, written to ");
    mmgr_line_put(output_line, ksc);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
    return 0;
}
