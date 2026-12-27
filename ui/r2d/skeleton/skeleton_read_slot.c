// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read_slot.c: what the slots, the constraints and the events show
#include "skeleton_read.h"

int skeleton_read_slot_parents(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && !args->state->picked->skin_adding &&
           (args->state->picked->slot_picked != REDDO2D_NONE);
}

int skeleton_read_slot_parenting(const SkeletonReadCfg *args)
{
    return args->state->picked->parenting && skeleton_read_slot_parents(args);
}

int skeleton_read_constraint_held(const SkeletonReadCfg *args)
{
    unsigned int any = 0u;
    for (unsigned int at = 0u; at < REDDO2D_CONSTRAINTS; at += 1u)
    {
        any |= args->state->constraint->changed[at];
    }
    return any != 0u;
}

void skeleton_read_constraint_posed(const SkeletonReadCfg *args)
{
    EMBED_CALL(r2d_skeleton_constraint_rule.posed, R2dSkeletonConstraintRuleCfg, .pose_out = args->pose_out,
               .changed_read = args->state->constraint->changed, .change = args->state->constraint->change);
}

int skeleton_read_constraint_put(const SkeletonReadCfg *args)
{
    R2dSkeletonKeyPutCfg own = *args->put;
    own.keying = args->state->constraint->keying;
    own.values_read = args->state->constraint->change;
    return r2d_skeleton_key_put.constraints(&own);
}

int skeleton_read_constraint_locked(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_constraint_rule.locked, R2dSkeletonConstraintRuleCfg, .rule = args->rule,
                      .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
                      .animates = skeleton_read_inherit_animates(args));
}

unsigned int skeleton_read_constraint_state(const SkeletonReadCfg *args)
{
    const R2dSkeletonConstraintRead *const read = &args->state->constraint->read;
    const int found = read->constraint < REDDO2D_CONSTRAINTS;
    return EMBED_CALL(r2d_skeleton_constraint_rule.state, R2dSkeletonConstraintRuleCfg, .rule = args->rule,
                      .read_from = read, .changed = found ? args->state->constraint->changed[read->constraint] : 0u,
                      .animates = skeleton_read_inherit_animates(args));
}

int skeleton_read_constraint_path(const SkeletonReadCfg *args)
{
    const unsigned int mode = skeleton_read_choosing(args);
    const int news = (mode == R2D_SKELETON_CHOOSE_NEW) && (skeleton_read_choose_kind(args) == REDDO2D_CONSTRAINT_PATH);
    const int own = (mode == R2D_SKELETON_CHOOSE_TARGET) && args->state->constraint->read.found &&
                    (args->state->constraint->read.kind == REDDO2D_CONSTRAINT_PATH);
    return news || own;
}

unsigned long long skeleton_read_constraint_picks(const SkeletonReadCfg *args)
{
    return args->state->constraint_picks->picks;
}

void skeleton_read_deform_posed(const SkeletonReadCfg *args)
{
    EMBED_CALL(r2d_skeleton_deform.given, R2dSkeletonDeformCfg, .pose = args->pose_out,
               .bits_read = args->state->deform->changed, .numbers = args->state->deform->cell,
               .room = args->state->deform->room);
}

void skeleton_read_deform_press_posed(const SkeletonReadCfg *args)
{
    // a cell that a move took after the press holds no press, and then each bit is 0
    EMBED_CALL(r2d_skeleton_deform.given, R2dSkeletonDeformCfg, .pose = args->pose_out,
               .bits_read = args->state->deform->pressed,
               .numbers = (args->state->deform->cell != EMBED_NULL)
                              ? (args->state->deform->cell + args->state->deform->room)
                              : EMBED_NULL,
               .room = args->state->deform->room, .alone = 1);
}

int skeleton_read_deform_held(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = args->state->deform->changed,
                      .words = R2D_SKELETON_DEFORM_WORDS);
}

int skeleton_read_deform_put(const SkeletonReadCfg *args)
{
    R2dSkeletonKeyPutCfg own = *args->put;
    own.bits_read = args->state->deform->keying;
    own.deforms = args->state->deform->cell;
    return r2d_skeleton_key_put.deforms(&own);
}

const unsigned long long *skeleton_read_deform_marks(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int shows = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && !args->state->play->playing &&
                      (args->state->shape->shape != 0u) && (args->state->deform->marked == args->state->shape->shape);
    return shows ? args->state->deform->marks : EMBED_NULL;
}

unsigned int skeleton_read_drawn_key_frame(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_slot_order.last, R2dSkeletonSlotOrderCfg, .moves_read = args->state->drawn->moves,
                      .count = skeleton_read_inherit_animates(args) ? args->state->drawn->move_count : 0u,
                      .place = skeleton_read_place(args));
}

void skeleton_read_drawn_order_shown(const SkeletonReadCfg *args)
{
    const SkeletonDrawn *const drawn = args->state->drawn;
    if (drawn->changed && draw_order_whole(drawn->change, drawn->slots))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->order, .src = drawn->change,
                   .bytes = EMBED_SIZEOF(drawn->change));
        return;
    }
    skeleton_read_drawn_order_keyed(args);
}

void skeleton_read_drawn_order_keyed(const SkeletonReadCfg *args)
{
    const SkeletonDrawn *const drawn = args->state->drawn;
    EMBED_CALL(r2d_skeleton_slot_order.shown, R2dSkeletonSlotOrderCfg, .moves_read = drawn->moves,
               .count = skeleton_read_inherit_animates(args) ? drawn->move_count : 0u,
               .place = skeleton_read_place(args), .slots = drawn->slots, .order_out = args->order);
}

void skeleton_read_drawn_folder_slots(const SkeletonReadCfg *args)
{
    const SkeletonTree *const tree = args->state->tree;
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder_path(&(SkeletonReadCfg){.state = args->state, .row = args->row, .path_out = path});
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->bits_out, .val = 0,
               .bytes = R2D_SKELETON_SLOT_ORDER_WORDS * EMBED_SIZEOF(args->bits_out[0]));
    const unsigned int end = skeleton_read_drawn_rows_end(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int row = args->state->drawn->row; row < end; row += 1u)
    {
        const unsigned int slot = tree->tree_places[row];
        const int inside = (tree->tree[row].kind == REDDO2D_TREE_DRAWN) && (slot < args->state->drawn->slots) &&
                           EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = tree->tree[row].name, .other = path,
                                      .cap = REDDO2D_CHAIN_BYTES);
        if (inside)
        {
            args->bits_out[slot / 64u] |= 1ULL << (slot % 64u);
        }
    }
}

R2dSkeletonDrawnRowCfg skeleton_read_drawn_rows_read(const SkeletonReadCfg *args)
{
    return (R2dSkeletonDrawnRowCfg){
        .rows_read = args->state->tree->tree, .count = args->state->tree->rows, .first = args->state->drawn->row};
}

unsigned int skeleton_read_drawn_rows_end(const SkeletonReadCfg *args)
{
    const R2dSkeletonDrawnRowCfg read = skeleton_read_drawn_rows_read(args);
    return r2d_skeleton_drawn_row.end(&read);
}

unsigned int skeleton_read_drawn_row_at(const SkeletonReadCfg *args)
{
    R2dSkeletonDrawnRowCfg read = skeleton_read_drawn_rows_read(args);
    read.place = args->place;
    return r2d_skeleton_drawn_row.at(&read);
}

R2dSkeletonDrawnRun skeleton_read_drawn_run_read(const SkeletonReadCfg *args)
{
    R2dSkeletonDrawnRowCfg read = skeleton_read_drawn_rows_read(args);
    read.row = args->row;
    return r2d_skeleton_drawn_row.run(&read);
}

int skeleton_read_drawn_held(const SkeletonReadCfg *args)
{
    return args->state->drawn->changed;
}

void skeleton_read_drawn_posed(const SkeletonReadCfg *args)
{
    if (args->state->drawn->changed &&
        draw_order_whole(args->state->drawn->change, args->pose_out->skeleton->count.slots))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->pose_out->order, .src = args->state->drawn->change,
                   .bytes = EMBED_SIZEOF(args->pose_out->order));
    }
}

int skeleton_read_drawn_put(const SkeletonReadCfg *args)
{
    const SkeletonDrawn *const drawn = args->state->drawn;
    if (drawn->keying == 0u)
    {
        return 1;
    }
    unsigned int folders[REDDO2D_SLOTS];
    unsigned int slots[REDDO2D_SLOTS];
    unsigned int count = 0u;
    R2dSkeletonSlotOrderCfg read = {.moves_read = drawn->moves,
                                    .count = skeleton_read_inherit_animates(args) ? drawn->move_count : 0u,
                                    .place = skeleton_read_place(args),
                                    .slots = drawn->slots,
                                    .order_read = drawn->change,
                                    .bits_read = drawn->folder,
                                    .keying = drawn->keying,
                                    .slots_out = slots,
                                    .folders_out = folders,
                                    .folders_count_out = &count};
    const int whole = r2d_skeleton_slot_order.needed(&read);
    R2dSkeletonKeyPutCfg own = *args->put;
    own.places_read = whole ? drawn->change : EMBED_NULL;
    int kept = r2d_skeleton_key_put.order(&own);
    own.places_read = slots;
    // the folder of a press goes first, with the number 0
    const int pressed = drawn->keying == R2D_SKELETON_SLOT_ORDER_FOLDER;
    for (unsigned int at = pressed ? 0u : 1u; kept && (at <= count); at += 1u)
    {
        read.folder = (at == 0u) ? 0u : folders[at - 1u];
        own.count = r2d_skeleton_slot_order.folder(&read);
        kept = r2d_skeleton_key_put.folder(&own);
    }
    return kept;
}

int skeleton_read_drawn_foldered(const SkeletonReadCfg *args)
{
    return (args->row < args->state->tree->rows) && (args->state->tree->tree[args->row].kind == REDDO2D_TREE_FOLDER) &&
           (args->state->tree->tree[args->row].records == REDDO2D_TREE_DRAWN);
}

unsigned int skeleton_read_drawn_slot_picked(const SkeletonReadCfg *args)
{
    if (args->state->picked->slot_picked != REDDO2D_NONE)
    {
        return args->state->picked->slot_picked;
    }
    return SKELETON_READ_FOUND(r2d_skeleton_tree_find.slot, .at = skeleton_read_attachment_held(args)
                                                                      ? args->state->picked->attachment_row
                                                                      : args->state->tree->rows);
}

unsigned int skeleton_read_drawn_folder_picked(const SkeletonReadCfg *args)
{
    const unsigned int row = args->state->picked->folder_row;
    if (skeleton_read_drawn_foldered(&(SkeletonReadCfg){.state = args->state, .row = row}) ||
        (row >= args->state->tree->rows) || (args->state->tree->tree[row].records != REDDO2D_TREE_SLOT))
    {
        return skeleton_read_drawn_foldered(&(SkeletonReadCfg){.state = args->state, .row = row})
                   ? row
                   : args->state->tree->rows;
    }
    return SKELETON_READ_FOUND(r2d_skeleton_tree_find.foldered, .kind = REDDO2D_TREE_DRAWN,
                               .name = args->state->tree->tree[row].name);
}

int skeleton_read_event_held(const SkeletonReadCfg *args)
{
    return args->state->event->change_count != 0u;
}

int skeleton_read_event_put(const SkeletonReadCfg *args)
{
    R2dSkeletonKeyPutCfg own = *args->put;
    own.events = args->state->event->changes;
    own.count = args->state->event->change_count;
    return r2d_skeleton_key_put.events(&own);
}

unsigned int skeleton_read_event_amount(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_event_field.amount, R2dSkeletonEventFieldCfg, .field = args->field);
}

const char *skeleton_read_event_field_text(const SkeletonReadCfg *args)
{
    const unsigned int amount =
        skeleton_read_event_amount(&(SkeletonReadCfg){.state = args->state, .field = args->field});
    const char *const text = (args->field == R2D_SKELETON_EVENT_AUDIO) ? args->state->event->read.audio
                                                                       : args->state->event->read.values.string;
    return (amount < REDDO2D_EVENT_VALUES) ? args->state->event->texts[amount] : text;
}

unsigned long long skeleton_read_event_deadline(const SkeletonReadCfg *args)
{
    unsigned long long soonest = 0ULL;
    for (unsigned int at = 0u; at < R2D_SKELETON_EVENT_NAMES; at += 1u)
    {
        const unsigned long long end = args->state->event->ends[at];
        soonest = ((end != 0ULL) && ((soonest == 0ULL) || (end < soonest))) ? end : soonest;
    }
    return soonest;
}

int skeleton_read_slots_hidden(const SkeletonReadCfg *args)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < HIDE_SLOT_WORDS; word += 1u)
    {
        any |= args->state->hidden->slots[word];
    }
    return (any != 0ULL) ||
           !skeleton_read_option_on(&(SkeletonReadCfg){
               .state = args->state, .kind = R2D_SKELETON_OPTION_IMAGES, .column = R2D_SKELETON_OPTION_SHOW});
}

int skeleton_read_inherit_animates(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u);
}

const R2dSkeletonTimelineKey *skeleton_read_inherit_key(const SkeletonReadCfg *args)
{
    return skeleton_read_inherit_animates(args)
               ? EMBED_CALL(r2d_skeleton_timeline_key.last, R2dSkeletonTimelineKeyCfg,
                            .keys_read = args->state->inherit->keys, .count = args->state->inherit->key_count,
                            .target = args->bone, .frame = skeleton_read_place(args))
               : EMBED_NULL;
}

unsigned int skeleton_read_inherit_shown(const SkeletonReadCfg *args)
{
    const R2dSkeletonTimelineKey *const key =
        skeleton_read_inherit_key(&(SkeletonReadCfg){.state = args->state, .bone = args->bone});
    const unsigned int held = (key != EMBED_NULL) ? key->value : args->setup;
    // a change shows in animate mode alone
    const int changed =
        skeleton_read_inherit_animates(args) &&
        EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->state->inherit->changed,
                   .words = REDDO2D_POSE_BONE_WORDS, .at = args->bone);
    return changed ? args->state->inherit->change[args->bone] : held;
}

unsigned int skeleton_read_inherit_state(const SkeletonReadCfg *args)
{
    if (!skeleton_read_inherit_animates(args) || (args->bone >= REDDO2D_BONES))
    {
        return R2D_SKELETON_EDITOR_KEY_OFF;
    }
    const R2dSkeletonTimelineKey *const key =
        skeleton_read_inherit_key(&(SkeletonReadCfg){.state = args->state, .bone = args->bone});
    const unsigned int keyed = ((key != EMBED_NULL) && (key->frame == skeleton_read_place(args)))
                                   ? R2D_SKELETON_EDITOR_KEY_KEYED
                                   : R2D_SKELETON_EDITOR_KEY_NONE;
    return EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->state->inherit->changed,
                      .words = REDDO2D_POSE_BONE_WORDS, .at = args->bone)
               ? R2D_SKELETON_EDITOR_KEY_CHANGED
               : keyed;
}

int skeleton_read_inherit_held(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = args->state->inherit->changed,
                      .words = REDDO2D_POSE_BONE_WORDS);
}

void skeleton_read_inherit_posed(const SkeletonReadCfg *args)
{
    for (unsigned int bone = 0u; bone < args->pose_out->skeleton->count.bones; bone += 1u)
    {
        Reddo2dPoseValues *const local = &args->pose_out->bones[bone].local;
        local->inherit =
            EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->state->inherit->changed,
                       .words = REDDO2D_POSE_BONE_WORDS, .at = bone)
                ? args->state->inherit->change[bone]
                : local->inherit;
    }
}

int skeleton_read_inherit_put(const SkeletonReadCfg *args)
{
    R2dSkeletonKeyPutCfg own = *args->put;
    own.bits_read = args->state->inherit->keying;
    own.places_read = args->state->inherit->change;
    return r2d_skeleton_key_put.inherits(&own);
}

int skeleton_read_slot_picked(const SkeletonReadCfg *args)
{
    return skeleton_read_picks_held(args) && (args->slot < REDDO2D_SLOTS) &&
           (((args->state->picks->slot_picks[args->slot / 64u] >> (args->slot % 64u)) & 1ULL) != 0ULL);
}

unsigned int skeleton_read_slot_first(const SkeletonReadCfg *args)
{
    if (!skeleton_read_picks_held(args))
    {
        return REDDO2D_NONE;
    }
    return skeleton_read_slot_picked(&(SkeletonReadCfg){.state = args->state, .slot = args->state->picks->slot_first})
               ? args->state->picks->slot_first
               : EMBED_CALL(r2d_skeleton_bits.lowest, R2dSkeletonBitsCfg, .bits_read = args->state->picks->slot_picks,
                            .words = R2D_SKELETON_SLOT_WORDS);
}

unsigned int skeleton_read_separate_tools(const SkeletonReadCfg *args)
{
    return (args->bone < REDDO2D_BONES) ? args->state->separate->tools[args->bone] : 0u;
}

int skeleton_read_separate_faded(const SkeletonReadCfg *args)
{
    return (args->slot < REDDO2D_SLOTS) && (args->state->separate->faded[args->slot] != 0u);
}

const unsigned int *skeleton_read_separate_slots(const SkeletonReadCfg *args)
{
    return args->state->separate->faded;
}

int skeleton_read_sequence_animates(const SkeletonReadCfg *args)
{
    return args->state->editor->mode == R2D_SKELETON_EDITOR_ANIMATE;
}

int skeleton_read_sequence_held(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = args->state->sequence->changed,
                      .words = R2D_SKELETON_DEFORM_WORDS);
}

void skeleton_read_sequence_posed(const SkeletonReadCfg *args)
{
    EMBED_CALL(r2d_skeleton_sequence.posed, R2dSkeletonSequenceCfg, .pose = args->pose_out,
               .changed_read = args->state->sequence->changed, .changes_read = args->state->sequence->change);
}

int skeleton_read_sequence_put(const SkeletonReadCfg *args)
{
    R2dSkeletonKeyPutCfg own = *args->put;
    own.bits_read = args->state->sequence->keying;
    own.sequences = args->state->sequence->change;
    return r2d_skeleton_key_put.sequences(&own);
}

int skeleton_read_sequence_locked(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_sequence.locked, R2dSkeletonSequenceCfg, .row = args->row,
                      .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
                      .keys = skeleton_read_inherit_animates(args));
}

void skeleton_read_sequence_shown(const SkeletonReadCfg *args)
{
    EMBED_CALL(r2d_skeleton_sequence.shown, R2dSkeletonSequenceCfg, .read = &args->state->sequence->read,
               .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP,
               .keys = skeleton_read_inherit_animates(args), .rows_read = args->state->sequence->rows,
               .texts_read = args->state->sequence->texts, .count = args->state->sequence->row_count,
               .changed_read = args->state->sequence->changed, .shown_out = args->shown_out);
}

const char *skeleton_read_sequence_text(const SkeletonReadCfg *args)
{
    const unsigned int row = (args->at < args->state->sequence->row_count) ? args->state->sequence->rows[args->at]
                                                                           : R2D_SKELETON_SEQUENCE_CHECK;
    const int numbered = (row == R2D_SKELETON_SEQUENCE_RANGE) || (row == R2D_SKELETON_SEQUENCE_FPS) ||
                         (row == R2D_SKELETON_SEQUENCE_FRAME);
    return (numbered && !skeleton_read_sequence_locked(&(SkeletonReadCfg){.state = args->state, .row = row}))
               ? args->state->sequence->texts[args->at]
               : EMBED_NULL;
}

double skeleton_read_sequence_number_held(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_sequence.number, R2dSkeletonSequenceCfg, .read = &args->state->sequence->read,
                      .animates = skeleton_read_sequence_animates(args), .row = args->row);
}

int skeleton_read_slot_held(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_slot_color.held, R2dSkeletonSlotColorCfg,
                      .changed_read = args->state->slot->changed);
}

void skeleton_read_slot_posed(const SkeletonReadCfg *args)
{
    EMBED_CALL(r2d_skeleton_slot_color.posed, R2dSkeletonSlotColorCfg, .pose = args->pose_out,
               .changed_read = args->state->slot->changed, .changes_read = args->state->slot->change);
}

int skeleton_read_slot_put(const SkeletonReadCfg *args)
{
    R2dSkeletonKeyPutCfg own = *args->put;
    own.keying = args->state->slot->keying;
    own.faded = skeleton_read_separate_slots(args);
    return r2d_skeleton_key_put.colors(&own);
}

int skeleton_read_slot_marked(const SkeletonReadCfg *args)
{
    return skeleton_read_mark_held(&(SkeletonReadCfg){
        .state = args->state, .mark = R2D_SKELETON_SLOT_MARK(args->slot, skeleton_read_place(args), args->timeline)});
}

unsigned int skeleton_read_slot_state(const SkeletonReadCfg *args)
{
    const int whole =
        skeleton_read_slot_marked(
            &(SkeletonReadCfg){.state = args->state, .slot = args->slot, .timeline = REDDO2D_TIMELINE_RGBA}) ||
        skeleton_read_slot_marked(
            &(SkeletonReadCfg){.state = args->state, .slot = args->slot, .timeline = REDDO2D_TIMELINE_RGBA2});
    const int color =
        skeleton_read_slot_marked(
            &(SkeletonReadCfg){.state = args->state, .slot = args->slot, .timeline = REDDO2D_TIMELINE_RGB}) ||
        skeleton_read_slot_marked(
            &(SkeletonReadCfg){.state = args->state, .slot = args->slot, .timeline = REDDO2D_TIMELINE_RGB2});
    const int own = (args->part == R2D_SKELETON_SLOT_ALPHA)
                        ? skeleton_read_slot_marked(&(SkeletonReadCfg){
                              .state = args->state, .slot = args->slot, .timeline = REDDO2D_TIMELINE_ALPHA})
                        : color;
    return EMBED_CALL(r2d_skeleton_slot_color.state, R2dSkeletonSlotColorCfg,
                      .parts = args->state->slot->changed[args->slot], .part = args->part, .separate = args->separate,
                      .whole = whole, .own = own);
}

int skeleton_read_slot_among(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->picks,
                      .words = R2D_SKELETON_SLOT_WORDS, .at = args->slot);
}

unsigned int skeleton_read_visible_found(const SkeletonReadCfg *args)
{
    const unsigned int skins[2] = {
        skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton}),
        args->state->tree->skin_plain};
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (args->name[0] != '\0') && (at < 2u); at += 1u)
    {
        found = (skins[at] < args->skeleton->count.skins)
                    ? EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton,
                                 .skin = skins[at], .slot = args->slot, .name = args->name)
                    : REDDO2D_NONE;
    }
    return found;
}

const R2dSkeletonTimelineKey *skeleton_read_visible_key(const SkeletonReadCfg *args)
{
    return skeleton_read_inherit_animates(args)
               ? EMBED_CALL(r2d_skeleton_timeline_key.last, R2dSkeletonTimelineKeyCfg,
                            .keys_read = args->state->visible->keys, .count = args->state->visible->key_count,
                            .target = args->slot, .frame = skeleton_read_place(args))
               : EMBED_NULL;
}

unsigned int skeleton_read_visible_shown(const SkeletonReadCfg *args)
{
    const R2dSkeletonTimelineKey *const key =
        skeleton_read_visible_key(&(SkeletonReadCfg){.state = args->state, .slot = args->slot});
    const unsigned int held = (key != EMBED_NULL) ? key->value : args->state->visible->setup[args->slot];
    return EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->state->visible->changed,
                      .words = VISIBLE_WORDS, .at = args->slot)
               ? args->state->visible->change[args->slot]
               : held;
}

int skeleton_read_visible_held(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = args->state->visible->changed,
                      .words = VISIBLE_WORDS);
}

void skeleton_read_visible_posed(const SkeletonReadCfg *args)
{
    for (unsigned int slot = 0u; slot < args->pose_out->skeleton->count.slots; slot += 1u)
    {
        Reddo2dPoseSlot *const own = &args->pose_out->slots[slot];
        const int changed = EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg,
                                       .bits_read = args->state->visible->changed, .words = VISIBLE_WORDS, .at = slot);
        const unsigned int shown = changed ? args->state->visible->change[slot] : own->attachment;
        // a deform key and a sequence key belong to the attachment that the change hides
        own->deform_key = (shown == own->attachment) ? own->deform_key : REDDO2D_NONE;
        own->sequence = (shown == own->attachment) ? own->sequence : REDDO2D_NONE;
        own->attachment = shown;
    }
}

int skeleton_read_visible_put(const SkeletonReadCfg *args)
{
    R2dSkeletonKeyPutCfg own = *args->put;
    own.bits_read = args->state->visible->keying;
    own.places_read = args->state->visible->change;
    return r2d_skeleton_key_put.attachments(&own);
}
