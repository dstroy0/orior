// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_tree.c: the Hierarchy of the game view (gameview_tree.h). The rows, the lines and the arrows copy those of
// the skeleton view (skeletonview_draw.c), with the sizes of the panes of tabvla (ui/gui/src/pane.h). The scroll of the
// host moves the rows, as it moves those of the skeleton view. The columns of the eyes and the hands stand at the left,
// as in the Unity editor. Its icons copy those of a record of the Dopesheet (skeletonview_sheet.c)
#include "gameview_tree.h"
#include "../../../includes/command_line/commands.h"
#include "../../../includes/window/icons.h"
#include "../../gui/src/pane.h"
#include "../game/game_editor.h"
#include "../game/game_tree.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "gameview_inspector.h"
#include "viewpanels.h"

// the width of the box of an arrow, in unscaled pixels
#define GAMEVIEW_TREE_TWISTY 16

// the side of a hand, and the side of the mark on the hand of a row whose rows have both states, in unscaled pixels
#define GAMEVIEW_TREE_ICON 14
#define GAMEVIEW_TREE_MIXED 4

// Two lengths in unscaled pixels. The first is the way of the pointer that makes a press on a row a drag. The second is
// the height of the line that shows a place between two rows
#define GAMEVIEW_TREE_DRAG 4
#define GAMEVIEW_TREE_PLACE 2

// The line of the body under the pointer, from 1, or 0 where the pointer is off the body
static unsigned int s_pointed;

// The press on the row of an instance: its place in the window, and 1 in `held` while it lasts. `drags` is 1 after the
// pointer went the way of a drag. `nest` is the drag for the editor, and `shows` is 1 where it has a use
typedef struct
{
    unsigned int held;
    unsigned int drags;
    unsigned int shows;
    int x;
    int y;
    R2dGameNestCfg nest;
} GameviewTreeDrag;

static GameviewTreeDrag s_drag;

// the height of a row, 1 at least
static int tree_row_height(const WorkCfg *args)
{
    const int height = gameview_scaled(args, GUI_PANE_ROW);
    return (height > 0) ? height : 1;
}

// the count of the rows of the tree
static unsigned int tree_count(void)
{
    return EMBED_CALL(r2d_game_tree.seen, R2dGameTreeCfg, .at = 0u);
}

// the whole rows that `body` holds
static unsigned int tree_held(const WorkCfg *args, Rect body)
{
    // the height of a body is not negative
    return (unsigned int)(body.height / tree_row_height(args));
}

// The first row on show in `body`. The last row stands at its foot at the most, also after an arrow closes rows
static unsigned int tree_first(const WorkCfg *args, Rect body)
{
    const unsigned int count = tree_count();
    const unsigned int held = tree_held(args, body);
    const unsigned int most = (count > held) ? (count - held) : 0u;
    const unsigned int scroll = (args->work != NULL) ? args->work->scroll : args->work_read->scroll;
    return (scroll < most) ? scroll : most;
}

// the box of the arrow of a row at `line`, stepped in by its depth
static Rect tree_arrow(const WorkCfg *args, Rect line, unsigned int depth)
{
    // the depth of a row is below the count of the instances, and its steps are far inside an int
    return (Rect){line.x + (2 * gameview_scaled(args, R2D_GAMEVIEW_TREE_HAND)) +
                      gameview_scaled(args, GUI_PANE_PAD_LEFT) + ((int)depth * gameview_scaled(args, GUI_PANE_GUIDE)),
                  line.y, gameview_scaled(args, GAMEVIEW_TREE_TWISTY), line.height};
}

// the part of `rect` inside the body filled with `color`
static void tree_fill(const WorkCfg *args, Rect rect, Color color)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = args->rect),
               .color = color);
}

// The icon `icon` in the column of `line` that starts at `left`. One that is on shows under the pointer alone, or where
// a row under it has the other state, as `mixed` gives it. A mark at its foot then shows both states
static void tree_icon_draw(const WorkCfg *args, Rect line, int left, const char *icon, int shows, int mixed)
{
    const int side = gameview_scaled(args, GAMEVIEW_TREE_ICON);
    // the side of an icon is far inside an int and stays positive at any scale
    const RasterMask *const mask_bits =
        (shows && (args->icons != NULL))
            ? EMBED_CALL(window_icons.icon, IconsCfg, .icons = args->icons, .name = icon, .size = (unsigned int)side,
                         .stroke = ICON_STROKE * (float)side / ICON_UNITS)
            : NULL;
    if (mask_bits == NULL)
    {
        return;
    }
    const int x = left + ((gameview_scaled(args, R2D_GAMEVIEW_TREE_HAND) - side) / 2);
    const int y = line.y + ((line.height - side) / 2);
    EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = args->raster, .mask_bits = mask_bits, .x = x,
               .y = y, .color = args->palette->text_2, .clip = args->rect);
    if (mixed)
    {
        const int mark = gameview_scaled(args, GAMEVIEW_TREE_MIXED);
        tree_fill(args, (Rect){x + side - mark, y + side - mark, mark, mark}, args->palette->signal);
    }
}

// One row at `line`: the line of each row over it, then its arrow where rows stand under it, then its name. The name
// of an instance that is not active is dim
static void tree_row_draw(const WorkCfg *args, Rect line, const R2dGameTreeRow *row, int pointed)
{
    const int one = gameview_scaled(args, 1);
    const int side = gameview_scaled(args, GUI_PANE_ARROW);
    if (row->lit != 0u)
    {
        tree_fill(args, line, args->palette->selection_idle);
    }
    tree_icon_draw(args, line, line.x, (row->hidden != 0u) ? "view_off" : "view",
                   (row->hidden != 0u) || (row->hidden_mixed != 0u) || pointed, row->hidden_mixed != 0u);
    tree_icon_draw(args, line, line.x + gameview_scaled(args, R2D_GAMEVIEW_TREE_HAND),
                   (row->off != 0u) ? "hand_off" : "hand", (row->off != 0u) || (row->mixed != 0u) || pointed,
                   row->mixed != 0u);
    for (unsigned int level = 0u; level < row->depth; level += 1u)
    {
        const Rect over = tree_arrow(args, line, level);
        tree_fill(args, (Rect){over.x + ((over.width - one) / 2), line.y, one, line.height}, args->palette->line);
    }
    const Rect box = tree_arrow(args, line, row->depth);
    if (row->parent != 0u)
    {
        EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = args->raster, .x = box.x + ((box.width - side) / 2),
                   .y = box.y + ((box.height - side) / 2), .side = side, .open = row->closed == 0u,
                   .color = args->palette->text_2, .clip = args->rect);
    }
    const int name_x = box.x + box.width;
    const Rect place = {name_x, line.y, line.x + line.width - name_x, line.height};
    const unsigned long long length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = sizeof(row->name));
    const Color color = (row->dim != 0u) ? args->palette->text_2 : args->palette->text;
    if (row->adopts != 0u)
    {
        gameview_bold_draw(args, place, row->name, length, color, args->rect);
    }
    else
    {
        gameview_text_draw(args, place, row->name, length, color, args->rect);
    }
}

// The place of the drag on the row at `line`: a line round the row that becomes the parent, or a line between two rows
static void tree_drag_draw(const WorkCfg *args, Rect line)
{
    const int thick = gameview_scaled(args, GAMEVIEW_TREE_PLACE);
    const Color color = args->palette->signal;
    const Rect top = {line.x, line.y, line.width, thick};
    const Rect foot = {line.x, line.y + line.height - thick, line.width, thick};
    if (s_drag.nest.side != R2D_GAME_NEST_PAST)
    {
        tree_fill(args, top, color);
    }
    if (s_drag.nest.side != R2D_GAME_NEST_BEFORE)
    {
        tree_fill(args, foot, color);
    }
    if (s_drag.nest.side == R2D_GAME_NEST_ONTO)
    {
        tree_fill(args, (Rect){line.x, line.y, thick, line.height}, color);
        tree_fill(args, (Rect){line.x + line.width - thick, line.y, thick, line.height}, color);
    }
}

// the field of a rename over the name of the row at `line`
static void tree_field_draw(const WorkCfg *args, Rect line, const R2dGameTreeRow *row, const R2dGameEditorShown *shown)
{
    const Rect box = tree_arrow(args, line, row->depth);
    const int name_x = box.x + box.width;
    gameview_field_draw(args, (Rect){name_x, line.y, line.x + line.width - name_x, line.height}, shown);
}

void gameview_tree_draw(const WorkCfg *args, Rect body, const R2dGameEditorShown *shown)
{
    WorkCfg inside = *args;
    inside.rect = body;
    const int height = tree_row_height(args);
    R2dGameTreeRow row;
    Rect line = {body.x, body.y, body.width, height};
    unsigned int down = 0u;
    for (unsigned int at = tree_first(args, body);
         (line.y < body.y + body.height) && EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row);
         at += 1u)
    {
        down += 1u;
        tree_row_draw(&inside, line, &row, down == s_pointed);
        if ((shown->renaming != 0u) && (row.kind == R2D_GAME_TREE_INSTANCE) && (row.index == shown->selected))
        {
            tree_field_draw(&inside, line, &row, shown);
        }
        if ((s_drag.shows != 0u) && (s_drag.nest.to == at))
        {
            tree_drag_draw(&inside, line);
        }
        line.y += height;
    }
}

int gameview_tree_hit(const WorkCfg *args, Rect body)
{
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y))
    {
        return 0;
    }
    const int height = tree_row_height(args);
    // a place in the body is at or below its top
    const unsigned int down = (unsigned int)((args->y - body.y) / height);
    const unsigned int at = tree_first(args, body) + down;
    R2dGameTreeRow row;
    if (!EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row))
    {
        return 0;
    }
    // a row on show is far inside an int
    const Rect line = {body.x, body.y + ((int)down * height), body.width, height};
    const int turns =
        (row.parent != 0u) && EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                         .rect = tree_arrow(args, line, row.depth), .x = args->x, .y = args->y);
    const int column = (args->x - line.x) / gameview_scaled(args, R2D_GAMEVIEW_TREE_HAND);
    const unsigned int named = turns ? R2D_GAMEVIEW_TREE_ARROWS : R2D_GAMEVIEW_TREE_ROWS;
    *args->index_out =
        ((column == 0) ? R2D_GAMEVIEW_TREE_EYES : ((column == 1) ? R2D_GAMEVIEW_TREE_HANDS : named)) + at;
    return 1;
}

void gameview_tree_pointed(const WorkCfg *args, Rect body)
{
    const int inside =
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y);
    // a place in the body is at or below its top
    s_pointed = inside ? (1u + (unsigned int)((args->y - body.y) / tree_row_height(args))) : 0u;
}

int gameview_tree_pressed(const WorkCfg *args)
{
    if ((args->index < R2D_GAMEVIEW_TREE_ROWS) || (args->index >= R2D_PANEL_SPACES))
    {
        return 0;
    }
    if (args->index >= R2D_GAMEVIEW_TREE_EYES)
    {
        EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = args->index - R2D_GAMEVIEW_TREE_EYES,
                   .every = (args->mods & MOD_ALT) == 0u);
        return 1;
    }
    if (args->index >= R2D_GAMEVIEW_TREE_HANDS)
    {
        EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = args->index - R2D_GAMEVIEW_TREE_HANDS,
                   .every = (args->mods & MOD_ALT) == 0u);
        return 1;
    }
    if (args->index >= R2D_GAMEVIEW_TREE_ARROWS)
    {
        EMBED_CALL(r2d_game_tree.turned, R2dGameTreeCfg, .at = args->index - R2D_GAMEVIEW_TREE_ARROWS,
                   .every = (args->mods & MOD_ALT) != 0u);
        return 1;
    }
    const unsigned int at = args->index - R2D_GAMEVIEW_TREE_ROWS;
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = at);
    s_drag = (GameviewTreeDrag){.held = 1u, .x = args->x, .y = args->y, .nest = {.from = at, .to = at}};
    return 1;
}

// The rows come from the catalog by their commands, as those of the menu of the editor of tab do
// (ui/gui/src/window_input.c)
int gameview_tree_menu(const WorkCfg *args, Rect body)
{
    static const char *const s_items[] = {"cut",
                                          "copy",
                                          "paste",
                                          "paste-as-child-world",
                                          "paste-as-child-local",
                                          "-",
                                          "rename",
                                          "duplicate",
                                          "delete",
                                          "-",
                                          "set-as-first-sibling",
                                          "set-as-last-sibling",
                                          "set-as-default-parent",
                                          "clear-default-parent",
                                          "-",
                                          "create-empty",
                                          "create-empty-child",
                                          "create-empty-parent",
                                          "-",
                                          "freeform-light-2d",
                                          "sprite-light-2d",
                                          "spot-light-2d",
                                          "global-light-2d"};
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y))
    {
        return 0;
    }
    // a place in the body is at or below its top
    const unsigned int at = tree_first(args, body) + (unsigned int)((args->y - body.y) / tree_row_height(args));
    // the room is the first row of the tree
    (void)EMBED_CALL(r2d_game_selection.chosen, R2dGameEditorCfg, .index = (at < tree_count()) ? at : 0u);
    menus_own_begin();
    for (unsigned int item = 0u; item < (sizeof(s_items) / sizeof(s_items[0])); item += 1u)
    {
        if (s_items[item][0] == '-')
        {
            menus_own_line();
        }
        else
        {
            (void)menus_own_named(&(MenusCfg){.command = s_items[item], .item_args = ""});
        }
    }
    return 1;
}

int gameview_tree_moved(const WorkCfg *args, Rect body)
{
    if (s_drag.held == 0u)
    {
        return 0;
    }
    const int way = gameview_scaled(args, GAMEVIEW_TREE_DRAG);
    const int far = (args->x > (s_drag.x + way)) || (args->x < (s_drag.x - way)) || (args->y > (s_drag.y + way)) ||
                    (args->y < (s_drag.y - way));
    s_drag.drags = (far || (s_drag.drags != 0u)) ? 1u : 0u;
    const int inside =
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y);
    if ((s_drag.drags == 0u) || !inside)
    {
        s_drag.shows = 0u;
        return 1;
    }
    const int height = tree_row_height(args);
    const int down = args->y - body.y;
    const int part = down % height;
    const int third = height / 3;
    // a place in the body is at or below its top
    s_drag.nest.to = tree_first(args, body) + (unsigned int)(down / height);
    s_drag.nest.side =
        (part < third) ? R2D_GAME_NEST_BEFORE : ((part >= (height - third)) ? R2D_GAME_NEST_PAST : R2D_GAME_NEST_ONTO);
    s_drag.shows = r2d_game_nest.takes(&s_drag.nest) ? 1u : 0u;
    return 1;
}

int gameview_tree_released(void)
{
    const GameviewTreeDrag drag = s_drag;
    s_drag = (GameviewTreeDrag){.held = 0u};
    if (drag.shows != 0u)
    {
        (void)r2d_game_nest.dropped(&drag.nest);
    }
    return drag.held != 0u;
}

int gameview_tree_wheel(const WorkCfg *args, Rect body)
{
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = body, .x = args->x, .y = args->y))
    {
        return 0;
    }
    const long long asked = (long long)tree_first(args, body) + (long long)args->rows;
    const unsigned int count = tree_count();
    const unsigned int held = tree_held(args, body);
    const long long most = (count > held) ? (long long)(count - held) : 0LL;
    // the scroll lies from 0 to `most`, inside an unsigned int
    args->work->scroll = (unsigned int)((asked < 0LL) ? 0LL : ((asked > most) ? most : asked));
    return 1;
}

void gameview_tree_followed(const WorkCfg *args, Rect body)
{
    const unsigned int count = tree_count();
    const unsigned int first = tree_first(args, body);
    const unsigned int held = tree_held(args, body);
    unsigned int at = 0u;
    R2dGameTreeRow row = {.lit = 0u};
    while (EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = at, .row_out = &row) && (row.lit == 0u))
    {
        at += 1u;
    }
    if ((at == count) || (held == 0u))
    {
        return;
    }
    const unsigned int last = first + held - 1u;
    args->work->scroll = (at < first) ? at : ((at > last) ? (at - (held - 1u)) : first);
}
