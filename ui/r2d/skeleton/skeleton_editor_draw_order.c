// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_draw_order.c: Draw Order of the tree, as in Spine. The slots stand under it, and a `slot` higher in
// the list draws on top of those below. A drag moves a `slot` up or down in the list, and so do the keys + and -.
//
// In setup mode a move puts the `slot` statements in their new order. The keys of the draw order keep their orders. In
// animate mode a move is a change that no key holds, and the viewport and the tree show it. Auto Key keys it at once,
// and K keys it with the other changes. The key button of Draw Order keys the order on show.
//
// A `slot` has its place in the text as its number in the editor. A new order gives the slots new numbers, and an undo
// gives them back. Thus each read of the tree finds the picked slots again by their names
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/draw_order.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a statement of a key of the draw order past the name of its `slot`, at most
#define DRAWN_ADDS 32u

// a move of a `slot` by a key of the active animation: its frame, its `slot`, and its places
typedef struct
{
    unsigned int frame;
    unsigned int slot;
    long long places;
} DrawnMove;

// First come the moves of the keys, with their count. Then come the names of the slots of the text, with their count,
// and the row of Draw Order, REDDO2D_NONE for none. Then comes the order of a change, the `slot` at each place. Last
// come whether a change waits for a key, and whether the next put of keys keys it
typedef struct
{
    DrawnMove moves[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int move_count;
    char names[REDDO2D_SLOTS][REDDO2D_CHAIN_BYTES];
    unsigned int slots;
    unsigned int row;
    unsigned int change[REDDO2D_SLOTS];
    int changed;
    int keying;
} SkeletonDrawn;

static SkeletonDrawn s_drawn = {.row = REDDO2D_NONE};

void skeleton_editor_drawn_bits_moved(unsigned long long *bits, const unsigned int *places, unsigned int count)
{
    unsigned long long moved[R2D_SKELETON_SLOT_WORDS] = {0ULL};
    for (unsigned int slot = 0u; slot < count; slot += 1u)
    {
        const unsigned long long bit = (bits[slot / 64u] >> (slot % 64u)) & 1ULL;
        const unsigned int place = places[slot];
        moved[(place < REDDO2D_SLOTS) ? (place / 64u) : 0u] |= (place < REDDO2D_SLOTS) ? (bit << (place % 64u)) : 0ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bits, .src = moved, .bytes = sizeof(moved));
}

void skeleton_editor_drawn_followed(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    SkeletonDrawn *const drawn = &s_drawn;
    unsigned int places[REDDO2D_SLOTS];
    int moved = 0;
    for (unsigned int slot = 0u; slot < drawn->slots; slot += 1u)
    {
        const char *const name = drawn->names[slot];
        const int stays =
            (slot < skeleton->count.slots) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->slots[slot].name,
                                                         .other = name, .cap = REDDO2D_CHAIN_BYTES);
        const unsigned int found =
            stays ? REDDO2D_NONE
                  : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
        // a `slot` with a new name keeps its number
        const int renumbered = (found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_SLOT);
        places[slot] = renumbered ? REDDO2D_SKELETON_INDEX(found) : slot;
        moved = moved || renumbered;
    }
    if (moved)
    {
        editor->slot_picked = (editor->slot_picked < drawn->slots) ? places[editor->slot_picked] : editor->slot_picked;
        editor->slot_first = (editor->slot_first < drawn->slots) ? places[editor->slot_first] : editor->slot_first;
        skeleton_editor_drawn_bits_moved(editor->slot_picks, places, drawn->slots);
        skeleton_editor_selects_slots_moved(places, drawn->slots);
    }
    drawn->slots = skeleton->count.slots;
    for (unsigned int slot = 0u; slot < drawn->slots; slot += 1u)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = drawn->names[slot], .src = skeleton->slots[slot].name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

void skeleton_editor_drawn_rows(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    s_drawn.row = REDDO2D_NONE;
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        const int own =
            (editor->tree[row].kind == REDDO2D_TREE_GROUP) && (editor->tree_places[row] == REDDO2D_TREE_DRAW_ORDER);
        s_drawn.row = own ? row : s_drawn.row;
    }
}

void skeleton_editor_drawn_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline == REDDO2D_TIMELINE_DRAWORDER)
        {
            // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
            const unsigned int frame = (unsigned int)((key->time * skeleton->fps) + 0.5);
            // a place in the draw order is a whole number far inside 32 bits
            s_drawn.moves[count] = (DrawnMove){frame, REDDO2D_SKELETON_INDEX(key->target), (long long)key->value[0]};
            count += 1u;
        }
    }
    s_drawn.move_count = count;
}

// The frame of the last key of the draw order up to the frame on show, REDDO2D_NONE for none
static unsigned int drawn_key_frame(void)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; skeleton_editor_inherit_animates() && (at < s_drawn.move_count); at += 1u)
    {
        const unsigned int frame = s_drawn.moves[at].frame;
        found = ((frame <= g_skeleton_editor.at) && ((found == REDDO2D_NONE) || (frame > found))) ? frame : found;
    }
    return found;
}

// the order on show into `order`, the `slot` at each place, with the change that no key holds
static void drawn_order_shown(unsigned int *order)
{
    const SkeletonDrawn *const drawn = &s_drawn;
    const unsigned int frame = drawn_key_frame();
    long long places[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < drawn->slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
    }
    for (unsigned int at = 0u; (frame != REDDO2D_NONE) && (at < drawn->move_count); at += 1u)
    {
        const DrawnMove *const move = &drawn->moves[at];
        if ((move->frame == frame) && (move->slot < drawn->slots))
        {
            places[move->slot] = (long long)move->slot + move->places;
        }
    }
    if (drawn->changed && draw_order_whole(drawn->change, drawn->slots))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = order, .src = drawn->change, .bytes = sizeof(drawn->change));
        return;
    }
    draw_order_made(places, drawn->slots, order);
}

void skeleton_editor_drawn_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const SkeletonDrawn *const drawn = &s_drawn;
    if ((drawn->row >= editor->rows) || ((drawn->row + drawn->slots) >= editor->rows))
    {
        return;
    }
    const unsigned int first = drawn->row + 1u;
    unsigned int order[REDDO2D_SLOTS];
    drawn_order_shown(order);
    // the row of each `slot` now
    unsigned int rows[REDDO2D_SLOTS];
    for (unsigned int at = 0u; at < drawn->slots; at += 1u)
    {
        rows[editor->tree_places[first + at]] = first + at;
    }
    // the `slot` in front stands first. Each `slot` goes to its row, and the `slot` that was there takes its old row
    for (unsigned int at = 0u; at < drawn->slots; at += 1u)
    {
        const unsigned int slot = order[drawn->slots - 1u - at];
        const unsigned int from = rows[slot];
        const unsigned int to = first + at;
        const unsigned int other = editor->tree_places[to];
        if (from != to)
        {
            const R2dSkeletonTreeRow row = editor->tree[to];
            editor->tree[to] = editor->tree[from];
            editor->tree[from] = row;
            editor->tree_places[to] = slot;
            editor->tree_places[from] = other;
            rows[slot] = to;
            rows[other] = from;
        }
    }
    const int own = editor->slot_drawn && (editor->slot_picked < drawn->slots);
    editor->slot_row = own ? rows[editor->slot_picked] : editor->slot_row;
    const unsigned int keyed =
        (drawn_key_frame() == editor->at) ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    const unsigned int state = drawn->changed ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
    // a skeleton with no `slot` has no order to key
    editor->tree[drawn->row].key_state =
        (skeleton_editor_inherit_animates() && (drawn->slots != 0u)) ? state : R2D_SKELETON_EDITOR_KEY_OFF;
}

int skeleton_editor_drawn_held(void)
{
    return s_drawn.changed;
}

void skeleton_editor_drawn_cleared(void)
{
    s_drawn.changed = 0;
    s_drawn.keying = 0;
}

void skeleton_editor_drawn_posed(Reddo2dPose *pose)
{
    if (s_drawn.changed && draw_order_whole(s_drawn.change, pose->skeleton->count.slots))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pose->order, .src = s_drawn.change, .bytes = sizeof(pose->order));
    }
}

void skeleton_editor_drawn_keying(void)
{
    s_drawn.keying = s_drawn.changed;
}

int skeleton_editor_drawn_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                              unsigned int *any)
{
    if (!s_drawn.keying)
    {
        return 1;
    }
    *any = 1u;
    return EMBED_CALL(reddo2d_dopesheet.ordered, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
                      .order_read = s_drawn.change, .frame = g_skeleton_editor.at, .entries = take->entries,
                      .entries_count = take->count, .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                      .entries_count_out = &take->count, .text_out = take->text, .length = take->length,
                      .text_room = SKELETON_KEYS_BODY, .length_out = &take->length);
}

void skeleton_editor_drawn_keyed(int written)
{
    s_drawn.changed = s_drawn.changed && !(written && s_drawn.keying);
    s_drawn.keying = 0;
}

// The new order `order` as a change of the frame on show, or keyed where Auto Key is on or `keys` is 1. 1 where the
// text changed
static int drawn_changed(const unsigned int *order, int keys)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // a change of another frame went with that frame
    editor->change_at = editor->at;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_drawn.change, .src = order, .bytes = sizeof(s_drawn.change));
    s_drawn.changed = 1;
    if (keys || (editor->auto_key != 0))
    {
        s_drawn.keying = 1;
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

// A new order of the setup pose: the run of the text that it changes, the order, and the line that the cursor takes
typedef struct
{
    SkeletonEditorRun run;
    const unsigned int *order;
    unsigned int line;
} DrawnSetup;

// The bytes that the keys of the draw order of `skeleton` take in their new form, at most. Each key can move each
// `slot`, and a new time begins a key
static size_t drawn_keys_room(const Reddo2dSkeleton *skeleton)
{
    size_t each = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        each += EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = skeleton->slots[slot].name, .cap = REDDO2D_CHAIN_BYTES) +
                DRAWN_ADDS;
    }
    size_t keys = 0u;
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        double time = -1.0;
        for (unsigned int place = 0u; place < animation->keys; place += 1u)
        {
            const Reddo2dKey *const key = &skeleton->keys[animation->first_key + place];
            const int begins = (key->timeline == REDDO2D_TIMELINE_DRAWORDER) && (key->time != time);
            keys += begins ? 1u : 0u;
            time = begins ? key->time : time;
        }
    }
    return keys * each;
}

// the `slot` statements and the keys of the draw order as one run
static void drawn_setup_made(const Reddo2dSkeleton *skeleton, void *context)
{
    DrawnSetup *const setup = (DrawnSetup *)context;
    // a text that changed since the last read of the tree takes no write
    if (skeleton->count.slots != s_drawn.slots)
    {
        return;
    }
    // the last line can have no line end, and each `slot` statement takes one
    const size_t room = (size_t)setup->run.length + drawn_keys_room(skeleton) + 1u;
    setup->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (setup->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(setup->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_dopesheet.reordered, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                .order_read = setup->order, .text = setup->run.text,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .length = (unsigned int)setup->run.length, .out = &out, .lines_out = places);
    skeleton_editor_run_made(&setup->run, places, out.at, made ? setup->line : 0u);
}

static void drawn_setup_read(const EachTextLengthCfg *args)
{
    DrawnSetup *const setup = (DrawnSetup *)args->context;
    setup->run.text = args->text;
    setup->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = drawn_setup_made, .context = setup});
}

// The `slot` `slot` moved to the place `place` of the draw order, 0 for the back. The others keep their order. 1 where
// the text changed
static int drawn_moved(unsigned int slot, unsigned int place)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int order[REDDO2D_SLOTS] = {0u};
    drawn_order_shown(order);
    unsigned int from = 0u;
    while ((from < s_drawn.slots) && (order[from] != slot))
    {
        from += 1u;
    }
    if ((from >= s_drawn.slots) || (place >= s_drawn.slots) || (from == place))
    {
        return 0;
    }
    while (from != place)
    {
        const unsigned int next = (from < place) ? (from + 1u) : (from - 1u);
        order[from] = order[next];
        from = next;
    }
    order[place] = slot;
    if (editor->mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return skeleton_editor_inherit_animates() && drawn_changed(order, 0);
    }
    // The cursor stays on the `slot`, or on the picked attachment. In setup mode the place of a `slot` is its number,
    // and thus its statement goes to the line of the `slot` at the new place
    const unsigned int own =
        (editor->slot_picked != REDDO2D_NONE) ? (s_drawn.row + s_drawn.slots - place) : editor->attachment_row;
    DrawnSetup setup = {.order = order, .line = (own < editor->rows) ? editor->tree[own].line : 0u};
    if (setup.line == 0u)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = drawn_setup_read,
                     .context = &setup);
    const unsigned int line = skeleton_editor_run_put(editor->key, &setup.run);
    if (line == 0u)
    {
        return 0;
    }
    skeleton_editor_cursor_placed(editor->key, line);
    skeleton_editor_tree_read();
    return 1;
}

int r2d_skeleton_draw_order_placed(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int drawn = (args->at < editor->rows) && (editor->tree[args->at].kind == REDDO2D_TREE_DRAWN);
    if (!drawn || (args->to > s_drawn.slots) || (s_drawn.row >= editor->rows))
    {
        return 0;
    }
    const unsigned int from = args->at - (s_drawn.row + 1u);
    // the rows below the gap move up by one where the `slot` comes from above it
    const unsigned int to = (args->to > from) ? (args->to - 1u) : args->to;
    return (from < s_drawn.slots) && (to < s_drawn.slots) &&
           drawn_moved(editor->tree_places[args->at], s_drawn.slots - 1u - to);
}

// The `slot` of the selection: the picked `slot`, or that of the picked attachment. REDDO2D_NONE for none
static unsigned int drawn_slot_picked(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (editor->slot_picked != REDDO2D_NONE)
    {
        return editor->slot_picked;
    }
    unsigned int row = skeleton_editor_attachment_held() ? editor->attachment_row : editor->rows;
    // an attachment stands under its `slot`, with other attachments and placeholders between
    while ((row < editor->rows) && (row > 0u) && (editor->tree[row].kind != REDDO2D_TREE_SLOT))
    {
        row -= 1u;
    }
    const int slotted = (row < editor->rows) && (editor->tree[row].kind == REDDO2D_TREE_SLOT);
    return slotted ? editor->tree_places[row] : REDDO2D_NONE;
}

int r2d_skeleton_draw_order_offered(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return drawn_slot_picked() != REDDO2D_NONE;
}

int r2d_skeleton_draw_order_stepped(const R2dSkeletonEditorCfg *args)
{
    const unsigned int slot = drawn_slot_picked();
    if (slot >= s_drawn.slots)
    {
        return 0;
    }
    unsigned int order[REDDO2D_SLOTS] = {0u};
    drawn_order_shown(order);
    long long place = 0LL;
    for (unsigned int at = 0u; at < s_drawn.slots; at += 1u)
    {
        place = (order[at] == slot) ? (long long)at : place;
    }
    const long long last = (long long)s_drawn.slots - 1LL;
    place += (long long)args->steps;
    place = (place < 0LL) ? 0LL : ((place > last) ? last : place);
    // the place is from 0 to the last place
    return drawn_moved(slot, (unsigned int)place);
}

int r2d_skeleton_draw_order_keyed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (!skeleton_editor_inherit_animates() || (s_drawn.slots == 0u))
    {
        return 0;
    }
    unsigned int order[REDDO2D_SLOTS] = {0u};
    drawn_order_shown(order);
    return drawn_changed(order, 1);
}
