// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton_items.c: the items of the preview of a skeleton. The counts come first. A refusal is one run of
// text. A sheet is the name of the animation that plays and the tool row. Then it is its frame on a ground under its
// bones, and each page under its name.
//
// The call fills a cell of the temporary tier for the items and one for their text, at those counts. Then it writes
// each once into a movable cell, as preview_markdown.c writes its items
#include "preview_skeleton_internal.h"

#include "../../../../includes/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "preview_markdown.h"

// The items as the call fills them: the items and their count, and the text and its bytes
typedef struct
{
    CliPreviewItem *item;
    unsigned int items;
    char *text;
    unsigned int text_bytes;
} SkeletonLaid;

// the bytes of a terminated name, a chain at most
static unsigned int name_length(const char *name)
{
    // a chain is far shorter than an unsigned int counts
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
}

// a run of the `length` bytes at `text` at the top `y`, in the role `role`
static void laid_text(SkeletonLaid *laid, int y, const char *text, unsigned int length, unsigned int role)
{
    const int width = g_preview_skeleton.width_px - (2 * CLI_PREVIEW_PAD);
    laid->item[laid->items] = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_TEXT,
                                               .x = CLI_PREVIEW_PAD,
                                               .y = y,
                                               .width = (width > 0) ? width : 1,
                                               .height = CLI_PREVIEW_SKELETON_LINE,
                                               .text = laid->text_bytes,
                                               .length = length,
                                               .face = CLI_PREVIEW_FACE_SANS,
                                               .size = CLI_PREVIEW_SKELETON_TEXT,
                                               .role = role,
                                               .stroke = CLI_PREVIEW_ROLE_NONE};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = laid->text + laid->text_bytes, .src = text, .bytes = length);
    laid->items += 1u;
    laid->text_bytes += length;
}

// the ground of an image at x, y, `width` by `height`, with a hairline round it
static void laid_ground(SkeletonLaid *laid, int x, int y, int width, int height)
{
    laid->item[laid->items] = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_BOX,
                                               .x = x,
                                               .y = y,
                                               .width = width,
                                               .height = height,
                                               .role = CLI_PREVIEW_ROLE_CODE_GROUND,
                                               .stroke = CLI_PREVIEW_ROLE_LINE};
    laid->items += 1u;
}

// the image `item` with its source `source` after the text
static void laid_image(SkeletonLaid *laid, CliPreviewItem item, const CliPreviewImage *source)
{
    item.text = laid->text_bytes;
    laid->item[laid->items] = item;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = laid->text + laid->text_bytes, .src = source, .bytes = sizeof(*source));
    laid->items += 1u;
    laid->text_bytes += (unsigned int)sizeof(*source);
}

void preview_skeleton_frame_placed(const CliSheetFrame *frame, CliPreviewItem *item_out, CliPreviewImage *source_out)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    // a size of a frame and a place in it are a few thousand pixels, and their products are far inside a long long
    const long long across = state->box_width;
    const long long down = state->box_height;
    const long long width = (state->head.width != 0u) ? state->head.width : 1;
    const long long height = (state->head.height != 0u) ? state->head.height : 1;
    const long long top = height - (long long)frame->offset_y - (long long)frame->height;
    *item_out = (CliPreviewItem){.type = CLI_PREVIEW_ITEM_IMAGE,
                                 .x = state->box_x + (int)(((long long)frame->offset_x * across) / width),
                                 .y = state->box_y + (int)((top * down) / height),
                                 .width = (int)(((long long)frame->width * across) / width),
                                 .height = (int)(((long long)frame->height * down) / height),
                                 .text = state->image_text,
                                 .length = (unsigned int)sizeof(CliPreviewImage),
                                 .role = CLI_PREVIEW_ROLE_NONE,
                                 .stroke = CLI_PREVIEW_ROLE_NONE};
    *source_out = (CliPreviewImage){frame->page, frame->x, frame->y, frame->width, frame->height};
}

// the place `place` of the frame, `size` pixels in all, across `extent` unscaled pixels from `start`
static int bone_mapped(float place, unsigned int size, int start, int extent)
{
    // a size of a frame and a place near it are a few thousand pixels, far inside an int
    const float scale = (float)extent / (float)((size != 0u) ? size : 1u);
    return start + (int)arith_round_f32(place * scale);
}

CliPreviewItem preview_skeleton_bone_placed(unsigned int at)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    const Reddo2dBakeBone *const bone = &state->bones[at];
    const CliSheetHead *const head = &state->head;
    const int x0 = bone_mapped(bone->x0, head->width, state->box_x, state->box_width);
    const int y0 = bone_mapped(bone->y0, head->height, state->box_y, state->box_height);
    const int x1 = bone_mapped(bone->x1, head->width, state->box_x, state->box_width);
    const int y1 = bone_mapped(bone->y1, head->height, state->box_y, state->box_height);
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    const int lit = (state->line_seen != 0) && ((unsigned long long)head->bone_lines[at] == state->line + 1ULL);
    return (CliPreviewItem){.type = CLI_PREVIEW_ITEM_SEGMENT,
                            .x = x0,
                            .y = y0,
                            .width = x1 - x0,
                            .height = y1 - y0,
                            .role = lit ? CLI_PREVIEW_ROLE_HERE : CLI_PREVIEW_ROLE_LINK,
                            .stroke = CLI_PREVIEW_ROLE_NONE,
                            .line = head->bone_lines[at]};
}

// the words of the tool row, as the toolbar of Spine names its tools and its axes
static const char *const s_words[PREVIEW_SKELETON_WORDS] = {"Rotate", "Translate", "Scale", "Shear",
                                                            "Local",  "Parent",    "World"};

// the width of the word `at` in unscaled pixels, by the advances of the interface face, rounded up
static int word_width(unsigned int at)
{
    const char *const word = s_words[at];
    const unsigned int length = name_length(word);
    unsigned int thousandths = 0u;
    // each byte of a word adds its advance, and the words are ASCII letters
    for (unsigned int place = 0u; place < length; place += 1u)
    {
        thousandths += g_cli_preview_advance[(unsigned char)word[place] - 32u];
    }
    // a word of a few letters at a few pixels an em is far inside an int
    return (int)(((thousandths * CLI_PREVIEW_SKELETON_TEXT) + 999u) / 1000u);
}

CliPreviewItem preview_skeleton_word_placed(unsigned int at)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    int x = CLI_PREVIEW_PAD;
    unsigned int text = state->word_text;
    for (unsigned int before = 0u; before < at; before += 1u)
    {
        // the gap after the last tool is twice the gap between two words
        const int gap = (before + 1u == PREVIEW_SKELETON_TOOLS) ? 2 : 1;
        x += word_width(before) + (gap * (int)CLI_PREVIEW_SKELETON_TEXT);
        text += name_length(s_words[before]);
    }
    const int picked = (at == state->tool) || (at == PREVIEW_SKELETON_TOOLS + state->axes);
    return (CliPreviewItem){.type = CLI_PREVIEW_ITEM_TEXT,
                            .x = x,
                            .y = state->word_y,
                            .width = word_width(at),
                            .height = CLI_PREVIEW_SKELETON_LINE,
                            .text = text,
                            .length = name_length(s_words[at]),
                            .face = CLI_PREVIEW_FACE_SANS,
                            .size = CLI_PREVIEW_SKELETON_TEXT,
                            .role = picked ? CLI_PREVIEW_ROLE_HERE : CLI_PREVIEW_ROLE_LINK,
                            .stroke = CLI_PREVIEW_ROLE_NONE};
}

// the words of the tool row laid at the top `y`
static void laid_words(SkeletonLaid *laid, int y)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    state->word_item = laid->items;
    state->word_text = laid->text_bytes;
    state->word_y = y;
    state->words_shown = PREVIEW_SKELETON_WORDS;
    for (unsigned int at = 0u; at < PREVIEW_SKELETON_WORDS; at += 1u)
    {
        const CliPreviewItem item = preview_skeleton_word_placed(at);
        laid->item[laid->items] = item;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = laid->text + laid->text_bytes, .src = s_words[at],
                   .bytes = item.length);
        laid->items += 1u;
        laid->text_bytes += item.length;
    }
}

// The box of the frame at the top `y`: the size of the frame times a whole zoom that fills the width, at most
// CLI_PREVIEW_SKELETON_ZOOM. A frame wider than the width shrinks to it
static void frame_boxed(int y)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    const int room = (state->width_px - (2 * CLI_PREVIEW_PAD) > 0) ? state->width_px - (2 * CLI_PREVIEW_PAD) : 1;
    // a frame is inside a page, a few thousand pixels at most
    const int width = (int)state->head.width;
    const int height = (int)state->head.height;
    const int zoom = (width <= room) ? (room / width) : 1;
    const int whole = (zoom < CLI_PREVIEW_SKELETON_ZOOM) ? zoom : CLI_PREVIEW_SKELETON_ZOOM;
    state->box_x = CLI_PREVIEW_PAD;
    state->box_y = y;
    state->box_width = (width <= room) ? width * whole : room;
    state->box_height = (width <= room) ? height * whole : (int)(((long long)height * room) / width);
    state->box_height = (state->box_height > 0) ? state->box_height : 1;
}

// The items filled into `laid`: none before the first sheet, a refusal, or the name of the animation, its frame and
// the pages. The answer is the height that the items fill
static int skeleton_laid(SkeletonLaid *laid)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    int y = CLI_PREVIEW_PAD_TOP;
    state->bones_shown = 0u;
    state->words_shown = 0u;
    if (state->head.puts == 0ULL)
    {
        return y + CLI_PREVIEW_PAD_FOOT;
    }
    if (state->head.refusal_length != 0u)
    {
        laid_text(laid, y, state->head.refusal, state->head.refusal_length, CLI_PREVIEW_ROLE_SIGNAL);
        return y + CLI_PREVIEW_SKELETON_LINE + CLI_PREVIEW_PAD_FOOT;
    }
    const char *const title = (state->playing != PREVIEW_SKELETON_NONE) ? state->span.name : state->head.name;
    laid_text(laid, y, title, name_length(title), CLI_PREVIEW_ROLE_TEXT);
    y += CLI_PREVIEW_SKELETON_LINE;
    if ((state->span.frames != 0u) && (state->head.width != 0u) && (state->head.height != 0u))
    {
        laid_words(laid, y);
        y += CLI_PREVIEW_SKELETON_LINE;
        frame_boxed(y);
        laid_ground(laid, state->box_x, state->box_y, state->box_width, state->box_height);
        state->image_item = laid->items;
        state->image_text = laid->text_bytes;
        const CliSheetFrame frame = preview_skeleton_frame_read(state->frame);
        CliPreviewItem item;
        CliPreviewImage source;
        preview_skeleton_frame_placed(&frame, &item, &source);
        laid_image(laid, item, &source);
        preview_skeleton_bones_read(state->frame);
        state->bone_item = laid->items;
        state->bones_shown = state->head.bones;
        for (unsigned int at = 0u; at < state->bones_shown; at += 1u)
        {
            laid->item[laid->items] = preview_skeleton_bone_placed(at);
            laid->items += 1u;
        }
        y += state->box_height + CLI_PREVIEW_SKELETON_LINE;
    }
    const int room = (state->width_px - (2 * CLI_PREVIEW_PAD) > 0) ? state->width_px - (2 * CLI_PREVIEW_PAD) : 1;
    for (unsigned int page = 0u; page < state->head.pages; page += 1u)
    {
        const char *const name = state->head.page_names[page];
        laid_text(laid, y, name, name_length(name), CLI_PREVIEW_ROLE_QUIET);
        y += CLI_PREVIEW_SKELETON_LINE;
        // a page is at most a few thousand pixels a side, and its products fit a long long
        const int page_width = (int)state->head.page_width[page];
        const int width = (page_width < room) ? page_width : room;
        const int height =
            (int)(((long long)state->head.page_height[page] * width) / ((page_width > 0) ? page_width : 1));
        laid_ground(laid, CLI_PREVIEW_PAD, y, width, height);
        const CliPreviewImage source = {page, 0u, 0u, state->head.page_width[page], state->head.page_height[page]};
        laid_image(laid,
                   (CliPreviewItem){.type = CLI_PREVIEW_ITEM_IMAGE,
                                    .x = CLI_PREVIEW_PAD,
                                    .y = y,
                                    .width = width,
                                    .height = height,
                                    .length = (unsigned int)sizeof(CliPreviewImage),
                                    .role = CLI_PREVIEW_ROLE_NONE,
                                    .stroke = CLI_PREVIEW_ROLE_NONE},
                   &source);
        y += height + CLI_PREVIEW_SKELETON_LINE;
    }
    return y + CLI_PREVIEW_PAD_FOOT;
}

// The count of the items and the bytes of their text, which skeleton_laid fills
static SkeletonLaid skeleton_counted(void)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    if (state->head.puts == 0ULL)
    {
        return (SkeletonLaid){NULL, 0u, NULL, 0u};
    }
    if (state->head.refusal_length != 0u)
    {
        return (SkeletonLaid){NULL, 1u, NULL, state->head.refusal_length};
    }
    const char *const title = (state->playing != PREVIEW_SKELETON_NONE) ? state->span.name : state->head.name;
    const int framed = (state->span.frames != 0u) && (state->head.width != 0u) && (state->head.height != 0u);
    unsigned int words = 0u;
    for (unsigned int at = 0u; framed && (at < PREVIEW_SKELETON_WORDS); at += 1u)
    {
        words += name_length(s_words[at]);
    }
    SkeletonLaid counted = {NULL, framed ? 3u + PREVIEW_SKELETON_WORDS + state->head.bones : 1u, NULL,
                            name_length(title) + words + (framed ? (unsigned int)sizeof(CliPreviewImage) : 0u)};
    for (unsigned int page = 0u; page < state->head.pages; page += 1u)
    {
        counted.items += 3u;
        counted.text_bytes += name_length(state->head.page_names[page]) + (unsigned int)sizeof(CliPreviewImage);
    }
    return counted;
}

// the cells of `items` given back, with no items left
static void items_released(CliPreviewItems *items)
{
    if (items->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->cell, g_cli_preview_owner);
    }
    if (items->text_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->text_cell, g_cli_preview_owner);
    }
    *items = (CliPreviewItems){0};
}

int preview_skeleton_items_built(CliPreviewItems *items)
{
    const SkeletonLaid counted = skeleton_counted();
    if (counted.items == 0u)
    {
        items_released(items);
        return 1;
    }
    const size_t item_bytes = (size_t)CLI_PREVIEW_ITEM_AT(counted.items);
    unsigned char *const filling =
        g_platform_guard->temporary_buf_alloc(item_bytes + counted.text_bytes + 8u, g_cli_preview_owner);
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(item_bytes, g_cli_preview_owner);
    const CarcerMovableEntry *const text_cell =
        g_platform_guard->movable_buf_alloc(counted.text_bytes, g_cli_preview_owner);
    if ((filling == NULL) || (cell == NULL) || (text_cell == NULL))
    {
        if (cell != NULL)
        {
            (void)g_platform_guard->movable_buf_release(cell, g_cli_preview_owner);
        }
        if (text_cell != NULL)
        {
            (void)g_platform_guard->movable_buf_release(text_cell, g_cli_preview_owner);
        }
        g_platform_guard->buf_release(filling, g_cli_preview_owner);
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = filling, .val = 0u, .bytes = item_bytes);
    SkeletonLaid laid = {(CliPreviewItem *)(void *)filling, 0u, (char *)(filling + item_bytes), 0u};
    const int height = skeleton_laid(&laid);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = laid.item, .bytes = item_bytes});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = text_cell, .offset = 0u, .src = laid.text, .bytes = laid.text_bytes});
    g_platform_guard->buf_release(filling, g_cli_preview_owner);
    items_released(items);
    *items = (CliPreviewItems){.cell = cell,
                               .items = laid.items,
                               .block_at = item_bytes,
                               .text_cell = text_cell,
                               .text_bytes = laid.text_bytes,
                               .height = height};
    return 1;
}
