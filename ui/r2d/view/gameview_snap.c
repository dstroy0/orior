// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_snap.c: the overlay, the panel and the lines of Grid and Snap (gameview_snap.h). The table of the controls
// copies the bar of the Game (gameview_bar.c). The buttons copy the tools (gameview_tool.c). The field copies that of
// the inspector (ui/r2d/game/game_editor.c)
#include "gameview_snap.h"
#include "gameview.h"
#include "gameview_inspector.h"
#include "gameview_tool.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/window/icons.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// what a control does: a switch turns round, a number opens as a field, and a run runs a command on the selection
#define SNAP_SWITCH 0u
#define SNAP_NUMBER 1u
#define SNAP_RUN 2u

// the width of a number and of the names of the panel, in unscaled pixels
#define SNAP_NUMBER_WIDTH 56
#define SNAP_NAME_WIDTH 116

// the bytes of a number or a word, with the 0 at the end, and the bytes of the field
#define SNAP_WORD_BYTES 48u
#define SNAP_FIELD_BYTES 24u

// the rows of the panel
#define SNAP_ROWS 10u

// the share of the color of the text in a line of the grid, of 255, and in the line through the place of the grid
#define SNAP_LINE_ALPHA 160.0
#define SNAP_ORIGIN_ALPHA 400.0

// A control: what it does, and the switch, the value or the command that it has. Then its row, 0 for the overlay and
// from 1 for the panel. Last its icon, and the message of its word, NULL for none
typedef struct
{
    unsigned int does;
    unsigned int at;
    unsigned int row;
    const char *icon;
    const char *word;
} SnapControl;

static const SnapControl s_controls[R2D_GAMEVIEW_SNAP_CONTROLS] = {
    {SNAP_SWITCH, R2D_SNAP_SHOWN, 0u, "grid", NULL},
    {SNAP_NUMBER, R2D_SNAP_GRID_X, 0u, NULL, NULL},
    {SNAP_SWITCH, R2D_SNAP_OPEN, 0u, "gear", NULL},
    {SNAP_SWITCH, R2D_SNAP_GRIDDED, 0u, "magnet", NULL},
    {SNAP_SWITCH, R2D_SNAP_STEPPED, 0u, "increment", NULL},
    {SNAP_NUMBER, R2D_SNAP_STEP_X, 0u, NULL, NULL},
    {SNAP_SWITCH, R2D_SNAP_TURNED, 0u, "angle", NULL},
    {SNAP_NUMBER, R2D_SNAP_ANGLE, 0u, NULL, NULL},
    {SNAP_SWITCH, R2D_SNAP_SCALED, 0u, "multiplier", NULL},
    {SNAP_NUMBER, R2D_SNAP_SCALE, 0u, NULL, NULL},
    {SNAP_SWITCH, R2D_SNAP_SHOWN, 1u, "check", NULL},
    {SNAP_NUMBER, R2D_SNAP_OPACITY, 2u, NULL, NULL},
    {SNAP_NUMBER, R2D_SNAP_GRID_X, 3u, NULL, NULL},
    {SNAP_NUMBER, R2D_SNAP_GRID_Y, 3u, NULL, NULL},
    {SNAP_NUMBER, R2D_SNAP_STEP_X, 4u, NULL, NULL},
    {SNAP_NUMBER, R2D_SNAP_STEP_Y, 4u, NULL, NULL},
    {SNAP_NUMBER, R2D_SNAP_PLACE_X, 5u, NULL, NULL},
    {SNAP_NUMBER, R2D_SNAP_PLACE_Y, 5u, NULL, NULL},
    {SNAP_NUMBER, R2D_SNAP_TURN, 6u, NULL, NULL},
    {SNAP_RUN, R2D_SNAP_PUSH, 7u, NULL, "r2d.snap-x"},
    {SNAP_RUN, R2D_SNAP_PUSH, 7u, NULL, "r2d.snap-y"},
    {SNAP_RUN, R2D_SNAP_PUSH, 7u, NULL, "r2d.snap-all-axes"},
    {SNAP_RUN, R2D_SNAP_TO_OBJECT, 8u, NULL, "r2d.snap-copy"},
    {SNAP_RUN, R2D_SNAP_CUSTOM, 9u, NULL, "r2d.snap-custom"},
    {SNAP_RUN, R2D_SNAP_WORLD, 10u, NULL, "r2d.snap-world"}};

// the messages of the names of the rows of the panel, NULL for a row whose control covers it
static const char *const s_names[SNAP_ROWS] = {"r2d.snap-display",
                                               "r2d.snap-opacity",
                                               "r2d.snap-grid-size",
                                               "r2d.snap-increment",
                                               "r2d.snap-position",
                                               "r2d.snap-rotation",
                                               "r2d.snap-align",
                                               NULL,
                                               NULL,
                                               NULL};

// the open field: its control, its text and the bytes of that. R2D_GAMEVIEW_SNAP_CONTROLS is no field
typedef struct
{
    unsigned int control;
    char text[SNAP_FIELD_BYTES];
    unsigned int length;
} SnapField;

static SnapField s_field = {.control = R2D_GAMEVIEW_SNAP_CONTROLS};

// the switches and the values of the model
static R2dSceneSnap snap_state(void)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    return snap;
}

// the word of the control `at` into the SNAP_WORD_BYTES of `word`: its field, its number or its message
static unsigned long long snap_word(const R2dSceneSnap *snap, unsigned int at, char *word)
{
    const SnapControl *const control = &s_controls[at];
    VerbaLinea line = mmgr_line_over(word, SNAP_WORD_BYTES);
    if (at == s_field.control)
    {
        mmgr_line_put(&line, s_field.text);
    }
    else if (control->does == SNAP_NUMBER)
    {
        statement_value_put(&line, snap->value[control->at]);
    }
    else if (control->word != NULL)
    {
        mmgr_line_put(&line, command_line_message(control->word));
    }
    return mmgr_line_finish(&line);
}

void gameview_snap_laid(const GameviewSnapCfg *args)
{
    const WorkCfg *const work = args->work;
    const Rect panel = args->panel;
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_BUTTON);
    const int number = gameview_scaled(work, SNAP_NUMBER_WIDTH);
    const int name = gameview_scaled(work, SNAP_NAME_WIDTH);
    const int open = snap_state().on[R2D_SNAP_OPEN];
    Rect tools[R2D_GAMEVIEW_TOOL_CONTROLS];
    EMBED_CALL(gameview_tool.laid, GameviewToolCfg, .work = work, .panel = panel, .rects_out = tools);
    const Rect last = tools[R2D_GAMEVIEW_TOOL_AXES];
    int x = last.x + last.width + pad;
    int left = x;
    unsigned int row = 0u;
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_SNAP_CONTROLS; at += 1u)
    {
        const SnapControl *const control = &s_controls[at];
        if (control->row != row)
        {
            row = control->row;
            x = left + pad + ((s_names[row - 1u] != NULL) ? name : 0);
        }
        // X and Y of Align Selected are square, All Axes takes the rest, and a button alone covers its row
        const int all = at == (R2D_GAMEVIEW_SNAP_ALIGN_X + 2u);
        const int named = all ? ((2 * number) - (2 * side)) : side;
        const int run = (s_names[(row != 0u) ? (row - 1u) : 0u] != NULL) ? named : (name + (2 * number));
        const int width = (control->icon != NULL) ? side : ((control->does == SNAP_RUN) ? run : number);
        // a row is one of eleven, far inside an int
        const Rect rect = {x, last.y + ((int)row * side) + ((row != 0u) ? pad : 0), width, side};
        const int fits = (last.width != 0) && ((row == 0u) || open) &&
                         ((rect.x + rect.width + pad) <= (panel.x + panel.width)) &&
                         ((rect.y + rect.height + pad) <= (panel.y + panel.height));
        args->rects_out[at] = fits ? rect : (Rect){rect.x, rect.y, 0, 0};
        x += width;
        // the panel stands under its own button
        left = ((control->does == SNAP_SWITCH) && (control->at == R2D_SNAP_OPEN)) ? rect.x : left;
    }
}

// the ground of the panel round its controls `rects`, with no width where the panel does not show
static Rect snap_ground(const WorkCfg *work, const Rect *rects)
{
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_BUTTON);
    const int width =
        gameview_scaled(work, SNAP_NAME_WIDTH) + (2 * gameview_scaled(work, SNAP_NUMBER_WIDTH)) + (2 * pad);
    const Rect first = rects[R2D_GAMEVIEW_SNAP_CONTROLS - 1u];
    const Rect top = rects[R2D_GAMEVIEW_SNAP_BAR];
    // the panel shows where its first and its last control do
    return ((first.width != 0) && (top.width != 0))
               ? (Rect){first.x - pad, top.y - pad, width, ((int)SNAP_ROWS * side) + (2 * pad)}
               : (Rect){0, 0, 0, 0};
}

// `rect` filled with `color`, no further than the Scene
static void snap_fill(const WorkCfg *work, Rect rect, Color color)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect),
               .color = color);
}

// One line of the grid, `at` steps of `step` from the place `from`, along `along` from `least` to `most` steps of it. A
// line that goes straight across or straight down is one pixel wide
static void snap_line(const WorkCfg *work, const double from[2], const double step[2], const double along[2], double at,
                      const double reach[2], Color color)
{
    const double x = from[0] + (at * step[0]);
    const double y = from[1] + (at * step[1]);
    // each end is inside the reach of the Scene, a few thousand pixels, far inside an int
    const int one[2] = {(int)arith_floor_whole(x + (reach[0] * along[0])),
                        (int)arith_floor_whole(y + (reach[0] * along[1]))};
    const int other[2] = {(int)arith_floor_whole(x + (reach[1] * along[0])),
                          (int)arith_floor_whole(y + (reach[1] * along[1]))};
    if (one[0] == other[0])
    {
        snap_fill(work, (Rect){one[0], work->rect.y, 1, work->rect.height}, color);
    }
    else if (one[1] == other[1])
    {
        snap_fill(work, (Rect){work->rect.x, one[1], work->rect.width, 1}, color);
    }
    else
    {
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = work->raster, .color = color, .x0 = one[0],
                   .y0 = one[1], .x1 = other[0], .y1 = other[1], .clip = work->rect);
    }
}

// the color of the text with the share `alpha` of 255
static Color snap_color(const WorkCfg *work, double alpha)
{
    const Color text = work->palette->text & 0x00FFFFFFu;
    // the clamp keeps the share inside a byte
    return text | ((Color)arith_round_whole(arith_clamp(alpha, 0.0, 255.0)) << 24u);
}

void gameview_snap_lines(const GameviewSnapCfg *args)
{
    const WorkCfg *const work = args->work;
    R2dSceneGrid grid;
    if (!EMBED_CALL(r2d_scene_snap.grid, R2dSceneSnapCfg, .grid_out = &grid))
    {
        return;
    }
    const double from[2] = {(double)args->place.x + grid.x, (double)args->place.y + grid.y};
    // the ways of the grid stand square to each other, and thus a corner has its steps by a product on each
    const double square[2] = {(grid.across[0] * grid.across[0]) + (grid.across[1] * grid.across[1]),
                              (grid.down[0] * grid.down[0]) + (grid.down[1] * grid.down[1])};
    double least[2] = {0.0, 0.0};
    double most[2] = {0.0, 0.0};
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const double x = (double)(work->rect.x + (((corner & 1u) != 0u) ? work->rect.width : 0)) - from[0];
        const double y = (double)(work->rect.y + (((corner & 2u) != 0u) ? work->rect.height : 0)) - from[1];
        const double steps[2] = {((x * grid.across[0]) + (y * grid.across[1])) / square[0],
                                 ((x * grid.down[0]) + (y * grid.down[1])) / square[1]};
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            least[axis] = ((corner == 0u) || (steps[axis] < least[axis])) ? steps[axis] : least[axis];
            most[axis] = ((corner == 0u) || (steps[axis] > most[axis])) ? steps[axis] : most[axis];
        }
    }
    const double opacity = snap_state().value[R2D_SNAP_OPACITY];
    const Color line = snap_color(work, opacity * SNAP_LINE_ALPHA);
    const Color origin = snap_color(work, opacity * SNAP_ORIGIN_ALPHA);
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double *const step = (axis == 0u) ? grid.across : grid.down;
        const double *const along = (axis == 0u) ? grid.down : grid.across;
        const double reach[2] = {least[1u - axis], most[1u - axis]};
        const long long last = arith_floor_whole(most[axis]);
        for (long long at = arith_ceil_whole(least[axis]); at <= last; at += 1LL)
        {
            snap_line(work, from, step, along, (double)at, reach, (at == 0LL) ? origin : line);
        }
    }
}

// the control `at` drawn in `rect`: a switch that is on is lit, and an open field has a line under its text
static void snap_control_draw(const WorkCfg *work, const R2dSceneSnap *snap, unsigned int at, Rect rect)
{
    const SnapControl *const control = &s_controls[at];
    const Palette *const palette = work->palette;
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_ICON);
    const int lit = (control->does == SNAP_SWITCH) && snap->on[control->at];
    const int off = (control->does == SNAP_RUN) && (control->at == R2D_SNAP_CUSTOM) && !snap->custom;
    const Color color = lit ? palette->well : (off ? palette->text_2 : palette->text);
    snap_fill(work, rect, lit ? palette->signal : ((control->does == SNAP_NUMBER) ? palette->well : palette->surface));
    if (control->icon != NULL)
    {
        // the side of an icon is far inside an int and stays positive at any scale
        const RasterMask *const mask_bits =
            (EMBED_CALL(window_icons.ready, IconsCfg))
                ? EMBED_CALL(window_icons.icon, IconsCfg, .name = control->icon, .size = (unsigned int)side,
                             .stroke = ICON_STROKE * (float)side / ICON_UNITS)
                : NULL;
        if (mask_bits != NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                       .x = rect.x + ((rect.width - side) / 2), .y = rect.y + ((rect.height - side) / 2),
                       .color = color,
                       .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect));
        }
        return;
    }
    char word[SNAP_WORD_BYTES];
    const unsigned long long length = snap_word(snap, at, word);
    gameview_text_draw(work, (Rect){rect.x + (pad / 2), rect.y, rect.width - (pad / 2), rect.height}, word, length,
                       color, EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect));
    if (at == s_field.control)
    {
        snap_fill(work, (Rect){rect.x, rect.y + rect.height - 1, rect.width, 1}, palette->signal);
    }
}

void gameview_snap_draw(const GameviewSnapCfg *args)
{
    const WorkCfg *const work = args->work;
    const R2dSceneSnap snap = snap_state();
    Rect rects[R2D_GAMEVIEW_SNAP_CONTROLS];
    GameviewSnapCfg laid = *args;
    laid.rects_out = rects;
    gameview_snap_laid(&laid);
    const Rect ground = snap_ground(work, rects);
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_BUTTON);
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    if (ground.width != 0)
    {
        snap_fill(work, ground, work->palette->surface);
    }
    for (unsigned int row = 0u; (ground.width != 0) && (row < SNAP_ROWS); row += 1u)
    {
        if (s_names[row] != NULL)
        {
            const char *const name = command_line_message(s_names[row]);
            // a row is one of ten, far inside an int
            const Rect line = {ground.x + pad, ground.y + pad + ((int)row * side), ground.width - (2 * pad), side};
            gameview_text_draw(work, line, name,
                               EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = SNAP_WORD_BYTES),
                               work->palette->text_2, work->rect);
        }
    }
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_SNAP_CONTROLS; at += 1u)
    {
        if (rects[at].width != 0)
        {
            snap_control_draw(work, &snap, at, rects[at]);
        }
    }
}

int gameview_snap_hit(const GameviewSnapCfg *args)
{
    Rect rects[R2D_GAMEVIEW_SNAP_CONTROLS];
    GameviewSnapCfg laid = *args;
    laid.rects_out = rects;
    gameview_snap_laid(&laid);
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_SNAP_CONTROLS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rects[at], .x = args->work->x,
                       .y = args->work->y))
        {
            *args->work->index_out = R2D_GAMEVIEW_SNAPS + at;
            return 1;
        }
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = snap_ground(args->work, rects),
                   .x = args->work->x, .y = args->work->y))
    {
        *args->work->index_out = R2D_GAMEVIEW_SNAP_PANEL;
        return 1;
    }
    return 0;
}

// the control `at` run on the selection. Copy from Active Object takes the place and the turn
static void snap_run(unsigned int at)
{
    const SnapControl *const control = &s_controls[at];
    const unsigned int parts =
        (at == R2D_GAMEVIEW_SNAP_ALIGN_X) ? 1u : ((at == R2D_GAMEVIEW_SNAP_ALIGN_X + 1u) ? 2u : 3u);
    (void)EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = control->at, .parts = parts);
    if (at == R2D_GAMEVIEW_SNAP_COPY)
    {
        (void)EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = R2D_SNAP_TURN_TO_OBJECT);
    }
}

int gameview_snap_pressed(const GameviewSnapCfg *args)
{
    const unsigned int index = args->work->index;
    s_field.control = R2D_GAMEVIEW_SNAP_CONTROLS;
    if (index == R2D_GAMEVIEW_SNAP_PANEL)
    {
        return 1;
    }
    if ((index < R2D_GAMEVIEW_SNAPS) || (index >= (R2D_GAMEVIEW_SNAPS + R2D_GAMEVIEW_SNAP_CONTROLS)))
    {
        return 0;
    }
    const unsigned int at = index - R2D_GAMEVIEW_SNAPS;
    const SnapControl *const control = &s_controls[at];
    if (control->does == SNAP_SWITCH)
    {
        EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = control->at);
    }
    else if (control->does == SNAP_RUN)
    {
        snap_run(at);
    }
    else
    {
        const R2dSceneSnap snap = snap_state();
        VerbaLinea line = mmgr_line_over(s_field.text, SNAP_FIELD_BYTES);
        statement_value_put(&line, snap.value[control->at]);
        // a number is a few digits, far below SNAP_FIELD_BYTES
        s_field.length = (unsigned int)mmgr_line_finish(&line);
        s_field.control = at;
    }
    return 1;
}

// The field put into its value where it is a number. The sizes of the overlay go to both axes. Each other text leaves
// the value as it is
static void snap_entered(void)
{
    double value = 0.0;
    const StatementWord word = {.text = s_field.text, .length = s_field.length};
    if ((s_field.length != 0u) && (statement_number(word, &value) == REDDO2D_READ))
    {
        EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = s_controls[s_field.control].at, .value = value,
                   .both = s_controls[s_field.control].row == 0u);
    }
}

int gameview_snap_keyed(const GameviewSnapCfg *args)
{
    if (s_field.control == R2D_GAMEVIEW_SNAP_CONTROLS)
    {
        return 0;
    }
    const int enter = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Enter", .cap = 16u);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Backspace", .cap = 16u))
    {
        // the field holds the characters of a number alone, one byte each
        s_field.length -= (s_field.length != 0u) ? 1u : 0u;
        s_field.text[s_field.length] = '\0';
        return 1;
    }
    if (enter)
    {
        snap_entered();
    }
    if (enter || EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Escape", .cap = 16u))
    {
        s_field.control = R2D_GAMEVIEW_SNAP_CONTROLS;
    }
    return 1;
}

int gameview_snap_typed(const GameviewSnapCfg *args)
{
    if (s_field.control == R2D_GAMEVIEW_SNAP_CONTROLS)
    {
        return 0;
    }
    const WorkCfg *const work = args->work;
    const unsigned long long room = SNAP_FIELD_BYTES - 1u - s_field.length;
    // a text with a character of no number leaves the field as it is
    const int fits = (work->length <= room) &&
                     (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = work->text, .cap = (embed_word)work->length,
                                 .other = "0123456789.-", .other_cap = 13u) == work->length);
    if (fits)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_field.text + s_field.length, .src = work->text,
                   .bytes = (embed_word)work->length);
        // the room of the field is below SNAP_FIELD_BYTES
        s_field.length += (unsigned int)work->length;
        s_field.text[s_field.length] = '\0';
    }
    return 1;
}
