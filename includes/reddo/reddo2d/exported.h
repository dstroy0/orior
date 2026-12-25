// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exported.h: the property `Export` of an animation, a skin and an attachment, as Spine has it. An export leaves out
// each of them that has `export false` in the text (skeleton_format.md). A linked mesh goes with its parent mesh. The
// calls hold no state (exported.c)
#ifndef REDDO2D_EXPORTED_H
#define REDDO2D_EXPORTED_H
#include "embed_dispatch_layout.h"
#include "skeleton.h"

typedef struct Reddo2dExportedCfg Reddo2dExportedCfg;

// 1 where the attachment `at` of `skeleton_read` and each parent mesh over it have `Export` on. With `skins` at 1, the
// skin of each of them has it on too
int reddo2d_exported_attachment(const Reddo2dExportedCfg *args);
// The animations, the skins and the attachments with `Export` off taken out of the tables of `skeleton`. The keys of
// such an attachment go too, and so does its name in the setup pose of its `slot`. A name stays where another skin
// still has an attachment of that name. Each record that stays keeps its order and its line
void reddo2d_exported_filtered(const Reddo2dExportedCfg *args);

struct Reddo2dExportedCfg
{
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dSkeleton *skeleton;
    unsigned int at;
    int skins;
};

typedef struct
{
    int (*attachment)(const Reddo2dExportedCfg *args);
    void (*filtered)(const Reddo2dExportedCfg *args);
} Reddo2dExportedNs;
EMBED_TABLE_LAYOUT(Reddo2dExportedNs, attachment, filtered);
EMBED_TABLE_STORAGE Reddo2dExportedNs reddo2d_exported EMBED_UNUSED = {
    .attachment = reddo2d_exported_attachment,
    .filtered = reddo2d_exported_filtered,
};

#endif
