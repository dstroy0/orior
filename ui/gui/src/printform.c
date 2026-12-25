// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// printform.c: the form of the print drawn over the editor. The CLI holds its settings and prints
// (print/print_form.h)
#include "printform.h"

#include "../../cli/src/print/print_form.h"

// the rows: the fields path and uri, the paper's choice, the boxes landscape and gray, the fields pages and copies,
// and the print button
#define PRINTFORM_PATH 0u
#define PRINTFORM_URI 1u
#define PRINTFORM_PAPER 2u
#define PRINTFORM_LANDSCAPE 3u
#define PRINTFORM_GRAY 4u
#define PRINTFORM_PAGES 5u
#define PRINTFORM_COPIES 6u
#define PRINTFORM_BUTTON 7u
#define PRINTFORM_ROWS 8u
// the row with the keys
static unsigned int s_focused;

// each row's label, its name in the listing's layout, and the print button's text, the command's name
static const char *const s_labels[PRINTFORM_ROWS] = {"path", "uri",   "paper",  "landscape",
                                                     "gray", "pages", "copies", "print"};

typedef struct
{
    const WorkCfg *work;
    int pixels;
    unsigned int row;
    Rect rect;
    const char *text;
    unsigned long long length;
    Color color;
    float x_f32;
} PrintformCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int printform_scaled(const PrintformCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the row `row`'s rectangle, from the view's top under its padding
EMBED_INLINE Rect printform_row(const PrintformCtx *args)
{
    const Rect rect = args->work->rect;
    const int pad = EMBED_CALL(printform_scaled, PrintformCtx, .work = args->work, .pixels = GUI_PRINTFORM_PAD);
    const int height = EMBED_CALL(printform_scaled, PrintformCtx, .work = args->work, .pixels = GUI_PRINTFORM_ROW);
    // the rows are eight, far inside an int
    return (Rect){rect.x + pad, rect.y + pad + ((int)args->row * height), rect.width - (2 * pad), height};
}

// the field of a row of text: its place among the fields, or 4 where the row has none
EMBED_INLINE unsigned int printform_field_of(const PrintformCtx *args)
{
    switch (args->row)
    {
    case PRINTFORM_PATH:
        return 0u;
    case PRINTFORM_URI:
        return 1u;
    case PRINTFORM_PAGES:
        return 2u;
    case PRINTFORM_COPIES:
        return 3u;
    default:
        return 4u;
    }
}

// `length` bytes of `text` drawn from `x_f32` in `color`, its baseline centered in `rect`, cut to `rect`
EMBED_INLINE float printform_text(const PrintformCtx *args)
{
    const WorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = (int)GUI_PRINTFORM_SIZE);
    return EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = work->raster, .face = FACE_HEAD,
                      .size = size, .x_f32 = args->x_f32,
                      .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_HEAD, .size = size,
                                      .top = args->rect.y, .pixel_height = args->rect.height),
                      .text = args->text, .length = args->length, .color = args->color,
                      .clip =
                          EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect, .other = work->rect));
}

// `rect` filled with `color` inside the view
EMBED_INLINE void printform_fill(const PrintformCtx *args)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->work->raster,
               .rect =
                   EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect, .other = args->work->rect),
               .color = args->color);
}

// A row drawn: its label in the label column, then its value. A field is a box with its text, its border in signal
// while it has the keys. The paper is its name in a box, a box turned on shows signal inside, and the button is its
// label in a box
EMBED_INLINE void printform_row_draw(const PrintformCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const CliPrintForm *const form = cli_print_form();
    const Rect row = EMBED_CALL(printform_row, PrintformCtx, .work = work, .row = args->row);
    const int label = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = GUI_PRINTFORM_LABEL);
    const int pad = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = GUI_PRINTFORM_PAD);
    const int one = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = 1);
    const unsigned long long label_length = cellul.len(&(CatenaFinitaCfg){.src = s_labels[args->row], .cap = 16ULL});
    if (args->row != PRINTFORM_BUTTON)
    {
        (void)EMBED_CALL(printform_text, PrintformCtx, .work = work, .text = s_labels[args->row],
                         .length = label_length, .color = palette->text_2, .x_f32 = (float)row.x,
                         .rect = (Rect){row.x, row.y, label, row.height});
    }
    const Rect value = {row.x + label, row.y + (2 * one), row.width - label, row.height - (4 * one)};
    if ((args->row == PRINTFORM_LANDSCAPE) || (args->row == PRINTFORM_GRAY))
    {
        const int side = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = GUI_PRINTFORM_BOX);
        const Rect box = {value.x, row.y + ((row.height - side) / 2), side, side};
        const int on = (args->row == PRINTFORM_LANDSCAPE) ? form->landscape : form->gray;
        EMBED_CALL(printform_fill, PrintformCtx, .work = work, .rect = box, .color = palette->line);
        EMBED_CALL(printform_fill, PrintformCtx, .work = work,
                   .rect = (Rect){box.x + one, box.y + one, box.width - (2 * one), box.height - (2 * one)},
                   .color = on ? palette->signal : palette->editor_background);
        return;
    }
    const int button = args->row == PRINTFORM_BUTTON;
    const unsigned int field = EMBED_CALL(printform_field_of, PrintformCtx, .row = args->row);
    const char *const text = button                           ? s_labels[args->row]
                             : (args->row == PRINTFORM_PAPER) ? form->paper
                                                              : form->text[field];
    const unsigned long long length = button ? label_length
                                      : (args->row == PRINTFORM_PAPER)
                                          ? cellul.len(&(CatenaFinitaCfg){.src = form->paper, .cap = 8ULL})
                                          : form->length[field];
    const int keys = (field < 4u) && (s_focused == args->row);
    const Rect frame = button ? (Rect){value.x, value.y, label, value.height} : value;
    EMBED_CALL(printform_fill, PrintformCtx, .work = work, .rect = frame,
               .color = keys ? palette->signal : palette->line);
    EMBED_CALL(printform_fill, PrintformCtx, .work = work,
               .rect = (Rect){frame.x + one, frame.y + one, frame.width - (2 * one), frame.height - (2 * one)},
               .color = button ? palette->button : palette->editor_background);
    const float after = EMBED_CALL(printform_text, PrintformCtx, .work = work, .text = text, .length = length,
                                   .color = palette->text, .x_f32 = (float)(frame.x + pad), .rect = frame);
    if (keys)
    {
        EMBED_CALL(printform_fill, PrintformCtx, .work = work,
                   .rect = (Rect){(int)(after + 0.5f), frame.y + (2 * one), 2 * one, frame.height - (4 * one)},
                   .color = palette->caret);
    }
}

static void printform_draw(const WorkCfg *args)
{
    EMBED_CALL(printform_fill, PrintformCtx, .work = args, .rect = args->rect,
               .color = args->palette->editor_background);
    for (unsigned int row = 0u; row < PRINTFORM_ROWS; row += 1u)
    {
        EMBED_CALL(printform_row_draw, PrintformCtx, .work = args, .row = row);
    }
}

static int printform_hit(const WorkCfg *args)
{
    for (unsigned int row = 0u; row < PRINTFORM_ROWS; row += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                       .rect = EMBED_CALL(printform_row, PrintformCtx, .work = args, .row = row), .x = args->x,
                       .y = args->y))
        {
            *args->index_out = row;
            return 1;
        }
    }
    return 0;
}

// A press on a row: a field takes the keys, the paper steps to the next, a box turns, and the button prints
static unsigned int printform_press(const WorkCfg *args)
{
    switch (args->index)
    {
    case PRINTFORM_PAPER:
        cli_print_form_turned(CLI_PRINT_FORM_PAPER);
        break;
    case PRINTFORM_LANDSCAPE:
        cli_print_form_turned(CLI_PRINT_FORM_LANDSCAPE);
        break;
    case PRINTFORM_GRAY:
        cli_print_form_turned(CLI_PRINT_FORM_GRAY);
        break;
    case PRINTFORM_BUTTON:
        (void)cli_print_form_printed();
        return WORK_CLOSES;
    default:
        s_focused = (args->index < PRINTFORM_ROWS) ? args->index : s_focused;
        break;
    }
    return WORK_TAKEN;
}

static unsigned int printform_wheel(const WorkCfg *args)
{
    (void)args;
    return WORK_TAKEN;
}

// Tab and Down give the keys to the next field, Shift+Tab and Up to the one before. Backspace erases. Enter prints and
// closes the form. Escape closes it, as the host takes it. Every other key does nothing while the form shows
static unsigned int printform_key(const WorkCfg *args)
{
    static const unsigned int s_order[4] = {PRINTFORM_PATH, PRINTFORM_URI, PRINTFORM_PAGES, PRINTFORM_COPIES};
    const int next = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Tab", .cap = 16ULL}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Down", .cap = 16ULL});
    const int before = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Shift+Tab", .cap = 16ULL}) ||
                       cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Up", .cap = 16ULL});
    if (next || before)
    {
        const unsigned int at = EMBED_CALL(printform_field_of, PrintformCtx, .row = s_focused);
        const unsigned int from = (at < 4u) ? at : 0u;
        s_focused = s_order[next ? ((from + 1u) % 4u) : ((from + 3u) % 4u)];
        return WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        // a row with no text gives 4, which the CLI takes as none
        cli_print_form_erased(EMBED_CALL(printform_field_of, PrintformCtx, .row = s_focused));
        return WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        (void)cli_print_form_printed();
        return WORK_CLOSES;
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}) ? WORK_PASSED : WORK_TAKEN;
}

// the text typed goes after the text of the field with the keys
static unsigned int printform_text_typed(const WorkCfg *args)
{
    (void)cli_print_form_typed(EMBED_CALL(printform_field_of, PrintformCtx, .row = s_focused), args->text,
                               args->length);
    return WORK_TAKEN;
}

static void printform_close(const WorkCfg *args)
{
    (void)args;
}

static const WorkTable s_work_table = {
    .name = "print",
    .draw = printform_draw,
    .hit = printform_hit,
    .press = printform_press,
    .wheel = printform_wheel,
    .key = printform_key,
    .text = printform_text_typed,
    .close = printform_close,
};

const WorkTable *gui_printform_work_table(void)
{
    return &s_work_table;
}
