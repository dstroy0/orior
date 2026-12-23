// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_parent.c: Set Parent of Spine for an attachment. A press on an attachment in the tree picks it, and
// Set Parent shows under the tree while a skin is active. Set Parent then takes the next press in the tree.
//
// A press on a skin placeholder moves the attachment into the active skin for that placeholder (edit_parent.c). A press
// on the attachment under a placeholder does the same, and the old attachment goes. A region then takes the transform
// of the old region. The change is one step of undo, and it ends the mode. A press on another row changes nothing, and
// the mode stays.
//
// New Skin Placeholder stands beside Set Parent. It moves the attachment into the active skin for a new placeholder
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/platform/platform.h"

// the bytes that a statement adds at most, past its own bytes: three names, a number and the words between them
#define PARENT_ADDS ((3u * REDDO2D_CHAIN_BYTES) + 64u)

// The read of a move: the run of the text that it changes, the line of the picked attachment, and the row of the press.
// The row is REDDO2D_NONE for a new placeholder
typedef struct
{
    SkeletonEditorRun run;
    unsigned int line;
    unsigned int row;
} ParentRead;

int skeleton_editor_attachment_held(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int row = editor->attachment_row;
    return (row < editor->rows) && (editor->tree[row].kind == REDDO2D_TREE_ATTACHMENT) &&
           (skeleton_editor_cursor_line() == (unsigned long long)editor->tree[row].line);
}

int skeleton_editor_parent_shown(void)
{
    return skeleton_editor_skinned() && skeleton_editor_attachment_held();
}

int skeleton_editor_parenting(void)
{
    return g_skeleton_editor.parenting && skeleton_editor_parent_shown();
}

void r2d_skeleton_parent_turned(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const int on = skeleton_editor_parenting() || skeleton_editor_bone_parenting();
    g_skeleton_editor.parenting = !on && (skeleton_editor_parent_shown() || skeleton_editor_bone_parents());
}

// The change of the move in `skeleton` into a cell of the temporary tier. The moved text is text of the file, and each
// changed statement adds names. Thus the text twice, with names for each statement, bounds the change
static void parent_made(const Reddo2dSkeleton *skeleton, void *context)
{
    ParentRead *const read = (ParentRead *)context;
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int skin = skeleton_editor_skin_of(skeleton);
    const int renewed = read->row == REDDO2D_NONE;
    unsigned int source = REDDO2D_NONE;
    for (unsigned int at = 0u; (source == REDDO2D_NONE) && (at < skeleton->count.attachments); at += 1u)
    {
        source = (skeleton->attachments[at].line == read->line) ? at : source;
    }
    const unsigned int place = renewed ? source : editor->tree_places[read->row];
    // the row is of the last read of the tree, and an edit of the text can move its record
    if ((skin == REDDO2D_NONE) || (source == REDDO2D_NONE) || (place >= skeleton->count.attachments) ||
        (!renewed && (skeleton->attachments[place].line != editor->tree[read->row].line)))
    {
        return;
    }
    const Reddo2dAttachment *const target = &skeleton->attachments[place];
    // a press on the old attachment copies its transform, and a press on the placeholder does not
    const unsigned int options =
        (!renewed && (editor->tree[read->row].kind == REDDO2D_TREE_ATTACHMENT)) ? REDDO2D_PARENT_TRANSFORM : 0u;
    const size_t statements = (size_t)skeleton->count.attachments + skeleton->count.keys + 2u;
    // a text is under REDDO2D_FILE_BYTES, and so the bytes are far inside a size
    const size_t room = (2u * (size_t)read->run.length) + (statements * PARENT_ADDS);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    int (*const move)(const Reddo2dEditCfg *) =
        renewed ? reddo2d_edit.placeholder_parented : reddo2d_edit.attachment_parented;
    const int made = EMBED_CALL(move, Reddo2dEditCfg, .skeleton_read = skeleton,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .text = read->run.text, .length = (unsigned int)read->run.length, .attachment = source,
                                .skin = skin, .slot = target->slot, .value_word = target->name, .options = options,
                                .out = &out, .places_out = places, .lines_out = &line, .owner = g_skeleton_owner);
    skeleton_editor_run_made(&read->run, places, out.at, made ? line : 0u);
}

static void parent_text_read(const EachTextLengthCfg *args)
{
    ParentRead *const read = (ParentRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = parent_made, .context = read});
}

// The picked attachment of the view `key` moved to the placeholder of the row `row`, REDDO2D_NONE for a new one. Set
// Parent then ends. The line of the attachment from 1, or 0 where the text does not change
static unsigned int parent_moved(const char *key, unsigned int row)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    ParentRead read = {.line = editor->tree[editor->attachment_row].line, .row = row};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = parent_text_read, .context = &read);
    const unsigned int line = skeleton_editor_run_put(key, &read.run);
    if (line != 0u)
    {
        editor->parenting = 0;
        editor->attachment_row = REDDO2D_NONE;
    }
    return line;
}

unsigned int r2d_skeleton_parent_made(const R2dSkeletonEditorCfg *args)
{
    return skeleton_editor_parent_shown() ? parent_moved(args->key, REDDO2D_NONE) : 0u;
}

unsigned int r2d_skeleton_parent_put(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (skeleton_editor_bone_parenting())
    {
        return r2d_skeleton_parent_bone_put(args);
    }
    if (!skeleton_editor_parenting() || (args->at >= editor->rows))
    {
        return 0u;
    }
    const unsigned int kind = editor->tree[args->at].kind;
    // the attachments of each skin follow their placeholder, and those of the skin `default` follow their `slot`
    unsigned int above = args->at;
    while ((above > 0u) &&
           ((editor->tree[above].kind == REDDO2D_TREE_ATTACHMENT) || (editor->tree[above].kind == REDDO2D_TREE_VACANT)))
    {
        above -= 1u;
    }
    const int under = (kind == REDDO2D_TREE_ATTACHMENT) && (editor->tree[above].kind == REDDO2D_TREE_PLACEHOLDER);
    if ((kind != REDDO2D_TREE_PLACEHOLDER) && (kind != REDDO2D_TREE_VACANT) && !under)
    {
        return 0u;
    }
    return parent_moved(args->key, args->at);
}
