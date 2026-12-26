// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pass_lines.h: the console lines of the passes of khw_learn.c. Each call prints one line from its arguments alone, and
// keeps no state (pass_lines.c). In each, `queries` is how many questions the program put
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_PASS_LINES_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_PASS_LINES_H
#include "khw_learn_internal.h"

typedef struct KhwKernelLineCfg KhwKernelLineCfg;
typedef struct KhwAgainLineCfg KhwAgainLineCfg;
typedef struct KhwComposedLineCfg KhwComposedLineCfg;

// the .ksc at `path` answers nothing of how far a code reaches
void khw_reach_unanswered_printed(const char *path);
// the .ksc at `path` answers no count of registers
void khw_reach_none_printed(const char *path);
// the position `place` is past the `places` places of the kernel
void khw_position_past_printed(unsigned int place, unsigned int places);
// the questions of the position `place`, put off the part. `learned` is 1 where they come from learned forms
void khw_enumerated_printed(unsigned int place, int learned, unsigned long long queries);
// a pass of the split found no probe place
void khw_no_probe_place_printed(void);
// the learn loop found no probe place
void khw_no_place_answered_printed(void);
// the forms of the working set, `read` of them, folded to `kept`
void khw_set_folded_printed(unsigned int read, unsigned int kept);
// `copies` copy forms let go from the working set
void khw_set_copies_printed(unsigned int copies);
// The probe place `place` of `places`. `seeded` is 1 where the form of the kernel went into the working set
void khw_probe_place_printed(unsigned int place, unsigned int places, int seeded);
// The frame round of a discover pass, `framed` places kept. `classified` is 0 where the form of the probe place has no
// class yet
void khw_frames_discovered_printed(unsigned int framed, int classified);
// the frame round of the learn loop
void khw_frames_answered_printed(unsigned int framed, unsigned long long queries);
// a discover pass at its end: the seeds, the forms found, and the forms of the working set
void khw_discover_printed(unsigned int seeded, unsigned int found, unsigned int names, unsigned long long queries);
// a turns pass at its end
void khw_turns_printed(unsigned int turned, unsigned long long queries);
// a costs pass at its end, with its rows in the .ksc at `path`
void khw_costs_printed(unsigned int timed, unsigned long long queries, const char *path);
// the kept forms that a registers pass put in the working set
void khw_registers_put_printed(unsigned int kept);
// the classified forms that a registers pass asks again
void khw_registers_twice_printed(unsigned int twice);
// a registers pass at its end, with the machine file at `path`
void khw_registers_printed(unsigned int classified, unsigned long long queries, const char *path);
// The first round, which gave the probe place `place`. `listed` is 1 where the kernel listing names it
void khw_first_round_printed(int listed, unsigned int place, unsigned long long queries);
// the kernel answered no relation, for the reason `refused`
void khw_kernel_refused_printed(const char *refused);
// the channel is dry
void khw_kernel_dry_printed(void);
// the relation of the kernel and the time of its launches
void khw_kernel_printed(const KhwKernelLineCfg *args);
// the line ahead of the forms of the learn loop
void khw_forms_begun_printed(void);
// a form that khw_form_queried recorded, put at `low` and `high`
void khw_form_recorded_printed(const KhwAnswered *form, unsigned long long low, unsigned long long high);
// the round `round` of the learn loop, counted from 1
void khw_learn_round_printed(unsigned int round, unsigned int found, unsigned int names, unsigned long long queries);
// the learn loop at its end
void khw_learn_ended_printed(unsigned long long queries);
// the machine file at `path` could not go back as the pass found it
void khw_machine_unsettled_printed(const char *path);
// the run stopped on a panic
void khw_run_stopped_printed(void);
// the run halted, with a panic on the line at `sequence`
void khw_run_halted_printed(unsigned long long sequence);
// The plain read of a round of `count` questions, `found` of them related. `again_none` of the others go again
void khw_round_plain_printed(unsigned int found, unsigned int count, unsigned int again_none);
// the guarded reads of a round
void khw_round_again_printed(const KhwAgainLineCfg *args);
// a composed pass at its end
void khw_composed_printed(const KhwComposedLineCfg *args);

// `kernel_read` is the form of the kernel. Its launches took `nanoseconds` in all. `timer_register` is 1 where the
// timer register gave them, and 0 where the event timer of the driver did
struct KhwKernelLineCfg
{
    const KhwAnswered *kernel_read;
    unsigned long long nanoseconds;
    int timer_register;
};

// Of the `again` candidates put again, `answered` answered a predicate relation. `turned_answered` is how many of the
// `turned` put with the not bit turned did. `freed` answered otherwise with the free register loaded
struct KhwAgainLineCfg
{
    unsigned int answered;
    unsigned int again;
    unsigned int turned_answered;
    unsigned int turned;
    unsigned int freed;
};

// The pass `pass_name` answered `rows` questions, with its rows in the .ksc at `ksc_path`. `below` is the count that
// the reach pass asked below, and it is 0 for each other pass. `branch` is 1 for the branch pass alone, and
// `branch_put` is 1 where it wrote the branch form. `named` forms of the machine file went in the file of the gate
struct KhwComposedLineCfg
{
    const char *pass_name;
    const char *ksc_path;
    unsigned int rows;
    unsigned int below;
    int branch;
    int branch_put;
    unsigned int named;
    unsigned long long queries;
};

#endif
