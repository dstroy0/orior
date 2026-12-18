// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview.c: the skeleton editor over the editor from the CLI's model, its layout and its input. Each hook lays
// the view out once from the rectangle, the zoom and what the model shows. A place of the viewport goes to the model in
// the units of the pose, one unit to a pixel of the frame
#include "skeletonview_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"

// the words of the toolbar, as the main toolbar of Spine names its tools and its axes
const char *const gui_skeletonview_words[GUI_SKELETONVIEW_WORDS] = {"Rotate", "Translate", "Scale", "Shear",
                                                                    "Local",  "Parent",    "World"};
// the words of the mode switch, as Spine names its modes
const char *const gui_skeletonview_modes[GUI_SKELETONVIEW_MODES] = {"Setup", "Animate"};
// the word of Auto Key, as Spine names it
const char gui_skeletonview_auto[] = "Auto Key";
// the icons of the controls of the playback, in the order of CLI_SKELETON_EDITOR_FIRST and on
const char *const gui_skeletonview_icons[GUI_SKELETONVIEW_CONTROLS] = {"first", "previous", "reverse", "play",
                                                                       "next",  "last",     "refresh"};
// the words of the tabs of the foot, and the words of the Graph, as Spine names them
const char *const gui_skeletonview_tabs[GUI_SKELETONVIEW_TABS] = {"Dopesheet", "Graph"};
const char *const gui_skeletonview_plot_words[GUI_SKELETONVIEW_PLOT_WORDS] = {"Frame", "Auto"};
// the curve buttons of the Graph, as Spine names its curves, in the order of REDDO2D_CURVE_*
const char *const gui_skeletonview_curve_words[GUI_SKELETONVIEW_CURVE_WORDS] = {"Linear", "Stepped", "Bezier"};
// the preset buttons of the Graph, as Spine names them, in the order of REDDO2D_DOPESHEET_AUTOMATIC and on
const char *const gui_skeletonview_handle_words[GUI_SKELETONVIEW_HANDLE_WORDS] = {"Value", "Shape"};
const char *const gui_skeletonview_snap_words[GUI_SKELETONVIEW_SNAP_WORDS] = {"Left/right", "Up/down", "Snapping"};
const char *const gui_skeletonview_preset_words[GUI_SKELETONVIEW_PRESET_WORDS] = {"Automatic", "Separate", "Flat",
                                                                                  "Bounce",    "Ease out", "Ease in"};

// The box of the frame in the viewport, at the largest whole zoom that fits and GUI_SKELETONVIEW_ZOOM at most. A frame
// larger than the viewport shrinks to fit it
EMBED_INLINE void skeletonview_boxed(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const CliSheetHead *const head = args->shown->head;
    laid->box = (Rect){0, 0, 0, 0};
    laid->units = 1.0f;
    if ((head->puts == 0ULL) || (head->refusal_length != 0u) || (args->shown->frame->width == 0u) ||
        (head->width == 0u) || (head->height == 0u))
    {
        return;
    }
    const Rect room = laid->viewport;
    const int most =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = GUI_SKELETONVIEW_ZOOM);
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

// the width of the word `text` with its padding at each side
EMBED_INLINE int skeletonview_word_width(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const float wide =
        (work->glyphs != NULL)
            ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = work->glyphs, .face = FACE_HEAD,
                         .size = EMBED_CALL(skeletonview_size, SkeletonviewCtx, .work = work), .text = args->text,
                         .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = args->text))
            : 0.0f;
    // a word's width is a few dozen pixels, far inside an int
    return (int)arith_ceil_f32(wide) + (2 * pad);
}

// The words of the toolbar and of the mode switch laid out in a row. In animate mode a square key button follows each
// tool, and Auto Key follows the axes. The controls of the playback are squares in a row at the left of the
// Dopesheet. Each of those is empty in setup mode
EMBED_INLINE void skeletonview_rows_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GAP);
    const int high = bar - (2 * gap);
    const int animate = args->shown->mode == CLI_SKELETON_EDITOR_ANIMATE;
    const int button = animate ? high : 0;
    int x = laid->bar.x + pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_WORDS; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = gui_skeletonview_words[at]);
        laid->words[at] = (Rect){x, laid->bar.y + gap, width, high};
        x += width;
        const int tool = at < GUI_SKELETONVIEW_TOOLS;
        if (tool)
        {
            laid->keying[at] = (Rect){x, laid->bar.y + gap, button, button};
            x += button;
        }
        // the axes stand apart from the tools by a word's padding more
        x += gap + ((at + 1u == GUI_SKELETONVIEW_TOOLS) ? (2 * pad) : 0);
    }
    const int automatic =
        animate ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = gui_skeletonview_auto) : 0;
    laid->automatic = (Rect){x + (2 * pad), laid->bar.y + gap, automatic, animate ? high : 0};
    x = laid->viewport.x + pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_MODES; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = gui_skeletonview_modes[at]);
        laid->modes[at] = (Rect){x, laid->viewport.y + gap, width, high};
        x += width;
    }
    const int side = (laid->sheet.height != 0) ? high : 0;
    x = laid->sheet.x + pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_CONTROLS; at += 1u)
    {
        laid->controls[at] = (Rect){x, laid->sheet.y + gap, side, side};
        x += side + gap;
    }
    // the tabs stand at the right of the strip of the controls, and Frame and Auto of the Graph before them
    const int graph = (side != 0) && (args->shown->tab == CLI_SKELETON_EDITOR_GRAPH);
    x = laid->sheet.x + laid->sheet.width - pad;
    for (unsigned int at = GUI_SKELETONVIEW_TABS; at > 0u; at -= 1u)
    {
        const int width = (side != 0) ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                                   .text = gui_skeletonview_tabs[at - 1u])
                                      : 0;
        x -= width;
        laid->tabs[at - 1u] = (Rect){x, laid->sheet.y + gap, width, side};
    }
    x -= 2 * pad;
    for (unsigned int at = GUI_SKELETONVIEW_PLOT_WORDS; at > 0u; at -= 1u)
    {
        const int width = graph ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                             .text = gui_skeletonview_plot_words[at - 1u])
                                : 0;
        x -= width;
        laid->plotting[at - 1u] = (Rect){x, laid->sheet.y + gap, width, graph ? side : 0};
    }
    // the curve buttons stand in the strip at the foot of the Graph, from its left
    const int footed = laid->foot.height >= bar;
    x = laid->foot.x + pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_CURVE_WORDS; at += 1u)
    {
        const int width = footed ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                              .text = gui_skeletonview_curve_words[at])
                                 : 0;
        laid->curving[at] = (Rect){x, laid->foot.y + gap, width, footed ? high : 0};
        x += width;
    }
    // the preset buttons follow the curve buttons, after a gap
    x += 2 * pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_PRESET_WORDS; at += 1u)
    {
        const int width = footed ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                              .text = gui_skeletonview_preset_words[at])
                                 : 0;
        laid->shaping[at] = (Rect){x, laid->foot.y + gap, width, footed ? high : 0};
        x += width;
    }
    // the axes buttons and Snapping follow the preset buttons, after a gap
    x += 2 * pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_SNAP_WORDS; at += 1u)
    {
        const int width = footed ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                              .text = gui_skeletonview_snap_words[at])
                                 : 0;
        laid->snapping[at] = (Rect){x, laid->foot.y + gap, width, footed ? high : 0};
        x += width;
    }
    // the handle modes follow Snapping, after a gap
    x += 2 * pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_HANDLE_WORDS; at += 1u)
    {
        const int width = footed ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work,
                                              .text = gui_skeletonview_handle_words[at])
                                 : 0;
        laid->handling[at] = (Rect){x, laid->foot.y + gap, width, footed ? high : 0};
        x += width;
    }
}

// The view laid out from the rectangle of the work, the zoom and what the model shows. The tree takes the right, the
// Dopesheet takes the foot in animate mode, and the toolbar stands over it
EMBED_INLINE void skeletonview_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const Rect rect = work->rect;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_BAR);
    const int tree = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_TREE);
    // the tree takes half of a narrow view at most
    const int side = (rect.width > (2 * tree)) ? tree : (rect.width / 2);
    const int left = rect.width - side;
    laid->tree = (Rect){rect.x + left, rect.y, side, rect.height};
    laid->row = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_ROW);
    laid->first = (work->work != NULL) ? work->work->scroll : work->work_read->scroll;
    const int tall =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_SHEET_HEIGHT);
    // the Dopesheet takes half of a short view at most
    const int sheet = (args->shown->mode == CLI_SKELETON_EDITOR_ANIMATE)
                          ? ((rect.height > (2 * tall)) ? tall : (rect.height / 2))
                          : 0;
    laid->sheet = (Rect){rect.x, rect.y + rect.height - sheet, left, sheet};
    laid->bar = (Rect){rect.x, laid->sheet.y - bar, left, bar};
    laid->viewport = (Rect){rect.x, rect.y, left, rect.height - sheet - bar};
    EMBED_CALL(skeletonview_sheet_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_rows_laid, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
    EMBED_CALL(skeletonview_boxed, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
}

void skeletonview_read(const SkeletonviewCtx *args)
{
    EMBED_CALL(cli_skeleton_editor.view, CliSkeletonEditorCfg, .shown_out = args->shown_out);
    EMBED_CALL(skeletonview_laid, SkeletonviewCtx, .work = args->work, .shown = args->shown_out,
               .laid_out = args->laid_out);
}

static int skeletonview_hit(const WorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    // a press on the tree is on the row under it, or past the last row where none is
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.tree, .x = args->x, .y = args->y))
    {
        // the place is inside the tree, and the row under it is not negative
        const unsigned int row = laid.first + (unsigned int)((args->y - laid.tree.y) / ((laid.row > 0) ? laid.row : 1));
        *args->index_out = GUI_SKELETONVIEW_ROWS + ((row < shown.rows) ? row : shown.rows);
        return 1;
    }
    // the parts that a press finds, with the number of the first of each
    const struct
    {
        const Rect *rects;
        unsigned int count;
        unsigned int first;
    } parts[11] = {{laid.words, GUI_SKELETONVIEW_WORDS, GUI_SKELETONVIEW_WORD},
                   {laid.modes, GUI_SKELETONVIEW_MODES, GUI_SKELETONVIEW_MODE},
                   {laid.keying, GUI_SKELETONVIEW_TOOLS, GUI_SKELETONVIEW_KEYING},
                   {&laid.automatic, 1u, GUI_SKELETONVIEW_AUTO},
                   {laid.controls, GUI_SKELETONVIEW_CONTROLS, GUI_SKELETONVIEW_CONTROL},
                   {laid.tabs, GUI_SKELETONVIEW_TABS, GUI_SKELETONVIEW_TAB},
                   {laid.plotting, GUI_SKELETONVIEW_PLOT_WORDS, GUI_SKELETONVIEW_PLOTTING},
                   {laid.curving, GUI_SKELETONVIEW_CURVE_WORDS, GUI_SKELETONVIEW_CURVING},
                   {laid.shaping, GUI_SKELETONVIEW_PRESET_WORDS, GUI_SKELETONVIEW_SHAPING},
                   {laid.snapping, GUI_SKELETONVIEW_SNAP_WORDS, GUI_SKELETONVIEW_SNAPPING},
                   {laid.handling, GUI_SKELETONVIEW_HANDLE_WORDS, GUI_SKELETONVIEW_HANDLING}};
    for (unsigned int part = 0u; part < 11u; part += 1u)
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
    const int graph = shown.tab == CLI_SKELETON_EDITOR_GRAPH;
    if (graph ? EMBED_CALL(skeletonview_graph_hit, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
              : EMBED_CALL(skeletonview_sheet_hit, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid))
    {
        return 1;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.viewport, .x = args->x, .y = args->y))
    {
        *args->index_out = GUI_SKELETONVIEW_VIEWPORT;
        return 1;
    }
    return 0;
}

// The place x, y of the view in the units of the pose, and the reach of a press in those units
typedef struct
{
    float x;
    float y;
    float grip;
} SkeletonviewPlace;

EMBED_INLINE SkeletonviewPlace skeletonview_place(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const float units = (laid->units > 0.0f) ? laid->units : 1.0f;
    // a place in the view and a reach are a few thousand pixels, far inside a float
    return (SkeletonviewPlace){
        (float)(work->x - laid->box.x) / units, (float)(work->y - laid->box.y) / units,
        (float)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GRIP) / units};
}

// the cursor of the text of the view `key` put on the line `line`, from 1
EMBED_INLINE void skeletonview_cursor_put(const SkeletonviewCtx *args)
{
    const ViewInput placed = {.type = VIEW_POSITION, .row = args->line - 1ULL, .column = 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &placed, .err_msg = &err_msg);
}

// A press on a word of the toolbar picks it, and a press on a word of the mode switch sets the mode. A press on a
// control of the playback uses it. A press on a row of the tree puts the cursor of the text on its statement. The row
// of an animation also makes it the active animation. A press on a bone puts the cursor on its statement too, and in
// setup mode begins its drag. The Dopesheet takes each press on its rows and its ruler
static unsigned int skeletonview_press(const WorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    if ((args->index >= GUI_SKELETONVIEW_WORD) && (args->index < GUI_SKELETONVIEW_WORD + GUI_SKELETONVIEW_WORDS))
    {
        const unsigned int word = args->index - GUI_SKELETONVIEW_WORD;
        const int tool = word < GUI_SKELETONVIEW_TOOLS;
        EMBED_CALL(cli_skeleton_editor.picked, CliSkeletonEditorCfg, .tool = tool ? word : shown.tool,
                   .axes = tool ? shown.axes : word - GUI_SKELETONVIEW_TOOLS);
        return WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_MODE) && (args->index < GUI_SKELETONVIEW_MODE + GUI_SKELETONVIEW_MODES))
    {
        EMBED_CALL(cli_skeleton_editor.moded, CliSkeletonEditorCfg, .mode = args->index - GUI_SKELETONVIEW_MODE);
        return WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_KEYING) && (args->index < GUI_SKELETONVIEW_KEYING + GUI_SKELETONVIEW_TOOLS))
    {
        return EMBED_CALL(cli_skeleton_key.set, CliSkeletonEditorCfg, .tool = args->index - GUI_SKELETONVIEW_KEYING)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (args->index == GUI_SKELETONVIEW_AUTO)
    {
        EMBED_CALL(cli_skeleton_key.automatic, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_CONTROL) &&
        (args->index < GUI_SKELETONVIEW_CONTROL + GUI_SKELETONVIEW_CONTROLS))
    {
        (void)EMBED_CALL(cli_skeleton_editor.played, CliSkeletonEditorCfg,
                         .control = args->index - GUI_SKELETONVIEW_CONTROL, .now_ms = clock_milliseconds());
        return WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_TAB) && (args->index < GUI_SKELETONVIEW_TAB + GUI_SKELETONVIEW_TABS))
    {
        EMBED_CALL(cli_skeleton_graph.tabbed, CliSkeletonEditorCfg, .at = args->index - GUI_SKELETONVIEW_TAB);
        return WORK_TAKEN;
    }
    if (args->index == GUI_SKELETONVIEW_PLOTTING)
    {
        EMBED_CALL(cli_skeleton_graph.framed, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if (args->index == GUI_SKELETONVIEW_PLOTTING + 1u)
    {
        EMBED_CALL(cli_skeleton_graph.automatic, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_CURVING) &&
        (args->index < GUI_SKELETONVIEW_CURVING + GUI_SKELETONVIEW_CURVE_WORDS))
    {
        return EMBED_CALL(cli_skeleton_graph.curved, CliSkeletonEditorCfg,
                          .curve = args->index - GUI_SKELETONVIEW_CURVING)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_SHAPING) &&
        (args->index < GUI_SKELETONVIEW_SHAPING + GUI_SKELETONVIEW_PRESET_WORDS))
    {
        return EMBED_CALL(cli_skeleton_graph.shaped, CliSkeletonEditorCfg,
                          .preset = args->index - GUI_SKELETONVIEW_SHAPING)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_SNAPPING) &&
        (args->index < GUI_SKELETONVIEW_SNAPPING + GUI_SKELETONVIEW_SNAP_WORDS - 1u))
    {
        EMBED_CALL(cli_skeleton_graph.axis_turned, CliSkeletonEditorCfg, .at = args->index - GUI_SKELETONVIEW_SNAPPING);
        return WORK_TAKEN;
    }
    if ((args->index >= GUI_SKELETONVIEW_HANDLING) &&
        (args->index < GUI_SKELETONVIEW_HANDLING + GUI_SKELETONVIEW_HANDLE_WORDS))
    {
        EMBED_CALL(cli_skeleton_graph.handle_moded, CliSkeletonEditorCfg,
                   .at = args->index - GUI_SKELETONVIEW_HANDLING);
        return WORK_TAKEN;
    }
    if (args->index == GUI_SKELETONVIEW_SNAPPING + GUI_SKELETONVIEW_SNAP_WORDS - 1u)
    {
        EMBED_CALL(cli_skeleton_graph.snapping_turned, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    const unsigned int sheet =
        (shown.tab == CLI_SKELETON_EDITOR_GRAPH)
            ? EMBED_CALL(skeletonview_graph_press, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
            : EMBED_CALL(skeletonview_sheet_press, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (sheet != WORK_PASSED)
    {
        return sheet;
    }
    if ((args->index >= GUI_SKELETONVIEW_ROWS) && (args->index < GUI_SKELETONVIEW_SHEET))
    {
        const unsigned int row = args->index - GUI_SKELETONVIEW_ROWS;
        if ((row >= shown.rows) || (shown.tree[row].line == 0u))
        {
            return WORK_TAKEN;
        }
        (void)EMBED_CALL(cli_skeleton_editor.animated, CliSkeletonEditorCfg, .at = row);
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key, .line = shown.tree[row].line);
        return WORK_CURSOR;
    }
    if ((args->index != GUI_SKELETONVIEW_VIEWPORT) ||
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid.box))
    {
        return WORK_TAKEN;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args, .laid = &laid);
    const unsigned long long line =
        EMBED_CALL(cli_skeleton_editor.press, CliSkeletonEditorCfg, .x = place.x, .y = place.y, .grip = place.grip);
    if (line == 0ULL)
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key, .line = line);
    (void)EMBED_CALL(cli_skeleton_editor.grabbed, CliSkeletonEditorCfg, .key = shown.key, .line = line - 1ULL,
                     .x = place.x, .y = place.y);
    return WORK_CURSOR;
}

// The wheel over the tree scrolls its rows, no further than its last row at its foot. The wheel over the rows of the
// Dopesheet scrolls them. The view takes the wheel elsewhere and does nothing
static unsigned int skeletonview_wheel(const WorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    const int graph = shown.tab == CLI_SKELETON_EDITOR_GRAPH;
    if ((graph ? EMBED_CALL(skeletonview_graph_wheel, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
               : EMBED_CALL(skeletonview_sheet_wheel, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)) ||
        !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid.tree, .x = args->x, .y = args->y))
    {
        return WORK_TAKEN;
    }
    // the rows on show are the tree's height over the height of a row, not negative
    const unsigned int seen = (unsigned int)(laid.tree.height / ((laid.row > 0) ? laid.row : 1));
    const unsigned int most = (shown.rows > seen) ? (shown.rows - seen) : 0u;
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
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    if (EMBED_CALL(skeletonview_graph_dragged, SkeletonviewCtx, .work = args, .laid = &laid))
    {
        return WORK_TAKEN;
    }
    const unsigned int sheet =
        (shown.tab == CLI_SKELETON_EDITOR_GRAPH)
            ? EMBED_CALL(skeletonview_plot_moved, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid)
            : EMBED_CALL(skeletonview_sheet_swept, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (sheet != WORK_PASSED)
    {
        return sheet;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args, .laid = &laid);
    return EMBED_CALL(cli_skeleton_editor.dragged, CliSkeletonEditorCfg, .key = shown.key, .x = place.x, .y = place.y,
                      .grip = place.grip)
               ? WORK_EDITED
               : WORK_TAKEN;
}

// A press of the right button on the plot of the Graph holds the plot for a drag, as Spine pans the Graph. Elsewhere
// the view passes it
static unsigned int skeletonview_right_press(const WorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    return (shown.tab == CLI_SKELETON_EDITOR_GRAPH)
               ? EMBED_CALL(skeletonview_graph_right_press, SkeletonviewCtx, .work = args, .laid = &laid)
               : WORK_PASSED;
}

static void skeletonview_released(const WorkCfg *args)
{
    (void)args;
    EMBED_CALL(cli_skeleton_editor.released, CliSkeletonEditorCfg, .key = NULL);
}

// Delete and Backspace delete the selected keys of the Dopesheet, and Ctrl+A selects its keys. The other keys that edit
// a text do nothing, with the text under the view kept as it is. Escape stays over the view, and each other key
// passes on
static unsigned int skeletonview_key(const WorkCfg *args)
{
    const int removes = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Delete", .cap = 16ULL}) ||
                        cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL});
    if (removes)
    {
        return EMBED_CALL(cli_skeleton_sheet.deleted, CliSkeletonEditorCfg, .at = CLI_SKELETON_EDITOR_SHEET_KEYS)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Mod+A", .cap = 16ULL}))
    {
        EMBED_CALL(cli_skeleton_sheet.all, CliSkeletonEditorCfg, .key = NULL);
        return WORK_TAKEN;
    }
    static const char *const s_edits[6] = {"Backspace", "Delete", "Enter", "Tab", "Shift+Tab", "Escape"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_edits[at], .cap = 16ULL}))
        {
            return WORK_TAKEN;
        }
    }
    return WORK_PASSED;
}

// K keys each change that no key holds, as the hotkey of Spine does. The view takes other typed text and does nothing,
// with the text under the view kept as it is
static unsigned int skeletonview_text_typed(const WorkCfg *args)
{
    const int keys = (args->length == 1ULL) && ((args->text[0] == 'k') || (args->text[0] == 'K'));
    return (keys && EMBED_CALL(cli_skeleton_key.changes, CliSkeletonEditorCfg, .key = NULL)) ? WORK_EDITED : WORK_TAKEN;
}

const WorkTable gui_skeletonview_table = {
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
