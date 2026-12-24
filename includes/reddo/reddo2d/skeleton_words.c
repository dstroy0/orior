// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_words.c: the tables of words of a skeleton, the words of Spine. The read of a word goes through
// statement.c, as the read of a game does
#include "skeleton_internal.h"

// The words of each table of STATEMENT_WORD, each in the order of its codes
static const char *const s_inherit[] = {"normal", "onlyTranslation", "noRotationOrReflection", "noScale",
                                        "noScaleOrReflection"};
static const char *const s_blend[] = {"normal", "additive", "multiply", "screen"};
static const char *const s_position[] = {"fixed", "percent"};
static const char *const s_spacing[] = {"length", "fixed", "percent", "proportional"};
static const char *const s_rotate[] = {"tangent", "chain", "chainScale"};
static const char *const s_type[] = {"region", "boundingbox", "point", "clipping", "mesh", "linkedmesh", "path"};
static const char *const s_shape[] = {"line", "quad", "cubic", "dot", "rect", "circle", "ellipse", "path"};
static const char *const s_direction[] = {"forward", "reverse", "pingpong"};
static const char *const s_curve[] = {"linear", "stepped", "bezier"};
static const char *const s_sequence[] = {"hold",        "once",        "loop",           "pingpong",
                                         "onceReverse", "loopReverse", "pingpongReverse"};

// the table `table_` and the count of its words
#define SKELETON_TABLE(table_) {(table_), (unsigned int)(sizeof(table_) / sizeof((table_)[0]))}

static const StatementWords s_skeleton_words[SKELETON_WORDS_TABLES] = {
    SKELETON_TABLE(s_inherit), SKELETON_TABLE(s_blend),   SKELETON_TABLE(s_position), SKELETON_TABLE(s_spacing),
    SKELETON_TABLE(s_rotate),  SKELETON_TABLE(s_type),    SKELETON_TABLE(s_shape),    SKELETON_TABLE(s_direction),
    SKELETON_TABLE(s_curve),   SKELETON_TABLE(s_sequence)};

const StatementWords *skeleton_words(void)
{
    return s_skeleton_words;
}
