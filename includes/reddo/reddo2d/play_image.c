// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play_image.c: the images of a play. A page of a skeleton that the play baked is the page of the bake. Its normal map
// and its mask are those of the bake too. Each PNG image reads from its file once, onto the persistent tier. The
// multiply of a PNG by the alpha goes a pixel at a time. The red and the blue lanes go in one word and the green lane
// in another, each rounded as the compositor rounds.
//
// The drawn images are at the scale of the window. An SVG paints once at that scale. A PNG at a larger scale takes
// each pixel as a square of that side, through the scale of the raster. A PNG page with the linear filter keeps its own
// size, and the draw blends its pixels at the scale of the window.
//
// The outline of a sprite caster comes from its page at the scale 1. Thus an SVG page of a sprite caster also paints
// once at the scale 1, as the play reads its images. At the scale 1 that paint is also the drawn page
#include "../../formats/png/png.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "play_internal.h"
#include "png_art.h"
#include "svg_file.h"

// The `count` pixels at `pixels`, straight 0xAARRGGBB, each with its colors multiplied by its alpha. Each lane is
// x * a + 128, then (p + (p >> 8)) >> 8, which rounds x * a / 255 as the compositor does
static void image_multiplied(Color *pixels, unsigned long long count)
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

// The whole pixels that cover `length` pixels of a document, 0 for a length past the side of a PNG
static unsigned int image_side(float length)
{
    if (!(length > 0.0f) || (length > (float)PNG_SIDE_MAX))
    {
        return 0u;
    }
    // the length lies inside the side of a PNG, far inside an unsigned int
    const unsigned int whole = (unsigned int)length;
    return whole + (((float)whole < length) ? 1u : 0u);
}

// The cell of the image `image` of `play` taken at `width` by `height`, clear. With `read` the cell is the read image
// of the play, else its drawn image. The answer is REDDO2D_READ, REDDO2D_RANGE for an image of no pixels or past
// PLAY_DRAWN_PIXELS, or REDDO2D_NO_CELL
static unsigned int image_taken(Reddo2dPlay *play, unsigned int image, int read, unsigned long long width,
                                unsigned long long height, const CellOwner *owner)
{
    const unsigned long long pixels = width * height;
    if ((pixels == 0ULL) || (pixels > PLAY_DRAWN_PIXELS))
    {
        return REDDO2D_RANGE;
    }
    // The image lasts as long as the play, past this call: the persistent tier
    Color *const cell =
        (Color *)g_platform_guard->persistent_buf_alloc((embed_word)pixels * EMBED_SIZEOF(Color), owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = (embed_word)pixels * EMBED_SIZEOF(Color));
    // each side is inside PLAY_DRAWN_PIXELS, far inside an unsigned int
    const Raster taken = {(unsigned int)width, (unsigned int)height, cell, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    play->images[image] = read ? taken : play->images[image];
    play->taken[image] = read ? 1u : play->taken[image];
    play->drawn[image] = read ? play->drawn[image] : taken;
    play->drawn_taken[image] = read ? play->drawn_taken[image] : 1u;
    return REDDO2D_READ;
}

// The SVG of `length` bytes at `bytes` painted once at the whole scale `scale` into the image `image` of `play`, in a
// cell of the persistent tier. With `read` the paint goes into the read image, else into the drawn image. The pixels
// leave the paint multiplied by their alpha. The answer is REDDO2D_READ, or a refusal at `path` put into the play
static unsigned int image_painted(Reddo2dPlay *play, unsigned int image, int read, const char *path, const char *bytes,
                                  unsigned int length, unsigned int scale, const CellOwner *owner)
{
    Reddo2dSvgFile file;
    unsigned int line = 0u;
    unsigned int answer = EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = bytes, .length = length,
                                     .file = &file, .owner = owner, .persistent = 0u, .line_out = &line);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, line, answer);
    }
    // the scale of a window is a small whole number
    const float times = (float)scale;
    answer = image_taken(play, image, read, image_side(file.document.width * times),
                         image_side(file.document.height * times), owner);
    if (answer == REDDO2D_READ)
    {
        unsigned int shape = 0u;
        answer =
            EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &file.document,
                       .raster = read ? &play->images[image] : &play->drawn[image],
                       .transform = {.scale_x = times, .scale_y = times}, .first_shape = 0u,
                       .shapes = file.document.shapes_drawn, .owner = owner, .shape_out = &shape, .premultiplied = 1u);
        line = (answer == REDDO2D_READ) ? 0u
                                        : EMBED_CALL(reddo2d_xml.line, Reddo2dXmlCfg, .xml_read = &file.xml,
                                                     .at = file.xml.nodes[file.document.shapes[shape].node].at);
    }
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &file, .owner = owner);
    return (answer == REDDO2D_READ) ? answer : play_refused(play, path, line, answer);
}

// whether `path` names an SVG file: a name before `.svg`
static int image_is_svg(const char *path)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = REDDO2D_MAP_PATH_BYTES});
    return (length > 4u) &&
           cellul.eq(&(CatenaFinitaCfg){.src = path + length - 4u, .other = ".svg", .cap = REDDO2D_MAP_PATH_BYTES});
}

// The path into `path` of the file of the image `image` of the scene of `play`. The answer is REDDO2D_READ, or a
// refusal put into the play
static unsigned int image_path(Reddo2dPlay *play, unsigned int image, char *path)
{
    return (play_beside(path, play->game_path, play->scene.images[image].path) == REDDO2D_READ)
               ? REDDO2D_READ
               : play_refused(play, play->game_path, 0u, REDDO2D_TEXT_LONG);
}

// The SVG image `image` of the scene of `play` read from its file and painted at the whole scale `scale`. With `read`
// the paint goes into its read image, else into its drawn image. The answer is REDDO2D_READ, or a refusal put into the
// play
static unsigned int image_svg_painted(Reddo2dPlay *play, unsigned int image, int read, const char *path,
                                      unsigned int scale, const CellOwner *owner)
{
    char *bytes = EMBED_NULL;
    unsigned int length = 0u;
    unsigned int answer = play_file_read(path, owner, &bytes, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    answer = image_painted(play, image, read, path, bytes, length, scale, owner);
    g_platform_guard->buf_release(bytes, owner);
    return answer;
}

// Whether the outlines of `play` trace the image `image`. They do where the game has a sprite caster and a frame of a
// sprite of pixels is on that image
static int image_outlined(const Reddo2dPlay *play, unsigned int image)
{
    const Reddo2dScene *const scene = &play->scene;
    int outlined = 0;
    for (unsigned int sprite = 0u; !outlined && (scene->cutoffs_count != 0u) && (sprite < scene->sprites_count);
         sprite += 1u)
    {
        const unsigned int frames = (scene->live[sprite] == EMBED_NULL) ? scene->sprites[sprite].frames : 0u;
        for (unsigned int index = 0u; !outlined && (index < frames); index += 1u)
        {
            outlined = scene->frames[scene->first[sprite] + index].image == image;
        }
    }
    return outlined;
}

// whether the image `image` of the scene of `play` is the normal map or the mask of another image
static int image_companion(const Reddo2dPlay *play, unsigned int image)
{
    const unsigned int kind = play->scene.images[image].kind;
    return (kind == REDDO2D_SCENE_NORMALS) || (kind == REDDO2D_SCENE_MASK);
}

// whether the image `image` of the scene of `play` is a page of a skeleton that the play baked
static int image_baked(const Reddo2dPlay *play, unsigned int image)
{
    const Reddo2dSceneImage *const named = &play->scene.images[image];
    return (named->kind == REDDO2D_SCENE_PAGE) && (play->baked[named->file] != 0u);
}

// whether the image `image` of the scene of `play` is the normal map or the mask of a page that the play baked
static int image_companion_baked(const Reddo2dPlay *play, unsigned int image)
{
    return image_companion(play, image) && image_baked(play, play->scene.images[image].part);
}

// the normal map or the mask `image` of a baked page of `play` from the list of the play, with no pixels where the bake
// gave none. The list has the cell of its pixels
static Raster image_companion_found(const Reddo2dPlay *play, unsigned int image)
{
    const Reddo2dSceneImage *const named = &play->scene.images[image];
    const Reddo2dSceneImage *const base = &play->scene.images[named->part];
    const unsigned int kind =
        (named->kind == REDDO2D_SCENE_NORMALS) ? REDDO2D_COMPANION_NORMALS : REDDO2D_COMPANION_MASK;
    Raster found = {0};
    for (unsigned int at = 0u; at < play->companions_count; at += 1u)
    {
        const Reddo2dPlayCompanion *const companion = &play->companions[at];
        const int same =
            (companion->file == base->file) && (companion->page == base->part) && (companion->kind == kind);
        found = same ? companion->raster : found;
    }
    return found;
}

// The PNG image `image` of the scene of `play` read from its file into a cell of the play, at its own size. An SVG
// image paints here at the scale 1 only where a sprite caster traces it. A normal map or a mask reads only where its
// file is on the disk. That of a baked page is the raster of the bake, and it reads no file. Its colors are values, and
// the read does not multiply them by the alpha. The answer is REDDO2D_READ, or a refusal put into the play
static unsigned int image_read(Reddo2dPlay *play, unsigned int image, const CellOwner *owner)
{
    const Reddo2dSceneImage *const named = &play->scene.images[image];
    const int companion = image_companion(play, image);
    play->images[image] = companion ? (Raster){0} : play->images[image];
    if (image_companion_baked(play, image))
    {
        play->images[image] = image_companion_found(play, image);
        return REDDO2D_READ;
    }
    char path[REDDO2D_MAP_PATH_BYTES];
    unsigned int answer = image_path(play, image, path);
    if ((answer != REDDO2D_READ) || image_is_svg(path))
    {
        return ((answer == REDDO2D_READ) && image_outlined(play, image))
                   ? image_svg_painted(play, image, 1, path, 1u, owner)
                   : answer;
    }
    unsigned long long size = 0ULL;
    if (companion && !platform_file_size(path, &size))
    {
        return REDDO2D_READ;
    }
    char *bytes = EMBED_NULL;
    unsigned int length = 0u;
    answer = play_file_read(path, owner, &bytes, &length);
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
    if (!multiplied && !companion)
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
        const int baked = image_baked(play, image);
        play->images[image] = baked ? play->pages[named->file][named->part] : play->images[image];
        const unsigned int answer = baked ? REDDO2D_READ : image_read(play, image, owner);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
    return REDDO2D_READ;
}

// The read image `image` of `play` made into its drawn image at the whole scale `scale`: each pixel a square of that
// side. The answer is REDDO2D_READ, or a refusal put into the play
static unsigned int image_enlarged(Reddo2dPlay *play, unsigned int image, unsigned int scale, const CellOwner *owner)
{
    const Raster *const read = &play->images[image];
    const unsigned int answer = image_taken(play, image, 0, (unsigned long long)read->width * scale,
                                            (unsigned long long)read->height * scale, owner);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, 0u, answer);
    }
    (void)EMBED_CALL(raster_scale.scaled, RasterScaledCfg, .target = &play->drawn[image], .source = read, .clear = 0u);
    return REDDO2D_READ;
}

// Whether the image `image` of `play` draws at its own size at each scale of the window. A PNG page with the linear
// filter does, with its normal map and its mask. An image that a map also draws does not, as the tiles take squares of
// the window
static int image_own_size(const Reddo2dPlay *play, unsigned int image)
{
    const Reddo2dScene *const scene = &play->scene;
    const unsigned int base = image_companion(play, image) ? scene->images[image].part : image;
    char path[REDDO2D_MAP_PATH_BYTES];
    int own = (scene->image_filter[base] == COMPOSITOR_FILTER_LINEAR) && !image_baked(play, base) &&
              (play_beside(path, play->game_path, scene->images[base].path) == REDDO2D_READ) && !image_is_svg(path);
    for (unsigned int file = 0u; own && (file < play->game.count.maps); file += 1u)
    {
        const Reddo2dMap *const map = play->map_list[file];
        for (unsigned int at = 0u; own && (at < map->tilesets_count); at += 1u)
        {
            own = scene->tileset_image[file][at] != base;
        }
        for (unsigned int at = 0u; own && (at < map->layers_count); at += 1u)
        {
            own = (map->layers[at].kind != REDDO2D_MAP_IMAGE_LAYER) || (scene->layer_image[file][at] != base);
        }
    }
    return own;
}

// The size of the drawn normal map or mask `image` of `play` against the size of the drawn image that it serves. The
// answer is REDDO2D_READ for one of the same size or for none, or REDDO2D_RANGE put into the play
static unsigned int image_companion_sized(Reddo2dPlay *play, unsigned int image)
{
    const Raster *const companion = &play->drawn[image];
    const Raster *const base = &play->drawn[play->scene.images[image].part];
    if ((companion->pixels == EMBED_NULL) || ((companion->width == base->width) && (companion->height == base->height)))
    {
        return REDDO2D_READ;
    }
    char path[REDDO2D_MAP_PATH_BYTES];
    const unsigned int answer = image_path(play, image, path);
    return (answer == REDDO2D_READ) ? play_refused(play, path, 0u, REDDO2D_RANGE) : answer;
}

unsigned int play_images_drawn(Reddo2dPlay *play, unsigned int scale, const CellOwner *owner)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int image = 0u; image < REDDO2D_SCENE_IMAGES; image += 1u)
    {
        play->scene.image_step[image] = 1u;
    }
    for (unsigned int image = 0u; (answer == REDDO2D_READ) && (image < play->scene.images_count); image += 1u)
    {
        // a companion of a baked page comes with the bake at the scale, as its page does
        const int baked = image_baked(play, image) || image_companion_baked(play, image);
        const int own = (scale > 1u) && image_own_size(play, image);
        play->scene.image_step[image] = own ? scale : 1u;
        const int absent = image_companion(play, image) && (play->images[image].pixels == EMBED_NULL);
        char path[REDDO2D_MAP_PATH_BYTES];
        answer = baked ? REDDO2D_READ : image_path(play, image, path);
        // an SVG that the read painted at the scale 1 is its own drawn image at that scale
        const int painted = (scale == 1u) && (play->images[image].pixels != EMBED_NULL);
        const int svg = (answer == REDDO2D_READ) && !baked && !painted && image_is_svg(path);
        play->drawn[image] = ((scale == 1u) || own) ? play->images[image] : (Raster){0};
        answer = (answer != REDDO2D_READ)                    ? answer
                 : svg                                       ? image_svg_painted(play, image, 0, path, scale, owner)
                 : (baked || absent || own || (scale == 1u)) ? REDDO2D_READ
                                                             : image_enlarged(play, image, scale, owner);
    }
    for (unsigned int image = 0u; (answer == REDDO2D_READ) && (image < play->scene.images_count); image += 1u)
    {
        answer = image_companion(play, image) ? image_companion_sized(play, image) : answer;
    }
    play->drawn_count = play->scene.images_count;
    return answer;
}

unsigned int reddo2d_play_texts(const Reddo2dPlayCfg *args)
{
    Reddo2dPlay *const play = args->play;
    unsigned int line = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_scene.texts, Reddo2dSceneCfg, .scene = &play->scene, .game_read = &play->game,
                   .program = (play->font_read != 0u) ? &play->font : EMBED_NULL, .size = play->game.font_size,
                   .scale = args->scale, .compositor = args->compositor, .owner = args->owner, .line_out = &line);
    return (answer == REDDO2D_READ) ? answer : play_refused(play, play->game_path, line, answer);
}

unsigned int reddo2d_play_shown(const Reddo2dPlayCfg *args)
{
    const Reddo2dPlay *const play = args->play;
    for (unsigned int image = 0u; image < play->drawn_count; image += 1u)
    {
        (void)EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = args->compositor,
                         .image = image, .pixels = play->drawn[image].pixels, .width = play->drawn[image].width,
                         .height = play->drawn[image].height);
    }
    return reddo2d_play_texts(args);
}
