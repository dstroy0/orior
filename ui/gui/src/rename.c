// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rename.c: Rename Symbol's box: its text and selection, its keys, and its drawing over the name's cell
#include "rename.h"

#include "../../../includes/develop/editor/view.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/window/frame.h"
#include "../../../includes/window/panel.h"

typedef struct
{
    GuiRename *rename;
    const char *name;
    int pixels;
    int scale;
} RenameCtx;

// the boxes of the program, one for each of the box numbers of rename.h
static GuiRename s_boxes[GUI_RENAME_BOXES];

// `pixels` of the page at the box's scale
EMBED_INLINE int rename_scaled(const RenameCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels, .scale = args->scale);
}

void gui_rename_init(const GuiRenameCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = &s_boxes[args->box], .val = 0, .bytes = EMBED_SIZEOF(s_boxes[args->box])});
}

const GuiRename *gui_rename_state(const GuiRenameCfg *args)
{
    return &s_boxes[args->box];
}

int gui_rename_open(const GuiRenameCfg *args)
{
    GuiRename *const rename = &s_boxes[args->box];
    Position cursor = {0ULL, 0ULL};
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (!view_cursor(&(ViewCursorCfg){.key = args->key, .cursor = &cursor, .anchor = EMBED_NULL}) ||
        !EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = args->key, .line_value = cursor.line,
                    .col_value = cursor.col, .from = &from, .to = &to, .word_text = rename->text,
                    .capacity = EMBED_SIZEOF(rename->text)))
    {
        return 0;
    }
    rename->open = 1;
    rename->selected = 1;
    rename->from = (Position){cursor.line, from};
    rename->to = (Position){cursor.line, to};
    rename->length = cellul.len(&(CatenaFinitaCfg){.src = rename->text, .cap = EMBED_SIZEOF(rename->text)});
    rename->rect = (Rect){0, 0, 0, 0};
    return 1;
}

void gui_rename_open_empty(const GuiRenameCfg *args)
{
    gui_rename_init(args);
    GuiRename *const rename = &s_boxes[args->box];
    rename->open = 1;
    // the label and the example go in where each fits the box's room, and the box has none where it does not
    const unsigned long long labelled =
        (args->label != EMBED_NULL)
            ? cellul.len(&(CatenaFinitaCfg){.src = args->label, .cap = EMBED_SIZEOF(rename->label)})
            : 0ULL;
    if ((labelled != 0ULL) && (labelled < EMBED_SIZEOF(rename->label)))
    {
        memor.cpy(&(MemoriaCfg){.dst = rename->label, .src = args->label, .bytes = (embed_word)labelled});
        rename->label[labelled] = '\0';
    }
    const unsigned long long hinted =
        (args->hint != EMBED_NULL)
            ? cellul.len(&(CatenaFinitaCfg){.src = args->hint, .cap = EMBED_SIZEOF(rename->hint)})
            : 0ULL;
    if ((hinted != 0ULL) && (hinted < EMBED_SIZEOF(rename->hint)))
    {
        memor.cpy(&(MemoriaCfg){.dst = rename->hint, .src = args->hint, .bytes = (embed_word)hinted});
        rename->hint[hinted] = '\0';
    }
    if (args->text != EMBED_NULL)
    {
        // the text goes in whole as the selection, which the first text typed replaces. The box opens empty where the
        // text does not fit it
        const unsigned long long length =
            cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = EMBED_SIZEOF(rename->text)});
        if (length < EMBED_SIZEOF(rename->text))
        {
            memor.cpy(&(MemoriaCfg){.dst = rename->text, .src = args->text, .bytes = (embed_word)length});
            rename->text[length] = '\0';
            rename->length = length;
            rename->selected = length != 0ULL;
        }
    }
}

void gui_rename_close(const GuiRenameCfg *args)
{
    gui_rename_init(args);
}

// the last character erased: the continuation bytes before its lead byte go with it
EMBED_INLINE void rename_erased(const RenameCtx *args)
{
    GuiRename *const rename = args->rename;
    while (rename->length > 0ULL)
    {
        rename->length -= 1ULL;
        if (((unsigned char)rename->text[rename->length] & 0xC0u) != 0x80u)
        {
            break;
        }
    }
    rename->text[rename->length] = '\0';
}

unsigned int gui_rename_key(const GuiRenameCfg *args)
{
    GuiRename *const rename = &s_boxes[args->box];
    if (!rename->open)
    {
        return GUI_RENAME_PASSED;
    }
    const int escape = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = NAME_MAX_LEN});
    const int enter = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = NAME_MAX_LEN});
    const int backspace = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = NAME_MAX_LEN});
    if (escape)
    {
        return GUI_RENAME_CLOSES;
    }
    if (enter)
    {
        return (rename->length != 0ULL) ? GUI_RENAME_ACCEPTS : GUI_RENAME_CLOSES;
    }
    if (backspace)
    {
        if (rename->selected)
        {
            rename->length = 0ULL;
            rename->text[0] = '\0';
            rename->selected = 0;
        }
        else
        {
            EMBED_CALL(rename_erased, RenameCtx, .rename = rename);
        }
    }
    return GUI_RENAME_TAKEN;
}

int gui_rename_text(const GuiRenameCfg *args)
{
    GuiRename *const rename = &s_boxes[args->box];
    if (!rename->open)
    {
        return 0;
    }
    if (rename->selected)
    {
        rename->length = 0ULL;
        rename->selected = 0;
    }
    // a name's bytes are fewer than the box holds. The call leaves off what goes past the end
    const unsigned long long room = EMBED_SIZEOF(rename->text) - 1ULL - rename->length;
    const unsigned long long bytes = (args->length < room) ? args->length : room;
    memor.cpy(&(MemoriaCfg){.dst = rename->text + rename->length, .src = args->text, .bytes = (embed_word)bytes});
    rename->length += bytes;
    rename->text[rename->length] = '\0';
    return 1;
}

void gui_rename_draw(const GuiRenameCfg *args)
{
    GuiRename *const rename = &s_boxes[args->box];
    if (!rename->open)
    {
        return;
    }
    const int pad_x = EMBED_CALL(rename_scaled, RenameCtx, .pixels = GUI_RENAME_PAD_X, .scale = args->scale);
    const int pad_y = EMBED_CALL(rename_scaled, RenameCtx, .pixels = GUI_RENAME_PAD_Y, .scale = args->scale);
    const int caret = EMBED_CALL(rename_scaled, RenameCtx, .pixels = GUI_RENAME_CARET, .scale = args->scale);
    const unsigned int size =
        (unsigned int)EMBED_CALL(rename_scaled, RenameCtx, .pixels = (int)GUI_RENAME_SIZE, .scale = args->scale);
    const float text_width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_CODE, .size = size,
                                        .text = rename->text, .length = rename->length);
    const int least = EMBED_CALL(rename_scaled, RenameCtx, .pixels = GUI_RENAME_MIN_WIDTH, .scale = args->scale);
    // A label takes a row of the anchor's height over the text, in the menus' face. The box is as wide as the wider of
    // the label and the field
    const unsigned long long label_length =
        cellul.len(&(CatenaFinitaCfg){.src = rename->label, .cap = EMBED_SIZEOF(rename->label)});
    const int label_row = (label_length != 0ULL) ? args->anchor.height : 0;
    const float label_width = (label_length != 0ULL)
                                  ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD,
                                               .size = size, .text = rename->label, .length = label_length)
                                  : 0.0f;
    // the example shows in the field while it is empty, and the box is as wide as the example too
    const unsigned long long hint_length =
        (rename->length == 0ULL)
            ? cellul.len(&(CatenaFinitaCfg){.src = rename->hint, .cap = EMBED_SIZEOF(rename->hint)})
            : 0ULL;
    const float hint_width = (hint_length != 0ULL)
                                 ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_CODE,
                                              .size = size, .text = rename->hint, .length = hint_length)
                                 : 0.0f;
    const float field_width = (hint_width > text_width) ? hint_width : text_width;
    const int text_inside = (int)(field_width + 0.5f) + caret;
    const int label_inside = (int)(label_width + 0.5f);
    const int inside_width = (text_inside > label_inside) ? text_inside : label_inside;
    const int width = ((inside_width > least) ? inside_width : least) + (2 * pad_x);
    const int height = label_row + args->anchor.height + (2 * pad_y);
    // the box starts at the name's cell and stays inside the bounds
    int x = args->anchor.x - pad_x;
    int y = args->anchor.y - pad_y;
    const int right = args->bounds.x + args->bounds.width;
    const int foot = args->bounds.y + args->bounds.height;
    x = (x + width > right) ? right - width : x;
    x = (x < args->bounds.x) ? args->bounds.x : x;
    y = (y + height > foot) ? foot - height : y;
    y = (y < args->bounds.y) ? args->bounds.y : y;
    rename->rect = (Rect){x, y, width, height};
    EMBED_CALL(window_panel.box_draw, PanelCfg, .raster = args->raster, .palette = args->palette, .rect = rename->rect,
               .scale = args->scale);
    const int text_x = x + pad_x;
    // the label in the quieter text color on its row, and the text on the row under it
    if (label_row != 0)
    {
        const int label_baseline = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_HEAD, .size = size,
                                              .top = y + pad_y, .pixel_height = label_row);
        (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .face = FACE_HEAD,
                         .size = size, .x_f32 = (float)text_x, .y = label_baseline, .text = rename->label,
                         .length = label_length, .color = args->palette->text_2, .clip = rename->rect);
    }
    const int field_y = y + label_row;
    const int baseline = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_CODE, .size = size,
                                    .top = field_y, .pixel_height = height - label_row);
    if (rename->selected && (rename->length != 0ULL))
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
                   .rect = (Rect){text_x, field_y + pad_y, (int)(text_width + 0.5f), args->anchor.height},
                   .color = args->palette->selection);
    }
    if (hint_length != 0ULL)
    {
        (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .face = FACE_CODE,
                         .size = size, .x_f32 = (float)text_x, .y = baseline, .text = rename->hint,
                         .length = hint_length, .color = args->palette->text_3, .clip = rename->rect);
    }
    const float after =
        EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .face = FACE_CODE,
                   .size = size, .x_f32 = (float)text_x, .y = baseline, .text = rename->text, .length = rename->length,
                   .color = args->palette->editor_text, .clip = rename->rect);
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = (Rect){(int)(after + 0.5f), field_y + pad_y, caret, args->anchor.height},
               .color = args->palette->caret);
}

int gui_rename_hit(const GuiRenameCfg *args)
{
    const GuiRename *const rename = &s_boxes[args->box];
    return rename->open &&
           EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rename->rect, .x = args->x, .y = args->y);
}
