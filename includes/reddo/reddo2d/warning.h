// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// warning.h: the bones, the constraints and the attachments of a skeleton that a warning goes to, as Spine gives them.
// The pose of such a record can be wrong, or it is right only with some of the skins (warning.c)
#ifndef REDDO2D_WARNING_H
#define REDDO2D_WARNING_H
#include "skeleton.h"

#define REDDO2D_WARNING_WORDS (REDDO2D_BONES / 64u)

// A bit for each bone with a warning, one for each skin bone that a skin names, and one for each constraint with a
// warning
typedef struct
{
    unsigned long long bones[REDDO2D_WARNING_WORDS];
    unsigned long long skinned[REDDO2D_WARNING_WORDS];
    unsigned long long constraints;
} Reddo2dWarnings;

typedef struct
{
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dWarnings *warnings_out;
    const Reddo2dWarnings *warnings_read;
    unsigned int attachment;
} Reddo2dWarningCfg;

// The warnings of the bones and of the constraints of `skeleton_read` into `warnings_out`.
//
// A bone has one where a skin names a skin bone over it and not the bone. A constraint has one where a skin names its
// target and not the constraint. It has one too where skins name each of its bones, and no skin names the constraint
// with one of them.
//
// A path constraint with Chain Scale has one where its bones have different parents, and its first bone is not the
// parent of the others. A physics constraint has one where it moves nothing. It has one too where it turns, scales or
// shears a bone with no length
void reddo2d_warning_read(const Reddo2dWarningCfg *args);
// 1 where the attachment `attachment` has weights for a bone with a warning in `warnings_read`. An attachment of a skin
// has a warning too where it has weights for a bone of other skins alone
int reddo2d_warning_attached(const Reddo2dWarningCfg *args);

typedef struct
{
    void (*read)(const Reddo2dWarningCfg *args);
    int (*attached)(const Reddo2dWarningCfg *args);
} Reddo2dWarningNs;
EMBED_TABLE_LAYOUT(Reddo2dWarningNs, read, attached);
EMBED_TABLE_STORAGE Reddo2dWarningNs reddo2d_warning EMBED_UNUSED = {
    .read = reddo2d_warning_read,
    .attached = reddo2d_warning_attached,
};

#endif
