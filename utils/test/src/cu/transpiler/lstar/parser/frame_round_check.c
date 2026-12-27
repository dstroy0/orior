// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_round_check.c: the frame round of a pass that does not discover, khw_frame_round with `discover` 0, over a
// kernel of three places on the check's carrier (overseer_carrier frame). Place 0 holds the lane encoding and place 1
// holds the block encoding. The probe place, place 2, holds the exit encoding, and that is the unreached encoding.
//
//   kept     the round keeps the lane place and the block place, each as a form of the working set.
//
//   read     the call reads each variant of a round before it queries the fields of a form. The fields' rounds take
//            the rows of the round. A variant that the call reads after them reads the answers of the fields'
//            questions, and the block place does not stay.
//
//     frame_round_check <overseer_carrier>
//
// The channel puts every question in the run (qry_member.h). The check runs in a run of its own, QRY naming it
#include "../../../../../../../includes/platform/platform.h"
#include "../protocol/overseer_carrier.h"
#include "memoria_operor/memoria_operor.h"

// the source of the program itself, whose main has a name of its own here
#define program_main khw_learn_main
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/khw_learn.c"
#undef program_main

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

// the kernel of the check: the lane place, the block place, and the probe place with the unreached encoding
static void kernel_written(void)
{
    static const unsigned long long s_low[3] = {OVERSEER_CARRIER_LANE_LOW, OVERSEER_CARRIER_BLOCK_LOW,
                                                OVERSEER_CARRIER_EXIT_LOW};
    static const unsigned long long s_high[3] = {OVERSEER_CARRIER_LANE_HIGH, OVERSEER_CARRIER_BLOCK_HIGH,
                                                 OVERSEER_CARRIER_EXIT_HIGH};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_kernel_text, .bytes = EMBED_SIZEOF(s_kernel_text), .val = 0);
    for (unsigned int place = 0u; place < 3u; place += 1u)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_kernel_text[place * KHW_INSTRUCTION],
                         .val = s_low[place], .width = MMGR_ENDIAN_64);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                         .val = s_high[place], .width = MMGR_ENDIAN_64);
    }
    s_kernel_places = 3u;
    s_opening_places = 0u;
    s_probe_place = 2u;
    s_unreached_low = OVERSEER_CARRIER_EXIT_LOW;
    s_unreached_high = OVERSEER_CARRIER_EXIT_HIGH;
    s_registers = 8u;
}

int program_main(int argc, char **argv)
{
    check_that(argc >= 2, "frame: the check's carrier is named on the command line");
    if (argc >= 2)
    {
        const char *const framing[] = {argv[1], "frame",   "--gated", "gated.txt", "--pop",     argv[1],
                                       "pop",   "--cross", argv[1],   "cross",     "gated.txt", EMBED_NULL};
        check_that(run_channel_open(framing, 10000000ULL) == 1, "frame: the channel opens on the frame carrier");
        kernel_written();
        KhwAnswered probed_form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &probed_form, .bytes = EMBED_SIZEOF(probed_form), .val = 0);
        s_names = 0u;
        const unsigned int kept = khw_frame_round(&probed_form, 0);
        check_that((kept == 2u) && (s_names == 2u), "kept: the round keeps the lane place and the block place");
        check_that((s_names >= 1u) && (s_named[0].frame == (unsigned int)FRAME_LANE) &&
                       (s_named[0].low == OVERSEER_CARRIER_LANE_LOW) && (s_named[0].high == OVERSEER_CARRIER_LANE_HIGH),
                   "kept: the first form is the lane place, a lane");
        check_that((s_names >= 2u) && (s_named[1].frame == (unsigned int)FRAME_BLOCK) &&
                       (s_named[1].low == OVERSEER_CARRIER_BLOCK_LOW) &&
                       (s_named[1].high == OVERSEER_CARRIER_BLOCK_HIGH),
                   "read: the block place, read after the lane place's fields, stays a block");
        run_channel_close();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "frame_round_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
