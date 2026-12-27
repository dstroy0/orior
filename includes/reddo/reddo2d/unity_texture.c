// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_texture.c: the sprites of a texture of Unity from its `.meta`. Unity measures a rect, a border and a pivot from
// the bottom of the image, and the atlas measures them from the top. A pivot of Unity is a share of its sprite, and the
// pivot of the atlas is in pixels. The caller gives the tables, and the read takes no cell
#include "../../base/arith/arith.h"
#include "../../codecs/blake3/blake3.h"
#include "unity_internal.h"
#include "unity_yaml_internal.h"

// the values of `spriteMode` for a texture that is no sprite, and for a texture with cuts. Each other value is for a
// texture that is one sprite whole
#define TEXTURE_MODE_NONE 0
#define TEXTURE_MODE_MULTIPLE 2

// the alignments with a pivot of their own, and the alignment whose pivot stands beside it
#define TEXTURE_ALIGNMENTS 9u
#define TEXTURE_ALIGNMENT_CUSTOM 9

// The pivot of each alignment, as a share of the sprite from its bottom left. First is the center, then the three at
// the top, the two at the sides, and the three at the bottom
static const double s_alignments[TEXTURE_ALIGNMENTS][2] = {{0.5, 0.5}, {0.0, 1.0}, {0.5, 1.0}, {1.0, 1.0}, {0.0, 0.5},
                                                           {1.0, 0.5}, {0.0, 0.0}, {0.5, 0.0}, {1.0, 0.0}};

// The filters of a texture in the order of `filterMode`: point, bilinear and trilinear. Each one has the filter of the
// page for a small draw, and then the filter for a large draw
#define TEXTURE_FILTERS 3
static const unsigned int s_filters[TEXTURE_FILTERS][2] = {{REDDO2D_ATLAS_NEAREST, REDDO2D_ATLAS_NEAREST},
                                                           {REDDO2D_ATLAS_LINEAR, REDDO2D_ATLAS_LINEAR},
                                                           {REDDO2D_ATLAS_MIPMAP_LINEAR_LINEAR, REDDO2D_ATLAS_LINEAR}};
#define TEXTURE_BILINEAR 1
#define TEXTURE_TRILINEAR 2

// the value of a setting that takes its default, and the wrap that repeats
#define TEXTURE_DEFAULT (-1)
#define TEXTURE_REPEAT 0
// the two wraps after this one, the clamp, repeat as a mirror
#define TEXTURE_CLAMP 1

// the pixels to a unit of a texture whose `.meta` has none
#define TEXTURE_PIXELS 100.0

// The bytes of the whole name of a region and of the name of a cut. A name past REDDO2D_CHAIN_BYTES keeps its first
// bytes, `_`, and hex digits of its digest, two for each byte of it
#define TEXTURE_NAME_BYTES (2u * REDDO2D_ART_PATH)
#define TEXTURE_NAME_KEPT 220u
#define TEXTURE_NAME_DIGEST 8u

// the first bytes of a PNG file: its signature, and the length and the name of its first chunk. The width and the
// height come after them, each 4 bytes with the greatest first
#define TEXTURE_PNG_FRONT 16u
#define TEXTURE_PNG_HEAD 24u
static const unsigned char s_png_front[TEXTURE_PNG_FRONT] = {0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au,
                                                             0x00u, 0x00u, 0x00u, 0x0du, 0x49u, 0x48u, 0x44u, 0x52u};

static const char s_assets[] = "Assets/";
static const char s_slashes[] = "/\\";
// the bytes that a line of an atlas does not hold in a name
static const char s_unnamed[] = "\r\n\"";

// The names of the cuts beside their file IDs, for a cut with no ID of its own. `table` is the node of them and
// `recycled` is 1 for the older form, where a key is a file ID. The cuts stand in one order in both lists, and thus a
// find goes on from the last one. `child` is the node of the next name, and `left` is the count from it to the end
typedef struct
{
    const UnityYaml *meta;
    unsigned int table;
    int recycled;
    unsigned int child;
    unsigned int left;
} TextureNames;

// the child `key` of the map `node`
static unsigned int texture_member(const UnityYaml *meta, unsigned int node, const char *key)
{
    return EMBED_CALL(unity_yaml_member, UnityYamlCfg, .yaml_read = meta, .node = node, .key = key);
}

// the importer of the texture of the `.meta`, REDDO2D_NONE for another `.meta`
static unsigned int texture_importer(const UnityYaml *meta)
{
    return (meta->documents_count != 0u) ? texture_member(meta, meta->documents[0].node, "TextureImporter")
                                         : REDDO2D_NONE;
}

// the whole number `key` of the map `node`, or `otherwise` where it has none
static embed_i64 texture_whole(const UnityYaml *meta, unsigned int node, const char *key, embed_i64 otherwise)
{
    embed_i64 value = otherwise;
    const unsigned int answer = EMBED_CALL(unity_yaml_whole, UnityYamlCfg, .yaml_read = meta,
                                           .node = texture_member(meta, node, key), .whole_out = &value);
    return (answer == REDDO2D_READ) ? value : otherwise;
}

// The four numbers `keys` of the map `node` into `out`. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN where one is
// not there, or REDDO2D_NUMBER where one is no number
static unsigned int texture_box_read(const UnityYaml *meta, unsigned int node, const char *const *keys, double *out)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < 4u); at += 1u)
    {
        answer = EMBED_CALL(unity_yaml_number, UnityYamlCfg, .yaml_read = meta,
                            .node = texture_member(meta, node, keys[at]), .number_out = &out[at]);
    }
    return answer;
}

unsigned int unity_texture_counted(const UnityYaml *meta)
{
    const unsigned int importer = texture_importer(meta);
    const embed_i64 mode = texture_whole(meta, importer, "spriteMode", TEXTURE_MODE_NONE);
    const unsigned int cuts = texture_member(meta, texture_member(meta, importer, "spriteSheet"), "sprites");
    const unsigned int count = (cuts != REDDO2D_NONE) ? meta->nodes[cuts].count : 0u;
    return (mode == TEXTURE_MODE_MULTIPLE) ? count : ((mode == TEXTURE_MODE_NONE) ? 0u : 1u);
}

int unity_texture_secondary(const UnityYaml *meta, const char *name, unsigned char *guid)
{
    const unsigned int list =
        texture_member(meta, texture_member(meta, texture_importer(meta), "spriteSheet"), "secondaryTextures");
    const unsigned int count = (list != REDDO2D_NONE) ? meta->nodes[list].count : 0u;
    unsigned int child = list + 1u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char text[REDDO2D_CHAIN_BYTES];
        const unsigned int answer =
            EMBED_CALL(unity_yaml_text, UnityYamlCfg, .yaml_read = meta, .node = texture_member(meta, child, "name"),
                       .out = text, .room = EMBED_SIZEOF(text));
        const unsigned int reference = texture_member(meta, texture_member(meta, child, "texture"), "guid");
        if ((answer == REDDO2D_READ) && (reference != REDDO2D_NONE) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = name, .cap = EMBED_SIZEOF(text)))
        {
            const UnityYamlNode *const node = &meta->nodes[reference];
            return EMBED_CALL(unity_project_guid_read, UnityProjectCfg, .text = meta->text + node->at,
                              .length = node->length, .guid_out = guid);
        }
        child = meta->nodes[child].next;
    }
    return 0;
}

// The name of a region of the texture `path` into `name` of REDDO2D_CHAIN_BYTES. `cut` is the node of the name of its
// sprite, and `one` is 1 for a texture that is one sprite, which has no such name. The answer is REDDO2D_READ, or the
// reason that the name does not read
static unsigned int texture_region_named(char *name, const UnityYaml *meta, const char *path, unsigned int cut, int one)
{
    char whole[TEXTURE_NAME_BYTES];
    VerbaLinea line = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    const unsigned int front = (unsigned int)EMBED_SIZEOF(s_assets) - 1u;
    // a path is below REDDO2D_ART_PATH bytes
    const unsigned int path_length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
    const unsigned int inside = yaml_begins(path, 0u, path_length, s_assets, front) ? front : 0u;
    const char *const from = path + inside;
    const embed_word length = (embed_word)path_length - inside;
    const embed_word last =
        EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = from, .cap = length, .other = s_slashes);
    const char *const file = from + length - last;
    const char *const point = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = file, .cap = last, .byte = '.');
    // a name with its one point at its start has no ending
    const int ending = (point != EMBED_NULL) && (point != file);
    (void)mmgr_line_put_n(&line, from, ending ? (embed_word)(point - from) : length);
    mmgr_line_put(&line, one ? "" : "/");
    const unsigned int answer =
        one ? REDDO2D_READ
            : EMBED_CALL(unity_yaml_text_put, UnityYamlCfg, .yaml_read = meta, .node = cut, .line = &line);
    const embed_word bytes = mmgr_line_finish(&line);
    if ((answer != REDDO2D_READ) || !mmgr_line_ok(&line))
    {
        return (answer != REDDO2D_READ) ? answer : REDDO2D_TEXT_LONG;
    }
    const int kept = (bytes < REDDO2D_CHAIN_BYTES);
    VerbaLinea out = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    (void)mmgr_line_put_n(&out, whole, kept ? bytes : (embed_word)TEXTURE_NAME_KEPT);
    if (!kept)
    {
        unsigned char digest[BLAKE3_BYTES];
        blake3(whole, bytes, digest);
        mmgr_line_ch(&out, '_');
        for (unsigned int at = 0u; at < TEXTURE_NAME_DIGEST; at += 1u)
        {
            mmgr_line_hex(&out, digest[at], 2u);
        }
    }
    const embed_word size = mmgr_line_finish(&out);
    embed_word at = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name, .cap = size, .other = s_unnamed);
    while (at < size)
    {
        name[at] = '_';
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + at, .cap = size - at, .other = s_unnamed);
    }
    return REDDO2D_READ;
}

// The file ID of the cut whose name is the scalar `name`, from the names beside the file IDs. 0 where they have none
static embed_i64 texture_name_found(TextureNames *names, unsigned int name)
{
    const UnityYaml *const meta = names->meta;
    char wanted[REDDO2D_ART_PATH];
    char text[REDDO2D_ART_PATH];
    const unsigned int count = (names->table != REDDO2D_NONE) ? meta->nodes[names->table].count : 0u;
    embed_i64 file_id = 0;
    if (EMBED_CALL(unity_yaml_text, UnityYamlCfg, .yaml_read = meta, .node = name, .out = wanted,
                   .room = EMBED_SIZEOF(wanted)) != REDDO2D_READ)
    {
        return 0;
    }
    for (unsigned int at = 0u; (file_id == 0) && (at < count); at += 1u)
    {
        const int past = (names->left == 0u);
        const unsigned int child = past ? (names->table + 1u) : names->child;
        const UnityYamlNode *const node = &meta->nodes[child];
        names->left = (past ? count : names->left) - 1u;
        names->child = node->next;
        const unsigned int answer = EMBED_CALL(unity_yaml_text, UnityYamlCfg, .yaml_read = meta,
                                               .node = names->recycled ? child : texture_member(meta, child, "second"),
                                               .out = text, .room = EMBED_SIZEOF(text));
        if ((answer != REDDO2D_READ) ||
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = wanted, .cap = EMBED_SIZEOF(text)))
        {
            continue;
        }
        // 213 is the class of a sprite, and the older form has the file ID as the key itself
        file_id = names->recycled ? 0 : texture_whole(meta, texture_member(meta, child, "first"), "213", 0);
        if (names->recycled &&
            (yaml_whole_read((StatementWord){.text = meta->text + node->key_at, .length = node->key_length},
                             &file_id) != REDDO2D_READ))
        {
            file_id = 0;
        }
    }
    return file_id;
}

// The rect of a sprite in its region, in pixels from the left and the top of the region. A rect with a part of a pixel
// is smaller than its region, which covers each pixel that the rect touches
typedef struct
{
    double left;
    double top;
    double width;
    double height;
} TextureRect;

// The pivot of the sprite of the map `node` with the rect `rect` put into `region`. `key` is the key of the pivot of
// its own. The answer is REDDO2D_READ, REDDO2D_NUMBER, REDDO2D_NAME_UNKNOWN or REDDO2D_RANGE
static unsigned int texture_pivot_read(const UnityYaml *meta, unsigned int node, const char *key,
                                       const TextureRect *rect, Reddo2dAtlasRegion *region)
{
    static const char *const s_axes[2] = {"x", "y"};
    const embed_i64 alignment = texture_whole(meta, node, "alignment", 0);
    if ((alignment < 0) || (alignment > TEXTURE_ALIGNMENT_CUSTOM))
    {
        return REDDO2D_RANGE;
    }
    double share[2] = {0.0, 0.0};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (alignment != TEXTURE_ALIGNMENT_CUSTOM)
        {
            share[at] = s_alignments[alignment][at];
            continue;
        }
        const unsigned int answer = EMBED_CALL(
            unity_yaml_number, UnityYamlCfg, .yaml_read = meta,
            .node = texture_member(meta, texture_member(meta, node, key), s_axes[at]), .number_out = &share[at]);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
    }
    // the share of Unity goes up, and the pivot of the atlas goes down
    if ((statement_fixed(rect->left + (share[0] * rect->width), &region->pivot_fixed[0]) != REDDO2D_READ) ||
        (statement_fixed(rect->top + ((1.0 - share[1]) * rect->height), &region->pivot_fixed[1]) != REDDO2D_READ))
    {
        return REDDO2D_RANGE;
    }
    region->has_pivot = 1u;
    region->pivot_x = statement_fixed_whole(region->pivot_fixed[0]);
    region->pivot_y = statement_fixed_whole(region->pivot_fixed[1]);
    return REDDO2D_READ;
}

// The border of the sprite of the map `node` at its key `key` put into `region` as its split. `rect` is the rect of the
// sprite. The line of each side goes to the nearest pixel of the region, and a side of 0 stays 0. The answer is
// REDDO2D_READ, REDDO2D_NUMBER or REDDO2D_RANGE
static unsigned int texture_border_read(const UnityYaml *meta, unsigned int node, const char *key,
                                        const TextureRect *rect, Reddo2dAtlasRegion *region)
{
    // `x` is the left side, `z` the right, `w` the top and `y` the bottom, in the order of the split
    static const char *const s_sides[4] = {"x", "z", "w", "y"};
    double sides[4] = {0.0, 0.0, 0.0, 0.0};
    const unsigned int border = texture_member(meta, node, key);
    const unsigned int answer =
        (border != REDDO2D_NONE) ? texture_box_read(meta, border, s_sides, sides) : REDDO2D_READ;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the pixels from each side of the region to the same side of the rect
    const double outside[4] = {rect->left, (double)region->width - rect->left - rect->width, rect->top,
                               (double)region->height - rect->top - rect->height};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if ((sides[at] < 0.0) || (sides[at] > 32766.0))
        {
            return REDDO2D_RANGE;
        }
        // a side is from 0 to 32767, as the rect is less than a pixel inside its region
        region->split[at] = (sides[at] > 0.0) ? (embed_i32)arith_floor(sides[at] + outside[at] + 0.5) : 0;
        region->has_split = (region->split[at] != 0) ? 1u : region->has_split;
    }
    return REDDO2D_READ;
}

// The place of a sprite on the page put into `region`, and its rect in the region into `inside`. `rect` is the node of
// its rect, REDDO2D_NONE for the whole image. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN, REDDO2D_NUMBER, or
// REDDO2D_RANGE for a rect outside the image
static unsigned int texture_rect_read(const UnityTextureCfg *args, unsigned int rect, int whole, TextureRect *inside,
                                      Reddo2dAtlasRegion *region)
{
    static const char *const s_sides[4] = {"x", "y", "width", "height"};
    double box[4] = {0.0, 0.0, (double)args->width, (double)args->height};
    const unsigned int answer = whole ? REDDO2D_READ : texture_box_read(args->meta, rect, s_sides, box);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if ((box[0] < 0.0) || (box[1] < 0.0) || !(box[2] > 0.0) || !(box[3] > 0.0) ||
        ((box[0] + box[2]) > (double)args->width) || ((box[1] + box[3]) > (double)args->height))
    {
        return REDDO2D_RANGE;
    }
    // each side lies inside the image, and the cast of a place takes its whole part
    const unsigned int above = (unsigned int)arith_ceil(box[1] + box[3]);
    region->x = (unsigned int)box[0];
    region->width = (unsigned int)arith_ceil(box[0] + box[2]) - region->x;
    region->height = above - (unsigned int)box[1];
    region->y = args->height - above;
    *inside = (TextureRect){.left = box[0] - (double)region->x,
                            .top = (double)above - (box[1] + box[3]),
                            .width = box[2],
                            .height = box[3]};
    region->original_width = region->width;
    region->original_height = region->height;
    return REDDO2D_READ;
}

// The page of the texture put last in the atlas, with its filter and its repeat. The answer is REDDO2D_READ or a
// refusal of the texture
static unsigned int texture_page_put(const UnityTextureCfg *args, unsigned int importer)
{
    const UnityYaml *const meta = args->meta;
    Reddo2dAtlas *const atlas = args->atlas;
    if (atlas->pages_count >= atlas->pages_room)
    {
        return REDDO2D_TABLE_FULL;
    }
    const unsigned int settings = texture_member(meta, importer, "textureSettings");
    embed_i64 filter = texture_whole(meta, settings, "filterMode", TEXTURE_DEFAULT);
    if (filter == TEXTURE_DEFAULT)
    {
        // the default is trilinear for a texture whose smaller images fade out, and for one that Unity turns into a
        // normal map. It is bilinear for each other one
        const int trilinear =
            (texture_whole(meta, texture_member(meta, importer, "mipmaps"), "fadeOut", 0) > 0) ||
            (texture_whole(meta, texture_member(meta, importer, "bumpmap"), "convertToNormalMap", 0) > 0);
        filter = trilinear ? TEXTURE_TRILINEAR : TEXTURE_BILINEAR;
    }
    if ((filter < 0) || (filter >= TEXTURE_FILTERS))
    {
        return REDDO2D_RANGE;
    }
    // an older `.meta` has one wrap for both sides, and the default of a wrap repeats
    const embed_i64 wrap = texture_whole(meta, settings, "wrapMode", TEXTURE_DEFAULT);
    const embed_i64 wrap_across = texture_whole(meta, settings, "wrapU", wrap);
    const embed_i64 wrap_down = texture_whole(meta, settings, "wrapV", wrap);
    const int across = wrap_across <= TEXTURE_REPEAT;
    const int down = wrap_down <= TEXTURE_REPEAT;
    Reddo2dAtlasPage *const page = &atlas->pages[atlas->pages_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = page, .val = 0, .bytes = EMBED_SIZEOF(*page));
    VerbaLinea name = mmgr_line_over(page->name, EMBED_SIZEOF(page->name));
    mmgr_line_put(&name, args->page);
    (void)mmgr_line_finish(&name);
    page->width = args->width;
    page->height = args->height;
    page->format = REDDO2D_ATLAS_RGBA8888;
    page->filter_min = s_filters[filter][0];
    page->filter_mag = s_filters[filter][1];
    page->repeat = across ? (down ? REDDO2D_ATLAS_REPEAT_XY : REDDO2D_ATLAS_REPEAT_X)
                          : (down ? REDDO2D_ATLAS_REPEAT_Y : REDDO2D_ATLAS_REPEAT_NONE);
    if (!mmgr_line_ok(&name))
    {
        return REDDO2D_TEXT_LONG;
    }
    atlas->pages_count += 1u;
    if (((wrap_across > TEXTURE_CLAMP) || (wrap_down > TEXTURE_CLAMP)) && (args->noted != EMBED_NULL))
    {
        args->noted(args->context, REDDO2D_UNKNOWN, args->path, EMBED_NULL);
    }
    return REDDO2D_READ;
}

// The sprite of the map `node` put into the tables with the guid and the pixels of `sprite`. `whole` is 1 for a texture
// that is one sprite. The answer is REDDO2D_READ, or REDDO2D_TABLE_FULL. A sprite that stays out goes to the caller
static unsigned int texture_sprite_put(const UnityTextureCfg *args, unsigned int node, int whole, TextureNames *names,
                                       UnitySprite sprite)
{
    const UnityYaml *const meta = args->meta;
    Reddo2dAtlas *const atlas = args->atlas;
    const unsigned int name = whole ? REDDO2D_NONE : texture_member(meta, node, "name");
    Reddo2dAtlasRegion region;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &region, .val = 0, .bytes = EMBED_SIZEOF(region));
    region.page = atlas->pages_count - 1u;
    region.index = REDDO2D_ATLAS_NO_INDEX;
    TextureRect rect = {0};
    unsigned int answer = texture_region_named(region.name, meta, args->path, name, whole);
    answer = (answer == REDDO2D_READ)
                 ? texture_rect_read(args, texture_member(meta, node, "rect"), whole, &rect, &region)
                 : answer;
    answer = (answer == REDDO2D_READ) ? texture_pivot_read(meta, node, whole ? "spritePivot" : "pivot", &rect, &region)
                                      : answer;
    answer = (answer == REDDO2D_READ)
                 ? texture_border_read(meta, node, whole ? "spriteBorder" : "border", &rect, &region)
                 : answer;
    if (answer != REDDO2D_READ)
    {
        if (args->noted != EMBED_NULL)
        {
            args->noted(args->context, answer, args->path, region.name);
        }
        return REDDO2D_READ;
    }
    if ((atlas->regions_count >= atlas->regions_room) || (*args->sprites_count >= args->sprites_room))
    {
        return REDDO2D_TABLE_FULL;
    }
    const embed_i64 own = whole ? UNITY_SPRITE_WHOLE : texture_whole(meta, node, "internalID", 0);
    sprite.file_id = (own != 0) ? own : texture_name_found(names, name);
    sprite.region = atlas->regions_count;
    atlas->regions[atlas->regions_count] = region;
    atlas->regions_count += 1u;
    args->sprites[*args->sprites_count] = sprite;
    *args->sprites_count += 1u;
    return REDDO2D_READ;
}

unsigned int unity_texture_read(const UnityTextureCfg *args)
{
    const UnityYaml *const meta = args->meta;
    const unsigned int importer = texture_importer(meta);
    const unsigned int guid =
        (importer != REDDO2D_NONE) ? texture_member(meta, meta->documents[0].node, "guid") : REDDO2D_NONE;
    UnitySprite sprite = {.file_id = 0};
    if ((guid == REDDO2D_NONE) ||
        !EMBED_CALL(unity_project_guid_read, UnityProjectCfg, .text = meta->text + meta->nodes[guid].at,
                    .length = meta->nodes[guid].length, .guid_out = sprite.guid))
    {
        return REDDO2D_MARKUP;
    }
    double pixels = TEXTURE_PIXELS;
    (void)EMBED_CALL(unity_yaml_number, UnityYamlCfg, .yaml_read = meta,
                     .node = texture_member(meta, importer, "spritePixelsToUnits"), .number_out = &pixels);
    // a number past the greatest float has no place in the record of a sprite
    sprite.pixels = (pixels <= (double)ARITH_F32_MAX) ? (float)pixels : 0.0f;
    // the sides of a page are numbers of 32 bits with a sign
    if ((args->width == 0u) || (args->height == 0u) || (args->width > (unsigned int)0x7fffffff) ||
        (args->height > (unsigned int)0x7fffffff) || !(sprite.pixels > 0.0f))
    {
        return REDDO2D_RANGE;
    }
    unsigned int answer = texture_page_put(args, importer);
    const unsigned int count = unity_texture_counted(meta);
    if ((answer != REDDO2D_READ) || (count == 0u))
    {
        return answer;
    }
    if (texture_whole(meta, importer, "spriteMode", TEXTURE_MODE_NONE) != TEXTURE_MODE_MULTIPLE)
    {
        return texture_sprite_put(args, importer, 1, EMBED_NULL, sprite);
    }
    const unsigned int newer = texture_member(meta, importer, "internalIDToNameTable");
    TextureNames names = {.meta = meta, .table = newer, .recycled = (newer == REDDO2D_NONE)};
    names.table = names.recycled ? texture_member(meta, importer, "fileIDToRecycleName") : newer;
    unsigned int child = texture_member(meta, texture_member(meta, importer, "spriteSheet"), "sprites") + 1u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        answer = texture_sprite_put(args, child, 0, &names, sprite);
        child = meta->nodes[child].next;
    }
    return answer;
}

// the number of 4 bytes at `bytes`, the greatest first
static unsigned int texture_word(const unsigned char *bytes)
{
    return ((unsigned int)bytes[0] << 24u) | ((unsigned int)bytes[1] << 16u) | ((unsigned int)bytes[2] << 8u) |
           (unsigned int)bytes[3];
}

unsigned int unity_image_measured(const char *path, unsigned int *width, unsigned int *height)
{
    unsigned char head[TEXTURE_PNG_HEAD];
    unsigned long long got = 0ULL;
    if (!platform_file_read_at(path, 0ULL, head, EMBED_SIZEOF(head), &got))
    {
        return REDDO2D_UNREAD;
    }
    if ((got != EMBED_SIZEOF(head)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = s_png_front, .bytes = TEXTURE_PNG_FRONT) != 0))
    {
        return REDDO2D_MARKUP;
    }
    *width = texture_word(head + TEXTURE_PNG_FRONT);
    *height = texture_word(head + TEXTURE_PNG_FRONT + 4u);
    return REDDO2D_READ;
}
