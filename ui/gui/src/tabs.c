// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tabs.c: the tabs row. Each tab is as wide as its padding, the mark of changes not saved where it has them, its name
// and its close mark. The tabs are in one strip, and the row shows the part of the strip from the frame's
// `tabs_left`. The row's edges cut the tabs that cross them
#include "tabs.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/window/block.h"
#include "../../../includes/window/lights.h"
#include "../../cli/src/editor/marks.h"
#include "../../cli/src/notebooks/notebook_cells.h"

// the close mark's text, and its text while the close waits on a second
static const char s_close[] = "\xc3\x97";
static const char s_close_waiting[] = "\xc3\x97?";

// A tab's place in the column down the side, each a count of pixels from the column's head before its scroll. That is
// the top of its row and its row's height, 0 where its group folds. Then whether a group's header goes before it, and
// the header's top
typedef struct
{
    int top;
    int tall;
    int headed;
    int header_top;
} TabsPlace;

const char *gui_tab_name(const GuiTabsCfg *args)
{
    // the tab's path copied into the tabs' own buffer, its name inside it, which the caller reads before the next tab
    static char s_tab_path[PATH_MAX_LEN];
    const char *const name = view_name_at(&(ViewAtCfg){.at = args->at, .path_out = s_tab_path});
    *args->length = (name != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = name, .cap = PATH_MAX_LEN}) : 0ULL;
    return (name != NULL) ? name : "";
}

typedef struct
{
    Glyphs *glyphs;
    unsigned int tab;
    unsigned int size;
    int scale;
    unsigned long long *length;
    const GuiTabsGlyphsFrameCfg *drawn;
    unsigned int count;
    Raster *raster;
    Rect box;
    Rect clip;
    unsigned int radius;
    unsigned int corners;
    Color color;
    char *group;
    const WindowFrame *frame;
    char *text_out;
} TabsCtx;

// the shown tab's tint over its box, cut to `clip`. That is `color` at its own alpha along the box's edges, down to
// nothing at the box's center. Each pixel's alpha is the greater of its shares across and down from the center. The
// code leaves a pixel outside a rounded top corner as it is
EMBED_INLINE void tabs_tint_draw(const TabsCtx *args)
{
    Raster *const raster = args->raster;
    const Rect box = args->box;
    const Rect met = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->clip,
                                   .other = (Rect){0, 0, (int)raster->width, (int)raster->height});
    if ((box.width <= 0) || (box.height <= 0) || EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = met))
    {
        return;
    }
    const float half_width = (float)box.width / 2.0f;
    const float half_height = (float)box.height / 2.0f;
    const float center_x = (float)box.x + half_width;
    const float center_y = (float)box.y + half_height;
    const float radius = (float)args->radius;
    const unsigned int edge_alpha = ALPHA_OF(args->color);
    for (int y = met.y; y < met.y + met.height; y += 1)
    {
        Color *const row = raster->pixels + ((unsigned long long)(unsigned int)y * raster->width);
        const float down = ((float)y + 0.5f) - center_y;
        for (int x = met.x; x < met.x + met.width; x += 1)
        {
            const float across = ((float)x + 0.5f) - center_x;
            // a top corner rounded: the code leaves the pixel where it lies past the corner's arc
            const int at_left = across < -(half_width - radius);
            const int at_right = across > half_width - radius;
            const int at_top = down < -(half_height - radius);
            if (at_top && ((at_left && ((args->corners & RASTER_CORNER_TOP_LEFT) != 0u)) ||
                           (at_right && ((args->corners & RASTER_CORNER_TOP_RIGHT) != 0u))))
            {
                const float corner_x = arith_abs_f32(across) - (half_width - radius);
                const float corner_y = -down - (half_height - radius);
                if ((corner_x * corner_x) + (corner_y * corner_y) > radius * radius)
                {
                    continue;
                }
            }
            const float share_x = arith_abs_f32(across) / half_width;
            const float share_y = arith_abs_f32(down) / half_height;
            const float share = (share_x > share_y) ? share_x : share_y;
            // the share is within 1. Thus the alpha is within the color's own, a byte
            const unsigned int alpha = (unsigned int)(((float)edge_alpha * share) + 0.5f);
            row[(unsigned int)x] =
                EMBED_CALL(raster_color.over, RasterCfg, .color = (args->color & 0x00ffffffu) | (alpha << 24u),
                           .background_color = row[(unsigned int)x]);
        }
    }
}

// the close mark the tab `tab` shows, ×? while its close waits on a second, its length into `length`
EMBED_INLINE const char *tabs_close_text(const TabsCtx *args)
{
    const int closing = view_closing(&(ViewAtCfg){.at = args->tab});
    *args->length = closing ? (sizeof(s_close_waiting) - 1u) : (sizeof(s_close) - 1u);
    return closing ? s_close_waiting : s_close;
}

// whether the tab `tab` has changes not saved, in its text or in the notebook open under its key
EMBED_INLINE int tabs_changed(const TabsCtx *args)
{
    char key[NAME_MAX_LEN];
    return editor_view_key(&(ViewAtCfg){.at = args->tab, .key_out = key}) &&
           (EMBED_CALL(view_table.modified, ViewCfg, .key = key) ||
            EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = key));
}

// the width the dot of changes not saved and the gap after it take before the tab `tab`'s name, 0 where it has none
EMBED_INLINE int tabs_changed_width(const TabsCtx *args)
{
    if (!tabs_changed(args))
    {
        return 0;
    }
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_DOT, .scale = args->scale) +
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_GAP, .scale = args->scale);
}

// the place of the mark of the tab `tab`'s file, CLI_MARKS_MAX where it has none
EMBED_INLINE unsigned int tabs_mark_of(const TabsCtx *args)
{
    char path[PATH_MAX_LEN];
    return view_path_at(&(ViewAtCfg){.at = args->tab, .path_out = path})
               ? EMBED_CALL(cli_marks.place, CliMarksCfg, .path = path)
               : CLI_MARKS_MAX;
}

// The number of the mark of the tab `tab`'s file, its place plus one, into `text_out`, sized for 8 bytes. The length,
// 0 where the file has no mark
EMBED_INLINE unsigned long long tabs_mark_text(const TabsCtx *args)
{
    const unsigned int place = EMBED_CALL(tabs_mark_of, TabsCtx, .tab = args->tab);
    if (place >= CLI_MARKS_MAX)
    {
        args->text_out[0] = '\0';
        return 0ULL;
    }
    VerbaLinea line = {args->text_out, 8u, 0ULL};
    mmgr_line_decimal(&line, place + 1u, 1u);
    return mmgr_line_finish(&line);
}

// the width that the number of the tab `tab`'s mark and the gap after it take before its name, 0 where it has none
EMBED_INLINE int tabs_mark_width(const TabsCtx *args)
{
    char number[8];
    const unsigned long long length = EMBED_CALL(tabs_mark_text, TabsCtx, .tab = args->tab, .text_out = number);
    if (length == 0ULL)
    {
        return 0;
    }
    const float width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = args->glyphs,
                                   .face = FACE_CODE, .size = args->size, .text = number, .length = length);
    return (int)arith_round_f32(width) +
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_GAP, .scale = args->scale);
}

// A tab's width: its padding each side, the mark of changes not saved and the number of its file's mark. Then its
// name, the gap and the close mark with its padding
EMBED_INLINE int tabs_width(const TabsCtx *args)
{
    Glyphs *glyphs = args->glyphs;
    const unsigned int tab = args->tab;
    unsigned int size = args->size;
    int scale = args->scale;
    unsigned long long length = 0ULL;
    const char *const name = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = tab, .length = &length);
    const float text = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs,
                                  .face = FACE_CODE, .size = size, .text = name, .length = length);
    unsigned long long close_length = 0ULL;
    const char *const close_text = EMBED_CALL(tabs_close_text, TabsCtx, .tab = tab, .length = &close_length);
    const float close = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs,
                                   .face = FACE_CODE, .size = size, .text = close_text, .length = close_length);
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_PAD_LEFT, .scale = scale) +
           EMBED_CALL(tabs_changed_width, TabsCtx, .glyphs = glyphs, .tab = tab, .size = size, .scale = scale) +
           EMBED_CALL(tabs_mark_width, TabsCtx, .glyphs = glyphs, .tab = tab, .size = size, .scale = scale) +
           (int)arith_round_f32(text) +
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_GAP, .scale = scale) +
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLOSE_PAD, .scale = scale) +
           (int)arith_round_f32(close) +
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLOSE_PAD, .scale = scale) +
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_PAD_RIGHT, .scale = scale);
}

// A group's first tab has a group, and the tab before it has another group or none. Whether the tab `tab` is one,
// with its group into `group`, sized VIEW_GROUP
EMBED_INLINE int tabs_group_first(const TabsCtx *args)
{
    if (!view_group_at(&(ViewAtCfg){.at = args->tab, .group_out = args->group}) || (args->group[0] == '\0'))
    {
        return 0;
    }
    if (args->tab == 0u)
    {
        return 1;
    }
    char before[VIEW_GROUP];
    (void)view_group_at(&(ViewAtCfg){.at = args->tab - 1u, .group_out = before});
    return !cellul.eq(&(CatenaFinitaCfg){.src = before, .other = args->group, .cap = VIEW_GROUP});
}

// the width of the label of `group`: its padding each side, its name and the space after it
EMBED_INLINE int tabs_group_width(const TabsCtx *args)
{
    const float text = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = args->glyphs,
                                  .face = FACE_CODE, .size = args->size, .text = args->group,
                                  .length = cellul.len(&(CatenaFinitaCfg){.src = args->group, .cap = VIEW_GROUP}));
    return (2 *
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_GROUP_PAD, .scale = args->scale)) +
           (int)arith_round_f32(text) +
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = args->scale);
}

// the width of the label before the tab `tab`, 0 where the tab is not its group's first
EMBED_INLINE int tabs_label_width(const TabsCtx *args)
{
    char group[VIEW_GROUP];
    if (!EMBED_CALL(tabs_group_first, TabsCtx, .tab = args->tab, .group = group))
    {
        return 0;
    }
    return EMBED_CALL(tabs_group_width, TabsCtx, .glyphs = args->glyphs, .size = args->size, .scale = args->scale,
                      .group = group);
}

// the width of the tab `tab` in the row, 0 where its group folds
EMBED_INLINE int tabs_shown_width(const TabsCtx *args)
{
    if (view_folded(&(ViewAtCfg){.at = args->tab}))
    {
        return 0;
    }
    return EMBED_CALL(tabs_width, TabsCtx, .glyphs = args->glyphs, .tab = args->tab, .size = args->size,
                      .scale = args->scale);
}

// The left of the label before the tab `tab` in the row. That is the row's start, then each tab before with its label
EMBED_INLINE int tabs_left(const TabsCtx *args)
{
    const WindowFrame *const frame = args->frame;
    const unsigned int count = editor_view_count();
    // the tabs are clear of the work's lines: room before the first
    const int clear =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = frame->scale);
    // the code slides the strip of tabs left by the pixels that the row holds left of its view
    int x = frame->tabs.x + clear - frame->tabs_left;
    for (unsigned int each = 0u; (each < args->tab) && (each < count); each += 1u)
    {
        x += EMBED_CALL(tabs_label_width, TabsCtx, .glyphs = args->glyphs, .tab = each, .size = args->size,
                        .scale = frame->scale) +
             EMBED_CALL(tabs_shown_width, TabsCtx, .glyphs = args->glyphs, .tab = each, .size = args->size,
                        .scale = frame->scale);
    }
    return x;
}

// the row's rectangle at the x and the width of `box`, less the room above and the line
EMBED_INLINE Rect tabs_row_rect(const TabsCtx *args)
{
    const WindowFrame *const frame = args->frame;
    const int clear =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = frame->scale);
    // a tab is whole in the row, which the claim lifts out of the work's head
    return (Rect){args->box.x, frame->tabs_row.y + clear, args->box.width,
                     frame->tabs_row.height - clear -
                         EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = frame->scale)};
}

// the tabs whose marks the column reads, CLI_VIEWS of the views. A tab past them reads as one with no mark
#define TABS_MARKS_READ 64u

// whether the column down the side narrows to its tabs' marks, as it does while the editor splits
EMBED_INLINE int tabs_narrow(const TabsCtx *args)
{
    return args->frame->tabs_down && (args->frame->split_mode != FRAME_SPLIT_OFF);
}

// the height of one row of the column, a tab's or a header's: as tall as a tab of the row
EMBED_INLINE int tabs_column_row(const TabsCtx *args)
{
    const int scale = args->frame->scale;
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TABS_HEIGHT, .scale = scale) -
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = scale) -
           EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale);
}

// The place of the tab `tab` in the column, or of the column's end where `tab` is the count of the tabs. The marked
// files come first, in the order of their marks. The other tabs follow in their own order. A header goes before the
// first of each group's tabs, and a folded group's tabs have no height under it
EMBED_INLINE TabsPlace tabs_column_place(const TabsCtx *args)
{
    const unsigned int count = editor_view_count();
    const int row = EMBED_CALL(tabs_column_row, TabsCtx, .frame = args->frame);
    const int step = row + EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_SPACE,
                                      .scale = args->frame->scale);
    unsigned int mark[TABS_MARKS_READ];
    unsigned int marked = 0u;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if (each < TABS_MARKS_READ)
        {
            mark[each] = EMBED_CALL(tabs_mark_of, TabsCtx, .tab = each);
            marked += (mark[each] < CLI_MARKS_MAX) ? 1u : 0u;
        }
    }
    TabsPlace place = {0, 0, 0, 0};
    const int tab_marked = (args->tab < count) && (args->tab < TABS_MARKS_READ) && (mark[args->tab] < CLI_MARKS_MAX);
    if (tab_marked)
    {
        // a marked tab's rank is the count of the marks before its own
        unsigned int rank = 0u;
        for (unsigned int each = 0u; (each < count) && (each < TABS_MARKS_READ); each += 1u)
        {
            rank += (mark[each] < mark[args->tab]) ? 1u : 0u;
        }
        // the ranks are fewer than an int counts
        place.top = (int)rank * step;
        place.tall = row;
        return place;
    }
    // the marked tabs are fewer than an int counts
    int y = (int)marked * step;
    char last[VIEW_GROUP] = "";
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if ((each < TABS_MARKS_READ) && (mark[each] < CLI_MARKS_MAX))
        {
            continue;
        }
        char group[VIEW_GROUP];
        const int grouped = view_group_at(&(ViewAtCfg){.at = each, .group_out = group}) && (group[0] != '\0');
        const int headed = grouped && !cellul.eq(&(CatenaFinitaCfg){.src = group, .other = last, .cap = VIEW_GROUP});
        memor.cpy(&(MemoriaCfg){.dst = last,
                                .src = grouped ? group : "",
                                .bytes = grouped ? cellul.len(&(CatenaFinitaCfg){.src = group, .cap = VIEW_GROUP}) +
                                                       1ULL
                                                 : 1ULL});
        if (headed && (each == args->tab))
        {
            place.headed = 1;
            place.header_top = y;
        }
        y += headed ? step : 0;
        const int folded = view_folded(&(ViewAtCfg){.at = each});
        if (each == args->tab)
        {
            place.top = y;
            place.tall = folded ? 0 : row;
            return place;
        }
        y += folded ? 0 : step;
    }
    place.top = y;
    return place;
}

// The tabs of the group of the tab `tab` under its header in the column: those with no mark. 0 where the tab has no
// group
EMBED_INLINE unsigned int tabs_column_count(const TabsCtx *args)
{
    char group[VIEW_GROUP];
    if (!view_group_at(&(ViewAtCfg){.at = args->tab, .group_out = group}) || (group[0] == '\0'))
    {
        return 0u;
    }
    const unsigned int count = editor_view_count();
    unsigned int held = 0u;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        char other[VIEW_GROUP];
        held += (view_group_at(&(ViewAtCfg){.at = each, .group_out = other}) &&
                 cellul.eq(&(CatenaFinitaCfg){.src = other, .other = group, .cap = VIEW_GROUP}) &&
                 (EMBED_CALL(tabs_mark_of, TabsCtx, .tab = each) >= CLI_MARKS_MAX))
                    ? 1u
                    : 0u;
    }
    return held;
}

// A row of the column, `box.y` pixels from its head and `box.height` high, put on the screen. It starts past the room
// above, less the column's scroll. It spans the column less its room each side
EMBED_INLINE Rect tabs_column_rect(const TabsCtx *args)
{
    const WindowFrame *const frame = args->frame;
    const int clear =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = frame->scale);
    const int across = frame->tabs.width - (2 * clear);
    return (Rect){frame->tabs.x + clear, frame->tabs.y + clear + args->box.y - frame->tabs_left,
                     (across > 0) ? across : 0, args->box.height};
}

Rect gui_tab_rect(const GuiTabsGlyphsCfg *args)
{
    if (args->frame->tabs_down)
    {
        const TabsPlace place = EMBED_CALL(tabs_column_place, TabsCtx, .frame = args->frame, .tab = args->at);
        const Rect rect =
            EMBED_CALL(tabs_column_rect, TabsCtx, .frame = args->frame, .box = (Rect){0, place.top, 0, place.tall});
        // the column's end has no width, as the row's end has none
        return (args->at < editor_view_count()) ? rect : (Rect){rect.x, rect.y, 0, 0};
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = args->frame->scale);
    const int scale = args->frame->scale;
    const int x =
        EMBED_CALL(tabs_left, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size, .frame = args->frame) +
        EMBED_CALL(tabs_label_width, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size, .scale = scale);
    const int pixel_width = (args->at < editor_view_count())
                                ? EMBED_CALL(tabs_shown_width, TabsCtx, .glyphs = args->glyphs, .tab = args->at,
                                             .size = size, .scale = scale)
                                : 0;
    return EMBED_CALL(tabs_row_rect, TabsCtx, .frame = args->frame, .box = (Rect){x, 0, pixel_width, 0});
}

Rect gui_tab_group_rect(const GuiTabsGlyphsCfg *args)
{
    if (args->frame->tabs_down)
    {
        const TabsPlace place = EMBED_CALL(tabs_column_place, TabsCtx, .frame = args->frame, .tab = args->at);
        const Rect rect = EMBED_CALL(
            tabs_column_rect, TabsCtx, .frame = args->frame,
            .box = (Rect){0, place.header_top, 0, EMBED_CALL(tabs_column_row, TabsCtx, .frame = args->frame)});
        return place.headed ? rect : (Rect){rect.x, rect.y, 0, 0};
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = args->frame->scale);
    const int x =
        EMBED_CALL(tabs_left, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size, .frame = args->frame);
    const int pixel_width = EMBED_CALL(tabs_label_width, TabsCtx, .glyphs = args->glyphs, .tab = args->at, .size = size,
                                       .scale = args->frame->scale);
    return EMBED_CALL(tabs_row_rect, TabsCtx, .frame = args->frame, .box = (Rect){x, 0, pixel_width, 0});
}

int gui_tabs_whole(const GuiTabsGlyphsCfg *args)
{
    // the place after the last tab, put back by the slide, less the row's left edge. The column counts down its side
    const Rect after = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = args->glyphs,
                                     .frame = args->frame, .at = editor_view_count());
    return args->frame->tabs_down ? (after.y + args->frame->tabs_left - args->frame->tabs.y)
                                  : (after.x + args->frame->tabs_left - args->frame->tabs.x);
}

Rect gui_tab_close_rect(const GuiTabsGlyphsCfg *args)
{
    Glyphs *glyphs = args->glyphs;
    const Rect rect =
        EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = glyphs, .frame = args->frame, .at = args->at);
    // the narrow column shows each tab's mark alone, with no close mark
    if (EMBED_CALL(tabs_narrow, TabsCtx, .frame = args->frame))
    {
        return (Rect){rect.x + rect.width, rect.y, 0, rect.height};
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = args->frame->scale);
    unsigned long long close_length = 0ULL;
    const char *const close_text = EMBED_CALL(tabs_close_text, TabsCtx, .tab = args->at, .length = &close_length);
    const float close = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs,
                                   .face = FACE_CODE, .size = size, .text = close_text, .length = close_length);
    const int pixel_width = (2 * EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLOSE_PAD,
                                            .scale = args->frame->scale)) +
                            (int)arith_round_f32(close);
    return (Rect){rect.x + rect.width -
                         EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_PAD_RIGHT,
                                    .scale = args->frame->scale) -
                         pixel_width,
                     rect.y, pixel_width, rect.height};
}

int gui_tabs_hit(const GuiTabsGlyphsFrameCountCfg *args)
{
    unsigned int *at = args->at_pointer;
    int *closing = args->closing;
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->frame->tabs, .x = args->x,
                    .y = args->y))
    {
        return 0;
    }
    const unsigned int count = editor_view_count();
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if ((args->grouped != NULL) &&
            EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .glyphs = args->glyphs,
                                          .frame = args->frame, .at = each),
                       .x = args->x, .y = args->y))
        {
            *at = each;
            *closing = 0;
            *args->grouped = 1;
            return 1;
        }
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = args->glyphs,
                                          .frame = args->frame, .at = each),
                       .x = args->x, .y = args->y))
        {
            *at = each;
            *closing = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                  .rect = EMBED_CALL(gui_tabs_glyphs.tab_close_rect, GuiTabsGlyphsCfg,
                                                     .glyphs = args->glyphs, .frame = args->frame, .at = each),
                                  .x = args->x, .y = args->y);
            return 1;
        }
    }
    return 0;
}

// The beads over the first GUI_TABS_BEADS tabs of `count`, drawn as their presses are at `time_ms`. The code lays the
// atlas out for the widest tab in the tab's shape. Each tab's cell is at its place in the row's whole strip with the
// row at rest, lit by the window's lights. It goes over the second segment of the block's tab beads part. A cell at the
// row's rest, the frame's tabs_rest, keeps its bake while the claim and a side pane move the row. The code draws the
// bead where the tab is, and gives 0, as no tab waits to bake
EMBED_INLINE unsigned int tabs_beads_draw(const TabsCtx *args)
{
    const GuiTabsGlyphsFrameCfg *const drawn = args->drawn;
    const WindowFrame *const frame = drawn->frame;
    const int scale = frame->scale;
    const unsigned int tools = (args->count < GUI_TABS_BEADS) ? args->count : GUI_TABS_BEADS;
    if ((drawn->buttons == NULL) || (tools == 0u))
    {
        return 0u;
    }
    const int pad = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_PAD, .scale = scale);
    const int reach = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = BEAD_REACH, .scale = scale);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = scale);
    const int radius = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_RADIUS, .scale = scale);
    // a tab at the row's rest: the tab clear of the row's top and its line, at its own offset along the row
    const int clear = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_CLEAR, .scale = scale);
    const int rest_top = frame->tabs_rest.y + clear;
    const int tall = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = TABS_HEIGHT, .scale = scale) -
                     clear - EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale);
    Rect cells[GUI_TABS_BEADS];
    Rect placed[GUI_TABS_BEADS];
    int widest = 0;
    for (unsigned int at = 0u; at < tools; at += 1u)
    {
        const Rect rect =
            EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = drawn->glyphs, .frame = frame, .at = at);
        // A folded tab has no box, and its cell is one pixel wide, which the draw skips. A tab of the column has its
        // whole row for its box, as the column's gap lies between the rows. Its cell rests down the column
        if (frame->tabs_down)
        {
            const int shown = (rect.width > 0) && (rect.height > 0);
            cells[at] = (Rect){frame->tabs_rest.x + (rect.x - frame->tabs.x) - pad,
                                  frame->tabs_rest.y + (rect.y - frame->tabs.y) + frame->tabs_left - pad,
                                  shown ? rect.width : 1, tall};
            placed[at] = (Rect){rect.x - pad, rect.y - pad, shown ? rect.width : 0, tall};
            widest = (cells[at].width > widest) ? cells[at].width : widest;
            continue;
        }
        const int wide = (rect.width > gap) ? (rect.width - gap) : 1;
        cells[at] = (Rect){frame->tabs_rest.x + (rect.x - frame->tabs.x) + frame->tabs_left - pad, rest_top - pad,
                              wide, tall};
        placed[at] = (Rect){rect.x - pad, rect.y - pad, (rect.width > gap) ? wide : 0, tall};
        widest = (cells[at].width > widest) ? cells[at].width : widest;
    }
    Light lights[LIGHTS_MAX];
    const unsigned int light_count =
        EMBED_CALL(lights_table.lights, LightsCfg, .lights = lights, .frame = frame);
    // the sides are a few pixels, which an unsigned int holds
    const ButtonsBakeCfg sizes = {.width = (unsigned int)widest,
                                     .height = (unsigned int)tall,
                                     .pad = (unsigned int)pad,
                                     .reach = (reach < 3) ? 3u : (unsigned int)reach,
                                     .tools = tools};
    unsigned char *const span = EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_TAB_BEADS,
                                           .segment = 1u, .bytes = buttons_bake_table.bytes(&sizes));
    if (!EMBED_CALL(buttons_bake_table.bake, ButtonsBakeCfg, .buttons = drawn->buttons,
                    .palette = drawn->palette, .width = sizes.width, .height = sizes.height, .pad = sizes.pad,
                    .reach = sizes.reach, .shape = BEAD_SHAPE_TAB, .radius = (unsigned int)radius, .cells = cells,
                    .tools = tools, .lights = lights, .light_count = light_count, .pixels = (Color *)(void *)span))
    {
        return 0u;
    }
    for (unsigned int at = 0u; at < tools; at += 1u)
    {
        if (placed[at].width == 0)
        {
            continue;
        }
        // the beads fade with the row's share as the claim lifts it away; a share is within FIXED_ONE
        EMBED_CALL(buttons_draw_table.draw, ButtonsDrawCfg, .buttons = drawn->buttons, .raster = drawn->raster,
                   .tool = at, .x = placed[at].x, .y = placed[at].y, .time_ms = drawn->time_ms, .clip = frame->tabs,
                   .fade = (unsigned int)(255 - ((255 * frame->tabs_share) / FIXED_ONE)));
    }
    return 0u;
}

// The corners of a box cut to the tabs' rectangle that stay round: its top corners, less each that the cut takes. The
// row cuts a box at its sides, and the column at its top
EMBED_INLINE unsigned int tabs_corners(const TabsCtx *args)
{
    const Rect met = args->clip;
    const Rect box = args->box;
    if (args->frame->tabs_down)
    {
        return (met.y == box.y) ? (RASTER_CORNER_TOP_LEFT | RASTER_CORNER_TOP_RIGHT) : 0u;
    }
    return ((met.x == box.x) ? RASTER_CORNER_TOP_LEFT : 0u) |
           ((met.x + met.width == box.x + box.width) ? RASTER_CORNER_TOP_RIGHT : 0u);
}

// The label of the group of the tab `tab` in `box`, cut to the row. It is a box with round top corners, filled in
// `color` at a quarter of its alpha, with an edge in `color`. The group's name goes on it in `color`. In the column,
// the label is the group's header, and the count of its tabs goes at its right end. The narrow column's header shows
// the count alone
EMBED_INLINE void tabs_label_draw(const TabsCtx *args)
{
    const GuiTabsGlyphsFrameCfg *const drawn = args->drawn;
    const int scale = drawn->frame->scale;
    const Rect met =
        EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->box, .other = drawn->frame->tabs);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = met))
    {
        return;
    }
    char group[VIEW_GROUP];
    (void)view_group_at(&(ViewAtCfg){.at = args->tab, .group_out = group});
    const unsigned int radius =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_RADIUS, .scale = scale);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = scale);
    // the column's gap lies between its rows, and a box there takes its whole row
    const Rect box = {met.x, met.y, drawn->frame->tabs_down ? met.width : (met.width - gap), met.height};
    const unsigned int top =
        EMBED_CALL(tabs_corners, TabsCtx, .frame = drawn->frame, .box = args->box, .clip = met);
    const int pad = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_GROUP_PAD, .scale = scale);
    if (drawn->frame->tabs_down)
    {
        char counted[16];
        VerbaLinea count_line = {counted, sizeof(counted), 0ULL};
        mmgr_line_decimal(&count_line, EMBED_CALL(tabs_column_count, TabsCtx, .tab = args->tab), 1u);
        const unsigned long long count_length = mmgr_line_finish(&count_line);
        const float count_width =
            EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = drawn->glyphs,
                       .face = FACE_CODE, .size = args->size, .text = counted, .length = count_length);
        const int narrow = EMBED_CALL(tabs_narrow, TabsCtx, .frame = drawn->frame);
        // the count at the right end, or in the middle of the narrow column's header
        const float count_x = narrow ? ((float)args->box.x + (((float)args->box.width - count_width) / 2.0f))
                                     : ((float)(args->box.x + args->box.width - pad) - count_width);
        // the narrow header has no room for the name
        if (narrow)
        {
            group[0] = '\0';
        }
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = drawn->raster, .rect = box,
                   .radius = radius, .color = FRAME_FADED(args->color, FIXED_ONE / 4), .corners = top);
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = drawn->raster, .rect = box,
                   .radius = radius, .color = args->color, .corners = top,
                   .stroke = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale));
        const int baseline =
            EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = drawn->glyphs, .face = FACE_CODE,
                       .size = args->size, .top = args->box.y, .pixel_height = args->box.height);
        (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = drawn->raster,
                         .glyphs = drawn->glyphs, .face = FACE_CODE, .size = args->size, .x_f32 = count_x,
                         .y = baseline, .text = counted, .length = count_length, .color = args->color, .clip = met);
        // the name ends short of the count, cut by the room the count leaves
        const Rect named = {met.x, met.y, (int)count_x - met.x - pad, met.height};
        (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = drawn->raster,
                         .glyphs = drawn->glyphs, .face = FACE_CODE, .size = args->size,
                         .x_f32 = (float)(args->box.x + pad), .y = baseline, .text = group,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = group, .cap = VIEW_GROUP}),
                         .color = args->color,
                         .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = named, .other = met));
        return;
    }
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = drawn->raster, .rect = box,
               .radius = radius, .color = FRAME_FADED(args->color, FIXED_ONE / 4), .corners = top);
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = drawn->raster, .rect = box,
               .radius = radius, .color = args->color, .corners = top,
               .stroke = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale));
    const int baseline =
        EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = drawn->glyphs, .face = FACE_CODE,
                   .size = args->size, .top = args->box.y, .pixel_height = args->box.height);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = drawn->raster,
                     .glyphs = drawn->glyphs, .face = FACE_CODE, .size = args->size,
                     .x_f32 = (float)(args->box.x + EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                               .pixels = GUI_TAB_GROUP_PAD, .scale = scale)),
                     .y = baseline, .text = group,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = group, .cap = VIEW_GROUP}),
                     .color = args->color, .clip = met);
}

unsigned int gui_tabs_draw(const GuiTabsGlyphsFrameCfg *args)
{
    Raster *raster = args->raster;
    Glyphs *glyphs = args->glyphs;
    const int scale = args->frame->scale;
    const int one = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 1, .scale = scale);
    // the row's colors at the shown share of it, as the claim fades the row while it lifts it away. The row that is
    // away has nothing to draw, as its beads, cut to a row of no height, would draw whole
    const int share = args->frame->tabs_share;
    if (share <= 0)
    {
        return 0u;
    }
    const Color line_color = FRAME_FADED(args->palette->line, share);
    const Color displayed_line = FRAME_FADED(args->palette->tab_line, share);
    const Color box_line = FRAME_FADED(args->palette->widget_line, share);
    const Color ground = FRAME_FADED(args->palette->tab_background, share);
    const Color ground_idle = FRAME_FADED(args->palette->tab_inactive, share);
    const Color mark = FRAME_FADED(args->palette->hover, share);
    const Color text = FRAME_FADED(args->palette->text, share);
    const Color text_2 = FRAME_FADED(args->palette->text_2, share);
    const Color text_3 = FRAME_FADED(args->palette->text_3, share);
    // the row's line along its foot, and the column's down its right edge
    const Rect edge = args->frame->tabs_down
                             ? (Rect){args->frame->tabs.x + args->frame->tabs.width - one, args->frame->tabs.y, one,
                                         args->frame->tabs.height}
                             : (Rect){args->frame->tabs.x, args->frame->tabs.y + args->frame->tabs.height - one,
                                         args->frame->tabs.width, one};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster, .rect = edge, .color = line_color);
    const int narrow = EMBED_CALL(tabs_narrow, TabsCtx, .frame = args->frame);
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = (int)GUI_TAB_SIZE, .scale = scale);
    const unsigned int count = editor_view_count();
    const int displayed = editor_view_displayed();
    const Color group_colors[GUI_TAB_GROUP_COLORS] = {args->palette->signal, args->palette->link,
                                                         args->palette->note,   args->palette->warning,
                                                         args->palette->number, args->palette->hover};
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_SPACE, .scale = scale);
    const int line_height =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_LINE, .scale = scale);
    // the groups met along the row, the color of the last, and the right end of its line so far
    unsigned int groups = 0u;
    Color group_color = 0u;
    int line_to = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Rect label =
            EMBED_CALL(gui_tabs_glyphs.group_rect, GuiTabsGlyphsCfg, .glyphs = glyphs, .frame = args->frame, .at = at);
        if (label.width > 0)
        {
            group_color = FRAME_FADED(group_colors[groups % GUI_TAB_GROUP_COLORS], share);
            groups += 1u;
            EMBED_CALL(tabs_label_draw, TabsCtx, .drawn = args, .tab = at, .box = label, .color = group_color,
                       .size = size);
            line_to = label.x + label.width - gap;
        }
        const Rect rect =
            EMBED_CALL(gui_tabs_glyphs.tab_rect, GuiTabsGlyphsCfg, .glyphs = glyphs, .frame = args->frame, .at = at);
        // The code does not draw a tab left of the row's view, or the tabs after one right of it. The column's order is
        // not the tabs' own, and the code cuts each tab there alone
        if (!args->frame->tabs_down && (rect.x >= args->frame->tabs.x + args->frame->tabs.width))
        {
            break;
        }
        const Rect met =
            EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = args->frame->tabs);
        if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = met))
        {
            continue;
        }
        // the tabs are fewer than an int counts
        const int shown = (int)at == displayed;
        // Each tab is a box, its top corners rounded and its foot open on the row's line. A line one pixel wide goes up
        // its sides and over its top, and a gap goes before the next. Every tab is clear glass that the lattice shows
        // through under its bead. The shown tab carries its tint along its edges, down to nothing at its center, in the
        // tab's line. The others are in the widget's line
        const unsigned int radius = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                             .pixels = GUI_TAB_RADIUS, .scale = scale);
        // the column's gap lies between its rows, and a box there takes its whole row
        const Rect box = {met.x, met.y, args->frame->tabs_down ? met.width : (met.width - gap), met.height};
        // a corner is round only where the tabs' edge does not cut the tab
        const unsigned int top = EMBED_CALL(tabs_corners, TabsCtx, .frame = args->frame, .box = rect, .clip = met);
        if (shown)
        {
            EMBED_CALL(tabs_tint_draw, TabsCtx, .raster = raster, .box = box, .clip = met, .radius = radius,
                       .corners = top, .color = ground);
        }
        else
        {
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = raster, .rect = box,
                       .radius = radius, .color = ground_idle, .corners = top);
        }
        EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = raster, .rect = box, .radius = radius,
                   .color = shown ? displayed_line : box_line, .corners = top, .stroke = one);
        const int baseline =
            EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = glyphs, .face = FACE_CODE,
                       .size = size, .top = rect.y, .pixel_height = rect.height);
        // the narrow column's tab has no padding of the row's, and its dot sits at its left edge
        const int left = rect.x + EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                             .pixels = narrow ? GUI_TAB_CLOSE_PAD : GUI_TAB_PAD_LEFT, .scale = scale);
        const int dot = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TAB_DOT, .scale = scale);
        // the dot of changes not saved before the name, in the hover's color, drawn as a disc at the tab's middle
        if (EMBED_CALL(tabs_changed, TabsCtx, .tab = at))
        {
            EMBED_CALL(raster_raster_color.dot, RasterColorCfg, .raster = raster, .color = mark,
                       .x_f32 = (float)left + ((float)dot / 2.0f), .y_f32 = (float)rect.y + ((float)rect.height / 2.0f),
                       .radius_f32 = (float)dot / 2.0f, .clip = met);
        }
        char number[8];
        const unsigned long long number_length =
            EMBED_CALL(tabs_mark_text, TabsCtx, .tab = at, .text_out = number);
        unsigned long long length = 0ULL;
        const char *const name = EMBED_CALL(gui_tabs.tab_name, GuiTabsCfg, .at = at, .length = &length);
        if (narrow)
        {
            // The narrow column's tab shows its file's mark, else the first character of its name, in the middle of
            // the tab. A character of UTF-8 takes the bytes that its lead byte counts
            const unsigned char lead = (length != 0ULL) ? (unsigned char)name[0] : 0u;
            unsigned long long first = (lead >= 0xf0u) ? 4ULL : ((lead >= 0xe0u) ? 3ULL : ((lead >= 0xc0u) ? 2ULL : 1ULL));
            first = (first < length) ? first : length;
            const char *const shows = (number_length != 0ULL) ? number : name;
            const unsigned long long shows_length = (number_length != 0ULL) ? number_length : first;
            const float shows_width =
                EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = glyphs,
                           .face = FACE_CODE, .size = size, .text = shows, .length = shows_length);
            (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                             .face = FACE_CODE, .size = size,
                             .x_f32 = (float)rect.x + (((float)rect.width - shows_width) / 2.0f), .y = baseline,
                             .text = shows, .length = shows_length,
                             .color = (number_length != 0ULL) ? FRAME_FADED(args->palette->signal, share)
                                                              : (shown ? text : text_2),
                             .clip = met);
        }
        else
        {
            // the number of the file's mark before its name, in the signal's color
            const int after_dot =
                left + EMBED_CALL(tabs_changed_width, TabsCtx, .glyphs = glyphs, .tab = at, .size = size, .scale = scale);
            (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                             .face = FACE_CODE, .size = size, .x_f32 = (float)after_dot, .y = baseline,
                             .text = number, .length = number_length,
                             .color = FRAME_FADED(args->palette->signal, share), .clip = met);
            // the name ends short of the close mark, as the column's width can cut it
            const Rect close = EMBED_CALL(gui_tabs_glyphs.tab_close_rect, GuiTabsGlyphsCfg, .glyphs = glyphs,
                                             .frame = args->frame, .at = at);
            const Rect named = {met.x, met.y, close.x - met.x, met.height};
            (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                             .face = FACE_CODE, .size = size,
                             .x_f32 = (float)(after_dot + EMBED_CALL(tabs_mark_width, TabsCtx, .glyphs = glyphs,
                                                                     .tab = at, .size = size, .scale = scale)),
                             .y = baseline, .text = name, .length = length, .color = shown ? text : text_2,
                             .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = named,
                                                .other = met));
            unsigned long long close_length = 0ULL;
            const char *const close_text = EMBED_CALL(tabs_close_text, TabsCtx, .tab = at, .length = &close_length);
            (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = raster, .glyphs = glyphs,
                             .face = FACE_CODE, .size = size,
                             .x_f32 = (float)(close.x + EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                   .pixels = GUI_TAB_CLOSE_PAD, .scale = scale)),
                             .y = baseline, .text = close_text, .length = close_length, .color = text_3, .clip = met);
        }
        // A tab of a group carries the group's line over its foot, from the end of the line before it. A tab left of
        // the row's view draws no line, and the next tab's line starts at its end, which the row cuts. In the column a
        // grouped tab under its header carries the line down its left edge, and a marked tab carries none
        char group[VIEW_GROUP];
        if (args->frame->tabs_down)
        {
            if ((number_length == 0ULL) && view_group_at(&(ViewAtCfg){.at = at, .group_out = group}) &&
                (group[0] != '\0'))
            {
                EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                           .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                              .one = (Rect){rect.x, rect.y, line_height, rect.height}, .other = met),
                           .color = group_color);
            }
        }
        else if (view_group_at(&(ViewAtCfg){.at = at, .group_out = group}) && (group[0] != '\0'))
        {
            const Rect line = {line_to, rect.y + rect.height - line_height, rect.x + rect.width - gap - line_to,
                                  line_height};
            line_to = rect.x + rect.width - gap;
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                       .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line,
                                          .other = args->frame->tabs),
                       .color = group_color);
        }
    }
    return EMBED_CALL(tabs_beads_draw, TabsCtx, .drawn = args, .count = count);
}
