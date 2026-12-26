// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// learn_words.h: the words of the command line of the learner, and their read (learn_words.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_LEARN_WORDS_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_LEARN_WORDS_H
#include "khw_learn_internal.h"

// the position where the command line names none
#define KHW_LEARN_NO_POSITION 0xffffffffu

// What the words before `--` say. `split` is the place of `--` among the words. `writer` holds the texts that the
// writer of the vendor gets, and `fields` is the layout table of the instruction word.
//
//   - [--position <n>] gives the position whose questions go to the disassembler of the vendor;
//   - [--forms <name>] gives the blob of the run that holds the forms that a prior run learned. The program starts
//     from them in place of the learn loop (khw_enumerate).
// The passes of the split over the working set:
//   - [--discover] widens it a round and keeps what it finds, with its fields not queried;
//   - [--turns] queries the turns of what a discover left;
//   - [--registers] queries the register-runs that the turns found;
//   - [--costs] times every form that the machine file names on the timer register (P6). It stores the cost and
//     spread of each in the .ksc of the part.
//   - [--stale <schema>] counts the stale reads of a word that another block wrote, through each load, over a
//     delay. The forms come from the part's ruleset, and the fixed registers from the ruleset `<schema>`.
//   - [--late <schema>] asks which loads of the part's ruleset come back late, with the forms filled as for
//     --stale (khw_late_queried).
//   - [--branch <schema>] asks whether a branch that every thread takes goes over the place that it names, with
//     the forms filled as for --stale (khw_branch_queried).
//   - [--reach <schema>] asks how far a code reaches at each count below the least count that the .ksc answers.
//     The forms fill as for --stale (khw_reach_queried).
// A cross-check reads the questions of each round before the carry (run_channel.h). The turns or register-runs of
// a form reach the part only after the vendor read them
//
// [--seeds <name>] goes with --discover: the blob of the run that holds encodings to query the relation of. Each is a
// line `<low> <high>` in hex, as a reader of a listing of the vendor writes them (orior_sass_listing_seeds). Q17
// names the question, and the part answers it. Each encoding that answers a ladder relation is a discovered form,
// and the program skips the others
typedef struct
{
    int split;
    KhwVendorWriter writer;
    const char *fields;
    unsigned int rounds;
    unsigned int enumerate;
    const char *forms;
    const char *seeds;
    int discover;
    int turns;
    int registers;
    int costs;
    const char *stale;
    const char *late;
    const char *branch;
    const char *reaching;
} KhwLearnWords;

// The words `word`, `count` of them, into `read`. The return is 1, or 0 with the use of the program printed
int khw_learn_words_read(int count, char **word, KhwLearnWords *read);

#endif
