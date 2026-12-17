// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_relation_check.c: the check holds the frame relations against what the teacher reads of them
// (frame_relation.h). It holds these:
//
// - names: the name of each relation, in its order.
// - answers: the answer of the host for each relation at a thread, from the launch and the case alone.
// - read at: the thread where the teacher reads the fields of a frame form. Its lane and its block differ, and both
//   are past 0.
// - places: the tuple places of each relation, with the destination where the relation writes one.
// - carrier: the words that the channel names for the fill and the block of the carrier. They are those of the
//   carrier.
//
//     frame_relation_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/frame_relation.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_run/cubin_run_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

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

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_that((FRAME_RELATION_COUNT == 9u) && (FRAME_ROUND_RELATIONS == 8u) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_BRANCH],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "branch", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_LANE],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "lane", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_BLOCK],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "block", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_LOAD],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "load", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_STORE],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "store", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_EXIT],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "exit", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_NUMBER],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "number", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_DIM],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "dim", .ci = EMBED_FALSE)) &&
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_frame_text[FRAME_PARAMETER],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "parameter", .ci = EMBED_FALSE)),
               "the nine relations are named in their order, and the frame round asks the eight before the branch");
    const unsigned int word[2] = {3u, 5u};
    unsigned long long answered = 0ULL;
    check_that(frame_answer(FRAME_LANE, 258u, word, 0ULL, &answered) && (answered == 2ULL),
               "the lane of thread 258 is 2 at a block of the carrier's size");
    check_that(frame_answer(FRAME_BLOCK, 258u, word, 0ULL, &answered) && (answered == 1ULL), "and its block 1");
    check_that(frame_answer(FRAME_LANE, 0u, word, 0ULL, &answered) && (answered == 0ULL) &&
                   frame_answer(FRAME_BLOCK, 255u, word, 0ULL, &answered) && (answered == 0ULL),
               "thread 0's lane and thread 255's block are 0");
    check_that(frame_answer(FRAME_LOAD, 7u, word, 0ULL, &answered) && (answered == 3ULL) &&
                   frame_answer(FRAME_LOAD, 7u, word, 1ULL, &answered) && (answered == 5ULL),
               "a load reads the case's first word or its second by its reading");
    check_that(
        frame_answer(FRAME_STORE, 7u, word, 1ULL, &answered) && (answered == (5ULL | (5ULL << 32u))),
        "a store leaves the second word's register in the record's second word, the first as the probe place found "
        "it");
    check_that(frame_answer(FRAME_EXIT, 7u, word, 0ULL, &answered) &&
                   (answered == (unsigned long long)RUN_UNWRITTEN_WORD),
               "an exit leaves the fill word");
    check_that(frame_answer(FRAME_NUMBER, 7u, word, 0x20ULL, &answered) && (answered == 0x20ULL),
               "a number is its reading on every case");
    check_that(frame_answer(FRAME_DIM, 7u, word, 0ULL, &answered) && (answered == RUN_THREADS_A_BLOCK) &&
                   frame_answer(FRAME_DIM, 258u, word, 0ULL, &answered) && (answered == RUN_THREADS_A_BLOCK),
               "the block size is the threads a block on every case");
    check_that(frame_answer(FRAME_PARAMETER, 7u, word, RUN_COUNT_PLACE, &answered) && (answered == FRAME_LAUNCHED) &&
                   frame_answer(FRAME_PARAMETER, 514u, word, RUN_COUNT_PLACE, &answered) &&
                   (answered == FRAME_LAUNCHED),
               "a parameter's word is the count the launch passes the kernel on every case");
    check_that((FRAME_LAUNCHED >= FRAME_CASES) && ((FRAME_LAUNCHED % RUN_THREADS_A_BLOCK) == 0u) &&
                   ((FRAME_LAUNCHED - FRAME_CASES) < RUN_THREADS_A_BLOCK),
               "and that count is the fewest whole blocks that give every frame case a thread");
    check_that(!frame_answer(FRAME_BRANCH, 7u, word, 0ULL, &answered) &&
                   !frame_answer(FRAME_RELATION_COUNT, 7u, word, 0ULL, &answered),
               "the branch has no answer of the host on a frame case, and no relation past the nine answers");
    check_that(((FRAME_READ_AT % RUN_THREADS_A_BLOCK) != (FRAME_READ_AT / RUN_THREADS_A_BLOCK)) &&
                   ((FRAME_READ_AT % RUN_THREADS_A_BLOCK) != 0u) && ((FRAME_READ_AT / RUN_THREADS_A_BLOCK) != 0u),
               "the thread the fields are read at has a lane and a block that differ, both past 0");
    check_that(FRAME_CASES > FRAME_READ_AT, "and the frame's cases reach it");
    check_that((frame_place_destination(FRAME_LANE) == 0u) && (frame_place_destination(FRAME_BLOCK) == 0u) &&
                   (frame_place_destination(FRAME_DIM) == 0u) && (frame_place_number(FRAME_DIM) == FRAME_PLACE_NONE) &&
                   (frame_place_destination(FRAME_NUMBER) == 1u) && (frame_place_destination(FRAME_LOAD) == 2u) &&
                   (frame_place_destination(FRAME_STORE) == FRAME_PLACE_NONE) &&
                   (frame_place_destination(FRAME_EXIT) == FRAME_PLACE_NONE) &&
                   (frame_place_destination(FRAME_PARAMETER) == 1u) && (frame_place_number(FRAME_PARAMETER) == 0u),
               "the destination's place is the tuple's last where the relation writes one");
    check_that((frame_place_address(FRAME_LOAD) == 0u) && (frame_place_address(FRAME_STORE) == FRAME_PLACE_NONE) &&
                   (frame_place_number(FRAME_NUMBER) == 0u) && (frame_place_number(FRAME_LOAD) == 1u) &&
                   (frame_place_number(FRAME_STORE) == 0u) && (frame_place_register(FRAME_STORE) == 1u) &&
                   (frame_place_guard(FRAME_EXIT) == 0u) && (frame_place_guard(FRAME_LANE) == FRAME_PLACE_NONE) &&
                   (frame_place_number(FRAME_BRANCH) == 0u) &&
                   (frame_place_destination(FRAME_BRANCH) == FRAME_PLACE_NONE) &&
                   (frame_place_guard(FRAME_BRANCH) == FRAME_PLACE_NONE),
               "the address, number, register and guard places are the relations', and the branch's distance is its "
               "one place");
    check_that((RUN_UNWRITTEN_WORD == CUBIN_RUN_FILL_WORD) && (RUN_THREADS_A_BLOCK == CUBIN_RUN_THREADS) &&
                   (RUN_COUNT_PLACE == CUBIN_RUN_COUNT_PLACE),
               "the channel's fill word, block and count's place are the carrier's own");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "frame_relation_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
