// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// halted_round_check.c: the fields of a frame form, queried on a channel that halts after `starts` starts of the
// check's carrier (overseer_carrier frame_halt). The form is the lane encoding at the probe place. A round after the
// halt reaches no part, and the pass keeps what the rounds before it left.
//
//   turns      with 1 start, the carrier answers the turn case and halts before the turns. The form stays
//              discovered with no run, and a later pass turns it again.
//
//   registers  with 2 starts, the carrier answers the turn case and the turns, and halts before the register rounds.
//              The form stays turned with the runs that its turns found, and a later pass reads its registers again.
//
//     halted_round_check <overseer_carrier> 1|2
//
// The channel puts every question in the run (qry_member.h). The check runs in a run of its own, QRY naming it
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/teacher/run_channel/run_channel_internal.h"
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
    check_that(argc == 3, "halted: the check's carrier and its starts are named on the command line");
    unsigned int starts = 0u;
    PlatformFields scanned;
    if ((argc == 3) && platform_fields_text(&scanned, argv[2]) && platform_field_u32(&scanned, &starts) &&
        ((starts == 1u) || (starts == 2u)))
    {
        const char *const halting[] = {argv[1], "frame_halt", argv[2], "--gated", "gated.txt", "--pop",   argv[1],
                                       "pop",   "--cross",    argv[1], "cross",   "gated.txt", EMBED_NULL};
        check_that(run_channel_open(halting, 10000000ULL) == 1, "halted: the channel opens on the halting carrier");
        kernel_written();
        KhwAnswered form;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = EMBED_SIZEOF(form), .val = 0);
        form.low = OVERSEER_CARRIER_LANE_LOW;
        form.high = OVERSEER_CARRIER_LANE_HIGH;
        form.anchor = (unsigned int)LADDER_ANCHOR_COUNT;
        form.frame = (unsigned int)FRAME_LANE;
        form.wide = (unsigned int)WIDE_RELATION_COUNT;
        form.phase = KHW_PHASE_DISCOVERED;
        khw_fields_queried(&form);
        run_channel_close();
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the lane form after ");
            mmgr_line_decimal(output_line, starts, 1u);
            mmgr_line_put(output_line, " start(s): phase ");
            mmgr_line_decimal(output_line, form.phase, 1u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, form.runs, 1u);
            mmgr_line_put(output_line, " run(s)");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        check_that(run_channel_on_line() != 0ULL, "halted: the carrier put its panic on the line");
        if (starts == 1u)
        {
            check_that((form.phase == KHW_PHASE_DISCOVERED) && (form.runs == 0u),
                       "turns: a form whose turns the halt stopped stays discovered with no run");
        }
        else
        {
            check_that((form.phase == KHW_PHASE_TURNED) && (form.runs != 0u),
                       "registers: a form whose register rounds the halt stopped stays turned with its runs");
        }
    }
    else
    {
        check_that(0, "halted: the starts are 1 or 2");
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "halted_round_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
