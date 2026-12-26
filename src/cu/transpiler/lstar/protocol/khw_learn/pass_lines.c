// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pass_lines.c: the console lines of the passes of khw_learn.c (pass_lines.h)
#include "pass_lines.h"
#include "../../../../../../includes/platform/platform.h"
#include "verba_scribo/verba_scribo.h"

// the end of a line, and the line out
static void khw_line_ended(VerbaLinea *line)
{
    mmgr_line_ch(line, '\n');
    platform_line_out_ended();
}

// one line that holds the text `text` alone
static void khw_text_printed(const char *text)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, text);
    khw_line_ended(output_line);
}

void khw_reach_unanswered_printed(const char *path)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  ");
    mmgr_line_put(output_line, path);
    mmgr_line_put(output_line,
                  " contains no answer of how far a container's code reaches: a register refusal stays refused");
    khw_line_ended(output_line);
}

void khw_reach_none_printed(const char *path)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  reach: ");
    mmgr_line_put(output_line, path);
    mmgr_line_put(output_line, " answers no count of registers, and pairs past asks them first");
    khw_line_ended(output_line);
}

void khw_position_past_printed(unsigned int place, unsigned int places)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  khw_write: the probe place ");
    mmgr_line_decimal(output_line, place, 1u);
    mmgr_line_put(output_line, " is past the kernel's ");
    mmgr_line_decimal(output_line, places, 1u);
    mmgr_line_put(output_line, " places");
    khw_line_ended(output_line);
}

void khw_enumerated_printed(unsigned int place, int learned, unsigned long long queries)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  enumerated the probe place ");
    mmgr_line_decimal(output_line, place, 1u);
    mmgr_line_put(output_line, "'s questions off the part");
    mmgr_line_put(output_line, learned ? " from the forms a prior run learned" : "");
    mmgr_line_put(output_line, ", ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries");
    khw_line_ended(output_line);
}

void khw_no_probe_place_printed(void)
{
    khw_text_printed("  khw_write: no probe place was found, and nothing was queried of a form");
}

void khw_no_place_answered_printed(void)
{
    khw_text_printed(
        "  khw_write: no place of the kernel answered as the probe place, and nothing was queried of a form");
}

void khw_set_folded_printed(unsigned int read, unsigned int kept)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  the working set: ");
    mmgr_line_decimal(output_line, read, 1u);
    mmgr_line_put(output_line, " forms read, ");
    mmgr_line_decimal(output_line, read - kept, 1u);
    mmgr_line_put(output_line, " let go, each an encoding of a form the set contains");
    khw_line_ended(output_line);
}

void khw_set_copies_printed(unsigned int copies)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  the working set: ");
    mmgr_line_decimal(output_line, copies, 1u);
    mmgr_line_put(output_line, " copy form(s) of a key that writes a predicate let go");
    khw_line_ended(output_line);
}

void khw_probe_place_printed(unsigned int place, unsigned int places, int seeded)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  the probe place: place ");
    mmgr_line_decimal(output_line, place, 1u);
    mmgr_line_put(output_line, " of ");
    mmgr_line_decimal(output_line, places, 1u);
    mmgr_line_put(output_line, ", at 0x");
    mmgr_line_hex(output_line, place * KHW_INSTRUCTION, 1u);
    mmgr_line_put(output_line, seeded ? "; the kernel's form seeded, its turns await a cross-check" : "");
    khw_line_ended(output_line);
}

void khw_frames_discovered_printed(unsigned int framed, int classified)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  the frame round: ");
    mmgr_line_put(output_line, classified ? "" : "the probe place's form is not yet classified, ");
    mmgr_line_decimal(output_line, framed, 1u);
    mmgr_line_put(output_line, " place(s) answered a frame relation");
    khw_line_ended(output_line);
}

void khw_frames_answered_printed(unsigned int framed, unsigned long long queries)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  the frame round: ");
    mmgr_line_decimal(output_line, framed, 1u);
    mmgr_line_put(output_line, " place(s) answered a frame relation, ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries");
    khw_line_ended(output_line);
}

void khw_discover_printed(unsigned int seeded, unsigned int found, unsigned int names, unsigned long long queries)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  discover: ");
    mmgr_line_decimal(output_line, seeded, 1u);
    mmgr_line_put(output_line, " seeded, ");
    mmgr_line_decimal(output_line, found, 1u);
    mmgr_line_put(output_line, " widened, ");
    mmgr_line_decimal(output_line, names, 1u);
    mmgr_line_put(output_line, " in the working set, ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries; their turns await a cross-check");
    khw_line_ended(output_line);
}

void khw_turns_printed(unsigned int turned, unsigned long long queries)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  turns: ");
    mmgr_line_decimal(output_line, turned, 1u);
    mmgr_line_put(output_line, " form(s) turned, ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries; their register-runs await a cross-check");
    khw_line_ended(output_line);
}

void khw_costs_printed(unsigned int timed, unsigned long long queries, const char *path)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  costs: ");
    mmgr_line_decimal(output_line, timed, 1u);
    mmgr_line_put(output_line, " form(s) timed over ");
    mmgr_line_decimal(output_line, KHW_COST_COPIES, 1u);
    mmgr_line_put(output_line, " copies and ");
    mmgr_line_decimal(output_line, KHW_LAUNCHES, 1u);
    mmgr_line_put(output_line, " launches each on the timer register, ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries; stored in ");
    mmgr_line_put(output_line, path);
    khw_line_ended(output_line);
}

void khw_registers_put_printed(unsigned int kept)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  registers: ");
    mmgr_line_decimal(output_line, kept, 1u);
    mmgr_line_put(output_line, " form(s) of the machine file with register runs in parts of their fields put in");
    khw_line_ended(output_line);
}

void khw_registers_twice_printed(unsigned int twice)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  registers: ");
    mmgr_line_decimal(output_line, twice, 1u);
    mmgr_line_put(output_line, " classified form(s) with a place present twice queried again");
    khw_line_ended(output_line);
}

void khw_registers_printed(unsigned int classified, unsigned long long queries, const char *path)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  registers: ");
    mmgr_line_decimal(output_line, classified, 1u);
    mmgr_line_put(output_line, " form(s) classified, ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries; ");
    mmgr_line_put(output_line, path);
    mmgr_line_put(output_line, " names what the part has answered for");
    khw_line_ended(output_line);
}

void khw_first_round_printed(int listed, unsigned int place, unsigned long long queries)
{
    VerbaLinea *const output_line = platform_line_out();
    if (listed)
    {
        mmgr_line_put(
            output_line,
            "  the first round: the kernel's relation queried, the probe place the part's answer in its .ksc, place ");
        mmgr_line_decimal(output_line, place, 1u);
        mmgr_line_put(output_line, " of the retained places, ");
    }
    else
    {
        mmgr_line_put(output_line, "  the first round: the kernel's relation and ");
        mmgr_line_decimal(output_line, queries - 1ULL, 1u);
        mmgr_line_put(output_line, " places queried for the probe place, ");
    }
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries");
    khw_line_ended(output_line);
}

void khw_kernel_refused_printed(const char *refused)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  khw_write: the kernel the system accepted answered no relation of the ladder (");
    mmgr_line_put(output_line, refused);
    mmgr_line_put(output_line, "), and nothing was queried after it");
    khw_line_ended(output_line);
}

void khw_kernel_dry_printed(void)
{
    khw_text_printed("  the kernel: dry, carried by nothing; the probe place the .ksc names, and every "
                     "round put through the airlock with nothing launched");
}

void khw_kernel_printed(const KhwKernelLineCfg *args)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  the kernel: ladder.");
    mmgr_line_put(output_line, s_anchor_text[args->kernel_read->anchor]);
    mmgr_line_put(output_line, ", its words read ");
    mmgr_line_put(output_line, (args->kernel_read->swapped != 0) ? "swapped" : "in order");
    mmgr_line_put(output_line, ", ");
    mmgr_line_decimal(output_line, args->kernel_read->survivors, 1u);
    mmgr_line_put(output_line, " candidates surviving, ");
    mmgr_line_decimal(output_line, args->nanoseconds / KHW_LAUNCHES, 1u);
    mmgr_line_put(output_line, " a launch over ");
    mmgr_line_decimal(output_line, KHW_LAUNCHES, 1u);
    mmgr_line_put(output_line, " launches on the ");
    mmgr_line_put(output_line, args->timer_register ? "timer register, read through the BAR0 driver"
                                                    : "driver's event timer");
    khw_line_ended(output_line);
}

void khw_forms_begun_printed(void)
{
    khw_text_printed("  the forms the part answers for:");
}

void khw_form_recorded_printed(const KhwAnswered *form, unsigned long long low, unsigned long long high)
{
    char relation[64];
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "    ");
    mmgr_line_put_columns(output_line, khw_relation_named(form, 1, relation, sizeof(relation)), 14u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, high, 16u);
    mmgr_line_put(output_line, "  ");
    mmgr_line_decimal(output_line, form->runs, 1u);
    mmgr_line_put(output_line, " runs, ");
    mmgr_line_decimal(output_line, form->survivors, 1u);
    mmgr_line_put(output_line, " surviving");
    khw_line_ended(output_line);
}

void khw_learn_round_printed(unsigned int round, unsigned int found, unsigned int names, unsigned long long queries)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  round ");
    mmgr_line_decimal(output_line, round, 1u);
    mmgr_line_put(output_line, ": ");
    mmgr_line_decimal(output_line, found, 1u);
    mmgr_line_put(output_line, " forms found, ");
    mmgr_line_decimal(output_line, names, 1u);
    mmgr_line_put(output_line, " in all, ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries");
    khw_line_ended(output_line);
}

void khw_learn_ended_printed(unsigned long long queries)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  khw_write: ");
    mmgr_line_decimal(output_line, queries, 1u);
    mmgr_line_put(output_line, " queries put");
    khw_line_ended(output_line);
}

void khw_machine_unsettled_printed(const char *path)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  khw_write: ");
    mmgr_line_put(output_line, path);
    mmgr_line_put(output_line, " could not be filed again as the pass found it");
    khw_line_ended(output_line);
}

void khw_run_stopped_printed(void)
{
    khw_text_printed("  the run stopped on a panic: no round after it reaches the part, and the pass "
                     "ends with what the rounds before it left");
}

void khw_run_halted_printed(unsigned long long sequence)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  the run is halted: a panic is on the line at sequence ");
    mmgr_line_decimal(output_line, sequence, 0u);
    mmgr_line_put(output_line, ", no round after it reaches the part, and the pass ends with what the rounds "
                               "before it left");
    khw_line_ended(output_line);
}

void khw_round_plain_printed(unsigned int found, unsigned int count, unsigned int again_none)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  round: ");
    mmgr_line_decimal(output_line, found, 1u);
    mmgr_line_put(output_line, " answered a relation, ");
    mmgr_line_decimal(output_line, count - found, 1u);
    mmgr_line_put(output_line, " answered none, ");
    mmgr_line_decimal(output_line, again_none, 1u);
    mmgr_line_put(output_line, " of those left the second word located");
    mmgr_line_put(output_line, (again_none != 0u) ? " and are put again with the store guarded by P0" : "");
    khw_line_ended(output_line);
}

void khw_round_again_printed(const KhwAgainLineCfg *args)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  round: ");
    mmgr_line_decimal(output_line, args->answered, 1u);
    mmgr_line_put(output_line, " of the ");
    mmgr_line_decimal(output_line, args->again, 1u);
    mmgr_line_put(output_line, " put again answered a predicate relation, ");
    mmgr_line_decimal(output_line, args->turned_answered, 1u);
    mmgr_line_put(output_line, " of the ");
    mmgr_line_decimal(output_line, args->turned, 1u);
    mmgr_line_put(output_line, " put with the not bit turned, ");
    mmgr_line_decimal(output_line, args->freed, 1u);
    mmgr_line_put(output_line, " answered otherwise with the free register loaded");
    khw_line_ended(output_line);
}

void khw_composed_printed(const KhwComposedLineCfg *args)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  ");
    mmgr_line_put(output_line, args->pass_name);
    mmgr_line_put(output_line, ": ");
    mmgr_line_decimal(output_line, args->rows, 1u);
    if (args->below != 0u)
    {
        mmgr_line_put(output_line, " count(s) below ");
        mmgr_line_decimal(output_line, args->below, 1u);
        mmgr_line_put(output_line, " answered, ");
    }
    else
    {
        mmgr_line_put(output_line, " question(s) answered, ");
    }
    if (args->branch)
    {
        mmgr_line_put(output_line, args->branch_put
                                       ? "the branch form written as frame.branch, "
                                       : "no branch form written, the answers not those of the stick, ");
    }
    mmgr_line_decimal(output_line, args->named, 1u);
    mmgr_line_put(output_line, " form(s) of the machine file put in the gate's file, ");
    mmgr_line_decimal(output_line, args->queries, 1u);
    mmgr_line_put(output_line, " queries; stored in ");
    mmgr_line_put(output_line, args->ksc_path);
    khw_line_ended(output_line);
}
