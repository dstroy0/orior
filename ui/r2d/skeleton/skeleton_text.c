// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_text.c: the text of a view read into a skeleton for one use of it
#include "skeleton_text.h"

#include "skeleton_editor.h"

void skeleton_text_used(const SkeletonTextCfg *args)
{
    R2dSkeletonRunUse used = {.use = args->use, .context = args->context, .run = args->run, .owner = g_skeleton_owner};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = r2d_skeleton_run_used,
                     .context = &used);
}

void skeleton_text_use(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)context;
    held->use(held->call, skeleton, held->context);
}
