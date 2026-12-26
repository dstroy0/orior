// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// passes.h: the passes that put questions of a shape of their own. They are the branch, the costs, the late, the reach
// and the stale pass. Each one keeps its question and its code in its own file. Each one reads the kernel and the
// working set of khw_learn.c through a const pointer
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_PASSES_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_PASSES_H
#include "khw_learn_internal.h"

typedef struct KhwPassCfg KhwPassCfg;

// The branch questions put: a distance of 0, and a distance over the place after the branch. Each answered question
// is a row of the .ksc: `run answers <taken> branch <distance> <reads>`, each number in hex as every run row writes it.
// The result is the count of rows. `*agreed` is 1 where both questions answered as the `measuring_stick` says. At a
// distance of 0, no read gives the first word. At the distance over the place, every read gives it
unsigned int khw_branch_queried(const KhwPassCfg *args);
// The branch form into `form`, for the final mode to write into the machine file. It is the branch word at a distance
// of 0, as the part ran it. Its one run is the distance, from bit SASS_BRANCH_FIRST, at its place in the tuple of the
// branch. The text of the form is then `BRA 0x0`
void khw_branch_form(KhwAnswered *form);

// The cost of every form that the machine file names, queried (P6). The call takes each classified form whose runs
// carry every place of its relation, and which the carried-in machine file names. It takes one form for each operation
// and operand shape. It writes the form KHW_COST_COPIES times from the position on, in a question of its own, over the
// cases of its relation. It times the question over KHW_LAUNCHES launches on the timer register, read through the BAR0
// driver around each launch (cubin_run_clock.c of the carrier).
//
// The call first times the kernel alone in the same way, the reference that it reads every form against. The cost of a
// form is the advance of its least launch less that of the kernel, in clock counts over the copies. Its spread is the
// advance of the max launch less that of the least.
//
// Each is a row of the .ksc of the part. The call lets go every cost row that the file kept before to the .krf beside
// it, because one reading is for every form. Where the call timed the launches on the clock of the driver, because the
// part named no clock, it stores nothing. The program queries the clock first (learn clock). The return is the count
// timed
unsigned int khw_costs_queried(const KhwPassCfg *args);

// The late questions put, one for each load that the .ksc does not answer late yet. Each answered question is a row of
// that .ksc: `run answers <late> late <operation> <reads>`, each number in hex as every run row writes it. The result
// is the count of rows
unsigned int khw_late_queried(const KhwPassCfg *args);

// The reach questions put at each count below `below`, from one past the highest register of the smallest code. At each
// count the register of the word walks down from one less than the count. The first register that every thread answers
// is the highest that the count reaches. Each answered count is a row of the .ksc:
// `run answers <past> register past <count>`, the past in hex and the count in decimal, as pairs past writes it. The
// result is the count of rows
unsigned int khw_reach_queried(const KhwPassCfg *args);

// The stale questions put. The counts of links go up by 1 from 0 to a bound. Each count after that doubles the count
// before it. The last count is the most that fits in the code of a question of two reads. The pass stops after a count
// where no question reads a stale word.
//
// Each answered question is a row of the .ksc: `run answers <stale> stale <load> <links> <reads> <first> <stale 0>
// <stale 1>`. Its numbers are in hex, as in every run row. The result is the count of rows
unsigned int khw_stale_queried(const KhwPassCfg *args);

// What a pass reads. The writer of the vendor assembles its texts. The texts come from the ruleset at `krs_path` and
// the fixed registers of the schema at `schema_path`, and each row goes in the .ksc at `ksc_path`.
//
// The kernel is `kernel_text`, `kernel_places` places of it, with the probe at `probe_place`. A thread of it uses
// `registers` registers. The working set is the `names` forms at `named_read`. `below` is the least count of registers
// that the part answered, for the reach pass alone. Each question adds 1 to `*query_count`, and `agreed` is for the
// branch pass alone
struct KhwPassCfg
{
    const KhwVendorWriter *writer_read;
    const char *ksc_path;
    const char *krs_path;
    const char *schema_path;
    const unsigned char *kernel_text;
    unsigned int kernel_places;
    unsigned int probe_place;
    unsigned int registers;
    const KhwAnswered *named_read;
    unsigned int names;
    unsigned int below;
    unsigned long long *query_count;
    int *agreed;
};

#endif
