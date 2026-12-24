// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor.c: the tabs open as a skeleton, and the reads of the store for the editor on show. Each step loads
// the count of every put. A change of the count reads the head again. A new sheet of the file reads the rows of the
// tree and the Dopesheet from the text of the view. It also reads the frame on show and its bones once
#include "../console.h"
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

SkeletonEditor g_skeleton_editor;

// the keys of the views of the tabs open as a skeleton, and their count
static char s_tabs[R2D_SKELETON_EDITOR_TABS][NAME_MAX_LEN];
static unsigned int s_tab_count;

// the place of the key `key` in the tabs open as a skeleton, R2D_SKELETON_EDITOR_TABS where it has none
static unsigned int skeleton_tab_at(const char *key)
{
    unsigned int found = R2D_SKELETON_EDITOR_TABS;
    for (unsigned int at = 0u; at < s_tab_count; at += 1u)
    {
        found =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_tabs[at], .other = key, .cap = NAME_MAX_LEN) ? at : found;
    }
    return found;
}

int r2d_skeleton_editor_opened(const R2dSkeletonEditorCfg *args)
{
    if (skeleton_tab_at(args->key) != R2D_SKELETON_EDITOR_TABS)
    {
        return 1;
    }
    if (s_tab_count == R2D_SKELETON_EDITOR_TABS)
    {
        return 0;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_tabs[s_tab_count], .src = args->key, .cap = NAME_MAX_LEN);
    s_tab_count += 1u;
    return 1;
}

void r2d_skeleton_editor_closed(const R2dSkeletonEditorCfg *args)
{
    const unsigned int at = skeleton_tab_at(args->key);
    if (at == R2D_SKELETON_EDITOR_TABS)
    {
        return;
    }
    // the last key takes the place of the closed one, and the order of the tabs means nothing
    s_tab_count -= 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_tabs[at], .src = s_tabs[s_tab_count], .bytes = NAME_MAX_LEN);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = g_skeleton_editor.key, .other = args->key, .cap = NAME_MAX_LEN))
    {
        skeleton_editor_mesh_dropped();
        skeleton_editor_selects_cleared();
        r2d_skeleton_transform_closed(args);
        r2d_skeleton_editor_released(args);
        skeleton_editor_changes_cleared();
        skeleton_editor_preview_closed();
        g_skeleton_editor.key[0] = '\0';
    }
}

int r2d_skeleton_editor_is_open(const R2dSkeletonEditorCfg *args)
{
    return skeleton_tab_at(args->key) != R2D_SKELETON_EDITOR_TABS;
}

void r2d_skeleton_editor_shown(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    char path[PATH_MAX_LEN];
    if (args->root != NULL)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->path, .joined = path);
    }
    else
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = args->path, .cap = PATH_MAX_LEN);
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->key, .src = args->key, .cap = NAME_MAX_LEN);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path, .other = editor->path, .cap = PATH_MAX_LEN))
    {
        return;
    }
    skeleton_editor_mesh_dropped();
    r2d_skeleton_editor_released(args);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->path, .src = path, .cap = PATH_MAX_LEN);
    skeleton_editor_camera_cleared();
    editor->head = (R2dSheetHead){0};
    editor->frame = (R2dSheetFrame){0};
    editor->rows = 0u;
    editor->seen = 0u;
    editor->mode = R2D_SKELETON_EDITOR_SETUP;
    editor->span = (R2dSheetSpan){0};
    editor->at = 0u;
    editor->playing = 0;
    editor->field_open = 0;
    editor->loop_ends[0] = REDDO2D_NONE;
    editor->loop_ends[1] = REDDO2D_NONE;
    editor->sheet_rows = 0u;
    editor->key_count = 0u;
    editor->expansions = 0u;
    editor->sheet_first = 0u;
    editor->selections = 0u;
    editor->anchor = REDDO2D_NONE;
    editor->boxing = 0;
    editor->mark_count = 0u;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    editor->graph_first = 0u;
    editor->graph_record[0] = '\0';
    editor->graph_each = 0;
    editor->shown_count = 0u;
    editor->plot[2] = 0.0f;
    editor->skin = REDDO2D_NONE;
    editor->group_picked = REDDO2D_NONE;
    editor->event_picked = REDDO2D_NONE;
    editor->event_row = REDDO2D_NONE;
    editor->event_name[0] = '\0';
    editor->constraint_picked = REDDO2D_NONE;
    editor->constraint_name[0] = '\0';
    skeleton_editor_constraint_picks_alone();
    editor->slot_picked = REDDO2D_NONE;
    editor->slot_row = REDDO2D_NONE;
    editor->slot_drawn = 0;
    editor->skin_picked[0] = '\0';
    editor->skin_row = REDDO2D_NONE;
    editor->duplicate_open = 0;
    editor->resize_line = 0u;
    editor->link_kind = REDDO2D_TREE_GROUP;
    editor->link_place = REDDO2D_NONE;
    editor->link_row = REDDO2D_NONE;
    editor->link_under = 0;
    editor->skin_adding = 0;
    editor->link_every = 0;
    editor->link_skin = REDDO2D_NONE;
    editor->attachment_row = REDDO2D_NONE;
    editor->parenting = 0;
    skeleton_editor_choose_ended();
    editor->skins_opened = 0ULL;
    editor->bones_skinned = 0;
    editor->skin_plain = REDDO2D_NONE;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->bones_shown, .val = 0xff, .bytes = sizeof(editor->bones_shown));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->constraints_shown, .val = 0xff,
               .bytes = sizeof(editor->constraints_shown));
    skeleton_editor_hidden_read();
    skeleton_editor_separate_cleared();
    skeleton_editor_changes_cleared();
    // the count of every put is never this, and so the next step reads the head
    editor->count = ~0ULL;
}

void skeleton_editor_frame_read(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const int animated = (editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (editor->span.frames != 0u);
    const unsigned int at = animated ? (editor->span.first + editor->at) : editor->head.setup;
    const int framed = (editor->head.refusal_length == 0u) && (editor->head.frames != 0u) && (at != REDDO2D_NONE);
    editor->framed = framed && EMBED_CALL(r2d_sheets.frame, CliServersSheetsCfg, .path = editor->path,
                                          .puts = editor->head.puts, .at = at, .frame_out = &editor->frame);
    if (!editor->framed)
    {
        editor->frame = (R2dSheetFrame){0};
    }
    if (!framed || !EMBED_CALL(r2d_sheets.bones, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                               .at = at, .bones_out = editor->bones))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = editor->bones, .val = 0u, .bytes = sizeof(editor->bones));
    }
    const int outlined =
        framed && EMBED_CALL(r2d_sheets.outlines, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                             .at = at, .outlines_out = editor->outlines, .places_out = editor->outline_places,
                             .count = REDDO2D_SLOTS, .room = R2D_SKELETON_OUTLINE_VERTICES);
    editor->outline_count = outlined ? editor->head.outlines : 0u;
    editor->pose_serial += 1ULL;
    skeleton_editor_changes_followed();
}

// A new sheet of the file read: its head, the rows of the tree, the active animation, the Dopesheet, and the frame on
// show. 1 where the puts of the file changed
static int skeleton_sheet_read(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned long long count = r2d_sheets_count();
    if ((editor->path[0] == '\0') || (count == editor->count))
    {
        return 0;
    }
    editor->count = count;
    const unsigned long long had = editor->head.puts;
    if (!EMBED_CALL(r2d_sheets.head, CliServersSheetsCfg, .path = editor->path, .head_out = &editor->head))
    {
        editor->head = (R2dSheetHead){0};
    }
    if (editor->head.puts == had)
    {
        return 0;
    }
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = editor->head.refusal, .length = editor->head.refusal_length);
    skeleton_editor_tree_read();
    skeleton_editor_span_found();
    skeleton_editor_sheet_read();
    skeleton_editor_frame_read();
    return 1;
}

int r2d_skeleton_editor_step(const R2dSkeletonEditorCfg *args)
{
    const int read = skeleton_sheet_read() | skeleton_editor_tree_followed() | skeleton_editor_mesh_left();
    const int faded = skeleton_editor_event_faded(args->now_ms);
    const int advanced = skeleton_editor_advanced(args->now_ms) | faded;
    const int followed = skeleton_editor_sheet_followed();
    // the Dopesheet follows the cursor first, and while Sync is on, its read makes the Graph too
    const int tracked = skeleton_editor_sheet_tracked();
    const int graphed = skeleton_editor_graph_followed();
    const int previewed = skeleton_editor_previewed(args->now_ms);
    const int valued = skeleton_editor_values_followed();
    skeleton_editor_selects_followed();
    skeleton_editor_order_followed();
    return read | advanced | followed | graphed | tracked | previewed | valued;
}

void r2d_skeleton_editor_view(const R2dSkeletonEditorCfg *args)
{
    skeleton_editor_cursor_hold(1);
    skeleton_editor_sync_viewed();
    skeleton_editor_deform_states();
    // the rows of the draw order go to their places before the slots get their states
    skeleton_editor_drawn_states();
    skeleton_editor_visible_states();
    skeleton_editor_event_states();
    skeleton_editor_skin_states();
    skeleton_editor_picks_states();
    skeleton_editor_constraint_picks_states();
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int states[REDDO2D_TOOLS];
    skeleton_editor_key_states(states);
    unsigned int position_count = 0u;
    const R2dSkeletonPosition *const positions = skeleton_editor_positions(&position_count);
    *args->shown_out = (R2dSkeletonEditorShown){
        .key = editor->key,
        .head = &editor->head,
        .frame = editor->posed ? &editor->posed_frame : &editor->frame,
        .bones = editor->bones,
        .tool = editor->tool,
        .axes = editor->axes,
        .tree = editor->tree,
        .rows = editor->rows,
        .tree_seen = editor->tree_seen,
        .seen = editor->seen,
        .mode = editor->mode,
        .span = &editor->span,
        .at = editor->at,
        .playing = editor->playing,
        .loop = editor->loop,
        .sheet = editor->sheet,
        .sheet_rows = editor->sheet_rows,
        .keys = editor->keys,
        .key_count = editor->key_count,
        .frames = editor->span.frames,
        .sheet_first = editor->sheet_first,
        .boxing = editor->boxing,
        .box = {editor->box[0], editor->box[1], editor->box[2], editor->box[3]},
        .key_states = {states[0], states[1], states[2], states[3]},
        .auto_key = editor->auto_key,
        .compensate = skeleton_editor_compensating(),
        .compensated = skeleton_editor_compensated(),
        .tab = editor->tab,
        .graph = editor->graph,
        .graph_rows = editor->graph_rows,
        .graph_keys = editor->graph_keys,
        .graph_key_count = editor->graph_key_count,
        .graph_points = editor->graph_points,
        .graph_point_count = editor->graph_point_count,
        .graph_first = editor->graph_first,
        .plot = {editor->plot[0], editor->plot[1], editor->plot[2], editor->plot[3]},
        .graph_auto = editor->graph_auto,
        .plot_boxing = editor->plot_boxing,
        .plot_box = {editor->plot_box[0], editor->plot_box[1], editor->plot_box[2], editor->plot_box[3]},
        .graph_axes = R2D_SKELETON_GRAPH_AXES & ~editor->graph_axes_off,
        .graph_snapping = !editor->graph_snap_off,
        .plot_snapped = editor->plot_snapped,
        .plot_snap = editor->plot_snap,
        .graph_shape = editor->graph_shape,
        .graph_stored = skeleton_editor_store_points(),
        .graph_storing = skeleton_editor_store_held(),
        .graph_favor_mode = skeleton_editor_favor_mode(),
        .graph_favor = skeleton_editor_favor_place(),
        .graph_favoring = skeleton_editor_favor_held(),
        .locked = g_skeleton_editor.locked[skeleton_editor_foot()],
        .filter = skeleton_editor_filter_mask(skeleton_editor_foot()),
        .filtering = g_skeleton_editor.filtering[skeleton_editor_foot()],
        .filter_open = g_skeleton_editor.filter_open,
        .sheet_shift = g_skeleton_editor.sheet_shift,
        .sheet_offset = g_skeleton_editor.sheet_offset,
        .sheet_adjust = g_skeleton_editor.sheet_adjust,
        .sheet_current = g_skeleton_editor.sheet_current,
        .view_settings = {skeleton_editor_setting_on(R2D_SKELETON_SETTING_TOOLBAR),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_ROWS),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SYNC),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_ATTACHMENTS),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_SKIN_NAMES),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_TREE_SKIN),
                          skeleton_editor_setting_on(R2D_SKELETON_SETTING_VIEWPORT_SKIN)},
        .bones_shown = g_skeleton_editor.bones_viewed,
        .field_open = g_skeleton_editor.field_open,
        .field = g_skeleton_editor.field,
        .field_text = g_skeleton_editor.field_text,
        .field_length = g_skeleton_editor.field_length,
        .field_selected = g_skeleton_editor.field_selected,
        .loop_ends = {g_skeleton_editor.loop_ends[0], g_skeleton_editor.loop_ends[1]},
        .sheet_boxes = &g_skeleton_editor.sheet_boxes[0][0],
        .sheet_box_count = g_skeleton_editor.sheet_box_count,
        .bone_picks = skeleton_editor_picks_held() ? editor->bone_picks : NULL,
        .slot_picks = skeleton_editor_picks_held() ? editor->slot_picks : NULL,
        .bone_boxing = editor->bone_boxing,
        .bone_box = {editor->bone_box[0], editor->bone_box[1], editor->bone_box[2], editor->bone_box[3]},
        .outlines = editor->outlines,
        .outline_count = editor->outline_count,
        .outline_places = editor->outline_places,
        .shape_slot = (editor->shape != 0u) ? (editor->shape - 1u) : REDDO2D_NONE,
        .shape_type = editor->shape_type,
        .shape_closed = editor->shape_closed,
        .shape_constant = editor->shape_constant,
        .vertex_picks = editor->vertex_picks,
        .origin = skeleton_editor_origin(),
        .origin_circled = skeleton_editor_origin_circled(),
        .camera = skeleton_editor_camera(),
        .handles = skeleton_editor_handles(),
        .handle_lit = skeleton_editor_handle_lit(),
        .bone_tip = skeleton_editor_bone_tip(),
        .positions = positions,
        .position_count = position_count,
        .tool_last = editor->tool_last,
        // Edit Path shows only in setup mode, with a path, a `boundingbox` or a clip as the selection
        .path_editing =
            (editor->path_editing && (editor->shape != 0u) && (editor->mode == R2D_SKELETON_EDITOR_SETUP)) ? 1u : 0u,
        .path_tool = editor->path_tool,
        .properties = skeleton_editor_properties(),
        .new_offered = skeleton_editor_new_offered() ? 1u : 0u,
        .parent_offered = skeleton_editor_parent_shown() ? 1u : 0u,
        .mesh_offered = skeleton_editor_mesh_offered(),
        .mesh_wireframe = (skeleton_editor_mesh_offered() != R2D_SKELETON_MESH_NONE)
                              ? editor->tree[editor->attachment_row].wireframe
                              : 0u,
        .mesh_inherits = (skeleton_editor_mesh_offered() == R2D_SKELETON_MESH_LINKED)
                             ? editor->tree[editor->attachment_row].inherits
                             : 0u,
        .picked_row = skeleton_editor_picked_row(),
        .skin_adding = editor->skin_adding ? 1u : 0u,
        .duplicate_open = editor->duplicate_open,
        .duplicate_offers = skeleton_editor_duplicate_offers(),
        .duplicate_options = editor->duplicate_options,
        .duplicate_skin = editor->skin_picked,
        .resize_name = skeleton_editor_resize_shown(),
        .framed = editor->framed,
        .pixels = editor->pixels,
        .options = skeleton_editor_options(),
        .bone_hovered = skeleton_editor_bone_hovered(),
        .pasting = skeleton_editor_transforms_asking(),
        .pointed = skeleton_editor_bone_pointing(),
        .choosing = skeleton_editor_choosing(),
        .choosing_kind = skeleton_editor_choose_kind(),
        .choosing_path = skeleton_editor_constraint_path(),
        .constraint_kinds = skeleton_editor_choose_offered(),
        .parenting = skeleton_editor_parenting()
                         ? R2D_SKELETON_PARENTING_ATTACHMENT
                         : (skeleton_editor_bone_parenting() ? R2D_SKELETON_PARENTING_BONE : 0u),
        .bone_parents = skeleton_editor_bone_parents() ? 1u : 0u};
    args->shown_out->tag_count = skeleton_editor_tags_read(&args->shown_out->tags);
    skeleton_editor_bone_keys_shown(&args->shown_out->bone);
    skeleton_editor_slot_shown(&args->shown_out->slot);
    skeleton_editor_event_shown(&args->shown_out->event);
    skeleton_editor_constraint_shown(&args->shown_out->constraint);
    skeleton_editor_picker_shown(&args->shown_out->bone, &args->shown_out->slot, &args->shown_out->picker);
    skeleton_editor_split_shown(&args->shown_out->split);
    args->shown_out->bone_look_count = skeleton_editor_bone_looks(&args->shown_out->bone_looks);
    skeleton_editor_preview_shown(&args->shown_out->preview);
    args->shown_out->vertex_deforms = skeleton_editor_deform_marks();
    skeleton_editor_paths_new_shown(args->shown_out);
    skeleton_editor_mesh_shown(&args->shown_out->mesh);
    skeleton_editor_wires_shown(args->shown_out);
    skeleton_editor_sheet_viewed(&args->shown_out->sheet_from, &args->shown_out->sheet_across);
    skeleton_editor_values_shown(args->shown_out->values);
    skeleton_editor_cursor_hold(0);
}

void r2d_skeleton_editor_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    // animate mode makes no bone
    const int refused = (args->tool == R2D_SKELETON_TOOL_CREATE) && (editor->mode == R2D_SKELETON_EDITOR_ANIMATE);
    const unsigned int tool = refused ? editor->tool : args->tool;
    editor->tool_last = (tool != editor->tool) ? editor->tool : editor->tool_last;
    editor->tool = tool;
    editor->axes = args->axes;
}

unsigned long long r2d_skeleton_editor_press(const R2dSkeletonEditorCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    float nearest = args->grip * args->grip;
    unsigned long long line = 0ULL;
    // with the selection of bones off, a press finds none
    const int takes =
        editor->framed && skeleton_editor_option_on(R2D_SKELETON_OPTION_BONES, R2D_SKELETON_OPTION_SELECT);
    const unsigned int bones = takes ? editor->head.bones : 0u;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &editor->bones[at];
        // a bone with Select off gives way to what is behind it
        const int shown = skeleton_editor_bone_viewed(at) && skeleton_editor_bone_selects(at);
        // the place of the press along the bone, from 0 at its origin to 1 at its tip
        const float across = bone->x1 - bone->x0;
        const float down = bone->y1 - bone->y0;
        const float along = (across * across) + (down * down);
        const float reach = ((args->x - bone->x0) * across) + ((args->y - bone->y0) * down);
        const float share = arith_min_f32(arith_max_f32(reach / arith_max_f32(along, 1.0f), 0.0f), 1.0f);
        const float off_x = args->x - (bone->x0 + (share * across));
        const float off_y = args->y - (bone->y0 + (share * down));
        const float far = (off_x * off_x) + (off_y * off_y);
        const int nearer = shown && (far <= nearest);
        nearest = nearer ? far : nearest;
        line = nearer ? editor->head.bone_lines[at] : line;
    }
    return line;
}

int r2d_skeleton_editor_row(const WindowImageRowCfg *args)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->page == SKELETON_EDITOR_PREVIEW_PAGE)
    {
        return skeleton_editor_preview_row(args);
    }
    if (args->page != SKELETON_EDITOR_POSED_PAGE)
    {
        return EMBED_CALL(r2d_sheets.row, CliServersSheetsCfg, .path = editor->path, .puts = editor->head.puts,
                          .page = args->page, .x = args->x, .y = args->y, .width = args->width, .row_out = args->out);
    }
    const Raster *const frame = &editor->pose_sheet.pose_bake.frame;
    const int inside = editor->posed && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= (frame->width - args->x));
    if (inside)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
                   .src = frame->pixels + ((size_t)args->y * frame->width) + args->x,
                   .bytes = (size_t)args->width * sizeof(Color));
    }
    return inside;
}
