// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_link.c: Add to Skin and Remove of Spine, for the bones and the constraints of the active skin.
//
// A press on a bone or a constraint in the tree picks it. Add to Skin puts its chain in a list of the active skin, and
// the bone or the constraint takes `skin true`. The mode of Add to Skin then stays on. Each press on a bone or a
// constraint adds it too, until a second press of Add to Skin, Space or Escape.
//
// A bone or a constraint under a skin shows Remove. Remove takes its chain out of that skin. Where no other skin names
// it, it loses its key `skin` too. The writes of one press undo as one step.
//
// A press on the skin icon of a bone or a constraint opens each skin that names it, and picks it under each of them.
// Remove then takes it out of each of those skins, as Spine does
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/text/text.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a new statement at most: the longest statement, a blank, a key and a chain
#define LINK_STATEMENT_BYTES (REDDO2D_STATEMENT + REDDO2D_CHAIN_BYTES + 16u)
// the statements that one press writes at most: each skin, then the bone or the constraint
#define LINK_LINES (REDDO2D_SKINS + 1u)

// the lists of a skin for each kind of a constraint, in the order of REDDO2D_CONSTRAINT_*
static const char *const s_link_keys[] = {"ik", "transform", "path", "physics"};
_Static_assert((sizeof(s_link_keys) / sizeof(s_link_keys[0])) == (REDDO2D_CONSTRAINT_PHYSICS + 1u),
               "s_link_keys must hold a list for each kind of a constraint");

// A statement that the press writes: its line from 0, its new text in the cell and its length, and the units of its
// old text. `written` is 1 where it takes the new text
typedef struct
{
    unsigned long long line;
    const char *put;
    size_t length;
    unsigned long long units;
    int written;
} LinkLine;

// The read of a press: the kind of the record, REDDO2D_TREE_BONE or REDDO2D_TREE_CONSTRAINT, and its place. Then
// whether it adds, and the skins that a removal takes it out of, a bit for each place. Then the text of the view, the
// cell of the new statements with a room for `room` of them, the statements and their count
typedef struct
{
    unsigned int kind;
    unsigned int place;
    int adds;
    unsigned long long removes;
    const char *text;
    unsigned int length;
    char *cell;
    unsigned int room;
    LinkLine lines[LINK_LINES];
    unsigned int count;
} LinkRead;

// The text of the line `line` from 0 of the read into `from` and its length into `length`. 1, or 0 where the text has
// no such line
static int link_line_found(const LinkRead *read, unsigned long long line, const char **from, unsigned int *length)
{
    const char *const end = read->text + read->length;
    const char *at = read->text;
    // the walk jumps from each line end to the next
    for (unsigned long long step = 0ULL; (step < line) && (at != NULL); step += 1ULL)
    {
        const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .val = '\n', .bytes = (size_t)(end - at));
        at = (next != NULL) ? (next + 1) : NULL;
    }
    if (at == NULL)
    {
        return 0;
    }
    const char *const stop = EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .val = '\n', .bytes = (size_t)(end - at));
    *from = at;
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    *length = (unsigned int)(((stop != NULL) ? stop : end) - at);
    return 1;
}

// The statement at the line `line` from 1, written by `edit` with `key_word` and `value_word` into the next part of
// the cell. The next statement of the read keeps it. 1, or 0 where it does not change
static int link_line_put(LinkRead *read, unsigned int line, int (*edit)(const Reddo2dEditCfg *args),
                         const char *key_word, const char *value_word)
{
    const char *from = NULL;
    unsigned int length = 0u;
    if ((line == 0u) || (read->count >= read->room) ||
        !link_line_found(read, (unsigned long long)line - 1ULL, &from, &length))
    {
        return 0;
    }
    char *const put = read->cell + ((size_t)read->count * LINK_STATEMENT_BYTES);
    VerbaLinea out = mmgr_line_over(put, LINK_STATEMENT_BYTES);
    if (!EMBED_CALL(edit, Reddo2dEditCfg, .text = from, .length = length, .key_word = key_word,
                    .value_word = value_word, .out = &out))
    {
        return 0;
    }
    read->lines[read->count] =
        (LinkLine){.line = (unsigned long long)line - 1ULL,
                   .put = put,
                   .length = out.at,
                   .units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = from, .size = length),
                   .written = 1};
    read->count += 1u;
    return 1;
}

// the skins that name the record `place` of the kind `kind` of `skeleton`, a bit for each place. A skin is under
// REDDO2D_SKINS, and so the shift stays inside the word
static unsigned long long link_skins_found(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int place)
{
    const unsigned int sought = REDDO2D_SKELETON_PLACE(kind, place);
    unsigned long long skins = 0ULL;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const Reddo2dSkin *const record = &skeleton->skins[at];
        int names = 0;
        for (unsigned int link = 0u; !names && (link < record->links); link += 1u)
        {
            names = skeleton->links[record->first_link + link] == sought;
        }
        skins |= names ? (1ULL << (at & 63u)) : 0ULL;
    }
    return skins;
}

// the count of the bits of `skins`
static unsigned int link_skins_counted(unsigned long long skins)
{
    unsigned int count = 0u;
    for (unsigned long long rest = skins; rest != 0ULL; rest &= rest - 1ULL)
    {
        count += 1u;
    }
    return count;
}

// The new statements of the press on `skeleton`: each skin, then the record where its key `skin` changes. An add
// writes the active skin, and a removal each skin of `removes` that names the record
static void link_put(const Reddo2dSkeleton *skeleton, void *context)
{
    LinkRead *const read = (LinkRead *)context;
    const unsigned int skin = skeleton_editor_skin_of(skeleton);
    const int bone = read->kind == REDDO2D_TREE_BONE;
    const unsigned int count = bone ? skeleton->count.bones : skeleton->count.constraints;
    if (read->place >= count)
    {
        return;
    }
    const char *const chain = bone ? skeleton->bones[read->place].name : skeleton->constraints[read->place].name;
    const unsigned int line = bone ? skeleton->bones[read->place].line : skeleton->constraints[read->place].line;
    const int skinned = bone ? (skeleton->bones[read->place].value[REDDO2D_BONE_SKIN] != 0.0)
                             : (skeleton->constraints[read->place].value[REDDO2D_CONSTRAINT_SKIN] != 0.0);
    const char *const list = bone ? "bones" : s_link_keys[skeleton->constraints[read->place].kind];
    const unsigned long long skins =
        link_skins_found(skeleton, bone ? REDDO2D_SKELETON_BONE : REDDO2D_SKELETON_CONSTRAINT, read->place);
    const unsigned long long active = (skin != REDDO2D_NONE) ? (1ULL << (skin & 63u)) : 0ULL;
    // an add writes the active skin where it does not name the record, and a removal each skin that names it
    const unsigned long long writes = read->adds ? (active & ~skins) : (read->removes & skins);
    int written = 0;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const int writes_skin = ((writes >> (at & 63u)) & 1ULL) != 0ULL;
        written = (writes_skin &&
                   link_line_put(read, skeleton->skins[at].line,
                                 read->adds ? reddo2d_edit.skin_linked : reddo2d_edit.skin_unlinked, list, chain)) ||
                  written;
    }
    // a record that no skin names after the press loses its key `skin`
    const int keys = read->adds ? !skinned : (skinned && (link_skins_counted(skins & ~writes) == 0u));
    if (written && keys)
    {
        (void)link_line_put(read, line, reddo2d_edit.keyed, "skin", read->adds ? "true" : NULL);
    }
}

static void link_text_read(const EachTextLengthCfg *args)
{
    LinkRead *const read = (LinkRead *)args->context;
    // a text of a view is under REDDO2D_FILE_BYTES and fits an unsigned int
    read->text = args->text;
    read->length = (unsigned int)args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = link_put, .context = read});
}

// The picked record put into the active skin, or out of the skin of its row, in the text of the view `key`. The
// writes are one step of undo. A pick by the skin icon takes it out of each opened skin. 1, or 0 where the text does
// not change
static int link_written(const char *key, int adds)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->link_place == REDDO2D_NONE)
    {
        return 0;
    }
    // the skin of the row is under REDDO2D_SKINS, and so the shift stays inside the word
    const unsigned long long row_skin =
        (editor->link_skin != REDDO2D_NONE) ? (1ULL << (editor->link_skin & 63u)) : 0ULL;
    const unsigned long long removes = editor->link_every ? editor->skins_opened : row_skin;
    LinkRead read = {.kind = editor->link_kind, .place = editor->link_place, .adds = adds, .removes = removes};
    // the cell holds a statement for each skin that the press writes, and one for the record
    read.room = (adds ? 1u : link_skins_counted(removes)) + 1u;
    read.cell = g_platform_guard->temporary_buf_alloc((size_t)read.room * LINK_STATEMENT_BYTES, g_skeleton_owner);
    if (read.cell == NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = link_text_read, .context = &read);
    unsigned int drag = VIEW_DRAG_BEGUN;
    int written = 0;
    for (unsigned int at = 0u; at < read.count; at += 1u)
    {
        const LinkLine *const one = &read.lines[at];
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = one->put,
                                    .length = one->length,
                                    .from = {one->line, 0ULL},
                                    .to = {one->line, one->units},
                                    .drag = drag};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        const int taken =
            EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
        written = written || taken;
        // the first write begins the step of undo, and the next joins it
        drag = taken ? VIEW_DRAG_MOVED : drag;
    }
    g_platform_guard->buf_release(read.cell, g_skeleton_owner);
    return written;
}

// The skin that the row `at` stands under, REDDO2D_NONE for none. The row of the skin comes before it, one shallower,
// with no shallower row between them
static unsigned int link_row_skin(unsigned int at)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int above = at;
    while ((above > 0u) && (editor->tree[above - 1u].depth >= editor->tree[at].depth))
    {
        above -= 1u;
    }
    return ((above > 0u) && (editor->tree[above - 1u].kind == REDDO2D_TREE_SKIN)) ? editor->tree_places[above - 1u]
                                                                                  : REDDO2D_NONE;
}

void skeleton_editor_link_picked(unsigned int at)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int kind = (at < editor->rows) ? editor->tree[at].kind : REDDO2D_TREE_GROUP;
    const int record = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_CONSTRAINT);
    editor->link_kind = record ? kind : REDDO2D_TREE_GROUP;
    editor->link_place = record ? editor->tree_places[at] : REDDO2D_NONE;
    editor->link_row = record ? at : REDDO2D_NONE;
    editor->link_skin = record ? link_row_skin(at) : REDDO2D_NONE;
    editor->link_under = editor->link_skin != REDDO2D_NONE;
    editor->link_every = 0;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        editor->tree[row].picked = 0u;
    }
}

void skeleton_editor_link_found(unsigned int at)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int same = (editor->tree[at].kind == editor->link_kind) && (editor->tree_places[at] == editor->link_place);
    // the row under a skin and the row of the record keep apart by the skin above them. A pick by the skin icon takes
    // the record under each skin
    const unsigned int skin = link_row_skin(at);
    const int found = same && (editor->link_every ? (skin != REDDO2D_NONE) : (skin == editor->link_skin));
    editor->tree[at].picked = (found && editor->link_every) ? 1u : 0u;
    editor->link_row = (found && (editor->link_row == REDDO2D_NONE)) ? at : editor->link_row;
}

// The skins that name the record of the press, read from the text of the view
static void link_skins_read(const Reddo2dSkeleton *skeleton, void *context)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int bone = editor->link_kind == REDDO2D_TREE_BONE;
    *(unsigned long long *)context =
        link_skins_found(skeleton, bone ? REDDO2D_SKELETON_BONE : REDDO2D_SKELETON_CONSTRAINT, editor->link_place);
}

static void link_skins_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = link_skins_read, .context = args->context});
}

unsigned int r2d_skeleton_editor_skin_row(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].dot != R2D_SKELETON_TREE_DOT_SKIN))
    {
        return 0u;
    }
    skeleton_editor_link_picked(args->at);
    unsigned long long skins = 0ULL;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = link_skins_text_read,
                     .context = &skins);
    if (skins == 0ULL)
    {
        return 0u;
    }
    editor->skins_opened = skins;
    editor->link_under = 1;
    editor->link_every = 1;
    skeleton_editor_tree_read();
    return (editor->link_row < editor->rows) ? editor->tree[editor->link_row].line : 0u;
}

int r2d_skeleton_editor_skin_added(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int ends = editor->skin_adding;
    editor->skin_adding = !ends;
    return ends ? 0 : link_written(args->key, 1);
}

int r2d_skeleton_editor_skin_linked(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return (editor->skin_adding && !editor->link_under) ? link_written(args->key, 1) : 0;
}

int r2d_skeleton_editor_skin_removed(const R2dSkeletonEditorCfg *args)
{
    return g_skeleton_editor.link_under ? link_written(args->key, 0) : 0;
}
