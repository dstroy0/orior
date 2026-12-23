// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play_scale.c: the drawn set of a play at the scale of the window. The world keeps the boxes of its sprites at the
// scale 1. Thus the drawn set changes only what a window shows.
//
// A skeleton bakes again at the scale. Its regions come in the order of its regions at the scale 1, as one bake makes
// both. Each page of the bake takes the handle of the page of that number at the scale 1. A page past those takes a
// new handle past the images of the scene, with the filter of the first page. The frames of an atlas that the play read
// are its frames times the scale. A frame on a page that keeps its own size keeps its rectangle there, and its left and
// its top alone take the scale
#include "memoria_operor/memoria_operor.h"
#include "play_internal.h"

// The cells of the drawn images of `play` given back to `owner`, and the drawn images cleared
static void scale_released(Reddo2dPlay *play, const CellOwner *owner)
{
    for (unsigned int image = 0u; image < REDDO2D_SCENE_IMAGES; image += 1u)
    {
        g_platform_guard->buf_release((play->drawn_taken[image] != 0u) ? play->drawn[image].pixels : NULL, owner);
        play->drawn_taken[image] = 0u;
        play->drawn[image] = (Raster){0};
    }
    play->drawn_count = 0u;
}

// The frames of the atlas `file` of `play` from the frame `first` on, times the whole scale `scale`
static void scale_frames_multiplied(Reddo2dPlay *play, unsigned int file, unsigned int first, unsigned int scale)
{
    // the scale of a window is a small whole number
    const embed_i32 times = (embed_i32)scale;
    for (unsigned int at = 0u; at < play->atlases[file].regions_count; at += 1u)
    {
        Reddo2dSceneFrame *const frame = &play->scene.drawn_frames[first + at];
        // the step of an image is 1 or the scale. Thus the divide is exact
        const unsigned int texels = scale / play->scene.image_step[frame->image];
        frame->source_x *= texels;
        frame->source_y *= texels;
        frame->width *= texels;
        frame->height *= texels;
        frame->left *= times;
        frame->top *= times;
    }
}

// The handle into `handle_out` of the page `page` of the bake of the atlas `file` at a larger scale. The answer is
// REDDO2D_READ, or REDDO2D_TABLE_FULL where no handle is free
static unsigned int scale_page_handle(Reddo2dPlay *play, unsigned int file, unsigned int page, unsigned int *handle_out)
{
    if (page < play->atlases[file].pages_count)
    {
        *handle_out = play->scene.page_image[file][page];
        return REDDO2D_READ;
    }
    if (play->drawn_count == REDDO2D_SCENE_IMAGES)
    {
        return REDDO2D_TABLE_FULL;
    }
    // a bake gives each of its pages one filter
    play->scene.image_filter[play->drawn_count] = play->scene.image_filter[play->scene.page_image[file][0]];
    *handle_out = play->drawn_count;
    play->drawn_count += 1u;
    return REDDO2D_READ;
}

// The regions of the bake in the sheet of `play` made into the frames of the atlas `file` from the frame `first` on.
// Each page of the bake in `pages` goes to its handle. The answer is REDDO2D_READ, REDDO2D_TABLE_FULL, or
// REDDO2D_RANGE where the regions do not match those at the scale 1
static unsigned int scale_bake_framed(Reddo2dPlay *play, unsigned int file, unsigned int first, Raster *pages)
{
    const Reddo2dAtlas *const scaled = &play->sheet.atlas;
    const Reddo2dAtlas *const read = &play->atlases[file];
    unsigned int handles[REDDO2D_PAGES];
    unsigned int answer = (scaled->regions_count == read->regions_count) ? REDDO2D_READ : REDDO2D_RANGE;
    for (unsigned int page = 0u; (answer == REDDO2D_READ) && (page < scaled->pages_count); page += 1u)
    {
        answer = scale_page_handle(play, file, page, &handles[page]);
        if (answer == REDDO2D_READ)
        {
            // the drawn image takes the cell of the page, and the page lets it go
            play->drawn[handles[page]] = pages[page];
            play->drawn_taken[handles[page]] = 1u;
            pages[page].pixels = NULL;
        }
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < read->regions_count); at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &scaled->regions[at];
        const int same = (region->index == read->regions[at].index) &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = region->name, .other = read->regions[at].name,
                                     .bytes = REDDO2D_CHAIN_BYTES) == 0);
        answer = (same && (region->page < scaled->pages_count)) ? REDDO2D_READ : REDDO2D_RANGE;
        if (answer == REDDO2D_READ)
        {
            EMBED_CALL(reddo2d_scene_framed, Reddo2dSceneCfg, .region = region, .image = handles[region->page],
                       .frame_out = &play->scene.drawn_frames[first + at]);
        }
    }
    return answer;
}

// The skeleton of the atlas `file` of `play` baked again at the whole scale `scale`, its frames from the frame `first`
// on. The answer is REDDO2D_READ, or a refusal put into the play
static unsigned int scale_skeleton_baked(Reddo2dPlay *play, unsigned int file, unsigned int first, unsigned int scale,
                                         const CellOwner *owner)
{
    char path[REDDO2D_MAP_PATH_BYTES];
    if (play_beside(path, play->game_path, play->game.atlases[file].path) != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, play->game.atlases[file].line, REDDO2D_TEXT_LONG);
    }
    Raster pages[REDDO2D_PAGES] = {{0}};
    Raster companions[PLAY_COMPANIONS] = {{0}};
    unsigned int answer = play_sheet_baked(play, file, path, scale, 0u, pages, companions, owner);
    if (answer == REDDO2D_READ)
    {
        answer = scale_bake_framed(play, file, first, pages);
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &play->sheet, .owner = owner);
        answer = (answer == REDDO2D_READ) ? answer : play_refused(play, path, 0u, answer);
    }
    for (unsigned int page = 0u; page < REDDO2D_PAGES; page += 1u)
    {
        g_platform_guard->buf_release(pages[page].pixels, owner);
    }
    for (unsigned int at = 0u; at < PLAY_COMPANIONS; at += 1u)
    {
        g_platform_guard->buf_release(companions[at].pixels, owner);
    }
    return answer;
}

unsigned int reddo2d_play_scaled(const Reddo2dPlayCfg *args)
{
    Reddo2dPlay *const play = args->play;
    const unsigned int scale = (args->scale == 0u) ? 1u : args->scale;
    scale_released(play, args->owner);
    Reddo2dScene *const scene = &play->scene;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scene->drawn_frames, .src = scene->frames,
               .bytes = (size_t)scene->frames_count * sizeof(Reddo2dSceneFrame));
    scene->drawn_scale = 1u;
    unsigned int answer = play_images_drawn(play, scale, args->owner);
    unsigned int first = 0u;
    for (unsigned int file = 0u; (scale > 1u) && (answer == REDDO2D_READ) && (file < play->game.count.atlases);
         file += 1u)
    {
        if ((play->baked[file] != 0u) && (play->lives[file].frames == 0u))
        {
            answer = scale_skeleton_baked(play, file, first, scale, args->owner);
        }
        else
        {
            scale_frames_multiplied(play, file, first, scale);
        }
        first += play->atlases[file].regions_count;
    }
    if (answer != REDDO2D_READ)
    {
        scale_released(play, args->owner);
        return answer;
    }
    scene->drawn_scale = scale;
    return REDDO2D_READ;
}
