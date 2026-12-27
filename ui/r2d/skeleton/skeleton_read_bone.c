// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read_bone.c: what the bones, their tools and their numbers show
#include "skeleton_read.h"

unsigned int skeleton_read_bone_tipped(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int tooled = (editor->mode == R2D_SKELETON_EDITOR_SETUP) && (args->state->tools->tool <= REDDO2D_TOOL_SCALE);
    return EMBED_CALL(r2d_skeleton_reach.tip, R2dSkeletonReachCfg, .bones_read = args->state->viewport->bones,
                      .count = (tooled && args->state->viewport->framed) ? editor->head.bones : 0u,
                      .viewed_read = args->state->tree->bones_viewed,
                      .picks_read = skeleton_read_picks_held(args) ? args->state->picks->bone_picks : EMBED_NULL,
                      .lines_read = editor->head.bone_lines, .line = skeleton_read_cursor_line(args),
                      .x = args->args->x, .y = args->args->y, .grip = args->args->grip);
}

const R2dSkeletonEditorCfg *skeleton_read_bone_pointer(const SkeletonReadCfg *args)
{
    return (args->state->bone->pointer.at != 0u) ? &args->state->bone->pointer : EMBED_NULL;
}

int skeleton_read_bone_pointing(const SkeletonReadCfg *args)
{
    return args->state->bone->pointer.at != 0u;
}

int skeleton_read_bone_held(const SkeletonReadCfg *args)
{
    return args->state->bone->held != BONE_NONE;
}

int skeleton_read_color_ghosting(const SkeletonReadCfg *args)
{
    return (args->state->color->pane >= R2D_SKELETON_BONE_PANE_GHOST_COLOR) &&
           (args->state->color->pane < R2D_SKELETON_BONE_PANE_GHOST_LOOK);
}

int skeleton_read_color_alphas(const SkeletonReadCfg *args)
{
    return (args->state->color->pane == R2D_SKELETON_BONE_PANE_SLOT) || skeleton_read_color_ghosting(args);
}

int skeleton_read_color_picking(const SkeletonReadCfg *args)
{
    return (args->state->color->pane == R2D_SKELETON_BONE_PANE_COLOR) ||
           (args->state->color->pane == R2D_SKELETON_BONE_PANE_SLOT) ||
           (args->state->color->pane == R2D_SKELETON_BONE_PANE_DARK) || skeleton_read_color_ghosting(args);
}

void skeleton_read_color_digits(const SkeletonReadCfg *args)
{
    const int alphas = skeleton_read_color_alphas(args);
    EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg,
               .color = alphas ? ((args->color << 8u) | args->alpha) : args->color,
               .count = skeleton_read_bone_color_digits(args), .text_out = args->text_out);
}

const char *skeleton_read_bone_color_text(const SkeletonReadCfg *args)
{
    return skeleton_read_color_picking(args) ? args->state->color_text : EMBED_NULL;
}

unsigned int skeleton_read_bone_color_digits(const SkeletonReadCfg *args)
{
    return skeleton_read_color_alphas(args) ? COLOR_DIGITS_ALPHA : COLOR_DIGITS;
}

int skeleton_read_bone_named(const SkeletonReadCfg *args)
{
    return (args->bone < (*args->state->bone_keys_count)) && args->state->bone_keys[args->bone].named;
}

int skeleton_read_bone_selects(const SkeletonReadCfg *args)
{
    return (args->bone >= (*args->state->bone_keys_count)) || args->state->bone_keys[args->bone].selects;
}

int skeleton_read_bone_rooted(const SkeletonReadCfg *args)
{
    return (args->bone >= (*args->state->bone_keys_count)) || args->state->bone_keys[args->bone].rooted;
}

unsigned int skeleton_read_bone_count(const SkeletonReadCfg *args)
{
    return (*args->state->bone_keys_count);
}

unsigned int skeleton_read_kinds_taken(const SkeletonReadCfg *args)
{
    const int boned = skeleton_read_bone_lead(args) != REDDO2D_NONE;
    const int shaped = args->state->shape->shape != 0u;
    // the Pose tool works on bones alone, and a selection of both kinds takes both
    const int bones = !shaped || boned || (args->state->tools->tool == R2D_SKELETON_TOOL_POSE);
    const int attachments = !boned || shaped || (args->state->highlight->hovers != 0);
    return (bones ? R2D_SKELETON_TAKES_BONES : 0u) | (attachments ? R2D_SKELETON_TAKES_ATTACHMENTS : 0u);
}

unsigned int skeleton_read_bone_lead(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned long long line = skeleton_read_cursor_line(args);
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (line != 0ULL) && (at < editor->head.bones); at += 1u)
    {
        found = ((unsigned long long)editor->head.bone_lines[at] == line) ? at : found;
    }
    found = (found != REDDO2D_NONE) ? found : skeleton_read_bone_first(args);
    return (found < (*args->state->bone_keys_count)) ? found : REDDO2D_NONE;
}

unsigned int skeleton_read_bone_looks(const SkeletonReadCfg *args)
{
    *args->looks_out = args->state->bone_looks;
    return (*args->state->bone_keys_count);
}

int skeleton_read_bone_parents(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int lead = skeleton_read_bone_lead(args);
    return (editor->mode == R2D_SKELETON_EDITOR_SETUP) && !args->state->picked->skin_adding &&
           !skeleton_read_parent_shown(args) && (lead != REDDO2D_NONE) &&
           !skeleton_read_bone_rooted(&(SkeletonReadCfg){.state = args->state, .bone = lead});
}

int skeleton_read_bone_parenting(const SkeletonReadCfg *args)
{
    return args->state->picked->parenting && skeleton_read_bone_parents(args);
}

int skeleton_read_split_offered(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_split_number.picked, R2dSkeletonSplitCfg, .facts_read = args->state->bone_keys,
                      .facts = (*args->state->bone_keys_count), .lead = skeleton_read_bone_lead(args),
                      .picks_read = skeleton_read_picks_held(args) ? args->state->picks->bone_picks : EMBED_NULL,
                      .picks_out = args->picks_out) &&
           (args->state->picked->slot_picked == REDDO2D_NONE) && skeleton_read_new_offered(args);
}

unsigned int skeleton_read_split_options(const SkeletonReadCfg *args)
{
    return args->state->split->options |
           (skeleton_read_bone_rooted(&(SkeletonReadCfg){.state = args->state, .bone = skeleton_read_bone_lead(args)})
                ? (unsigned int)REDDO2D_SPLIT_NESTED
                : 0u);
}

unsigned int skeleton_read_split_count(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_split_number.count, R2dSkeletonSplitCfg, .pane = args->state->split);
}

unsigned int skeleton_read_bones_line(const SkeletonReadCfg *args)
{
    return args->state->bones->line;
}

void skeleton_read_chain_dragged(const SkeletonReadCfg *args)
{
    const Reddo2dEditChain *const chain = args->state->chain;
    const unsigned int changed = EMBED_CALL(reddo2d_edit.chain_moved, Reddo2dEditCfg, .chain_read = chain, .x = args->x,
                                            .y = args->y, .values_out = args->set->values);
    args->set->count = chain->count;
    args->set->items = 0u;
    args->set->line = skeleton_read_bones_line(args);
    for (unsigned int at = 0u; at < chain->count; at += 1u)
    {
        args->set->bones[at] = chain->bones[at];
        args->set->from[at] = chain->local[at];
        args->set->changed[at] = changed;
    }
}

unsigned int skeleton_read_compensate_options(const SkeletonReadCfg *args)
{
    return skeleton_read_compensating(args) | args->state->compensate->forced;
}

unsigned int skeleton_read_handle_lit(const SkeletonReadCfg *args)
{
    return (args->state->handles->held != 0u) ? args->state->handles->held : args->state->handles->pointed;
}

void skeleton_read_handle_placed(const SkeletonReadCfg *args)
{
    // Shear follows the turn of the pointer round the origin, and takes it where it is
    if ((args->state->handles->held == 0u) || (args->state->tools->tool == REDDO2D_TOOL_SHEAR))
    {
        return;
    }
    const float along = ((*args->x_out - args->state->handles->origin[0]) * args->state->handles->way[0]) +
                        ((*args->y_out - args->state->handles->origin[1]) * args->state->handles->way[1]);
    *args->x_out = args->state->handles->origin[0] + (along * args->state->handles->way[0]);
    *args->y_out = args->state->handles->origin[1] + (along * args->state->handles->way[1]);
}

int skeleton_read_bone_viewed(const SkeletonReadCfg *args)
{
    const unsigned long long *const bits = args->state->tree->bones_viewed;
    return (args->bone < REDDO2D_BONES) && (((bits[args->bone / 64u] >> (args->bone % 64u)) & 1ULL) != 0ULL);
}

unsigned int skeleton_read_bone_first(const SkeletonReadCfg *args)
{
    return skeleton_read_picks_held(args)
               ? EMBED_CALL(r2d_skeleton_bits.lowest, R2dSkeletonBitsCfg, .bits_read = args->state->picks->bone_picks,
                            .words = R2D_SKELETON_PICK_WORDS)
               : REDDO2D_NONE;
}

int skeleton_read_region_held(const SkeletonReadCfg *args)
{
    return args->state->region_drag->held;
}

void skeleton_read_region_snapped(const SkeletonReadCfg *args)
{
    if (args->state->tools->pixels)
    {
        EMBED_CALL(r2d_skeleton_picked_drag.snapped, R2dSkeletonPickedDragCfg, .changed = args->changed,
                   .values_out = args->values_out);
    }
}

R2dSkeletonPickedPress skeleton_read_transforms_press(const SkeletonReadCfg *args)
{
    const unsigned long long line = skeleton_read_cursor_line(args);
    const unsigned int bone = EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg,
                                         .skeleton_read = args->skeleton, .kind = REDDO2D_SKELETON_BONE, .line = line);
    return (R2dSkeletonPickedPress){.skeleton = args->skeleton,
                                    .pose = args->pose,
                                    .bone = bone,
                                    .attachment = REDDO2D_NONE,
                                    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
                                    .line = (unsigned int)line,
                                    .tool = REDDO2D_TOOL_TRANSLATE,
                                    .axes = REDDO2D_AXES_LOCAL,
                                    .every = 1};
}

int skeleton_read_transforms_asking(const SkeletonReadCfg *args)
{
    return args->state->transforms->asks;
}

int skeleton_read_bone_shown(const SkeletonReadCfg *args)
{
    const unsigned long long *const bits = args->state->tree->bones_shown;
    // a place past the bones has no bit, and so shows
    return (args->bone >= REDDO2D_BONES) || (((bits[args->bone >> 6u] >> (args->bone & 63u)) & 1ULL) != 0ULL);
}

unsigned int skeleton_read_values_axes(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_value_field.axes, R2dSkeletonValueFieldCfg, .at = args->at,
                      .axes = args->state->tools->axes);
}

const Reddo2dEditDrag *skeleton_read_values_drag(const SkeletonReadCfg *args)
{
    // the kinds of a selection with numbers are those of the handles
    _Static_assert((VALUES_BONE == 0u) && (VALUES_REGION == R2D_SKELETON_HANDLE_REGION) &&
                       (VALUES_VERTICES == R2D_SKELETON_HANDLE_VERTICES),
                   "skeleton_editor.c: the kinds are the attachments of the handles");
    *args->attached = args->state->values->kind;
    return args->state->values->present ? &args->state->values->drag : EMBED_NULL;
}

int skeleton_read_values_showing(const SkeletonReadCfg *args)
{
    return args->state->values->present && (args->at < R2D_SKELETON_VALUES) &&
           (args->state->tools->axes < R2D_SKELETON_VALUE_AXES) &&
           ((args->state->values->kind == VALUES_BONE) ||
            (EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg, .at = args->at) !=
             REDDO2D_TOOL_SHEAR));
}

void skeleton_read_values_shown(const SkeletonReadCfg *args)
{
    // the open field, where it is one of the two of Scale
    const int scales = args->state->field->field_open && (args->state->field->field >= R2D_SKELETON_FIELD_VALUES) &&
                       (EMBED_CALL(r2d_skeleton_value_field.tool, R2dSkeletonValueFieldCfg,
                                   .at = args->state->field->field - R2D_SKELETON_FIELD_VALUES) == REDDO2D_TOOL_SCALE);
    for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
    {
        args->texts[at] =
            skeleton_read_values_showing(&(SkeletonReadCfg){.state = args->state, .at = at})
                ? args->state->values->numbers
                      .text[scales ? skeleton_read_values_axes(&(SkeletonReadCfg){.state = args->state, .at = at})
                                   : args->state->tools->axes][at]
                : EMBED_NULL;
    }
}

const char *skeleton_read_value_text(const SkeletonReadCfg *args)
{
    return skeleton_read_values_showing(&(SkeletonReadCfg){.state = args->state, .at = args->at})
               ? args->state->values->numbers.text[skeleton_read_values_axes(
                     &(SkeletonReadCfg){.state = args->state, .at = args->at})][args->at]
               : EMBED_NULL;
}
