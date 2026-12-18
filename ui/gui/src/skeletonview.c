// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview.c: the skeleton editor drawn over the editor from the CLI's model. Each hook lays the view out once
// from the rectangle, the zoom and what the model shows. A place of the viewport goes to the model in the units of the
// pose, one unit to a pixel of the frame
#include "skeletonview.h"

#include "../../../includes/arith/arith.h"
#include "../../cli/src/editor/view.h"
#include "../../cli/src/skeleton/skeleton_editor.h"
#include "preview.h"

// the words of the toolbar, as the main toolbar of Spine names its tools and its axes
static const char *const s_words[GUI_SKELETONVIEW_WORDS] = {"Rotate", "Translate", "Scale", "Shear",
                                                            "Local",  "Parent",    "World"};

// The view laid out: the toolbar at the foot, each of its words, and the viewport over it. Then the box of the frame
// in the viewport and the pixels of one unit of the pose. The box is empty where nothing shows a frame. Last come the
// tree at the right, the height of its row, and the first row on show
typedef struct
{
    GuiRect bar;
    GuiRect words[GUI_SKELETONVIEW_WORDS];
    GuiRect viewport;
    GuiRect box;
    float units;
    GuiRect tree;
    int row;
    unsigned int first;
} SkeletonviewLaid;

typedef struct
{
    const GuiWorkCfg *work;
    int pixels;
    const CliSkeletonEditorShown *shown;
    CliSkeletonEditorShown *shown_out;
    SkeletonviewLaid *laid_out;
    const SkeletonviewLaid *laid;
    unsigned int at;
    GuiRect rect;
    int x;
    const char *text;
    unsigned long long length;
    GuiColor color;
    float place;
    int start;
    unsigned long long lit;
    const char *key;
    unsigned long long line;
} SkeletonviewCtx;

// `pixels` of the page at the frame's scale
EMBED_INLINE int skeletonview_scaled(const SkeletonviewCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->work->frame->scale);
}

// the text size of the toolbar at the frame's scale
EMBED_INLINE unsigned int skeletonview_size(const SkeletonviewCtx *args)
{
    // a text size is far inside an int and stays positive at any scale
    return (unsigned int)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work,
                                    .pixels = (int)GUI_SKELETONVIEW_TEXT_SIZE);
}

// the bytes of the word `at` of the toolbar
EMBED_INLINE unsigned long long skeletonview_word_length(const SkeletonviewCtx *args)
{
    return cellul.len(&(CatenaFinitaCfg){.src = s_words[args->at], .cap = 16ULL});
}

// The box of the frame in the viewport, at the largest whole zoom that fits and GUI_SKELETONVIEW_ZOOM at most. A frame
// larger than the viewport shrinks to fit it
EMBED_INLINE void skeletonview_boxed(const SkeletonviewCtx *args)
{
    SkeletonviewLaid *const laid = args->laid_out;
    const CliSheetHead *const head = args->shown->head;
    laid->box = (GuiRect){0, 0, 0, 0};
    laid->units = 1.0f;
    if ((head->puts == 0ULL) || (head->refusal_length != 0u) || (args->shown->frame->width == 0u) ||
        (head->width == 0u) || (head->height == 0u))
    {
        return;
    }
    const GuiRect room = laid->viewport;
    const int most =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = GUI_SKELETONVIEW_ZOOM);
    // a frame is inside a page, a few thousand pixels a side, and a zoom of it is far inside a float
    const float across = (float)room.width / (float)head->width;
    const float down = (float)room.height / (float)head->height;
    const float fits = arith_min_f32(across, down);
    const float whole = arith_floor_f32(fits);
    laid->units = (fits >= 1.0f) ? arith_min_f32(whole, (float)most) : fits;
    // the box of the frame is inside the viewport
    const int width = (int)((float)head->width * laid->units);
    const int height = (int)((float)head->height * laid->units);
    laid->box = (GuiRect){room.x + ((room.width - width) / 2), room.y + ((room.height - height) / 2), width, height};
}

// The view laid out from the rectangle of the work, the zoom and what the model shows
EMBED_INLINE void skeletonview_laid(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const GuiRect rect = work->rect;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GAP);
    const int tree = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_TREE);
    // the tree takes half of a narrow view at most
    const int side = (rect.width > (2 * tree)) ? tree : (rect.width / 2);
    const int left = rect.width - side;
    laid->tree = (GuiRect){rect.x + left, rect.y, side, rect.height};
    laid->row = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_ROW);
    laid->first = (work->work != NULL) ? work->work->scroll : work->work_read->scroll;
    laid->bar = (GuiRect){rect.x, rect.y + rect.height - bar, left, bar};
    laid->viewport = (GuiRect){rect.x, rect.y, left, rect.height - bar};
    const unsigned int size = EMBED_CALL(skeletonview_size, SkeletonviewCtx, .work = work);
    int x = laid->bar.x + pad;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_WORDS; at += 1u)
    {
        const float wide =
            (work->glyphs != NULL)
                ? EMBED_CALL(gui_glyphs_face_size.text_width, GuiGlyphsFaceSizeCfg, .glyphs = work->glyphs,
                             .face = GUI_FACE_HEAD, .size = size, .text = s_words[at],
                             .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .at = at))
                : 0.0f;
        // a word's width is a few dozen pixels, far inside an int
        const int width = (int)arith_ceil_f32(wide) + (2 * pad);
        laid->words[at] = (GuiRect){x, laid->bar.y + gap, width, bar - (2 * gap)};
        // the axes stand apart from the tools by a word's padding more
        x += width + gap + ((at + 1u == GUI_SKELETONVIEW_TOOLS) ? (2 * pad) : 0);
    }
    EMBED_CALL(skeletonview_boxed, SkeletonviewCtx, .work = work, .shown = args->shown, .laid_out = laid);
}

// what the model shows into `shown_out`, and the view laid out from it
EMBED_INLINE void skeletonview_read(const SkeletonviewCtx *args)
{
    EMBED_CALL(cli_skeleton_editor.view, CliSkeletonEditorCfg, .shown_out = args->shown_out);
    EMBED_CALL(skeletonview_laid, SkeletonviewCtx, .work = args->work, .shown = args->shown_out,
               .laid_out = args->laid_out);
}

// `rect` filled with `color`, no further than the view
EMBED_INLINE void skeletonview_fill(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = work->raster,
               .rect =
                   EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect),
               .color = args->color);
}

// `length` bytes of `text` drawn from `x` in the interface face, its baseline centered in `rect`
EMBED_INLINE void skeletonview_text(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const unsigned int size = EMBED_CALL(skeletonview_size, SkeletonviewCtx, .work = work);
    (void)EMBED_CALL(
        gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = work->raster, .glyphs = work->glyphs,
        .face = GUI_FACE_HEAD, .size = size, .x_f32 = (float)args->x,
        .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = work->glyphs, .face = GUI_FACE_HEAD,
                        .size = size, .top = args->rect.y, .pixel_height = args->rect.height),
        .text = args->text, .length = args->length, .color = args->color,
        .clip = EMBED_CALL(gui_raster_one.rect_intersect, GuiRasterOneCfg, .one = args->rect, .other = work->rect));
}

// The toolbar drawn: its ground and the line over it, then each word. The picked tool and axes stand on the hover's
// ground
EMBED_INLINE void skeletonview_bar_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->bar, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (GuiRect){laid->bar.x, laid->bar.y, laid->bar.width, 1}, .color = palette->line);
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_WORDS; at += 1u)
    {
        const int picked = (at == args->shown->tool) || (at == GUI_SKELETONVIEW_TOOLS + args->shown->axes);
        if (picked)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->words[at],
                       .color = palette->hover);
        }
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = laid->words[at],
                   .x = laid->words[at].x + pad, .text = s_words[at],
                   .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .at = at),
                   .color = picked ? palette->text : palette->text_2);
    }
}

// the place `place` of the pose in the pixels of the viewport, `start` the edge of the box
EMBED_INLINE int skeletonview_placed(const SkeletonviewCtx *args)
{
    // a place near the frame at its zoom is a few thousand pixels, far inside an int
    return args->start + (int)arith_round_f32(args->place * args->laid->units);
}

// The viewport drawn: its ground, then the frame of the setup pose in its box, then each bone over it. The bone whose
// statement holds the cursor of the text is lit. A refusal shows in place of the frame
EMBED_INLINE void skeletonview_viewport_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    const CliSheetHead *const head = shown->head;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->viewport, .color = palette->well);
    if (head->refusal_length != 0u)
    {
        const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
        const int line = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_BAR);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (GuiRect){laid->viewport.x, laid->viewport.y + pad, laid->viewport.width, line},
                   .x = laid->viewport.x + pad, .text = head->refusal, .length = head->refusal_length,
                   .color = palette->signal);
        return;
    }
    if (EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = laid->box))
    {
        return;
    }
    const CliSheetFrame *const frame = shown->frame;
    // the offsets and the sizes of a frame are a few thousand pixels, far inside a float
    const float top = (float)head->height - (float)frame->offset_y - (float)frame->height;
    const GuiRect place = {
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->offset_x,
                   .start = laid->box.x),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = top, .start = laid->box.y),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->width, .start = 0),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->height, .start = 0)};
    EMBED_CALL(gui_preview_image.draw, GuiPreviewImageCfg, .raster = work->raster, .place = place,
               .clip = laid->viewport,
               .source = (CliPreviewImage){frame->page, frame->x, frame->y, frame->width, frame->height},
               .row = cli_skeleton_editor_row);
    for (unsigned int at = 0u; at < head->bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &shown->bones[at];
        // the line of the cursor is the line of a statement, from 1, and 0 for none
        const int lit = (unsigned long long)head->bone_lines[at] == args->lit;
        EMBED_CALL(
            gui_raster_color_x_0.line, GuiRasterColorX0Cfg, .raster = work->raster,
            .x0 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->x0, .start = laid->box.x),
            .y0 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->y0, .start = laid->box.y),
            .x1 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->x1, .start = laid->box.x),
            .y1 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->y1, .start = laid->box.y),
            .color = lit ? palette->signal : palette->link, .clip = laid->viewport);
    }
}

// the row `at` of the tree, from the first row on show
EMBED_INLINE GuiRect skeletonview_row_rect(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a tree holds a few thousand rows at most, and the place of a row is far inside an int
    const int down = ((int)args->at - (int)laid->first) * laid->row;
    return (GuiRect){laid->tree.x, laid->tree.y + down, laid->tree.width, laid->row};
}

// The tree drawn: its ground and the line at its left, then each row on show, stepped in by its depth. A group stands
// in the second text color. The row whose statement holds the cursor of the text stands on the hover's ground
EMBED_INLINE void skeletonview_tree_draw(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const GuiPalette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->tree, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (GuiRect){laid->tree.x, laid->tree.y, 1, laid->tree.height}, .color = palette->line);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int indent =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_INDENT);
    const int bottom = laid->tree.y + laid->tree.height;
    GuiRect rect = EMBED_CALL(skeletonview_row_rect, SkeletonviewCtx, .laid = laid, .at = laid->first);
    for (unsigned int at = laid->first; (at < shown->rows) && (rect.y < bottom); at += 1u)
    {
        const CliSkeletonTreeRow *const row = &shown->tree[at];
        if ((row->line != 0u) && ((unsigned long long)row->line == args->lit))
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect, .color = palette->hover);
        }
        // a depth is CLI_SKELETON_EDITOR_TREE_DEEPEST at most
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect,
                   .x = rect.x + pad + ((int)row->depth * indent), .text = row->name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = row->name, .cap = REDDO2D_CHAIN_BYTES}),
                   .color = (row->kind == REDDO2D_TREE_GROUP) ? palette->text_2 : palette->text);
        rect.y += laid->row;
    }
}

static void skeletonview_draw(const GuiWorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    CliPosition cursor = {0ULL, 0ULL};
    const unsigned long long lit =
        EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = shown.key, .cursor = &cursor)
            ? (cursor.line + 1ULL)
            : 0ULL;
    EMBED_CALL(skeletonview_viewport_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
    EMBED_CALL(skeletonview_bar_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_tree_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
}

static int skeletonview_hit(const GuiWorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    // a press on the tree is on the row under it, or past the last row where none is
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid.tree, .x = args->x, .y = args->y))
    {
        // the place is inside the tree, and the row under it is not negative
        const unsigned int row = laid.first + (unsigned int)((args->y - laid.tree.y) / ((laid.row > 0) ? laid.row : 1));
        *args->index_out = GUI_SKELETONVIEW_ROWS + ((row < shown.rows) ? row : shown.rows);
        return 1;
    }
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_WORDS; at += 1u)
    {
        if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid.words[at], .x = args->x,
                       .y = args->y))
        {
            *args->index_out = GUI_SKELETONVIEW_WORD + at;
            return 1;
        }
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid.viewport, .x = args->x, .y = args->y))
    {
        *args->index_out = GUI_SKELETONVIEW_VIEWPORT;
        return 1;
    }
    return 0;
}

// The place x, y of the view in the units of the pose, and the reach of a press in those units
typedef struct
{
    float x;
    float y;
    float grip;
} SkeletonviewPlace;

EMBED_INLINE SkeletonviewPlace skeletonview_place(const SkeletonviewCtx *args)
{
    const GuiWorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const float units = (laid->units > 0.0f) ? laid->units : 1.0f;
    // a place in the view and a reach are a few thousand pixels, far inside a float
    return (SkeletonviewPlace){
        (float)(work->x - laid->box.x) / units, (float)(work->y - laid->box.y) / units,
        (float)EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GRIP) / units};
}

// the cursor of the text of the view `key` put on the line `line`, from 1
EMBED_INLINE void skeletonview_cursor_put(const SkeletonviewCtx *args)
{
    const CliViewInput placed = {.type = CLI_VIEW_POSITION, .row = args->line - 1ULL, .column = 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = args->key, .input = &placed,
                     .err_msg = &err_msg);
}

// A press on a word picks it. A press on a row of the tree puts the cursor of the text on its statement. A press on a
// bone does too, and begins its drag
static unsigned int skeletonview_press(const GuiWorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    if ((args->index >= GUI_SKELETONVIEW_WORD) && (args->index < GUI_SKELETONVIEW_WORD + GUI_SKELETONVIEW_WORDS))
    {
        const unsigned int word = args->index - GUI_SKELETONVIEW_WORD;
        const int tool = word < GUI_SKELETONVIEW_TOOLS;
        EMBED_CALL(cli_skeleton_editor.picked, CliSkeletonEditorCfg, .tool = tool ? word : shown.tool,
                   .axes = tool ? shown.axes : word - GUI_SKELETONVIEW_TOOLS);
        return GUI_WORK_TAKEN;
    }
    if (args->index >= GUI_SKELETONVIEW_ROWS)
    {
        const unsigned int row = args->index - GUI_SKELETONVIEW_ROWS;
        if ((row >= shown.rows) || (shown.tree[row].line == 0u))
        {
            return GUI_WORK_TAKEN;
        }
        EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key, .line = shown.tree[row].line);
        return GUI_WORK_CURSOR;
    }
    if ((args->index != GUI_SKELETONVIEW_VIEWPORT) ||
        EMBED_CALL(gui_raster_rect.rect_empty, GuiRasterRectCfg, .rect = laid.box))
    {
        return GUI_WORK_TAKEN;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args, .laid = &laid);
    const unsigned long long line =
        EMBED_CALL(cli_skeleton_editor.press, CliSkeletonEditorCfg, .x = place.x, .y = place.y, .grip = place.grip);
    if (line == 0ULL)
    {
        return GUI_WORK_TAKEN;
    }
    EMBED_CALL(skeletonview_cursor_put, SkeletonviewCtx, .key = shown.key, .line = line);
    (void)EMBED_CALL(cli_skeleton_editor.grabbed, CliSkeletonEditorCfg, .key = shown.key, .line = line - 1ULL,
                     .x = place.x, .y = place.y);
    return GUI_WORK_CURSOR;
}

// The wheel over the tree scrolls its rows, no further than its last row at its foot. The view takes the wheel
// elsewhere and does nothing
static unsigned int skeletonview_wheel(const GuiWorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    if (!EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = laid.tree, .x = args->x, .y = args->y))
    {
        return GUI_WORK_TAKEN;
    }
    // the rows on show are the tree's height over the height of a row, not negative
    const unsigned int seen = (unsigned int)(laid.tree.height / ((laid.row > 0) ? laid.row : 1));
    const unsigned int most = (shown.rows > seen) ? (shown.rows - seen) : 0u;
    // the scroll and the rows are far fewer than an int counts
    const long long asked = (long long)laid.first + (long long)args->rows;
    // the scroll lies between 0 and `most`, inside an unsigned int
    args->work->scroll = (asked < 0LL) ? 0u : ((asked > (long long)most) ? most : (unsigned int)asked);
    return GUI_WORK_TAKEN;
}

// a move of the pointer while a press holds a bone drags the bone, and its statement takes its new values
static unsigned int skeletonview_moved(const GuiWorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = args, .laid = &laid);
    return EMBED_CALL(cli_skeleton_editor.dragged, CliSkeletonEditorCfg, .key = shown.key, .x = place.x, .y = place.y,
                      .grip = place.grip)
               ? GUI_WORK_EDITED
               : GUI_WORK_TAKEN;
}

static void skeletonview_released(const GuiWorkCfg *args)
{
    (void)args;
    EMBED_CALL(cli_skeleton_editor.released, CliSkeletonEditorCfg, .key = NULL);
}

// The keys that edit a text do nothing, with the text under the view kept as it is. Escape stays over the view, and
// each other key passes on
static unsigned int skeletonview_key(const GuiWorkCfg *args)
{
    static const char *const s_edits[6] = {"Backspace", "Delete", "Enter", "Tab", "Shift+Tab", "Escape"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_edits[at], .cap = 16ULL}))
        {
            return GUI_WORK_TAKEN;
        }
    }
    return GUI_WORK_PASSED;
}

// the view takes typed text and does nothing, with the text under the view kept as it is
static unsigned int skeletonview_text_typed(const GuiWorkCfg *args)
{
    (void)args;
    return GUI_WORK_TAKEN;
}

const GuiWorkTable gui_skeletonview_table = {
    .name = "skeleton",
    .draw = skeletonview_draw,
    .hit = skeletonview_hit,
    .press = skeletonview_press,
    .wheel = skeletonview_wheel,
    .key = skeletonview_key,
    .text = skeletonview_text_typed,
    .moved = skeletonview_moved,
    .released = skeletonview_released,
};
