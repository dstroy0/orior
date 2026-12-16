// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton.c: the sheet of the preview of a skeleton, and its play. A change of the text makes the sheet once.
// The pages go into movable cells as the bake gives them, and the frames and the animations go into one movable cell
// each. Those cells last until the next change. The play then reads one frame at each time, and writes its item and
// its source in place. A text that grows outlasts the call that began it, and so each cell is on the movable tier
#include "preview_skeleton_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

PreviewSkeleton g_preview_skeleton = {.playing = PREVIEW_SKELETON_NONE};

// The sheet of the last make. The make is on the thread of the window alone, and the sheet is too large for its stack
static Reddo2dSheet s_sheet;

// the movable cell `cell` given back, none where it is NULL
static void skeleton_cell_released(const CarcerMovableEntry *cell)
{
    if (cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_preview_owner);
    }
}

// the pages, the frames and the animations given back, with none left
static void skeleton_cells_released(void)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    for (unsigned int page = 0u; page < state->pages_count; page += 1u)
    {
        skeleton_cell_released(state->pages[page]);
        state->pages[page] = NULL;
    }
    skeleton_cell_released(state->frames_cell);
    skeleton_cell_released(state->spans_cell);
    state->pages_count = 0u;
    state->frames_cell = NULL;
    state->spans_cell = NULL;
    state->spans = 0u;
}

void cli_preview_skeleton_ended(const CliPreviewSkeletonCfg *args)
{
    (void)args;
    PreviewSkeleton *const state = &g_preview_skeleton;
    skeleton_cells_released();
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state, .val = 0u, .bytes = sizeof(PreviewSkeleton));
    state->playing = PREVIEW_SKELETON_NONE;
}

// A page of the bake copied into a movable cell of its own. A page that finds no cell marks the sheet as lost
static void skeleton_page_put(void *context, unsigned int page, const GuiRaster *raster)
{
    (void)context;
    PreviewSkeleton *const state = &g_preview_skeleton;
    const size_t bytes = (size_t)raster->width * raster->height * sizeof(GuiColor);
    const CarcerMovableEntry *const cell =
        (page < REDDO2D_PAGES) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_preview_owner) : NULL;
    if (cell == NULL)
    {
        state->pages_lost = 1;
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = raster->pixels, .bytes = bytes});
    state->pages[page] = cell;
    state->page_width[page] = raster->width;
    state->page_height[page] = raster->height;
    state->pages_count = (page + 1u > state->pages_count) ? page + 1u : state->pages_count;
}

// The frames of the atlas of the sheet, and its animations. Each table fills a cell of the temporary tier, and goes
// once into its movable cell. 1, or 0 where the call finds no cell
static int skeleton_sheet_kept(void)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    const Reddo2dAtlas *const atlas = &s_sheet.atlas;
    const Reddo2dSkeleton *const skeleton = &s_sheet.skeleton;
    const size_t frames_bytes = (size_t)atlas->regions_count * sizeof(PreviewSkeletonFrame);
    const size_t spans_bytes = (size_t)skeleton->count.animations * sizeof(PreviewSkeletonSpan);
    unsigned char *const laid =
        g_platform_guard->temporary_buf_alloc(frames_bytes + spans_bytes + 8u, g_cli_preview_owner);
    state->frames_cell =
        (frames_bytes != 0u) ? g_platform_guard->movable_buf_alloc(frames_bytes, g_cli_preview_owner) : NULL;
    state->spans_cell =
        (spans_bytes != 0u) ? g_platform_guard->movable_buf_alloc(spans_bytes, g_cli_preview_owner) : NULL;
    if ((laid == NULL) || ((frames_bytes != 0u) && (state->frames_cell == NULL)) ||
        ((spans_bytes != 0u) && (state->spans_cell == NULL)))
    {
        g_platform_guard->buf_release(laid, g_cli_preview_owner);
        return 0;
    }
    PreviewSkeletonFrame *const frames = (PreviewSkeletonFrame *)(void *)laid;
    for (unsigned int at = 0u; at < atlas->regions_count; at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &atlas->regions[at];
        frames[at] = (PreviewSkeletonFrame){region->page,   region->x,        region->y,        region->width,
                                            region->height, region->offset_x, region->offset_y, region->duration};
    }
    PreviewSkeletonSpan *const spans = (PreviewSkeletonSpan *)(void *)(laid + frames_bytes);
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        char name[2u * REDDO2D_CHAIN_BYTES];
        VerbaLinea named = {name, sizeof(name), 0ULL};
        mmgr_line_put(&named, skeleton->name);
        mmgr_line_ch(&named, '.');
        mmgr_line_put(&named, animation->name);
        (void)mmgr_line_finish(&named);
        unsigned int count = 0u;
        const unsigned int first =
            EMBED_CALL(reddo2d_atlas.frames, Reddo2dAtlasCfg, .atlas_read = atlas, .name = name, .count_out = &count);
        spans[at] = (PreviewSkeletonSpan){.line = animation->line,
                                          .end_line = animation->end_line,
                                          .first = first,
                                          .frames = (first != REDDO2D_NONE) ? count : 0u};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = spans[at].name, .src = animation->name,
                   .bytes = sizeof(spans[at].name));
    }
    if (frames_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = state->frames_cell, .offset = 0u, .src = frames, .bytes = frames_bytes});
    }
    if (spans_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = state->spans_cell, .offset = 0u, .src = spans, .bytes = spans_bytes});
    }
    g_platform_guard->buf_release(laid, g_cli_preview_owner);
    state->spans = skeleton->count.animations;
    for (unsigned int page = 0u; page < atlas->pages_count; page += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state->page_names[page], .src = atlas->pages[page].name,
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    return 1;
}

// The text of the refusal `answer` at `line` of the step `step`, as the sheet puts it
static void skeleton_refusal_put(const CliPreviewSkeletonCfg *args, unsigned int answer, unsigned int line,
                                 unsigned int step)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    VerbaLinea text = {state->refusal, sizeof(state->refusal), 0ULL};
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &s_sheet, .path = args->path, .answer = answer,
               .line = line, .step = step, .text_out = &text);
    // a refusal is far shorter than an unsigned int counts
    state->refusal_length = mmgr_line_ok(&text) ? (unsigned int)text.at : 0u;
}

// The animation whose block holds the line `line`, from 0, else the first. None where the sheet has no animation
static unsigned int skeleton_span_at(unsigned long long line)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    for (unsigned int at = 0u; at < state->spans; at += 1u)
    {
        PreviewSkeletonSpan span;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = state->spans_cell, .offset = at * sizeof(span), .dst = &span, .bytes = sizeof(span)});
        // the lines of a skeleton count from 1
        if ((line + 1ULL >= span.line) && (line + 1ULL <= span.end_line))
        {
            return at;
        }
    }
    return (state->spans != 0u) ? 0u : PREVIEW_SKELETON_NONE;
}

// The animation `at` set to play from its first frame, its record read once
static void skeleton_played(unsigned int at)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    state->playing = at;
    state->frame = 0u;
    state->timed = 0;
    state->span = (PreviewSkeletonSpan){0};
    if (at != PREVIEW_SKELETON_NONE)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = state->spans_cell,
                                                                     .offset = at * sizeof(PreviewSkeletonSpan),
                                                                     .dst = &state->span,
                                                                     .bytes = sizeof(PreviewSkeletonSpan)});
    }
}

PreviewSkeletonFrame preview_skeleton_frame_read(unsigned int frame)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    PreviewSkeletonFrame read = {0};
    if (frame < state->span.frames)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = state->frames_cell,
                                .offset = (size_t)(state->span.first + frame) * sizeof(PreviewSkeletonFrame),
                                .dst = &read,
                                .bytes = sizeof(read)});
    }
    return read;
}

// the folder of the skeleton as a whole path into `folder`, CLI_PATH_MAX_LEN bytes, `.` where the path has none
static void skeleton_folder_found(const CliPreviewSkeletonCfg *args, char *folder)
{
    char whole[CLI_PATH_MAX_LEN];
    whole[0] = '\0';
    if (args->root != NULL)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->path, .joined = whole);
    }
    else
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = whole, .src = args->path, .cap = CLI_PATH_MAX_LEN);
    }
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = whole, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
}

int cli_preview_skeleton_layout(const CliPreviewSkeletonCfg *args)
{
    cli_preview_skeleton_ended(args);
    PreviewSkeleton *const state = &g_preview_skeleton;
    state->width_px = args->width_px;
    char folder[CLI_PATH_MAX_LEN];
    skeleton_folder_found(args, folder);
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    // a text past 64 MiB is past the bound of a skeleton, and the read refuses it
    unsigned int answer = (args->length < (1ULL << 26u)) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
    if (answer == REDDO2D_READ)
    {
        // the length is under 64 MiB, as checked, and fits an unsigned int
        answer = EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = args->text,
                            .length = (unsigned int)args->length, .folder = folder, .page_side = REDDO2D_BAKE_SIDE,
                            .budget = CLI_PREVIEW_SKELETON_BUDGET, .page_put = skeleton_page_put, .sheet = &s_sheet,
                            .owner = g_cli_preview_owner, .line_out = &line, .step_out = &step);
    }
    if (answer == REDDO2D_READ)
    {
        answer = (!state->pages_lost && skeleton_sheet_kept()) ? REDDO2D_READ : REDDO2D_NO_CELL;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = state->name, .src = s_sheet.skeleton.name,
                   .cap = REDDO2D_CHAIN_BYTES);
        // the size of a frame is inside a page, as the bake checks
        state->width = (unsigned int)s_sheet.skeleton.width;
        state->height = (unsigned int)s_sheet.skeleton.height;
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_cli_preview_owner);
    }
    if (answer != REDDO2D_READ)
    {
        skeleton_cells_released();
        skeleton_refusal_put(args, answer, line, step);
    }
    state->line = args->line;
    state->line_seen = 1;
    skeleton_played(skeleton_span_at(args->line));
    return preview_skeleton_items_built(args->items);
}

// The play moved to the next frame of its animation, with its item and its source written in place
static void skeleton_frame_moved(const CliPreviewSkeletonCfg *args)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    state->frame = (state->frame + 1u < state->span.frames) ? state->frame + 1u : 0u;
    const PreviewSkeletonFrame frame = preview_skeleton_frame_read(state->frame);
    CliPreviewItem item;
    CliPreviewImage source;
    preview_skeleton_frame_placed(&frame, &item, &source);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->items->cell,
                                                                  .offset = CLI_PREVIEW_ITEM_AT(state->image_item),
                                                                  .src = &item,
                                                                  .bytes = sizeof(item)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->items->text_cell, .offset = state->image_text, .src = &source, .bytes = sizeof(source)});
    const unsigned long long duration = (frame.duration != 0u) ? frame.duration : 1ULL;
    state->next_ms = (state->next_ms + duration > args->now_ms) ? state->next_ms + duration : args->now_ms + duration;
}

int cli_preview_skeleton_step(const CliPreviewSkeletonCfg *args)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    int built = 0;
    if (!state->line_seen || (args->line != state->line))
    {
        state->line = args->line;
        state->line_seen = 1;
        const unsigned int at = skeleton_span_at(args->line);
        if (at != state->playing)
        {
            skeleton_played(at);
            built = 1;
        }
    }
    if (args->width_px != state->width_px)
    {
        state->width_px = args->width_px;
        built = 1;
    }
    if (built && !preview_skeleton_items_built(args->items))
    {
        return 0;
    }
    if (state->span.frames == 0u)
    {
        return built;
    }
    if (!state->timed)
    {
        const PreviewSkeletonFrame frame = preview_skeleton_frame_read(state->frame);
        state->next_ms = args->now_ms + ((frame.duration != 0u) ? frame.duration : 1ULL);
        state->timed = 1;
        return built;
    }
    if (args->now_ms < state->next_ms)
    {
        return built;
    }
    if (!built)
    {
        skeleton_frame_moved(args);
    }
    return 1;
}

unsigned long long cli_preview_skeleton_deadline_ms(const CliPreviewSkeletonCfg *args)
{
    (void)args;
    const PreviewSkeleton *const state = &g_preview_skeleton;
    return ((state->span.frames > 1u) && state->timed) ? state->next_ms : 0ULL;
}

int cli_preview_image_row(const CliPreviewImageCfg *args)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    const unsigned int page = args->page;
    if ((page >= state->pages_count) || (state->pages[page] == NULL) || (args->y >= state->page_height[page]) ||
        (args->x > state->page_width[page]) || (args->width > state->page_width[page] - args->x))
    {
        return 0;
    }
    return g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
               .cell = state->pages[page],
               .offset = (((size_t)args->y * state->page_width[page]) + args->x) * sizeof(embed_u32),
               .dst = args->out,
               .bytes = (size_t)args->width * sizeof(embed_u32)})
               ? 1
               : 0;
}
