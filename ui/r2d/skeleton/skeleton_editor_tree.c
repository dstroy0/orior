// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_tree.c: the read of the text of a view into a skeleton, and the tree of the editor. The read counts
// the tables of the text first, then takes one temporary cell at that count, and gives it back after the use.
//
// The tree reads the text of the view on show at each new sheet. Its rows go first into a temporary cell at their
// count. Then each row goes into the table of the editor with the name that it shows, and the cell goes back. The
// table is a cell of the persistent tier, and a count past its room takes a larger cell
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "cellularum_laboro/cellularum_laboro.h"

int skeleton_editor_read(const SkeletonEditorRead *args)
{
    Reddo2dSkeletonCounts counts;
    if ((args->length >= REDDO2D_FILE_BYTES) ||
        // a text under REDDO2D_FILE_BYTES fits an unsigned int
        (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                    .length = (unsigned int)args->length, .counts_out = &counts) != REDDO2D_READ))
    {
        return 0;
    }
    // the tables of a text under REDDO2D_FILE_BYTES fit a size_t
    const size_t bytes = (size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    void *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    const int read =
        EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = args->text, .length = (unsigned int)args->length,
                   .skeleton = &skeleton, .owner = g_skeleton_owner, .line_out = &line) == REDDO2D_READ;
    if (read)
    {
        args->use(&skeleton, args->context);
    }
    g_platform_guard->buf_release(cell, g_skeleton_owner);
    return read;
}

// 1 where the row `row` of `skeleton` is a bone or a constraint with `skin true`, which shows the skin icon of Spine
static int tree_skinned(const Reddo2dSkeleton *skeleton, const Reddo2dTreeRow *row)
{
    const int bone = (row->kind == REDDO2D_TREE_BONE) && (row->place < skeleton->count.bones);
    const int constraint = (row->kind == REDDO2D_TREE_CONSTRAINT) && (row->place < skeleton->count.constraints);
    return (bone && (skeleton->bones[row->place].value[REDDO2D_BONE_SKIN] != 0.0)) ||
           (constraint && (skeleton->constraints[row->place].value[REDDO2D_CONSTRAINT_SKIN] != 0.0));
}

// Room in the table of the editor for `count` rows. 1, or 0 where the pool gives no larger cell and the table keeps its
// old rows
static int tree_room_taken(unsigned int count)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (count <= editor->tree_room)
    {
        return 1;
    }
    const size_t row_bytes = sizeof(R2dSkeletonTreeRow) + (2u * sizeof(unsigned int));
    char *const cell = g_platform_guard->persistent_buf_alloc((size_t)count * row_bytes, g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (editor->tree != NULL)
    {
        g_platform_guard->buf_release(editor->tree, g_skeleton_owner);
    }
    // the rows come first, then the shapes and the places. Each part is at the alignment of an unsigned int
    editor->tree = (R2dSkeletonTreeRow *)(void *)cell;
    editor->tree_shapes = (unsigned int *)(void *)(cell + ((size_t)count * sizeof(R2dSkeletonTreeRow)));
    editor->tree_places = editor->tree_shapes + count;
    editor->tree_room = count;
    return 1;
}

// The rows of the tree of `skeleton` into a temporary cell at their count. The attachments of the active skin stand
// under their placeholders, and its bones and constraints under it. Each row goes into the table of the editor with
// the name that it shows, and the cell goes back
static void tree_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    SkeletonEditor *const editor = &g_skeleton_editor;
    // the tree takes the place of the active skin plus 1, and 0 for none
    const unsigned int skin = skeleton_editor_skin_of(skeleton);
    const unsigned int active = (skin != REDDO2D_NONE) ? (skin + 1u) : 0u;
    EMBED_CALL(reddo2d_pose.active, Reddo2dPoseCfg, .skeleton_read = skeleton, .skin = skin,
               .every_bone = !skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN),
               .bones_out = editor->bones_shown, .constraints_out = editor->constraints_shown);
    const int hidden = skeleton_editor_setting_on(R2D_SKELETON_SETTING_TREE_SKIN);
    int skinned = 0;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        skinned = skinned || (skeleton->bones[at].value[REDDO2D_BONE_SKIN] != 0.0);
    }
    editor->bones_skinned = skinned;
    const unsigned int count = EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = skeleton,
                                          .active = active, .opened = editor->skins_opened);
    if ((count > R2D_SKELETON_EDITOR_TREE_ROWS) || !tree_room_taken(count))
    {
        return;
    }
    Reddo2dTreeRow *const rows =
        g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(Reddo2dTreeRow), g_skeleton_owner);
    if (rows == NULL)
    {
        return;
    }
    editor->rows = EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = skeleton, .rows_out = rows,
                              .room = count, .deepest = R2D_SKELETON_EDITOR_TREE_DEEPEST, .active = active,
                              .opened = editor->skins_opened, .bones_shown = hidden ? editor->bones_shown : NULL,
                              .constraints_shown = hidden ? editor->constraints_shown : NULL);
    editor->skins_row = REDDO2D_NONE;
    editor->slot_row = REDDO2D_NONE;
    editor->link_row = REDDO2D_NONE;
    // the rows under a skin follow its row, deeper than it
    int in_skin = 0;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        in_skin = (rows[at].kind == REDDO2D_TREE_SKIN) || (in_skin && (rows[at].depth > 1u));
        R2dSkeletonTreeRow *const row = &editor->tree[at];
        row->kind = rows[at].kind;
        row->depth = rows[at].depth;
        row->line = rows[at].line;
        row->key_state = R2D_SKELETON_EDITOR_KEY_OFF;
        row->dot =
            (!in_skin && tree_skinned(skeleton, &rows[at])) ? R2D_SKELETON_TREE_DOT_SKIN : R2D_SKELETON_TREE_DOT_NONE;
        row->picked = 0u;
        editor->tree_places[at] = rows[at].place;
        editor->skins_row =
            ((rows[at].kind == REDDO2D_TREE_GROUP) && (rows[at].place == REDDO2D_TREE_SKINS)) ? at : editor->skins_row;
        editor->slot_row =
            ((rows[at].kind == REDDO2D_TREE_SLOT) && (rows[at].place == editor->slot_picked)) ? at : editor->slot_row;
        const int path = (rows[at].kind == REDDO2D_TREE_ATTACHMENT) && (rows[at].place < skeleton->count.attachments) &&
                         (skeleton->attachments[rows[at].place].type == REDDO2D_ATTACHMENT_PATH);
        editor->tree_shapes[at] = path ? rows[at].place : REDDO2D_NONE;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name,
                   .src = EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = skeleton, .row = &rows[at]),
                   .cap = REDDO2D_CHAIN_BYTES);
        skeleton_editor_link_found(at);
    }
    g_platform_guard->buf_release(rows, g_skeleton_owner);
    skeleton_editor_shape_followed(skeleton);
}

static void tree_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = tree_rows_made, .context = NULL});
}

void skeleton_editor_tree_read(void)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = g_skeleton_editor.key, .each = tree_text_read,
                     .context = NULL);
}

int skeleton_editor_bone_shown(unsigned int bone)
{
    const unsigned long long *const bits = g_skeleton_editor.bones_shown;
    // a place past the bones has no bit, and so shows
    return (bone >= REDDO2D_BONES) || (((bits[bone >> 6u] >> (bone & 63u)) & 1ULL) != 0ULL);
}

int skeleton_editor_active_kept(const Reddo2dSkeleton *skeleton, unsigned int target, unsigned int timeline)
{
    (void)skeleton;
    (void)timeline;
    return (REDDO2D_SKELETON_KIND(target) != REDDO2D_SKELETON_BONE) ||
           skeleton_editor_bone_shown(REDDO2D_SKELETON_INDEX(target));
}
