// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_interface_check.c: walks of queries put from inside the interface, checked against addresses whose answers are
// known
//
//     query_interface_check <query_walk>, run inside a run whose records the walk passes its lines to
//
// Address 0 is mapped in no process: a read there ends the asker on every host, and the walk reads that ending as
// the address's answer and goes on. On Windows the kernel maps a page at 0x7FFE0000 that every process reads and
// none may write. A put there ends the asker, a read answers, and two of its words are counters: the interrupt time
// at 0x8 and the system time at 0x14, each the low word of a count in hundred nanoseconds. That layout is the answer
// key here and is never read by the walk: the walk queries every word of the page's head whether it advances, and the
// check compares what came back against the key.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/query/query_interface.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

int program_main(int count_of_words, char **words)
{
    if (count_of_words != 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  query_interface_check <query_walk>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    EngineError error = {0};
    static Query s_answers[256];

    // three reads at address 0 and the two words after it: each ends its own probe
    QueryWalk nothing = {0};
    nothing.program = words[1];
    nothing.qualifier = QUERY_EQUALS;
    nothing.from = 0ULL;
    nothing.count = 3ULL;
    nothing.stride = 4ULL;
    nothing.limit_microseconds = 10000000ULL;
    const unsigned long long nothing_children = query_interface_walk(&nothing, s_answers, &error);
    check_that(nothing_children == 3ULL, "three addresses that end the asker take three probes");
    unsigned int nothing_ended = 0u;
    for (unsigned int number = 0u; number < 3u; number += 1u)
    {
        const Query *const answer = &s_answers[number];
        nothing_ended += ((answer->type == QUERY_ENDED) && (answer->fault == INTERFACE_FAULT_ADDRESS)) ? 1u : 0u;
    }
    check_that(nothing_ended == 3u, "a read at address 0 and the words after it ends the asker on an address fault");

#if defined(_WIN32)
    const unsigned long long page = 0x7ffe0000ULL;

    // the page reads in one probe: no read there ends the asker
    QueryWalk reads = nothing;
    reads.qualifier = QUERY_EQUALS;
    reads.from = page;
    reads.count = 64ULL;
    const unsigned long long reads_children = query_interface_walk(&reads, s_answers, &error);
    unsigned int reads_answered = 0u;
    for (unsigned int number = 0u; number < 64u; number += 1u)
    {
        reads_answered += (s_answers[number].type != QUERY_ENDED) ? 1u : 0u;
    }
    check_that((reads_children == 1ULL) && (reads_answered == 64u), "the shared page answers 64 reads in one probe");

    // a put there ends the asker, each address in its own probe
    QueryWalk puts = nothing;
    puts.qualifier = QUERY_RETAINS;
    puts.from = page;
    puts.count = 4ULL;
    const unsigned long long puts_children = query_interface_walk(&puts, s_answers, &error);
    unsigned int puts_ended = 0u;
    for (unsigned int number = 0u; number < 4u; number += 1u)
    {
        const Query *const answer = &s_answers[number];
        puts_ended += ((answer->type == QUERY_ENDED) && (answer->fault == INTERFACE_FAULT_ADDRESS)) ? 1u : 0u;
    }
    check_that((puts_children == 4ULL) && (puts_ended == 4u), "a put on the shared page ends the asker at each word");

    // which words of the page's head advance, queried for every one; a word is put until it advances or its turns run
    // out, and the turns outlast a clock interrupt
    QueryWalk counts = nothing;
    counts.qualifier = QUERY_ADVANCES;
    counts.from = page;
    counts.count = 16ULL;
    counts.turns = 0x2000000ULL;
    counts.limit_microseconds = 60000000ULL;
    const unsigned long long counts_children = query_interface_walk(&counts, s_answers, &error);
    check_that(counts_children == 1ULL, "querying whether the page's words advance ends no asker");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the shared page's head, words that advance:");
        platform_line_out_ended();
    }
    for (unsigned int number = 0u; number < 16u; number += 1u)
    {
        if (s_answers[number].bit == 1u)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " 0x");
            mmgr_line_hex(output_line, s_answers[number].address - page, 1u);
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    check_that(s_answers[2].bit == 1u, "the interrupt time's low word, at 0x8, advances");
    check_that(s_answers[5].bit == 1u, "the system time's low word, at 0x14, advances");
    check_that((s_answers[3].bit == 0u) && (s_answers[6].bit == 0u), "the high words beside them do not");
#else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  no shared page named to this test on this platform: the page checks are skipped");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
#endif

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  query interface: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
