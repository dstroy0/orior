// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_line.h: the finds of an edit in a skeleton. They find the record whose statement is at a line, a line of the
// text, and the skins that name a record. Each call reads what its caller gives and holds no
// state (skeleton_line.c)
#ifndef REDDO2D_SKELETON_LINE_H
#define REDDO2D_SKELETON_LINE_H

#include "skeleton.h"

typedef struct Reddo2dSkeletonLineCfg Reddo2dSkeletonLineCfg;

// the kind of an attachment, beside the kinds REDDO2D_SKELETON_* of the records with a chain
#define REDDO2D_LINE_ATTACHMENT 7u

// The place in its table of the record of the kind `kind` whose statement is at the line `line` from 1. REDDO2D_NONE
// for no such record
unsigned int reddo2d_skeleton_line_found(const Reddo2dSkeletonLineCfg *args);
// The place in its table of the record of the kind `kind` with the chain `name`. REDDO2D_NONE for an empty name, and
// for a name of another kind
unsigned int reddo2d_skeleton_line_named(const Reddo2dSkeletonLineCfg *args);
// The record whose statement is at the line `line` from 1, a REDDO2D_SKELETON_PLACE. It is a bone, a `slot`, a
// constraint or an event, and REDDO2D_NONE for no such record
unsigned int reddo2d_skeleton_line_record(const Reddo2dSkeletonLineCfg *args);
// the same, or the target of the key of the animation `animation` at that line
unsigned int reddo2d_skeleton_line_target(const Reddo2dSkeletonLineCfg *args);
// The start of the line that is `lines` lines after the one at `text`, in a text that ends at `end`. EMBED_NULL past
// the last line, and for a `text` of EMBED_NULL
const char *reddo2d_skeleton_line_passed(const Reddo2dSkeletonLineCfg *args);
// the line end of the line at `text`, or `end` for a last line with none and for a `text` of EMBED_NULL
const char *reddo2d_skeleton_line_stop(const Reddo2dSkeletonLineCfg *args);
// The skins that name the record `place` of the kind `kind`, a bit for each skin. A skin is under REDDO2D_SKINS, and
// thus the shift stays inside the word
unsigned long long reddo2d_skeleton_line_skins(const Reddo2dSkeletonLineCfg *args);
// the last line of the text that a record outside of the animations has, 0 for none
unsigned int reddo2d_skeleton_line_last(const Reddo2dSkeletonLineCfg *args);
// The line of the first animation that has each record outside of the animations before it, 0 for none
unsigned int reddo2d_skeleton_line_tail(const Reddo2dSkeletonLineCfg *args);

struct Reddo2dSkeletonLineCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int kind;
    unsigned int place;
    unsigned long long line;
    const char *text;
    const char *end;
    unsigned long long lines;
    const char *name;
    unsigned int animation;
};

typedef struct
{
    unsigned int (*found)(const Reddo2dSkeletonLineCfg *args);
    unsigned int (*named)(const Reddo2dSkeletonLineCfg *args);
    unsigned int (*record)(const Reddo2dSkeletonLineCfg *args);
    unsigned int (*target)(const Reddo2dSkeletonLineCfg *args);
    const char *(*passed)(const Reddo2dSkeletonLineCfg *args);
    const char *(*stop)(const Reddo2dSkeletonLineCfg *args);
    unsigned long long (*skins)(const Reddo2dSkeletonLineCfg *args);
    unsigned int (*last)(const Reddo2dSkeletonLineCfg *args);
    unsigned int (*tail)(const Reddo2dSkeletonLineCfg *args);
} Reddo2dSkeletonLineNs;
EMBED_TABLE_LAYOUT(Reddo2dSkeletonLineNs, found, named, record, target, passed, stop, skins, last, tail);
EMBED_TABLE_STORAGE Reddo2dSkeletonLineNs reddo2d_skeleton_line EMBED_UNUSED = {
    .found = reddo2d_skeleton_line_found,
    .named = reddo2d_skeleton_line_named,
    .record = reddo2d_skeleton_line_record,
    .target = reddo2d_skeleton_line_target,
    .passed = reddo2d_skeleton_line_passed,
    .stop = reddo2d_skeleton_line_stop,
    .skins = reddo2d_skeleton_line_skins,
    .last = reddo2d_skeleton_line_last,
    .tail = reddo2d_skeleton_line_tail,
};

#endif
