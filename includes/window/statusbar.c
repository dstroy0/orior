// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// statusbar.c: the status bar's items from its right end, in the order of its layout, each a gap apart. The program
// gives the items, and the bar draws each by its kind or by the program's text for it. The crumbs go from its
// left as the crumbs part lays them out, and the notice a gap after them, with Silence beside it. One pass lays out the
// bar and draws it, or with no raster only lays it out. Thus a press finds what the drawing showed
#include "statusbar.h"
#include "../base/pool/pool.h"
#include "../program/command_line/commands.h"
#include "../text/messages/messages.h"
#include "../text/text.h"

// the ellipsis a notice cut short ends in, and the texts of Silence and Do Not Disturb
static const char s_ellipsis[] = "\xe2\x80\xa6";
#define STATUSBAR_SILENCE command_line_message("statusbar.silence")
#define STATUSBAR_FOCUS command_line_message("menu.view.do-not-disturb")

void window_status_memory_text(const WindowStatusbarBytesCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    const unsigned long long tenths = ((args->bytes * 10ULL) + (1024ULL * 512ULL)) / (1024ULL * 1024ULL);
    if (tenths < 1000ULL)
    {
        mmgr_line_decimal(&line, tenths / 10ULL, 1u);
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, tenths % 10ULL, 1u);
    }
    else
    {
        mmgr_line_decimal(&line, (args->bytes + (1024ULL * 512ULL)) / (1024ULL * 1024ULL), 1u);
    }
    mmgr_line_put(&line, " MB");
    (void)mmgr_line_finish(&line);
}

void window_status_cursor_text(const WindowStatusbarCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    mmgr_line_decimal(&line, args->status->line + 1ULL, 1u);
    mmgr_line_ch(&line, ':');
    mmgr_line_decimal(&line, args->status->col + 1ULL, 1u);
    (void)mmgr_line_finish(&line);
}

void window_status_selection_text(const WindowStatusbarCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    const unsigned long long lines = (args->status->anchor_line > args->status->line)
                                         ? args->status->anchor_line - args->status->line
                                         : args->status->line - args->status->anchor_line;
    const unsigned long long characters = (args->status->anchor_col > args->status->col)
                                              ? args->status->anchor_col - args->status->col
                                              : args->status->col - args->status->anchor_col;
    if (lines != 0ULL)
    {
        command_line_message_put(
            &(MessageCfg){.id = "statusbar.lines-selected",
                          .out = &line,
                          .number_names = (const char *const[]){"ull"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(lines + 1ULL)},
                          .number_count = 1u});
    }
    else if (characters != 0ULL)
    {
        mmgr_line_decimal(&line, characters, 1u);
        mmgr_line_put(&line, " selected");
    }
    (void)mmgr_line_finish(&line);
}

void window_status_indent_text(const WindowStatusbarCfg *args)
{
    VerbaLinea line = {args->text, args->size, 0ULL};
    const unsigned int step = (args->status->indent_size != 0u) ? args->status->indent_size : 4u;
    if (args->status->indent_tabs == 1)
    {
        mmgr_line_put(&line, "Tab ");
        mmgr_line_decimal(&line, step, 1u);
    }
    else
    {
        mmgr_line_decimal(&line, step, 1u);
        mmgr_line_put(&line, " spaces");
    }
    (void)mmgr_line_finish(&line);
}

typedef struct
{
    Raster *raster;
    unsigned int size;
    float right;
    float x;
    float max;
    int baseline;
    const char *text;
    unsigned long long length;
    unsigned long long *length_out;
    Color color;
    Rect clip;
} StatusbarCtx;

// `length` bytes of `text` drawn from x on the baseline, in `color`, where there is a raster to draw on: the x after it
EMBED_INLINE float statusbar_text(const StatusbarCtx *args)
{
    if (args->raster == EMBED_NULL)
    {
        return args->x + EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD,
                                    .size = args->size, .text = args->text, .length = args->length);
    }
    return EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .face = FACE_HEAD,
                      .size = args->size, .x_f32 = args->x, .y = args->baseline, .text = args->text,
                      .length = args->length, .color = args->color, .clip = args->clip);
}

// an item's text drawn ending at `right`, on the baseline, in `color`: the x it starts at
EMBED_INLINE float statusbar_item_draw(const StatusbarCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = WINDOW_STATUS_TEXT});
    const float pixel_width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD,
                                         .size = args->size, .text = args->text, .length = length);
    (void)EMBED_CALL(statusbar_text, StatusbarCtx, .raster = args->raster, .size = args->size,
                     .x = args->right - pixel_width, .baseline = args->baseline, .text = args->text, .length = length,
                     .color = args->color, .clip = args->clip);
    return args->right - pixel_width;
}

// how many bytes of `text` show within `max` pixels, with its code points whole. That is all of it where it fits, else
// as many as fit with the ellipsis after them. Then `length_out` counts the ellipsis, and the call returns 1. 0 where
// the whole fits
EMBED_INLINE int statusbar_fitted(const StatusbarCtx *args)
{
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    *args->length_out = whole;
    if (EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD, .size = args->size,
                   .text = args->text, .length = whole) <= args->max)
    {
        return 0;
    }
    const float dots = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD, .size = args->size,
                                  .text = s_ellipsis, .length = EMBED_SIZEOF(s_ellipsis) - 1u);
    // the longest start of the text at a code point's first byte whose width and the ellipsis's fit
    unsigned long long low = 0ULL;
    unsigned long long high = whole;
    while (low < high)
    {
        unsigned long long middle = low + ((high - low + 1ULL) / 2ULL);
        while ((middle > low) && ((((unsigned char)args->text[middle]) & 0xc0u) == 0x80u))
        {
            middle -= 1ULL;
        }
        // no code point starts between: the one after `low` is the next to try
        if (middle == low)
        {
            middle = low + 1ULL;
            while ((middle < whole) && ((((unsigned char)args->text[middle]) & 0xc0u) == 0x80u))
            {
                middle += 1ULL;
            }
            if (middle > high)
            {
                break;
            }
        }
        const float width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD,
                                       .size = args->size, .text = args->text, .length = middle);
        if (width + dots <= args->max)
        {
            low = middle;
        }
        else
        {
            high = middle - 1ULL;
        }
    }
    *args->length_out = low;
    return 1;
}

// One item at the bar's right. It holds what the bar draws, and the item's number among the program's items. It also
// holds the x it ends at and the bar's slat. Last, it holds the text's size and baseline, the gap between items, and
// the places of the pressable items
typedef struct
{
    const WindowStatusbarStatusCfg *cfg;
    unsigned int item;
    float right;
    Rect bar;
    unsigned int size;
    int baseline;
    int gap;
    WindowStatusPlaces *places;
} StatusbarItemCtx;

// The plugins' badges drawn ending at `right` in the bar's quiet text, a gap before them after: the x that the next
// item ends at. They take WINDOW_STATUS_BADGE_SHARE of the window's width at max, and the ellipsis ends what does not
// fit
EMBED_INLINE float statusbar_badge_item(const StatusbarItemCtx *args)
{
    const WindowStatusbarStatusCfg *const cfg = args->cfg;
    const char *const badge = cfg->status->badge;
    if ((badge == EMBED_NULL) || (badge[0] == '\0'))
    {
        return args->right;
    }
    unsigned long long displayed = 0ULL;
    const int cut = EMBED_CALL(statusbar_fitted, StatusbarCtx, .size = args->size, .text = badge,
                               .max = ((float)cfg->frame->width * (float)WINDOW_STATUS_BADGE_SHARE) / 100.0f,
                               .length_out = &displayed);
    const float dots = cut ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD,
                                        .size = args->size, .text = s_ellipsis, .length = EMBED_SIZEOF(s_ellipsis) - 1u)
                           : 0.0f;
    const float pixel_width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD,
                                         .size = args->size, .text = badge, .length = displayed) +
                              dots;
    const float start = args->right - pixel_width;
    const float after = EMBED_CALL(statusbar_text, StatusbarCtx, .raster = cfg->raster, .size = args->size, .x = start,
                                   .baseline = args->baseline, .text = badge, .length = displayed,
                                   .color = cfg->palette->status_quiet, .clip = args->bar);
    if (cut)
    {
        (void)EMBED_CALL(statusbar_text, StatusbarCtx, .raster = cfg->raster, .size = args->size, .x = after,
                         .baseline = args->baseline, .text = s_ellipsis, .length = EMBED_SIZEOF(s_ellipsis) - 1u,
                         .color = cfg->palette->status_quiet, .clip = args->bar);
    }
    return start - (float)args->gap;
}

// The item drawn ending at `right`, a gap before it after: the x that the next item ends at. An item that does not show
// now takes no room. The editor's items show while a file is open, and Do Not Disturb while it holds the notices. The
// memory reading shows once a reading came, and the plugins' badges while a plugin sets one. An item of the host's
// kind shows the text that the program writes for it. An item of a kind that the bar does not know shows not
EMBED_INLINE float statusbar_right_item(const StatusbarItemCtx *args)
{
    const WindowStatusbarStatusCfg *const cfg = args->cfg;
    const WindowStatus *const status = cfg->status;
    Raster *const raster = cfg->raster;
    const int scale = cfg->frame->scale;
    const Rect bar = args->bar;
    const unsigned int size = args->size;
    const int baseline = args->baseline;
    const float gap = (float)args->gap;
    float right = args->right;
    char text[WINDOW_STATUS_TEXT];
    text[0] = '\0';
    const int editing = status->has_cursor;
    switch (status->items[args->item].kind)
    {
    case WINDOW_STATUS_ITEM_LOCK: {
        if (!editing)
        {
            return right;
        }
        const int lock =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WINDOW_STATUS_LOCK, .scale = scale);
        right -= (float)(EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                    .pixels = FRAME_GAP + WINDOW_STATUS_LOCK_END, .scale = scale) +
                         lock);
        const RasterMask *const mask_bits =
            EMBED_CALL(window_icons.icon, IconsCfg, .name = "unlock", .size = (unsigned int)lock,
                       .stroke = ICON_STROKE * (float)lock / ICON_UNITS);
        if ((mask_bits != EMBED_NULL) && (raster != EMBED_NULL))
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = raster, .mask_bits = mask_bits,
                       .x = (int)right, .y = bar.y + ((bar.height - lock) / 2), .color = cfg->palette->status_text,
                       .clip = bar);
        }
        return right - gap;
    }
    case WINDOW_STATUS_ITEM_INDENTATION:
        if (editing)
        {
            EMBED_CALL(window_statusbar.status_indent_text, WindowStatusbarCfg, .status = status, .text = text,
                       .size = EMBED_SIZEOF(text));
        }
        break;
    case WINDOW_STATUS_ITEM_ENCODING:
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = text, .src = editing ? "UTF-8" : "", .cap = EMBED_SIZEOF(text)});
        break;
    case WINDOW_STATUS_ITEM_LINE_ENDS:
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = text, .src = editing ? (status->crlf ? "CRLF" : "LF") : "", .cap = EMBED_SIZEOF(text)});
        break;
    case WINDOW_STATUS_ITEM_SELECTION:
        if (editing)
        {
            EMBED_CALL(window_statusbar.status_selection_text, WindowStatusbarCfg, .status = status, .text = text,
                       .size = EMBED_SIZEOF(text));
        }
        break;
    case WINDOW_STATUS_ITEM_CURSOR:
        if (editing)
        {
            EMBED_CALL(window_statusbar.status_cursor_text, WindowStatusbarCfg, .status = status, .text = text,
                       .size = EMBED_SIZEOF(text));
        }
        break;
    case WINDOW_STATUS_ITEM_HOST:
        if (status->item_text != EMBED_NULL)
        {
            status->item_text(
                &(WindowStatusbarCfg){.text = text, .size = EMBED_SIZEOF(text), .status = status, .item = args->item});
        }
        break;
    case WINDOW_STATUS_ITEM_FOCUS: {
        // Do Not Disturb, while it holds the notices, in the signal, with how many wait
        if (!status->focus)
        {
            return right;
        }
        VerbaLinea focused = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&focused, STATUSBAR_FOCUS);
        if (status->focus_waiting != 0u)
        {
            mmgr_line_put(&focused, ", ");
            mmgr_line_decimal(&focused, status->focus_waiting, 1u);
            mmgr_line_put(&focused, " waiting");
        }
        (void)mmgr_line_finish(&focused);
        const float end = right;
        right = EMBED_CALL(statusbar_item_draw, StatusbarCtx, .raster = raster, .size = size, .right = right,
                           .baseline = baseline, .text = text, .color = cfg->palette->signal, .clip = bar);
        args->places->focus = (Rect){(int)right, bar.y, (int)(end - right + 0.5f), bar.height};
        return right - gap;
    }
    case WINDOW_STATUS_ITEM_PLUGINS:
        return EMBED_CALL(statusbar_badge_item, StatusbarItemCtx, .cfg = cfg, .right = right, .bar = bar, .size = size,
                          .baseline = baseline, .gap = args->gap);
    case WINDOW_STATUS_ITEM_MEMORY: {
        // the memory reading, no narrower than WINDOW_STATUS_MEMORY_ZEROS zeros
        if (status->memory == 0ULL)
        {
            return right;
        }
        EMBED_CALL(window_statusbar_bytes.status_memory_text, WindowStatusbarBytesCfg, .bytes = status->memory,
                   .text = text, .size = EMBED_SIZEOF(text));
        const float min = (float)WINDOW_STATUS_MEMORY_ZEROS * EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg,
                                                                         .face = FACE_HEAD, .size = size, .text = "0",
                                                                         .length = 1ULL);
        const float pixel_width =
            EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD, .size = size, .text = text,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = WINDOW_STATUS_TEXT}));
        (void)EMBED_CALL(statusbar_item_draw, StatusbarCtx, .raster = raster, .size = size, .right = right,
                         .baseline = baseline, .text = text, .color = cfg->palette->status_text, .clip = bar);
        return right - (((pixel_width > min) ? pixel_width : min) + gap);
    }
    default:
        return right;
    }
    // a text item that has no text now takes no room
    if (text[0] == '\0')
    {
        return right;
    }
    return EMBED_CALL(statusbar_item_draw, StatusbarCtx, .raster = raster, .size = size, .right = right,
                      .baseline = baseline, .text = text, .color = cfg->palette->status_text, .clip = bar) -
           gap;
}

void window_statusbar_draw(const WindowStatusbarStatusCfg *args)
{
    Raster *raster = args->raster;
    const int scale = args->frame->scale;
    WindowStatusPlaces none;
    memor.set(&(MemoriaCfg){.dst = &none, .val = 0, .bytes = EMBED_SIZEOF(none)});
    WindowStatusPlaces *const places = (args->places != EMBED_NULL) ? args->places : &none;
    *places = none;
    // the bar's pane is the slat its edge shows, whole outside the claim, positioned by the frame's base; the items are
    // in the slat
    const Rect bar = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->frame->status_band,
                                .other = args->frame->status);
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = bar))
    {
        return;
    }
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = (int)WINDOW_STATUS_SIZE, .scale = scale);
    const int baseline = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_HEAD, .size = size, .top = bar.y,
                                    .pixel_height = bar.height);
    const int gap = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WINDOW_STATUS_GAP, .scale = scale);
    // the program's items from the right, in the order of the layout, those that it hides left out. Without a layout
    // they go in the order of their numbers, none hidden. The editor's own show while a file is open, and Do Not
    // Disturb while it holds the notices. The memory reading shows once a reading came, and the plugins' badges while
    // a plugin sets one
    const WindowStatusLayout *const layout = args->status->layout;
    const unsigned int given = (args->status->items != EMBED_NULL) ? args->status->items_count : 0u;
    const unsigned int count = (given < WINDOW_STATUS_ITEMS) ? given : WINDOW_STATUS_ITEMS;
    float right =
        (float)(bar.x + bar.width -
                EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WINDOW_STATUS_PAD, .scale = scale));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int item = (layout != EMBED_NULL) ? layout->order[at] : at;
        const unsigned int hidden = (layout != EMBED_NULL) ? layout->hidden : 0u;
        if ((item < count) && ((hidden & (1u << item)) == 0u))
        {
            right = EMBED_CALL(statusbar_right_item, StatusbarItemCtx, .cfg = args, .item = item, .right = right,
                               .bar = bar, .size = size, .baseline = baseline, .gap = gap, .places = places);
        }
    }
    // the crumbs from the left, as far as the items leave
    const Rect capacity = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                     .one = (Rect){bar.x, bar.y, (int)right - bar.x, bar.height}, .other = bar);
    // the crumbs start past the width of `side_menu`, which the claim takes to none. A share of a width in pixels,
    // rounded, is far inside what an int represents
    const int side_menu_capacity =
        (int)((((long long)(FIXED_ONE - args->frame->claim.claim) * (long long)args->frame->side_menu.width) +
               (FIXED_ONE / 2)) /
              FIXED_ONE);
    const float crumbs_x =
        (float)(args->frame->status.x + side_menu_capacity +
                EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WINDOW_STATUS_PAD, .scale = scale));
    // the crumbs as the crumbs part positions them, the notice a gap after them where any is
    const WindowStatusCrumbsCfg crumbs = {.raster = raster,
                                          .palette = args->palette,
                                          .size = size,
                                          .x_f32 = crumbs_x,
                                          .baseline = baseline,
                                          .clip = capacity,
                                          .scale = scale};
    float x = (args->status->crumbs != EMBED_NULL) ? args->status->crumbs(&crumbs) : crumbs_x;
    x += (x > crumbs_x) ? (float)gap : 0.0f;
    // the notice's first line, as much as half the window's width and the width before the items. The ellipsis ends
    // what does not fit, and a failure's line goes in the fail color. Silence goes beside it, quieter
    if ((args->status->notice == EMBED_NULL) || (args->status->notice[0] == '\0'))
    {
        return;
    }
    const float notice_gap = (float)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                               .pixels = WINDOW_STATUS_NOTICE_GAP, .scale = scale);
    const float silence =
        args->status->notice_alone
            ? 0.0f
            : EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD, .size = size,
                         .text = STATUSBAR_SILENCE,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = STATUSBAR_SILENCE, .cap = LABEL_MAX_LEN}));
    const float share = ((float)args->frame->width * (float)WINDOW_STATUS_NOTICE_SHARE) / 100.0f;
    const float space = (float)capacity.x + (float)capacity.width - x - notice_gap - silence;
    const float max = (share < space) ? share : space;
    if (max <= 0.0f)
    {
        return;
    }
    unsigned long long displayed = 0ULL;
    const int cut = EMBED_CALL(statusbar_fitted, StatusbarCtx, .size = size, .text = args->status->notice, .max = max,
                               .length_out = &displayed);
    const Color notice_color = args->status->notice_failed ? args->palette->fail : args->palette->status_text;
    const float start = x;
    x = EMBED_CALL(statusbar_text, StatusbarCtx, .raster = raster, .size = size, .x = x, .baseline = baseline,
                   .text = args->status->notice, .length = displayed, .color = notice_color, .clip = capacity);
    if (cut)
    {
        x = EMBED_CALL(statusbar_text, StatusbarCtx, .raster = raster, .size = size, .x = x, .baseline = baseline,
                       .text = s_ellipsis, .length = EMBED_SIZEOF(s_ellipsis) - 1u, .color = notice_color,
                       .clip = capacity);
    }
    places->notice = (Rect){(int)start, bar.y, (int)(x - start + 0.5f), bar.height};
    if (args->status->notice_alone)
    {
        return;
    }
    x += notice_gap;
    // Silence in the bar's quiet text
    const Color quiet = args->palette->status_quiet;
    const float silence_start = x;
    x = EMBED_CALL(statusbar_text, StatusbarCtx, .raster = raster, .size = size, .x = x, .baseline = baseline,
                   .text = STATUSBAR_SILENCE,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = STATUSBAR_SILENCE, .cap = LABEL_MAX_LEN}),
                   .color = quiet, .clip = capacity);
    places->silence = (Rect){(int)silence_start, bar.y, (int)(x - silence_start + 0.5f), bar.height};
}

unsigned int window_statusbar_hit(const WindowStatusbarXCfg *args)
{
    WindowStatusPlaces places;
    EMBED_CALL(window_statusbar_status.draw, WindowStatusbarStatusCfg, .status = args->status, .raster = EMBED_NULL,
               .palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK), .frame = args->frame,
               .places = &places);
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = places.notice, .x = args->x, .y = args->y))
    {
        return WINDOW_HIT_STATUS_NOTICE;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = places.silence, .x = args->x, .y = args->y))
    {
        return WINDOW_HIT_STATUS_SILENCE;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = places.focus, .x = args->x, .y = args->y))
    {
        return WINDOW_HIT_STATUS_FOCUS;
    }
    return WINDOW_HIT_NONE;
}
