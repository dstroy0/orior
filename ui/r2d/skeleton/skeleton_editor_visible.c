// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_visible.c: the attachment that each `slot` shows, as Spine sets it from the tree. Each attachment has
// a paperclip icon, and a press on it shows the attachment in its `slot`. A press on the icon of the attachment on show
// hides it, as a `slot` shows one attachment or none.
//
// In setup mode a press writes `attachment` of the `slot` statement. In animate mode it is a change that no key holds,
// and the viewport shows it. Auto Key keys it at once, and K keys it with the other changes. The row of a `slot` has a
// key button there, which keys the attachment that the `slot` shows. The button shows red where a key stands at the
// frame on show, orange where a change waits for a key, and green else. The row of a bone has the button only while a
// change of its transform waits for a key (skeleton_editor_pose.c).
//
// A read of the tree gives the attachment of each `slot` in the setup pose. A read of the Dopesheet gives the
// attachment keys of the active animation. The attachment on show at a frame comes from the last key of the `slot` up
// to it
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "memoria_operor/memoria_operor.h"

#define VISIBLE_WORDS (REDDO2D_SLOTS / 64u)
_Static_assert((REDDO2D_SLOTS % 64u) == 0u, "skeleton_editor_visible.c: the bits of the slots fill whole words");
// the bytes that the new value of a `slot` statement adds at most: the key, and the name with a mark on each byte
#define VISIBLE_ADDS ((2u * REDDO2D_CHAIN_BYTES) + 32u)

// an attachment key of the active animation: its `slot`, its frame, its place in the text order, and its attachment
typedef struct
{
    unsigned int slot;
    unsigned int frame;
    unsigned int place;
    unsigned int attachment;
} VisibleKey;

// First come the `slot` of each attachment and the attachment of each `slot` in the setup pose, with the count of the
// slots. The keys follow, sorted by their `slot` and their frame. Then come the bits of the slots with a change and the
// attachment of each change, REDDO2D_NONE for none. Last come the bits of the slots that the next put of keys keys
typedef struct
{
    unsigned int slot_of[REDDO2D_ATTACHMENTS];
    unsigned int setup[REDDO2D_SLOTS];
    unsigned int slots;
    VisibleKey keys[R2D_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    unsigned long long changed[VISIBLE_WORDS];
    unsigned int change[REDDO2D_SLOTS];
    unsigned long long keying[VISIBLE_WORDS];
} SkeletonVisible;

static SkeletonVisible s_visible;

// 1 where a word of the bits `bits` of the slots is not 0
static int visible_any(const unsigned long long *bits)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < VISIBLE_WORDS; word += 1u)
    {
        any |= bits[word];
    }
    return any != 0ULL;
}

// 1 where the bits `bits` hold the `slot` `slot`
static int visible_bit(const unsigned long long *bits, unsigned int slot)
{
    return ((bits[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL;
}

// the attachment `name` of the `slot` `slot` in the active skin, or else in the skin `default`. REDDO2D_NONE for none
static unsigned int visible_found(const Reddo2dSkeleton *skeleton, unsigned int slot, const char *name)
{
    const unsigned int skins[2] = {skeleton_editor_skin_of(skeleton), g_skeleton_editor.skin_plain};
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (name[0] != '\0') && (at < 2u); at += 1u)
    {
        found = (skins[at] < skeleton->count.skins)
                    ? EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                 .skin = skins[at], .slot = slot, .name = name)
                    : REDDO2D_NONE;
    }
    return found;
}

void skeleton_editor_visible_setup(const Reddo2dSkeleton *skeleton)
{
    SkeletonVisible *const visible = &s_visible;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        visible->slot_of[at] = skeleton->attachments[at].slot;
    }
    visible->slots = skeleton->count.slots;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        visible->setup[slot] = visible_found(skeleton, slot, skeleton->slots[slot].attachment);
    }
}

// the order of two attachment keys, by their `slot`, then their frame, then their place in the text
static int visible_key_order(const void *left, const void *right)
{
    const VisibleKey *const one = (const VisibleKey *)left;
    const VisibleKey *const other = (const VisibleKey *)right;
    const unsigned int mine[3] = {one->slot, one->frame, one->place};
    const unsigned int theirs[3] = {other->slot, other->frame, other->place};
    int order = 0;
    for (unsigned int at = 0u; (order == 0) && (at < 3u); at += 1u)
    {
        order = (mine[at] < theirs[at]) ? -1 : ((mine[at] > theirs[at]) ? 1 : 0);
    }
    return order;
}

void skeleton_editor_visible_keys(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    SkeletonVisible *const visible = &s_visible;
    visible->key_count = 0u;
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < held->keys) && (count < R2D_SKELETON_EDITOR_SHEET_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        if (key->timeline != REDDO2D_TIMELINE_ATTACHMENT)
        {
            continue;
        }
        const unsigned int slot = REDDO2D_SKELETON_INDEX(key->target);
        // a time of an animation is a few minutes at most, and its frame is far inside an unsigned int
        const unsigned int frame = (unsigned int)((key->time * skeleton->fps) + 0.5);
        visible->keys[count] = (VisibleKey){slot, frame, at, visible_found(skeleton, slot, key->name)};
        count += 1u;
    }
    VisibleKey *const spare =
        (count > 1u) ? g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(VisibleKey), g_skeleton_owner)
                     : NULL;
    if (spare != NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = visible->keys, .bytes = sizeof(VisibleKey), .scratch = spare,
                         .count = count, .order = visible_key_order);
        g_platform_guard->buf_release(spare, g_skeleton_owner);
    }
    visible->key_count = ((count > 1u) && (spare == NULL)) ? 0u : count;
}

// The count of the sorted keys up to the frame `frame` of the `slot` `slot`, from a binary search. The keys of each
// `slot` before it count too
static unsigned int visible_keys_before(unsigned int slot, unsigned int frame)
{
    unsigned int low = 0u;
    unsigned int high = s_visible.key_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const VisibleKey *const key = &s_visible.keys[middle];
        const int before = (key->slot < slot) || ((key->slot == slot) && (key->frame <= frame));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// the last key of the `slot` `slot` up to the frame on show in animate mode, or NULL
static const VisibleKey *visible_key(unsigned int slot)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    const unsigned int before = animate ? visible_keys_before(slot, editor->at) : 0u;
    const VisibleKey *const key = (before != 0u) ? &s_visible.keys[before - 1u] : NULL;
    return ((key != NULL) && (key->slot == slot)) ? key : NULL;
}

// the attachment that the `slot` `slot` shows at the frame on show, with its change
static unsigned int visible_shown(unsigned int slot)
{
    const VisibleKey *const key = visible_key(slot);
    const unsigned int held = (key != NULL) ? key->attachment : s_visible.setup[slot];
    return visible_bit(s_visible.changed, slot) ? s_visible.change[slot] : held;
}

unsigned int skeleton_editor_attachment_slot(unsigned int attachment)
{
    const unsigned int slot = (attachment < REDDO2D_ATTACHMENTS) ? s_visible.slot_of[attachment] : REDDO2D_NONE;
    return ((slot < s_visible.slots) && (visible_shown(slot) == attachment)) ? slot : REDDO2D_NONE;
}

void skeleton_editor_visible_states(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int animate = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    for (unsigned int row = 0u; row < editor->rows; row += 1u)
    {
        R2dSkeletonTreeRow *const held = &editor->tree[row];
        const unsigned int place = editor->tree_places[row];
        const int attached = (held->kind == REDDO2D_TREE_ATTACHMENT) && (place < REDDO2D_ATTACHMENTS) &&
                             (s_visible.slot_of[place] < s_visible.slots);
        const int shown = attached && (visible_shown(s_visible.slot_of[place]) == place);
        const unsigned int clip = shown ? R2D_SKELETON_TREE_CLIP_ON : R2D_SKELETON_TREE_CLIP_OFF;
        held->clip = attached ? clip : R2D_SKELETON_TREE_CLIP_NONE;
        if (animate && (held->kind == REDDO2D_TREE_BONE) && (place < REDDO2D_BONES))
        {
            held->key_state =
                (editor->changed[place] != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : R2D_SKELETON_EDITOR_KEY_OFF;
        }
        const int slotted = (held->kind == REDDO2D_TREE_SLOT) || (held->kind == REDDO2D_TREE_DRAWN);
        if (animate && slotted && (place < s_visible.slots))
        {
            const VisibleKey *const key = visible_key(place);
            const unsigned int keyed = ((key != NULL) && (key->frame == editor->at)) ? R2D_SKELETON_EDITOR_KEY_KEYED
                                                                                     : R2D_SKELETON_EDITOR_KEY_NONE;
            held->key_state = visible_bit(s_visible.changed, place) ? R2D_SKELETON_EDITOR_KEY_CHANGED : keyed;
        }
    }
}

int skeleton_editor_visible_held(void)
{
    return visible_any(s_visible.changed);
}

void skeleton_editor_visible_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_visible.changed, .val = 0, .bytes = sizeof(s_visible.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_visible.keying, .val = 0, .bytes = sizeof(s_visible.keying));
}

void skeleton_editor_visible_posed(Reddo2dPose *pose)
{
    for (unsigned int slot = 0u; slot < pose->skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &pose->slots[slot];
        const int changed = visible_bit(s_visible.changed, slot);
        const unsigned int shown = changed ? s_visible.change[slot] : own->attachment;
        // a deform key and a sequence key belong to the attachment that the change hides
        own->deform_key = (shown == own->attachment) ? own->deform_key : REDDO2D_NONE;
        own->sequence = (shown == own->attachment) ? own->sequence : REDDO2D_NONE;
        own->attachment = shown;
    }
}

void skeleton_editor_visible_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_visible.keying, .src = s_visible.changed,
               .bytes = sizeof(s_visible.keying));
}

int skeleton_editor_visible_put(const Reddo2dSkeleton *skeleton, unsigned int animation, SkeletonKeysTake *take,
                                unsigned int *any)
{
    int kept = 1;
    for (unsigned int slot = 0u; kept && (slot < skeleton->count.slots); slot += 1u)
    {
        if (!visible_bit(s_visible.keying, slot))
        {
            continue;
        }
        *any = 1u;
        kept = EMBED_CALL(reddo2d_dopesheet.attached, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                          .animation = animation, .slot = slot, .attachment = s_visible.change[slot],
                          .frame = g_skeleton_editor.at, .entries = take->entries, .entries_count = take->count,
                          .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &take->count,
                          .text_out = take->text, .length = take->length, .text_room = SKELETON_KEYS_BODY,
                          .length_out = &take->length);
    }
    return kept;
}

void skeleton_editor_visible_keyed(int written)
{
    for (unsigned int word = 0u; word < VISIBLE_WORDS; word += 1u)
    {
        s_visible.changed[word] &= ~(written ? s_visible.keying[word] : 0ULL);
        s_visible.keying[word] = 0ULL;
    }
}

// A change of the statement of a `slot` in setup mode: the run of the text that it changes, and the `slot`. Then comes
// the attachment to show, REDDO2D_NONE for none. Where `key_word` is not NULL, that key takes the value `word` in place
// of the attachment, and NULL takes the key out. `line` is the line of another statement that takes the key, 0 for that
// of the `slot`
typedef struct
{
    SkeletonEditorRun run;
    unsigned int slot;
    unsigned int attachment;
    const char *key_word;
    const char *word;
    unsigned int line;
} VisibleRead;

// the statement of the `slot` of the read with its new value, or without the key where the value is none
static void visible_slot_put(const Reddo2dSkeleton *skeleton, void *context)
{
    VisibleRead *const read = (VisibleRead *)context;
    if (((read->line == 0u) && (read->slot >= skeleton->count.slots)) ||
        ((read->attachment != REDDO2D_NONE) && (read->attachment >= skeleton->count.attachments)))
    {
        return;
    }
    const unsigned int line = (read->line != 0u) ? read->line : skeleton->slots[read->slot].line;
    const char *const end = read->run.text + read->run.length;
    const char *from = read->run.text;
    for (unsigned int passed = 1u; (from != NULL) && (passed < line); passed += 1u)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from));
        from = (next != NULL) ? (next + 1) : NULL;
    }
    const char *const stop =
        (from != NULL) ? EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from))
                       : NULL;
    if (stop == NULL)
    {
        return;
    }
    char name[(2u * REDDO2D_CHAIN_BYTES) + 3u];
    VerbaLinea named = mmgr_line_over(name, sizeof(name));
    if (read->attachment != REDDO2D_NONE)
    {
        statement_name_put(&named, skeleton->attachments[read->attachment].name);
    }
    (void)mmgr_line_finish(&named);
    const size_t room = (size_t)(stop - from) + VISIBLE_ADDS;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    const char *const shown = (read->attachment != REDDO2D_NONE) ? name : NULL;
    const int keyed = read->key_word != NULL;
    // a statement is under REDDO2D_FILE_BYTES, and its length fits an unsigned int
    const int put = EMBED_CALL(reddo2d_edit.keyed, Reddo2dEditCfg, .text = from, .length = (unsigned int)(stop - from),
                               .key_word = keyed ? read->key_word : "attachment",
                               .value_word = keyed ? read->word : shown, .out = &out);
    mmgr_line_ch(&out, '\n');
    const int fits = put && (mmgr_line_ok(&out) != EMBED_FALSE);
    const unsigned int places[2] = {line, line + 1u};
    skeleton_editor_run_made(&read->run, places, out.at, fits ? line : 0u);
}

static void visible_text_read(const EachTextLengthCfg *args)
{
    VisibleRead *const read = (VisibleRead *)args->context;
    read->run.text = args->text;
    read->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = visible_slot_put, .context = read});
}

int skeleton_editor_run_stayed(const char *key, SkeletonEditorRun *run, void (*each)(const EachTextLengthCfg *args),
                               void *context)
{
    Position cursor = {0ULL, 0ULL};
    const int held = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = each, .context = context);
    if (skeleton_editor_run_put(key, run) == 0u)
    {
        return 0;
    }
    if (held)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        // the statement keeps its line, and so does each statement after it
        const ViewInput placed = {.type = VIEW_POSITION, .row = cursor.line, .column = 0ULL};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &placed, .err_msg = &err_msg);
    }
    skeleton_editor_tree_read();
    if (held && (g_skeleton_editor.attachment_row != REDDO2D_NONE))
    {
        // the picked attachment is the selection of the viewport only while its slot shows it
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = cursor.line + 1ULL);
    }
    return 1;
}

// the change `read` put into the text of the view `key`. 1 where the text changed
static int visible_written(const char *key, VisibleRead *read)
{
    return skeleton_editor_run_stayed(key, &read->run, visible_text_read, read);
}

int skeleton_editor_slot_word_put(const char *key, unsigned int slot, const char *key_word, const char *word,
                                  unsigned int drag)
{
    VisibleRead read = {
        .run = {.drag = drag}, .slot = slot, .attachment = REDDO2D_NONE, .key_word = key_word, .word = word};
    return visible_written(key, &read);
}

int skeleton_editor_line_word_put(const char *key, unsigned int line, const char *key_word, const char *word,
                                  unsigned int drag)
{
    VisibleRead read = {.run = {.drag = drag},
                        .slot = REDDO2D_NONE,
                        .attachment = REDDO2D_NONE,
                        .key_word = key_word,
                        .word = word,
                        .line = line};
    return (line != 0u) && visible_written(key, &read);
}

int r2d_skeleton_visible_turned(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= editor->rows) || (editor->tree[args->at].clip == R2D_SKELETON_TREE_CLIP_NONE))
    {
        return 0;
    }
    const unsigned int place = editor->tree_places[args->at];
    const unsigned int slot = s_visible.slot_of[place];
    const unsigned int next = (visible_shown(slot) == place) ? REDDO2D_NONE : place;
    if (editor->mode == R2D_SKELETON_EDITOR_SETUP)
    {
        VisibleRead read = {.slot = slot, .attachment = next};
        return visible_written(args->key, &read);
    }
    if (editor->span.frames == 0u)
    {
        return 0;
    }
    editor->change_at =
        ((editor->change_count != 0u) || skeleton_editor_visible_held()) ? editor->change_at : editor->at;
    s_visible.change[slot] = next;
    s_visible.changed[slot / 64u] |= 1ULL << (slot % 64u);
    if (editor->auto_key)
    {
        s_visible.keying[slot / 64u] |= 1ULL << (slot % 64u);
        return skeleton_editor_visible_key(VIEW_DRAG_NONE);
    }
    skeleton_editor_frame_read();
    return 0;
}

int r2d_skeleton_visible_keyed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int slotted =
        (args->at < editor->rows) &&
        ((editor->tree[args->at].kind == REDDO2D_TREE_SLOT) || (editor->tree[args->at].kind == REDDO2D_TREE_DRAWN)) &&
        (editor->tree[args->at].key_state != R2D_SKELETON_EDITOR_KEY_OFF);
    const unsigned int slot = slotted ? editor->tree_places[args->at] : REDDO2D_NONE;
    if (slot >= s_visible.slots)
    {
        return 0;
    }
    const unsigned long long bit = 1ULL << (slot % 64u);
    s_visible.change[slot] = visible_shown(slot);
    editor->change_at =
        ((editor->change_count != 0u) || skeleton_editor_visible_held()) ? editor->change_at : editor->at;
    s_visible.changed[slot / 64u] |= bit;
    s_visible.keying[slot / 64u] |= bit;
    return skeleton_editor_visible_key(VIEW_DRAG_NONE);
}
