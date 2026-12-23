// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_slot.c: the properties of the picked `slot`, as Spine gives them: Color, Tint Black and Blending. In
// setup mode a change goes into the statement of the `slot`. A property at its default has no key in the text. Tint
// Black and Blending are values of the setup pose alone, and so animate mode locks them.
//
// In animate mode a change of the color is a change that no key holds, and the viewport shows it. Auto Key keys it at
// once, and K keys it with the other changes. The key button next to the color keys the color on show. With Separate on
// (skeleton_editor_separate.c), the color and its alpha each have a key button of their own. The dark color of Tint
// Black goes with the color.
//
// The color on show comes from a pose of the text at the frame on show. The read runs again only where the text, the
// frame, the `slot` or a change is new
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "memoria_operor/memoria_operor.h"

// the marks of what the last read of the color saw
#define SLOT_MARKS 7u
// the channels of a color with its alpha, and with its dark color
#define SLOT_LIGHTS 4u
#define SLOT_CHANNELS 7u
// the bits of the two parts of a color
#define SLOT_COLOR_BIT (1u << R2D_SKELETON_SLOT_COLOR)
#define SLOT_ALPHA_BIT (1u << R2D_SKELETON_SLOT_ALPHA)
// the bytes that a turn of Tint Black adds to a statement at most
#define SLOT_ADDS 256u
// the words of the blends in the order of their codes
static const char *const s_slot_blends[R2D_SKELETON_SLOT_BLENDS] = {"normal", "additive", "multiply", "screen"};
_Static_assert((REDDO2D_BLEND_NORMAL == 0u) && (REDDO2D_BLEND_ADDITIVE == 1u) && (REDDO2D_BLEND_MULTIPLY == 2u) &&
                   (REDDO2D_BLEND_SCREEN == 3u),
               "skeleton_editor_slot.c: the words of the blends stand in the order of their codes");

// The color of each `slot` with a change, with its alpha and its dark color, each channel from 0 to 1. Then come the
// bits of the parts that changed, and the bits of the parts that the next put of keys keys. The count of the reads that
// a change asks for follows. Last come the marks of the read of the picked `slot`, and its properties
typedef struct
{
    float change[REDDO2D_SLOTS][SLOT_CHANNELS];
    unsigned int changed[REDDO2D_SLOTS];
    unsigned int keying[REDDO2D_SLOTS];
    unsigned long long serial;
    unsigned long long marks[SLOT_MARKS];
    R2dSkeletonSlotShown shown;
} SkeletonSlot;

static SkeletonSlot s_slot;

// the bits of each `slot` in `bits` as one
static unsigned int slot_any(const unsigned int *bits)
{
    unsigned int any = 0u;
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        any |= bits[slot];
    }
    return any;
}

int skeleton_editor_slot_held(void)
{
    return slot_any(s_slot.changed) != 0u;
}

void skeleton_editor_slot_cleared(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_slot.changed, .val = 0, .bytes = sizeof(s_slot.changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_slot.keying, .val = 0, .bytes = sizeof(s_slot.keying));
    s_slot.serial += 1ULL;
}

void skeleton_editor_slot_keying(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_slot.keying, .src = s_slot.changed, .bytes = sizeof(s_slot.keying));
}

void skeleton_editor_slot_keyed(int written)
{
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        s_slot.changed[slot] &= ~(written ? s_slot.keying[slot] : 0u);
        s_slot.keying[slot] = 0u;
    }
    s_slot.serial += 1ULL;
}

void skeleton_editor_slot_posed(Reddo2dPose *pose)
{
    for (unsigned int slot = 0u; slot < pose->skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &pose->slots[slot];
        const float *const change = s_slot.change[slot];
        const int color = (s_slot.changed[slot] & SLOT_COLOR_BIT) != 0u;
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            own->color[channel] = color ? change[channel] : own->color[channel];
            own->dark[channel] = color ? change[SLOT_LIGHTS + channel] : own->dark[channel];
        }
        own->color[3] = ((s_slot.changed[slot] & SLOT_ALPHA_BIT) != 0u) ? change[3] : own->color[3];
    }
}

// The timeline of the keys of the part `part` of the color of the `slot` `slot`. The dark color goes with the color. An
// animation whose keys of the `slot` have no dark color keeps its timeline
static unsigned int slot_timeline(const Reddo2dSkeleton *skeleton, unsigned int animation, unsigned int slot,
                                  unsigned int part)
{
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    int plain = 0;
    int darkened = 0;
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const int own = (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_SLOT) &&
                        (REDDO2D_SKELETON_INDEX(key->target) == slot);
        plain = plain || (own && ((key->timeline == REDDO2D_TIMELINE_RGBA) || (key->timeline == REDDO2D_TIMELINE_RGB)));
        darkened = darkened ||
                   (own && ((key->timeline == REDDO2D_TIMELINE_RGBA2) || (key->timeline == REDDO2D_TIMELINE_RGB2)));
    }
    const int given = (skeleton->slots[slot].given & (1u << REDDO2D_SLOT_DARK)) != 0u;
    const int dark = darkened || (given && !plain);
    const unsigned int whole = dark ? REDDO2D_TIMELINE_RGBA2 : REDDO2D_TIMELINE_RGBA;
    const unsigned int color = dark ? REDDO2D_TIMELINE_RGB2 : REDDO2D_TIMELINE_RGB;
    const unsigned int apart = (part == R2D_SKELETON_SLOT_ALPHA) ? REDDO2D_TIMELINE_ALPHA : color;
    return skeleton_editor_separate_faded(slot) ? apart : whole;
}

int skeleton_editor_slot_put(const Reddo2dSkeleton *skeleton, unsigned int animation, const Reddo2dPose *pose,
                             SkeletonKeysTake *take, unsigned int *any)
{
    int kept = 1;
    for (unsigned int slot = 0u; kept && (slot < skeleton->count.slots); slot += 1u)
    {
        const Reddo2dPoseSlot *const own = &pose->slots[slot];
        const float numbers[SLOT_CHANNELS] = {own->color[0], own->color[1], own->color[2], own->color[3],
                                              own->dark[0],  own->dark[1],  own->dark[2]};
        // with the parts in one key, one put takes both of them
        const unsigned int both = (s_slot.keying[slot] != 0u) ? SLOT_COLOR_BIT : 0u;
        const unsigned int parts = skeleton_editor_separate_faded(slot) ? s_slot.keying[slot] : both;
        for (unsigned int part = 0u; kept && (part < R2D_SKELETON_SLOT_PARTS); part += 1u)
        {
            if (((parts >> part) & 1u) == 0u)
            {
                continue;
            }
            *any = 1u;
            kept = EMBED_CALL(reddo2d_dopesheet.colored, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                              .animation = animation, .slot = slot,
                              .timeline = slot_timeline(skeleton, animation, slot, part), .numbers_read = numbers,
                              .frame = g_skeleton_editor.at, .entries = take->entries, .entries_count = take->count,
                              .entries_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .entries_count_out = &take->count,
                              .text_out = take->text, .length = take->length, .text_room = SKELETON_KEYS_BODY,
                              .length_out = &take->length);
        }
    }
    return kept;
}

// 1 where the frame on show has a key of the timeline `timeline` of the `slot` `slot`
static int slot_marked(unsigned int slot, unsigned int timeline)
{
    return skeleton_editor_mark_held(SKELETON_EDITOR_SLOT_MARK(slot, g_skeleton_editor.at, timeline));
}

// the state of the key button of the part `part` of the color of the `slot` `slot`, one of R2D_SKELETON_EDITOR_KEY_*
static unsigned int slot_state(unsigned int slot, unsigned int part, int separate)
{
    const int whole = slot_marked(slot, REDDO2D_TIMELINE_RGBA) || slot_marked(slot, REDDO2D_TIMELINE_RGBA2);
    const int color = slot_marked(slot, REDDO2D_TIMELINE_RGB) || slot_marked(slot, REDDO2D_TIMELINE_RGB2);
    const int alpha = slot_marked(slot, REDDO2D_TIMELINE_ALPHA);
    const int keyed = whole || (separate && ((part == R2D_SKELETON_SLOT_ALPHA) ? alpha : color));
    const unsigned int changed = s_slot.changed[slot] & (separate ? (1u << part) : (SLOT_COLOR_BIT | SLOT_ALPHA_BIT));
    const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
    return (changed != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
}

// the `count` channels at `channels`, each from 0 to 1, as the bytes of a color
static unsigned int slot_packed(const float *channels, unsigned int count)
{
    unsigned int color = 0u;
    for (unsigned int channel = 0u; channel < count; channel += 1u)
    {
        const float kept = (channels[channel] < 0.0f) ? 0.0f : ((channels[channel] > 1.0f) ? 1.0f : channels[channel]);
        // a channel from 0 to 1 is a byte from 0 to 255
        color = (color << 8u) | (unsigned int)((kept * 255.0f) + 0.5f);
    }
    return color;
}

// the properties of the picked `slot` of `skeleton` at the frame on show
static void slot_read(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    const unsigned int slot = g_skeleton_editor.slot_picked;
    Reddo2dPose *const pose = (slot < skeleton->count.slots) ? skeleton_editor_vertices_posed(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    const Reddo2dSlot *const own = &skeleton->slots[slot];
    s_slot.shown = (R2dSkeletonSlotShown){.offered = 1,
                                          .color = slot_packed(pose->slots[slot].color, SLOT_LIGHTS),
                                          .dark = slot_packed(pose->slots[slot].dark, 3u),
                                          .tinted = (own->given & (1u << REDDO2D_SLOT_DARK)) != 0u,
                                          // a blend is a code of REDDO2D_BLEND_*, a small whole number
                                          .blend = (unsigned int)own->value[REDDO2D_SLOT_BLEND]};
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static void slot_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = slot_read, .context = NULL});
}

// The properties of the picked `slot` read again where a mark of the last read is new. A play shows a new frame each
// few milliseconds, and the properties follow it as it stops
static void slot_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    DocumentMarks marks;
    const int placed = (editor->key[0] != '\0') && document_marks(editor->key, &marks);
    const unsigned long long seen[SLOT_MARKS] = {placed ? marks.serial : 0ULL, editor->mode, editor->at,
                                                 editor->slot_picked,          editor->skin, s_slot.serial,
                                                 editor->span.frames};
    if (editor->playing ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_slot.marks, .bytes = sizeof(seen)) == 0))
    {
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_slot.marks, .src = seen, .bytes = sizeof(seen));
    s_slot.shown = (R2dSkeletonSlotShown){0};
    if (placed && (editor->slot_picked != REDDO2D_NONE))
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = slot_text_read,
                         .context = NULL);
    }
}

void skeleton_editor_slot_shown(R2dSkeletonSlotShown *shown_out)
{
    slot_followed();
    *shown_out = s_slot.shown;
    const unsigned int slot = g_skeleton_editor.slot_picked;
    if (!shown_out->offered || (slot >= REDDO2D_SLOTS))
    {
        return;
    }
    const int animates = skeleton_editor_inherit_animates();
    const int separate = animates && skeleton_editor_separate_faded(slot);
    shown_out->animates = animates;
    // animate mode with no animation takes no change at all
    shown_out->locked = g_skeleton_editor.mode != R2D_SKELETON_EDITOR_SETUP;
    shown_out->separate = separate;
    for (unsigned int part = 0u; part < R2D_SKELETON_SLOT_PARTS; part += 1u)
    {
        shown_out->states[part] = animates ? slot_state(slot, part, separate) : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

// The change of the picked `slot` on show, or keyed where Auto Key is on or `keys` is 1. `parts` has the bits of its
// parts, and `color` and `dark` its colors. `drag` is the step of undo. 1 where the text changed
static int slot_changed(unsigned int parts, unsigned int color, unsigned int dark, int keys, unsigned int drag)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int slot = editor->slot_picked;
    if ((slot >= REDDO2D_SLOTS) || !skeleton_editor_inherit_animates())
    {
        return 0;
    }
    float *const change = s_slot.change[slot];
    for (unsigned int channel = 0u; channel < SLOT_LIGHTS; channel += 1u)
    {
        // a byte fits a float
        const float share = (float)((color >> (24u - (8u * channel))) & 0xffu) / 255.0f;
        const unsigned int part = (channel == 3u) ? SLOT_ALPHA_BIT : SLOT_COLOR_BIT;
        change[channel] = ((parts & part) != 0u) ? share : change[channel];
    }
    for (unsigned int channel = 0u; ((parts & SLOT_COLOR_BIT) != 0u) && (channel < 3u); channel += 1u)
    {
        // a byte fits a float
        change[SLOT_LIGHTS + channel] = (float)((dark >> (16u - (8u * channel))) & 0xffu) / 255.0f;
    }
    // a change of another frame went with that frame
    editor->change_at = editor->at;
    s_slot.changed[slot] |= parts;
    s_slot.serial += 1ULL;
    if (keys || (editor->auto_key != 0))
    {
        s_slot.keying[slot] |= parts;
        return skeleton_editor_visible_key(drag);
    }
    skeleton_editor_frame_read();
    return 0;
}

// the word `word` for the key `key_word` in the statement of the picked `slot`, NULL to take the key out
static int slot_written(const char *key_word, const char *word, unsigned int drag)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && (editor->slot_picked != REDDO2D_NONE) &&
           skeleton_editor_slot_word_put(editor->key, editor->slot_picked, key_word, word, drag);
}

int skeleton_editor_slot_colored(unsigned int color, int dark, unsigned int drag)
{
    R2dSkeletonSlotShown shown;
    skeleton_editor_slot_shown(&shown);
    if (!shown.offered || (dark && !shown.tinted) || (color == (dark ? shown.dark : shown.color)))
    {
        return 0;
    }
    if (!shown.locked)
    {
        char word[R2D_SKELETON_FIELD_BYTES];
        VerbaLinea line = mmgr_line_over(word, sizeof(word));
        mmgr_line_hex(&line, color, dark ? 6u : 8u);
        (void)mmgr_line_finish(&line);
        // white with a whole alpha is the default, and has no key. A dark color says that Tint Black is on, and stays
        return slot_written(dark ? "dark" : "color", (!dark && (color == 0xffffffffu)) ? NULL : word, drag);
    }
    const unsigned int turned = color ^ shown.color;
    const unsigned int light =
        (((turned >> 8u) != 0u) ? SLOT_COLOR_BIT : 0u) | (((turned & 0xffu) != 0u) ? SLOT_ALPHA_BIT : 0u);
    return dark ? slot_changed(SLOT_COLOR_BIT, shown.color, color, 0, drag)
                : slot_changed(light, color, shown.dark, 0, drag);
}

int r2d_skeleton_slot_keyed(const R2dSkeletonEditorCfg *args)
{
    R2dSkeletonSlotShown shown;
    skeleton_editor_slot_shown(&shown);
    if (!shown.offered || (args->at >= R2D_SKELETON_SLOT_PARTS))
    {
        return 0;
    }
    const unsigned int parts = shown.separate ? (1u << args->at) : (SLOT_COLOR_BIT | SLOT_ALPHA_BIT);
    return slot_changed(parts, shown.color, shown.dark, 1, VIEW_DRAG_NONE);
}

int r2d_skeleton_slot_blended(const R2dSkeletonEditorCfg *args)
{
    if (args->at >= R2D_SKELETON_SLOT_BLENDS)
    {
        return 0;
    }
    return slot_written("blend", (args->at != REDDO2D_BLEND_NORMAL) ? s_slot_blends[args->at] : NULL, VIEW_DRAG_NONE);
}

// A turn of Tint Black: the run of the text that it changes, the `slot`, and 1 to turn it on
typedef struct
{
    SkeletonEditorRun run;
    unsigned int slot;
    unsigned int tint;
} SlotTint;

// the statement of the `slot` and its color keys in each animation, as one run
static void slot_tint_made(const Reddo2dSkeleton *skeleton, void *context)
{
    SlotTint *const turn = (SlotTint *)context;
    if (turn->slot >= skeleton->count.slots)
    {
        return;
    }
    const size_t room = (size_t)turn->run.length + (((size_t)skeleton->count.keys + 1u) * SLOT_ADDS);
    turn->run.cell = g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner);
    if (turn->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(turn->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_dopesheet.tinted, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                .slot = turn->slot, .tint = turn->tint, .text = turn->run.text,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .length = (unsigned int)turn->run.length, .out = &out, .lines_out = places);
    skeleton_editor_run_made(&turn->run, places, out.at, made ? skeleton->slots[turn->slot].line : 0u);
}

static void slot_tint_read(const EachTextLengthCfg *args)
{
    SlotTint *const turn = (SlotTint *)args->context;
    turn->run.text = args->text;
    turn->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = slot_tint_made, .context = turn});
}

int r2d_skeleton_slot_tinted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const char *const key = g_skeleton_editor.key;
    R2dSkeletonSlotShown shown;
    skeleton_editor_slot_shown(&shown);
    if (!shown.offered || shown.locked)
    {
        return 0;
    }
    SlotTint turn = {.slot = g_skeleton_editor.slot_picked, .tint = shown.tinted ? 0u : 1u};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = slot_tint_read, .context = &turn);
    const unsigned int line = skeleton_editor_run_put(key, &turn.run);
    if (line == 0u)
    {
        return 0;
    }
    skeleton_editor_cursor_placed(key, line);
    skeleton_editor_tree_read();
    return 1;
}
