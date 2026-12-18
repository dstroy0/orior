// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dialog.c: the modal dialog. The window that owns it passes it the texts and reads its answer. This file holds no
// setting and asks no module: it positions the parts out, draws them and turns each input into a change
#include "dialog.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../glass/glass.h"

typedef struct
{
    const Dialog *dialog_read;
    Dialog *dialog;
    Glyphs *glyphs;
    Raster *raster;
    const Palette *palette;
    DialogChange *change;
    char *destination;
    const char *text;
    const char *name;
    const char **line_text;
    unsigned long long *line_length;
    unsigned long long length;
    unsigned int capacity;
    unsigned int at;
    int pixels;
    int scale;
    int x;
    int y;
    Rect rect;
    Rect clip;
    Color color;
} DialogCtx;

// `pixels` unscaled pixels at the dialog's scale
EMBED_INLINE int dialog_pixels(const DialogCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels, .scale = args->scale);
}

// the bytes of `text`, no more than `capacity` less one
EMBED_INLINE unsigned long long dialog_length(const DialogCtx *args)
{
    return cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = args->capacity - 1u});
}

// `text` copied into `destination` of `capacity` bytes, cut to fit, with its end byte
EMBED_INLINE void dialog_copy(const DialogCtx *args)
{
    const unsigned long long length =
        (args->text != NULL) ? EMBED_CALL(dialog_length, DialogCtx, .text = args->text, .capacity = args->capacity)
                             : 0ULL;
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->destination, .src = args->text, .bytes = length});
    }
    args->destination[length] = '\0';
}

// the text's size in pixels at `scale`
EMBED_INLINE unsigned int dialog_size(const DialogCtx *args)
{
    // a size in pixels is not negative
    return (unsigned int)EMBED_CALL(dialog_pixels, DialogCtx, .pixels = (int)DIALOG_SIZE, .scale = args->scale);
}

// the width in pixels of `length` bytes of `text` at `scale`
EMBED_INLINE int dialog_text_width(const DialogCtx *args)
{
    // a text's width in pixels is far inside what an int holds
    return (int)EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = args->glyphs,
                           .face = FACE_HEAD, .size = EMBED_CALL(dialog_size, DialogCtx, .scale = args->scale),
                           .text = args->text, .length = args->length);
}

// the count of lines in the body: 0 for an empty body, else one more than its line ends
EMBED_INLINE unsigned int dialog_lines(const DialogCtx *args)
{
    const char *const body = args->dialog_read->body;
    if (body[0] == '\0')
    {
        return 0u;
    }
    // one line, and one more past each line feed, reached from the one before it. Explicit casts take the bytes of the
    // body read so far as a count, which never runs back
    unsigned int lines = 1u;
    for (const char *ended = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = body, .cap = DIALOG_BODY, .byte = '\n');
         ended != NULL; ended = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = ended + 1,
                                           .cap = DIALOG_BODY - (size_t)(ended + 1 - body), .byte = '\n'))
    {
        lines += 1u;
    }
    return lines;
}

// The line `at` of the body: its first byte into `line_text` and its length into `line_length`. It returns 1, or 0
// where the body holds fewer lines
EMBED_INLINE int dialog_line(const DialogCtx *args)
{
    // Explicit casts take the bytes of the body read so far as a count, which never runs back
    const char *start = args->dialog_read->body;
    for (unsigned int line = 0u; line < args->at; line += 1u)
    {
        start += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = start,
                            .cap = DIALOG_BODY - (size_t)(start - args->dialog_read->body), .other = "\n");
        if (*start == '\0')
        {
            return 0;
        }
        start += 1;
    }
    const unsigned long long count =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = start,
                   .cap = DIALOG_BODY - (size_t)(start - args->dialog_read->body), .other = "\n");
    *args->line_text = start;
    *args->line_length = count;
    return 1;
}

// the width in pixels of the button `at` at `scale`: its label and the padding each side, and no less than the least
EMBED_INLINE int dialog_button_measure(const DialogCtx *args)
{
    const char *const label = args->dialog_read->label[args->at];
    const int padding = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_BUTTON_PAD, .scale = args->scale);
    const int least = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_BUTTON_MIN, .scale = args->scale);
    const int wide =
        EMBED_CALL(dialog_text_width, DialogCtx, .glyphs = args->glyphs, .scale = args->scale, .text = label,
                   .length = EMBED_CALL(dialog_length, DialogCtx, .text = label, .capacity = DIALOG_LABEL)) +
        (2 * padding);
    return (wide > least) ? wide : least;
}

void dialog_init(const DialogCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = args->dialog, .val = 0, .bytes = sizeof(*args->dialog)});
    args->dialog->pointed = DIALOG_BUTTONS_MAX;
    args->dialog->pressed = DIALOG_BUTTONS_MAX;
}

int dialog_ask(const DialogAskCfg *args)
{
    if ((args->count == 0u) || (args->count > DIALOG_BUTTONS_MAX) || (args->labels == NULL))
    {
        return 0;
    }
    Dialog *const dialog = args->dialog;
    EMBED_CALL(dialog_copy, DialogCtx, .destination = dialog->title, .text = args->title, .capacity = DIALOG_TITLE);
    EMBED_CALL(dialog_copy, DialogCtx, .destination = dialog->body, .text = args->body, .capacity = DIALOG_BODY);
    for (unsigned int at = 0u; at < DIALOG_BUTTONS_MAX; at += 1u)
    {
        EMBED_CALL(dialog_copy, DialogCtx, .destination = dialog->label[at],
                   .text = (at < args->count) ? args->labels[at] : NULL, .capacity = DIALOG_LABEL);
    }
    dialog->buttons = args->count;
    dialog->preferred = (args->preferred < args->count) ? args->preferred : 0u;
    dialog->marked = dialog->preferred;
    dialog->pointed = DIALOG_BUTTONS_MAX;
    dialog->pressed = DIALOG_BUTTONS_MAX;
    dialog->close_pointed = 0;
    dialog->close_pressed = 0;
    dialog->error = args->error;
    dialog->displayed = 1;
    return 1;
}

void dialog_want(const DialogWantCfg *args)
{
    const Dialog *const dialog = args->dialog_read;
    const int scale = args->scale;
    const int edge = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT + DIALOG_PAD, .scale = scale);
    const int mat = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT, .scale = scale);
    const int head = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_HEAD, .scale = scale);
    const int line = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_LINE, .scale = scale);
    const int button = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_BUTTON_HEIGHT, .scale = scale);
    const int space = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_BUTTON_SPACE, .scale = scale);
    const int close = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_CLOSE_WIDTH, .scale = scale);
    int widest = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MIN_WIDTH, .scale = scale);
    const int title =
        (2 * edge) + close +
        EMBED_CALL(dialog_text_width, DialogCtx, .glyphs = args->glyphs, .scale = scale, .text = dialog->title,
                   .length = EMBED_CALL(dialog_length, DialogCtx, .text = dialog->title, .capacity = DIALOG_TITLE));
    widest = (title > widest) ? title : widest;
    const unsigned int lines = EMBED_CALL(dialog_lines, DialogCtx, .dialog_read = dialog);
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        const char *text = NULL;
        unsigned long long length = 0ULL;
        if (EMBED_CALL(dialog_line, DialogCtx, .dialog_read = dialog, .at = at, .line_text = &text,
                       .line_length = &length))
        {
            const int wide = (2 * edge) + EMBED_CALL(dialog_text_width, DialogCtx, .glyphs = args->glyphs,
                                                     .scale = scale, .text = text, .length = length);
            widest = (wide > widest) ? wide : widest;
        }
    }
    int buttons = 2 * edge;
    for (unsigned int at = 0u; at < dialog->buttons; at += 1u)
    {
        buttons += EMBED_CALL(dialog_button_measure, DialogCtx, .dialog_read = dialog, .glyphs = args->glyphs,
                              .scale = scale, .at = at) +
                   ((at != 0u) ? space : 0);
    }
    widest = (buttons > widest) ? buttons : widest;
    // a client's sides are not negative and far inside what an unsigned int holds
    *args->width_pointer = (unsigned int)widest;
    *args->height_pointer = (unsigned int)(mat + head + (edge - mat) + ((int)lines * line) + edge + button + edge);
}

void dialog_resize(const DialogWidthCfg *args)
{
    Dialog *const dialog = args->dialog;
    dialog->width = args->width;
    dialog->height = args->height;
    dialog->scale = args->scale;
    for (unsigned int at = 0u; at < DIALOG_BUTTONS_MAX; at += 1u)
    {
        dialog->button_width[at] = (at < dialog->buttons)
                                       ? EMBED_CALL(dialog_button_measure, DialogCtx, .dialog_read = dialog,
                                                    .glyphs = args->glyphs, .scale = args->scale, .at = at)
                                       : 0;
    }
}

Rect dialog_head_rect(const DialogReadCfg *args)
{
    const int scale = args->dialog_read->scale;
    const int mat = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT, .scale = scale);
    // a client's side is far inside what an int holds
    return (Rect){0, 0, (int)args->dialog_read->width,
                     mat + EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_HEAD, .scale = scale)};
}

Rect dialog_close_rect(const DialogReadCfg *args)
{
    const int scale = args->dialog_read->scale;
    const int edge = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT + DIALOG_PAD, .scale = scale);
    const int close = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_CLOSE_WIDTH, .scale = scale);
    // a client's side is far inside what an int holds
    return (Rect){(int)args->dialog_read->width - edge - close,
                     EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT, .scale = scale), close,
                     EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_HEAD, .scale = scale)};
}

Rect dialog_body_rect(const DialogReadCfg *args)
{
    const int scale = args->dialog_read->scale;
    const int edge = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT + DIALOG_PAD, .scale = scale);
    const int top = edge + EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_HEAD, .scale = scale);
    const int line = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_LINE, .scale = scale);
    // a client's side and a count of lines are far inside what an int holds
    return (Rect){edge, top, (int)args->dialog_read->width - (2 * edge),
                     (int)EMBED_CALL(dialog_lines, DialogCtx, .dialog_read = args->dialog_read) * line};
}

Rect dialog_button_rect(const DialogReadCfg *args)
{
    const Dialog *const dialog = args->dialog_read;
    const int scale = dialog->scale;
    if (args->at >= dialog->buttons)
    {
        return (Rect){0, 0, 0, 0};
    }
    const int edge = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT + DIALOG_PAD, .scale = scale);
    const int height = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_BUTTON_HEIGHT, .scale = scale);
    const int space = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_BUTTON_SPACE, .scale = scale);
    // The buttons are in their order and end at the foot's right edge. Each button after `at` and its space come
    // before that edge
    // a client's side is far inside what an int holds
    int right = (int)dialog->width - edge;
    for (unsigned int after = dialog->buttons - 1u; after > args->at; after -= 1u)
    {
        right -= dialog->button_width[after] + space;
    }
    const int width = dialog->button_width[args->at];
    // a client's side is far inside what an int holds
    return (Rect){right - width, (int)dialog->height - edge - height, width, height};
}

// the button under x, y, or DIALOG_BUTTONS_MAX for none
EMBED_INLINE unsigned int dialog_button_at(const DialogCtx *args)
{
    for (unsigned int at = 0u; at < args->dialog_read->buttons; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(window_dialog_read.button_rect, DialogReadCfg,
                                          .dialog_read = args->dialog_read, .at = at),
                       .x = args->x, .y = args->y))
        {
            return at;
        }
    }
    return DIALOG_BUTTONS_MAX;
}

// whether x, y is on the close mark
EMBED_INLINE int dialog_close_at(const DialogCtx *args)
{
    return EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                      .rect =
                          EMBED_CALL(window_dialog_read.close_rect, DialogReadCfg, .dialog_read = args->dialog_read),
                      .x = args->x, .y = args->y);
}

// the dialog ended: no longer on show, and no press down
EMBED_INLINE void dialog_end(const DialogCtx *args)
{
    args->dialog->displayed = 0;
    args->dialog->pressed = DIALOG_BUTTONS_MAX;
    args->dialog->close_pressed = 0;
}

// whether the key `name` is `text`
EMBED_INLINE int dialog_key_is(const DialogCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->text, .cap = DIALOG_LABEL});
}

void dialog_key(const DialogKeyCfg *args)
{
    Dialog *const dialog = args->dialog;
    DialogChange *const change = args->change;
    change->type = DIALOG_NOTHING;
    change->button = DIALOG_BUTTONS_MAX;
    if (!dialog->displayed || (dialog->buttons == 0u) || (args->name == NULL))
    {
        return;
    }
    const char *const name = args->name;
    if (EMBED_CALL(dialog_key_is, DialogCtx, .name = name, .text = "Enter"))
    {
        change->type = DIALOG_ANSWERED;
        change->button = dialog->marked;
        EMBED_CALL(dialog_end, DialogCtx, .dialog = dialog);
    }
    else if (EMBED_CALL(dialog_key_is, DialogCtx, .name = name, .text = "Escape"))
    {
        change->type = DIALOG_CLOSED;
        EMBED_CALL(dialog_end, DialogCtx, .dialog = dialog);
    }
    else if (EMBED_CALL(dialog_key_is, DialogCtx, .name = name, .text = "Tab") ||
             EMBED_CALL(dialog_key_is, DialogCtx, .name = name, .text = "Right"))
    {
        dialog->marked = (dialog->marked + 1u) % dialog->buttons;
        change->type = DIALOG_DRAWN;
    }
    else if (EMBED_CALL(dialog_key_is, DialogCtx, .name = name, .text = "Shift+Tab") ||
             EMBED_CALL(dialog_key_is, DialogCtx, .name = name, .text = "Left"))
    {
        dialog->marked = (dialog->marked + dialog->buttons - 1u) % dialog->buttons;
        change->type = DIALOG_DRAWN;
    }
}

void dialog_move(const DialogPointCfg *args)
{
    Dialog *const dialog = args->dialog;
    args->change->type = DIALOG_NOTHING;
    args->change->button = DIALOG_BUTTONS_MAX;
    const unsigned int pointed =
        EMBED_CALL(dialog_button_at, DialogCtx, .dialog_read = dialog, .x = args->x, .y = args->y);
    const int close_pointed = EMBED_CALL(dialog_close_at, DialogCtx, .dialog_read = dialog, .x = args->x, .y = args->y);
    if ((pointed != dialog->pointed) || (close_pointed != dialog->close_pointed))
    {
        dialog->pointed = pointed;
        dialog->close_pointed = close_pointed;
        args->change->type = DIALOG_DRAWN;
    }
}

void dialog_press(const DialogPointCfg *args)
{
    Dialog *const dialog = args->dialog;
    args->change->type = DIALOG_NOTHING;
    args->change->button = DIALOG_BUTTONS_MAX;
    dialog->pressed = EMBED_CALL(dialog_button_at, DialogCtx, .dialog_read = dialog, .x = args->x, .y = args->y);
    dialog->close_pressed = EMBED_CALL(dialog_close_at, DialogCtx, .dialog_read = dialog, .x = args->x, .y = args->y);
    if (dialog->pressed < DIALOG_BUTTONS_MAX)
    {
        dialog->marked = dialog->pressed;
        args->change->type = DIALOG_DRAWN;
    }
}

void dialog_release(const DialogPointCfg *args)
{
    Dialog *const dialog = args->dialog;
    DialogChange *const change = args->change;
    change->type = DIALOG_NOTHING;
    change->button = DIALOG_BUTTONS_MAX;
    const unsigned int under =
        EMBED_CALL(dialog_button_at, DialogCtx, .dialog_read = dialog, .x = args->x, .y = args->y);
    if ((dialog->pressed < DIALOG_BUTTONS_MAX) && (under == dialog->pressed))
    {
        change->type = DIALOG_ANSWERED;
        change->button = under;
        EMBED_CALL(dialog_end, DialogCtx, .dialog = dialog);
        return;
    }
    if (dialog->close_pressed &&
        EMBED_CALL(dialog_close_at, DialogCtx, .dialog_read = dialog, .x = args->x, .y = args->y))
    {
        change->type = DIALOG_CLOSED;
        EMBED_CALL(dialog_end, DialogCtx, .dialog = dialog);
        return;
    }
    if ((dialog->pressed < DIALOG_BUTTONS_MAX) || dialog->close_pressed)
    {
        change->type = DIALOG_DRAWN;
    }
    dialog->pressed = DIALOG_BUTTONS_MAX;
    dialog->close_pressed = 0;
}

// `length` bytes of `text` drawn at the left of `rect`, its middle row on the rectangle's, in `color`, inside `clip`
EMBED_INLINE void dialog_text_draw(const DialogCtx *args)
{
    const unsigned int size = EMBED_CALL(dialog_size, DialogCtx, .scale = args->scale);
    (void)EMBED_CALL(
        glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
        .face = FACE_HEAD, .size = size, .x_f32 = (float)args->rect.x,
        .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs, .face = FACE_HEAD,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect, .other = args->clip));
}

// the close mark: two diagonals in a box in the middle of its rectangle, brighter under the pointer
EMBED_INLINE void dialog_close_draw(const DialogCtx *args)
{
    const Dialog *const dialog = args->dialog_read;
    const Rect rect = EMBED_CALL(window_dialog_read.close_rect, DialogReadCfg, .dialog_read = dialog);
    const int side = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_CLOSE_SIDE, .scale = dialog->scale);
    const int left = rect.x + ((rect.width - side) / 2);
    const int top = rect.y + ((rect.height - side) / 2);
    const Color color = dialog->close_pointed ? args->palette->hover : args->palette->text_2;
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = left, .y0 = top,
               .x1 = left + side, .y1 = top + side, .color = color);
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->raster, .x0 = left + side, .y0 = top,
               .x1 = left, .y1 = top + side, .color = color);
}

// The button `at`: a box with rounded corners and a line one pixel wide about it. The preferred button is on the
// ground of the displayed tab. While the dialog holds the focus, the line is the signal on the button with the keys.
// Under the pointer it is the hover color, else the line of the widget. The label is in the middle
EMBED_INLINE void dialog_button_draw(const DialogCtx *args)
{
    const Dialog *const dialog = args->dialog_read;
    const Palette *const palette = args->palette;
    const Rect box =
        EMBED_CALL(window_dialog_read.button_rect, DialogReadCfg, .dialog_read = dialog, .at = args->at);
    const unsigned int radius = (unsigned int)EMBED_CALL(
        dialog_pixels, DialogCtx, .pixels = (int)DIALOG_BUTTON_RADIUS, .scale = dialog->scale);
    const int one = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = 1, .scale = dialog->scale);
    const int keyed = (args->at == dialog->marked) && dialog->focused;
    const Color pointed_line = (args->at == dialog->pointed) ? palette->hover : palette->widget_line;
    // each button a pane of glass, the preferred one tinted as the displayed tab's ground
    EMBED_CALL(glass_button.draw, GlassButtonCfg, .raster = args->raster, .rect = box, .radius = radius,
               .tint = (args->at == dialog->preferred) ? palette->tab_background : palette->button,
               .grain = palette->grain, .lip = keyed ? palette->signal : pointed_line, .lip_width = one);
    const char *const label = dialog->label[args->at];
    const unsigned long long length = EMBED_CALL(dialog_length, DialogCtx, .text = label, .capacity = DIALOG_LABEL);
    const int wide = EMBED_CALL(dialog_text_width, DialogCtx, .glyphs = args->glyphs, .scale = dialog->scale,
                                .text = label, .length = length);
    EMBED_CALL(dialog_text_draw, DialogCtx, .raster = args->raster, .glyphs = args->glyphs, .scale = dialog->scale,
               .rect = (Rect){box.x + ((box.width - wide) / 2), box.y, wide, box.height}, .clip = args->clip,
               .text = label, .length = length, .color = palette->text);
}

void dialog_draw(const DialogDrawCfg *args)
{
    const Dialog *const dialog = args->dialog_read;
    Raster *const raster = args->raster;
    const Palette *const palette = args->palette;
    const int scale = dialog->scale;
    // a client's sides are far inside what an int holds
    const Rect clip = {0, 0, (int)dialog->width, (int)dialog->height};
    const int edge = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT + DIALOG_PAD, .scale = scale);
    const int mat = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_MAT, .scale = scale);
    const int head = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_HEAD, .scale = scale);
    // The glass covers the whole window, as it does about the main window's work. The clear ground is the same
    // lattice with no tint and no grain
    const Under table = EMBED_CALL(glass_glass.table, GlassCfg, .background_fill = args->ground,
                                      .color = palette->deep, .glass = palette->glass, .grain = palette->grain);
    const Under clear = {args->ground, 0u, NULL, 0u, palette->deep};
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = table, .rect = clip, .radius = 0u, .inner = palette->glass);
    // The sheet is in from the sides in the ground of the editor, at the opacity of the editor. The head band at its
    // top is in the surface of the tabs row. Its top corners round with those of the sheet. a rounding in pixels is not
    // negative
    const unsigned int pane_radius =
        (unsigned int)EMBED_CALL(dialog_pixels, DialogCtx, .pixels = WORK_RADIUS, .scale = scale);
    const int rounding = (int)pane_radius;
    const Rect sheet = {mat, mat, clip.width - (2 * mat), clip.height - (2 * mat)};
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = clear, .rect = sheet, .radius = pane_radius, .inner = palette->editor_background);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = clear, .rect = (Rect){sheet.x, sheet.y, sheet.width, 2 * rounding},
               .radius = pane_radius, .inner = palette->surface);
    EMBED_CALL(raster_rect_radius_background.pane, RasterRectRadiusBackgroundCfg, .raster = raster,
               .background_fill = clear, .rect = (Rect){sheet.x, sheet.y + rounding, sheet.width, head - rounding},
               .radius = 0u, .inner = palette->surface);
    const int one = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = 1, .scale = scale);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
               .rect = (Rect){sheet.x, sheet.y + head - one, sheet.width, one}, .color = palette->line);
    // the work's lines about the sheet, as the main window's work is in them
    const Color work_line = palette->work_line;
    const RasterOutline outline = {work_line,
                                work_line,
                                work_line,
                                work_line,
                                EMBED_CALL(dialog_pixels, DialogCtx, .pixels = WORK_PAD_TOP, .scale = scale),
                                EMBED_CALL(dialog_pixels, DialogCtx, .pixels = WORK_PAD_RIGHT, .scale = scale),
                                EMBED_CALL(dialog_pixels, DialogCtx, .pixels = WORK_PAD_BOTTOM, .scale = scale),
                                EMBED_CALL(dialog_pixels, DialogCtx, .pixels = WORK_PAD_LEFT, .scale = scale)};
    const Rect inside = {sheet.x + outline.left_width, sheet.y + outline.top_width,
                            sheet.width - outline.left_width - outline.right_width,
                            sheet.height - outline.top_width - outline.bottom_width};
    EMBED_CALL(raster_radius_work.outline, RasterRadiusWorkCfg, .raster = raster, .work = sheet,
               .inside = inside, .radius = pane_radius, .lines = &outline, .holes = NULL, .count = 0u, .table = table,
               .clear = clear);
    // the title in the head band, and the close mark at its right
    const Rect close = EMBED_CALL(window_dialog_read.close_rect, DialogReadCfg, .dialog_read = dialog);
    EMBED_CALL(dialog_text_draw, DialogCtx, .raster = raster, .glyphs = args->glyphs, .scale = scale,
               .rect = (Rect){edge, mat, close.x - edge, head}, .clip = clip, .text = dialog->title,
               .length = EMBED_CALL(dialog_length, DialogCtx, .text = dialog->title, .capacity = DIALOG_TITLE),
               .color = palette->text);
    EMBED_CALL(dialog_close_draw, DialogCtx, .dialog_read = dialog, .raster = raster, .palette = palette);
    // each line of the body under the head band
    const Rect body = EMBED_CALL(window_dialog_read.body_rect, DialogReadCfg, .dialog_read = dialog);
    const int line = EMBED_CALL(dialog_pixels, DialogCtx, .pixels = DIALOG_LINE, .scale = scale);
    const unsigned int lines = EMBED_CALL(dialog_lines, DialogCtx, .dialog_read = dialog);
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        const char *text = NULL;
        unsigned long long length = 0ULL;
        if (EMBED_CALL(dialog_line, DialogCtx, .dialog_read = dialog, .at = at, .line_text = &text,
                       .line_length = &length))
        {
            // a count of lines is far inside what an int holds
            EMBED_CALL(dialog_text_draw, DialogCtx, .raster = raster, .glyphs = args->glyphs, .scale = scale,
                       .rect = (Rect){body.x, body.y + ((int)at * line), body.width, line}, .clip = clip,
                       .text = text, .length = length, .color = palette->text);
        }
    }
    for (unsigned int at = 0u; at < dialog->buttons; at += 1u)
    {
        EMBED_CALL(dialog_button_draw, DialogCtx, .dialog_read = dialog, .raster = raster, .glyphs = args->glyphs,
                   .palette = palette, .at = at, .clip = clip);
    }
    // The window's own border, as the compositor draws none: a line one pixel wide about the whole, its corners
    // rounded. While the dialog holds the focus, it is in the error color for an error, else in the signal.
    // Without the focus it is in the widget's line
    // a rounding in pixels is not negative
    const unsigned int window_radius =
        (unsigned int)EMBED_CALL(dialog_pixels, DialogCtx, .pixels = (int)DIALOG_WINDOW_RADIUS, .scale = scale);
    const Color focus_line = dialog->error ? palette->fail : palette->signal;
    EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = raster, .rect = clip,
               .radius = window_radius, .color = dialog->focused ? focus_line : palette->widget_line, .stroke = one);
}
