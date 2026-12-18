// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_keys.c: the edits of the keys of the Dopesheet, as Spine does them. The selection holds the lines of
// the statements of its keys, sorted. A key of each row with a line of the selection stands selected.
//
// A drag of keys takes the body of the active animation once, at its start. Each move writes the body again from that
// take. Thus a move does not add to the round of the move before it. A delete takes the body and writes it once.
//
// A put of keys takes the body, adds each key to the take at the frame on show, and writes the body once
#include "skeleton_editor_internal.h"

#include "../editor/document.h"
#include "../editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of the body of an animation that a key edit takes
#define SKELETON_KEYS_BODY (1u << 16u)
// the bytes of a `time` of a write at most: its word, its time, and a curve with four handles
#define SKELETON_KEYS_TIME 160u
// the bytes of a curve of its own of a write at most: its words, and four handles of 24 bytes for each curve
#define SKELETON_KEYS_CURVE (16u + (REDDO2D_CURVES * 4u * 24u))

// The take of a key edit: the keys of the body of the active animation and their count, and the body. Then the bytes
// of the body and the bytes of each new key after them, and their length. Then the fps of the skeleton, the least time
// of a selected key, and the lines of the body in the text now.
//
// The drag ends the record: the frame of its press and the shift of its last write. Then whether it holds, whether it
// wrote, and whether it copies
typedef struct
{
    Reddo2dDopesheetEntry entries[CLI_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int count;
    Reddo2dDopesheetBody body;
    char text[SKELETON_KEYS_BODY];
    unsigned int length;
    double fps;
    double least;
    unsigned int lines;
    float place;
    double shift;
    int held;
    int written;
    int copies;
} SkeletonKeysTake;

static SkeletonKeysTake s_keys_take;

// the place of the first line of `table` no lower than `line`, from a search of its `count` sorted lines
static unsigned int keys_line_place(const unsigned int *table, unsigned int count, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = table[middle] < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

// 1 where the `count` sorted lines of `table` hold `line`, else 0
static int keys_line_held(const unsigned int *table, unsigned int count, unsigned int line)
{
    const unsigned int place = keys_line_place(table, count, line);
    return (place < count) && (table[place] == line);
}

int skeleton_editor_key_selected(unsigned int line)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return keys_line_held(editor->selection, editor->selections, line);
}

// the order of two lines, from the lower line
static int keys_line_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The lines of the selection sorted once and kept once each. Then each key on show stands selected where the
// selection holds its line
static void keys_selection_sorted(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int count = editor->selections;
    unsigned int *const spare =
        (count > 1u) ? g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(unsigned int), g_cli_skeleton_owner)
                     : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = editor->selection, .bytes = sizeof(unsigned int),
                         .scratch = spare, .count = count, .order = keys_line_order);
        g_platform_guard->buf_release(spare, g_cli_skeleton_owner);
    }
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int line = editor->selection[at];
        editor->selection[kept] = line;
        // a line that the line before it repeats adds 0, and a new line adds 1
        kept += (unsigned int)((kept == 0u) || (editor->selection[kept - 1u] != line));
    }
    editor->selections = ((count > 1u) && (spare == NULL)) ? 0u : kept;
    for (unsigned int at = 0u; at < editor->key_count; at += 1u)
    {
        // a search gives 1 or 0
        editor->keys[at].selected = (unsigned int)skeleton_editor_key_selected(editor->keys[at].line);
    }
    skeleton_editor_graph_selected();
}

// the row of the Dopesheet that holds the key `at`, REDDO2D_NONE where none holds it
static unsigned int keys_row_found(unsigned int at)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int row = 0u; row < editor->sheet_rows; row += 1u)
    {
        const CliSkeletonSheetRow *const held = &editor->sheet[row];
        found = ((at >= held->first) && ((at - held->first) < held->keys)) ? row : found;
    }
    return found;
}

unsigned long long cli_skeleton_sheet_keyed(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at >= editor->key_count)
    {
        return 0ULL;
    }
    const CliSkeletonSheetKey *const key = &editor->keys[args->at];
    const unsigned int line = key->line;
    const int held = skeleton_editor_key_selected(line);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < editor->selections; at += 1u)
    {
        editor->selection[kept] = editor->selection[at];
        // the line of the key leaves the selection, and each other line stays
        kept += (unsigned int)(editor->selection[at] != line);
    }
    // Without `adds`, a key outside the selection becomes the whole selection. The key stays in the selection, except
    // where `adds` takes it out. The selection holds only the lines of keys. Thus a key outside the selection has room
    kept = ((args->adds == 0) && !held) ? 0u : kept;
    editor->selection[kept] = line;
    // the key joins or not, and so it adds 1 or 0
    editor->selections = kept + (unsigned int)!((args->adds != 0) && held);
    editor->anchor = keys_row_found(args->at);
    const unsigned int frame = key->frame;
    keys_selection_sorted();
    (void)cli_skeleton_sheet_framed(&(CliSkeletonEditorCfg){.at = frame});
    return line;
}

void cli_skeleton_sheet_all(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int anchored = editor->anchor < editor->sheet_rows;
    const CliSkeletonSheetRow *const row = anchored ? &editor->sheet[editor->anchor] : NULL;
    int whole = 1;
    for (unsigned int at = 0u; anchored && (at < row->keys); at += 1u)
    {
        whole = whole && (editor->keys[row->first + at].selected != 0u);
    }
    const unsigned int first = (anchored && !whole) ? row->first : 0u;
    const unsigned int count = (anchored && !whole) ? row->keys : editor->key_count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        editor->selection[at] = editor->keys[first + at].line;
    }
    editor->selections = count;
    keys_selection_sorted();
}

void cli_skeleton_sheet_boxed(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->selections = (args->adds != 0) ? editor->selections : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->base, .src = editor->selection,
               .bytes = (size_t)editor->selections * sizeof(unsigned int));
    editor->bases = editor->selections;
    editor->boxing = 1;
    editor->box[0] = args->place;
    editor->box[1] = args->row_place;
    editor->box[2] = args->place;
    editor->box[3] = args->row_place;
    keys_selection_sorted();
}

// The box moved to the frame `place` and the row `row_place`. The selection is the selection at the start of the box,
// and each key whose frame and row the box holds
static void keys_box_swept(float place, float row_place)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->box[2] = place;
    editor->box[3] = row_place;
    const float left = (editor->box[0] < place) ? editor->box[0] : place;
    const float right = (editor->box[0] < place) ? place : editor->box[0];
    const float top = (editor->box[1] < row_place) ? editor->box[1] : row_place;
    const float bottom = (editor->box[1] < row_place) ? row_place : editor->box[1];
    editor->selections = 0u;
    for (unsigned int row = 0u; row < editor->sheet_rows; row += 1u)
    {
        const CliSkeletonSheetRow *const held = &editor->sheet[row];
        // a row of the Dopesheet is far inside the places of a float
        const int crossed = (top < (float)(row + 1u)) && (bottom > (float)row);
        for (unsigned int at = held->first; at < (held->first + held->keys); at += 1u)
        {
            const CliSkeletonSheetKey *const key = &editor->keys[at];
            // a frame of an animation is far inside the places of a float
            const int inside = crossed && (left <= (float)key->frame) && ((float)key->frame <= right);
            const int chosen = inside || keys_line_held(editor->base, editor->bases, key->line);
            // each key adds its line once at most, and the keys fit the selection
            editor->selection[editor->selections] = key->line;
            editor->selections += (unsigned int)chosen;
        }
    }
    keys_selection_sorted();
}

// The take of the body of the active animation of `skeleton`, from the text that the context names. The take selects
// each key with a line of the selection
static void keys_body_taken(const Reddo2dSkeleton *skeleton, void *context)
{
    const CliEachTextLengthCfg *const text = (const CliEachTextLengthCfg *)context;
    SkeletonKeysTake *const take = &s_keys_take;
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    unsigned int count = 0u;
    // a text past an unsigned int does not read as a skeleton
    const unsigned int length = (text->length < 0xFFFFFFFFULL) ? (unsigned int)text->length : 0u;
    if ((animation == REDDO2D_NONE) ||
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
                    .text = text->text, .length = length, .body_out = &take->body, .entries_out = take->entries,
                    .entries_room = CLI_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &count,
                    .owner = g_cli_skeleton_owner) != REDDO2D_READ) ||
        (take->body.bytes > SKELETON_KEYS_BODY))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = take->text, .src = text->text + take->body.from,
               .bytes = take->body.bytes);
    double least = skeleton->animations[animation].duration;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        Reddo2dDopesheetEntry *const entry = &take->entries[at];
        entry->selected = (unsigned int)skeleton_editor_key_selected(entry->statement);
        least = ((entry->selected != 0u) && (entry->time < least)) ? entry->time : least;
    }
    take->count = count;
    take->length = take->body.bytes;
    take->fps = skeleton->fps;
    take->least = least;
    take->lines = take->body.lines;
}

// the take of the body from the text of the view. The read gives the text on to the use, which only reads it
static void keys_text_taken(const CliEachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = keys_body_taken, .context = (void *)args});
}

// The take of the body of the active animation from the text of the view on show. 1, or 0 where it does not read
static int keys_taken(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    s_keys_take.count = 0u;
    s_keys_take.fps = 0.0;
    if ((editor->selections == 0u) || (editor->span.frames == 0u))
    {
        return 0;
    }
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = editor->key, .each = keys_text_taken,
                     .context = NULL);
    return (s_keys_take.count != 0u) && (s_keys_take.fps > 0.0);
}

// The keys of the take written by `write` with the selected keys `shift` seconds on, over the body in the text. `drag`
// is the step of undo of the replace. 1 where the text changed. Then the selection holds the new lines of the selected
// keys, and the Dopesheet reads again
static int keys_written(unsigned int write, double shift, unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    SkeletonKeysTake *const take = &s_keys_take;
    size_t owned = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a key with a curve of its own adds 1, and each other key 0
        owned += (size_t)(take->entries[at].owned != 0u);
    }
    // a key and its moved copy each put their curve of their own again
    const size_t room = (2u * (size_t)take->length) + (((2u * (size_t)take->count) + 1u) * SKELETON_KEYS_TIME) +
                        (2u * owned * SKELETON_KEYS_CURVE);
    char *const put = g_platform_guard->temporary_buf_alloc(room, g_cli_skeleton_owner);
    if (put == NULL)
    {
        return 0;
    }
    VerbaLinea out = mmgr_line_over(put, room);
    unsigned int lines = 0u;
    const int written =
        EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &take->body, .text = take->text,
                   .entries = take->entries, .entries_count = take->count, .write = write, .shift = shift, .out = &out,
                   .lines_out = &lines, .owner = g_cli_skeleton_owner);
    const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
    const CliViewInput replaced = {.type = CLI_VIEW_REPLACE,
                                   .text = put,
                                   .length = out.at,
                                   .from = {first, 0ULL},
                                   .to = {first + take->lines, 0ULL},
                                   .drag = drag};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const int taken = written && (EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = editor->key,
                                             .input = &replaced, .err_msg = &err_msg) != 0);
    g_platform_guard->buf_release(put, g_cli_skeleton_owner);
    if (!taken)
    {
        return 0;
    }
    take->lines = lines;
    editor->selections = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        editor->selection[editor->selections] = take->body.line + entry->line;
        // a selected key that the write keeps adds its new line
        editor->selections += (unsigned int)((entry->selected != 0u) && (entry->line != REDDO2D_NONE));
    }
    skeleton_editor_sheet_read();
    keys_selection_sorted();
    return 1;
}

int cli_skeleton_sheet_held(const CliSkeletonEditorCfg *args)
{
    s_keys_take.held = 0;
    if (!keys_taken())
    {
        return 0;
    }
    s_keys_take.place = args->place;
    s_keys_take.shift = 0.0;
    s_keys_take.held = 1;
    s_keys_take.written = 0;
    s_keys_take.copies = args->copies;
    return 1;
}

int cli_skeleton_sheet_swept(const CliSkeletonEditorCfg *args)
{
    SkeletonKeysTake *const take = &s_keys_take;
    if (g_skeleton_editor.boxing)
    {
        keys_box_swept(args->place, args->row_place);
        return 0;
    }
    if (!take->held)
    {
        return 0;
    }
    // a drag across the Dopesheet is far inside the places of a double
    const double frames = (double)(args->place - take->place);
    const double whole = (double)(long long)(frames + ((frames < 0.0) ? -0.5 : 0.5));
    const double moved = ((args->free != 0) ? frames : whole) / take->fps;
    const double shift = ((take->least + moved) < 0.0) ? -take->least : moved;
    if (shift == take->shift)
    {
        return 0;
    }
    const unsigned int write = (take->copies != 0) ? REDDO2D_DOPESHEET_COPIED : REDDO2D_DOPESHEET_MOVED;
    const int written = keys_written(write, shift, take->written ? CLI_VIEW_DRAG_MOVED : CLI_VIEW_DRAG_BEGUN);
    take->shift = written ? shift : take->shift;
    take->written = take->written || written;
    return written;
}

int cli_skeleton_sheet_deleted(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at < editor->key_count)
    {
        editor->selection[0] = editor->keys[args->at].line;
        editor->selections = 1u;
    }
    s_keys_take.held = 0;
    if (!keys_taken())
    {
        return 0;
    }
    const int written = keys_written(REDDO2D_DOPESHEET_DELETED, 0.0, CLI_VIEW_DRAG_NONE);
    editor->selections = written ? 0u : editor->selections;
    keys_selection_sorted();
    return written;
}

// A put of keys: the bits of the tools of each bone, and 1 where each key went into the take
typedef struct
{
    const unsigned int *tools;
    int put;
} SkeletonKeysPut;

// The take of the body of the active animation of `skeleton`, then each key of the put into the take. The values of
// each key come from a pose of the frame on show in a temporary cell, which goes back
static void keys_pose_keyed(const Reddo2dSkeleton *skeleton, void *context)
{
    const CliEachTextLengthCfg *const text = (const CliEachTextLengthCfg *)context;
    SkeletonKeysPut *const put = (SkeletonKeysPut *)text->context;
    SkeletonKeysTake *const take = &s_keys_take;
    keys_body_taken(skeleton, context);
    Reddo2dPose *const pose =
        (take->fps > 0.0) ? g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_cli_skeleton_owner) : NULL;
    if (pose == NULL)
    {
        return;
    }
    skeleton_editor_posed(skeleton, pose);
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    int kept = 1;
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        for (unsigned int tool = 0u; tool < REDDO2D_TOOLS; tool += 1u)
        {
            kept =
                kept && ((((put->tools[bone] >> tool) & 1u) == 0u) ||
                         EMBED_CALL(reddo2d_dopesheet.keyed, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                    .animation = animation, .bone = bone, .tool = tool, .frame = g_skeleton_editor.at,
                                    .values_read = &pose->bones[bone].local, .entries = take->entries,
                                    .entries_count = take->count, .entries_room = CLI_SKELETON_EDITOR_SHEET_KEYS,
                                    .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                                    .text_room = SKELETON_KEYS_BODY, .length_out = &take->length));
        }
    }
    put->put = kept;
    g_platform_guard->buf_release(pose, g_cli_skeleton_owner);
}

// the put of keys from the text of the view. The read gives the text on to the use, which only reads it
static void keys_pose_text_taken(const CliEachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = keys_pose_keyed, .context = (void *)args});
}

int skeleton_editor_keys_put(const unsigned int *tools, unsigned int drag)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    s_keys_take.count = 0u;
    s_keys_take.fps = 0.0;
    s_keys_take.held = 0;
    if ((editor->mode != CLI_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return 0;
    }
    SkeletonKeysPut put = {tools, 0};
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = editor->key, .each = keys_pose_text_taken,
                     .context = &put);
    CliPosition cursor = {0ULL, 0ULL};
    const int placed =
        EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = editor->key, .cursor = &cursor);
    const unsigned long long end = (unsigned long long)s_keys_take.body.line - 1ULL + s_keys_take.lines;
    const unsigned long long before = s_keys_take.lines;
    if (!put.put || !keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, drag))
    {
        return 0;
    }
    // The replace puts the cursor after the body, and the cursor goes back to its line. A line after the body moves by
    // the lines that the body gained or lost, and the body keeps at least one line
    const unsigned long long row = (cursor.line >= end) ? (cursor.line + s_keys_take.lines - before) : cursor.line;
    const CliViewInput placed_back = {.type = CLI_VIEW_POSITION, .row = row, .column = cursor.col};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    if (placed)
    {
        (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = editor->key, .input = &placed_back,
                         .err_msg = &err_msg);
    }
    return 1;
}

void skeleton_editor_keys_released(void)
{
    s_keys_take.held = 0;
    s_keys_take.written = 0;
    g_skeleton_editor.boxing = 0;
}
