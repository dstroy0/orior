// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_properties_test.c: the check of the properties that a selection shows, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../../../includes/reddo/reddo2d/tree.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_properties.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// the properties of a selection with no group
#define SHOWN(...)                                                                                                     \
    EMBED_CALL(r2d_skeleton_properties.shown, R2dSkeletonPropertiesCfg, .group = REDDO2D_NONE, __VA_ARGS__)

static void firsts_checked(void)
{
    cli_check(
        (SHOWN(.shaped = 1, .shape_type = REDDO2D_ATTACHMENT_PATH, .slot = 1) == R2D_SKELETON_PROPERTIES_PATH) &&
            (SHOWN(.shaped = 1, .shape_type = REDDO2D_ATTACHMENT_CLIPPING) == R2D_SKELETON_PROPERTIES_CLIPPING) &&
            (SHOWN(.shaped = 1, .shape_type = REDDO2D_ATTACHMENT_BOUNDINGBOX) == R2D_SKELETON_PROPERTIES_BOUNDINGBOX),
        "an attachment with vertices comes before each pick of the tree");
    cli_check((SHOWN(.foldered = 1, .records = REDDO2D_TREE_EVENT) == R2D_SKELETON_PROPERTIES_EVENTS) &&
                  (SHOWN(.foldered = 1, .records = REDDO2D_TREE_SLOT) == R2D_SKELETON_PROPERTIES_NONE) &&
                  (SHOWN(.foldered = 1, .records = REDDO2D_TREE_CONSTRAINT) == R2D_SKELETON_PROPERTIES_NONE) &&
                  (SHOWN(.foldered = 1, .records = REDDO2D_TREE_CONSTRAINT, .setup = 1) ==
                   R2D_SKELETON_PROPERTIES_CONSTRAINTS),
              "a folder shows those of its group, and a folder of constraints in setup mode alone");
    cli_check((EMBED_CALL(r2d_skeleton_properties.shown, R2dSkeletonPropertiesCfg, .group = REDDO2D_TREE_SKINS) ==
               R2D_SKELETON_PROPERTIES_SKINS) &&
                  (EMBED_CALL(r2d_skeleton_properties.shown, R2dSkeletonPropertiesCfg,
                              .group = REDDO2D_TREE_CONSTRAINTS, .bone = 1) == R2D_SKELETON_PROPERTIES_NONE) &&
                  (EMBED_CALL(r2d_skeleton_properties.shown, R2dSkeletonPropertiesCfg, .group = REDDO2D_TREE_DRAW_ORDER,
                              .bone = 1) == R2D_SKELETON_PROPERTIES_BONE),
              "a group shows its own, and a group with none leaves the rest of the selection");
    cli_check((SHOWN(.files = 1, .filed = 1) == R2D_SKELETON_PROPERTIES_FILES) &&
                  (SHOWN(.filed = 1, .sound = 1, .parents_image = 1) == R2D_SKELETON_PROPERTIES_SOUND) &&
                  (SHOWN(.filed = 1, .parents_image = 1) == R2D_SKELETON_PROPERTIES_IMAGE) &&
                  (SHOWN(.filed = 1, .bone = 1) == R2D_SKELETON_PROPERTIES_NONE),
              "a file shows those of a sound or of an image");
}

static void picks_checked(void)
{
    cli_check((SHOWN(.event = 1, .slot = 1) == R2D_SKELETON_PROPERTIES_NONE) &&
                  (SHOWN(.slot = 1, .skin = 1) == R2D_SKELETON_PROPERTIES_SLOT),
              "an event has its own fields, and a `slot` comes next");
    cli_check((SHOWN(.animation = 1, .skin = 1) == R2D_SKELETON_PROPERTIES_ANIMATION) &&
                  (SHOWN(.skin = 1, .parents = 1) == R2D_SKELETON_PROPERTIES_SKIN) &&
                  (SHOWN(.parents = 1, .meshed = 1) == R2D_SKELETON_PROPERTIES_ATTACHMENT) &&
                  (SHOWN(.meshed = 1, .bone = 1) == R2D_SKELETON_PROPERTIES_MESH),
              "the picks of the tree show in their order");
    cli_check(SHOWN(.adding = 1, .animation = 1, .skin = 1, .parents = 1, .meshed = 1, .skinned = 1) ==
                  R2D_SKELETON_PROPERTIES_LINK,
              "Add to Skin stays over each other pick while its mode is on");
    cli_check((SHOWN(.linked = 1, .skinned = 1, .bone = 1) == R2D_SKELETON_PROPERTIES_LINK) &&
                  (SHOWN(.linked = 1, .under = 1, .skinned = 1, .bone = 1) == R2D_SKELETON_PROPERTIES_UNLINK) &&
                  (SHOWN(.linked = 1, .bone = 1) == R2D_SKELETON_PROPERTIES_BONE) &&
                  (SHOWN(.bone = 0) == R2D_SKELETON_PROPERTIES_NONE),
              "a bone goes into the active skin, and one under a skin goes out of it");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    firsts_checked();
    picks_checked();
    return cli_on_check();
}
