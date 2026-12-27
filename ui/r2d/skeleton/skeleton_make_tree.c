// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_make_tree.c: the rows of the tree, from a read of the text
#include "skeleton_make.h"

void skeleton_make_tree_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const args = (const SkeletonMakeCfg *)call;
    (void)context;
    job_ring_run(args->state->jobs->ring, args->state->jobs->skins_followed, &(SkeletonSkinsJob){skeleton});
    args->owns->playback->own = skeleton->fps;
    EMBED_CALL(r2d_skeleton_physics.followed, R2dSkeletonPhysicsCfg, .state = args->owns->physics,
               .skeleton_read = skeleton);
    // the tree takes the place of the active skin plus 1, and 0 for none
    const unsigned int skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton});
    const unsigned int active = (skin != REDDO2D_NONE) ? (skin + 1u) : 0u;
    EMBED_CALL(reddo2d_pose.active, Reddo2dPoseCfg, .skeleton_read = skeleton, .skin = skin,
               .pins_read = args->state->skins->pins.places, .pins = args->state->skins->pins.count,
               .every_bone = !skeleton_read_setting_on(
                   &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN}),
               .bones_out = args->owns->tree->bones_shown, .constraints_out = args->owns->tree->constraints_shown);
    const int hidden =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_TREE_SKIN});
    int skinned = 0;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        skinned = skinned || (skeleton->bones[at].value[REDDO2D_BONE_SKIN] != 0.0);
    }
    args->owns->tree->bones_skinned = skinned;
    skeleton_work_bone_keys_read(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    const unsigned int plain = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .name = "default", .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_SKIN));
    const int defaulted = (plain != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(plain) == REDDO2D_SKELETON_SKIN);
    args->owns->tree->skin_plain = defaulted ? REDDO2D_SKELETON_INDEX(plain) : REDDO2D_NONE;
    skeleton_work_skins_foreign(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    const int every_skin =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS});
    const int slot_folders =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS});
    // with their folders over them, the slots show no path
    const int pathed =
        !slot_folders &&
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SLOT_PATHS});
    char folder[PATH_MAX_LEN];
    skeleton_read_folder(&(SkeletonReadCfg){.state = args->state, .folder = folder});
    EMBED_CALL(r2d_skeleton_media.followed, R2dSkeletonMediaCfg, .skeleton_read = skeleton, .folder = folder,
               .owner = g_skeleton_owner);
    R2dSkeletonMediaShown media;
    EMBED_CALL(r2d_skeleton_media.shown, R2dSkeletonMediaCfg, .shown_out = &media);
    args->owns->tree->pinned_alone =
        EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg, .at = R2D_SKELETON_SIZE_PINNED);
    unsigned long long listed = 0ULL;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        // the skins are under REDDO2D_SKINS, and thus the shift stays inside the word
        listed |= (skeleton_read_skin_listed(&(SkeletonReadCfg){.state = args->state, .at = at}) ? 1ULL : 0ULL)
                  << (at % 64u);
    }
    const unsigned int count =
        EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = skeleton, .active = active,
                   .opened = args->owns->tree->skins_opened, .every_skin = (unsigned int)(every_skin != 0),
                   .images_read = media.files[REDDO2D_MEDIA_IMAGES], .audio_read = media.files[REDDO2D_MEDIA_AUDIO],
                   .slot_folders = (unsigned int)(slot_folders != 0));
    // the rows of the last read have the state of each arrow, and the room can take their cell away. The picked
    // attachment keeps its pick by its identity, as a new order of the slots moves its row
    const unsigned long long attachment = (args->owns->picked->attachment_row < args->owns->tree->rows)
                                              ? args->owns->tree->tree[args->owns->picked->attachment_row].id
                                              : 0ULL;
    const unsigned long long file = (args->owns->picked->file_row < args->owns->tree->rows)
                                        ? args->owns->tree->tree[args->owns->picked->file_row].id
                                        : 0ULL;
    const unsigned long long picked_folder = skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state})
                                                 ? args->owns->tree->tree[args->owns->picked->folder_row].id
                                                 : 0ULL;
    const R2dSkeletonFolds folds = skeleton_call_folds_taken(&(SkeletonCallCfg){.state = args->state});
    if ((count > R2D_SKELETON_EDITOR_TREE_ROWS) ||
        !skeleton_edit_tree_room_taken(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .count = count}))
    {
        EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
        return;
    }
    Reddo2dTreeRow *const rows =
        g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(Reddo2dTreeRow), g_skeleton_owner);
    if (rows == EMBED_NULL)
    {
        // a larger cell holds no row yet
        args->owns->tree->rows = 0u;
        args->owns->tree->seen = 0u;
        EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
        return;
    }
    args->owns->tree->rows = EMBED_CALL(
        reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = skeleton, .rows_out = rows, .room = count,
        .deepest = R2D_SKELETON_EDITOR_TREE_DEEPEST, .active = active, .opened = args->owns->tree->skins_opened,
        .bones_shown = hidden ? args->owns->tree->bones_shown : EMBED_NULL,
        .constraints_shown = hidden ? args->owns->tree->constraints_shown : EMBED_NULL,
        .every_skin = (unsigned int)(every_skin != 0), .skins_read = &listed,
        .images_read = media.files[REDDO2D_MEDIA_IMAGES], .audio_read = media.files[REDDO2D_MEDIA_AUDIO],
        .order_read = skeleton_work_drawn_order(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .slots = skeleton->count.slots}),
        .slot_folders = (unsigned int)(slot_folders != 0));
    skeleton_step_drawn_followed(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    skeleton_act_constraint_picks_followed(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    args->owns->picked->link_row = REDDO2D_NONE;
    const char *const hidden_skin =
        (skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKIN_NAMES}) &&
         (skin != REDDO2D_NONE))
            ? skeleton->skins[skin].name
            : "";
    const char *const hidden_skeleton =
        skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKELETON_NAMES})
            ? skeleton->name
            : "";
    // the rows under a skin follow its row, deeper than it
    int in_skin = 0;
    unsigned int skin_depth = 0u;
    Reddo2dWarnings warnings;
    EMBED_CALL(reddo2d_warning.read, Reddo2dWarningCfg, .skeleton_read = skeleton, .warnings_out = &warnings);
    const unsigned long long failed = skeleton_read_physics_failed(&(SkeletonReadCfg){.state = args->state});
    warnings.kinds[REDDO2D_PROBLEM_PHYSICS_RANGE] |= failed;
    warnings.constraints |= failed;
    skeleton_step_problems_read(&(SkeletonStepCfg){.state = args->state, .owns = args->owns}, skeleton, &warnings,
                                &media);
    for (unsigned int at = 0u; at < args->owns->tree->rows; at += 1u)
    {
        in_skin = (rows[at].kind == REDDO2D_TREE_SKIN) || (in_skin && (rows[at].depth > skin_depth));
        skin_depth = (rows[at].kind == REDDO2D_TREE_SKIN) ? rows[at].depth : skin_depth;
        R2dSkeletonTreeRow *const row = &args->owns->tree->tree[at];
        const R2dSkeletonTreeRowCfg from = {.skeleton_read = skeleton,
                                            .warnings_read = &warnings,
                                            .constraints_read = args->owns->tree->constraints_shown,
                                            .from = &rows[at],
                                            .row_read = row,
                                            .in_skin = in_skin,
                                            .every_skin = every_skin,
                                            .pathed = pathed,
                                            .plain = args->owns->tree->skin_plain,
                                            .active = skin,
                                            .hidden_skin = hidden_skin,
                                            .hidden_skeleton = hidden_skeleton,
                                            .media_read = &media};
        const R2dSkeletonTreeRow made = r2d_skeleton_tree_row.made(&from);
        *row = made;
        row->key_state = R2D_SKELETON_EDITOR_KEY_OFF;
        row->clip = R2D_SKELETON_TREE_CLIP_NONE;
        row->picked = 0u;
        args->owns->tree->tree_places[at] = rows[at].place;
        args->owns->tree->tree_shapes[at] = r2d_skeleton_tree_row.shape(&from);
        const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = at});
        R2dSkeletonTreeRelated related = {.from = &node, .from_count = 1u, .type = REDDO2D_NONE};
        r2d_skeleton_tree_related.found(skeleton, &related);
        row->related = related.types;
        skeleton_step_link_found(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = at});
    }
    g_platform_guard->buf_release(rows, g_skeleton_owner);
    skeleton_edit_tree_picks_found(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    skeleton_edit_tree_searched(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    skeleton_work_replace_aged(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_work_picture_aged(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_folds_put(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .folds = &folds});
    const unsigned int picked = SKELETON_READ_FOUND(r2d_skeleton_tree_find.identified, .id = attachment);
    args->owns->picked->attachment_row =
        (picked < args->owns->tree->rows) ? picked : args->owns->picked->attachment_row;
    args->owns->picked->file_row = skeleton_read_tree_row_kept(&(SkeletonReadCfg){
        .state = args->state, .row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.identified, .id = file)});
    args->owns->picked->folder_row = skeleton_read_tree_row_kept(&(SkeletonReadCfg){
        .state = args->state, .row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.identified, .id = picked_folder)});
    if ((args->owns->picked->file_row != REDDO2D_NONE) &&
        (args->owns->tree->tree[args->owns->picked->file_row].media_lit == 0u))
    {
        // a new list has no selection, and the pick is then alone in it
        skeleton_edit_files_alone(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = args->owns->picked->file_row});
    }
    EMBED_CALL(r2d_skeleton_tree_fold.ended, R2dSkeletonTreeFoldCfg, .folds = &folds, .owner = g_skeleton_owner);
    skeleton_work_drawn_rows(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_hidden_read(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    skeleton_work_visible_setup(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    skeleton_step_shape_followed(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
}
