// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// warning.h: the constraints and the attachments of a skeleton that a warning goes to. The list of the problems of a
// skeleton follows, as the Problems view of Spine 4.3 has it. The pose of a record with a warning can be wrong, or it
// is right only with some of the skins (warning.c)
#ifndef REDDO2D_WARNING_H
#define REDDO2D_WARNING_H
#include "skeleton.h"
#include "tree.h"

#define REDDO2D_WARNING_WORDS (REDDO2D_BONES / 64u)
#define REDDO2D_WARNING_ATTACHMENT_WORDS (REDDO2D_ATTACHMENTS / 64u)

// The kinds of a problem. Those of a constraint come first. The skin of the target does not have the constraint, or no
// skin of the bones has it. An `ik` of two bones has a bone with an `inherit` other than normal. Chain Scale has bones
// with different parents. A physics constraint moves nothing, turns a bone with no length, or left the range of its
// numbers.
//
// Then come those of an attachment: weights for a bone of other skins alone, and with no skin, weights for a skin bone.
// A vertex has more bones than the limit, or the image is not in the folder. The sound of an event follows, and then
// the two folders with more files than a scan lists. Last is a PSD file that is not at its path
#define REDDO2D_PROBLEM_TARGET_SKIN 0u
#define REDDO2D_PROBLEM_BONES_SKIN 1u
#define REDDO2D_PROBLEM_IK_INHERIT 2u
#define REDDO2D_PROBLEM_CHAIN_SCALE 3u
#define REDDO2D_PROBLEM_PHYSICS_IDLE 4u
#define REDDO2D_PROBLEM_PHYSICS_LENGTH 5u
#define REDDO2D_PROBLEM_PHYSICS_RANGE 6u
#define REDDO2D_PROBLEM_CONSTRAINTS 7u
#define REDDO2D_PROBLEM_WEIGHT_SKIN 7u
#define REDDO2D_PROBLEM_WEIGHT_BONE 8u
#define REDDO2D_PROBLEM_INFLUENCES 9u
#define REDDO2D_PROBLEM_IMAGE 10u
#define REDDO2D_PROBLEM_SOUND 11u
#define REDDO2D_PROBLEM_IMAGES_LIMITED 12u
#define REDDO2D_PROBLEM_AUDIO_LIMITED 13u
#define REDDO2D_PROBLEM_PSD 14u
#define REDDO2D_PROBLEM_KINDS 15u

// the problems that a list holds at most
#define REDDO2D_PROBLEMS 512u

// A bit for each constraint with a problem of each kind, and one for each constraint with any of them. Then come a bit
// for each attachment with weights for a bone that its skin does not have, and one for each bone with `skin true`.
//
// Then come the skin bones of each skin, and the skins that each constraint is absent from, a bit for each skin
typedef struct
{
    unsigned long long kinds[REDDO2D_PROBLEM_CONSTRAINTS];
    unsigned long long constraints;
    unsigned long long attachments[REDDO2D_WARNING_ATTACHMENT_WORDS];
    unsigned long long skinned[REDDO2D_WARNING_WORDS];
    unsigned long long skin_bones[REDDO2D_SKINS][REDDO2D_WARNING_WORDS];
    unsigned long long absent[REDDO2D_CONSTRAINTS];
} Reddo2dWarnings;

// A problem: its kind, one of REDDO2D_PROBLEM_*, and the kind and the place of its row in the tree (tree.h). Then come
// the bone of its weights and the skin that a fix adds the record to, each REDDO2D_NONE for none. `influences` is the
// most bones of a vertex for REDDO2D_PROBLEM_INFLUENCES. `fixes` is 1 where
// an edit of the text alone takes the problem away
typedef struct
{
    unsigned int kind;
    unsigned int row;
    unsigned int place;
    unsigned int bone;
    unsigned int skin;
    unsigned int influences;
    unsigned int fixes;
    // the place of the PSD file for REDDO2D_PROBLEM_PSD, and 0 for each other problem
    unsigned int psd;
} Reddo2dProblem;

typedef struct
{
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dWarnings *warnings_out;
    const Reddo2dWarnings *warnings_read;
    // The most bones of a vertex, 0 for no limit. Then come a bit for each attachment with no image in the folder, and
    // one for each event with no sound there. Each is EMBED_NULL for none
    unsigned int limit;
    const unsigned long long *images_read;
    const unsigned long long *sounds_read;
    // 1 for a folder with more files than its scan lists
    unsigned int images_limited;
    unsigned int audio_limited;
    // a bit for each PSD file of the skeleton that is not at its path
    unsigned long long psds_missing;
    Reddo2dProblem *problems_out;
    unsigned int room;
} Reddo2dWarningCfg;

// The warnings of the constraints and of the attachments of `skeleton_read` into `warnings_out`.
//
// A constraint has one where a skin names its target and not the constraint. It has one too where skins name each of
// its bones, and no skin names the constraint with one of them. An `ik` of two bones has one where one of them has an
// `inherit` other than normal, as it then moves nothing.
//
// A path constraint with Chain Scale has one where its bones have different parents, and its first bone is not the
// parent of the others. One of the bones then has a scale other than 1. A physics constraint has one where it moves
// nothing. It has one too where it turns, scales or shears a bone with no length.
//
// An attachment has one where it has weights for a skin bone that its skin does not have. The skin `default` has no
// bones
void reddo2d_warning_read(const Reddo2dWarningCfg *args);
// The problems of `skeleton_read` into `problems_out`, `room` of them at most. The constraints come first, then the
// attachments, the events, the folders and the PSD files. The answer is the count of all the problems, which can pass
// `room`. `warnings_read` has the warnings of the same skeleton
unsigned int reddo2d_warning_listed(const Reddo2dWarningCfg *args);

typedef struct
{
    void (*read)(const Reddo2dWarningCfg *args);
    unsigned int (*listed)(const Reddo2dWarningCfg *args);
} Reddo2dWarningNs;
EMBED_TABLE_LAYOUT(Reddo2dWarningNs, read, listed);
EMBED_TABLE_STORAGE Reddo2dWarningNs reddo2d_warning EMBED_UNUSED = {
    .read = reddo2d_warning_read,
    .listed = reddo2d_warning_listed,
};

#endif
