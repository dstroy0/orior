// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_keys.c: the edits of the keys of the Dopesheet, as Spine does them. The selection holds the lines of
// the statements of its keys, sorted. A key of each row with a line of the selection stands selected.
//
// A drag of keys takes the body of the active animation once, at its start. Each move writes the body again from that
// take. Thus a move does not add to the round of the move before it. A delete takes the body and writes it once
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a `time` of a write at most: its word, its time, and a curve with four handles
#define SKELETON_KEYS_TIME 160u
// the bytes of a curve of its own of a write at most: its words, four handles of 24 bytes for each curve, and the
// states
#define SKELETON_KEYS_CURVE (40u + (REDDO2D_CURVES * 4u * 24u))

static SkeletonKeysTake s_keys_take;

SkeletonKeysTake *skeleton_editor_keys_take(void)
{
    return &s_keys_take;
}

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

int skeleton_editor_line_held(const unsigned int *table, unsigned int count, unsigned int line)
{
    const unsigned int place = keys_line_place(table, count, line);
    return (place < count) && (table[place] == line);
}

int skeleton_editor_key_selected(unsigned int line)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return skeleton_editor_line_held(editor->selection, editor->selections, line);
}

// the order of two lines, from the lower line
static int keys_line_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

unsigned int skeleton_editor_lines_sorted(unsigned int *table, unsigned int count)
{
    unsigned int *const spare =
        (count > 1u) ? g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(unsigned int), g_skeleton_owner)
                     : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = table, .bytes = sizeof(unsigned int), .scratch = spare,
                         .count = count, .order = keys_line_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int line = table[at];
        table[kept] = line;
        // a line that the line before it repeats adds 0, and a new line adds 1
        kept += (unsigned int)((kept == 0u) || (table[kept - 1u] != line));
    }
    return ((count > 1u) && (spare == NULL)) ? 0u : kept;
}

void skeleton_editor_selection_sorted(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->selections = skeleton_editor_lines_sorted(editor->selection, editor->selections);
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
        const R2dSkeletonSheetRow *const held = &editor->sheet[row];
        found = ((at >= held->first) && ((at - held->first) < held->keys)) ? row : found;
    }
    return found;
}

// the lines of the keys under the pressed key
static unsigned int s_keys_under[R2D_SKELETON_EDITOR_SHEET_KEYS];

// The lines of the keys of the row of the key `at` at its frame into s_keys_under, sorted. A press on a key of the
// overview or of a record selects the keys under it, as in Spine. The answer is their count
static unsigned int keys_under_found(unsigned int at)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int row = keys_row_found(at);
    if (row == REDDO2D_NONE)
    {
        return 0u;
    }
    const R2dSkeletonSheetRow *const held = &editor->sheet[row];
    unsigned int count = 0u;
    for (unsigned int key = held->first; key < (held->first + held->keys); key += 1u)
    {
        // a key at another frame leaves its place to the next key
        s_keys_under[count] = editor->keys[key].line;
        count += (unsigned int)(editor->keys[key].frame == editor->keys[at].frame);
    }
    return skeleton_editor_lines_sorted(s_keys_under, count);
}

// The keys under the key `at` chosen. With `adds` they leave a selection that holds the key, and join one that does
// not. Without `adds`, a key outside the selection makes them the whole selection
static void keys_under_chosen(unsigned int at, int adds)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int held = skeleton_editor_key_selected(editor->keys[at].line);
    const unsigned int under = keys_under_found(at);
    const unsigned int before = ((adds == 0) && !held) ? 0u : editor->selections;
    unsigned int kept = 0u;
    for (unsigned int each = 0u; each < before; each += 1u)
    {
        editor->selection[kept] = editor->selection[each];
        kept += (unsigned int)!skeleton_editor_line_held(s_keys_under, under, editor->selection[each]);
    }
    // the selection holds only the lines of keys, each once, and thus the keys outside it have room
    const unsigned int joined = ((adds != 0) && held) ? 0u : under;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &editor->selection[kept], .src = s_keys_under,
               .bytes = (size_t)joined * sizeof(unsigned int));
    editor->selections = kept + joined;
    skeleton_editor_selection_sorted();
}

unsigned long long r2d_skeleton_sheet_keyed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at >= editor->key_count)
    {
        return 0ULL;
    }
    const R2dSkeletonSheetKey *const key = &editor->keys[args->at];
    const unsigned int line = key->line;
    editor->anchor = keys_row_found(args->at);
    const unsigned int frame = key->frame;
    // a press on a key outside the selection ends the kept boxes
    editor->sheet_box_count = ((args->adds != 0) || skeleton_editor_key_selected(line)) ? editor->sheet_box_count : 0u;
    keys_under_chosen(args->at, args->adds);
    (void)r2d_skeleton_sheet_framed(&(R2dSkeletonEditorCfg){.at = frame});
    return line;
}

void skeleton_editor_line_chosen(unsigned int line, int adds)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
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
    kept = ((adds == 0) && !held) ? 0u : kept;
    editor->selection[kept] = line;
    // the key joins or not, and so it adds 1 or 0
    editor->selections = kept + (unsigned int)!((adds != 0) && held);
    skeleton_editor_selection_sorted();
}

void r2d_skeleton_sheet_all(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int anchored = editor->anchor < editor->sheet_rows;
    const R2dSkeletonSheetRow *const row = anchored ? &editor->sheet[editor->anchor] : NULL;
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
    editor->sheet_box_count = 0u;
    skeleton_editor_selection_sorted();
}

void r2d_skeleton_sheet_boxed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->selections = (args->adds != 0) ? editor->selections : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->base, .src = editor->selection,
               .bytes = (size_t)editor->selections * sizeof(unsigned int));
    editor->bases = editor->selections;
    editor->boxing = 1;
    // a box without Ctrl takes the place of the kept boxes
    editor->sheet_box_count = (args->adds != 0) ? editor->sheet_box_count : 0u;
    editor->box_moved = 0;
    editor->box_ends[0] = 3.0e38f;
    editor->box_ends[1] = -3.0e38f;
    editor->box[0] = args->place;
    editor->box[1] = args->row_place;
    editor->box[2] = args->place;
    editor->box[3] = args->row_place;
    skeleton_editor_selection_sorted();
}

// The box moved to the frame `place` and the row `row_place` at `now_ms`. The selection is the selection at the start
// of the box, and each key whose frame and row the box holds. The box keeps the frames of the first and the last key
// that it holds
static void keys_box_swept(float place, float row_place, unsigned long long now_ms)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->box[2] = place;
    editor->box[3] = row_place;
    editor->box_moved_ms = now_ms;
    editor->box_moved = 1;
    float ends[2] = {3.0e38f, -3.0e38f};
    const float left = (editor->box[0] < place) ? editor->box[0] : place;
    const float right = (editor->box[0] < place) ? place : editor->box[0];
    const float top = (editor->box[1] < row_place) ? editor->box[1] : row_place;
    const float bottom = (editor->box[1] < row_place) ? row_place : editor->box[1];
    editor->selections = 0u;
    for (unsigned int row = 0u; row < editor->sheet_rows; row += 1u)
    {
        const R2dSkeletonSheetRow *const held = &editor->sheet[row];
        // a row of the Dopesheet is far inside the places of a float
        const int crossed = (top < (float)(row + 1u)) && (bottom > (float)row);
        for (unsigned int at = held->first; at < (held->first + held->keys); at += 1u)
        {
            const R2dSkeletonSheetKey *const key = &editor->keys[at];
            // a frame of an animation is far inside the places of a float
            const int inside = crossed && (left <= (float)key->frame) && ((float)key->frame <= right);
            ends[0] = (inside && ((float)key->frame < ends[0])) ? (float)key->frame : ends[0];
            ends[1] = (inside && ((float)key->frame > ends[1])) ? (float)key->frame : ends[1];
            const int chosen = inside || skeleton_editor_line_held(editor->base, editor->bases, key->line);
            // each key adds its line once at most, and the keys fit the selection
            editor->selection[editor->selections] = key->line;
            editor->selections += (unsigned int)chosen;
        }
    }
    editor->box_ends[0] = ends[0];
    editor->box_ends[1] = ends[1];
    skeleton_editor_selection_sorted();
}

// The take of the body of the active animation of `skeleton`, from the text that the context names. The take selects
// each key with a line of the selection
void skeleton_editor_keys_body_taken(const Reddo2dSkeleton *skeleton, void *context)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)context;
    SkeletonKeysTake *const take = &s_keys_take;
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    unsigned int count = 0u;
    // a text past an unsigned int does not read as a skeleton
    const unsigned int length = (text->length < 0xFFFFFFFFULL) ? (unsigned int)text->length : 0u;
    if ((animation == REDDO2D_NONE) ||
        (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
                    .text = text->text, .length = length, .body_out = &take->body, .entries_out = take->entries,
                    .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &count,
                    .owner = g_skeleton_owner) != REDDO2D_READ) ||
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
    take->wrapped = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = take->carried, .val = 0u, .bytes = sizeof(take->carried));
    take->length = take->body.bytes;
    take->fps = skeleton->fps;
    take->least = least;
    take->lines = take->body.lines;
}

// the take of the body from the text of the view. The read gives the text on to the use, which only reads it
static void keys_text_taken(const EachTextLengthCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = skeleton_editor_keys_body_taken, .context = (void *)args});
}

int skeleton_editor_keys_whole_taken(void)
{
    s_keys_take.count = 0u;
    s_keys_take.fps = 0.0;
    if (g_skeleton_editor.span.frames == 0u)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = g_skeleton_editor.key, .each = keys_text_taken,
                     .context = NULL);
    return s_keys_take.fps > 0.0;
}

int skeleton_editor_keys_taken(void)
{
    s_keys_take.count = 0u;
    return (g_skeleton_editor.selections != 0u) && skeleton_editor_keys_whole_taken() && (s_keys_take.count != 0u);
}

// The keys of the take written by `write`: the selected keys `shift` seconds on, or scaled by `factor` from the time
// `pivot` for a scale. `drag` is the step of undo of the replace. 1 where the text changed
static int keys_body_written(unsigned int write, double shift, double pivot, double factor, unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    SkeletonKeysTake *const take = &s_keys_take;
    size_t owned = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // A key with a curve of its own or a state, in the text or now, adds 1, and each other key 0. An automatic key
        // can give the key before it a curve of its own, and it adds 1 more
        owned += (size_t)((take->entries[at].owned | take->entries[at].automatic | take->entries[at].separate |
                           take->entries[at].said) != 0u) +
                 (size_t)(take->entries[at].automatic != 0u);
    }
    // a key and its moved copy each put their curve of their own again
    const size_t room = (2u * (size_t)take->length) + (((2u * (size_t)take->count) + 1u) * SKELETON_KEYS_TIME) +
                        (2u * owned * SKELETON_KEYS_CURVE);
    char *const put = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (put == NULL)
    {
        return 0;
    }
    VerbaLinea out = mmgr_line_over(put, room);
    unsigned int lines = 0u;
    const int written =
        EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &take->body, .text = take->text,
                   .entries = take->entries, .entries_count = take->count, .write = write, .shift = shift,
                   .pivot = pivot, .factor = factor, .shape = g_skeleton_editor.graph_shape, .out = &out,
                   .lines_out = &lines, .owner = g_skeleton_owner);
    const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = put,
                                .length = out.at,
                                .from = {first, 0ULL},
                                .to = {first + take->lines, 0ULL},
                                .drag = drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const int taken = written && (EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key,
                                             .input = &replaced, .err_msg = &err_msg) != 0);
    g_platform_guard->buf_release(put, g_skeleton_owner);
    if (!taken)
    {
        return 0;
    }
    take->lines = lines;
    skeleton_editor_curve_cursor_kept();
    editor->selections = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &take->entries[at];
        editor->selection[editor->selections] = take->body.line + entry->line;
        // a selected key that the write keeps adds its new line, and a key that Shift carries adds nothing
        editor->selections +=
            (unsigned int)((entry->selected != 0u) && (entry->line != REDDO2D_NONE) && (take->carried[at] == 0u));
    }
    skeleton_editor_sheet_read();
    skeleton_editor_selection_sorted();
    return 1;
}

int skeleton_editor_keys_written(unsigned int write, double shift, unsigned int drag)
{
    return keys_body_written(write, shift, 0.0, 1.0, drag);
}

int skeleton_editor_keys_scaled(double pivot, double factor, unsigned int drag)
{
    return keys_body_written(REDDO2D_DOPESHEET_SCALED, 0.0, pivot, factor, drag);
}

int skeleton_editor_keys_placed_written(unsigned int drag)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const SkeletonKeysTake *const take = &s_keys_take;
    Position cursor = {0ULL, 0ULL};
    const int placed = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = editor->key, .cursor = &cursor);
    const unsigned long long end = (unsigned long long)take->body.line - 1ULL + take->lines;
    const unsigned long long before = take->lines;
    if (!keys_body_written(REDDO2D_DOPESHEET_MOVED, 0.0, 0.0, 1.0, drag))
    {
        return 0;
    }
    // The replace puts the cursor after the body, and the cursor goes back to its line. A line after the body moves by
    // the lines that the body gained or lost, and the body keeps at least one line
    const unsigned long long row = (cursor.line >= end) ? (cursor.line + take->lines - before) : cursor.line;
    const ViewInput placed_back = {.type = VIEW_POSITION, .row = row, .column = cursor.col};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    if (placed)
    {
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &placed_back,
                         .err_msg = &err_msg);
    }
    return 1;
}

int r2d_skeleton_sheet_held(const R2dSkeletonEditorCfg *args)
{
    s_keys_take.held = 0;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    s_keys_take.place = args->place;
    s_keys_take.shift = 0.0;
    s_keys_take.carries = 0;
    s_keys_take.held = 1;
    s_keys_take.written = 0;
    s_keys_take.copies = args->copies;
    s_keys_take.offsets = 0;
    skeleton_editor_keys_carry_found();
    skeleton_editor_offset_kept();
    return 1;
}

int r2d_skeleton_sheet_swept(const R2dSkeletonEditorCfg *args)
{
    SkeletonKeysTake *const take = &s_keys_take;
    if (skeleton_editor_box_edge_held())
    {
        return skeleton_editor_box_edge_moved(args->place, args->free);
    }
    if (g_skeleton_editor.boxing)
    {
        keys_box_swept(args->place, args->row_place, args->now_ms);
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
    // Offset of Spine moves keys before 0 to the end of the loop. Ctrl and Alt in a move or Offset in the bar turn it
    // on, and it goes before Shift
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int offsets = ((args->offsets != 0) || (editor->sheet_offset != 0)) && (take->copies == 0);
    const double shift = (offsets || ((take->least + moved) >= 0.0)) ? moved : -take->least;
    const unsigned int write = (take->copies != 0) ? REDDO2D_DOPESHEET_COPIED : REDDO2D_DOPESHEET_MOVED;
    // Shift in the bar or Alt in a move carries the keys after the selection, as Shift of Spine does
    const int carries = ((args->carries != 0) || (editor->sheet_shift != 0)) && !offsets && (take->copies == 0);
    const int turned = (carries != take->carries) || (offsets != take->offsets);
    if ((shift == take->shift) && !turned)
    {
        return 0;
    }
    skeleton_editor_offset_restored();
    skeleton_editor_keys_carry_put(carries);
    const int put = !offsets || skeleton_editor_offset_wrapped(shift);
    const int written = put && skeleton_editor_keys_written(write, offsets ? 0.0 : shift,
                                                            take->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    take->carries = written ? carries : take->carries;
    take->offsets = written ? offsets : take->offsets;
    take->shift = written ? shift : take->shift;
    take->written = take->written || written;
    // a move of the keys ends the kept boxes
    g_skeleton_editor.sheet_box_count = written ? 0u : g_skeleton_editor.sheet_box_count;
    return written;
}

int r2d_skeleton_sheet_deleted(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at < editor->key_count)
    {
        editor->selections = 0u;
        keys_under_chosen(args->at, 0);
    }
    s_keys_take.held = 0;
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    const int written = skeleton_editor_keys_written(REDDO2D_DOPESHEET_DELETED, 0.0, VIEW_DRAG_NONE);
    editor->selections = written ? 0u : editor->selections;
    editor->sheet_box_count = written ? 0u : editor->sheet_box_count;
    skeleton_editor_selection_sorted();
    return written;
}

void skeleton_editor_keys_released(unsigned long long now_ms)
{
    skeleton_editor_box_kept(now_ms);
    skeleton_editor_box_edge_released();
    s_keys_take.held = 0;
    s_keys_take.written = 0;
    g_skeleton_editor.boxing = 0;
    g_skeleton_editor.box_moved = 0;
}
