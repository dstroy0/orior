// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_slot.c: the changes of the slots, the constraints and the events
#include "skeleton_work.h"

void skeleton_work_constraint_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->constraint->changed, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->constraint->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->constraint->keying, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->constraint->keying));
    args->owns->constraint->serial += 1ULL;
}

void skeleton_work_constraint_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->constraint->keying, .src = args->owns->constraint->changed,
               .bytes = EMBED_SIZEOF(args->owns->constraint->keying));
}

void skeleton_work_constraint_keyed(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        args->owns->constraint->changed[at] &= ~(args->written ? args->owns->constraint->keying[at] : 0u);
        args->owns->constraint->keying[at] = 0u;
    }
    args->owns->constraint->serial += 1ULL;
}

void skeleton_work_constraint_amounts_held(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_constraint_rule.amounts, R2dSkeletonConstraintRuleCfg,
               .read_from = &args->owns->constraint->read, .changed = args->bits,
               .amounts_out = args->owns->constraint->change[args->owns->constraint->read.constraint]);
}

int skeleton_work_constraint_pasted_change(const SkeletonWorkCfg *args)
{
    R2dSkeletonConstraintRead *const read = &args->owns->constraint->read;
    const unsigned int bits = EMBED_CALL(
        r2d_skeleton_constraint_rule.pasted, R2dSkeletonConstraintRuleCfg, .rules_read = args->owns->constraint->rows,
        .rules = args->owns->constraint->row_count, .copied = args->state->copied->values, .read_out = read,
        .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
        .animates = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}));
    skeleton_work_constraint_amounts_held(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .bits = bits});
    args->owns->constraint->changed[read->constraint] |= bits;
    args->owns->constraint->keying[read->constraint] |= (args->state->tools->auto_key != 0) ? bits : 0u;
    return bits != 0u;
}

void skeleton_work_constraint_picks_alone(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_constraint_picks.alone, R2dSkeletonConstraintPicksCfg,
               .place = args->state->picked->constraint_picked, .name = args->state->picked->constraint_name,
               .picks_out = args->owns->constraint_picks);
}

int skeleton_work_deform_room_taken(const SkeletonWorkCfg *args)
{
    if (args->count <= args->owns->deform->room)
    {
        return 1;
    }
    // a larger count comes with another text, and the changes of the old one go
    skeleton_work_deform_cleared(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    // the numbers of the attachments are far below the range of an unsigned int
    const unsigned int room = args->count + (args->count / 2u);
    args->owns->deform->cell =
        skeleton_work_cell_grown(args->owns->deform->cell, 2u * (embed_word)room * EMBED_SIZEOF(float));
    args->owns->deform->room = (args->owns->deform->cell != EMBED_NULL) ? room : 0u;
    return args->owns->deform->cell != EMBED_NULL;
}

void skeleton_work_deform_pressed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->deform->pressed, .src = args->owns->deform->changed,
               .bytes = EMBED_SIZEOF(args->owns->deform->pressed));
    if (skeleton_read_deform_held(&(SkeletonReadCfg){.state = args->state}))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->deform->cell + args->owns->deform->room,
                   .src = args->owns->deform->cell,
                   .bytes = (embed_word)args->owns->deform->room * EMBED_SIZEOF(float));
    }
}

void skeleton_work_deform_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->deform->changed, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->deform->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->deform->keying, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->deform->keying));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->deform->pressed, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->deform->pressed));
}

void skeleton_work_deform_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->deform->keying, .src = args->owns->deform->changed,
               .bytes = EMBED_SIZEOF(args->owns->deform->keying));
}

void skeleton_work_deform_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->owns->deform->changed,
               .keying = args->owns->deform->keying, .words = R2D_SKELETON_DEFORM_WORDS, .written = args->written);
}

void skeleton_work_deform_marked(const SkeletonWorkCfg *args)
{
    const int animate = args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
    args->owns->deform->marked = animate ? (args->set_read->slot + 1u) : 0u;
    if (animate)
    {
        EMBED_CALL(reddo2d_edit_vertices.deformed, Reddo2dEditCfg, .skeleton_read = args->skeleton,
                   .vertices_read = args->set_read, .picks_out = args->owns->deform->marks);
    }
}

void skeleton_work_drawn_rows(const SkeletonWorkCfg *args)
{
    args->owns->drawn->row = skeleton_read_tree_row_kept(
        &(SkeletonReadCfg){.state = args->state,
                           .row = skeleton_read_tree_row_placed(&(SkeletonReadCfg){
                               .state = args->state, .kind = REDDO2D_TREE_GROUP, .place = REDDO2D_TREE_DRAW_ORDER})});
}

void skeleton_work_drawn_keys(const SkeletonWorkCfg *args)
{
    args->owns->drawn->move_count = EMBED_CALL(
        r2d_skeleton_slot_order.keys, R2dSkeletonSlotOrderCfg, .skeleton_read = args->skeleton,
        .animation = args->animation, .moves_out = args->owns->drawn->moves, .room = R2D_SKELETON_EDITOR_SHEET_KEYS);
}

const unsigned int *skeleton_work_drawn_order(const SkeletonWorkCfg *args)
{
    SkeletonDrawn *const drawn = args->owns->drawn;
    for (unsigned int at = 0u; at < args->slots; at += 1u)
    {
        drawn->laid[at] = at;
    }
    // with a new count of slots, the order on show is that of an older text
    if (drawn->slots == args->slots)
    {
        skeleton_read_drawn_order_shown(&(SkeletonReadCfg){.state = args->state, .order = drawn->laid});
    }
    return drawn->laid;
}

void skeleton_work_drawn_cleared(const SkeletonWorkCfg *args)
{
    args->owns->drawn->changed = 0;
    args->owns->drawn->keying = 0u;
}

void skeleton_work_drawn_keying(const SkeletonWorkCfg *args)
{
    args->owns->drawn->keying = args->owns->drawn->changed ? R2D_SKELETON_SLOT_ORDER_NEEDED : 0u;
}

void skeleton_work_drawn_keyed(const SkeletonWorkCfg *args)
{
    SkeletonDrawn *const drawn = args->owns->drawn;
    // a key of one folder holds the change of its slots, and a change of the others waits
    const int left = (drawn->keying == R2D_SKELETON_SLOT_ORDER_FOLDER) && drawn->left;
    drawn->changed = (args->written && (drawn->keying != 0u)) ? left : drawn->changed;
    drawn->keying = 0u;
}

R2dSkeletonEventChange *skeleton_work_event_change_found(const SkeletonWorkCfg *args)
{
    R2dSkeletonEventChange *found = EMBED_NULL;
    for (unsigned int at = 0u; at < args->owns->event->change_count; at += 1u)
    {
        found = (args->owns->event->changes[at].event == args->event) ? &args->owns->event->changes[at] : found;
    }
    return found;
}

void skeleton_work_event_cleared(const SkeletonWorkCfg *args)
{
    args->owns->event->change_count = 0u;
    args->owns->event->serial += 1ULL;
}

void skeleton_work_event_keying(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->owns->event->change_count; at += 1u)
    {
        args->owns->event->changes[at].keying = 1u;
    }
}

void skeleton_work_event_keyed(const SkeletonWorkCfg *args)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < args->owns->event->change_count; at += 1u)
    {
        const int stays = !args->written || (args->owns->event->changes[at].keying == 0u);
        args->owns->event->changes[at].keying = 0u;
        if (stays && (kept != at))
        {
            args->owns->event->changes[kept] = args->owns->event->changes[at];
        }
        kept += (unsigned int)stays;
    }
    args->owns->event->change_count = kept;
    args->owns->event->serial += 1ULL;
}

void skeleton_work_event_passed(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->state->tree->rows; at += 1u)
    {
        const R2dSkeletonTreeRow *const row = &args->state->tree->tree[at];
        const unsigned int event = args->state->tree->tree_places[at];
        if ((row->kind != REDDO2D_TREE_EVENT) || (row->viewport == R2D_SKELETON_TREE_DOT_OFF) ||
            !EMBED_CALL(r2d_skeleton_timeline_key.held, R2dSkeletonTimelineKeyCfg, .keys_read = args->owns->event->keys,
                        .count = args->owns->event->key_count, .target = event,
                        .frame = args->state->play->at * REDDO2D_DOPESHEET_PARTS, .parts = REDDO2D_DOPESHEET_PARTS))
        {
            continue;
        }
        (void)EMBED_CALL(r2d_skeleton_audio.played, R2dSkeletonAudioCfg, .event = event,
                         .place = args->state->play->at * REDDO2D_DOPESHEET_PARTS, .parts = REDDO2D_DOPESHEET_PARTS);
        unsigned int named = 0u;
        for (unsigned int key = 0u; key < args->owns->event->key_count; key += 1u)
        {
            named |= (args->owns->event->keys[key].target == event) ? args->owns->event->keys[key].value : 0u;
        }
        // the name takes its own place again, or the place of the name that ends first
        unsigned int place = 0u;
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            place = (args->owns->event->ends[each] < args->owns->event->ends[place]) ? each : place;
        }
        for (unsigned int each = 0u; each < R2D_SKELETON_EVENT_NAMES; each += 1u)
        {
            const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->owns->event->names[each],
                                        .other = row->name, .cap = REDDO2D_CHAIN_BYTES);
            place = same ? each : place;
        }
        if (named != 0u)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->event->names[place], .src = row->name,
                       .cap = REDDO2D_CHAIN_BYTES);
            args->owns->event->ends[place] = args->now_ms + EVENT_NAMED_MS;
        }
    }
}

int skeleton_work_event_faded(const SkeletonWorkCfg *args)
{
    int faded = 0;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const int ends = (args->owns->event->ends[at] != 0ULL) && (args->now_ms >= args->owns->event->ends[at]);
        args->owns->event->names[at][0] = ends ? '\0' : args->owns->event->names[at][0];
        args->owns->event->ends[at] = ends ? 0ULL : args->owns->event->ends[at];
        faded |= ends;
    }
    return faded;
}

void skeleton_work_inherit_keys(const SkeletonWorkCfg *args)
{
    args->owns->inherit->key_count = EMBED_CALL(r2d_skeleton_timeline_key.read, R2dSkeletonTimelineKeyCfg,
                                                .skeleton_read = args->skeleton, .animation = args->animation,
                                                .timeline = REDDO2D_TIMELINE_INHERIT, .keys = args->owns->inherit->keys,
                                                .count = R2D_SKELETON_EDITOR_SHEET_KEYS, .owner = g_skeleton_owner);
}

void skeleton_work_inherit_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->inherit->changed, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->inherit->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->inherit->keying, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->inherit->keying));
}

void skeleton_work_inherit_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->inherit->keying, .src = args->owns->inherit->changed,
               .bytes = EMBED_SIZEOF(args->owns->inherit->keying));
}

void skeleton_work_inherit_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->owns->inherit->changed,
               .keying = args->owns->inherit->keying, .words = REDDO2D_POSE_BONE_WORDS, .written = args->written);
}

unsigned long long skeleton_work_slot_line(const SkeletonWorkCfg *args)
{
    unsigned long long line = 0ULL;
    for (unsigned int row = 0u; (line == 0ULL) && (row < args->state->tree->rows); row += 1u)
    {
        const int own = (args->state->tree->tree[row].kind == REDDO2D_TREE_ATTACHMENT) &&
                        (skeleton_work_attachment_slot(&(SkeletonWorkCfg){
                             .state = args->state, .attachment = args->state->tree->tree_places[row]}) == args->slot);
        line = own ? args->state->tree->tree[row].line : 0ULL;
    }
    return line;
}

void skeleton_work_separate_read(const SkeletonWorkCfg *args)
{
    const R2dSkeletonSeparate before = (*args->owns->separate);
    EMBED_CALL(r2d_skeleton_separate.followed, R2dSkeletonSeparateCfg, .skeleton_read = args->skeleton,
               .animation = args->animation, .before_read = &before, .after_out = args->owns->separate);
}

void skeleton_work_sequence_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->sequence->changed, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->sequence->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->sequence->keying, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->sequence->keying));
    args->owns->sequence->serial += 1ULL;
}

void skeleton_work_sequence_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->sequence->keying, .src = args->owns->sequence->changed,
               .bytes = EMBED_SIZEOF(args->owns->sequence->keying));
}

void skeleton_work_sequence_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->owns->sequence->changed,
               .keying = args->owns->sequence->keying, .words = R2D_SKELETON_DEFORM_WORDS, .written = args->written);
    args->owns->sequence->serial += 1ULL;
}

void skeleton_work_slot_cleared(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->slot->changed, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->slot->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->slot->keying, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->slot->keying));
    args->owns->slot->serial += 1ULL;
}

void skeleton_work_slot_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->slot->keying, .src = args->owns->slot->changed,
               .bytes = EMBED_SIZEOF(args->owns->slot->keying));
}

void skeleton_work_slot_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_slot_color.keyed, R2dSkeletonSlotColorCfg, .changed = args->owns->slot->changed,
               .keying = args->owns->slot->keying, .written = args->written);
    args->owns->slot->serial += 1ULL;
}

void skeleton_work_slot_change_put(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_slot_color.put, R2dSkeletonSlotColorCfg, .change = args->owns->slot->change[args->slot],
               .parts = args->parts, .color = args->color, .dark = args->dark_u32);
    args->owns->slot->changed[args->slot] |= args->parts;
    args->owns->slot->keying[args->slot] |= args->keys ? args->parts : 0u;
}

void skeleton_work_tint_released(const SkeletonWorkCfg *args)
{
    args->owns->tint->picker.held = REDDO2D_NONE;
}

void skeleton_work_visible_setup(const SkeletonWorkCfg *args)
{
    SkeletonVisible *const visible = args->owns->visible;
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
    SkeletonVisible *const visible = args->owns->visible;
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->visible->changed, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->visible->changed));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->visible->keying, .val = 0,
               .bytes = EMBED_SIZEOF(args->owns->visible->keying));
}

void skeleton_work_visible_keying(const SkeletonWorkCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->visible->keying, .src = args->owns->visible->changed,
               .bytes = EMBED_SIZEOF(args->owns->visible->keying));
}

void skeleton_work_visible_keyed(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = args->owns->visible->changed,
               .keying = args->owns->visible->keying, .words = VISIBLE_WORDS, .written = args->written);
}
