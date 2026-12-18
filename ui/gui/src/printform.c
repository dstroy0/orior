// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// printform.c: the print's form drawn over the editor, its settings kept for the next print. The print itself goes to
// the CLI's print with the view's text
#include "printform.h"

#include "../../../includes/command_line/cli_internal.h"
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/messages/messages.h"
#include "../../cli/src/print/print.h"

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
// the max bytes of a field's text with its end
#define PRINTFORM_FIELD CLI_PATH_MAX_LEN

// A field's text and its bytes
typedef struct
{
    char text[PRINTFORM_FIELD];
    unsigned long long length;
} PrintformField;

// The form, the process's own. It holds the fields path, uri, pages and copies, and the paper's place among the
// papers. Then the boxes, the row with the keys, and the view to print with its title
static PrintformField s_fields[4];
static unsigned int s_paper;
static int s_landscape;
static int s_gray;
static unsigned int s_focused;
static char s_key[CLI_NAME_MAX_LEN];
static char s_title[CLI_PATH_MAX_LEN];

// the papers in the order a press steps them, as the listing's layout names them
static const char *const s_papers[2] = {"a4", "letter"};
// each row's label, its name in the listing's layout, and the print button's text, the command's name
static const char *const s_labels[PRINTFORM_ROWS] = {"path", "uri",   "paper",  "landscape",
                                                     "gray", "pages", "copies", "print"};

typedef struct
{
    const GuiWorkCfg *work;
    int pixels;
    unsigned int row;
    GuiRect rect;
    const char *text;
    unsigned long long length;
    GuiColor color;
    float x_f32;
} PrintformCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int printform_scaled(const PrintformCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the row `row`'s rectangle, from the view's top under its padding
EMBED_INLINE GuiRect printform_row(const PrintformCtx *args)
{
    const GuiRect rect = args->work->rect;
    const int pad = EMBED_CALL(printform_scaled, PrintformCtx, .work = args->work, .pixels = GUI_PRINTFORM_PAD);
    const int height = EMBED_CALL(printform_scaled, PrintformCtx, .work = args->work, .pixels = GUI_PRINTFORM_ROW);
    // the rows are eight, far inside an int
    return (GuiRect){rect.x + pad, rect.y + pad + ((int)args->row * height), rect.width - (2 * pad), height};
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
    const GuiWorkCfg *const work = args->work;
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = (int)GUI_PRINTFORM_SIZE);
    return EMBED_CALL(
        gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
        .face = GUI_FACE_HEAD, .size = size, .x_f32 = args->x_f32,
        .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = work->glyphs, .face = GUI_FACE_HEAD,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect));
}

// `rect` filled with `color` inside the view
EMBED_INLINE void printform_fill(const PrintformCtx *args)
{
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->work->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect,
                                  .other = args->work->rect),
               .color = args->color);
}

// A row drawn: its label in the label column, then its value. A field is a box with its text, its border in signal
// while it has the keys. The paper is its name in a box, a box turned on shows signal inside, and the button is its
// label in a box
EMBED_INLINE void printform_row_draw(const PrintformCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const GuiRect row = EMBED_CALL(printform_row, PrintformCtx, .work = work, .row = args->row);
    const int label = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = GUI_PRINTFORM_LABEL);
    const int pad = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = GUI_PRINTFORM_PAD);
    const int one = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = 1);
    const unsigned long long label_length = cellul.len(&(CatenaFinitaCfg){.src = s_labels[args->row], .cap = 16ULL});
    if (args->row != PRINTFORM_BUTTON)
    {
        (void)EMBED_CALL(printform_text, PrintformCtx, .work = work, .text = s_labels[args->row],
                         .length = label_length, .color = palette->text_2, .x_f32 = (float)row.x,
                         .rect = (GuiRect){row.x, row.y, label, row.height});
    }
    const GuiRect value = {row.x + label, row.y + (2 * one), row.width - label, row.height - (4 * one)};
    if ((args->row == PRINTFORM_LANDSCAPE) || (args->row == PRINTFORM_GRAY))
    {
        const int side = EMBED_CALL(printform_scaled, PrintformCtx, .work = work, .pixels = GUI_PRINTFORM_BOX);
        const GuiRect box = {value.x, row.y + ((row.height - side) / 2), side, side};
        const int on = (args->row == PRINTFORM_LANDSCAPE) ? s_landscape : s_gray;
        EMBED_CALL(printform_fill, PrintformCtx, .work = work, .rect = box, .color = palette->line);
        EMBED_CALL(printform_fill, PrintformCtx, .work = work,
                   .rect = (GuiRect){box.x + one, box.y + one, box.width - (2 * one), box.height - (2 * one)},
                   .color = on ? palette->signal : palette->editor_background);
        return;
    }
    const int button = args->row == PRINTFORM_BUTTON;
    const unsigned int field = EMBED_CALL(printform_field_of, PrintformCtx, .row = args->row);
    const char *const text = button                           ? s_labels[args->row]
                             : (args->row == PRINTFORM_PAPER) ? s_papers[s_paper]
                                                              : s_fields[field].text;
    const unsigned long long length = button ? label_length
                                      : (args->row == PRINTFORM_PAPER)
                                          ? cellul.len(&(CatenaFinitaCfg){.src = s_papers[s_paper], .cap = 8ULL})
                                          : s_fields[field].length;
    const int keys = (field < 4u) && (s_focused == args->row);
    const GuiRect frame = button ? (GuiRect){value.x, value.y, label, value.height} : value;
    EMBED_CALL(printform_fill, PrintformCtx, .work = work, .rect = frame,
               .color = keys ? palette->signal : palette->line);
    EMBED_CALL(printform_fill, PrintformCtx, .work = work,
               .rect = (GuiRect){frame.x + one, frame.y + one, frame.width - (2 * one), frame.height - (2 * one)},
               .color = button ? palette->button : palette->editor_background);
    const float after = EMBED_CALL(printform_text, PrintformCtx, .work = work, .text = text, .length = length,
                                   .color = palette->text, .x_f32 = (float)(frame.x + pad), .rect = frame);
    if (keys)
    {
        EMBED_CALL(printform_fill, PrintformCtx, .work = work,
                   .rect = (GuiRect){(int)(after + 0.5f), frame.y + (2 * one), 2 * one, frame.height - (4 * one)},
                   .color = palette->caret);
    }
}

static void printform_draw(const GuiWorkCfg *args)
{
    EMBED_CALL(printform_fill, PrintformCtx, .work = args, .rect = args->rect,
               .color = args->palette->editor_background);
    for (unsigned int row = 0u; row < PRINTFORM_ROWS; row += 1u)
    {
        EMBED_CALL(printform_row_draw, PrintformCtx, .work = args, .row = row);
    }
}

static int printform_hit(const GuiWorkCfg *args)
{
    for (unsigned int row = 0u; row < PRINTFORM_ROWS; row += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                       .rect = EMBED_CALL(printform_row, PrintformCtx, .work = args, .row = row), .x = args->x,
                       .y = args->y))
        {
            *args->index_out = row;
            return 1;
        }
    }
    return 0;
}

// The text that the view under the form's key holds, printed with the form's settings. The context is the
// configuration of gui_printform_print, and its `err_msg` takes why a print failed
typedef struct
{
    const GuiPrintformCfg *print;
    int printed;
} PrintformRun;

static void printform_text_printed(const CliEachTextLengthCfg *args)
{
    PrintformRun *const run = args->context;
    // the copies the field names, 1 where it names none
    const char *stop = NULL;
    const unsigned long long copies = cellul.to_ulong(&(TransfiguroCfg){.src = s_fields[3].text, .end = &stop});
    // the path as typed, under the tree's top where it starts at no root
    char whole[CLI_PATH_MAX_LEN];
    const char *const root = cli_command_line_root();
    const int top = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = s_fields[0].text) != 0ULL;
    if (!top && (root != NULL))
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = s_fields[0].text, .joined = whole);
    }
    run->printed = cli_print_document(&(CliPrintTextOutCfg){
        .title = s_title,
        .text = args->text,
        .size = args->length,
        .paper = s_papers[s_paper],
        .landscape = s_landscape,
        .gray = s_gray,
        .pages = s_fields[2].text,
        // the copies a field names are far fewer than an unsigned int counts
        .copies = ((stop != s_fields[3].text) && (copies > 0ULL) && (copies < 1000ULL)) ? (unsigned int)copies : 1u,
        .uri = s_fields[1].text,
        .path = (!top && (root != NULL)) ? whole : s_fields[0].text,
        .err_msg = run->print->err_msg});
}

int gui_printform_print(const GuiPrintformCfg *args)
{
    PrintformRun run = {args, 0};
    if ((s_fields[0].length == 0ULL) && (s_fields[1].length == 0ULL))
    {
        mmgr_line_put(args->err_msg, cli_message("printform.path-uri-empty"));
        return 0;
    }
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = s_key, .each = printform_text_printed,
                     .context = &run);
    return run.printed;
}

void gui_printform_set(const GuiPrintformCfg *args)
{
    VerbaLinea key = {s_key, sizeof(s_key), 0ULL};
    mmgr_line_put(&key, args->key);
    (void)mmgr_line_finish(&key);
    VerbaLinea title = {s_title, sizeof(s_title), 0ULL};
    mmgr_line_put(&title, args->title);
    (void)mmgr_line_finish(&title);
    if ((s_fields[0].length == 0ULL) && (args->path != NULL))
    {
        VerbaLinea path = {s_fields[0].text, PRINTFORM_FIELD, 0ULL};
        mmgr_line_put(&path, args->path);
        s_fields[0].length = mmgr_line_finish(&path);
    }
    s_focused = (s_focused < PRINTFORM_ROWS) ? s_focused : PRINTFORM_PATH;
}

// the print run, a notice of where the PDF went or why it failed
EMBED_INLINE void printform_printed(const PrintformCtx *args)
{
    (void)args;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int printed = gui_printform_print(&(GuiPrintformCfg){.err_msg = &err_msg});
    cli_notice_post(
        &(CliNoticesCfg){.text = printed ? ((s_fields[1].length != 0ULL) ? s_fields[1].text : s_fields[0].text)
                                         : ((mmgr_line_finish(&err_msg) != 0ULL) ? why : s_labels[PRINTFORM_BUTTON]),
                         .failed = !printed});
}

// A press on a row: a field takes the keys, the paper steps to the next, a box turns, and the button prints
static unsigned int printform_press(const GuiWorkCfg *args)
{
    switch (args->index)
    {
    case PRINTFORM_PAPER:
        s_paper = (s_paper + 1u) % 2u;
        break;
    case PRINTFORM_LANDSCAPE:
        s_landscape = !s_landscape;
        break;
    case PRINTFORM_GRAY:
        s_gray = !s_gray;
        break;
    case PRINTFORM_BUTTON:
        EMBED_CALL(printform_printed, PrintformCtx, .work = args);
        return GUI_WORK_CLOSES;
    default:
        s_focused = (args->index < PRINTFORM_ROWS) ? args->index : s_focused;
        break;
    }
    return GUI_WORK_TAKEN;
}

static unsigned int printform_wheel(const GuiWorkCfg *args)
{
    (void)args;
    return GUI_WORK_TAKEN;
}

// The last character of the field with the keys erased: the continuation bytes before its lead byte go with it
EMBED_INLINE void printform_erased(const PrintformCtx *args)
{
    (void)args;
    // a row with no field, 4, has no text to erase, as for the text typed
    const unsigned int at = EMBED_CALL(printform_field_of, PrintformCtx, .row = s_focused);
    if (at >= 4u)
    {
        return;
    }
    PrintformField *const field = &s_fields[at];
    while (field->length > 0ULL)
    {
        field->length -= 1ULL;
        if (((unsigned char)field->text[field->length] & 0xC0u) != 0x80u)
        {
            break;
        }
    }
    field->text[field->length] = '\0';
}

// Tab and Down give the keys to the next field, Shift+Tab and Up to the one before. Backspace erases. Enter prints and
// closes the form. Escape closes it, as the host takes it. Every other key does nothing while the form shows
static unsigned int printform_key(const GuiWorkCfg *args)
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
        return GUI_WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        EMBED_CALL(printform_erased, PrintformCtx, .work = args);
        return GUI_WORK_TAKEN;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        EMBED_CALL(printform_printed, PrintformCtx, .work = args);
        return GUI_WORK_CLOSES;
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}) ? GUI_WORK_PASSED
                                                                                             : GUI_WORK_TAKEN;
}

// text typed goes after the text of the field with the keys, what passes its bound left off
static unsigned int printform_text_typed(const GuiWorkCfg *args)
{
    const unsigned int at = EMBED_CALL(printform_field_of, PrintformCtx, .row = s_focused);
    if (at < 4u)
    {
        PrintformField *const field = &s_fields[at];
        const unsigned long long room = PRINTFORM_FIELD - 1ULL - field->length;
        const unsigned long long bytes = (args->length < room) ? args->length : room;
        memor.cpy(&(MemoriaCfg){.dst = field->text + field->length, .src = args->text, .bytes = (embed_word)bytes});
        field->length += bytes;
        field->text[field->length] = '\0';
    }
    return GUI_WORK_TAKEN;
}

static void printform_close(const GuiWorkCfg *args)
{
    (void)args;
}

const GuiWorkTable gui_printform_table = {
    .name = "print",
    .draw = printform_draw,
    .hit = printform_hit,
    .press = printform_press,
    .wheel = printform_wheel,
    .key = printform_key,
    .text = printform_text_typed,
    .close = printform_close,
};
