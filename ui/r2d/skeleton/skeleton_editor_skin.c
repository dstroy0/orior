// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_skin.c: the active skin of the skeleton editor, as Spine sets it. Each skin in the tree has a
// visibility dot, and the skin `default` has none. A press on the dot of a skin makes it the active skin. A press on
// the dot of the active skin leaves no skin active. The tree shows the attachments of the active skin under their
// placeholders.
//
// A press on the group Skins picks it, and New Skin then shows under the tree. New Skin puts the block of a new skin
// into the text (edit_skin.c), and the cursor goes to its statement. A press on a `slot` picks it, and New Skin
// Placeholder then shows. It puts a `placeholder` statement after the statement of the `slot`. A press on a skin picks
// it, and Duplicate then shows (skeleton_editor_duplicate.c).
//
// The pose of the editor takes the active skin (pose.h). While a skin is active, the pose bake draws each frame on
// show in that skin, and its bones and outlines show (skeleton_editor_pose.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/text/text.h"
#include "memoria_operor/memoria_operor.h"

// The bytes of the longest block. That is the word `placeholder` and a blank, a chain, two line breaks and the end of
// the text
#define SKIN_BLOCK_BYTES (REDDO2D_CHAIN_BYTES + 16u)

// The read of New Skin and New Skin Placeholder. First come the `slot` of a placeholder, REDDO2D_NONE for a skin, and
// the text of the view and its length. Then the block that goes in, its length, and the place where it goes, as a line
// from 0 and a column. Last comes the line of the new statement from 1, 0 for none
typedef struct
{
    unsigned int slot;
    // 1 for the statement of a new event
    int event;
    const char *text;
    unsigned long long length;
    char block[SKIN_BLOCK_BYTES];
    unsigned long long block_length;
    unsigned long long place_line;
    unsigned long long place_units;
    unsigned int line;
} SkinNew;

unsigned int skeleton_editor_skin_of(const Reddo2dSkeleton *skeleton)
{
    const unsigned int skin = g_skeleton_editor.skin;
    return (skin < skeleton->count.skins) ? skin : REDDO2D_NONE;
}

int skeleton_editor_link_held(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return (editor->link_row < editor->rows) &&
           (skeleton_editor_cursor_line() == (unsigned long long)editor->tree[editor->link_row].line);
}

unsigned int skeleton_editor_properties(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int skinned = editor->skin != REDDO2D_NONE;
    // The selected attachment of the viewport shows its properties before each pick of the tree. A mesh and a region
    // show those of their row
    if ((editor->shape != 0u) && !skeleton_editor_mesh_shaped() && (editor->shape_type != REDDO2D_ATTACHMENT_REGION))
    {
        const unsigned int polygon = (editor->shape_type == REDDO2D_ATTACHMENT_CLIPPING)
                                         ? R2D_SKELETON_PROPERTIES_CLIPPING
                                         : R2D_SKELETON_PROPERTIES_BOUNDINGBOX;
        return (editor->shape_type == REDDO2D_ATTACHMENT_PATH) ? R2D_SKELETON_PROPERTIES_PATH : polygon;
    }
    // Add to Skin takes the active skin, and Remove the skins of the rows of the pick
    const int held = skeleton_editor_link_held();
    if (editor->group_picked == REDDO2D_TREE_SKINS)
    {
        return R2D_SKELETON_PROPERTIES_SKINS;
    }
    if (editor->group_picked == REDDO2D_TREE_EVENTS)
    {
        return R2D_SKELETON_PROPERTIES_EVENTS;
    }
    if (editor->group_picked == REDDO2D_TREE_CONSTRAINTS)
    {
        const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
        return setup ? R2D_SKELETON_PROPERTIES_CONSTRAINTS : R2D_SKELETON_PROPERTIES_NONE;
    }
    if (editor->event_picked != REDDO2D_NONE)
    {
        return R2D_SKELETON_PROPERTIES_NONE;
    }
    if (editor->slot_picked != REDDO2D_NONE)
    {
        return R2D_SKELETON_PROPERTIES_SLOT;
    }
    // Add to Skin stays while its mode is on
    if ((editor->skin_row != REDDO2D_NONE) && !editor->skin_adding)
    {
        return R2D_SKELETON_PROPERTIES_SKIN;
    }
    if (!editor->skin_adding && skeleton_editor_parent_shown())
    {
        return R2D_SKELETON_PROPERTIES_ATTACHMENT;
    }
    if (!editor->skin_adding && (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_NONE))
    {
        return R2D_SKELETON_PROPERTIES_MESH;
    }
    if (skinned && (editor->skin_adding || (held && !editor->link_under)))
    {
        return R2D_SKELETON_PROPERTIES_LINK;
    }
    if (held && editor->link_under)
    {
        return R2D_SKELETON_PROPERTIES_UNLINK;
    }
    return skeleton_editor_new_offered() ? R2D_SKELETON_PROPERTIES_BONE : R2D_SKELETON_PROPERTIES_NONE;
}

unsigned int skeleton_editor_picked_row(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->group_picked != REDDO2D_NONE)
    {
        return editor->group_row;
    }
    if (editor->event_picked != REDDO2D_NONE)
    {
        return editor->event_row;
    }
    if (editor->slot_picked != REDDO2D_NONE)
    {
        return editor->slot_row;
    }
    if (editor->skin_row != REDDO2D_NONE)
    {
        return editor->skin_row;
    }
    // a bone or a constraint under a skin lights its own row, and not the row of the record
    return (editor->link_under && skeleton_editor_link_held()) ? editor->link_row : REDDO2D_NONE;
}

int skeleton_editor_skinned(void)
{
    return g_skeleton_editor.skin != REDDO2D_NONE;
}

// 1 where the row `row` of the tree is a skin with a visibility dot, which each skin but `default` has
static int skin_dotted(unsigned int row)
{
    const R2dSkeletonTreeRow *const held = &g_skeleton_editor.tree[row];
    return (held->kind == REDDO2D_TREE_SKIN) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = held->name, .other = "default", .cap = REDDO2D_CHAIN_BYTES);
}

void skeleton_editor_skin_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int shown =
            (editor->tree_places[row] == editor->skin) ? R2D_SKELETON_TREE_DOT_ON : R2D_SKELETON_TREE_DOT_OFF;
        // the skin icon of a bone or a constraint stays
        const unsigned int kept = (editor->tree[row].dot == R2D_SKELETON_TREE_DOT_SKIN) ? R2D_SKELETON_TREE_DOT_SKIN
                                                                                        : R2D_SKELETON_TREE_DOT_NONE;
        editor->tree[row].dot = skin_dotted(row) ? shown : kept;
    }
}

int r2d_skeleton_editor_skinned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || !skin_dotted(args->at))
    {
        return 0;
    }
    const unsigned int place = editor->tree_places[args->at];
    editor->skin = (editor->skin == place) ? REDDO2D_NONE : place;
    // the active skin chooses the bones and the attachments whose keys show
    skeleton_editor_tree_read();
    skeleton_editor_sheet_read();
    skeleton_editor_frame_read();
    return 1;
}

void r2d_skeleton_editor_tree_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int inside = args->at < editor->rows;
    const int ordered = editor->group_picked == REDDO2D_TREE_DRAW_ORDER;
    const int group = inside && (editor->tree[args->at].kind == REDDO2D_TREE_GROUP);
    editor->group_picked = group ? editor->tree_places[args->at] : REDDO2D_NONE;
    editor->group_row = group ? args->at : REDDO2D_NONE;
    const int event = inside && (editor->tree[args->at].kind == REDDO2D_TREE_EVENT);
    editor->event_picked = event ? editor->tree_places[args->at] : REDDO2D_NONE;
    editor->event_row = event ? args->at : REDDO2D_NONE;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->event_name, .src = event ? editor->tree[args->at].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    const int constrains = inside && (editor->tree[args->at].kind == REDDO2D_TREE_CONSTRAINT);
    editor->constraint_picked = constrains ? editor->tree_places[args->at] : REDDO2D_NONE;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->constraint_name,
               .src = constrains ? editor->tree[args->at].name : "", .cap = REDDO2D_CHAIN_BYTES);
    skeleton_editor_constraint_picks_alone();
    editor->slot_drawn = inside && (editor->tree[args->at].kind == REDDO2D_TREE_DRAWN);
    const int slot = editor->slot_drawn || (inside && (editor->tree[args->at].kind == REDDO2D_TREE_SLOT));
    editor->slot_picked = slot ? editor->tree_places[args->at] : REDDO2D_NONE;
    editor->slot_row = slot ? args->at : REDDO2D_NONE;
    const int skin = inside && (editor->tree[args->at].kind == REDDO2D_TREE_SKIN);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->skin_picked, .src = skin ? editor->tree[args->at].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    editor->skin_row = skin ? args->at : REDDO2D_NONE;
    editor->duplicate_open = 0;
    const int attached = inside && (editor->tree[args->at].kind == REDDO2D_TREE_ATTACHMENT);
    editor->attachment_row = attached ? args->at : REDDO2D_NONE;
    editor->parenting = 0;
    skeleton_editor_choose_ended();
    skeleton_editor_link_picked(args->at);
    // the Dopesheet shows the record of the draw order with Draw Order as the selection
    if (ordered != (editor->group_picked == REDDO2D_TREE_DRAW_ORDER))
    {
        skeleton_editor_sheet_read();
    }
}

// The count of the line breaks of the `length` bytes at `text`. The walk jumps from each line break to the next
static unsigned long long skin_breaks_counted(const char *text, unsigned long long length)
{
    unsigned long long breaks = 0ULL;
    const char *const end = text + length;
    const char *at = text;
    while (at < end)
    {
        const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .val = '\n', .bytes = (size_t)(end - at));
        if (next == NULL)
        {
            break;
        }
        breaks += 1ULL;
        at = next + 1;
    }
    return breaks;
}

void skeleton_editor_text_end(const char *text, unsigned long long length, unsigned long long *line,
                              unsigned long long *units)
{
    const char *const last = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = text, .cap = length, .byte = '\n');
    const char *const tail = (last != NULL) ? (last + 1) : text;
    *line = skin_breaks_counted(text, length);
    // the last line of a text under REDDO2D_FILE_BYTES fits a size_t
    *units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = tail, .size = (size_t)((text + length) - tail));
}

// The block of a new skin or a new skin placeholder of `skeleton`, and its place in the text of the read. A place past
// the last line is the end of the text. A text with no line break at its end takes one before the block
static void skin_new_put(const Reddo2dSkeleton *skeleton, void *context)
{
    SkinNew *const made = (SkinNew *)context;
    unsigned long long breaks = 0ULL;
    unsigned long long units = 0ULL;
    skeleton_editor_text_end(made->text, made->length, &breaks, &units);
    const int open = (made->length > 0ULL) && (made->text[made->length - 1ULL] != '\n');
    VerbaLinea out = mmgr_line_over(made->block, sizeof(made->block));
    (void)mmgr_line_put_n(&out, "\n", open ? 1u : 0u);
    const size_t opened = out.at;
    unsigned int before = 0u;
    int (*const block)(const Reddo2dEditCfg *) =
        made->event ? reddo2d_edit_event.made
                    : ((made->slot != REDDO2D_NONE) ? reddo2d_edit.placeholder_made : reddo2d_edit.skin_made);
    const int written = EMBED_CALL(block, Reddo2dEditCfg, .skeleton_read = skeleton, .slot = made->slot, .out = &out,
                                   .lines_out = &before);
    if (!written)
    {
        return;
    }
    // a line inside the text needs no line break before the block
    const int past = (before != 0u) && ((((unsigned long long)before - 1ULL) > breaks) ||
                                        ((((unsigned long long)before - 1ULL) == breaks) && open));
    before = past ? 0u : before;
    if ((before != 0u) && open)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = made->block, .src = made->block + opened,
                   .bytes = out.at - opened);
        out.at -= opened;
    }
    made->block_length = out.at;
    made->place_line = (before != 0u) ? ((unsigned long long)before - 1ULL) : breaks;
    made->place_units = (before == 0u) ? units : 0ULL;
    // the count of the lines of a text under REDDO2D_FILE_BYTES fits an unsigned int
    made->line = (before != 0u) ? before : (unsigned int)(breaks + (open ? 2ULL : 1ULL));
}

static void skin_text_read(const EachTextLengthCfg *args)
{
    SkinNew *const made = (SkinNew *)args->context;
    made->text = args->text;
    made->length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = skin_new_put, .context = made});
}

// The block of the read put into the text of the view `key` as one step of undo. The line of its statement from 1, or
// 0 where the text takes no block
static unsigned int skin_new_written(const char *key, SkinNew *made)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = skin_text_read, .context = made);
    if (made->line == 0u)
    {
        return 0u;
    }
    const ViewInput put = {.type = VIEW_REPLACE,
                           .text = made->block,
                           .length = made->block_length,
                           .from = {made->place_line, made->place_units},
                           .to = {made->place_line, made->place_units},
                           .drag = VIEW_DRAG_NONE};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return (EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &put, .err_msg = &err_msg) != 0)
               ? made->line
               : 0u;
}

unsigned int r2d_skeleton_editor_placeholder_made(const R2dSkeletonEditorCfg *args)
{
    const unsigned int slot = g_skeleton_editor.slot_picked;
    if (slot == REDDO2D_NONE)
    {
        return 0u;
    }
    SkinNew made = {.slot = slot, .line = 0u};
    return skin_new_written(args->key, &made);
}

unsigned int skeleton_editor_event_written(const char *key)
{
    SkinNew made = {.slot = REDDO2D_NONE, .event = 1, .line = 0u};
    return skin_new_written(key, &made);
}

unsigned int r2d_skeleton_editor_skin_made(const R2dSkeletonEditorCfg *args)
{
    SkinNew made = {.slot = REDDO2D_NONE, .line = 0u};
    return skin_new_written(args->key, &made);
}
