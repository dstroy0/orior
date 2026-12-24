// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef LINK_OBJECTS_H
#define LINK_OBJECTS_H

#include "track.h"

// What the links of a run counted, over each pair of frames
typedef struct
{
    unsigned long long mutual_alone;
    unsigned long long mutual_split;
    unsigned long long mutual_empty;
    unsigned long long mutual_moved;
    unsigned long long damp_leaves;
    unsigned long long damp_landings;
    unsigned long long web_queried;
    unsigned long long web_moved;
    unsigned long long web_capped;
} LinkCounts;

// the counts of the links since the start of the program
const LinkCounts *link_counts(void);

unsigned long long web_count(const TreeFrame *earlier, unsigned int object, const TreeFrame *later,
                             unsigned int candidate, const unsigned int *near_start, const unsigned int *nearby,
                             const unsigned int *later_near_start, const unsigned int *later_nearby, unsigned int *seen,
                             unsigned int mark);

unsigned int focus_links(TreeFrame *frames, unsigned int frame_count, unsigned int by_band);

int link_objects_unbound(TreeFrame *earlier, const TreeFrame *later, const TreeFrame *before, const TreeFrame *after,
                         const TreeRules *rules);

int link_objects(TreeFrame *earlier, const TreeFrame *later, const TreeRules *rules);

#endif
