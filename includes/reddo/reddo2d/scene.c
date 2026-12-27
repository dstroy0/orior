// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene.c: the make of a scene. Each run of regions of one name in an atlas is a sprite, and the make counts the runs
// first. The sprites then sort by name once. Each use of an image is a record with its path. The records sort by path
// once, and each run of one path is one image of the compositor
#include "cellularum_laboro/cellularum_laboro.h"
#include "map.h"
#include "map_grid.h"
#include "memoria_operor/memoria_operor.h"
#include "scene_internal.h"
#include "statement.h"
#include "verba_scribo/verba_linea.h"

// a sprite of the make with its first frame and its atlas, which the sort keeps together
typedef struct
{
    Reddo2dSprite sprite;
    unsigned int first;
    unsigned int file;
    unsigned int rooted;
} SceneSprite;

// the steps of a frame at an image speed of 1 where its region gives no time, one a step, as GameMaker steps a frame
#define SCENE_ONE_STEP 65536

// the order of two sprites of the make: by their names
static int scene_sprite_order(const void *left, const void *right)
{
    const SceneSprite *const one = (const SceneSprite *)left;
    const SceneSprite *const other = (const SceneSprite *)right;
    // a compare gives its sign alone, which an int holds
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->sprite.name, .other = other->sprite.name,
                           .bytes = REDDO2D_CHAIN_BYTES);
}

// the order of two uses of an image: by their paths, then by what they are, their file and their part
static int scene_image_order(const void *left, const void *right)
{
    const Reddo2dSceneImage *const one = (const Reddo2dSceneImage *)left;
    const Reddo2dSceneImage *const other = (const Reddo2dSceneImage *)right;
    // a compare gives its sign alone, which an int holds
    const int path =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->path, .other = other->path, .bytes = REDDO2D_MAP_PATH_BYTES);
    const embed_u64 one_key = ((embed_u64)one->kind << 48u) | ((embed_u64)one->file << 24u) | one->part;
    const embed_u64 other_key = ((embed_u64)other->kind << 48u) | ((embed_u64)other->file << 24u) | other->part;
    return (path != 0) ? path : ((one_key > other_key) - (one_key < other_key));
}

// the folder of the file at `path` put on `line`, with its last separator, and nothing where it names no folder
static void scene_folder_put(VerbaLinea *line, const char *path)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '\\');
    const char *const last = ((slash != EMBED_NULL) && ((back == EMBED_NULL) || (slash > back))) ? slash : back;
    if (last != EMBED_NULL)
    {
        // the separator lies inside the path, after its start
        (void)mmgr_line_put_n(line, path, (embed_word)(last - path) + 1u);
    }
}

// The path into `path` of `name` from the folder of the file `file`, then from the folder of the file `inner`, which is
// EMBED_NULL or empty for none. The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG
static unsigned int scene_path_made(char *path, const char *file, const char *inner, const char *name)
{
    VerbaLinea line = mmgr_line_over(path, REDDO2D_MAP_PATH_BYTES);
    scene_folder_put(&line, file);
    if ((inner != EMBED_NULL) && (inner[0] != '\0'))
    {
        scene_folder_put(&line, inner);
    }
    mmgr_line_put(&line, name);
    return (mmgr_line_finish(&line) > 0u) ? REDDO2D_READ : REDDO2D_TEXT_LONG;
}

// the sprites of `atlases`: the runs of regions of one name in each
static unsigned int scene_sprites_counted(const Reddo2dGame *game, const Reddo2dAtlas *const *atlases)
{
    unsigned int count = 0u;
    for (unsigned int file = 0u; file < game->count.atlases; file += 1u)
    {
        const Reddo2dAtlas *const atlas = atlases[file];
        for (unsigned int at = 0u; at < atlas->regions_count; at += 1u)
        {
            const int same =
                (at > 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = atlas->regions[at].name,
                                         .other = atlas->regions[at - 1u].name, .bytes = REDDO2D_CHAIN_BYTES) == 0);
            count += same ? 0u : 1u;
        }
    }
    return count;
}

void reddo2d_scene_framed(const Reddo2dSceneCfg *args)
{
    const Reddo2dAtlasRegion *const region = args->region;
    // the size of a region and of its frame lie inside a page, far inside an embed_i32
    const embed_i32 trimmed = (embed_i32)region->original_height - region->offset_y - (embed_i32)region->height;
    const embed_i32 origin_x = (region->has_pivot != 0u) ? region->pivot_x : -region->offset_x;
    const embed_i32 origin_y = (region->has_pivot != 0u) ? region->pivot_y : -((trimmed > 0) ? trimmed : 0);
    *args->frame_out =
        (Reddo2dSceneFrame){args->image, region->x, region->y, region->width, region->height, -origin_x, -origin_y};
}

// The frame of `region` put at the end of the frames of `scene`, its page the image `image`. A new sprite takes the
// box of the frame and its time into `made`. The answer is REDDO2D_READ, REDDO2D_RANGE for a turned region, or
// REDDO2D_TABLE_FULL
static unsigned int scene_frame_put(Reddo2dScene *scene, const Reddo2dAtlasRegion *region, unsigned int image,
                                    unsigned int speed, SceneSprite *made)
{
    if (region->rotate != 0.0f)
    {
        return REDDO2D_RANGE;
    }
    if (scene->frames_count == REDDO2D_REGIONS)
    {
        return REDDO2D_TABLE_FULL;
    }
    // the size of a region and of its frame lie inside a page, far inside an embed_i32
    const embed_i32 width = (embed_i32)region->width;
    const embed_i32 height = (embed_i32)region->height;
    Reddo2dSceneFrame *const frame = &scene->frames[scene->frames_count];
    EMBED_CALL(reddo2d_scene_framed, Reddo2dSceneCfg, .region = region, .image = image, .frame_out = frame);
    const embed_i32 origin_x = -frame->left;
    const embed_i32 origin_y = -frame->top;
    if (made->sprite.frames == 0u)
    {
        const int boxed = region->has_box != 0u;
        const embed_i32 left = (boxed ? region->box[0] : 0) - origin_x;
        const embed_i32 top = (boxed ? region->box[1] : 0) - origin_y;
        made->sprite.speed =
            (region->duration != 0u)
                // a step of a frame is a share of 65536 at most, and the speed of a game is 240 at most
                ? (embed_i32)(65536000ULL / ((unsigned long long)region->duration * speed))
                : SCENE_ONE_STEP;
        made->sprite.left = REDDO2D_FIXED(left);
        made->sprite.top = REDDO2D_FIXED(top);
        made->sprite.right = REDDO2D_FIXED(left + (boxed ? region->box[2] : width));
        made->sprite.bottom = REDDO2D_FIXED(top + (boxed ? region->box[3] : height));
        made->first = scene->frames_count;
    }
    scene->roots[scene->frames_count][0] = (region->has_root != 0u) ? region->root[0] : 0;
    scene->roots[scene->frames_count][1] = (region->has_root != 0u) ? region->root[1] : 0;
    made->rooted |= region->has_root;
    scene->live_frame[scene->frames_count] = region->frame;
    made->sprite.frames += 1u;
    scene->frames_count += 1u;
    return REDDO2D_READ;
}

// The sprites of the atlas `file` of `game` put into `sprites` from `*count` on, which moves past them. The answer is
// REDDO2D_READ or a refusal of scene_frame_put, or REDDO2D_TEXT_LONG for a name past its bound
static unsigned int scene_atlas_put(Reddo2dScene *scene, const Reddo2dGame *game, const Reddo2dAtlas *atlas,
                                    unsigned int file, SceneSprite *sprites, unsigned int *count)
{
    for (unsigned int at = 0u; at < atlas->regions_count; at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &atlas->regions[at];
        const int same =
            (at > 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = region->name, .other = atlas->regions[at - 1u].name,
                                     .bytes = REDDO2D_CHAIN_BYTES) == 0);
        if (!same)
        {
            SceneSprite *const made = &sprites[*count];
            *count += 1u;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = made, .val = 0, .bytes = EMBED_SIZEOF(SceneSprite));
            made->file = file;
            VerbaLinea line = mmgr_line_over(made->sprite.name, REDDO2D_CHAIN_BYTES);
            mmgr_line_put(&line, game->atlases[file].name);
            mmgr_line_ch(&line, '.');
            mmgr_line_put(&line, region->name);
            if (mmgr_line_finish(&line) == 0u)
            {
                return REDDO2D_TEXT_LONG;
            }
        }
        const unsigned int answer =
            scene_frame_put(scene, region, scene->page_image[file][region->page], game->speed, &sprites[*count - 1u]);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
    return REDDO2D_READ;
}

// The sprites of `game` from its atlases, sorted by name, into `scene`. The answer is REDDO2D_READ, or a refusal with
// the line of its atlas in `line_out`. Two sprites of one name are REDDO2D_TWICE
static unsigned int scene_sprites_made(Reddo2dScene *scene, const Reddo2dSceneCfg *args)
{
    const Reddo2dGame *const game = args->game_read;
    const unsigned int count = scene_sprites_counted(game, args->atlases);
    if (count > REDDO2D_SPRITES)
    {
        return REDDO2D_TABLE_FULL;
    }
    SceneSprite *const sprites = (SceneSprite *)g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)count + 1ULL) * EMBED_SIZEOF(SceneSprite), args->owner);
    if (sprites == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int answer = REDDO2D_READ;
    unsigned int put = 0u;
    for (unsigned int file = 0u; (answer == REDDO2D_READ) && (file < game->count.atlases); file += 1u)
    {
        answer = scene_atlas_put(scene, game, args->atlases[file], file, sprites, &put);
        *args->line_out = (answer == REDDO2D_READ) ? 0u : game->atlases[file].line;
    }
    const unsigned int twice = (answer == REDDO2D_READ) ? statement_sorted(sprites, put, EMBED_SIZEOF(SceneSprite),
                                                                           scene_sprite_order, args->owner)
                                                        : 0u;
    answer = (twice == REDDO2D_NONE) ? REDDO2D_NO_CELL : ((twice != 0u) ? REDDO2D_TWICE : answer);
    *args->line_out =
        ((twice != 0u) && (twice != REDDO2D_NONE)) ? game->atlases[sprites[twice].file].line : *args->line_out;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < put); at += 1u)
    {
        scene->sprites[at] = sprites[at].sprite;
        scene->sprites[at].root = (sprites[at].rooted != 0u) ? &scene->roots[sprites[at].first] : EMBED_NULL;
        scene->first[at] = sprites[at].first;
        const Reddo2dLive *const live = (args->lives != EMBED_NULL) ? &args->lives[sprites[at].file] : EMBED_NULL;
        scene->live[at] = ((live != EMBED_NULL) && (live->frames != 0u)) ? live : EMBED_NULL;
        scene->sprites[at].live = scene->live[at];
        scene->sprites[at].live_frame = &scene->live_frame[sprites[at].first];
    }
    scene->sprites_count = (answer == REDDO2D_READ) ? put : 0u;
    g_platform_guard->buf_release(sprites, args->owner);
    return answer;
}

// the uses of the images of `game`: the pages of its atlases, the tilesets and the image layers of its maps
static unsigned int scene_uses_counted(const Reddo2dGame *game, const Reddo2dSceneCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int file = 0u; file < game->count.atlases; file += 1u)
    {
        count += args->atlases[file]->pages_count;
    }
    for (unsigned int file = 0u; file < game->count.maps; file += 1u)
    {
        const Reddo2dMap *const map = args->maps[file];
        count += map->tilesets_count;
        for (unsigned int layer = 0u; layer < map->layers_count; layer += 1u)
        {
            count += (map->layers[layer].kind == REDDO2D_MAP_IMAGE_LAYER) ? 1u : 0u;
        }
    }
    return count;
}

// The use `part` of the file `file` of the kind `kind` put at `uses[*count]`, its path `name` from the folders of
// `file_path` and `inner`. The answer is REDDO2D_READ or REDDO2D_TEXT_LONG
static unsigned int scene_use_put(Reddo2dSceneImage *uses, unsigned int *count, const unsigned int place[3],
                                  const char *file_path, const char *inner, const char *name)
{
    Reddo2dSceneImage *const use = &uses[*count];
    *count += 1u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = use, .val = 0, .bytes = EMBED_SIZEOF(Reddo2dSceneImage));
    use->kind = place[0];
    use->file = place[1];
    use->part = place[2];
    return scene_path_made(use->path, file_path, inner, name);
}

// The uses of the maps of `game` put into `uses` from `*count` on. The answer is REDDO2D_READ, or a refusal with the
// line of its map in `line_out`
static unsigned int scene_map_uses_put(const Reddo2dSceneCfg *args, Reddo2dSceneImage *uses, unsigned int *count)
{
    const Reddo2dGame *const game = args->game_read;
    for (unsigned int file = 0u; file < game->count.maps; file += 1u)
    {
        const Reddo2dMap *const map = args->maps[file];
        // the turns of a tile of a hexagonal map are 60 and 120 degrees, which no flip of a region gives
        const embed_u32 turns = map->flips & (REDDO2D_MAP_FLIP_DIAGONAL | REDDO2D_MAP_TURN);
        unsigned int answer =
            ((map->orientation == REDDO2D_MAP_HEXAGONAL) && (turns != 0u)) ? REDDO2D_RANGE : REDDO2D_READ;
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < map->tilesets_count); at += 1u)
        {
            const Reddo2dMapTileset *const tileset = &map->tilesets[at];
            const unsigned int place[3] = {REDDO2D_SCENE_TILESET, file, at};
            answer = ((tileset->image[0] == '\0') || (tileset->columns == 0u))
                         ? REDDO2D_UNKNOWN
                         : scene_use_put(uses, count, place, game->maps[file].path, tileset->source, tileset->image);
        }
        for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < map->layers_count); at += 1u)
        {
            const unsigned int place[3] = {REDDO2D_SCENE_LAYER, file, at};
            answer = (map->layers[at].kind == REDDO2D_MAP_IMAGE_LAYER)
                         ? scene_use_put(uses, count, place, game->maps[file].path, EMBED_NULL, map->layers[at].image)
                         : REDDO2D_READ;
        }
        if (answer != REDDO2D_READ)
        {
            *args->line_out = game->maps[file].line;
            return answer;
        }
    }
    return REDDO2D_READ;
}

// the handle `image` of the use `use` written where the draw finds it
static void scene_handle_put(Reddo2dScene *scene, const Reddo2dSceneImage *use, unsigned int image)
{
    unsigned int *const table = (use->kind == REDDO2D_SCENE_PAGE)      ? scene->page_image[use->file]
                                : (use->kind == REDDO2D_SCENE_TILESET) ? scene->tileset_image[use->file]
                                                                       : scene->layer_image[use->file];
    table[use->part] = image;
}

// The filter that the use `use` asks of its image, a code of COMPOSITOR_FILTER_*. A page of `atlases` gives the filter
// that enlarges it, and the first word of a MipMap pair is the filter inside an image. MipMap alone is the pair
// MipMapLinearLinear, as libGDX has it. Each other use asks for the nearest texel
static unsigned int scene_use_filter(const Reddo2dAtlas *const *atlases, const Reddo2dSceneImage *use)
{
    const unsigned int word =
        (use->kind == REDDO2D_SCENE_PAGE) ? atlases[use->file]->pages[use->part].filter_mag : REDDO2D_ATLAS_NEAREST;
    const int nearest = (word == REDDO2D_ATLAS_NEAREST) || (word == REDDO2D_ATLAS_MIPMAP_NEAREST_LINEAR) ||
                        (word == REDDO2D_ATLAS_MIPMAP_NEAREST_NEAREST);
    return nearest ? COMPOSITOR_FILTER_NEAREST : COMPOSITOR_FILTER_LINEAR;
}

// The path into `path` of the companion of the image at `base`: its path up to the dot of its extension, then
// `suffix`. A path with no extension takes `suffix` at its end. The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG
static unsigned int scene_companion_path(char *path, const char *base, const char *suffix)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = base, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '.');
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = base, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = base, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '\\');
    const int named =
        (dot != EMBED_NULL) && ((slash == EMBED_NULL) || (dot > slash)) && ((back == EMBED_NULL) || (dot > back));
    // a dot lies inside the path, after its start
    const embed_word stem = named ? (embed_word)(dot - base)
                                  : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = base, .cap = REDDO2D_MAP_PATH_BYTES);
    VerbaLinea line = mmgr_line_over(path, REDDO2D_MAP_PATH_BYTES);
    (void)mmgr_line_put_n(&line, base, stem);
    mmgr_line_put(&line, suffix);
    return (mmgr_line_finish(&line) > 0u) ? REDDO2D_READ : REDDO2D_TEXT_LONG;
}

// The normal map and the mask of each image of `scene`, after its images. The normal map of the image n is at n plus
// `bases`, and its mask is at n plus twice `bases`. The scene names them for the image, and none for each other image.
// The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG with the line of the atlas or the map of the image in `line_out`
static unsigned int scene_companions_made(Reddo2dScene *scene, const Reddo2dSceneCfg *args)
{
    const unsigned int bases = scene->images_count;
    static const char *const suffix[2] = {"_n.png", "_m.png"};
    static const unsigned int kind[2] = {REDDO2D_SCENE_NORMALS, REDDO2D_SCENE_MASK};
    for (unsigned int image = 0u; image < REDDO2D_SCENE_IMAGES; image += 1u)
    {
        scene->companion[REDDO2D_COMPANION_NORMALS][image] = (image < bases) ? (image + bases) : REDDO2D_NONE;
        scene->companion[REDDO2D_COMPANION_MASK][image] = (image < bases) ? (image + (2u * bases)) : REDDO2D_NONE;
    }
    for (unsigned int base = 0u; base < bases; base += 1u)
    {
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            Reddo2dSceneImage *const image = &scene->images[((at + 1u) * bases) + base];
            *image = scene->images[base];
            image->kind = kind[at];
            image->part = base;
            if (scene_companion_path(image->path, scene->images[base].path, suffix[at]) != REDDO2D_READ)
            {
                const unsigned int file = scene->images[base].file;
                *args->line_out = (scene->images[base].kind == REDDO2D_SCENE_PAGE) ? args->game_read->atlases[file].line
                                                                                   : args->game_read->maps[file].line;
                return REDDO2D_TEXT_LONG;
            }
        }
    }
    scene->bases = bases;
    scene->images_count = 3u * bases;
    return REDDO2D_READ;
}

// The images of `game` into `scene`, each path once, with the handle of each use. Then the normal map and the mask of
// each. The answer is REDDO2D_READ, or a refusal with the line of its atlas or map in `line_out`
static unsigned int scene_images_made(Reddo2dScene *scene, const Reddo2dSceneCfg *args)
{
    const Reddo2dGame *const game = args->game_read;
    const unsigned int count = scene_uses_counted(game, args);
    Reddo2dSceneImage *const uses = (Reddo2dSceneImage *)g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)count + 1ULL) * EMBED_SIZEOF(Reddo2dSceneImage), args->owner);
    if (uses == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int answer = REDDO2D_READ;
    unsigned int put = 0u;
    for (unsigned int file = 0u; (answer == REDDO2D_READ) && (file < game->count.atlases); file += 1u)
    {
        const Reddo2dAtlas *const atlas = args->atlases[file];
        // the handles of the pages of an atlas lie in a table of REDDO2D_PAGES (scene.h)
        answer = (atlas->pages_count > REDDO2D_PAGES) ? REDDO2D_TABLE_FULL : REDDO2D_READ;
        for (unsigned int page = 0u; (answer == REDDO2D_READ) && (page < atlas->pages_count); page += 1u)
        {
            const unsigned int place[3] = {REDDO2D_SCENE_PAGE, file, page};
            answer = scene_use_put(uses, &put, place, game->atlases[file].path, EMBED_NULL, atlas->pages[page].name);
        }
        *args->line_out = (answer == REDDO2D_READ) ? 0u : game->atlases[file].line;
    }
    answer = (answer == REDDO2D_READ) ? scene_map_uses_put(args, uses, &put) : answer;
    const unsigned int sorted = (answer == REDDO2D_READ) ? statement_sorted(uses, put, EMBED_SIZEOF(Reddo2dSceneImage),
                                                                            scene_image_order, args->owner)
                                                         : 0u;
    answer = (sorted == REDDO2D_NONE) ? REDDO2D_NO_CELL : answer;
    scene->images_count = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < put); at += 1u)
    {
        const int same = (at > 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = uses[at].path,
                                                  .other = uses[at - 1u].path, .bytes = REDDO2D_MAP_PATH_BYTES) == 0);
        if (!same && (scene->images_count == REDDO2D_SCENE_BASES))
        {
            answer = REDDO2D_TABLE_FULL;
            const unsigned int file = uses[at].file;
            *args->line_out = (uses[at].kind == REDDO2D_SCENE_PAGE) ? game->atlases[file].line : game->maps[file].line;
            break;
        }
        if (!same)
        {
            scene->images[scene->images_count] = uses[at];
            scene->image_filter[scene->images_count] = COMPOSITOR_FILTER_NEAREST;
            scene->images_count += 1u;
        }
        const unsigned int image = scene->images_count - 1u;
        scene_handle_put(scene, &uses[at], image);
        // One use that asks for the linear filter gives it to the image, and no later use takes it back
        if (scene_use_filter(args->atlases, &uses[at]) == COMPOSITOR_FILTER_LINEAR)
        {
            scene->image_filter[image] = COMPOSITOR_FILTER_LINEAR;
        }
    }
    g_platform_guard->buf_release(uses, args->owner);
    return (answer == REDDO2D_READ) ? scene_companions_made(scene, args) : answer;
}

// The reach `reach` of the tiles of `map` past the box of their cell, the greatest of its tilesets on each side and 0
// at least. A tile stands on the bottom left of its cell. Thus it reaches to the right and up, and the offset of its
// tileset moves it. Each tile counts by its greater side, as a turn across the diagonal swaps its sides
static void scene_reached(const Reddo2dMap *map, embed_i64 reach[REDDO2D_REACH_SIDES])
{
    Reddo2dGridForm form;
    EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
    for (unsigned int side = 0u; side < REDDO2D_REACH_SIDES; side += 1u)
    {
        reach[side] = 0;
    }
    for (unsigned int at = 0u; at < map->tilesets_count; at += 1u)
    {
        const Reddo2dMapTileset *const tileset = &map->tilesets[at];
        const unsigned int greater =
            (tileset->tile_width > tileset->tile_height) ? tileset->tile_width : tileset->tile_height;
        // a side of a tile is 4096 pixels at most, which 16.16 holds
        const embed_i64 side = REDDO2D_FIXED(greater);
        // an offset can be the least value of 32 bits, whose negative needs 64 bits
        const embed_i64 past[REDDO2D_REACH_SIDES] = {[REDDO2D_REACH_LEFT] = -(embed_i64)tileset->offset_x,
                                                     [REDDO2D_REACH_RIGHT] =
                                                         (side - form.cell_width) + tileset->offset_x,
                                                     [REDDO2D_REACH_UP] = (side - form.cell_height) - tileset->offset_y,
                                                     [REDDO2D_REACH_DOWN] = tileset->offset_y};
        for (unsigned int way = 0u; way < REDDO2D_REACH_SIDES; way += 1u)
        {
            reach[way] = (past[way] > reach[way]) ? past[way] : reach[way];
        }
    }
}

// the layer of the compositor of each layer of each map of `game`, and the reach of the tiles of each map
static void scene_layers_placed(Reddo2dScene *scene, const Reddo2dGame *game, const Reddo2dMap *const *maps)
{
    for (unsigned int file = 0u; file < game->count.maps; file += 1u)
    {
        const Reddo2dMap *const map = maps[file];
        int tiles = 0;
        int objects = 0;
        for (unsigned int at = 0u; at < map->layers_count; at += 1u)
        {
            const unsigned int kind = map->layers[at].kind;
            const unsigned int under =
                ((kind == REDDO2D_MAP_IMAGE_LAYER) && !tiles) ? REDDO2D_LAYER_FAR : REDDO2D_LAYER_NEAR;
            scene->layer_place[file][at] = (unsigned char)(objects ? REDDO2D_LAYER_FRONT : under);
            tiles = tiles || (kind == REDDO2D_MAP_TILE_LAYER);
            objects = objects || (kind == REDDO2D_MAP_OBJECT_LAYER);
        }
        scene_reached(map, scene->reach[file]);
    }
}

// the place of the sprite named `name` among the sprites of `scene`, REDDO2D_NONE where none has it
static unsigned int scene_sprite_found(const Reddo2dScene *scene, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = (name[0] == '\0') ? 0u : scene->sprites_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // a compare gives its sign alone, which an int holds
        const int order = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = scene->sprites[middle].name, .other = name,
                                          .bytes = REDDO2D_CHAIN_BYTES);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

// The place of the cutoff `cutoff` among the cutoffs of `scene`, which takes it as a new cutoff where it has none. The
// cutoffs are at most one for each object. Thus a new cutoff always has room
static unsigned int scene_cutoff_found(Reddo2dScene *scene, embed_u32 cutoff)
{
    unsigned int place = 0u;
    while ((place < scene->cutoffs_count) && (scene->cutoffs[place] != cutoff))
    {
        place += 1u;
    }
    scene->cutoffs[place] = cutoff;
    scene->cutoffs_count += (place == scene->cutoffs_count) ? 1u : 0u;
    return place;
}

// The sprite of the mask of each sprite renderer shadow caster of `game`, else REDDO2D_NONE, and the place of its alpha
// cutoff. Each cutoff takes the least alpha of a pixel of an outline, 1 at least. An object of another caster has
// REDDO2D_NONE, and the scene has no outlines yet. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN with the line of
// an object in `line_out`. That object casts the outline of its sprite but has no mask and no sprite
static unsigned int scene_casters_found(Reddo2dScene *scene, const Reddo2dSceneCfg *args)
{
    const Reddo2dGame *const game = args->game_read;
    scene->cutoffs_count = 0u;
    scene->outlines = EMBED_NULL;
    scene->outline_points = EMBED_NULL;
    scene->outline_points_count = 0u;
    for (unsigned int object = 0u; object < game->count.objects; object += 1u)
    {
        const Reddo2dObject *const named = &game->objects[object];
        const int sprite = named->value[REDDO2D_OBJECT_SHADOW_CASTER] == REDDO2D_FIXED(REDDO2D_CASTER_SPRITE_RENDERER);
        const unsigned int mask = sprite ? scene_sprite_found(scene, named->mask) : REDDO2D_NONE;
        scene->caster_sprite[object] = mask;
        if (sprite && (mask == REDDO2D_NONE) && (scene_sprite_found(scene, named->sprite) == REDDO2D_NONE))
        {
            *args->line_out = named->line;
            return REDDO2D_NAME_UNKNOWN;
        }
        const embed_u32 cutoff = scene_cutoff(named);
        scene->caster_cutoff[object] = sprite ? scene_cutoff_found(scene, (cutoff == 0u) ? 1u : cutoff) : 0u;
    }
    return REDDO2D_READ;
}

// The sprite of each sprite light of `game`, the cookie of each light, and the bit of the flag `shadow` of each map.
// The bit is 0 where no tile has it. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN with the line of the light in
// `line_out`
static unsigned int scene_lights_found(Reddo2dScene *scene, const Reddo2dSceneCfg *args)
{
    const Reddo2dGame *const game = args->game_read;
    for (unsigned int light = 0u; light < game->count.lights; light += 1u)
    {
        const int sprite = game->lights[light].kind == REDDO2D_LIGHT_SPRITE;
        scene->light_sprite[light] = sprite ? scene_sprite_found(scene, game->lights[light].sprite) : REDDO2D_NONE;
        const int cookied = game->lights[light].cookie[0] != '\0';
        scene->light_cookie[light] = cookied ? scene_sprite_found(scene, game->lights[light].cookie) : REDDO2D_NONE;
        if ((sprite && (scene->light_sprite[light] == REDDO2D_NONE)) ||
            (cookied && (scene->light_cookie[light] == REDDO2D_NONE)))
        {
            *args->line_out = game->lights[light].line;
            return REDDO2D_NAME_UNKNOWN;
        }
    }
    for (unsigned int file = 0u; file < game->count.maps; file += 1u)
    {
        const unsigned int bit =
            EMBED_CALL(reddo2d_map.flag, Reddo2dMapCfg, .map_read = args->maps[file], .name = "shadow");
        scene->shadow_bit[file] = (bit != REDDO2D_NONE) ? (1u << bit) : 0u;
    }
    return REDDO2D_READ;
}

// The place of each `tilemap` of `game` at its layer, REDDO2D_NONE for a layer with none. A statement takes the first
// layer of tiles that has its name. The answer is REDDO2D_READ, or a refusal with the line of the statement in
// `line_out`. That is REDDO2D_NAME_UNKNOWN where the map has no such layer, or REDDO2D_TWICE for a layer that has one
static unsigned int scene_tilemaps_found(Reddo2dScene *scene, const Reddo2dSceneCfg *args)
{
    const Reddo2dGame *const game = args->game_read;
    // each byte of REDDO2D_NONE is 0xff
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scene->layer_tilemap, .val = 0xff,
               .bytes = EMBED_SIZEOF(scene->layer_tilemap));
    for (unsigned int at = 0u; at < game->count.tilemaps; at += 1u)
    {
        const Reddo2dTilemap *const tilemap = &game->tilemaps[at];
        const Reddo2dMap *const map = args->maps[tilemap->map];
        unsigned int found = REDDO2D_NONE;
        for (unsigned int layer = 0u; (found == REDDO2D_NONE) && (layer < map->layers_count); layer += 1u)
        {
            const int named = (map->layers[layer].kind == REDDO2D_MAP_TILE_LAYER) &&
                              EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = map->layers[layer].name,
                                         .other = tilemap->layer, .cap = REDDO2D_CHAIN_BYTES);
            found = named ? layer : found;
        }
        if ((found == REDDO2D_NONE) || (scene->layer_tilemap[tilemap->map][found] != REDDO2D_NONE))
        {
            *args->line_out = tilemap->line;
            return (found == REDDO2D_NONE) ? REDDO2D_NAME_UNKNOWN : REDDO2D_TWICE;
        }
        scene->layer_tilemap[tilemap->map][found] = at;
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_scene_made(const Reddo2dSceneCfg *args)
{
    Reddo2dScene *const scene = args->scene;
    scene->sprites_count = 0u;
    scene->frames_count = 0u;
    scene->images_count = 0u;
    *args->line_out = 0u;
    unsigned int answer = scene_images_made(scene, args);
    answer = (answer == REDDO2D_READ) ? scene_sprites_made(scene, args) : answer;
    answer = (answer == REDDO2D_READ) ? scene_lights_found(scene, args) : answer;
    answer = (answer == REDDO2D_READ) ? scene_casters_found(scene, args) : answer;
    answer = (answer == REDDO2D_READ) ? scene_tilemaps_found(scene, args) : answer;
    if (answer != REDDO2D_READ)
    {
        scene->sprites_count = 0u;
        scene->frames_count = 0u;
        scene->images_count = 0u;
        scene->bases = 0u;
        return answer;
    }
    scene_layers_placed(scene, args->game_read, args->maps);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scene->drawn_frames, .src = scene->frames,
               .bytes = (embed_word)scene->frames_count * EMBED_SIZEOF(Reddo2dSceneFrame));
    scene->drawn_scale = 1u;
    for (unsigned int image = 0u; image < REDDO2D_SCENE_IMAGES; image += 1u)
    {
        scene->image_step[image] = 1u;
    }
    return REDDO2D_READ;
}
