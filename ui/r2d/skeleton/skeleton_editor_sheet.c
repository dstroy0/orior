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

#include "../../../includes/editor/document.h"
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
    unsigned int scratch[R2D_SKELETON_EDITOR_EXPANDED];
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
        R2dSkeletonSheetRow *const row = &editor->sheet[at];
        row->kind = rows[at].kind;
        // the draw order and an event each have one timeline, and the record shows the keys of it
        row->expands = (unsigned int)((rows[at].kind == REDDO2D_DOPESHEET_RECORD) &&
                                      (REDDO2D_SKELETON_KIND(rows[at].target) < REDDO2D_SKELETON_EVENT));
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
        editor->keys[at] = (R2dSkeletonSheetKey){keys[at].frame, keys[at].curve, keys[at].line,
                                                 (unsigned int)skeleton_editor_key_selected(keys[at].line)};
    }
    editor->sheet_rows = rows_count;
    editor->key_count = keys_count;
}

// the order of two marks of keys, from the lower mark
int skeleton_editor_word_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the record, the timeline and the frame of a key in one name, with the frame kept under 2^24
#define SHEET_NAME(target_, timeline_, frame_)                                                                         \
    (((unsigned long long)(target_) << 32u) | ((unsigned long long)((timeline_) & 0xFFu) << 24u) |                     \
     (unsigned long long)(((frame_) < 0xFFFFFFu) ? (frame_) : 0xFFFFFFu))

// 1 where the sorted marks of the keys hold `mark`, from a binary search, else 0
int skeleton_editor_mark_held(unsigned long long mark)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int low = 0u;
    unsigned int high = editor->mark_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = editor->marks[middle] < mark;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return (low < editor->mark_count) && (editor->marks[low] == mark);
}

// The mark of the path of `skeleton` that the deform key `key` at the frame `frame` keys, put at `marks` in the marks
// of the editor. The key keys the path of its name in its skin. The answer is the count of marks after the put, at most
// R2D_SKELETON_EDITOR_SHEET_KEYS
static unsigned int sheet_deform_marked(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, unsigned int frame,
                                        unsigned int marks)
{
    const unsigned int at =
        EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .skin = key->skin,
                   .slot = REDDO2D_SKELETON_INDEX(key->target), .name = key->name);
    if ((at == REDDO2D_NONE) || (skeleton->attachments[at].type != REDDO2D_ATTACHMENT_PATH) ||
        (marks >= R2D_SKELETON_EDITOR_SHEET_KEYS))
    {
        return marks;
    }
    g_skeleton_editor.marks[marks] = SKELETON_EDITOR_DEFORM_MARK(at, frame);
    return marks + 1u;
}

// The mark of each key of a bone of the animation `animation` of `skeleton` into the marks of the editor, sorted once.
// A key stands at its time at the fps, rounded, as the Dopesheet places it. The sort takes a temporary cell, and gives
// it back. With no cell the marks stay empty. The name of each key goes into the names of the editor, in the order of
// the lines, as the read gives the keys
static void sheet_marks_put(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    const unsigned int count =
        (held->keys < R2D_SKELETON_EDITOR_SHEET_KEYS) ? held->keys : R2D_SKELETON_EDITOR_SHEET_KEYS;
    unsigned int marks = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = key->timeline);
        const int bone = (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE) && (tool != REDDO2D_NONE);
        // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
        const unsigned int frame = (unsigned int)((key->time * skeleton->fps) + 0.5);
        const int room = marks < R2D_SKELETON_EDITOR_SHEET_KEYS;
        editor->marks[room ? marks : 0u] = room ? SKELETON_EDITOR_MARK(REDDO2D_SKELETON_INDEX(key->target), frame, tool,
                                                                       SKELETON_EDITOR_AXIS(key->timeline))
                                                : editor->marks[0];
        editor->names[at] = (SkeletonEditorKeyName){key->line, SHEET_NAME(key->target, key->timeline, frame)};
        // A key of a bone adds its mark. A deform key adds the mark of the path that it keys, and a color key that of
        // its `slot`
        marks += (unsigned int)(bone && room);
        const int deform =
            (key->timeline == REDDO2D_TIMELINE_DEFORM) && (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_SLOT);
        marks = deform ? sheet_deform_marked(skeleton, key, frame, marks) : marks;
        const int color = (key->timeline >= REDDO2D_TIMELINE_RGBA) && (key->timeline <= REDDO2D_TIMELINE_RGB2);
        if (color && (marks < R2D_SKELETON_EDITOR_SHEET_KEYS))
        {
            editor->marks[marks] = SKELETON_EDITOR_SLOT_MARK(REDDO2D_SKELETON_INDEX(key->target), frame, key->timeline);
            marks += 1u;
        }
    }
    unsigned long long *const spare =
        (marks > 1u)
            ? g_platform_guard->temporary_buf_alloc((size_t)marks * sizeof(unsigned long long), g_skeleton_owner)
            : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = editor->marks, .bytes = sizeof(unsigned long long),
                         .scratch = spare, .count = marks, .order = skeleton_editor_word_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    editor->mark_count = ((marks > 1u) && (spare == NULL)) ? 0u : marks;
    editor->name_count = count;
}

// The Dopesheet of the active animation of `skeleton` into temporary cells at the bounds of the editor, then into the
// tables of the editor. A full table keeps the rows and the keys that fit
static void sheet_rows_made(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    skeleton_editor_graph_made(skeleton);
    skeleton_editor_sync_found(skeleton);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    unsigned int places[R2D_SKELETON_EDITOR_EXPANDED];
    const unsigned int expansions = sheet_places_found(skeleton, places);
    skeleton_editor_sheet_target_found(skeleton);
    Reddo2dDopesheetRow *const rows = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_ROWS * sizeof(Reddo2dDopesheetRow), g_skeleton_owner);
    Reddo2dDopesheetKey *const keys = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_KEYS * sizeof(Reddo2dDopesheetKey), g_skeleton_owner);
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    if ((rows != NULL) && (keys != NULL))
    {
        (void)EMBED_CALL(
            reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
            .expanded = places, .expansions = expansions, .rows_out = rows, .rows_room = R2D_SKELETON_EDITOR_SHEET_ROWS,
            .keys_out = keys, .keys_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_count_out = &rows_count,
            .keys_count_out = &keys_count, .owner = g_skeleton_owner, .key_kept = skeleton_editor_sheet_key_kept);
        sheet_rows_put(skeleton, animation, rows, rows_count, keys, keys_count);
        sheet_marks_put(skeleton, animation);
        skeleton_editor_visible_keys(skeleton, animation);
        skeleton_editor_inherit_keys(skeleton, animation);
        skeleton_editor_drawn_keys(skeleton, animation);
        skeleton_editor_event_keys(skeleton, animation);
        skeleton_editor_separate_read(skeleton, animation);
    }
    if (keys != NULL)
    {
        g_platform_guard->buf_release(keys, g_skeleton_owner);
    }
    if (rows != NULL)
    {
        g_platform_guard->buf_release(rows, g_skeleton_owner);
    }
}

static void sheet_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = sheet_rows_made, .context = NULL});
}

void skeleton_editor_sheet_read(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    DocumentMarks marks;
    editor->serial = document_marks(editor->key, &marks) ? marks.serial : 0ULL;
    editor->sheet_rows = 0u;
    editor->key_count = 0u;
    editor->mark_count = 0u;
    editor->name_count = 0u;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    if (editor->span.frames != 0u)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = sheet_text_read,
                         .context = NULL);
    }
    editor->sheet_first = (editor->sheet_first < editor->sheet_rows) ? editor->sheet_first : 0u;
}

// A selected key before an edit: its name, its line, and 1 where a key after the edit has its name
typedef struct
{
    unsigned long long name;
    unsigned int line;
    unsigned int found;
} SheetSelected;

// the selected keys before an edit, sorted by name
static SheetSelected s_sheet_selected[R2D_SKELETON_EDITOR_SHEET_KEYS];

// the order of two selected keys, from the lower name
static int sheet_selected_order(const void *left, const void *right)
{
    const unsigned long long one = ((const SheetSelected *)left)->name;
    const unsigned long long other = ((const SheetSelected *)right)->name;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The selected keys of the names of the editor into the selected keys before an edit, sorted once by name. The sort
// takes a temporary cell, and gives it back. The answer is their count, 0 where the sort has no room
static unsigned int sheet_selected_named(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->name_count; at += 1u)
    {
        const SkeletonEditorKeyName *const each = &editor->names[at];
        s_sheet_selected[count] = (SheetSelected){each->name, each->line, 0u};
        // a selected key adds 1, and another key 0
        count += (unsigned int)skeleton_editor_key_selected(each->line);
    }
    SheetSelected *const spare =
        (count > 1u) ? g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(SheetSelected), g_skeleton_owner)
                     : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_sheet_selected, .bytes = sizeof(SheetSelected),
                         .scratch = spare, .count = count, .order = sheet_selected_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    return ((count > 1u) && (spare == NULL)) ? 0u : count;
}

// the place of the first of the `count` selected keys with a name no lower than `name`, from a binary search
static unsigned int sheet_selected_place(unsigned int count, unsigned long long name)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = s_sheet_selected[middle].name < name;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

int skeleton_editor_line_named(unsigned int line)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int low = 0u;
    unsigned int high = editor->name_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = editor->names[middle].line < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return (low < editor->name_count) && (editor->names[low].line == line);
}

// The selection after an edit from the `count` selected keys before it, of `names` keys in all. A key with the name of
// a selected key stands selected at its new line. A selected key whose name no key has can keep its line. The edit
// must keep the count of keys, and a key must stand at that line
static void sheet_selected_found(unsigned int count, unsigned int names)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int same = names == editor->name_count;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; (at < editor->name_count) && (kept < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const unsigned int place = sheet_selected_place(count, editor->names[at].name);
        const int found = (place < count) && (s_sheet_selected[place].name == editor->names[at].name);
        s_sheet_selected[found ? place : 0u].found |= found ? 1u : 0u;
        editor->selection[kept] = editor->names[at].line;
        // a key with the name of a selected key adds its line, and another key adds nothing
        kept += (unsigned int)found;
    }
    for (unsigned int at = 0u; (at < count) && (kept < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        editor->selection[kept] = s_sheet_selected[at].line;
        // A selected key with no name after the edit adds its line, or nothing. The count of keys must stay, and a key
        // must stand at the line
        kept += (unsigned int)(same && (s_sheet_selected[at].found == 0u) &&
                               skeleton_editor_line_named(s_sheet_selected[at].line));
    }
    editor->selections = kept;
    skeleton_editor_selection_sorted();
}

int skeleton_editor_sheet_followed(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    DocumentMarks marks;
    if ((editor->span.frames == 0u) || !document_marks(editor->key, &marks) || (marks.serial == editor->serial))
    {
        return 0;
    }
    // An edit of the text from outside the editor loses the changes that no key holds. The selection follows its keys
    // by their names
    const unsigned int selected = sheet_selected_named();
    const unsigned int names = editor->name_count;
    skeleton_editor_changes_cleared();
    skeleton_editor_sheet_read();
    sheet_selected_found(selected, names);
    skeleton_editor_frame_read();
    return 1;
}

int r2d_skeleton_sheet_framed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    const unsigned int last = editor->span.frames - 1u;
    editor->at = (args->at < last) ? args->at : last;
    editor->playing = 0;
    skeleton_editor_frame_read();
    return 1;
}

void r2d_skeleton_sheet_expanded(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->sheet_rows) || (editor->sheet[args->at].expands == 0u))
    {
        return;
    }
    const char *const record = editor->sheet[args->at].record;
    unsigned int found = R2D_SKELETON_EDITOR_EXPANDED;
    for (unsigned int at = 0u; at < editor->expansions; at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->expanded[at], .other = record,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    if (found != R2D_SKELETON_EDITOR_EXPANDED)
    {
        // the last name takes the place of the collapsed one, and the order of the names means nothing
        editor->expansions -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->expanded[found], .src = editor->expanded[editor->expansions],
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    else if (editor->expansions < R2D_SKELETON_EDITOR_EXPANDED)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->expanded[editor->expansions], .src = record,
                   .cap = REDDO2D_CHAIN_BYTES);
        editor->expansions += 1u;
    }
    skeleton_editor_sheet_read();
}

void r2d_skeleton_sheet_scrolled(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int last = (editor->sheet_rows != 0u) ? (editor->sheet_rows - 1u) : 0u;
    editor->sheet_first = (args->at < last) ? args->at : last;
}
