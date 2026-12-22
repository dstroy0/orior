// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// viewpanels.c: the layout, the drawing and the drags of the panels of the views of r2d (viewpanels.h). The drag of a
// size copies the one of the terminal of tab (window_terminal_drag in ui/gui/src/window_input.c). The look of a tab
// copies the row of the tabs of tab (ui/gui/src/tabs.c). A tab stands on its own ground, with a line along its top
#include "viewpanels.h"

#include "../../../includes/window/pointer.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the names of the panels, as the Unity editor names them
static const char *const s_names[R2D_PANELS] = {"Hierarchy", "Inspector", "Animation", "Scene"};
#define R2D_PANEL_NAME_BYTES 16ULL

// the size of each panel that a drag sizes, in unscaled pixels
static int s_size[R2D_PANEL_SIZED] = {R2D_PANEL_HIERARCHY_WIDTH, R2D_PANEL_INSPECTOR_WIDTH, R2D_PANEL_ANIMATION_HEIGHT};

// The drag: its panel, or R2D_PANELS for none, then the place of its press and the size of the panel there. The place
// is in the pixels of the window, along the side that the panel sizes
static unsigned int s_held = R2D_PANELS;
static int s_held_from;
static int s_held_size;

// the space that sizes each panel, with its reach, as the last draw had it
static Rect s_grips[R2D_PANEL_SIZED];

// `pixels` of the page at the scale of the frame of the work
static int panels_scaled(const WorkCfg *work, int pixels)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = pixels, .scale = work->frame->scale);
}

// The size `wanted` of a panel where `room` pixels are there for it and the Scene. The Scene keeps its least side. In a
// room too small for both, the panel takes half
static int panels_bounded(const WorkCfg *work, int wanted, int room)
{
    const int most = room - panels_scaled(work, R2D_PANEL_SCENE_LEAST);
    const int least = panels_scaled(work, R2D_PANEL_LEAST);
    const int half = (room > 0) ? (room / 2) : 0;
    return (most < least) ? half : ((wanted < most) ? wanted : most);
}

// the width of the tab of `panel`: its name and the padding at each side. A check with no glyphs has the padding alone
static int panels_tab_width(const WorkCfg *work, unsigned int panel)
{
    const int pads = 2 * panels_scaled(work, R2D_PANEL_PAD);
    if (work->glyphs == NULL)
    {
        return pads;
    }
    // a text size is far inside an int, and a name of one word is a few dozen pixels
    const unsigned int size = (unsigned int)panels_scaled(work, (int)R2D_PANEL_TEXT_SIZE);
    const float wide = EMBED_CALL(
        glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = work->glyphs, .face = FACE_HEAD, .size = size,
        .text = s_names[panel],
        .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_names[panel], .cap = R2D_PANEL_NAME_BYTES));
    return (int)wide + 1 + pads;
}

// the space that sizes `panel` in `laid`, with the reach of a drag at each side of it
static Rect panels_grip(const WorkCfg *work, const R2dViewPanels *laid, unsigned int panel)
{
    const int reach = panels_scaled(work, R2D_PANEL_REACH);
    const Rect space = laid->space[panel];
    const int down = panel == R2D_PANEL_ANIMATION;
    const Rect grip = {space.x - (down ? 0 : reach), space.y - (down ? reach : 0),
                       space.width + (down ? 0 : (2 * reach)), space.height + (down ? (2 * reach) : 0)};
    return ((space.width > 0) && (space.height > 0)) ? grip : (Rect){0, 0, 0, 0};
}

void r2d_view_panels_laid(const R2dViewPanelsCfg *args)
{
    const WorkCfg *const work = args->work;
    R2dViewPanels *const laid = args->laid_out;
    const Rect rect = work->rect;
    *laid = (R2dViewPanels){0};
    const int space = panels_scaled(work, R2D_PANEL_SPACE);
    int size[R2D_PANEL_SIZED] = {0};
    int spaced[R2D_PANEL_SIZED] = {0};
    int room[R2D_PANEL_SIZED] = {rect.width, rect.width, rect.height};
    // the Inspector keeps its width first, and the Hierarchy takes its width from what stays
    const unsigned int order[R2D_PANEL_SIZED] = {R2D_PANEL_INSPECTOR, R2D_PANEL_HIERARCHY, R2D_PANEL_ANIMATION};
    for (unsigned int turn = 0u; turn < R2D_PANEL_SIZED; turn += 1u)
    {
        const unsigned int panel = order[turn];
        if ((args->shows & R2D_PANEL_BIT(panel)) == 0u)
        {
            continue;
        }
        spaced[panel] = space;
        size[panel] = panels_bounded(work, panels_scaled(work, s_size[panel]), room[panel] - space);
        room[R2D_PANEL_HIERARCHY] -= (panel == R2D_PANEL_INSPECTOR) ? (size[panel] + space) : 0;
    }
    // the three columns and the two rows, with a space at each side that sizes a panel
    const int left = size[R2D_PANEL_HIERARCHY] + spaced[R2D_PANEL_HIERARCHY];
    const int right = size[R2D_PANEL_INSPECTOR] + spaced[R2D_PANEL_INSPECTOR];
    const int foot = size[R2D_PANEL_ANIMATION] + spaced[R2D_PANEL_ANIMATION];
    const int across = rect.width - right;
    const int top = rect.height - foot;
    const Rect whole[R2D_PANELS] = {
        {rect.x, rect.y, size[R2D_PANEL_HIERARCHY], top},
        {rect.x + rect.width - size[R2D_PANEL_INSPECTOR], rect.y, size[R2D_PANEL_INSPECTOR], rect.height},
        {rect.x, rect.y + rect.height - size[R2D_PANEL_ANIMATION], across, size[R2D_PANEL_ANIMATION]},
        {rect.x + left, rect.y, across - left, top}};
    laid->space[R2D_PANEL_HIERARCHY] =
        (Rect){rect.x + size[R2D_PANEL_HIERARCHY], rect.y, spaced[R2D_PANEL_HIERARCHY], top};
    laid->space[R2D_PANEL_INSPECTOR] = (Rect){rect.x + across, rect.y, spaced[R2D_PANEL_INSPECTOR], rect.height};
    laid->space[R2D_PANEL_ANIMATION] = (Rect){rect.x, rect.y + top, across, spaced[R2D_PANEL_ANIMATION]};
    const int row = panels_scaled(work, R2D_PANEL_TAB);
    for (unsigned int panel = 0u; panel < R2D_PANELS; panel += 1u)
    {
        const Rect one = whole[panel];
        if ((one.width <= 0) || (one.height <= 0))
        {
            continue;
        }
        const int high = (row < one.height) ? row : one.height;
        const int wide = panels_tab_width(work, panel);
        laid->head[panel] = (Rect){one.x, one.y, one.width, high};
        laid->tab[panel] = (Rect){one.x, one.y, (wide < one.width) ? wide : one.width, high};
        laid->body[panel] = (Rect){one.x, one.y + high, one.width, one.height - high};
    }
}

// `rect` filled with `color`, no further than the view
static void panels_fill(const WorkCfg *work, Rect rect, Color color)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect),
               .color = color);
}

void r2d_view_panels_draw(const R2dViewPanelsCfg *args)
{
    const WorkCfg *const work = args->work;
    const R2dViewPanels *const laid = args->laid;
    const Palette *const palette = work->palette;
    const int line = panels_scaled(work, 2);
    for (unsigned int panel = 0u; panel < R2D_PANEL_SIZED; panel += 1u)
    {
        s_grips[panel] = panels_grip(work, laid, panel);
        panels_fill(work, laid->space[panel], palette->well);
    }
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size = (unsigned int)panels_scaled(work, (int)R2D_PANEL_TEXT_SIZE);
    for (unsigned int panel = 0u; panel < R2D_PANELS; panel += 1u)
    {
        const Rect head = laid->head[panel];
        const Rect tab = laid->tab[panel];
        if (tab.width <= 0)
        {
            continue;
        }
        panels_fill(work, laid->body[panel], (panel == R2D_PANEL_SCENE) ? palette->well : palette->surface);
        panels_fill(work, head, palette->well);
        panels_fill(work, (Rect){head.x, head.y + head.height - 1, head.width, 1}, palette->line);
        panels_fill(work, tab, palette->surface);
        panels_fill(work, (Rect){tab.x, tab.y, tab.width, line}, palette->tab_line);
        (void)EMBED_CALL(
            glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
            .face = FACE_HEAD, .size = size, .x_f32 = (float)(tab.x + panels_scaled(work, R2D_PANEL_PAD)),
            .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = work->glyphs, .face = FACE_HEAD,
                            .size = size, .top = tab.y, .pixel_height = tab.height),
            .text = s_names[panel],
            .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_names[panel], .cap = R2D_PANEL_NAME_BYTES),
            .color = palette->text,
            .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = tab, .other = work->rect));
    }
}

int r2d_view_panels_hit(const R2dViewPanelsCfg *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int panel = 0u; panel < R2D_PANEL_SIZED; panel += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = panels_grip(work, args->laid, panel),
                       .x = work->x, .y = work->y))
        {
            *args->at_out = panel;
            return 1;
        }
    }
    return 0;
}

void r2d_view_panels_held(const R2dViewPanelsCfg *args)
{
    if (args->at >= R2D_PANEL_SIZED)
    {
        return;
    }
    const Rect body = args->laid->body[args->at];
    const Rect head = args->laid->head[args->at];
    const int down = args->at == R2D_PANEL_ANIMATION;
    s_held = args->at;
    s_held_from = down ? args->work->y : args->work->x;
    s_held_size = down ? (head.height + body.height) : body.width;
}

int r2d_view_panels_moved(const R2dViewPanelsCfg *args)
{
    if (s_held >= R2D_PANEL_SIZED)
    {
        return 0;
    }
    const WorkCfg *const work = args->work;
    const int scale = (work->frame->scale > 0) ? work->frame->scale : SCALE_ONE;
    const int place = (s_held == R2D_PANEL_ANIMATION) ? work->y : work->x;
    // the Hierarchy grows to the right, and the two other panels grow toward the top and the left
    const int grown = (s_held == R2D_PANEL_HIERARCHY) ? (place - s_held_from) : (s_held_from - place);
    const int space = panels_scaled(work, R2D_PANEL_SPACE);
    // the room of the panel and the Scene: the panel's side now and the side of the Scene now
    const Rect scene = args->laid->body[R2D_PANEL_SCENE];
    const Rect body = args->laid->body[s_held];
    const int room = (s_held == R2D_PANEL_ANIMATION) ? (work->rect.height - space) : (body.width + scene.width);
    const int asked = (panels_bounded(work, s_held_size + grown, room) * SCALE_ONE) / scale;
    s_size[s_held] = (asked > R2D_PANEL_LEAST) ? asked : R2D_PANEL_LEAST;
    return 1;
}

int r2d_view_panels_released(const R2dViewPanelsCfg *args)
{
    (void)args;
    const int ran = s_held < R2D_PANEL_SIZED;
    s_held = R2D_PANELS;
    return ran;
}

unsigned int r2d_view_panels_pointed(const R2dViewPanelsCfg *args)
{
    unsigned int on = s_held;
    for (unsigned int panel = 0u; (on == R2D_PANELS) && (panel < R2D_PANEL_SIZED); panel += 1u)
    {
        const int over =
            EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = s_grips[panel], .x = args->x, .y = args->y);
        on = over ? panel : on;
    }
    return (on == R2D_PANELS) ? POINTER_ARROW : ((on == R2D_PANEL_ANIMATION) ? POINTER_RESIZE_NS : POINTER_RESIZE_EW);
}

int r2d_view_panels_size(const R2dViewPanelsCfg *args)
{
    return (args->at < R2D_PANEL_SIZED) ? s_size[args->at] : 0;
}

void r2d_view_panels_size_set(const R2dViewPanelsCfg *args)
{
    if ((args->at < R2D_PANEL_SIZED) && (args->size >= R2D_PANEL_LEAST))
    {
        s_size[args->at] = args->size;
    }
}
