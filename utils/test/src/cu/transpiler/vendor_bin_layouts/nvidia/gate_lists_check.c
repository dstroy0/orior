// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gate_lists_check.c: the lists of the gate, the gated encodings, and the encodings and reaches that a conference
// admitted
//
//   gated      The gate blocks an encoding of the gated list, whatever its scheduler bits. It blocks no encoding
//              that the list does not hold.
//
//   faulted    The faulted table comes in with the gated list, a line `<low> <high> <cause>` for each encoding. A
//              fault in the pass adds its encoding after the load.
//
//   admitted   Each line `lesson admitted * <low> <high>` of the lessons is an admitted encoding. The read passes over
//              every other line, and a second read replaces the first.
//
//   reach      Each line `lesson reach * <register> <registers>` of the same lessons admits each register up to that
//              one under that count declared, and no other. A reach admits no encoding.
//
//   time       The lists at the size of a turns pass: 11306 admitted lessons and as many gated lines. The check asks
//              each list as often as a pass of 4861 questions of 31 instructions does, and prints the time.
//
//     gate_lists_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe.h"

// the lines of the timed lists, and the asks of the time: 4861 questions of 31 instructions
#define CHECK_LIST_LINES 11306u
#define CHECK_ASKS (4861u * 31u)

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

// the encoding of place `place` of a timed list: two words that a multiplier spreads over their bits
static void check_encoding(unsigned int place, unsigned long long *low, unsigned long long *high)
{
    *low = ((unsigned long long)place * 0x9e3779b97f4a7c15ULL) | 0x2ULL;
    *high = ((unsigned long long)place * 0xc2b2ae3d27d4eb4fULL) & 0x000001ffffffffffULL;
}

// the lines of a timed list into `line`: a gated line `<low> <high>` for each place, or a lesson line where `lessons`
// is 1. The return is the count of bytes, or 0 where the text passes the room of the line
static embed_word check_list_written(VerbaLinea *line, int lessons)
{
    for (unsigned int place = 0u; place < CHECK_LIST_LINES; place += 1u)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        check_encoding(place, &low, &high);
        mmgr_line_put(line, lessons ? "lesson admitted * " : "");
        mmgr_line_hex(line, low, 16u);
        mmgr_line_put(line, " ");
        mmgr_line_hex(line, high, 16u);
        mmgr_line_put(line, "\n");
    }
    return mmgr_line_ok(line) ? line->at : 0u;
}

// The two lists at the size of a turns pass, asked CHECK_ASKS times each. Half the asks are encodings of the lists
// and half are not. The check prints the microseconds of each list
static void check_timed(void)
{
    const embed_word room = (embed_word)CHECK_LIST_LINES * 64u;
    char *const text = (char *)platform_cell_taken(room, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (text == EMBED_NULL)
    {
        check_that(0, "time: the text of the lists takes its memory");
        return;
    }
    VerbaLinea gated_line = mmgr_line_over(text, room);
    const embed_word gated_size = check_list_written(&gated_line, 0);
    check_that((gated_size != 0u) && cubin_safe_verdict_read(text, gated_size, EMBED_NULL, 0ULL),
               "time: the gated list reads");
    VerbaLinea lessons_line = mmgr_line_over(text, room);
    const embed_word lessons_size = check_list_written(&lessons_line, 1);
    check_that((lessons_size != 0u) && cubin_safe_admitted_read(text, lessons_size), "time: the lessons read");
    platform_cell_released(text, platform_place_g_program_owner);
    unsigned int gated_found = 0u;
    unsigned int admitted_found = 0u;
    const unsigned long long gated_began = platform_epoch_microseconds();
    for (unsigned int ask = 0u; ask < CHECK_ASKS; ask += 1u)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        check_encoding(ask % (CHECK_LIST_LINES * 2u), &low, &high);
        gated_found += cubin_safe_verdict_gated(low, high) ? 1u : 0u;
    }
    const unsigned long long admitted_began = platform_epoch_microseconds();
    for (unsigned int ask = 0u; ask < CHECK_ASKS; ask += 1u)
    {
        unsigned long long low = 0ULL;
        unsigned long long high = 0ULL;
        check_encoding(ask % (CHECK_LIST_LINES * 2u), &low, &high);
        admitted_found += cubin_safe_admitted(low, high) ? 1u : 0u;
    }
    const unsigned long long ended = platform_epoch_microseconds();
    // each place below the count of the lines is in the lists, and each place from there to twice it is not
    unsigned int expected = 0u;
    for (unsigned int ask = 0u; ask < CHECK_ASKS; ask += 1u)
    {
        expected += ((ask % (CHECK_LIST_LINES * 2u)) < CHECK_LIST_LINES) ? 1u : 0u;
    }
    check_that(gated_found == expected, "time: the gated list finds each of its encodings and no other");
    check_that(admitted_found == expected, "time: the admitted list finds each of its encodings and no other");
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  time: ");
    mmgr_line_decimal(output_line, CHECK_ASKS, 1u);
    mmgr_line_put(output_line, " asks of lists of ");
    mmgr_line_decimal(output_line, CHECK_LIST_LINES, 1u);
    mmgr_line_put(output_line, ": gated ");
    mmgr_line_decimal(output_line, admitted_began - gated_began, 1u);
    mmgr_line_put(output_line, " us, admitted ");
    mmgr_line_decimal(output_line, ended - admitted_began, 1u);
    mmgr_line_put(output_line, " us\n");
    platform_line_out_ended();
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static const char s_gated[] = "0000000700057212 03fff60007803cff\n"
                                  "000000070007720c 03ffde000bf020ff\n";
    static const char s_faulted[] = "8000000700077210 03ffde0007f1e1ff -\n";
    check_that(cubin_safe_verdict_read(s_gated, EMBED_SIZEOF(s_gated) - 1u, s_faulted, EMBED_SIZEOF(s_faulted) - 1u),
               "gated: the list reads, and the faulted table with it");
    check_that(cubin_safe_verdict_ready(), "gated: the verdict is ready");
    check_that(cubin_safe_verdict_gated(0x0000000700057212ULL, 0x03fff60007803cffULL), "gated: the first is blocked");
    check_that(cubin_safe_verdict_gated(0x0000000700057212ULL, 0x0000060007803cffULL),
               "gated: the first is blocked whatever its scheduler bits");
    check_that(cubin_safe_verdict_gated(0x000000070007720cULL, 0x03ffde000bf020ffULL), "gated: the second is blocked");
    check_that(!cubin_safe_verdict_gated(0x0000000700057210ULL, 0x03fff60007803cffULL),
               "gated: an encoding the list does not hold is not blocked");
    check_that(cubin_safe_verdict_gated(0x8000000700077210ULL, 0x03ffde0007f1e1ffULL),
               "faulted: an encoding of the table is blocked");
    static const char s_fault[] = "0000000500057212 03fff60007803cff\n";
    check_that(!cubin_safe_verdict_gated(0x0000000500057212ULL, 0x03fff60007803cffULL),
               "faulted: an encoding is not blocked before it faults");
    check_that(cubin_safe_verdict_added(s_fault, EMBED_SIZEOF(s_fault) - 1u), "faulted: a fault in the pass comes in");
    check_that(cubin_safe_verdict_gated(0x0000000500057212ULL, 0x03fff60007803cffULL),
               "faulted: a fault in the pass is blocked from then on");
    check_that(cubin_safe_verdict_gated(0x0000000700057212ULL, 0x03fff60007803cffULL),
               "faulted: the list keeps what it held before the fault");
    static const char s_lessons[] = "lesson refused * 0000000100000001 0000000000000001\n"
                                    "lesson admitted * 0000000200000002 0000000000000002\n"
                                    "a line of no lesson\n"
                                    "lesson admitted * 0000000300000003 0000000000000003\n";
    check_that(cubin_safe_admitted_read(s_lessons, EMBED_SIZEOF(s_lessons) - 1u), "admitted: the lessons read");
    check_that(cubin_safe_admitted(0x0000000200000002ULL, 0x0000000000000002ULL), "admitted: the first is admitted");
    check_that(cubin_safe_admitted(0x0000000300000003ULL, 0x0000000000000003ULL), "admitted: the second is admitted");
    check_that(!cubin_safe_admitted(0x0000000100000001ULL, 0x0000000000000001ULL),
               "admitted: a lesson that refused admits nothing");
    static const char s_lessons_after[] = "lesson admitted * 0000000400000004 0000000000000004\n";
    check_that(cubin_safe_admitted_read(s_lessons_after, EMBED_SIZEOF(s_lessons_after) - 1u),
               "admitted: a second read reads");
    check_that(!cubin_safe_admitted(0x0000000200000002ULL, 0x0000000000000002ULL),
               "admitted: a second read replaces the first");
    check_that(cubin_safe_admitted(0x0000000400000004ULL, 0x0000000000000004ULL), "admitted: the second read admits");
    static const char s_reaches[] = "lesson admitted * 0000000500000005 0000000000000005\n"
                                    "lesson reach * 0000000000000005 0000000000000006\n"
                                    "lesson reach * 0000000000000002 0000000000000004\n";
    check_that(cubin_safe_admitted_read(s_reaches, EMBED_SIZEOF(s_reaches) - 1u), "reach: the lessons read");
    check_that(cubin_safe_reach_admitted(6u, 5u), "reach: the highest register named under its count is admitted");
    check_that(cubin_safe_reach_admitted(6u, 0u), "reach: a register below the highest is admitted");
    check_that(!cubin_safe_reach_admitted(6u, 6u), "reach: a register past the highest named is not admitted");
    check_that(!cubin_safe_reach_admitted(7u, 5u), "reach: another count declared admits nothing");
    check_that(cubin_safe_reach_admitted(4u, 2u) && !cubin_safe_reach_admitted(4u, 3u),
               "reach: each count declared keeps its own highest register");
    check_that(!cubin_safe_admitted(0x0000000000000005ULL, 0x0000000000000006ULL),
               "reach: a reach admits no encoding past rule 3");
    check_that(cubin_safe_admitted(0x0000000500000005ULL, 0x0000000000000005ULL),
               "reach: the admitted encodings read beside the reaches");
    static const char s_no_reach[] = "lesson admitted * 0000000500000005 0000000000000005\n";
    check_that(cubin_safe_admitted_read(s_no_reach, EMBED_SIZEOF(s_no_reach) - 1u) &&
                   !cubin_safe_reach_admitted(6u, 5u),
               "reach: a second read with no reach admits none");
    check_timed();
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "gate_lists_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed\n");
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
