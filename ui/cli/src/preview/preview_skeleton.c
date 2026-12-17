// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton.c: the play of the sheet of a skeleton. The servers bake the sheet once for each text, and keep it
// in their store of sheets (sheets.h). The preview owns no cell of the sheet. It holds the head that it last read. It
// reads each animation, each frame and each row of a page from the store by the puts of that head.
//
// Each step loads the count of every put. A change of the count reads the head again, and a new sheet of the file sets
// the items out again. The play reads one frame and its bones at each time, and writes their items and the source of
// the frame in place. A move of the cursor writes the items of the bones again, and lights the bone of its line
#include "preview_skeleton_internal.h"

#include "../../../../includes/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

PreviewSkeleton g_preview_skeleton = {.playing = PREVIEW_SKELETON_NONE};

void cli_preview_skeleton_ended(const CliPreviewSkeletonCfg *args)
{
    (void)args;
    PreviewSkeleton *const state = &g_preview_skeleton;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state, .val = 0u, .bytes = sizeof(PreviewSkeleton));
    state->playing = PREVIEW_SKELETON_NONE;
}

// The animation `at` read from the store into `span_out`. 1, or 0 where the sheet of the head is in the store no more
static int skeleton_span_read(unsigned int at, CliSheetSpan *span_out)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    return EMBED_CALL(cli_servers_sheets.span, CliServersSheetsCfg, .path = state->path, .puts = state->head.puts,
                      .at = at, .span_out = span_out);
}

// The animation whose block holds the line `line`, from 0, else the setup pose. None where the sheet has no frame
static unsigned int skeleton_span_at(unsigned long long line)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    for (unsigned int at = 0u; at < state->head.spans; at += 1u)
    {
        CliSheetSpan span;
        // the lines of a skeleton count from 1
        if (skeleton_span_read(at, &span) && (line + 1ULL >= span.line) && (line + 1ULL <= span.end_line))
        {
            return at;
        }
    }
    return ((state->head.frames != 0u) && (state->head.setup != REDDO2D_NONE)) ? PREVIEW_SKELETON_SETUP
                                                                               : PREVIEW_SKELETON_NONE;
}

// The animation `at` set to play from its first frame, its record read once. The setup pose is one frame under the
// name of the skeleton
static void skeleton_played(unsigned int at)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    state->playing = at;
    state->frame = 0u;
    state->timed = 0;
    state->span = (CliSheetSpan){0};
    if (at == PREVIEW_SKELETON_SETUP)
    {
        state->span.first = state->head.setup;
        state->span.frames = 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state->span.name, .src = state->head.name,
                   .bytes = sizeof(state->span.name));
    }
    else if ((at != PREVIEW_SKELETON_NONE) && !skeleton_span_read(at, &state->span))
    {
        state->span = (CliSheetSpan){0};
    }
}

CliSheetFrame preview_skeleton_frame_read(unsigned int frame)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    CliSheetFrame read = {0};
    if ((frame >= state->span.frames) ||
        !EMBED_CALL(cli_servers_sheets.frame, CliServersSheetsCfg, .path = state->path, .puts = state->head.puts,
                    .at = state->span.first + frame, .frame_out = &read))
    {
        read = (CliSheetFrame){0};
    }
    return read;
}

void preview_skeleton_bones_read(unsigned int frame)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    const size_t bytes = (size_t)state->head.bones * sizeof(Reddo2dBakeBone);
    if ((frame >= state->span.frames) ||
        !EMBED_CALL(cli_servers_sheets.bones, CliServersSheetsCfg, .path = state->path, .puts = state->head.puts,
                    .at = state->span.first + frame, .bones_out = state->bones))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = state->bones, .val = 0u, .bytes = bytes);
    }
}

// The item of each bone on show written in place into `items`
static void skeleton_bones_put(const CliPreviewItems *items)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    for (unsigned int at = 0u; at < state->bones_shown; at += 1u)
    {
        const CliPreviewItem item = preview_skeleton_bone_placed(at);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = items->cell,
                                .offset = CLI_PREVIEW_ITEM_AT(state->bone_item + at),
                                .src = &item,
                                .bytes = sizeof(item)});
    }
}

// The head of the sheet of the file read again where the count of every put moved. 1 where the file has a new sheet
static int skeleton_head_looked(void)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    const unsigned long long count = cli_servers_sheets_count();
    if (count == state->count)
    {
        return 0;
    }
    state->count = count;
    const unsigned long long had = state->head.puts;
    if (!EMBED_CALL(cli_servers_sheets.head, CliServersSheetsCfg, .path = state->path, .head_out = &state->head))
    {
        state->head = (CliSheetHead){0};
    }
    return state->head.puts != had;
}

// The play set from the head: the animation at the cursor's line from its first frame, and the items set out again
static int skeleton_replayed(CliPreviewItems *items)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    skeleton_played(skeleton_span_at(state->line));
    return preview_skeleton_items_built(items);
}

int cli_preview_skeleton_layout(const CliPreviewSkeletonCfg *args)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    char path[CLI_PATH_MAX_LEN];
    if (args->root != NULL)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = args->path, .joined = path);
    }
    else
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = args->path, .cap = CLI_PATH_MAX_LEN);
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = path, .other = state->path, .cap = CLI_PATH_MAX_LEN))
    {
        cli_preview_skeleton_ended(args);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = state->path, .src = path, .cap = CLI_PATH_MAX_LEN);
        // the count of every put is never this, and so the next look reads the head
        state->count = ~0ULL;
    }
    state->width_px = args->width_px;
    state->line = args->line;
    state->line_seen = 1;
    (void)skeleton_head_looked();
    return skeleton_replayed(args->items);
}

// The play moved to the next frame of its animation, with its item, its source and its bones written in place
static void skeleton_frame_moved(const CliPreviewSkeletonCfg *args)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    state->frame = (state->frame + 1u < state->span.frames) ? state->frame + 1u : 0u;
    const CliSheetFrame frame = preview_skeleton_frame_read(state->frame);
    CliPreviewItem item;
    CliPreviewImage source;
    preview_skeleton_frame_placed(&frame, &item, &source);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->items->cell,
                                                                  .offset = CLI_PREVIEW_ITEM_AT(state->image_item),
                                                                  .src = &item,
                                                                  .bytes = sizeof(item)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->items->text_cell, .offset = state->image_text, .src = &source, .bytes = sizeof(source)});
    preview_skeleton_bones_read(state->frame);
    skeleton_bones_put(args->items);
    const unsigned long long duration = (frame.duration != 0u) ? frame.duration : 1ULL;
    state->next_ms = (state->next_ms + duration > args->now_ms) ? state->next_ms + duration : args->now_ms + duration;
}

int cli_preview_skeleton_step(const CliPreviewSkeletonCfg *args)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    int built = skeleton_head_looked();
    int played = built;
    int moved = 0;
    if (!state->line_seen || (args->line != state->line))
    {
        state->line = args->line;
        state->line_seen = 1;
        played = played || (skeleton_span_at(args->line) != state->playing);
        moved = 1;
    }
    if (args->width_px != state->width_px)
    {
        state->width_px = args->width_px;
        built = 1;
    }
    if (played)
    {
        skeleton_played(skeleton_span_at(state->line));
        built = 1;
    }
    if (built && !preview_skeleton_items_built(args->items))
    {
        return 0;
    }
    if (moved && !built && (state->bones_shown != 0u))
    {
        skeleton_bones_put(args->items);
        built = 1;
    }
    if (state->span.frames == 0u)
    {
        return built;
    }
    if (!state->timed)
    {
        const CliSheetFrame frame = preview_skeleton_frame_read(state->frame);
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

unsigned long long cli_preview_skeleton_press(const CliPreviewSkeletonCfg *args)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    // a press and a place in the items are a few thousand pixels, far inside a float
    const float x = (float)args->x;
    const float y = (float)args->y;
    float nearest = CLI_PREVIEW_SKELETON_GRIP * CLI_PREVIEW_SKELETON_GRIP;
    unsigned long long line = 0ULL;
    for (unsigned int at = 0u; at < state->bones_shown; at += 1u)
    {
        const CliPreviewItem item = preview_skeleton_bone_placed(at);
        // the place of the press along the bone, from 0 at its origin to 1 at its tip
        const float across = (float)item.width;
        const float down = (float)item.height;
        const float along = (across * across) + (down * down);
        const float reach = ((x - (float)item.x) * across) + ((y - (float)item.y) * down);
        const float share = arith_min_f32(arith_max_f32(reach / arith_max_f32(along, 1.0f), 0.0f), 1.0f);
        const float off_x = x - ((float)item.x + (share * across));
        const float off_y = y - ((float)item.y + (share * down));
        const float far = (off_x * off_x) + (off_y * off_y);
        const int nearer = far <= nearest;
        nearest = nearer ? far : nearest;
        line = nearer ? item.line : line;
    }
    return line;
}

int cli_preview_skeleton_picked(const CliPreviewSkeletonCfg *args)
{
    PreviewSkeleton *const state = &g_preview_skeleton;
    unsigned int found = PREVIEW_SKELETON_WORDS;
    for (unsigned int at = 0u; at < state->words_shown; at += 1u)
    {
        const CliPreviewItem item = preview_skeleton_word_placed(at);
        const int inside = (args->x >= item.x) && (args->x < item.x + item.width) && (args->y >= item.y) &&
                           (args->y < item.y + item.height);
        found = inside ? at : found;
    }
    if (found == PREVIEW_SKELETON_WORDS)
    {
        return 0;
    }
    state->tool = (found < PREVIEW_SKELETON_TOOLS) ? found : state->tool;
    state->axes = (found < PREVIEW_SKELETON_TOOLS) ? state->axes : found - PREVIEW_SKELETON_TOOLS;
    for (unsigned int at = 0u; at < state->words_shown; at += 1u)
    {
        const CliPreviewItem item = preview_skeleton_word_placed(at);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->items->cell,
                                .offset = CLI_PREVIEW_ITEM_AT(state->word_item + at),
                                .src = &item,
                                .bytes = sizeof(item)});
    }
    return 1;
}

int cli_preview_skeleton_row(const CliPreviewImageCfg *args)
{
    const PreviewSkeleton *const state = &g_preview_skeleton;
    return EMBED_CALL(cli_servers_sheets.row, CliServersSheetsCfg, .path = state->path, .puts = state->head.puts,
                      .page = args->page, .x = args->x, .y = args->y, .width = args->width, .row_out = args->out);
}
