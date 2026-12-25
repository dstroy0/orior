// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pane.c: the side pane's arithmetic, drawing and input, each in the frame's words at the frame's scale. The tables
// supply what differs between the tools
#include "pane.h"

#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/glass/glass.h"
#include "../../cli/src/machine/overseer.h"
#include "changes.h"
#include "comments.h"
#include "comms.h"
#include "containers.h"
#include "database.h"
#include "debug.h"
#include "dots.h"
#include "explorer.h"
#include "git.h"
#include "plugin_panels.h"
#include "problems.h"
#include "profile.h"
#include "references.h"
#include "run.h"
#include "runs.h"
#include "search.h"
#include "structure.h"
#include "tests.h"

// the tables, one a tool that has a pane
static const GuiPaneTable *(*const s_tables[])(void) = {
    gui_explorer_pane_table,      gui_search_pane_table,   gui_references_pane_table, gui_problems_pane_table,
    gui_structure_pane_table,     gui_changes_pane_table,  gui_tests_pane_table,      gui_git_pane_table,
    gui_runs_pane_table,          gui_run_pane_table,      gui_debug_pane_table,      gui_comms_pane_table,
    gui_comments_pane_table,      gui_database_pane_table, gui_profile_pane_table,    gui_containers_pane_table,
    gui_plugin_panels_pane_table,
};

// the side_menu whose tools and docks give each pane its part, NULL where the window gave none
static const SideMenu *s_pane_side_menu;

void gui_pane_side_menu_set(const GuiPaneCfg *args)
{
    s_pane_side_menu = args->side_menu_read;
}

// The pane records, one for each pane number. The record at 0 stands for no pane. No entry changes it, and it stays at
// zero
static GuiPane s_panes[GUI_PANE_RECORDS + 1u];

// whether `pane_number` picks a record, from 1 to GUI_PANE_RECORDS
EMBED_INLINE int pane_numbered(const GuiPaneCfg *args)
{
    return (args->pane_number != 0u) && (args->pane_number <= GUI_PANE_RECORDS);
}

// the record of `pane_number`, the record at 0 for no pane
EMBED_INLINE const GuiPane *pane_record(const GuiPaneCfg *args)
{
    return &s_panes[pane_numbered(args) ? args->pane_number : 0u];
}

void gui_pane_init(const GuiPaneCfg *args)
{
    if (!pane_numbered(args))
    {
        return;
    }
    GuiPane *const pane = &s_panes[args->pane_number];
    pane->pointed = GUI_PANE_NONE;
    pane->action = 0u;
    pane->scroll = 0u;
    pane->keys = 0;
}

const GuiPane *gui_pane_state(const GuiPaneCfg *args)
{
    return pane_numbered(args) ? &s_panes[args->pane_number] : NULL;
}

void gui_pane_keys_set(const GuiPaneCfg *args)
{
    if (pane_numbered(args))
    {
        s_panes[args->pane_number].keys = args->keys_on;
    }
}

void gui_pane_scroll_set(const GuiPaneCfg *args)
{
    if (pane_numbered(args))
    {
        s_panes[args->pane_number].scroll = args->scroll_rows;
    }
}

void gui_pane_pointed_set(const GuiPaneCfg *args)
{
    if (pane_numbered(args))
    {
        s_panes[args->pane_number].pointed = args->pointed_row;
    }
}

void gui_pane_action_set(const GuiPaneCfg *args)
{
    if (pane_numbered(args))
    {
        s_panes[args->pane_number].action = args->which;
    }
}

const GuiPaneTable *gui_pane_table_of(const GuiPaneCfg *args)
{
    for (unsigned int at = 0u; at < sizeof(s_tables) / sizeof(s_tables[0]); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_tables[at]()->tool, .other = args->tool, .cap = 32ULL}))
        {
            return s_tables[at]();
        }
    }
    return NULL;
}

typedef struct
{
    const GuiPaneTable *table;
    const WindowFrame *frame;
    int pixels;
} PaneCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int pane_scaled(const PaneCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels, .scale = args->frame->scale);
}

// the parts of the frame that a pane is in: the left side, the foot's panel, the definitions' column and the right
// side
#define PANE_PART_SIDE 0u
#define PANE_PART_FOOT 1u
#define PANE_PART_DEFINITIONS 2u
#define PANE_PART_RIGHT 3u

// The part that the table's pane is in. A right table's pane is in the definitions' column. Every other table's pane is
// where its tool docks. A table with no tool among the side_menu's is in the panel where it is a foot table. A call
// with no table is a side pane's
EMBED_INLINE unsigned int pane_part(const PaneCtx *args)
{
    const GuiPaneTable *const table = args->table;
    if (table == NULL)
    {
        return PANE_PART_SIDE;
    }
    if (table->right)
    {
        return PANE_PART_DEFINITIONS;
    }
    const SideMenu *const side_menu = s_pane_side_menu;
    const unsigned int count = (side_menu != NULL) ? side_menu->tools_count : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = side_menu->tools[at].name, .other = table->tool, .cap = 32ULL}))
        {
            const unsigned int dock =
                EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = side_menu, .at = at);
            if (dock == TOOL_DOCK_RIGHT)
            {
                return PANE_PART_RIGHT;
            }
            return (dock == TOOL_DOCK_BOTTOM) ? PANE_PART_FOOT : PANE_PART_SIDE;
        }
    }
    return table->foot ? PANE_PART_FOOT : PANE_PART_SIDE;
}

// the rectangle the table's pane is in, as the pane's part is: the terminal panel, the definitions' column, the right
// side or the side
EMBED_INLINE Rect pane_region(const PaneCtx *args)
{
    const unsigned int part = EMBED_CALL(pane_part, PaneCtx, .table = args->table);
    if (part == PANE_PART_DEFINITIONS)
    {
        return args->frame->definitions;
    }
    if (part == PANE_PART_RIGHT)
    {
        return args->frame->right;
    }
    return (part == PANE_PART_FOOT) ? args->frame->terminal : args->frame->side;
}

// the share of its colors that the part reached, where the table's pane is in that part. That is the panel's in the
// panel, and whole in the definitions' column and the side at the right, which do not slide. Else it is the side's
EMBED_INLINE int pane_share(const PaneCtx *args)
{
    const unsigned int part = EMBED_CALL(pane_part, PaneCtx, .table = args->table);
    if ((part == PANE_PART_DEFINITIONS) || (part == PANE_PART_RIGHT))
    {
        return FIXED_ONE;
    }
    return (part == PANE_PART_FOOT) ? args->frame->terminal_share : args->frame->side_share;
}

// the top of the pane's head in its region, under the group's title and the line
EMBED_INLINE int pane_head_top(const PaneCtx *args)
{
    return pane_region(args).y +
           EMBED_CALL(pane_scaled, PaneCtx, .frame = args->frame, .pixels = GUI_PANE_SIDE_HEAD + GUI_PANE_LINE);
}

Rect gui_pane_region(const GuiPaneCfg *args)
{
    return EMBED_CALL(pane_region, PaneCtx, .table = args->table, .frame = args->frame);
}

// the rectangle of what the table is under the pane's head, empty where it is nothing
EMBED_INLINE Rect pane_head_rect(const GuiPaneCfg *args)
{
    const GuiPaneTable *const table = args->table;
    const WindowFrame *const frame = args->frame;
    const Rect region = EMBED_CALL(pane_region, PaneCtx, .table = table, .frame = frame);
    const int top =
        EMBED_CALL(pane_head_top, PaneCtx, .table = table, .frame = frame) +
        EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = (table->title != NULL) ? GUI_PANE_HEAD : 0);
    return (Rect){region.x, top, region.width - EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = 1),
                  (table->head != NULL) ? EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = table->head(args))
                                        : 0};
}

int gui_pane_rows_top(const GuiPaneCfg *args)
{
    const Rect head = EMBED_CALL(pane_head_rect, GuiPaneCfg, .table = args->table, .frame = args->frame);
    return head.y + head.height;
}

int gui_pane_row_height(const GuiPaneCfg *args)
{
    return EMBED_CALL(pane_scaled, PaneCtx, .frame = args->frame,
                      .pixels = (args->table->row_height != NULL) ? args->table->row_height(args) : GUI_PANE_ROW);
}

Rect gui_pane_row_rect(const GuiPaneCfg *args)
{
    const unsigned int scroll = pane_record(args)->scroll;
    int y = gui_pane.rows_top(args);
    if (args->table->row_height == NULL)
    {
        // rows of one height: the rows scrolled off are no more than the row, and the rows are far fewer than an int
        // counts
        y += ((int)args->row - (int)scroll) * gui_pane.row_height(args);
    }
    else
    {
        GuiPaneCfg each = *args;
        for (each.row = scroll; each.row < args->row; each.row += 1u)
        {
            y += gui_pane.row_height(&each);
        }
    }
    const Rect region = EMBED_CALL(pane_region, PaneCtx, .table = args->table, .frame = args->frame);
    return (Rect){region.x, y, region.width - EMBED_CALL(pane_scaled, PaneCtx, .frame = args->frame, .pixels = 1),
                  gui_pane.row_height(args)};
}

int gui_pane_hit(const GuiPaneCfg *args)
{
    const int top = gui_pane.rows_top(args);
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                    .rect = EMBED_CALL(pane_region, PaneCtx, .table = args->table, .frame = args->frame), .x = args->x,
                    .y = args->y) ||
        (args->y < top))
    {
        return 0;
    }
    const unsigned int count = args->table->rows(args);
    if (args->table->row_height == NULL)
    {
        // the pointer is below the top, and the rows it is down are far fewer than an unsigned int counts
        const unsigned int row =
            pane_record(args)->scroll + (unsigned int)((args->y - top) / gui_pane.row_height(args));
        if (row >= count)
        {
            return 0;
        }
        *args->row_pointer = row;
        return 1;
    }
    int row_top = top;
    GuiPaneCfg each = *args;
    for (each.row = pane_record(args)->scroll; each.row < count; each.row += 1u)
    {
        const int pixel_height = gui_pane.row_height(&each);
        if (args->y < row_top + pixel_height)
        {
            *args->row_pointer = each.row;
            return 1;
        }
        row_top += pixel_height;
    }
    return 0;
}

unsigned int gui_pane_head_hit(const GuiPaneCfg *args)
{
    if ((args->table->head == NULL) || (args->table->head_hit == NULL))
    {
        return 0u;
    }
    const Rect head = EMBED_CALL(pane_head_rect, GuiPaneCfg, .table = args->table, .frame = args->frame);
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = head, .x = args->x, .y = args->y))
    {
        return 0u;
    }
    GuiPaneCfg hit = *args;
    hit.rect = head;
    return args->table->head_hit(&hit);
}

const char *gui_pane_row_text(const GuiPaneCfg *args)
{
    if ((args->table == NULL) || (args->table->row_text == NULL))
    {
        *args->length_out = 0ULL;
        return NULL;
    }
    return args->table->row_text(args);
}

unsigned int gui_pane_action_named(const GuiPaneCfg *args)
{
    return ((args->table != NULL) && (args->table->action_named != NULL)) ? args->table->action_named(args) : 0u;
}

// Ask the head which action each pixel is on, one pixel in GUI_PANE_ACTION_STEP across and down. Return the bounds of
// the pixels on `which`.
#define GUI_PANE_ACTION_STEP 2
Rect gui_pane_action_rect(const GuiPaneCfg *args)
{
    Rect found = {0, 0, 0, 0};
    if ((args->table == NULL) || (args->table->head == NULL) || (args->table->head_hit == NULL))
    {
        return found;
    }
    const Rect head = EMBED_CALL(pane_head_rect, GuiPaneCfg, .table = args->table, .frame = args->frame);
    GuiPaneCfg hit = *args;
    hit.rect = head;
    int right = 0;
    int bottom = 0;
    for (int y = head.y; y < head.y + head.height; y += GUI_PANE_ACTION_STEP)
    {
        for (int x = head.x; x < head.x + head.width; x += GUI_PANE_ACTION_STEP)
        {
            hit.x = x;
            hit.y = y;
            if (args->table->head_hit(&hit) != args->which)
            {
                continue;
            }
            if (found.width == 0)
            {
                found = (Rect){x, y, 1, 1};
                right = x;
                bottom = y;
            }
            found.x = (x < found.x) ? x : found.x;
            found.y = (y < found.y) ? y : found.y;
            right = (x > right) ? x : right;
            bottom = (y > bottom) ? y : bottom;
        }
    }
    if (found.width != 0)
    {
        found.width = right - found.x + 1;
        found.height = bottom - found.y + 1;
    }
    return found;
}

int gui_pane_move(const GuiPaneCfg *args)
{
    unsigned int row = 0u;
    GuiPaneCfg at = *args;
    at.row_pointer = &row;
    // the rows are fewer than an int counts
    const int pointed = gui_pane.hit(&at) ? (int)row : GUI_PANE_NONE;
    const unsigned int action = gui_pane.head_hit(&at);
    const int changed = (pointed != pane_record(args)->pointed) || (action != pane_record(args)->action);
    EMBED_CALL(gui_pane_record.pointed_set, GuiPaneCfg, .pane_number = args->pane_number, .pointed_row = pointed);
    EMBED_CALL(gui_pane_record.action_set, GuiPaneCfg, .pane_number = args->pane_number, .which = action);
    return changed;
}

int gui_pane_wheel(const GuiPaneCfg *args)
{
    const int pixel_height = EMBED_CALL(pane_scaled, PaneCtx, .frame = args->frame, .pixels = GUI_PANE_ROW);
    const Rect region = EMBED_CALL(pane_region, PaneCtx, .table = args->table, .frame = args->frame);
    const int capacity = region.y + region.height - gui_pane.rows_top(args);
    const int displayed = (pixel_height > 0) ? capacity / pixel_height : 0;
    // the rows are far fewer than an int counts
    const int count = (int)args->table->rows(args);
    const int max = (count > displayed) ? count - displayed : 0;
    const int required = (int)pane_record(args)->scroll + args->rows;
    int clamped;
    if (required < 0)
    {
        clamped = 0;
    }
    else if (required > max)
    {
        clamped = max;
    }
    else
    {
        clamped = required;
    }
    // the scroll clamped is not negative
    if ((unsigned int)clamped == pane_record(args)->scroll)
    {
        return 0;
    }
    EMBED_CALL(gui_pane_record.scroll_set, GuiPaneCfg, .pane_number = args->pane_number,
               .scroll_rows = (unsigned int)clamped);
    return 1;
}

void gui_pane_arrow_draw(const GuiPaneCfg *args)
{
    Raster *raster = args->raster;
    Color color = args->color;
    const int half = args->side / 2;
    const Rect box = {args->x, args->y, args->side, args->side};
    const Rect met = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = box, .other = args->clip);
    if ((met.width != box.width) || (met.height != box.height))
    {
        return;
    }
    if (args->open)
    {
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x, .y0 = args->y + 1,
                   .x1 = args->x + half, .y1 = args->y + half + 1, .color = color);
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x + half,
                   .y0 = args->y + half + 1, .x1 = args->x + args->side - 1, .y1 = args->y + 1, .color = color);
    }
    else
    {
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x + 1, .y0 = args->y,
                   .x1 = args->x + half + 1, .y1 = args->y + half, .color = color);
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = args->x + half + 1,
                   .y0 = args->y + half, .x1 = args->x + 1, .y1 = args->y + args->side - 1, .color = color);
    }
}

int gui_pane_guides(const GuiPaneCfg *args)
{
    const WindowFrame *const frame = args->frame;
    const int one = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = 1);
    const int guide = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_PANE_GUIDE);
    const int in = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = 7);
    int x = args->rect.x + EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_PANE_PAD_LEFT);
    for (unsigned int level = 0u; level < args->depth; level += 1u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                      .one = (Rect){x + in, args->rect.y, one, args->rect.height}, .other = args->clip),
                   .color = FRAME_FADED(args->palette->line,
                                        EMBED_CALL(pane_share, PaneCtx, .table = args->table, .frame = frame)));
        x += guide;
    }
    return x;
}

void gui_pane_draw(const GuiPaneCfg *args)
{
    Raster *raster = args->raster;
    const WindowFrame *const frame = args->frame;
    const GuiPaneTable *const table = args->table;
    const Rect side = EMBED_CALL(pane_region, PaneCtx, .table = table, .frame = frame);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = side))
    {
        return;
    }
    const unsigned int part = EMBED_CALL(pane_part, PaneCtx, .table = table);
    const int foot = part == PANE_PART_FOOT;
    const int right = (part == PANE_PART_DEFINITIONS) || (part == PANE_PART_RIGHT);
    const int one = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = 1);
    const Color line_color =
        FRAME_FADED(args->palette->line, EMBED_CALL(pane_share, PaneCtx, .table = table, .frame = frame));
    // the region no further than the work's inside, as it slides or arrives out of it. That is the side's edge at its
    // right and the definitions' edge at their left. It is also the foot panel's edge at its top, and the group's title
    // at its head
    Rect edge = (Rect){side.x + side.width - one, side.y, one, side.height};
    if (foot)
    {
        edge = (Rect){side.x, side.y, side.width, one};
    }
    else if (right)
    {
        edge = (Rect){side.x, side.y, one, side.height};
    }
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = edge, .other = frame->inside),
               .color = line_color);
    const Rect inside = EMBED_CALL(
        raster_one.rect_intersect, RasterOneCfg,
        .one = (Rect){right ? (side.x + one) : side.x, side.y, side.width - one, side.height}, .other = frame->inside);
    const int side_head = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_PANE_SIDE_HEAD);
    const unsigned int side_head_size =
        (unsigned int)EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = (int)GUI_PANE_SIDE_HEAD_SIZE);
    const float title_end = EMBED_CALL(
        glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .face = FACE_HEAD, .size = side_head_size,
        .x_f32 = (float)(side.x + EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = 15)),
        .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_HEAD, .size = side_head_size, .top = side.y,
                        .pixel_height = side_head),
        .text = args->title, .length = cellul.len(&(CatenaFinitaCfg){.src = args->title, .cap = 64ULL}),
        .color = FRAME_FADED(args->palette->text_2, EMBED_CALL(pane_share, PaneCtx, .table = table, .frame = frame)),
        .clip = inside);
    if (foot)
    {
        // the title row of the panel at the foot. A dot for each language server goes at its right end, and a dot for
        // each script plugin's host goes left of them. The remote link's dot goes after the title where the pane shows
        // one
        const unsigned long long now_ms = clock_milliseconds();
        const int pad = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_PANE_PAD_LEFT);
        const int servers_left =
            EMBED_CALL(gui_dots.draw, GuiDotsCfg, .raster = raster, .palette = args->palette, .clip = inside,
                       .right = inside.x + inside.width - pad, .top = side.y, .height = side_head,
                       .scale = frame->scale, .role = CLI_OVERSEER_SERVER, .now_ms = now_ms);
        const int gap = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_DOTS_GAP);
        (void)EMBED_CALL(gui_dots.draw, GuiDotsCfg, .raster = raster, .palette = args->palette, .clip = inside,
                         .right = servers_left - gap, .top = side.y, .height = side_head, .scale = frame->scale,
                         .role = CLI_OVERSEER_PLUGIN, .now_ms = now_ms);
        if ((table != NULL) && table->remote_dot)
        {
            const int dot = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_DOTS_SIDE + GUI_DOTS_GAP);
            // the title's end lies inside the side, far inside an int
            (void)EMBED_CALL(gui_dots.draw, GuiDotsCfg, .raster = raster, .palette = args->palette, .clip = inside,
                             .right = (int)title_end + dot, .top = side.y, .height = side_head, .scale = frame->scale,
                             .role = CLI_OVERSEER_REMOTE, .worst = 1, .now_ms = now_ms);
        }
    }
    if (table == NULL)
    {
        return;
    }
    // the pane's line, and its head with the arrow open and the table's title where it has one. Also what the table is
    // under the head, and the body on the editor's ground
    const int line_y = side.y + side_head;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                  .one = (Rect){side.x, line_y, inside.width, one}, .other = inside),
               .color = line_color);
    const char *const title = (table->title != NULL) ? table->title(args) : NULL;
    if (title != NULL)
    {
        const int pane_y = EMBED_CALL(pane_head_top, PaneCtx, .table = table, .frame = frame);
        const int pane_height = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_PANE_HEAD);
        const int arrow = EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = GUI_PANE_ARROW);
        const unsigned int head_size =
            (unsigned int)EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = (int)GUI_PANE_HEAD_SIZE);
        const Color head_color =
            FRAME_FADED(args->palette->text, EMBED_CALL(pane_share, PaneCtx, .table = table, .frame = frame));
        EMBED_CALL(gui_pane.arrow_draw, GuiPaneCfg, .raster = raster,
                   .x = side.x + EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = 7),
                   .y = pane_y + ((pane_height - arrow) / 2), .side = arrow, .open = 1, .color = head_color,
                   .clip = inside);
        (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .face = FACE_HEAD,
                         .size = head_size,
                         .x_f32 = (float)(side.x + EMBED_CALL(pane_scaled, PaneCtx, .frame = frame, .pixels = 19)),
                         .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_HEAD, .size = head_size,
                                         .top = pane_y, .pixel_height = pane_height),
                         .text = title, .length = cellul.len(&(CatenaFinitaCfg){.src = title, .cap = 64ULL}),
                         .color = head_color, .clip = inside);
    }
    const Rect head = EMBED_CALL(pane_head_rect, GuiPaneCfg, .table = table, .frame = frame);
    if ((head.height > 0) && (table->head_draw != NULL))
    {
        GuiPaneCfg under = *args;
        under.rect = head;
        under.clip = inside;
        table->head_draw(&under);
    }
    const int rows_top = head.y + head.height;
    const Rect body =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                   .one = (Rect){side.x, rows_top, inside.width, side.y + side.height - rows_top}, .other = inside);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = body))
    {
        return;
    }
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster, .rect = body,
               .color = FRAME_FADED(args->palette->editor_background,
                                    EMBED_CALL(pane_share, PaneCtx, .table = table, .frame = frame)));
    // the rows from the one scrolled to, each on its ground where pointed or current, drawn by the table
    const unsigned int count = table->rows(args);
    const int current = (table->current != NULL) ? table->current(args) : GUI_PANE_NONE;
    GuiPaneCfg each = *args;
    for (each.row = pane_record(args)->scroll; each.row < count; each.row += 1u)
    {
        each.rect = gui_pane.row_rect(&each);
        if (each.rect.y >= body.y + body.height)
        {
            break;
        }
        each.clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = each.rect, .other = body);
        // the rows are fewer than an int counts
        if (pane_record(args)->pointed == (int)each.row)
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster, .rect = each.clip,
                       .color = line_color);
        }
        else if (current == (int)each.row)
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster, .rect = each.clip,
                       .color = FRAME_FADED(args->palette->selection_idle,
                                            EMBED_CALL(pane_share, PaneCtx, .table = table, .frame = frame)));
        }
        table->row_draw(&each);
    }
}

int gui_pane_press(const GuiPaneCfg *args)
{
    return (args->table->press != NULL) && args->table->press(args);
}

void gui_pane_action(const GuiPaneCfg *args)
{
    if (args->table->action != NULL)
    {
        args->table->action(args);
    }
}

void gui_pane_read(const GuiPaneCfg *args)
{
    if (args->table->read != NULL)
    {
        args->table->read(args);
    }
}

int gui_pane_text(const GuiPaneCfg *args)
{
    return (args->table != NULL) && (args->table->text != NULL) && pane_record(args)->keys && args->table->text(args);
}

int gui_pane_part_scaled(const GuiPanePartCfg *args)
{
    return EMBED_CALL(pane_scaled, PaneCtx, .frame = args->pane->frame, .pixels = args->x);
}

float gui_pane_part_text_width(const GuiPanePartCfg *args)
{
    return EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = args->face,
                      .size = (unsigned int)EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = args->pane,
                                                       .x = (int)args->size),
                      .text = args->text, .length = args->length);
}

float gui_pane_part_text_draw(const GuiPanePartCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const unsigned int size =
        (unsigned int)EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = (int)args->size);
    const Rect band = args->clipped ? args->clip : pane->rect;
    return EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = pane->raster, .face = args->face,
                      .size = size, .x_f32 = args->x_f32,
                      .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = args->face, .size = size,
                                      .top = band.y, .pixel_height = band.height),
                      .text = args->text, .length = args->length,
                      .color = FRAME_FADED(args->color, gui_pane_part.share(args)),
                      .clip = args->clipped ? EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->clip,
                                                         .other = pane->clip)
                                            : pane->clip);
}

int gui_pane_part_share(const GuiPanePartCfg *args)
{
    return EMBED_CALL(pane_share, PaneCtx, .table = args->pane->table, .frame = args->pane->frame);
}

int gui_pane_part_count_draw(const GuiPanePartCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Rect row = args->clip;
    char digits[24];
    VerbaLinea count = {digits, sizeof(digits), 0ULL};
    mmgr_line_decimal(&count, args->count, 1u);
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = args->x);
    const int count_pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_COUNT_PAD);
    const float width = EMBED_CALL(gui_pane_part.text_width, GuiPanePartCfg, .pane = pane, .face = FACE_CODE,
                                   .size = GUI_PANE_COUNT_SIZE, .text = digits, .length = count.at);
    const int pill_width = (int)(width + 0.5f) + (2 * count_pad);
    const int pill_height =
        row.height - (2 * EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_COUNT_GAP));
    const Rect pill = {row.x + row.width - pad - pill_width, row.y + ((row.height - pill_height) / 2), pill_width,
                       pill_height};
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = pane->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = pill, .other = pane->clip),
               .radius = (unsigned int)(pill_height / 2), .color = FRAME_FADED(args->color, gui_pane_part.share(args)));
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = pane, .clipped = 1, .face = FACE_CODE,
                     .size = GUI_PANE_COUNT_SIZE, .x_f32 = (float)(pill.x + count_pad), .text = digits,
                     .length = count.at, .color = pane->palette->text_2, .clip = row);
    return pill.x;
}

void gui_pane_box_draw(const GuiPaneFieldCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Rect rect = args->rect;
    const int one = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = 1);
    const unsigned int radius =
        (unsigned int)EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = args->radius);
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = pane->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = pane->clip),
               .radius = radius,
               .color = FRAME_FADED(args->color, EMBED_CALL(gui_pane_part.share, GuiPanePartCfg, .pane = pane)));
    EMBED_CALL(
        raster_rect_color.round, RasterRectColorCfg, .raster = pane->raster,
        .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                           .one = (Rect){rect.x + one, rect.y + one, rect.width - (2 * one), rect.height - (2 * one)},
                           .other = pane->clip),
        .radius = (radius > (unsigned int)one) ? radius - (unsigned int)one : 0u,
        .color = FRAME_FADED(args->inside, EMBED_CALL(gui_pane_part.share, GuiPanePartCfg, .pane = pane)));
}

void gui_pane_button_draw(const GuiPaneFieldCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const int share = EMBED_CALL(gui_pane_part.share, GuiPanePartCfg, .pane = pane);
    const Color tint = (args->inside != 0u) ? args->inside : pane->palette->button;
    EMBED_CALL(glass_button.draw, GlassButtonCfg, .raster = pane->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect, .other = pane->clip),
               .radius =
                   (unsigned int)EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = args->radius),
               .tint = FRAME_FADED(tint, share), .grain = FRAME_FADED(pane->palette->grain, share),
               .lip = FRAME_FADED(args->color, share),
               .lip_width = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = 1));
}

Rect gui_pane_field_rect(const GuiPaneFieldCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_PAD_LEFT);
    const int box_pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_BOX_PAD);
    return (Rect){pane->rect.x + pad, args->y + box_pad, pane->rect.width - (2 * pad),
                  EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_BOX) - (2 * box_pad)};
}

void gui_pane_field_draw(const GuiPaneFieldCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Palette *const palette = pane->palette;
    const Rect field = args->rect;
    const int one = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = 1);
    EMBED_CALL(gui_pane_field.box_draw, GuiPaneFieldCfg, .pane = pane, .rect = field, .radius = GUI_PANE_RADIUS,
               .color = args->keys ? palette->signal : palette->line, .inside = palette->editor_background);
    const int field_pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_FIELD_PAD);
    const Rect text_clip = {field.x + one, field.y, args->right - field.x - one, field.height};
    const int empty = args->length == 0ULL;
    const float after = EMBED_CALL(
        gui_pane_part.text_draw, GuiPanePartCfg, .pane = pane, .clipped = 1, .face = FACE_CODE,
        .size = GUI_PANE_FIELD_SIZE, .x_f32 = (float)(field.x + field_pad),
        .text = empty ? args->placeholder : args->text,
        .length = empty ? cellul.len(&(CatenaFinitaCfg){.src = args->placeholder, .cap = 64ULL}) : args->length,
        .color = empty ? palette->text_3 : palette->text, .clip = text_clip);
    if (!args->keys)
    {
        return;
    }
    // the caret is after the text, at the field's start while the text is empty
    const int caret_pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_BOX_PAD);
    const int caret_x = empty ? field.x + field_pad : (int)(after + 0.5f);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = pane->raster,
               .rect = EMBED_CALL(
                   raster_one.rect_intersect, RasterOneCfg,
                   .one = (Rect){caret_x, field.y + caret_pad,
                                 EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_CARET),
                                 field.height - (2 * caret_pad)},
                   .other = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = text_clip, .other = pane->clip)),
               .color = FRAME_FADED(palette->caret, EMBED_CALL(gui_pane_part.share, GuiPanePartCfg, .pane = pane)));
}

void gui_pane_choice_draw(const GuiPaneFieldCfg *args)
{
    const GuiPaneCfg *const pane = args->pane;
    const Palette *const palette = pane->palette;
    const Rect row = args->rect;
    const int pad = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = GUI_PANE_PAD_LEFT);
    const int one = EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane, .x = 1);
    const Rect box = {row.x + pad, row.y + one, row.width - (2 * pad), row.height - (2 * one)};
    EMBED_CALL(gui_pane_field.button_draw, GuiPaneFieldCfg, .pane = pane, .rect = box, .radius = GUI_PANE_RADIUS,
               .color = args->pointed ? palette->hover : palette->line);
    (void)EMBED_CALL(gui_pane_part.text_draw, GuiPanePartCfg, .pane = pane, .clipped = 1, .face = FACE_HEAD,
                     .size = GUI_PANE_CHOICE_SIZE,
                     .x_f32 = (float)(box.x + EMBED_CALL(gui_pane_part.scaled, GuiPanePartCfg, .pane = pane,
                                                         .x = GUI_PANE_FIELD_PAD)),
                     .text = args->text, .length = args->length, .color = palette->text_2, .clip = box);
}

int gui_pane_key(const GuiPaneCfg *args)
{
    return (args->table != NULL) && (args->table->key != NULL) && pane_record(args)->keys && args->table->key(args);
}

int gui_pane_menu(const GuiPaneCfg *args)
{
    return (args->table != NULL) && (args->table->menu != NULL) && args->table->menu(args);
}
