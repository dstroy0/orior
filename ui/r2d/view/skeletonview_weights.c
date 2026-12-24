// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_weights.c: the floating Weights pane of the skeleton view, as the Weights view of Spine. Its title and a
// close mark stand in its top row, and the bones list under them. The actions follow in two rows: Bind, Remove, Auto,
// Smooth, Prune, Weld, Swap and Update.
//
// Each bone of the list has its color, its name, and its weight on the selected vertices. The weight is `*` where the
// vertices differ. The name of a bone with weights is bright. A press on the color locks the bone, and a lock then
// stands on it.
//
// A drag of a name moves the bone in the list. A right press on a bone selects it in the tree.
//
// Prune shows its two sliders and the count of the weights that go. Weld shows All and `Overlapping`, and the next
// press on an attachment then gives the weights.
//
// The foot of the pane has the settings of the Weights tool (skeletonview_weights_tool.c). They are the checks Pies,
// Overlay and Selected, and the modes Direct, Add, Remove and Replace. Direct has the slider Weight, and each brush has
// Strength, Size and Feather
#include "skeletonview_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/reddo/reddo2d/edit_weights.h"
#include "../../../includes/window/input_event.h"

// the width of the pane at the scale 1, the actions in one row, and the colors of the bones
#define WEIGHTS_WIDTH 288
#define WEIGHTS_ACROSS 4u
#define WEIGHTS_COLORS 12u

static const char s_weights_title[] = "Weights";
// the words of the pane, as Spine names them: the actions, the options of Weld and of Prune, and the sliders
static const char *const s_weights_words[R2D_SKELETON_WEIGHTS_ACTIONS] = {"Bind",  "Remove", "Auto", "Smooth",
                                                                          "Prune", "Weld",   "Swap", "Update"};
static const char *const s_weights_welds[2] = {"All", "Overlapping"};
static const char *const s_weights_prunes[2] = {"OK", "Cancel"};
static const char *const s_weights_sliders[R2D_SKELETON_WEIGHTS_SLIDERS] = {"Bones",    "Threshold", "Weight",
                                                                            "Strength", "Size",      "Feather"};
static const char *const s_weights_checks[R2D_SKELETON_WEIGHTS_CHECKS] = {"Pies", "Overlay", "Selected"};
static const char *const s_weights_brushes[R2D_SKELETON_WEIGHTS_BRUSHES] = {"Direct", "Add", "Remove", "Replace"};
_Static_assert((REDDO2D_WELD_ALL == 0u) && (REDDO2D_WELD_OVERLAPPING == 1u),
               "skeletonview_weights.c: the words of Weld stand in the order of its choices");

// the color of the bone `at` of the list is the color `at`, and the colors go round
static const Color s_weights_colors[WEIGHTS_COLORS] = {0xffe6194bu, 0xff3cb44bu, 0xff4363d8u, 0xffffe119u,
                                                       0xfff58231u, 0xff46f0f0u, 0xfff032e6u, 0xffbcf60cu,
                                                       0xff911eb4u, 0xff008080u, 0xfffabebeu, 0xff9a6324u};

// A drag of a bone of the list. It holds whether a press on a name is down, the bone of the press, and the bone under
// the pointer, REDDO2D_NONE for none
typedef struct
{
    int held;
    unsigned int from;
    unsigned int over;
} SkeletonviewWeightsDrag;

static SkeletonviewWeightsDrag s_weights_drag;

Color skeletonview_weights_color(unsigned int bone)
{
    return s_weights_colors[bone % WEIGHTS_COLORS];
}

void skeletonview_weights_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    Rect *const parts = laid->weights_parts;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_WEIGHTS_PARTS; at += 1u)
    {
        parts[at] = (Rect){0, 0, 0, 0};
    }
    if (!weights->open)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int width = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = WEIGHTS_WIDTH);
    const int high = bar - (2 * gap);
    const int prunes = weights->options == R2D_SKELETON_WEIGHTS_PRUNE;
    const int welds = weights->options == R2D_SKELETON_WEIGHTS_WELD;
    const int list = (int)R2D_SKELETON_WEIGHTS_ROWS;
    const int actions = (int)(R2D_SKELETON_WEIGHTS_ACTIONS / WEIGHTS_ACROSS);
    const int sliders = prunes ? (int)R2D_SKELETON_WEIGHTS_WEIGHT : 0;
    const int options = (prunes || welds) ? 1 : 0;
    const int direct = weights->brush == R2D_SKELETON_WEIGHTS_DIRECT;
    // Direct has one slider, and a brush has three. The checks and the modes take a row each
    const int settings = direct ? 1 : 3;
    const int height = (2 * pad) + ((3 + list + actions + sliders + options + settings) * high) + (3 * gap);
    const Rect view = work->rect;
    const Rect port = laid->viewport;
    // a place of the pane is a few thousand pixels, far inside a float and an int
    const int wanted_x = weights->placed ? (view.x + (int)weights->place[0]) : (port.x + port.width - width - pad);
    const int wanted_y = weights->placed ? (view.y + (int)weights->place[1]) : (port.y + bar);
    const int right = view.x + view.width - width;
    const int foot = view.y + view.height - height;
    const int x = (wanted_x > right) ? right : ((wanted_x < view.x) ? view.x : wanted_x);
    const int y = (wanted_y > foot) ? foot : ((wanted_y < view.y) ? view.y : wanted_y);
    const int inner = width - (2 * pad);
    parts[0] = (Rect){x, y, width, height};
    parts[1] = (Rect){x + pad, y + pad, inner - high, high};
    parts[2] = (Rect){x + width - pad - high, y + pad, high, high};
    const int listed = y + pad + high + gap;
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_ROWS; at += 1u)
    {
        // a row of the list is one of a few, far inside an int
        const int down = listed + ((int)at * high);
        const int shows = at < weights->rows;
        parts[R2D_SKELETONVIEW_WEIGHTS_COLOR + at] = shows ? (Rect){x + pad, down, high, high} : (Rect){0, 0, 0, 0};
        parts[R2D_SKELETONVIEW_WEIGHTS_LIST + at] =
            shows ? (Rect){x + pad + high, down, inner - high, high} : (Rect){0, 0, 0, 0};
    }
    const int acting = listed + (list * high) + gap;
    const int across = inner / (int)WEIGHTS_ACROSS;
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_ACTIONS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_WEIGHTS_ACTION + at] =
            (Rect){x + pad + ((int)(at % WEIGHTS_ACROSS) * across), acting + ((int)(at / WEIGHTS_ACROSS) * high),
                   across, high};
    }
    const int lower = acting + (actions * high);
    for (unsigned int at = 0u; prunes && (at < R2D_SKELETON_WEIGHTS_WEIGHT); at += 1u)
    {
        parts[R2D_SKELETONVIEW_WEIGHTS_SLIDER + at] = (Rect){x + pad, lower + ((int)at * high), inner, high};
    }
    const int tooled = lower + ((sliders + options) * high) + gap;
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_CHECKS; at += 1u)
    {
        parts[R2D_SKELETONVIEW_WEIGHTS_CHECK + at] = (Rect){x + pad + ((int)at * across), tooled, across, high};
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_BRUSHES; at += 1u)
    {
        parts[R2D_SKELETONVIEW_WEIGHTS_BRUSH + at] = (Rect){x + pad + ((int)at * across), tooled + high, across, high};
    }
    const unsigned int setting = direct ? R2D_SKELETON_WEIGHTS_WEIGHT : R2D_SKELETON_WEIGHTS_STRENGTH;
    for (int at = 0; at < settings; at += 1)
    {
        // the place of a setting is one of three, not negative
        parts[R2D_SKELETONVIEW_WEIGHTS_SLIDER + setting + (unsigned int)at] =
            (Rect){x + pad, tooled + ((2 + at) * high), inner, high};
    }
    for (unsigned int at = 0u; (options != 0) && (at < 2u); at += 1u)
    {
        // the count of the weights that go stands at the left of the two options of Prune
        parts[R2D_SKELETONVIEW_WEIGHTS_OPTION + at] =
            (Rect){x + pad + ((2 + (int)at) * across), lower + (sliders * high), across, high};
    }
}

int skeletonview_weights_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect *const parts = args->laid->weights_parts;
    // a part of the pane stands over its ground, and so the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_WEIGHTS_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = parts[at - 1u], .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_WEIGHTS + at - 1u;
            return 1;
        }
    }
    return 0;
}

// the slider `at` put at the place of the pointer. 1 where the text changed
static int weights_slider_put(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->weights_parts[R2D_SKELETONVIEW_WEIGHTS_SLIDER + args->at];
    return EMBED_CALL(r2d_skeleton_weights.slid, R2dSkeletonEditorCfg, .key = args->shown->key, .at = args->at,
                      .place = skeletonview_slider_share(rect, args->work->x));
}

unsigned int skeletonview_weights_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    const unsigned int part = work->index - R2D_SKELETONVIEW_WEIGHTS;
    s_weights_drag.held = 0;
    if ((work->index < R2D_SKELETONVIEW_WEIGHTS) || (part >= R2D_SKELETONVIEW_WEIGHTS_PARTS))
    {
        return WORK_PASSED;
    }
    const char *const key = args->shown->key;
    int changed = 0;
    if (part >= R2D_SKELETONVIEW_WEIGHTS_BRUSH)
    {
        EMBED_CALL(r2d_skeleton_weights.moded, R2dSkeletonEditorCfg, .at = part - R2D_SKELETONVIEW_WEIGHTS_BRUSH);
    }
    else if (part >= R2D_SKELETONVIEW_WEIGHTS_CHECK)
    {
        EMBED_CALL(r2d_skeleton_weights.checked, R2dSkeletonEditorCfg, .at = part - R2D_SKELETONVIEW_WEIGHTS_CHECK);
    }
    else if (part >= R2D_SKELETONVIEW_WEIGHTS_SLIDER)
    {
        changed = EMBED_CALL(weights_slider_put, SkeletonviewCtx, .work = work, .shown = args->shown,
                             .laid = args->laid, .at = part - R2D_SKELETONVIEW_WEIGHTS_SLIDER);
    }
    else if (part >= R2D_SKELETONVIEW_WEIGHTS_OPTION)
    {
        changed = EMBED_CALL(r2d_skeleton_weights.opted, R2dSkeletonEditorCfg, .key = key,
                             .at = part - R2D_SKELETONVIEW_WEIGHTS_OPTION);
    }
    else if (part >= R2D_SKELETONVIEW_WEIGHTS_ACTION)
    {
        changed = EMBED_CALL(r2d_skeleton_weights.acted, R2dSkeletonEditorCfg, .key = key,
                             .at = part - R2D_SKELETONVIEW_WEIGHTS_ACTION);
    }
    else if (part >= R2D_SKELETONVIEW_WEIGHTS_COLOR)
    {
        EMBED_CALL(r2d_skeleton_weights.locked, R2dSkeletonEditorCfg,
                   .at = weights->first + part - R2D_SKELETONVIEW_WEIGHTS_COLOR);
    }
    else if (part >= R2D_SKELETONVIEW_WEIGHTS_LIST)
    {
        const unsigned int bone = weights->first + part - R2D_SKELETONVIEW_WEIGHTS_LIST;
        const int adds = (work->mods & (MOD_CONTROL | MOD_SHIFT)) != 0u;
        EMBED_CALL(r2d_skeleton_weights.picked, R2dSkeletonEditorCfg, .at = bone, .adds = adds);
        s_weights_drag = (SkeletonviewWeightsDrag){.held = !adds, .from = bone, .over = REDDO2D_NONE};
    }
    else if (part == 2u)
    {
        EMBED_CALL(r2d_skeleton_weights.turned, R2dSkeletonEditorCfg, .key = NULL);
    }
    else if (part == 1u)
    {
        const Rect pane = args->laid->weights_parts[0];
        // the grip is the place of the press in the pane, a few hundred pixels at most
        EMBED_CALL(r2d_skeleton_weights.held, R2dSkeletonEditorCfg, .x = (float)(work->x - pane.x),
                   .y = (float)(work->y - pane.y));
    }
    return changed ? WORK_EDITED : WORK_TAKEN;
}

void skeletonview_weights_line_shown(const SkeletonviewCtx *args)
{
    EMBED_CALL(r2d_skeleton_bones.cleared, R2dSkeletonEditorCfg, .key = NULL);
    (void)EMBED_CALL(r2d_skeleton_bones.picked, R2dSkeletonEditorCfg, .line = args->line);
    EMBED_CALL(skeletonview_line_picked, SkeletonviewCtx, .shown = args->shown, .line = args->line);
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = args->shown->key, .line = args->line);
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = args->shown->key, .line = args->line);
}

unsigned int skeletonview_weights_right_press(const SkeletonviewCtx *args)
{
    const unsigned int part = args->work->index - R2D_SKELETONVIEW_WEIGHTS;
    if ((args->work->index < R2D_SKELETONVIEW_WEIGHTS) || (part >= R2D_SKELETONVIEW_WEIGHTS_PARTS))
    {
        return WORK_PASSED;
    }
    const unsigned int row = part - R2D_SKELETONVIEW_WEIGHTS_LIST;
    if ((part < R2D_SKELETONVIEW_WEIGHTS_LIST) || (row >= args->shown->weights.rows))
    {
        return WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_weights_line_shown, SkeletonviewCtx, .shown = args->shown,
               .line = args->shown->weights.row[row].line);
    return WORK_CURSOR;
}

int skeletonview_weights_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->weights_parts[0], .x = work->x,
                    .y = work->y))
    {
        return 0;
    }
    EMBED_CALL(r2d_skeleton_weights.scrolled, R2dSkeletonEditorCfg, .rows = work->rows);
    return 1;
}

int skeletonview_weights_dragged(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    if (weights->held)
    {
        // a place in the view is a few thousand pixels, far inside a float
        return EMBED_CALL(r2d_skeleton_weights.placed, R2dSkeletonEditorCfg,
                          .x = (float)(work->x - work->rect.x) - weights->grip[0],
                          .y = (float)(work->y - work->rect.y) - weights->grip[1]);
    }
    if ((weights->slider != 0u) && (weights->slider <= R2D_SKELETON_WEIGHTS_SLIDERS))
    {
        (void)EMBED_CALL(weights_slider_put, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = args->laid,
                         .at = weights->slider - 1u);
        return 1;
    }
    if (!s_weights_drag.held)
    {
        return 0;
    }
    s_weights_drag.over = REDDO2D_NONE;
    for (unsigned int row = 0u; row < weights->rows; row += 1u)
    {
        const Rect rect = args->laid->weights_parts[R2D_SKELETONVIEW_WEIGHTS_LIST + row];
        const int over = (work->y >= rect.y) && (work->y < (rect.y + rect.height));
        s_weights_drag.over = over ? (weights->first + row) : s_weights_drag.over;
    }
    return 1;
}

void skeletonview_weights_released(const SkeletonviewCtx *args)
{
    const SkeletonviewWeightsDrag drag = s_weights_drag;
    s_weights_drag.held = 0;
    if (drag.held && (drag.over != REDDO2D_NONE))
    {
        (void)EMBED_CALL(r2d_skeleton_weights.ordered, R2dSkeletonEditorCfg, .key = args->shown->key, .at = drag.from,
                         .handle = drag.over);
    }
}

unsigned int skeletonview_weights_line_press(const SkeletonviewCtx *args)
{
    const unsigned int mode = args->shown->weights.mode;
    if (mode == R2D_SKELETON_WEIGHTS_IDLE)
    {
        return WORK_PASSED;
    }
    if ((mode == R2D_SKELETON_WEIGHTS_MESH) && (args->line != 0ULL))
    {
        // the attachment of the press becomes the selection, and the bones that Bind holds go to it
        skeletonview_weights_line_shown(args);
    }
    return EMBED_CALL(r2d_skeleton_weights.pressed, R2dSkeletonEditorCfg, .key = args->shown->key, .line = args->line)
               ? WORK_EDITED
               : WORK_TAKEN;
}

// The weight `weight` from 0 to 1 on `line` as a percentage with one place after the point
static void weights_percent_put(VerbaLinea *line, float weight)
{
    // a weight is from 0 to 1, and its thousandths are far inside an unsigned int
    const unsigned int thousandths = (unsigned int)arith_round_f32(arith_clamp_f32(weight, 0.0f, 1.0f) * 1000.0f);
    mmgr_line_decimal(line, thousandths / 10u, 1u);
    mmgr_line_put(line, ".");
    mmgr_line_decimal(line, thousandths % 10u, 1u);
    mmgr_line_put(line, "%");
}

// the row `at` of the bones list: its color with its lock, its name, and its weight at the right
static void weights_row_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    const R2dSkeletonWeightsRow *const row = &weights->row[args->at];
    const Rect name = args->laid->weights_parts[R2D_SKELETONVIEW_WEIGHTS_LIST + args->at];
    const Rect color = args->laid->weights_parts[R2D_SKELETONVIEW_WEIGHTS_COLOR + args->at];
    const unsigned int bone = weights->first + args->at;
    const int inset = color.height / 5;
    const Rect box = {color.x + inset, color.y + inset, color.width - (2 * inset), color.height - (2 * inset)};
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = name, .text = "",
               .lit = (unsigned long long)row->picked);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = box,
               .color = skeletonview_weights_color(bone));
    if (row->locked != 0u)
    {
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = color, .text = "lock",
                   .lit = 0ULL);
    }
    const int pad = inset;
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = name, .x = name.x + pad, .text = row->name,
               .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = REDDO2D_CHAIN_BYTES),
               .color = (row->has != 0u) ? palette->text : palette->text_3);
    if (row->weighs != 0u)
    {
        char text[16];
        VerbaLinea line = mmgr_line_over(text, sizeof(text));
        if (row->mixed != 0u)
        {
            mmgr_line_put(&line, "*");
        }
        else
        {
            weights_percent_put(&line, row->weight);
        }
        const size_t length = mmgr_line_finish(&line);
        const Rect value = {name.x + ((name.width * 3) / 4), name.y, name.width / 4, name.height};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = value, .x = value.x, .text = text,
                   .length = length, .color = palette->text_2);
    }
    if (s_weights_drag.held && (s_weights_drag.over == bone) && (s_weights_drag.from != bone))
    {
        // the bone goes after the row on its way down, and before it on its way up
        const int foot = (s_weights_drag.from < bone) ? (name.height - 1) : 0;
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){color.x, name.y + foot, color.width + name.width, 1}, .color = palette->link);
    }
}

// the slider `at`, with its word and its value
static void weights_slider_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    const float value = weights->sliders[args->at];
    const float most = (float)(REDDO2D_VERTEX_BONES - 1u);
    char text[32];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, s_weights_sliders[args->at]);
    mmgr_line_put(&line, " ");
    if (args->at == 0u)
    {
        // the count of the bones is a small whole number, not negative
        mmgr_line_decimal(&line, (unsigned int)value, 1u);
    }
    else if (args->at == R2D_SKELETON_WEIGHTS_SIZE)
    {
        // the radius is above 0 and a few thousand units at most
        mmgr_line_decimal(&line, (unsigned int)arith_round_f32(weights->radius), 1u);
    }
    else
    {
        weights_percent_put(&line, value);
    }
    const SkeletonviewSlider slider = {.rect = args->laid->weights_parts[R2D_SKELETONVIEW_WEIGHTS_SLIDER + args->at],
                                       .text = text,
                                       .length = line.at,
                                       .share = (args->at == 0u) ? ((value - 1.0f) / most) : value,
                                       .held = weights->slider == (args->at + 1u)};
    skeletonview_slider_draw(args->work, &slider);
}

// 1 where the action `at` is on: a Bind or a Weld that waits for a press, or the open options
static int weights_lit(const R2dSkeletonWeightsShown *weights, unsigned int at)
{
    const int binds = (weights->mode == R2D_SKELETON_WEIGHTS_BONES) || (weights->mode == R2D_SKELETON_WEIGHTS_MESH);
    return ((at == R2D_SKELETON_WEIGHTS_BIND) && binds) || (weights->options == at);
}

void skeletonview_weights_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Rect *const parts = args->laid->weights_parts;
    const R2dSkeletonWeightsShown *const weights = &args->shown->weights;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = parts[0]))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = parts[0]);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = parts[1], .x = parts[1].x,
               .text = s_weights_title, .length = sizeof(s_weights_title) - 1u, .color = palette->text);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = parts[2], .text = "close",
               .lit = 0ULL);
    const Rect action = parts[R2D_SKELETONVIEW_WEIGHTS_ACTION];
    const Rect list = {parts[1].x, parts[2].y + parts[2].height, parts[1].width + parts[2].width,
                       action.y - parts[2].y - parts[2].height};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = list, .color = palette->well);
    for (unsigned int at = 0u; at < weights->rows; at += 1u)
    {
        EMBED_CALL(weights_row_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = args->laid, .at = at);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_ACTIONS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_WEIGHTS_ACTION + at], .text = s_weights_words[at],
                   .lit = weights_lit(weights, at) ? 1ULL : 0ULL);
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_CHECKS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_WEIGHTS_CHECK + at], .text = s_weights_checks[at],
                   .lit = (unsigned long long)((weights->checks >> at) & 1u));
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_BRUSHES; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_WEIGHTS_BRUSH + at], .text = s_weights_brushes[at],
                   .lit = (weights->brush == at) ? 1ULL : 0ULL);
    }
    // a slider that the pane does not show has no width, and draws nothing
    for (unsigned int at = 0u; at < R2D_SKELETON_WEIGHTS_SLIDERS; at += 1u)
    {
        EMBED_CALL(weights_slider_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = args->laid,
                   .at = at);
    }
    if (weights->options == R2D_SKELETON_WEIGHTS_NONE)
    {
        return;
    }
    const int prunes = weights->options == R2D_SKELETON_WEIGHTS_PRUNE;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const int lit = !prunes && (weights->mode == R2D_SKELETON_WEIGHTS_WELDING) && (weights->weld == at);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = parts[R2D_SKELETONVIEW_WEIGHTS_OPTION + at],
                   .text = prunes ? s_weights_prunes[at] : s_weights_welds[at], .lit = lit ? 1ULL : 0ULL);
    }
    if (prunes)
    {
        char text[16];
        VerbaLinea line = mmgr_line_over(text, sizeof(text));
        mmgr_line_decimal(&line, weights->pruned, 1u);
        const size_t length = mmgr_line_finish(&line);
        const Rect option = parts[R2D_SKELETONVIEW_WEIGHTS_OPTION];
        const Rect counted = {parts[1].x, option.y, option.x - parts[1].x, option.height};
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = counted, .x = counted.x, .text = text,
                   .length = length, .color = palette->text_2);
    }
}
