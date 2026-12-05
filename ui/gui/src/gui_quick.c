// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_quick.c: the quick open's box near the top of the work. It holds the field with the typed text and its caret, and
// the rows as the CLI lists them under it. The box passes each key, text, press and wheel to the CLI's quick open
#include "quick.h"

#include "../../../includes/raster/raster.h"
#include "../../../includes/window/panel.h"
#include "../../cli/src/command_line/cli_internal.h"

// The box's parts in the frame: the box, the field in its head, and the rows under it. Then a row's height, and how
// many rows the box shows from the first row in sight
typedef struct
{
    GuiRect box;
    GuiRect field;
    GuiRect rows;
    int row_height;
    unsigned int shown;
} QuickLayout;

typedef struct
{
    const GuiFrame *frame;
    const CliQuickView *view;
    const QuickLayout *layout;
    const CliQuickRow *row;
    GuiRaster *raster;
    GuiGlyphs *glyphs;
    const GuiPalette *palette;
    GuiRect rect;
    GuiRect clip;
    const char *text;
    unsigned long long length;
    const unsigned int *marks;
    unsigned int mark_count;
    unsigned int face;
    unsigned int size;
    GuiColor color;
    float x_f32;
    int baseline;
    int pixels;
} QuickCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int quick_scaled(const QuickCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels, .scale = args->frame->scale);
}

// How many rows the box shows at max in `frame`. That is as many as fit under the field above the work's foot. It is
// GUI_QUICK_ROWS at max and 1 at the least
EMBED_INLINE unsigned int quick_room(const QuickCtx *args)
{
    const GuiFrame *const frame = args->frame;
    const int top = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_TOP);
    const int field = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_FIELD);
    const int pad = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_PAD);
    const int row = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_ROW);
    const int margin = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_MARGIN);
    const int room = frame->work.height - top - field - (3 * pad) - margin;
    // a row is at least a pixel tall, and the room is a count of rows below GUI_QUICK_ROWS where it is not negative
    const unsigned int fit = ((room > 0) && (row > 0)) ? (unsigned int)(room / row) : 0u;
    return (fit < 1u) ? 1u : ((fit > GUI_QUICK_ROWS) ? GUI_QUICK_ROWS : fit);
}

// The box laid out in `frame` for `view`. It goes at the middle of the work's width under its top, as wide as
// GUI_QUICK_WIDTH and inside the margins. Its rows are those from the first in sight, as many as fit
EMBED_INLINE QuickLayout quick_layout(const QuickCtx *args)
{
    const GuiFrame *const frame = args->frame;
    const CliQuickView *const view = args->view;
    const int margin = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_MARGIN);
    const int top = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_TOP);
    const int field = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_FIELD);
    const int pad = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_PAD);
    const int row = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_ROW);
    const int widest = EMBED_CALL(quick_scaled, QuickCtx, .frame = frame, .pixels = GUI_QUICK_WIDTH);
    const int room = frame->work.width - (2 * margin);
    const int width = (widest < room) ? widest : ((room > 0) ? room : frame->work.width);
    const unsigned int left = (view->rows > view->scroll) ? (view->rows - view->scroll) : 0u;
    const unsigned int fit = EMBED_CALL(quick_room, QuickCtx, .frame = frame);
    const unsigned int shown = (left < fit) ? left : fit;
    const int x = frame->work.x + ((frame->work.width - width) / 2);
    const int y = frame->work.y + top;
    // the rows shown are at most GUI_QUICK_ROWS, which an int counts
    const int rows_height = (int)shown * row;
    const int height = pad + field + ((shown != 0u) ? pad + rows_height : 0) + pad;
    return (QuickLayout){.box = (GuiRect){x, y, width, height},
                         .field = (GuiRect){x + pad, y + pad, width - (2 * pad), field},
                         .rows = (GuiRect){x + pad, y + pad + field + pad, width - (2 * pad), rows_height},
                         .row_height = row,
                         .shown = shown};
}

// `length` bytes of `text` drawn from `x_f32` on `baseline` in `face` and `color`. The `mark_count` pairs of `marks`,
// each a byte offset and bytes, go in the bold of the face in the signal's color. The x past the text
EMBED_INLINE float quick_marked_draw(const QuickCtx *args)
{
    const unsigned int bold = (args->face == GUI_FACE_CODE) ? GUI_FACE_CODE_BOLD : args->face;
    float x = args->x_f32;
    unsigned long long at = 0ULL;
    for (unsigned int mark = 0u; mark < args->mark_count; mark += 1u)
    {
        const unsigned long long from = args->marks[2u * mark];
        const unsigned long long to = from + args->marks[(2u * mark) + 1u];
        // the call draws no mark out of order or past the text
        if ((from < at) || (to > args->length))
        {
            continue;
        }
        x = EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                       .glyphs = args->glyphs, .face = args->face, .size = args->size, .x_f32 = x,
                       .y = args->baseline, .text = args->text + at, .length = from - at, .color = args->color,
                       .clip = args->clip);
        x = EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                       .glyphs = args->glyphs, .face = bold, .size = args->size, .x_f32 = x, .y = args->baseline,
                       .text = args->text + from, .length = to - from, .color = args->palette->signal,
                       .clip = args->clip);
        at = to;
    }
    return EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                      .glyphs = args->glyphs, .face = args->face, .size = args->size, .x_f32 = x, .y = args->baseline,
                      .text = args->text + at, .length = args->length - at, .color = args->color, .clip = args->clip);
}

// The field: the typed text and the caret after the byte that the caret is at. While the text is empty, the field
// shows the sentence of what the box reads, quiet
EMBED_INLINE void quick_field_draw(const QuickCtx *args)
{
    const CliQuickView *const view = args->view;
    const GuiRect field = args->layout->field;
    EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = args->raster, .rect = field,
               .radius = (unsigned int)EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame,
                                                  .pixels = GUI_QUICK_RADIUS),
               .color = args->palette->well);
    const int pad = EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = GUI_QUICK_PAD);
    const int caret = EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = GUI_QUICK_CARET);
    const unsigned int size =
        (unsigned int)EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = (int)GUI_QUICK_FIELD_SIZE);
    const int baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = args->glyphs,
                                    .face = GUI_FACE_CODE, .size = size, .top = field.y, .pixel_height = field.height);
    const GuiRect clip = {field.x + pad, field.y, field.width - (2 * pad), field.height};
    const float text_x = (float)(field.x + pad);
    if (view->length == 0ULL)
    {
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                         .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = size, .x_f32 = text_x, .y = baseline,
                         .text = view->placeholder, .length = view->placeholder_length,
                         .color = args->palette->text_3, .clip = clip);
    }
    else
    {
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                         .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = size, .x_f32 = text_x, .y = baseline,
                         .text = view->text, .length = view->length, .color = args->palette->editor_text, .clip = clip);
    }
    const unsigned long long before = (view->caret < view->length) ? view->caret : view->length;
    const float caret_x = text_x + EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg,
                                              .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = size,
                                              .text = view->text, .length = before);
    const int text_height = field.height - (2 * pad);
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                  .one = (GuiRect){(int)(caret_x + 0.5f), field.y + pad, caret, text_height},
                                  .other = clip),
               .color = args->palette->caret);
}

// The row `row` in `rect`. A heading is quiet and bold, and a sentence quiet. Any other row has its label with its
// marks, its detail quieter after it, and a command's keys at its right end
EMBED_INLINE void quick_row_draw(const QuickCtx *args)
{
    const CliQuickRow *const row = args->row;
    const GuiRect rect = args->rect;
    const int pad = EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = GUI_QUICK_PAD);
    const int gap = EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = GUI_QUICK_GAP);
    const unsigned int label_size =
        (unsigned int)EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = (int)GUI_QUICK_LABEL_SIZE);
    const unsigned int detail_size =
        (unsigned int)EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = (int)GUI_QUICK_DETAIL_SIZE);
    const unsigned int keys_size =
        (unsigned int)EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame, .pixels = (int)GUI_QUICK_KEYS_SIZE);
    const GuiRect clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg,
                                    .one = (GuiRect){rect.x + pad, rect.y, rect.width - (2 * pad), rect.height},
                                    .other = args->clip);
    const int heading = row->type == CLI_QUICK_ROW_HEADING;
    const int sentence = (row->type == CLI_QUICK_ROW_TEXT) || (row->type == CLI_QUICK_ROW_READING);
    const unsigned int label_face = heading ? GUI_FACE_HEAD_BOLD : GUI_FACE_CODE;
    const int label_baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = args->glyphs,
                                          .face = label_face, .size = label_size, .top = rect.y,
                                          .pixel_height = rect.height);
    // the keys go first at the right end, and the label and the detail stop short of them
    float keys_width = 0.0f;
    if (row->keys_length != 0ULL)
    {
        keys_width = EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = args->glyphs,
                                .face = GUI_FACE_CODE, .size = keys_size, .text = row->keys, .length = row->keys_length);
        const int keys_baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = args->glyphs,
                                             .face = GUI_FACE_CODE, .size = keys_size, .top = rect.y,
                                             .pixel_height = rect.height);
        (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = args->raster,
                         .glyphs = args->glyphs, .face = GUI_FACE_CODE, .size = keys_size,
                         .x_f32 = (float)(clip.x + clip.width) - keys_width, .y = keys_baseline, .text = row->keys,
                         .length = row->keys_length, .color = args->palette->text_3, .clip = clip);
    }
    const int keys_room = (keys_width > 0.0f) ? (int)(keys_width + 0.5f) + gap : 0;
    const GuiRect text_clip = {clip.x, clip.y, (clip.width > keys_room) ? clip.width - keys_room : 0, clip.height};
    const GuiColor label_color = (heading || sentence) ? args->palette->text_3 : args->palette->text;
    const float after = EMBED_CALL(quick_marked_draw, QuickCtx, .raster = args->raster, .glyphs = args->glyphs,
                                   .palette = args->palette, .face = label_face, .size = label_size,
                                   .x_f32 = (float)clip.x, .baseline = label_baseline, .text = row->label,
                                   .length = row->label_length, .marks = row->label_marks,
                                   .mark_count = row->label_mark_count, .color = label_color, .clip = text_clip);
    if (row->detail_length != 0ULL)
    {
        const int detail_baseline = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = args->glyphs,
                                               .face = GUI_FACE_CODE, .size = detail_size, .top = rect.y,
                                               .pixel_height = rect.height);
        (void)EMBED_CALL(quick_marked_draw, QuickCtx, .raster = args->raster, .glyphs = args->glyphs,
                         .palette = args->palette, .face = GUI_FACE_CODE, .size = detail_size,
                         .x_f32 = after + (float)gap, .baseline = detail_baseline, .text = row->detail,
                         .length = row->detail_length, .marks = row->detail_marks,
                         .mark_count = row->detail_mark_count, .color = args->palette->text_3, .clip = text_clip);
    }
}

GuiRect gui_quick_box(const GuiQuickCfg *args)
{
    CliQuickView view;
    EMBED_CALL(cli_quick.view, CliQuickCfg, .view_out = &view);
    if (!view.open)
    {
        return (GuiRect){0, 0, 0, 0};
    }
    return EMBED_CALL(quick_layout, QuickCtx, .frame = args->frame, .view = &view).box;
}

unsigned int gui_quick_displayed(const GuiQuickCfg *args)
{
    return EMBED_CALL(quick_room, QuickCtx, .frame = args->frame);
}

void gui_quick_draw(const GuiQuickCfg *args)
{
    CliQuickView view;
    EMBED_CALL(cli_quick.view, CliQuickCfg, .view_out = &view);
    if (!view.open)
    {
        return;
    }
    const QuickLayout layout = EMBED_CALL(quick_layout, QuickCtx, .frame = args->frame, .view = &view);
    EMBED_CALL(gui_panel.box_draw, GuiPanelCfg, .raster = args->raster, .palette = args->palette, .rect = layout.box,
               .scale = args->frame->scale);
    EMBED_CALL(quick_field_draw, QuickCtx, .frame = args->frame, .view = &view, .layout = &layout,
               .raster = args->raster, .glyphs = args->glyphs, .palette = args->palette);
    const GuiRect clip =
        EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = layout.rows, .other = args->frame->inside);
    for (unsigned int shown = 0u; shown < layout.shown; shown += 1u)
    {
        const unsigned int at = view.scroll + shown;
        CliQuickRow row;
        if (!EMBED_CALL(cli_quick.row, CliQuickCfg, .at = at, .row_out = &row))
        {
            break;
        }
        // the rows shown are at most GUI_QUICK_ROWS, which an int counts
        const GuiRect rect = {layout.rows.x, layout.rows.y + ((int)shown * layout.row_height), layout.rows.width,
                              layout.row_height};
        // The pointed row is among the rows shown where it is not negative. A heading and a sentence open nothing, and
        // they go on no ground
        const int pointed = (args->pointed >= 0) && ((unsigned int)args->pointed == at);
        const int opens = (row.type != CLI_QUICK_ROW_HEADING) && (row.type != CLI_QUICK_ROW_TEXT) &&
                          (row.type != CLI_QUICK_ROW_READING);
        if (opens && ((at == view.chosen) || pointed))
        {
            EMBED_CALL(gui_raster_rect_color.round, GuiRasterRectColorCfg, .raster = args->raster,
                       .rect = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = rect, .other = clip),
                       .radius = (unsigned int)EMBED_CALL(quick_scaled, QuickCtx, .frame = args->frame,
                                                          .pixels = GUI_QUICK_RADIUS),
                       .color = (at == view.chosen) ? args->palette->selection_idle : args->palette->current);
        }
        EMBED_CALL(quick_row_draw, QuickCtx, .frame = args->frame, .row = &row, .rect = rect, .clip = clip,
                   .raster = args->raster, .glyphs = args->glyphs, .palette = args->palette);
    }
}

unsigned int gui_quick_hit(const GuiQuickCfg *args)
{
    CliQuickView view;
    EMBED_CALL(cli_quick.view, CliQuickCfg, .view_out = &view);
    if (!view.open)
    {
        return CLI_HIT_NONE;
    }
    const QuickLayout layout = EMBED_CALL(quick_layout, QuickCtx, .frame = args->frame, .view = &view);
    if ((layout.row_height > 0) &&
        EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = layout.rows, .x = args->x, .y = args->y))
    {
        // a pixel inside the rows is on a row that is not negative
        *args->index_out = view.scroll + (unsigned int)((args->y - layout.rows.y) / layout.row_height);
        return CLI_HIT_QUICK_ROW;
    }
    return EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = layout.box, .x = args->x, .y = args->y)
               ? CLI_HIT_QUICK_BOX
               : CLI_HIT_QUICK_OUTSIDE;
}

int gui_quick_key(const GuiQuickCfg *args)
{
    const char *const name = args->name;
    const unsigned int displayed = EMBED_CALL(quick_room, QuickCtx, .frame = args->frame);
    CliQuickView view;
    EMBED_CALL(cli_quick.view, CliQuickCfg, .view_out = &view);
    if (!view.open)
    {
        return EMBED_CALL(cli_quick.shift, CliQuickCfg, .name = name, .root = args->root, .key = args->key,
                          .displayed = displayed, .now_ms = args->now_ms) ||
               EMBED_CALL(cli_quick.key, CliQuickCfg, .name = name, .root = args->root, .key = args->key,
                          .displayed = displayed, .now_ms = args->now_ms);
    }
    // the steps of the chosen row: Up, Down, PageUp and PageDown
    static const struct
    {
        const char *name;
        int by;
    } s_steps[] = {{"Up", -1}, {"Down", 1}, {"PageUp", -GUI_QUICK_PAGE}, {"PageDown", GUI_QUICK_PAGE}};
    for (unsigned int at = 0u; at < sizeof(s_steps) / sizeof(s_steps[0]); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_steps[at].name, .cap = CLI_NAME_MAX_LEN}))
        {
            EMBED_CALL(cli_quick.step, CliQuickCfg, .by = s_steps[at].by, .displayed = displayed);
            return 1;
        }
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Enter", .cap = CLI_NAME_MAX_LEN}))
    {
        (void)EMBED_CALL(cli_quick.choose, CliQuickCfg, .at = CLI_QUICK_CHOSEN, .choice_out = args->choice_out);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Escape", .cap = CLI_NAME_MAX_LEN}))
    {
        EMBED_CALL(cli_quick.close, CliQuickCfg, .at = 0u);
        return 1;
    }
    // every other key edits the typed text, or does nothing while the box is open
    (void)EMBED_CALL(cli_quick.key, CliQuickCfg, .name = name, .now_ms = args->now_ms);
    return 1;
}

int gui_quick_text(const GuiQuickCfg *args)
{
    CliQuickView view;
    EMBED_CALL(cli_quick.view, CliQuickCfg, .view_out = &view);
    if (!view.open)
    {
        return 0;
    }
    EMBED_CALL(cli_quick.type, CliQuickCfg, .text = args->text, .length = args->length, .now_ms = args->now_ms);
    return 1;
}

int gui_quick_press(const GuiQuickCfg *args)
{
    return EMBED_CALL(cli_quick.choose, CliQuickCfg, .at = args->at, .choice_out = args->choice_out);
}

int gui_quick_wheel(const GuiQuickCfg *args)
{
    CliQuickView view;
    EMBED_CALL(cli_quick.view, CliQuickCfg, .view_out = &view);
    if (!view.open)
    {
        return 0;
    }
    EMBED_CALL(cli_quick.step, CliQuickCfg, .scroll_by = args->rows,
               .displayed = EMBED_CALL(quick_room, QuickCtx, .frame = args->frame));
    return 1;
}
