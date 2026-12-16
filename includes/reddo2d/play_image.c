// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// play_image.c: the images of a play. A page of a skeleton that the play baked is the page of the bake. Each other
// image reads from its PNG file once, onto the persistent tier. The multiply by the alpha goes a pixel at a time. The
// red and the blue lanes go in one word and the green lane in another, each rounded as the compositor rounds
#include "play_internal.h"
#include "png_art.h"

// The `count` pixels at `pixels`, straight 0xAARRGGBB, each with its colors multiplied by its alpha. Each lane is
// x * a + 128, then (p + (p >> 8)) >> 8, which rounds x * a / 255 as the compositor does
static void image_multiplied(GuiColor *pixels, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const embed_u32 pixel = pixels[at];
        const embed_u32 alpha = pixel >> 24u;
        embed_u32 red_blue = ((pixel & 0x00ff00ffu) * alpha) + 0x00800080u;
        red_blue = ((red_blue + ((red_blue >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu;
        embed_u32 green = ((pixel & 0x0000ff00u) * alpha) + 0x00008000u;
        green = ((green + ((green >> 8u) & 0x0000ff00u)) >> 8u) & 0x0000ff00u;
        pixels[at] = (alpha << 24u) | red_blue | green;
    }
}

// The image `image` of the scene of `play` read from its file into a cell of the play. The answer is REDDO2D_READ, or
// a refusal put into the play
static unsigned int image_read(Reddo2dPlay *play, unsigned int image, const CellOwner *owner)
{
    const Reddo2dSceneImage *const named = &play->scene.images[image];
    char path[REDDO2D_MAP_PATH_BYTES];
    if (play_beside(path, play->game_path, named->path) != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, 0u, REDDO2D_TEXT_LONG);
    }
    char *bytes = NULL;
    unsigned int length = 0u;
    unsigned int answer = play_file_read(path, owner, &bytes, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    answer = EMBED_CALL(reddo2d_png_read, Reddo2dPngArtCfg, .bytes = (const unsigned char *)bytes, .size = length,
                        .raster_out = &play->images[image], .owner = owner, .persistent = 1u);
    g_platform_guard->buf_release(bytes, owner);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    play->taken[image] = 1u;
    const int multiplied =
        (named->kind == REDDO2D_SCENE_PAGE) && (play->atlases[named->file].pages[named->part].pma != 0u);
    if (!multiplied)
    {
        image_multiplied(play->images[image].pixels,
                         (unsigned long long)play->images[image].width * play->images[image].height);
    }
    return REDDO2D_READ;
}

unsigned int play_images_read(Reddo2dPlay *play, const CellOwner *owner)
{
    for (unsigned int image = 0u; image < play->scene.images_count; image += 1u)
    {
        const Reddo2dSceneImage *const named = &play->scene.images[image];
        const int baked = (named->kind == REDDO2D_SCENE_PAGE) && (play->baked[named->file] != 0u);
        play->images[image] = baked ? play->pages[named->file][named->part] : play->images[image];
        const unsigned int answer = baked ? REDDO2D_READ : image_read(play, image, owner);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_play_texts(const Reddo2dPlayCfg *args)
{
    Reddo2dPlay *const play = args->play;
    unsigned int line = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_scene.texts, Reddo2dSceneCfg, .scene = &play->scene, .game_read = &play->game,
                   .program = (play->font_read != 0u) ? &play->font : NULL, .size = play->game.font_size,
                   .scale = args->scale, .compositor = args->compositor, .owner = args->owner, .line_out = &line);
    return (answer == REDDO2D_READ) ? answer : play_refused(play, play->game_path, line, answer);
}

unsigned int reddo2d_play_shown(const Reddo2dPlayCfg *args)
{
    Reddo2dPlay *const play = args->play;
    for (unsigned int image = 0u; image < play->scene.images_count; image += 1u)
    {
        (void)EMBED_CALL(gui_compositor.image, GuiCompositorImageCfg, .compositor = args->compositor, .image = image,
                         .pixels = play->images[image].pixels, .width = play->images[image].width,
                         .height = play->images[image].height);
    }
    return reddo2d_play_texts(args);
}
