// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_link.c: Add to Skin and Remove of Spine, for the bones and the constraints of the active skin.
//
// A press on a bone or a constraint in the tree picks it. Add to Skin puts its chain in a list of the active skin, and
// the bone or the constraint takes `skin true`. The mode of Add to Skin then stays on. Each press on a bone or a
// constraint adds it too, until a second press of Add to Skin, Space or Escape.
//
// A bone or a constraint under the active skin shows Remove. Remove takes its chain out of the skin. Where no other
// skin names it, it loses its key `skin` too. The writes of one press undo as one step
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/text/text.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a new statement at most: the longest statement, a blank, a key and a chain
#define LINK_STATEMENT_BYTES (REDDO2D_STATEMENT + REDDO2D_CHAIN_BYTES + 16u)
// the statements that one press writes: the skin, then the bone or the constraint
#define LINK_LINES 2u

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
// whether it adds, the text of the view, the cell of the new statements, and the statements
typedef struct
{
    unsigned int kind;
    unsigned int place;
    int adds;
    const char *text;
    unsigned int length;
    char *cell;
    LinkLine lines[LINK_LINES];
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

// The statement at the line `line` from 1, written by `edit` with `key_word` and `value_word` into the half `half` of
// the cell. The statement `half` of the read keeps it
static void link_line_put(LinkRead *read, unsigned int half, unsigned int line, int (*edit)(const Reddo2dEditCfg *args),
                          const char *key_word, const char *value_word)
{
    const char *from = NULL;
    unsigned int length = 0u;
    if ((line == 0u) || !link_line_found(read, (unsigned long long)line - 1ULL, &from, &length))
    {
        return;
    }
    char *const put = read->cell + ((size_t)half * LINK_STATEMENT_BYTES);
    VerbaLinea out = mmgr_line_over(put, LINK_STATEMENT_BYTES);
    if (!EMBED_CALL(edit, Reddo2dEditCfg, .text = from, .length = length, .key_word = key_word,
                    .value_word = value_word, .out = &out))
    {
        return;
    }
    read->lines[half] =
        (LinkLine){.line = (unsigned long long)line - 1ULL,
                   .put = put,
                   .length = out.at,
                   .units = EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = from, .size = length),
                   .written = 1};
}

// the count of the skins that name the record `place` of the kind `kind` of `skeleton`, and the active skin `skin`
// names it where `named_out` takes 1
static unsigned int link_skins_counted(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int place,
                                       unsigned int skin, int *named_out)
{
    const unsigned int sought = REDDO2D_SKELETON_PLACE(kind, place);
    unsigned int skins = 0u;
    *named_out = 0;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const Reddo2dSkin *const record = &skeleton->skins[at];
        int names = 0;
        for (unsigned int link = 0u; !names && (link < record->links); link += 1u)
        {
            names = skeleton->links[record->first_link + link] == sought;
        }
        skins += names ? 1u : 0u;
        *named_out = *named_out || (names && (at == skin));
    }
    return skins;
}

// The new statements of the press on `skeleton`: the skin, then the record where its key `skin` changes
static void link_put(const Reddo2dSkeleton *skeleton, void *context)
{
    LinkRead *const read = (LinkRead *)context;
    const unsigned int skin = skeleton_editor_skin_of(skeleton);
    const int bone = read->kind == REDDO2D_TREE_BONE;
    const unsigned int count = bone ? skeleton->count.bones : skeleton->count.constraints;
    if ((skin == REDDO2D_NONE) || (read->place >= count))
    {
        return;
    }
    const char *const chain = bone ? skeleton->bones[read->place].name : skeleton->constraints[read->place].name;
    const unsigned int line = bone ? skeleton->bones[read->place].line : skeleton->constraints[read->place].line;
    const int skinned = bone ? (skeleton->bones[read->place].value[REDDO2D_BONE_SKIN] != 0.0)
                             : (skeleton->constraints[read->place].value[REDDO2D_CONSTRAINT_SKIN] != 0.0);
    const char *const list = bone ? "bones" : s_link_keys[skeleton->constraints[read->place].kind];
    int named = 0;
    const unsigned int skins = link_skins_counted(skeleton, bone ? REDDO2D_SKELETON_BONE : REDDO2D_SKELETON_CONSTRAINT,
                                                  read->place, skin, &named);
    if (named == read->adds)
    {
        return;
    }
    link_line_put(read, 0u, skeleton->skins[skin].line,
                  read->adds ? reddo2d_edit.skin_linked : reddo2d_edit.skin_unlinked, list, chain);
    // a record that no other skin names loses its key `skin`
    const int keys = read->adds ? !skinned : (skinned && (skins == 1u));
    if (read->lines[0].written && keys)
    {
        link_line_put(read, 1u, line, reddo2d_edit.keyed, "skin", read->adds ? "true" : NULL);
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

// The picked record put into or taken out of the active skin in the text of the view `key`, as one step of undo. 1,
// or 0 where the text does not change
static int link_written(const char *key, int adds)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->link_place == REDDO2D_NONE)
    {
        return 0;
    }
    LinkRead read = {.kind = editor->link_kind, .place = editor->link_place, .adds = adds};
    read.cell = g_platform_guard->temporary_buf_alloc((size_t)LINK_LINES * LINK_STATEMENT_BYTES, g_skeleton_owner);
    if (read.cell == NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = link_text_read, .context = &read);
    unsigned int drag = VIEW_DRAG_BEGUN;
    int written = 0;
    for (unsigned int at = 0u; at < LINK_LINES; at += 1u)
    {
        const LinkLine *const one = &read.lines[at];
        if (!one->written)
        {
            continue;
        }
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

// 1 where the row `at` stands under a skin: the row of a skin comes before it, one shallower, with no shallower row
// between them
static int link_row_under(unsigned int at)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int above = at;
    while ((above > 0u) && (editor->tree[above - 1u].depth >= editor->tree[at].depth))
    {
        above -= 1u;
    }
    return (above > 0u) && (editor->tree[above - 1u].kind == REDDO2D_TREE_SKIN);
}

void skeleton_editor_link_picked(unsigned int at)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int kind = (at < editor->rows) ? editor->tree[at].kind : REDDO2D_TREE_GROUP;
    const int record = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_CONSTRAINT);
    editor->link_kind = record ? kind : REDDO2D_TREE_GROUP;
    editor->link_place = record ? editor->tree_places[at] : REDDO2D_NONE;
    editor->link_row = record ? at : REDDO2D_NONE;
    editor->link_under = record && link_row_under(at);
}

void skeleton_editor_link_found(unsigned int at)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int same = (editor->tree[at].kind == editor->link_kind) && (editor->tree_places[at] == editor->link_place);
    // the row under the skin and the row of the record keep apart by the row above them
    editor->link_row = (same && (link_row_under(at) == editor->link_under)) ? at : editor->link_row;
}

unsigned int cli_skeleton_editor_skin_row(const CliSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at >= editor->rows)
    {
        return REDDO2D_NONE;
    }
    const unsigned int kind = editor->tree[args->at].kind;
    const unsigned int place = editor->tree_places[args->at];
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < editor->rows); at += 1u)
    {
        const int same = (editor->tree[at].kind == kind) && (editor->tree_places[at] == place);
        found = (same && link_row_under(at)) ? at : found;
    }
    return found;
}

int cli_skeleton_editor_skin_added(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int ends = editor->skin_adding;
    editor->skin_adding = !ends;
    return ends ? 0 : link_written(args->key, 1);
}

int cli_skeleton_editor_skin_linked(const CliSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return (editor->skin_adding && !editor->link_under) ? link_written(args->key, 1) : 0;
}

int cli_skeleton_editor_skin_removed(const CliSkeletonEditorCfg *args)
{
    return g_skeleton_editor.link_under ? link_written(args->key, 0) : 0;
}
