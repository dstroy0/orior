// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview.c: the skeleton editor over the editor from the CLI's model, its layout and its input. Each hook lays
// the view out once from the rectangle, the zoom and what the model shows. A place of the viewport goes to the model in
// the units of the pose, one unit to a pixel of the frame
#include "skeletonview_internal.h"

#include "../../../includes/window/input_event.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"

// the words of the toolbar, as the main toolbar of Spine names its tools and its axes
const char *const r2d_skeletonview_words[R2D_SKELETONVIEW_WORDS] = {"Rotate", "Translate", "Scale", "Shear",
                                                                    "Local",  "Parent",    "World"};
// the words of the mode switch, as Spine names its modes
const char *const r2d_skeletonview_modes[R2D_SKELETONVIEW_MODES] = {"Setup", "Animate"};
// the word of Auto Key, as Spine names it
const char r2d_skeletonview_auto[] = "Auto Key";
// the word of the Pose tool, as Spine names it
const char r2d_skeletonview_pose[] = "Pose";
// the icons of the controls of the playback, in the order of R2D_SKELETON_EDITOR_FIRST and on
const char *const r2d_skeletonview_icons[R2D_SKELETONVIEW_CONTROLS] = {"first", "previous", "reverse", "play",
                                                                       "next",  "last",     "refresh"};
// the words of the tabs of the foot, and the words of the Graph, as Spine names them
const char *const r2d_skeletonview_tabs[R2D_SKELETONVIEW_TABS] = {"Dopesheet", "Graph"};
const char *const r2d_skeletonview_plot_words[R2D_SKELETONVIEW_PLOT_WORDS] = {"Frame", "Auto"};

// The box of the frame in the viewport, at the largest whole zoom that fits and R2D_SKELETONVIEW_ZOOM at most. A frame
// larger than the viewport shrinks to fit it
EMBED_INLINE void skeletonview_boxed(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSheetHead *const head = args->shown->head;
    laid->box = (Rect){0, 0, 0, 0};
    laid->units = 1.0f;
    if ((head->puts == 0ULL) || (head->refusal_length != 0u) || (args->shown->frame->width == 0u) ||
        (head->width == 0u) || (head->height == 0u))
    {
        return;
    }
    const Rect room = laid->viewport;
    const int most =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_ZOOM);
    // a frame is inside a page, a few thousand pixels a side, and a zoom of it is far inside a float
    const float across = (float)room.width / (float)head->width;
    const float down = (float)room.height / (float)head->height;
    const float fits = arith_min_f32(across, down);
    const float whole = arith_floor_f32(fits);
    laid->units = (fits >= 1.0f) ? arith_min_f32(whole, (float)most) : fits;
    // the box of the frame is inside the viewport
    const int width = (int)((float)head->width * laid->units);
    const int height = (int)((float)head->height * laid->units);
    laid->box = (Rect){room.x + ((room.width - width) / 2), room.y + ((room.height - height) / 2), width, height};
}

// The view laid out from the rectangle of the work, the zoom and what the model shows. The tree takes the right, the
// Dopesheet takes the foot in animate mode, and the toolbar stands over it
EMBED_INLINE void skeletonview_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const Rect rect = work->rect;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int tree = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_TREE);
    // the tree takes half of a narrow view at most
    const int side = (rect.width > (2 * tree)) ? tree : (rect.width / 2);
    const int left = rect.width - side;
    laid->tree = (Rect){rect.x + left, rect.y, side, rect.height};
    laid->row = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_ROW);
    // the last row of the tree stands at its foot at the most, also after an arrow closes rows. The height is not
    // negative
    const unsigned int held = (unsigned int)(rect.height / ((laid->row > 0) ? laid->row : 1));
    const unsigned int most = (args->shown->seen > held) ? (args->shown->seen - held) : 0u;
    const unsigned int scroll = (work->work != NULL) ? work->work->scroll : work->work_read->scroll;
    laid->first = (scroll < most) ? scroll : most;
    const int tall =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_SHEET_HEIGHT);
    // the Dopesheet takes half of a short view at most
    const int sheet = (args->shown->mode == R2D_SKELETON_EDITOR_ANIMATE)
                          ? ((rect.height > (2 * tall)) ? tall : (rect.height / 2))
                          : 0;
    const int top = rect.y + rect.height - sheet;
    // while Sync is on, the Graph takes the top half of the foot and the Dopesheet the half under it
    const int synced = (sheet != 0) && args->shown->view_settings[R2D_SKELETON_SETTING_SYNC];
    const int upper = synced ? (sheet / 2) : sheet;
    const Rect halves[2] = {{rect.x, top + upper, left, sheet - upper}, {rect.x, top, left, upper}};
    const int graph = args->shown->tab == R2D_SKELETON_EDITOR_GRAPH;
    laid->sheet = synced ? halves[graph] : (Rect){rect.x, top, left, sheet};
    laid->other = synced ? halves[!graph] : (Rect){0, 0, 0, 0};
    laid->bar = (Rect){rect.x, top - bar, left, bar};
    laid->viewport = (Rect){rect.x, rect.y, left, rect.height - sheet - bar};
    EMBED_CALL(skeletonview_sheet_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_rows_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_strip_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_filter_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_preferences_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_preview_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_boxed, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_properties_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_paths_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_duplicate_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
}

void skeletonview_read(const SkeletonviewCtx *args)
{
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = args->shown_out);
    EMBED_CALL(skeletonview_laid, SkeletonviewCtx, .work = args->work, .shown = args->shown_out,
               .laid_out = args->laid_out);
}

void skeletonview_other_read(const SkeletonviewCtx *args)
{
    *args->shown_out = *args->shown;
    args->shown_out->tab =
        (args->shown->tab == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_DOPESHEET : R2D_SKELETON_EDITOR_GRAPH;
    EMBED_CALL(skeletonview_laid, SkeletonviewCtx, .work = args->work, .shown = args->shown_out,
               .laid_out = args->laid_out);
}

void skeletonview_half_taken(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args->work, .shown_out = &shown, .laid_out = &laid);
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.other, .x = args->work->x,
                   .y = args->work->y))
    {
        EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg,
                   .at = (shown.tab == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_DOPESHEET
                                                                  : R2D_SKELETON_EDITOR_GRAPH);
    }
}

static int skeletonview_hit(const WorkCfg *args)
{
    R2dSkeletonEditorShown read;
    SkeletonviewLaid read_laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &read, .laid_out = &read_laid);
    // while Sync is on, the half of the other view finds its own parts
    R2dSkeletonEditorShown shown = read;
    SkeletonviewLaid laid = read_laid;
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = read_laid.other, .x = args->x, .y = args->y))
    {
        EMBED_CALL(skeletonview_other_read, SkeletonviewCtx, .work = args, .shown = &read, .shown_out = &shown,
                   .laid_out = &laid);
    }
    // the pane of Duplicate stands over each other part. Then come the Preferences, the Preview, and the open menu of
    // the filters
    if (EMBED_CALL(skeletonview_duplicate_hit, SkeletonviewCtx, .work = args, .laid = &laid) ||
        EMBED_CALL(skeletonview_preferences_hit, SkeletonviewCtx, .work = args, .laid = &laid) ||
        EMBED_CALL(skeletonview_preview_hit, SkeletonviewCtx, .work = args, .laid = &laid) ||
        EMBED_CALL(skeletonview_filter_hit, SkeletonviewCtx, .work = args, .laid = &laid))
    {
        return 1;
    }
    // a press on the tree is on the row under it, or past the last row where none is
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.tree, .x = args->x, .y = args->y))
    {
        // the place is inside the tree, and the row under it is not negative
        const unsigned int down = (unsigned int)((args->y - laid.tree.y) / ((laid.row > 0) ? laid.row : 1));
        const unsigned int place = laid.first + down;
        const unsigned int row = (place < shown.seen) ? shown.tree_seen[place] : shown.rows;
        // the row is on show, and its place is far inside an int
        const Rect rect = {laid.tree.x, laid.tree.y + ((int)down * laid.row), laid.tree.width, laid.row};
        if ((row < shown.rows) && (shown.tree[row].parent != 0u) &&
            EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(skeletonview_row_arrow, SkeletonviewCtx, .work = args, .rect = rect,
                                          .at = shown.tree[row].depth),
                       .x = args->x, .y = args->y))
        {
            *args->index_out = R2D_SKELETONVIEW_ROW_ARROWS + row;
            return 1;
        }
        const int buttoned = (row < shown.rows) && ((shown.tree[row].key_state != R2D_SKELETON_EDITOR_KEY_OFF) ||
                                                    (shown.tree[row].dot != R2D_SKELETON_TREE_DOT_NONE));
        const int keyed =
            buttoned && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                   .rect = EMBED_CALL(skeletonview_row_key, SkeletonviewCtx, .rect = rect),
                                   .x = args->x, .y = args->y);
        const unsigned int found = R2D_SKELETONVIEW_ROWS + ((row < shown.rows) ? row : shown.rows);
        *args->index_out = keyed ? (R2D_SKELETONVIEW_ROW_BUTTONS + row) : found;
        return 1;
    }
    // the parts that a press finds, with the number of the first of each
    const struct
    {
        const Rect *rects;
        unsigned int count;
        unsigned int first;
    } parts[23] = {{laid.path_tools, R2D_SKELETONVIEW_PATH_TOOL_WORDS, R2D_SKELETONVIEW_PATH_TOOLS},
                   {laid.words, R2D_SKELETONVIEW_WORDS, R2D_SKELETONVIEW_WORD},
                   {&laid.posing, 1u, R2D_SKELETONVIEW_POSING},
                   {laid.modes, R2D_SKELETONVIEW_MODES, R2D_SKELETONVIEW_MODE},
                   {laid.keying, R2D_SKELETONVIEW_TOOLS, R2D_SKELETONVIEW_KEYING},
                   {&laid.automatic, 1u, R2D_SKELETONVIEW_AUTO},
                   {laid.controls, R2D_SKELETONVIEW_CONTROLS, R2D_SKELETONVIEW_CONTROL},
                   {laid.tabs, R2D_SKELETONVIEW_TABS, R2D_SKELETONVIEW_TAB},
                   {laid.plotting, R2D_SKELETONVIEW_PLOT_WORDS, R2D_SKELETONVIEW_PLOTTING},
                   {laid.curving, R2D_SKELETONVIEW_CURVE_WORDS, R2D_SKELETONVIEW_CURVING},
                   {laid.shaping, R2D_SKELETONVIEW_PRESET_WORDS, R2D_SKELETONVIEW_SHAPING},
                   {laid.snapping, R2D_SKELETONVIEW_SNAP_WORDS, R2D_SKELETONVIEW_SNAPPING},
                   {laid.handling, R2D_SKELETONVIEW_HANDLE_WORDS, R2D_SKELETONVIEW_HANDLING},
                   {laid.storing, R2D_SKELETONVIEW_STORE_WORDS, R2D_SKELETONVIEW_STORING},
                   {laid.favoring, 3u, R2D_SKELETONVIEW_FAVORING},
                   {laid.locking, R2D_SKELETONVIEW_LOCK_WORDS + 1u, R2D_SKELETONVIEW_LOCKING},
                   {&laid.filtering, 1u, R2D_SKELETONVIEW_FILTERING},
                   {laid.shifting, R2D_SKELETONVIEW_SHIFT_WORDS, R2D_SKELETONVIEW_SHIFTING},
                   {laid.clipping, R2D_SKELETONVIEW_CLIP_WORDS, R2D_SKELETONVIEW_CLIPPING},
                   {&laid.current, 1u, R2D_SKELETONVIEW_CURRENT},
                   {laid.fields, R2D_SKELETON_FIELDS, R2D_SKELETONVIEW_FIELD},
                   {laid.looping, R2D_SKELETONVIEW_LOOP_WORDS, R2D_SKELETONVIEW_LOOPING},
                   {laid.properties, R2D_SKELETONVIEW_PROPERTY_WORDS, R2D_SKELETONVIEW_PROPERTIES}};
    // the count of the parts is the count of the table, a few dozen
    for (unsigned int part = 0u; part < (unsigned int)(sizeof(parts) / sizeof(parts[0])); part += 1u)
    {
        for (unsigned int at = 0u; at < parts[part].count; at += 1u)
        {
            if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = parts[part].rects[at], .x = args->x,
                           .y = args->y))
            {
                *args->index_out = parts[part].first + at;
                return 1;
            }
        }
    }
    const int graph = shown.tab == R2D_SKELETON_EDITOR_GRAPH;
    if (graph ? EMBED_CALL(skeletonview_graph_hit, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
              : EMBED_CALL(skeletonview_sheet_hit, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid))
    {
        return 1;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.viewport, .x = args->x, .y = args->y))
    {
        *args->index_out = R2D_SKELETONVIEW_VIEWPORT;
        return 1;
    }
    return 0;
}

// The tree shows the row of the bone at the cursor of the text `key`. A press in the viewport does this, as the
// Hierarchy of Unity shows a pick of the Scene. The closed rows over it open, and the tree scrolls to it where it is
// out of view
static void skeletonview_row_revealed(const SkeletonviewCtx *args)
{
    Position cursor = {0ULL, 0ULL};
    if (!EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->key, .cursor = &cursor))
    {
        return;
    }
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    const unsigned int place = EMBED_CALL(r2d_skeleton_fold.revealed, R2dSkeletonEditorCfg, .line = cursor.line + 1ULL);
    const int row = (args->laid->row > 0) ? args->laid->row : 1;
    // the height of the tree is not negative
    const unsigned int held = (unsigned int)(args->laid->tree.height / row);
    const int outside = (place < args->laid->first) || (place >= (args->laid->first + held));
    if ((place != REDDO2D_NONE) && outside)
    {
        args->work->work->scroll = place;
    }
}

// A press on a word of the toolbar picks it, and a press on a word of the mode switch sets the mode. A press on a
// control of the playback uses it. A press on a row of the tree puts the cursor of the text on its statement. The row
// of an animation also makes it the active animation. A press on a bone puts the cursor on its statement too, and in
// setup mode begins its drag. The Dopesheet takes each press on its rows and its ruler
static unsigned int skeletonview_press(const WorkCfg *args)
{
    EMBED_CALL(skeletonview_half_taken, SkeletonviewCtx, .work = args);
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    // a press off the open field closes it with no change
    if ((args->index < R2D_SKELETONVIEW_FIELD) || (args->index >= R2D_SKELETONVIEW_FIELD + R2D_SKELETON_FIELDS))
    {
        EMBED_CALL(r2d_skeleton_field.closed, R2dSkeletonEditorCfg, .key = NULL);
    }
    const unsigned int duplicated =
        EMBED_CALL(skeletonview_duplicate_press, SkeletonviewCtx, .work = args, .shown = &shown);
    if (duplicated != WORK_PASSED)
    {
        return duplicated;
    }
    const unsigned int preferred =
        EMBED_CALL(skeletonview_preferences_press, SkeletonviewCtx, .work = args, .laid = &laid);
    if (preferred != WORK_PASSED)
    {
        return preferred;
    }
    const unsigned int previewed =
        EMBED_CALL(skeletonview_preview_press, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (previewed != WORK_PASSED)
    {
        return previewed;
    }
    const unsigned int filtered = EMBED_CALL(skeletonview_filter_press, SkeletonviewCtx, .work = args);
    if (filtered != WORK_PASSED)
    {
        return filtered;
    }
    if (args->index == R2D_SKELETONVIEW_POSING)
    {
        EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = R2D_SKELETON_TOOL_POSE,
                   .axes = shown.axes);
        return WORK_TAKEN;
    }
    if ((args->index >= R2D_SKELETONVIEW_WORD) && (args->index < R2D_SKELETONVIEW_WORD + R2D_SKELETONVIEW_WORDS))
    {
        const unsigned int word = args->index - R2D_SKELETONVIEW_WORD;
        const int tool = word < R2D_SKELETONVIEW_TOOLS;
        EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = tool ? word : shown.tool,
                   .axes = tool ? shown.axes : word - R2D_SKELETONVIEW_TOOLS);
        return WORK_TAKEN;
    }
    if ((args->index >= R2D_SKELETONVIEW_MODE) && (args->index < R2D_SKELETONVIEW_MODE + R2D_SKELETONVIEW_MODES))
    {
        EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = args->index - R2D_SKELETONVIEW_MODE);
        return WORK_TAKEN;
    }
    if ((args->index >= R2D_SKELETONVIEW_KEYING) && (args->index < R2D_SKELETONVIEW_KEYING + R2D_SKELETONVIEW_TOOLS))
    {
        return EMBED_CALL(r2d_skeleton_key.set, R2dSkeletonEditorCfg, .tool = args->index - R2D_SKELETONVIEW_KEYING)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (args->index == R2D_SKELETONVIEW_AUTO)
    {
        EMBED_CALL(r2d_skeleton_key.automatic, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if ((args->index >= R2D_SKELETONVIEW_CONTROL) &&
        (args->index < R2D_SKELETONVIEW_CONTROL + R2D_SKELETONVIEW_CONTROLS))
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg,
                         .control = args->index - R2D_SKELETONVIEW_CONTROL, .now_ms = clock_milliseconds());
        return WORK_TAKEN;
    }
    if ((args->index >= R2D_SKELETONVIEW_TAB) && (args->index < R2D_SKELETONVIEW_TAB + R2D_SKELETONVIEW_TABS))
    {
        EMBED_CALL(r2d_skeleton_graph.tabbed, R2dSkeletonEditorCfg, .at = args->index - R2D_SKELETONVIEW_TAB);
        return WORK_TAKEN;
    }
    if (args->index == R2D_SKELETONVIEW_PLOTTING)
    {
        EMBED_CALL(r2d_skeleton_graph.framed, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (args->index == R2D_SKELETONVIEW_PLOTTING + 1u)
    {
        EMBED_CALL(r2d_skeleton_graph.automatic, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    const unsigned int strip = EMBED_CALL(skeletonview_strip_press, SkeletonviewCtx, .work = args);
    if (strip != WORK_PASSED)
    {
        return strip;
    }
    const unsigned int property =
        EMBED_CALL(skeletonview_properties_press, SkeletonviewCtx, .work = args, .shown = &shown);
    if (property != WORK_PASSED)
    {
        return property;
    }
    const unsigned int path_tool = EMBED_CALL(skeletonview_paths_press, SkeletonviewCtx, .work = args, .shown = &shown);
    if (path_tool != WORK_PASSED)
    {
        return path_tool;
    }
    const unsigned int sheet =
        (shown.tab == R2D_SKELETON_EDITOR_GRAPH)
            ? EMBED_CALL(skeletonview_graph_press, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
            : EMBED_CALL(skeletonview_sheet_press, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (sheet != WORK_PASSED)
    {
        return sheet;
    }
    if ((args->index >= R2D_SKELETONVIEW_ROW_BUTTONS) &&
        (args->index < (R2D_SKELETONVIEW_ROW_BUTTONS + R2D_SKELETON_EDITOR_TREE_ROWS)))
    {
        return EMBED_CALL(skeletonview_row_button_press, SkeletonviewCtx, .work = args, .shown = &shown,
                          .at = args->index - R2D_SKELETONVIEW_ROW_BUTTONS);
    }
    // an arrow opens and closes the rows under its row, and Alt takes each row under them too, as in Unity
    if ((args->index >= R2D_SKELETONVIEW_ROW_ARROWS) &&
        (args->index < (R2D_SKELETONVIEW_ROW_ARROWS + R2D_SKELETON_EDITOR_TREE_ROWS)))
    {
        EMBED_CALL(r2d_skeleton_fold.turned, R2dSkeletonEditorCfg, .at = args->index - R2D_SKELETONVIEW_ROW_ARROWS,
                   .every = (args->mods & MOD_ALT) != 0u);
        return WORK_TAKEN;
    }
    if ((args->index >= R2D_SKELETONVIEW_ROWS) && (args->index < R2D_SKELETONVIEW_SHEET))
    {
        const unsigned int row = args->index - R2D_SKELETONVIEW_ROWS;
        EMBED_CALL(r2d_skeleton_editor.tree_picked, R2dSkeletonEditorCfg, .at = row);
        // the mode of Add to Skin takes each press on a row
        if (shown.skin_adding != 0u)
        {
            return EMBED_CALL(r2d_skeleton_editor.skin_linked, R2dSkeletonEditorCfg, .key = shown.key) ? WORK_EDITED
                                                                                                       : WORK_TAKEN;
        }
        if ((row >= shown.rows) || (shown.tree[row].line == 0u))
        {
            return WORK_TAKEN;
        }
        (void)EMBED_CALL(r2d_skeleton_editor.animated, R2dSkeletonEditorCfg, .at = row);
        EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = shown.key, .line = shown.tree[row].line);
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key, .line = shown.tree[row].line);
        return WORK_CURSOR;
    }
    // Edit Path takes each press in the viewport, a double press too
    if ((args->index == R2D_SKELETONVIEW_VIEWPORT) && (shown.path_editing != 0u))
    {
        return EMBED_CALL(skeletonview_paths_viewport_press, SkeletonviewCtx, .work = args, .shown = &shown,
                          .laid = &laid);
    }
    // a double press anywhere in the viewport ends the selection of a bone
    if ((args->index == R2D_SKELETONVIEW_VIEWPORT) && (args->clicks >= 2u))
    {
        return EMBED_CALL(skeletonview_deselected, SkeletonviewCtx, .work = args);
    }
    if (args->index != R2D_SKELETONVIEW_VIEWPORT)
    {
        return WORK_TAKEN;
    }
    const unsigned int picked =
        EMBED_CALL(skeletonview_viewport_press, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (picked == WORK_CURSOR)
    {
        EMBED_CALL(skeletonview_row_revealed, SkeletonviewCtx, .work = args, .key = shown.key, .laid = &laid);
    }
    return picked;
}

// The wheel over the tree scrolls its rows, no further than its last row at its foot. The wheel over the rows of the
// Dopesheet scrolls them. The view takes the wheel elsewhere and does nothing
static unsigned int skeletonview_wheel(const WorkCfg *args)
{
    EMBED_CALL(skeletonview_half_taken, SkeletonviewCtx, .work = args);
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    const int graph = shown.tab == R2D_SKELETON_EDITOR_GRAPH;
    if (EMBED_CALL(skeletonview_preview_wheel, SkeletonviewCtx, .work = args, .laid = &laid) ||
        (graph ? EMBED_CALL(skeletonview_graph_wheel, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
               : EMBED_CALL(skeletonview_sheet_wheel, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)) ||
        !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.tree, .x = args->x, .y = args->y))
    {
        return WORK_TAKEN;
    }
    // the rows on show are the tree's height over the height of a row, not negative
    const unsigned int seen = (unsigned int)(laid.tree.height / ((laid.row > 0) ? laid.row : 1));
    const unsigned int most = (shown.seen > seen) ? (shown.seen - seen) : 0u;
    // the scroll and the rows are far fewer than an int counts
    const long long asked = (long long)laid.first + (long long)args->rows;
    // the scroll lies between 0 and `most`, inside an unsigned int
    args->work->scroll = (asked < 0LL) ? 0u : ((asked > (long long)most) ? most : (unsigned int)asked);
    return WORK_TAKEN;
}

// A move of the pointer while a press holds keys or a box goes to the Dopesheet. Where the tab Graph is on show, it
// goes to the Graph. A move while a press holds a bone drags the bone, and its statement takes its new values
static unsigned int skeletonview_moved(const WorkCfg *args)
{
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    if (EMBED_CALL(skeletonview_preferences_dragged, SkeletonviewCtx, .work = args, .shown = &shown) ||
        EMBED_CALL(skeletonview_bones_swept, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid) ||
        EMBED_CALL(skeletonview_preview_dragged, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid) ||
        EMBED_CALL(skeletonview_graph_dragged, SkeletonviewCtx, .work = args, .laid = &laid) ||
        EMBED_CALL(skeletonview_sheet_dragged, SkeletonviewCtx, .work = args, .laid = &laid))
    {
        return WORK_TAKEN;
    }
    if (shown.graph_favoring)
    {
        return EMBED_CALL(r2d_skeleton_favor.moved, R2dSkeletonEditorCfg,
                          .x = EMBED_CALL(skeletonview_favor_place, SkeletonviewCtx, .work = args, .laid = &laid))
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    const unsigned int sheet =
        (shown.tab == R2D_SKELETON_EDITOR_GRAPH)
            ? EMBED_CALL(skeletonview_plot_moved, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
            : EMBED_CALL(skeletonview_sheet_swept, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (sheet != WORK_PASSED)
    {
        return sheet;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args, .laid = &laid);
    // Alt of Spine moves a handle alone, and Shift keeps its angle
    const unsigned int keep = (((args->mods & MOD_ALT) != 0u) ? REDDO2D_EDIT_ALONE : 0u) |
                              (((args->mods & MOD_SHIFT) != 0u) ? REDDO2D_EDIT_ANGLE : 0u);
    return EMBED_CALL(r2d_skeleton_editor.dragged, R2dSkeletonEditorCfg, .key = shown.key, .x = place.x, .y = place.y,
                      .grip = place.grip, .keep = keep)
               ? WORK_EDITED
               : WORK_TAKEN;
}

// A press of the right button on the plot of the Graph holds the plot for a drag, as Spine pans the Graph. On the
// Dopesheet it holds the columns and the rows for a drag. On the filter button it turns the filters on or off. In
// Edit Path, it changes the tool.
// Elsewhere the view passes it
static unsigned int skeletonview_right_press(const WorkCfg *args)
{
    if (args->index == R2D_SKELETONVIEW_FILTERING)
    {
        EMBED_CALL(r2d_skeleton_filter.turned, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_half_taken, SkeletonviewCtx, .work = args);
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    const unsigned int previewed =
        EMBED_CALL(skeletonview_preview_right_press, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (previewed != WORK_PASSED)
    {
        return previewed;
    }
    // in Edit Path, a right press in the viewport changes the tool, as in Spine
    if ((args->index == R2D_SKELETONVIEW_VIEWPORT) && (shown.path_editing != 0u))
    {
        EMBED_CALL(r2d_skeleton_paths.switched, R2dSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    return (shown.tab == R2D_SKELETON_EDITOR_GRAPH)
               ? EMBED_CALL(skeletonview_graph_right_press, SkeletonviewCtx, .work = args, .laid = &laid)
               : EMBED_CALL(skeletonview_sheet_right_press, SkeletonviewCtx, .work = args, .laid = &laid);
}

static void skeletonview_released(const WorkCfg *args)
{
    (void)args;
    EMBED_CALL(r2d_skeleton_editor.released, R2dSkeletonEditorCfg, .now_ms = clock_milliseconds());
}

const WorkTable r2d_skeletonview_table = {
    .name = "skeleton",
    .draw = skeletonview_drawn,
    .hit = skeletonview_hit,
    .press = skeletonview_press,
    .wheel = skeletonview_wheel,
    .key = skeletonview_key,
    .text = skeletonview_text_typed,
    .moved = skeletonview_moved,
    .released = skeletonview_released,
    .right_press = skeletonview_right_press,
};
