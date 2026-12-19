// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_favor.c: the Favor slider of the Graph, as Spine gives it. A drag of the slider moves the selected
// keys of the curves on show. The middle of the slider keeps the values of the keys. Each end gives each key a value
// of the mode of the slider, and a place past an end goes further, as an overshoot.
//
// Favor, Blend and Shift move the keys of a curve toward the key before them at the left end. They move them toward the
// key after them at the right end. Each other mode gives one target. The right end puts each key on its target, and
// the left end moves each key away from its target by the same amount.
//
// The slider keeps the values of the keys at its middle across drags. A press over other keys, or over keys that an
// edit moved, takes the values of the keys again, with the slider at its middle. The heart does the same at a press.
// Each drag is one step of undo.
//
// A drag with no selection keys each curve on show at the frame on show first, as Key shown does. The new keys are
// then the selection, and the keys and the drag are one step of undo
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the distance in frames within which a key of the Graph stands at the frame on show
#define FAVOR_NEAR 0.001f

// A key of the slider: the line of its statement from 1, and its curve. Then its place in the take at the press, with
// the first byte, the bytes and the values of its key there. Last come its frame, its value at the middle of the
// slider, and its values at the left end and at the right end
typedef struct
{
    unsigned int line;
    unsigned int value;
    unsigned int entry;
    unsigned int from;
    unsigned int bytes;
    float values[REDDO2D_CURVES];
    float frame;
    float middle;
    float ends[2];
} FavorKey;

// The slider: its keys and their count, with the order of the keys by frame and the room of the sort of that order.
// Then its mode and its place, -1 at the left end and 1 at the right end. Then the bytes of the take at the press. Last
// come whether the keys hold their values, whether a drag holds the slider, and whether the drag wrote
typedef struct
{
    FavorKey keys[CLI_SKELETON_GRAPH_KEYS];
    unsigned int order[CLI_SKELETON_GRAPH_KEYS];
    unsigned int scratch[CLI_SKELETON_GRAPH_KEYS];
    unsigned int count;
    unsigned int mode;
    float place;
    unsigned int length;
    int based;
    int held;
    int written;
} FavorSlider;

static FavorSlider s_favor;

// The keys of a curve around its selected keys. Each key holds its frame and its value. First comes the key before the
// first selected key, then the first and the last selected keys, then the key after the last. A key of the ends
// that the curve does not have takes the nearest selected key. `beside` is 1 for each key of the ends that it has
typedef struct
{
    float before[2];
    float first[2];
    float last[2];
    float after[2];
    int beside[2];
} FavorRun;

// the share `part` of `whole`, 1 where `whole` is not above 0
static float favor_share(float part, float whole)
{
    return (whole > 0.0f) ? (part / whole) : 1.0f;
}

// the value of the key `key` with the slider at `place`
static float favor_value(const FavorKey *key, float place)
{
    const int right = place >= 0.0f;
    const float end = key->ends[right ? 1u : 0u];
    return key->middle + ((right ? place : -place) * (end - key->middle));
}

// The value of the curve of the row `row` in the store of the Graph at `frame`, between the two points of the store
// around it. A binary search finds them. The answer is `kept` where the store holds no point of the curve
static float favor_stored(const CliSkeletonGraphRow *row, float frame, float kept)
{
    const CliSkeletonGraphPoint *const points = skeleton_editor_store_points() + row->stored_first;
    const unsigned int count = skeleton_editor_store_held() ? row->stored_points : 0u;
    if (count == 0u)
    {
        return kept;
    }
    // the first point past `frame`, from 1, as the points go in the order of their frames
    unsigned int low = 1u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = points[middle].frame <= frame;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    const CliSkeletonGraphPoint *const left = &points[(low < count) ? (low - 1u) : (count - 1u)];
    const CliSkeletonGraphPoint *const right = &points[(low < count) ? low : (count - 1u)];
    const float across = right->frame - left->frame;
    const float part = (across > 0.0f) ? ((frame - left->frame) / across) : 0.0f;
    const float held = (part < 0.0f) ? 0.0f : ((part > 1.0f) ? 1.0f : part);
    return left->value + (held * (right->value - left->value));
}

// The ends of the key `key` of the run `run` of the row `row` for the mode of the slider. Average (frame) and Average
// (all) take their targets after each curve gives its keys
static void favor_ends(FavorKey *key, const FavorRun *run, const CliSkeletonGraphRow *row)
{
    const float middle = key->middle;
    const float frame = key->frame;
    const float before = run->before[1];
    const float after = run->after[1];
    float left = middle;
    float right = middle;
    float target = middle;
    const float across = run->after[0] - run->before[0];
    switch (s_favor.mode)
    {
    case CLI_SKELETON_FAVOR_FAVOR:
        // a key further from the key that it moves toward moves more slowly
        left = middle + (favor_share(run->after[0] - frame, run->after[0] - run->first[0]) * (before - middle));
        right = middle + (favor_share(frame - run->before[0], run->last[0] - run->before[0]) * (after - middle));
        break;
    case CLI_SKELETON_FAVOR_BLEND:
        left = before;
        right = after;
        break;
    case CLI_SKELETON_FAVOR_SHIFT:
        left = middle + (before - run->first[1]);
        right = middle + (after - run->last[1]);
        break;
    case CLI_SKELETON_FAVOR_LINEAR:
        target = (across > 0.0f) ? (before + ((after - before) * (frame - run->before[0]) / across)) : before;
        break;
    case CLI_SKELETON_FAVOR_AVERAGE_CURVE:
        target = 0.5f * (before + after);
        break;
    case CLI_SKELETON_FAVOR_DEFAULT:
    case CLI_SKELETON_FAVOR_SETUP:
        target = row->rest[s_favor.mode - CLI_SKELETON_FAVOR_DEFAULT];
        break;
    case CLI_SKELETON_FAVOR_STORE:
        target = favor_stored(row, frame, middle);
        break;
    default:
        break;
    }
    const int targeted = s_favor.mode > CLI_SKELETON_FAVOR_SHIFT;
    // a key with no key before it, or after it, stays at that end in the modes of the keys beside it
    key->ends[0] = targeted ? ((2.0f * middle) - target) : (run->beside[0] ? left : middle);
    key->ends[1] = targeted ? target : (run->beside[1] ? right : middle);
}

// the run of the row `row` around its selected keys, from its first selected key `first` to its last `last`
static FavorRun favor_run(const CliSkeletonGraphRow *row, unsigned int first, unsigned int last)
{
    const CliSkeletonGraphKey *const keys = &g_skeleton_editor.graph_keys[row->first_key];
    const int before = first > 0u;
    const int after = last + 1u < row->keys;
    const CliSkeletonGraphKey *const ahead = &keys[before ? (first - 1u) : first];
    const CliSkeletonGraphKey *const behind = &keys[after ? (last + 1u) : last];
    return (FavorRun){{ahead->frame, ahead->value},
                      {keys[first].frame, keys[first].value},
                      {keys[last].frame, keys[last].value},
                      {behind->frame, behind->value},
                      {before, after}};
}

// the order of two keys of the slider by their frames
static int favor_order(const void *left, const void *right)
{
    const float one = s_favor.keys[*(const unsigned int *)left].frame;
    const float other = s_favor.keys[*(const unsigned int *)right].frame;
    return (one > other) - (one < other);
}

// The targets of Average (frame) and of Average (all). A target of Average (frame) is the average of the keys of its
// frame. Average (all) takes `sum` over `count`, the average of the keys around the selected keys of each curve
static void favor_averaged(float sum, unsigned int count)
{
    FavorSlider *const favor = &s_favor;
    const float whole = (count != 0u) ? (sum / (float)count) : 0.0f;
    for (unsigned int at = 0u; at < favor->count; at += 1u)
    {
        favor->order[at] = at;
    }
    if (favor->count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = favor->order, .bytes = sizeof(unsigned int),
                         .scratch = favor->scratch, .count = favor->count, .order = favor_order);
    }
    // each run of keys of one frame takes the average of its values
    unsigned int start = 0u;
    while (start < favor->count)
    {
        const float frame = favor->keys[favor->order[start]].frame;
        unsigned int end = start;
        float frame_sum = 0.0f;
        while ((end < favor->count) && (favor->keys[favor->order[end]].frame == frame))
        {
            frame_sum += favor->keys[favor->order[end]].middle;
            end += 1u;
        }
        // a run holds the keys of the slider at most
        const float target =
            (favor->mode == CLI_SKELETON_FAVOR_AVERAGE_ALL) ? whole : (frame_sum / (float)(end - start));
        for (unsigned int at = start; at < end; at += 1u)
        {
            FavorKey *const key = &favor->keys[favor->order[at]];
            key->ends[0] = (2.0f * key->middle) - target;
            key->ends[1] = target;
        }
        start = end;
    }
}

// The selected keys of each curve on show put into the slider at their values now, with their ends for its mode. A
// deform has no value to set, and stays out
static void favor_based(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    FavorSlider *const favor = &s_favor;
    favor->count = 0u;
    float sum = 0.0f;
    unsigned int summed = 0u;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const CliSkeletonGraphRow *const row = &editor->graph[at];
        const int moves = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u) &&
                          (row->timeline != REDDO2D_TIMELINE_DEFORM);
        const CliSkeletonGraphKey *const keys = &editor->graph_keys[row->first_key];
        unsigned int first = REDDO2D_NONE;
        unsigned int last = 0u;
        for (unsigned int key = 0u; moves && (key < row->keys); key += 1u)
        {
            const int selected = keys[key].selected != 0u;
            first = (selected && (first == REDDO2D_NONE)) ? key : first;
            last = selected ? key : last;
        }
        if (first == REDDO2D_NONE)
        {
            continue;
        }
        const FavorRun run = favor_run(row, first, last);
        sum += run.before[1] + run.after[1];
        summed += 2u;
        for (unsigned int key = first; (key <= last) && (favor->count < CLI_SKELETON_GRAPH_KEYS); key += 1u)
        {
            if (keys[key].selected == 0u)
            {
                continue;
            }
            FavorKey *const held = &favor->keys[favor->count];
            *held = (FavorKey){
                .line = keys[key].line, .value = row->value, .frame = keys[key].frame, .middle = keys[key].value};
            favor_ends(held, &run, row);
            favor->count += 1u;
        }
    }
    if ((favor->mode == CLI_SKELETON_FAVOR_AVERAGE_FRAME) || (favor->mode == CLI_SKELETON_FAVOR_AVERAGE_ALL))
    {
        favor_averaged(sum, summed);
    }
    favor->place = 0.0f;
    favor->based = favor->count != 0u;
}

// 1 where the selected keys of the curves on show are the keys of the slider, each at its value of the place of the
// slider. The text keeps a value to its places, and a value within half of the last place matches
static int favor_matched(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const FavorSlider *const favor = &s_favor;
    unsigned int at = 0u;
    int matched = favor->based;
    for (unsigned int index = 0u; matched && (index < editor->graph_rows); index += 1u)
    {
        const CliSkeletonGraphRow *const row = &editor->graph[index];
        const int moves = (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (row->shown != 0u) &&
                          (row->timeline != REDDO2D_TIMELINE_DEFORM);
        for (unsigned int key = 0u; moves && matched && (key < row->keys); key += 1u)
        {
            const CliSkeletonGraphKey *const graph_key = &editor->graph_keys[row->first_key + key];
            if (graph_key->selected == 0u)
            {
                continue;
            }
            const float apart =
                (at < favor->count) ? (graph_key->value - favor_value(&favor->keys[at], favor->place)) : 1.0f;
            matched = (at < favor->count) && (favor->keys[at].line == graph_key->line) &&
                      (favor->keys[at].value == row->value) && (apart <= 0.006f) && (apart >= -0.006f);
            at += 1u;
        }
    }
    return matched && (at == favor->count);
}

// the keys of the curves on show at the frame on show put into the selection
static void favor_shown_selected(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // a frame of an animation is far inside the places of a float
    const float at = (float)editor->at;
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < editor->graph_rows; row += 1u)
    {
        const CliSkeletonGraphRow *const curve = &editor->graph[row];
        const int shown = (curve->kind == REDDO2D_DOPESHEET_TIMELINE) && (curve->shown != 0u);
        for (unsigned int key = 0u; shown && (key < curve->keys); key += 1u)
        {
            const CliSkeletonGraphKey *const held = &editor->graph_keys[curve->first_key + key];
            const float apart = held->frame - at;
            editor->selection[count] = held->line;
            // a key at the frame on show adds its line, and another key adds nothing
            count += (unsigned int)((apart < FAVOR_NEAR) && (apart > -FAVOR_NEAR));
        }
    }
    editor->selections = count;
    skeleton_editor_selection_sorted();
}

int cli_skeleton_favor_grabbed(const CliSkeletonEditorCfg *args)
{
    (void)args;
    FavorSlider *const favor = &s_favor;
    favor->held = 0;
    // with no selection the keys of Key shown begin the step of undo of the drag, and the moves add to it
    const int keyed = (g_skeleton_editor.selections == 0u) && skeleton_editor_key_shown(VIEW_DRAG_BEGUN);
    if (keyed)
    {
        favor_shown_selected();
    }
    favor->written = keyed;
    if (!favor_matched())
    {
        favor_based();
    }
    if ((favor->count == 0u) || !skeleton_editor_keys_taken())
    {
        return 0;
    }
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    for (unsigned int at = 0u; at < favor->count; at += 1u)
    {
        FavorKey *const key = &favor->keys[at];
        key->entry = skeleton_editor_entry_found(take, key->line);
        if (key->entry == REDDO2D_NONE)
        {
            favor->based = 0;
            return 0;
        }
        key->from = take->entries[key->entry].from;
        key->bytes = take->entries[key->entry].bytes;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->values, .src = take->entries[key->entry].values,
                   .bytes = sizeof(key->values));
    }
    favor->length = take->length;
    favor->held = 1;
    return 1;
}

int cli_skeleton_favor_moved(const CliSkeletonEditorCfg *args)
{
    FavorSlider *const favor = &s_favor;
    if (!favor->held || (args->x == favor->place))
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    take->length = favor->length;
    for (unsigned int at = 0u; at < favor->count; at += 1u)
    {
        const FavorKey *const key = &favor->keys[at];
        Reddo2dDopesheetEntry *const entry = &take->entries[key->entry];
        entry->from = key->from;
        entry->bytes = key->bytes;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->values, .src = key->values, .bytes = sizeof(key->values));
    }
    int put = 1;
    for (unsigned int at = 0u; put && (at < favor->count); at += 1u)
    {
        const FavorKey *const key = &favor->keys[at];
        put = EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = take->entries,
                         .entries_count = take->count, .entry = key->entry, .value = key->value,
                         .number = (double)favor_value(key, args->x), .text_out = take->text, .length = take->length,
                         .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
    }
    const int written = put && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0,
                                                            favor->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    favor->place = written ? args->x : favor->place;
    favor->written = favor->written || written;
    return written;
}

void cli_skeleton_favor_moded(const CliSkeletonEditorCfg *args)
{
    if (args->at < CLI_SKELETON_FAVOR_MODES)
    {
        s_favor.mode = args->at;
        s_favor.based = 0;
        s_favor.place = 0.0f;
    }
}

void cli_skeleton_favor_centered(const CliSkeletonEditorCfg *args)
{
    (void)args;
    s_favor.based = 0;
    s_favor.place = 0.0f;
}

int skeleton_editor_favor_held(void)
{
    return s_favor.held;
}

void skeleton_editor_favor_released(void)
{
    s_favor.held = 0;
    s_favor.written = 0;
}

unsigned int skeleton_editor_favor_mode(void)
{
    return s_favor.mode;
}

float skeleton_editor_favor_place(void)
{
    return s_favor.based ? s_favor.place : 0.0f;
}
