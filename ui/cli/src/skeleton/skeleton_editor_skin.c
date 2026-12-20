// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_skin.c: the active skin of the skeleton editor, as Spine sets it. Each skin in the tree has a
// visibility dot, and the skin `default` has none. A press on the dot of a skin makes it the active skin. A press on
// the dot of the active skin leaves no skin active. The tree shows the attachments of the active skin under their
// placeholders.
//
// A press on the group Skins picks it, and New Skin then shows under the tree. New Skin puts the block of a new skin
// into the text (edit_skin.c), and the cursor goes to its statement.
//
// The pose of the editor takes the active skin (pose.h). While a skin is active, the pose bake draws each frame on
// show in that skin, and its bones and outlines show (skeleton_editor_pose.c)
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/text/text.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of the block of a new skin: the word, a name, two line breaks and `end`
#define SKIN_BLOCK_BYTES (REDDO2D_CHAIN_BYTES + 16u)

// The read of New Skin: the text of the view and its length. Then the block that goes in, its length, and the place
// where it goes, as a line from 0 and a column. Last comes the line of the new statement from 1, 0 for none
typedef struct
{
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

int skeleton_editor_skinned(void)
{
    return g_skeleton_editor.skin != REDDO2D_NONE;
}

// 1 where the row `row` of the tree is a skin with a visibility dot, which each skin but `default` has
static int skin_dotted(unsigned int row)
{
    const CliSkeletonTreeRow *const held = &g_skeleton_editor.tree[row];
    return (held->kind == REDDO2D_TREE_SKIN) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = held->name, .other = "default", .cap = REDDO2D_CHAIN_BYTES);
}

void skeleton_editor_skin_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const unsigned int shown =
            (editor->tree_places[row] == editor->skin) ? CLI_SKELETON_TREE_DOT_ON : CLI_SKELETON_TREE_DOT_OFF;
        editor->tree[row].dot = skin_dotted(row) ? shown : CLI_SKELETON_TREE_DOT_NONE;
    }
}

int cli_skeleton_editor_skinned(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || !skin_dotted(args->at))
    {
        return 0;
    }
    const unsigned int place = editor->tree_places[args->at];
    editor->skin = (editor->skin == place) ? REDDO2D_NONE : place;
    skeleton_editor_tree_read();
    skeleton_editor_frame_read();
    return 1;
}

void cli_skeleton_editor_tree_picked(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->skins_picked = (args->at < editor->rows) && (editor->tree[args->at].kind == REDDO2D_TREE_GROUP) &&
                           (editor->tree_places[args->at] == REDDO2D_TREE_SKINS);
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

// The block of a new skin of `skeleton` and its place in the text of the read. A text with no line break at its end
// takes one before the block
static void skin_new_put(const Reddo2dSkeleton *skeleton, void *context)
{
    SkinNew *const made = (SkinNew *)context;
    const unsigned long long breaks = skin_breaks_counted(made->text, made->length);
    const int open = (made->length > 0ULL) && (made->text[made->length - 1ULL] != '\n');
    VerbaLinea out = mmgr_line_over(made->block, sizeof(made->block));
    (void)mmgr_line_put_n(&out, "\n", open ? 1u : 0u);
    unsigned int before = 0u;
    if (!EMBED_CALL(reddo2d_edit.skin_made, Reddo2dEditCfg, .skeleton_read = skeleton, .out = &out,
                    .lines_out = &before))
    {
        return;
    }
    const char *const last =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = made->text, .cap = made->length, .byte = '\n');
    const char *const tail = (last != NULL) ? (last + 1) : made->text;
    made->block_length = out.at;
    made->place_line = (before != 0u) ? ((unsigned long long)before - 1ULL) : breaks;
    // the last line of a text under REDDO2D_FILE_BYTES fits a size_t
    made->place_units = ((before == 0u) && open) ? EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = tail,
                                                              .size = (size_t)((made->text + made->length) - tail))
                                                 : 0ULL;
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

unsigned int cli_skeleton_editor_skin_made(const CliSkeletonEditorCfg *args)
{
    SkinNew made = {.line = 0u};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = skin_text_read,
                     .context = &made);
    if (made.line == 0u)
    {
        return 0u;
    }
    const ViewInput put = {.type = VIEW_REPLACE,
                           .text = made.block,
                           .length = made.block_length,
                           .from = {made.place_line, made.place_units},
                           .to = {made.place_line, made.place_units},
                           .drag = VIEW_DRAG_NONE};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return (EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &put, .err_msg = &err_msg) != 0)
               ? made.line
               : 0u;
}
