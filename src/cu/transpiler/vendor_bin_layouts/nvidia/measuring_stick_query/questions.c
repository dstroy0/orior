// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// questions.c: the questions of the list, one to a line, each with its code from the run.
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "msq_internal.h"

// The questions of the list `list` of `list_size` bytes, in a cell that the process owns, and their count into
// `*question_count`. A line that the call cannot read, or whose code the run does not hold, gives no question. The
// return is EMBED_NULL where the pool gives no cell
MsqQuestion *msq_questions_read(const unsigned char *list, unsigned long long list_size, embed_word *question_count)
{
    // the count of the lines, a jump from each line end to the next
    embed_word lines = 0u;
    for (const unsigned char *end = (const unsigned char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = list,
                                                                      .bytes = (embed_word)list_size, .val = '\n');
         end != EMBED_NULL; end = (const unsigned char *)EMBED_CALL(
                                memor.chr, MemoriaCfg, .src = end + 1,
                                .bytes = (embed_word)(list_size - (unsigned long long)(end + 1 - list)), .val = '\n'))
    {
        lines += 1u;
    }
    // the program reads the questions once and keeps them for the whole run: the persistent tier
    MsqQuestion *const questions = (MsqQuestion *)platform_cell_cleared(
        lines + 1u, EMBED_SIZEOF(MsqQuestion), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (questions == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    *question_count = 0u;
    for (unsigned long long at = 0ULL; at < list_size;)
    {
        const unsigned char *const end = (const unsigned char *)EMBED_CALL(
            memor.chr, MemoriaCfg, .src = list + at, .bytes = (embed_word)(list_size - at), .val = '\n');
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - (list + at)) : (embed_word)(list_size - at);
        char line[1024];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put_max(&buffer_line, (const char *)(list + at), (embed_word)((int)length));
            (void)mmgr_line_finish(&buffer_line);
        }
        at += (unsigned long long)length + 1ULL;
        char code_name[256];
        char cases_name[256];
        char answers_name[256];
        unsigned int registers = 0u;
        unsigned long long probe_place = 0ULL;
        const char *read = line;
        if (!line_word(&read, code_name, EMBED_SIZEOF(code_name)) || !line_unsigned(&read, &registers) ||
            !line_word(&read, cases_name, EMBED_SIZEOF(cases_name)) ||
            !line_word(&read, answers_name, EMBED_SIZEOF(answers_name)) || !line_number(&read, 0, &probe_place))
        {
            continue;
        }
        char popped_name[300];
        msq_extension_put(answers_name, ".code", popped_name, EMBED_SIZEOF(popped_name));
        MsqQuestion *const question = &questions[*question_count];
        if (!qry_member_blob(popped_name, &question->code.bytes, &question->code.size, EMBED_NULL) ||
            (question->code.size == 0ULL))
        {
            continue;
        }
        msq_stem(answers_name, question->stem, EMBED_SIZEOF(question->stem));
        {
            VerbaLinea buffer_line = mmgr_line_over(question->code_name, EMBED_SIZEOF(question->code_name));
            mmgr_line_put(&buffer_line, code_name);
            (void)mmgr_line_finish(&buffer_line);
        }
        // the launches, then the bytes of a thread's case and of its record. A list line without them gives sizes of 0,
        // and the probe then reaches no memory. Then the shared bytes, the threads, the blocks and the composed places.
        // A list line without them gives a question with no shared region, and the probe alone
        unsigned int launches = 0u;
        unsigned int case_bytes = 0u;
        unsigned int record_bytes = 0u;
        if (line_unsigned(&read, &launches) && line_unsigned(&read, &case_bytes) && line_unsigned(&read, &record_bytes))
        {
            question->case_bytes = case_bytes;
            question->record_bytes = record_bytes;
        }
        unsigned int shared_bytes = 0u;
        unsigned int threads = 0u;
        unsigned int blocks = 0u;
        unsigned int composed_places = 0u;
        if (line_unsigned(&read, &shared_bytes) && line_unsigned(&read, &threads) && line_unsigned(&read, &blocks) &&
            line_unsigned(&read, &composed_places))
        {
            question->shared_bytes = shared_bytes;
            question->threads = threads;
            question->blocks = blocks;
            question->composed_places = composed_places;
        }
        question->place = probe_place;
        question->registers = registers;
        question->placed =
            (probe_place < (question->code.size / 16ULL)) && (((probe_place * 16ULL) + 16ULL) <= question->code.size);
        if (question->placed)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = question->word,
                       .src = question->code.bytes + (probe_place * 16ULL), .bytes = 16u);
        }
        *question_count += 1u;
    }
    return questions;
}
