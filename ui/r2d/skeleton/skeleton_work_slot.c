// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_slot.c: the changes of the slots, the constraints and the events
#include "skeleton_work.h"

void skeleton_work_constraint_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_constraint->changed, .val = 0,
               .bytes = sizeof(args->own_constraint->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_constraint->keying, .val = 0,
               .bytes = sizeof(args->own_constraint->keying));
    args->own_constraint->serial += 1ULL;
}

void skeleton_work_constraint_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_constraint->keying, .src = args->own_constraint->changed,
               .bytes = sizeof(args->own_constraint->keying));
}

void skeleton_work_constraint_keyed(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        args->own_constraint->changed[at] &= ~(args->written ? args->own_constraint->keying[at] : 0u);
        args->own_constraint->keying[at] = 0u;
    }
    args->own_constraint->serial += 1ULL;
}

void skeleton_work_constraint_amounts_held(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_constraint_rule.amounts, R2dSkeletonConstraintRuleCfg,
               .read_from = &args->own_constraint->read, .changed = args->bits,
               .amounts_out = args->own_constraint->change[args->own_constraint->read.constraint]);
}

int skeleton_work_constraint_pasted_change(const SkeletonWorkCfg *args)
{
    R2dSkeletonConstraintRead *const read = &args->own_constraint->read;
    const unsigned int bits = EMBED_CALL(
        r2d_skeleton_constraint_rule.pasted, R2dSkeletonConstraintRuleCfg, .rules_read = args->own_constraint->rows,
        .rules = args->own_constraint->row_count, .copied = args->state->copied->values, .read_out = read,
        .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
        .animates = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}));
    skeleton_work_constraint_amounts_held(
        &(SkeletonWorkCfg){.state = args->state, .own_constraint = args->own_constraint, .bits = bits});
    args->own_constraint->changed[read->constraint] |= bits;
    args->own_constraint->keying[read->constraint] |= (args->state->editor->auto_key != 0) ? bits : 0u;
    return bits != 0u;
}

void skeleton_work_constraint_picks_alone(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_constraint_picks.alone, R2dSkeletonConstraintPicksCfg,
               .place = args->state->editor->constraint_picked, .name = args->state->editor->constraint_name,
               .picks_out = args->own_constraint_picks);
}

int skeleton_work_deform_room_taken(const SkeletonWorkCfg *args)
{
    if (args->count <= args->own_deform->room)
    {
        return 1;
    }
    float *const cell =
        g_platform_guard->persistent_buf_alloc(2u * (size_t)args->count * sizeof(float), g_skeleton_owner);
    if (cell == NULL)
    {
        return 0;
    }
    if (args->own_deform->cell != NULL)
    {
        g_platform_guard->buf_release(args->own_deform->cell, g_skeleton_owner);
    }
    // a larger args->count comes with another text, and the changes of the old one go
    skeleton_work_deform_cleared(&(SkeletonWorkCfg){.state = args->state, .own_deform = args->own_deform});
    args->own_deform->cell = cell;
    args->own_deform->room = args->count;
    return 1;
}

void skeleton_work_deform_pressed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_deform->pressed, .src = args->own_deform->changed,
               .bytes = sizeof(args->own_deform->pressed));
    if (skeleton_read_deform_held(&(SkeletonReadCfg){.state = args->state}))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_deform->cell + args->own_deform->room,
                   .src = args->own_deform->cell, .bytes = (size_t)args->own_deform->room * sizeof(float));
    }
}

void skeleton_work_deform_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_deform->changed, .val = 0,
               .bytes = sizeof(args->own_deform->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_deform->keying, .val = 0,
               .bytes = sizeof(args->own_deform->keying));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_deform->pressed, .val = 0,
               .bytes = sizeof(args->own_deform->pressed));
}

void skeleton_work_deform_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_deform->keying, .src = args->own_deform->changed,
               .bytes = sizeof(args->own_deform->keying));
}

void skeleton_work_deform_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->own_deform->changed,
               .keying = args->own_deform->keying, .words = R2D_SKELETON_DEFORM_WORDS, .written = args->written);
}

void skeleton_work_deform_marked(const SkeletonWorkCfg *args)
{
    const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
    args->own_deform->marked = animate ? (args->set_read->slot + 1u) : 0u;
    if (animate)
    {
        EMBED_CALL(reddo2d_edit_vertices.deformed, Reddo2dEditCfg, .skeleton_read = args->skeleton,
                   .vertices_read = args->set_read, .picks_out = args->own_deform->marks);
    }
}

void skeleton_work_drawn_rows(const SkeletonWorkCfg *args)
{
    args->own_drawn->row = skeleton_read_tree_row_kept(
        &(SkeletonReadCfg){.state = args->state,
                           .row = skeleton_read_tree_row_placed(&(SkeletonReadCfg){
                               .state = args->state, .kind = REDDO2D_TREE_GROUP, .place = REDDO2D_TREE_DRAW_ORDER})});
}

void skeleton_work_drawn_keys(const SkeletonWorkCfg *args)
{
    args->own_drawn->move_count = EMBED_CALL(
        r2d_skeleton_slot_order.keys, R2dSkeletonSlotOrderCfg, .skeleton_read = args->skeleton,
        .animation = args->animation, .moves_out = args->own_drawn->moves, .room = R2D_SKELETON_EDITOR_SHEET_KEYS);
}

const unsigned int *skeleton_work_drawn_order(const SkeletonWorkCfg *args)
{
    SkeletonDrawn *const drawn = args->own_drawn;
    for (unsigned int at = 0u; at < args->slots; at += 1u)
    {
        drawn->laid[at] = at;
    }
    // with a new count of args->slots, the order on show is that of an older text
    if (drawn->slots == args->slots)
    {
        skeleton_read_drawn_order_shown(&(SkeletonReadCfg){.state = args->state, .order = drawn->laid});
    }
    return drawn->laid;
}

void skeleton_work_drawn_cleared(const SkeletonWorkCfg *args)
{
    args->own_drawn->changed = 0;
    args->own_drawn->keying = 0;
}

void skeleton_work_drawn_keying(const SkeletonWorkCfg *args)
{
    args->own_drawn->keying = args->own_drawn->changed;
}

void skeleton_work_drawn_keyed(const SkeletonWorkCfg *args)
{
    args->own_drawn->changed = args->own_drawn->changed && !(args->written && args->own_drawn->keying);
    args->own_drawn->keying = 0;
}

R2dSkeletonEventChange *skeleton_work_event_change_found(const SkeletonWorkCfg *args)
{
    R2dSkeletonEventChange *found = NULL;
    for (unsigned int at = 0u; at < args->own_event->change_count; at += 1u)
    {
        found = (args->own_event->changes[at].event == args->event) ? &args->own_event->changes[at] : found;
    }
    return found;
}

void skeleton_work_event_cleared(const SkeletonWorkCfg *args)
{
    args->own_event->change_count = 0u;
    args->own_event->serial += 1ULL;
}

void skeleton_work_event_keying(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->own_event->change_count; at += 1u)
    {
        args->own_event->changes[at].keying = 1u;
    }
}

void skeleton_work_event_keyed(const SkeletonWorkCfg *args)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < args->own_event->change_count; at += 1u)
    {
        const int stays = !args->written || (args->own_event->changes[at].keying == 0u);
        args->own_event->changes[at].keying = 0u;
        if (stays && (kept != at))
        {
            args->own_event->changes[kept] = args->own_event->changes[at];
        }
        kept += (unsigned int)stays;
    }
    args->own_event->change_count = kept;
    args->own_event->serial += 1ULL;
}

void skeleton_work_event_passed(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    for (unsigned int at = 0u; at < editor->rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &editor->tree[at];
        const unsigned int event = editor->tree_places[at];
        if ((row->kind != REDDO2D_TREE_EVENT) || (row->viewport == R2D_SKELETON_TREE_DOT_OFF) ||
            !EMBED_CALL(r2d_skeleton_timeline_key.held, R2dSkeletonTimelineKeyCfg, .keys_read = args->own_event->keys,
                        .count = args->own_event->key_count, .target = event,
                        .frame = editor->at * REDDO2D_DOPESHEET_PARTS, .parts = REDDO2D_DOPESHEET_PARTS))
        {
            continue;
        }
        (void)EMBED_CALL(r2d_skeleton_audio.played, R2dSkeletonAudioCfg, .event = event,
                         .place = editor->at * REDDO2D_DOPESHEET_PARTS, .parts = REDDO2D_DOPESHEET_PARTS);
        unsigned int named = 0u;
        for (unsigned int key = 0u; key < args->own_event->key_count; key += 1u)
        {
            named |= (args->own_event->keys[key].target == event) ? args->own_event->keys[key].value : 0u;
        }
        // the name takes its own place again, or the place of the name that ends first
        unsigned int place = 0u;
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            place = (args->own_event->ends[each] < args->own_event->ends[place]) ? each : place;
        }
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->own_event->names[each],
                                        .other = row->name, .cap = REDDO2D_CHAIN_BYTES);
            place = same ? each : place;
        }
        if (named != 0u)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_event->names[place], .src = row->name,
                       .cap = REDDO2D_CHAIN_BYTES);
            args->own_event->ends[place] = args->now_ms + EVENT_NAMED_MS;
        }
    }
}

int skeleton_work_event_faded(const SkeletonWorkCfg *args)
{
    int faded = 0;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const int ends = (args->own_event->ends[at] != 0ULL) && (args->now_ms >= args->own_event->ends[at]);
        args->own_event->names[at][0] = ends ? '\0' : args->own_event->names[at][0];
        args->own_event->ends[at] = ends ? 0ULL : args->own_event->ends[at];
        faded |= ends;
    }
    return faded;
}

void skeleton_work_inherit_keys(const SkeletonWorkCfg *args)
{
    args->own_inherit->key_count =
        EMBED_CALL(r2d_skeleton_timeline_key.read, R2dSkeletonTimelineKeyCfg, .skeleton_read = args->skeleton,
                   .animation = args->animation, .timeline = REDDO2D_TIMELINE_INHERIT, .keys = args->own_inherit->keys,
                   .count = R2D_SKELETON_EDITOR_SHEET_KEYS, .owner = g_skeleton_owner);
}

void skeleton_work_inherit_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_inherit->changed, .val = 0,
               .bytes = sizeof(args->own_inherit->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_inherit->keying, .val = 0,
               .bytes = sizeof(args->own_inherit->keying));
}

void skeleton_work_inherit_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_inherit->keying, .src = args->own_inherit->changed,
               .bytes = sizeof(args->own_inherit->keying));
}

void skeleton_work_inherit_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->own_inherit->changed,
               .keying = args->own_inherit->keying, .words = REDDO2D_POSE_BONE_WORDS, .written = args->written);
}

unsigned long long skeleton_work_slot_line(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned long long line = 0ULL;
    for (unsigned int row = 0u; (line == 0ULL) && (row < editor->rows); row += 1u)
    {
        const int own = (editor->tree[row].kind == REDDO2D_TREE_ATTACHMENT) &&
                        (skeleton_work_attachment_slot(&(SkeletonWorkCfg){
                             .state = args->state, .attachment = editor->tree_places[row]}) == args->slot);
        line = own ? editor->tree[row].line : 0ULL;
    }
    return line;
}

void skeleton_work_separate_read(const SkeletonWorkCfg *args)
{
    const R2dSkeletonSeparate before = (*args->own_separate);
    EMBED_CALL(r2d_skeleton_separate.followed, R2dSkeletonSeparateCfg, .skeleton_read = args->skeleton,
               .animation = args->animation, .before_read = &before, .after_out = args->own_separate);
}

void skeleton_work_sequence_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_sequence->changed, .val = 0,
               .bytes = sizeof(args->own_sequence->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_sequence->keying, .val = 0,
               .bytes = sizeof(args->own_sequence->keying));
    args->own_sequence->serial += 1ULL;
}

void skeleton_work_sequence_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_sequence->keying, .src = args->own_sequence->changed,
               .bytes = sizeof(args->own_sequence->keying));
}

void skeleton_work_sequence_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->own_sequence->changed,
               .keying = args->own_sequence->keying, .words = R2D_SKELETON_DEFORM_WORDS, .written = args->written);
    args->own_sequence->serial += 1ULL;
}

void skeleton_work_slot_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_slot->changed, .val = 0,
               .bytes = sizeof(args->own_slot->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_slot->keying, .val = 0, .bytes = sizeof(args->own_slot->keying));
    args->own_slot->serial += 1ULL;
}

void skeleton_work_slot_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_slot->keying, .src = args->own_slot->changed,
               .bytes = sizeof(args->own_slot->keying));
}

void skeleton_work_slot_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_slot_color.keyed, R2dSkeletonSlotColorCfg, .changed = args->own_slot->changed,
               .keying = args->own_slot->keying, .written = args->written);
    args->own_slot->serial += 1ULL;
}

void skeleton_work_slot_change_put(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_slot_color.put, R2dSkeletonSlotColorCfg, .change = args->own_slot->change[args->slot],
               .parts = args->parts, .color = args->color, .dark = args->dark_u32);
    args->own_slot->changed[args->slot] |= args->parts;
    args->own_slot->keying[args->slot] |= args->keys ? args->parts : 0u;
}

void skeleton_work_tint_released(const SkeletonWorkCfg *args)
{
    args->own_tint->picker.held = REDDO2D_NONE;
}

void skeleton_work_visible_setup(const SkeletonWorkCfg *args)
{
    SkeletonVisible *const visible = args->own_visible;
    for (unsigned int at = 0u; at < args->skeleton->count.attachments; at += 1u)
    {
        visible->slot_of[at] = args->skeleton->attachments[at].slot;
    }
    visible->slots = args->skeleton->count.slots;
    for (unsigned int slot = 0u; slot < args->skeleton->count.slots; slot += 1u)
    {
        visible->setup[slot] =
            skeleton_read_visible_found(&(SkeletonReadCfg){.state = args->state,
                                                           .skeleton = args->skeleton,
                                                           .slot = slot,
                                                           .name = args->skeleton->slots[slot].attachment});
    }
}

void skeleton_work_visible_keys(const SkeletonWorkCfg *args)
{
    SkeletonVisible *const visible = args->own_visible;
    visible->key_count =
        EMBED_CALL(r2d_skeleton_timeline_key.read, R2dSkeletonTimelineKeyCfg, .skeleton_read = args->skeleton,
                   .animation = args->animation, .timeline = REDDO2D_TIMELINE_ATTACHMENT, .keys = visible->keys,
                   .count = R2D_SKELETON_EDITOR_SHEET_KEYS, .owner = g_skeleton_owner);
    const Reddo2dKey *const keys = &args->skeleton->keys[args->skeleton->animations[args->animation].first_key];
    for (unsigned int at = 0u; at < visible->key_count; at += 1u)
    {
        R2dSkeletonTimelineKey *const key = &visible->keys[at];
        key->value = skeleton_read_visible_found(&(SkeletonReadCfg){
            .state = args->state, .skeleton = args->skeleton, .slot = key->target, .name = keys[key->place].name});
    }
}

void skeleton_work_visible_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_visible->changed, .val = 0,
               .bytes = sizeof(args->own_visible->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_visible->keying, .val = 0,
               .bytes = sizeof(args->own_visible->keying));
}

void skeleton_work_visible_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_visible->keying, .src = args->own_visible->changed,
               .bytes = sizeof(args->own_visible->keying));
}

void skeleton_work_visible_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->own_visible->changed,
               .keying = args->own_visible->keying, .words = VISIBLE_WORDS, .written = args->written);
}
