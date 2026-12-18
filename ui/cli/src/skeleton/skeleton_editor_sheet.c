// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_sheet.c: the Dopesheet of the skeleton editor. It reads the text of the view on show at each new
// sheet, at each pick of an animation and mode, and at each expand. The rows and keys go first into temporary cells at
// the bounds of the editor. Then each goes into the tables of the editor with the names that it shows, and the cells go
// back. The same read of the text makes the rows of the Graph (skeleton_editor_graph.c).
//
// The expanded records stay as their whole names. A record thus keeps its state where the text moves it. Each read
// also keeps a mark of each key of a bone, for the key buttons
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/document.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the order of two places of records, from the lower place
static int sheet_place_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The places of the expanded records in the tables of `skeleton` into `places`, sorted. The answer is their
// count. A name that the text no longer declares has no place, and the next place takes its room
static unsigned int sheet_places_found(const Reddo2dSkeleton *skeleton, unsigned int *places)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->expansions; at += 1u)
    {
        const unsigned int place = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                              .name = editor->expanded[at]);
        places[count] = place;
        // the search finds a name or not, and so it adds 1 or 0
        count += (unsigned int)(place != REDDO2D_NONE);
    }
    unsigned int scratch[CLI_SKELETON_EDITOR_EXPANDED];
    if (count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = places, .bytes = sizeof(unsigned int), .scratch = scratch,
                         .count = count, .order = sheet_place_order);
    }
    return count;
}

unsigned int skeleton_editor_animation_found(const Reddo2dSkeleton *skeleton)
{
    const unsigned int place = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                          .name = g_skeleton_editor.span.name);
    return ((place != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_ANIMATION))
               ? REDDO2D_SKELETON_INDEX(place)
               : REDDO2D_NONE;
}

// Each row and key that the Dopesheet gives into the tables of the editor, with the names that each row shows
static void sheet_rows_put(const Reddo2dSkeleton *skeleton, unsigned int animation, const Reddo2dDopesheetRow *rows,
                           unsigned int rows_count, const Reddo2dDopesheetKey *keys, unsigned int keys_count)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int at = 0u; at < rows_count; at += 1u)
    {
        CliSkeletonSheetRow *const row = &editor->sheet[at];
        row->kind = rows[at].kind;
        row->expanded = rows[at].expanded;
        row->line = rows[at].line;
        row->first = rows[at].first;
        row->keys = rows[at].keys;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name,
                   .src = EMBED_CALL(reddo2d_dopesheet.name, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                     .animation = animation, .row = &rows[at]),
                   .cap = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->record,
                   .src = EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                     .row = &rows[at]),
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    for (unsigned int at = 0u; at < keys_count; at += 1u)
    {
        editor->keys[at] = (CliSkeletonSheetKey){keys[at].frame, keys[at].curve, keys[at].line,
                                                 (unsigned int)skeleton_editor_key_selected(keys[at].line)};
    }
    editor->sheet_rows = rows_count;
    editor->key_count = keys_count;
}

// the order of two marks of keys, from the lower mark
static int sheet_mark_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The mark of each key of a bone of the animation `animation` of `skeleton` into the marks of the editor, sorted once.
// A key stands at its time at the fps, rounded, as the Dopesheet places it. The sort takes a temporary cell, and gives
// it back. With no cell the marks stay empty
static void sheet_marks_put(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    const unsigned int count =
        (held->keys < CLI_SKELETON_EDITOR_SHEET_KEYS) ? held->keys : CLI_SKELETON_EDITOR_SHEET_KEYS;
    unsigned int marks = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = key->timeline);
        const int bone = (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE) && (tool != REDDO2D_NONE);
        // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
        const unsigned int frame = (unsigned int)((key->time * skeleton->fps) + 0.5);
        editor->marks[marks] = SKELETON_EDITOR_MARK(REDDO2D_SKELETON_INDEX(key->target), frame, tool);
        // a key of a bone adds its mark, and another key adds nothing
        marks += (unsigned int)bone;
    }
    unsigned long long *const spare =
        (marks > 1u)
            ? g_platform_guard->temporary_buf_alloc((size_t)marks * sizeof(unsigned long long), g_cli_skeleton_owner)
            : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = editor->marks, .bytes = sizeof(unsigned long long),
                         .scratch = spare, .count = marks, .order = sheet_mark_order);
        g_platform_guard->buf_release(spare, g_cli_skeleton_owner);
    }
    editor->mark_count = ((marks > 1u) && (spare == NULL)) ? 0u : marks;
}

// The Dopesheet of the active animation of `skeleton` into temporary cells at the bounds of the editor, then into the
// tables of the editor. A full table keeps the rows and the keys that fit
static void sheet_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    skeleton_editor_graph_made(skeleton);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    unsigned int places[CLI_SKELETON_EDITOR_EXPANDED];
    const unsigned int expansions = sheet_places_found(skeleton, places);
    Reddo2dDopesheetRow *const rows = g_platform_guard->temporary_buf_alloc(
        (size_t)CLI_SKELETON_EDITOR_SHEET_ROWS * sizeof(Reddo2dDopesheetRow), g_cli_skeleton_owner);
    Reddo2dDopesheetKey *const keys = g_platform_guard->temporary_buf_alloc(
        (size_t)CLI_SKELETON_EDITOR_SHEET_KEYS * sizeof(Reddo2dDopesheetKey), g_cli_skeleton_owner);
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    if ((rows != NULL) && (keys != NULL))
    {
        (void)EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
                         .expanded = places, .expansions = expansions, .rows_out = rows,
                         .rows_room = CLI_SKELETON_EDITOR_SHEET_ROWS, .keys_out = keys,
                         .keys_room = CLI_SKELETON_EDITOR_SHEET_KEYS, .rows_count_out = &rows_count,
                         .keys_count_out = &keys_count, .owner = g_cli_skeleton_owner);
        sheet_rows_put(skeleton, animation, rows, rows_count, keys, keys_count);
        sheet_marks_put(skeleton, animation);
    }
    if (keys != NULL)
    {
        g_platform_guard->buf_release(keys, g_cli_skeleton_owner);
    }
    if (rows != NULL)
    {
        g_platform_guard->buf_release(rows, g_cli_skeleton_owner);
    }
}

static void sheet_text_read(const CliEachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = sheet_rows_made, .context = NULL});
}

void skeleton_editor_sheet_read(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    CliDocumentMarks marks;
    editor->serial = cli_document_marks(editor->key, &marks) ? marks.serial : 0ULL;
    editor->sheet_rows = 0u;
    editor->key_count = 0u;
    editor->mark_count = 0u;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    if (editor->span.frames != 0u)
    {
        (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = editor->key, .each = sheet_text_read,
                         .context = NULL);
    }
    editor->sheet_first = (editor->sheet_first < editor->sheet_rows) ? editor->sheet_first : 0u;
}

int skeleton_editor_sheet_followed(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    CliDocumentMarks marks;
    if ((editor->span.frames == 0u) || !cli_document_marks(editor->key, &marks) || (marks.serial == editor->serial))
    {
        return 0;
    }
    // an edit of the text from outside the editor loses the changes that no key holds
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    skeleton_editor_frame_read();
    return 1;
}

int cli_skeleton_sheet_framed(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((editor->mode != CLI_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    const unsigned int last = editor->span.frames - 1u;
    editor->at = (args->at < last) ? args->at : last;
    editor->playing = 0;
    skeleton_editor_frame_read();
    return 1;
}

void cli_skeleton_sheet_expanded(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->sheet_rows) || (editor->sheet[args->at].kind != REDDO2D_DOPESHEET_RECORD))
    {
        return;
    }
    const char *const record = editor->sheet[args->at].record;
    unsigned int found = CLI_SKELETON_EDITOR_EXPANDED;
    for (unsigned int at = 0u; at < editor->expansions; at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->expanded[at], .other = record,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    if (found != CLI_SKELETON_EDITOR_EXPANDED)
    {
        // the last name takes the place of the collapsed one, and the order of the names means nothing
        editor->expansions -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->expanded[found], .src = editor->expanded[editor->expansions],
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    else if (editor->expansions < CLI_SKELETON_EDITOR_EXPANDED)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->expanded[editor->expansions], .src = record,
                   .cap = REDDO2D_CHAIN_BYTES);
        editor->expansions += 1u;
    }
    skeleton_editor_sheet_read();
}

void cli_skeleton_sheet_scrolled(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int last = (editor->sheet_rows != 0u) ? (editor->sheet_rows - 1u) : 0u;
    editor->sheet_first = (args->at < last) ? args->at : last;
}
