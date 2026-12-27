// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_texture_test.c: the check of the sprites of a texture of Unity. A `.meta` with one cut gives one region.
// Its place, its pivot and its border are from the top of the image, and the atlas of it reads back. A texture that is
// one sprite gives one region of the whole image, with the pivot of each alignment.
//
// The check also reads the older names of the file IDs, and the names that an atlas does not hold as they are. A sprite
// outside its image stays out alone. Each texture of the project under build/unity_samples reads with no sprite out. A
// project that is not there has no check
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/unity_internal.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of a text of the check, and of a `.meta` of the samples, at most
#define CHECK_TEXT 4096u
#define CHECK_FILE (1u << 20u)
#define CHECK_REGIONS 2048u
// the pages of an atlas of the check at most: a project of the samples has a page for each texture
#define CHECK_ATLAS_PAGES 512u

#define CHECK_HEAD "fileFormatVersion: 2\nguid: eff080ca3ace8a04d895f3147e146c55\nTextureImporter:\n"

// the texture of the plan of the import: one cut with a pivot and a border of its own
static const char s_cut[] =
    CHECK_HEAD "  internalIDToNameTable:\n"
               "  - first:\n"
               "      213: 21300000\n"
               "    second: run\n"
               "  mipmaps:\n"
               "    fadeOut: 0\n"
               "  textureSettings:\n"
               "    serializedVersion: 2\n"
               "    filterMode: 1\n"
               "    wrapU: 1\n"
               "    wrapV: 0\n"
               "  spriteMode: 2\n"
               "  alignment: 0\n"
               "  spritePivot: {x: 0.5, y: 0.5}\n"
               "  spritePixelsToUnits: 64\n"
               "  spriteSheet:\n"
               "    sprites:\n"
               "    - serializedVersion: 2\n"
               "      name: run\n"
               "      rect:\n"
               "        serializedVersion: 2\n"
               "        x: 16\n"
               "        y: 8\n"
               "        width: 16\n"
               "        height: 24\n"
               "      alignment: 9\n"
               "      pivot: {x: 0.25, y: 0.5}\n"
               "      border: {x: 1, y: 2, z: 3, w: 4}\n"
               "      internalID: -4711\n"
               "    secondaryTextures:\n"
               "    - texture: {fileID: 2800000, guid: 0123456789abcdef0123456789abcdef, type: 3}\n"
               "      name: _NormalMap\n";

static Reddo2dAtlas s_atlas;
static Reddo2dAtlas s_again;
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlasPage s_again_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasRegion s_again_regions[CHECK_REGIONS];
static UnitySprite s_sprites[CHECK_REGIONS];
static unsigned int s_sprites_count;
static UnityYaml s_meta;
static void *s_cell;
static char s_file[CHECK_FILE];
static char s_folder[PATH_MAX_LEN];

// the last sprite that stayed out, its reason, and the count of them
static unsigned int s_noted;
static unsigned int s_reason;
static char s_name[REDDO2D_CHAIN_BYTES];

static void noted(void *context, unsigned int reason, const char *path, const char *other)
{
    (void)context;
    (void)path;
    s_noted += 1u;
    s_reason = reason;
    VerbaLinea line = mmgr_line_over(s_name, EMBED_SIZEOF(s_name));
    mmgr_line_put(&line, (other != EMBED_NULL) ? other : "");
    (void)mmgr_line_finish(&line);
}

// whether two terminated texts are one
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = CHECK_TEXT);
}

// the bytes of a terminated text of the check
static unsigned int length_of(const char *text)
{
    // a text of the check is below CHECK_FILE bytes
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_FILE);
}

// the cell of the last `.meta` given back
static void meta_ended(void)
{
    if (s_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(s_cell, g_view_owner);
        s_cell = EMBED_NULL;
    }
}

// the `length` bytes at `text` read as a `.meta`: 1, or 0 where it does not read
static int meta_read(const char *text, unsigned int length)
{
    UnityYamlCounts counts = {0};
    unsigned int line = 0u;
    int read = EMBED_CALL(unity_yaml.counted, UnityYamlCfg, .text = text, .length = length, .counts_out = &counts) ==
               REDDO2D_READ;
    s_cell = read ? g_platform_guard->temporary_buf_alloc(
                        (embed_word)EMBED_CALL(unity_yaml.bytes, UnityYamlCfg, .counts = &counts), g_view_owner)
                  : EMBED_NULL;
    if (s_cell != EMBED_NULL)
    {
        EMBED_CALL(unity_yaml.laid, UnityYamlCfg, .yaml = &s_meta, .counts = &counts, .cell = s_cell);
        read = EMBED_CALL(unity_yaml.read, UnityYamlCfg, .text = text, .length = length, .yaml = &s_meta,
                          .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
    }
    return read && (s_cell != EMBED_NULL);
}

// the tables of the check made empty
static void tables_begun(void)
{
    s_atlas.pages = s_atlas_pages;
    s_atlas.pages_room = CHECK_ATLAS_PAGES;
    s_atlas.pages_count = 0u;
    s_atlas.regions = s_regions;
    s_atlas.regions_count = 0u;
    s_atlas.regions_room = CHECK_REGIONS;
    s_sprites_count = 0u;
    s_noted = 0u;
}

// the texture of the last `.meta` put into the tables, with the path `path` and an image of `width` by `height`
static unsigned int texture_put(const char *path, unsigned int width, unsigned int height)
{
    return unity_texture_read(&(UnityTextureCfg){.meta = &s_meta,
                                                 .path = path,
                                                 .page = "Assets/hero.png",
                                                 .width = width,
                                                 .height = height,
                                                 .atlas = &s_atlas,
                                                 .sprites = s_sprites,
                                                 .sprites_room = CHECK_REGIONS,
                                                 .sprites_count = &s_sprites_count,
                                                 .noted = noted});
}

// The terminated `.meta` `text` read into empty tables with the path `path` and an image of 32 by 48
static unsigned int texture_of(const char *text, const char *path)
{
    tables_begun();
    const unsigned int answer = meta_read(text, length_of(text)) ? texture_put(path, 32u, 48u) : REDDO2D_UNREAD;
    meta_ended();
    return answer;
}

// The terminated `.meta` `text` with its one text `from` as `to` in the bytes of the check
static const char *meta_with(const char *text, const char *from, const char *to)
{
    const char *const at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = length_of(text), .other = from,
                                      .other_cap = length_of(from) + 1u, .other_len = length_of(from));
    VerbaLinea line = mmgr_line_over(s_file, EMBED_SIZEOF(s_file));
    (void)mmgr_line_put_n(&line, text, (at != EMBED_NULL) ? (embed_word)(at - text) : 0u);
    mmgr_line_put(&line, to);
    mmgr_line_put(&line, (at != EMBED_NULL) ? (at + length_of(from)) : "");
    (void)mmgr_line_finish(&line);
    return s_file;
}

static void cut_checked(void)
{
    cli_check((texture_of(s_cut, "Assets/x/hero.png") == REDDO2D_READ) && (s_atlas.pages_count == 1u) &&
                  (s_atlas.regions_count == 1u) && (s_sprites_count == 1u) && (s_noted == 0u),
              "a texture with one cut is a page with one region");
    const Reddo2dAtlasPage *const page = &s_atlas.pages[0];
    cli_check(same(page->name, "Assets/hero.png") && (page->width == 32u) && (page->height == 48u) &&
                  (page->filter_min == REDDO2D_ATLAS_LINEAR) && (page->filter_mag == REDDO2D_ATLAS_LINEAR) &&
                  (page->repeat == REDDO2D_ATLAS_REPEAT_Y),
              "the page has the size of its image, its filter and its repeat");
    const Reddo2dAtlasRegion *const region = &s_regions[0];
    cli_check(same(region->name, "x/hero/run") && (region->page == 0u) && (region->x == 16u) && (region->y == 16u) &&
                  (region->width == 16u) && (region->height == 24u),
              "a rect of Unity goes from the bottom of the image to the top");
    cli_check((region->has_pivot == 1u) && (region->pivot_x == 4) && (region->pivot_y == 12) &&
                  (region->pivot_fixed[0] == (4 * 65536)) && (region->pivot_fixed[1] == (12 * 65536)),
              "a pivot of its own is a share of the sprite");
    cli_check((region->has_split == 1u) && (region->split[0] == 1) && (region->split[1] == 3) &&
                  (region->split[2] == 4) && (region->split[3] == 2),
              "a border is the split of the region: left, right, top and bottom");
    cli_check((s_sprites[0].file_id == -4711) && (s_sprites[0].region == 0u) && (s_sprites[0].pixels == 64.0f) &&
                  (s_sprites[0].guid[0] == 0xefu) && (s_sprites[0].guid[15] == 0x55u),
              "a sprite has its texture, its file ID and its pixels to a unit");
    PlatformText text;
    platform_text_begun(&text, CHECK_FILE, platform_place_g_view_owner, PLATFORM_TIER_MOVABLE);
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = &s_atlas, .text_out = &text);
    const char *const bytes = platform_text_bytes(&text);
    unsigned int line = 0u;
    s_again.pages = s_again_pages;
    s_again.pages_room = CHECK_ATLAS_PAGES;
    s_again.regions = s_again_regions;
    s_again.regions_room = CHECK_REGIONS;
    cli_check((bytes != EMBED_NULL) &&
                  same(bytes, "Assets/hero.png\nsize: 32, 48\nfilter: Linear, Linear\nrepeat: y\nx/hero/run\n"
                              "  bounds: 16, 16, 16, 24\n  split: 1, 3, 4, 2\n  pivot: 4, 12\n") &&
                  (EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = bytes,
                              .length = (unsigned int)platform_text_size(&text), .atlas = &s_again, .line_out = &line,
                              .owner = g_view_owner) == REDDO2D_READ) &&
                  (s_again.regions_count == 1u) && (s_again_regions[0].line == 5u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_again_regions[0], .other = &s_regions[0],
                              .bytes = EMBED_OFFSETOF(Reddo2dAtlasRegion, line)) == 0),
              "the atlas of the texture reads back");
    platform_text_ended(&text);
}

static void whole_checked(void)
{
    // the pivot of each alignment on an image of 32 by 48
    static const embed_i32 s_pivots[9][2] = {{16, 24}, {0, 0},  {16, 0},  {32, 0}, {0, 24},
                                             {32, 24}, {0, 48}, {16, 48}, {32, 48}};
    unsigned int right = 0u;
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        char text[CHECK_TEXT];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, CHECK_HEAD "  spriteMode: 1\n  spritePivot: {x: 0.1, y: 0.1}\n  alignment: ");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_ch(&line, '\n');
        (void)mmgr_line_finish(&line);
        right += ((texture_of(text, "Assets/hero.png") == REDDO2D_READ) && (s_atlas.regions_count == 1u) &&
                  (s_regions[0].pivot_x == s_pivots[at][0]) && (s_regions[0].pivot_y == s_pivots[at][1]))
                     ? 1u
                     : 0u;
    }
    cli_check(right == 9u, "each alignment of Unity is a pivot from the top");
    cli_check((texture_of(CHECK_HEAD "  spriteMode: 3\n  alignment: 9\n  spritePivot: {x: 0.5, y: 0.21875}\n"
                                     "  spriteBorder: {x: 0, y: 0, z: 0, w: 5}\n",
                          "Packages/own/deep.d/hero.back.png") == REDDO2D_READ) &&
                  same(s_regions[0].name, "Packages/own/deep.d/hero.back") && (s_regions[0].x == 0u) &&
                  (s_regions[0].y == 0u) && (s_regions[0].width == 32u) && (s_regions[0].height == 48u) &&
                  (s_regions[0].pivot_x == 16) && (s_regions[0].pivot_fixed[1] == 2457600) &&
                  (s_regions[0].split[2] == 5) && (s_sprites[0].file_id == 21300000) && (s_sprites[0].pixels == 100.0f),
              "a texture that is one sprite is one region of the whole image");
    cli_check((s_atlas.pages[0].filter_min == REDDO2D_ATLAS_LINEAR) &&
                  (s_atlas.pages[0].repeat == REDDO2D_ATLAS_REPEAT_XY),
              "a texture with no settings has a bilinear filter, and it repeats");
    cli_check((texture_of(CHECK_HEAD "  mipmaps:\n    fadeOut: 1\n  textureSettings:\n    filterMode: -1\n"
                                     "    wrapMode: 1\n  spriteMode: 1\n",
                          "Assets/hero.png") == REDDO2D_READ) &&
                  (s_atlas.pages[0].filter_min == REDDO2D_ATLAS_MIPMAP_LINEAR_LINEAR) &&
                  (s_atlas.pages[0].filter_mag == REDDO2D_ATLAS_LINEAR) &&
                  (s_atlas.pages[0].repeat == REDDO2D_ATLAS_REPEAT_NONE),
              "the default filter of a texture that fades out is trilinear, and one wrap goes for both sides");
    cli_check((texture_of(CHECK_HEAD "  textureSettings:\n    filterMode: 0\n    wrapU: 0\n    wrapV: 2\n"
                                     "  spriteMode: 0\n",
                          "Assets/hero.png") == REDDO2D_READ) &&
                  (s_atlas.regions_count == 0u) && (s_atlas.pages[0].filter_min == REDDO2D_ATLAS_NEAREST) &&
                  (s_atlas.pages[0].repeat == REDDO2D_ATLAS_REPEAT_X),
              "a texture that is no sprite has no region");
    cli_check((s_noted == 1u) && (s_reason == REDDO2D_UNKNOWN) && (s_name[0] == '\0'),
              "a side that repeats as a mirror goes to the caller with the path of its texture alone");
}

static void ids_checked(void)
{
    static const char s_newer[] = CHECK_HEAD "  internalIDToNameTable:\n"
                                             "  - first:\n      28: 2800000\n    second: a\n"
                                             "  - first:\n      213: 21300002\n    second: b\n"
                                             "  - first:\n      213: 21300000\n    second: a\n"
                                             "  spriteMode: 2\n  spriteSheet:\n    sprites:\n"
                                             "    - name: a\n      rect: {x: 0, y: 0, width: 1, height: 1}\n"
                                             "    - name: b\n      rect: {x: 1, y: 0, width: 1, height: 1}\n"
                                             "      internalID: 0\n"
                                             "    - name: c\n      rect: {x: 2, y: 0, width: 1, height: 1}\n";
    cli_check((texture_of(s_newer, "Assets/hero.png") == REDDO2D_READ) && (s_sprites_count == 3u) &&
                  (s_sprites[0].file_id == 21300000) && (s_sprites[1].file_id == 21300002) &&
                  (s_sprites[2].file_id == 0) && (s_regions[1].x == 1u) && (s_regions[1].y == 47u),
              "a cut with no file ID of its own takes it from the names of the texture");
    static const char s_older[] = CHECK_HEAD "  fileIDToRecycleName:\n"
                                             "    21300000: b\n    21300002: a\n"
                                             "  spriteMode: 2\n  spriteSheet:\n    sprites:\n"
                                             "    - name: a\n      rect: {x: 0, y: 0, width: 1, height: 1}\n"
                                             "    - name: b\n      rect: {x: 1, y: 0, width: 1, height: 1}\n";
    cli_check((texture_of(s_older, "Assets/hero.png") == REDDO2D_READ) && (s_sprites_count == 2u) &&
                  (s_sprites[0].file_id == 21300002) && (s_sprites[1].file_id == 21300000),
              "the older names have the file ID as their key");
}

// A rect of 4 by 3.5 pixels at 1.5, 2.25 in an image of 32 by 48. It goes from 1.5 to 5.5 across, and from 42.25 to
// 45.75 down
static void parts_checked(void)
{
    static const char s_part[] = CHECK_HEAD "  spriteMode: 2\n  spriteSheet:\n    sprites:\n"
                                            "    - name: a\n      rect: {x: 1.5, y: 2.25, width: 4, height: 3.5}\n"
                                            "      alignment: 0\n      border: {x: 1, y: 1, z: 0.4, w: 0}\n"
                                            "    - name: b\n      rect: {x: 0, y: 0, width: 0.5, height: 48}\n"
                                            "      alignment: 6\n";
    cli_check((texture_of(s_part, "Assets/hero.png") == REDDO2D_READ) && (s_atlas.regions_count == 2u) &&
                  (s_noted == 0u) && (s_regions[0].x == 1u) && (s_regions[0].width == 5u) && (s_regions[0].y == 42u) &&
                  (s_regions[0].height == 4u) && (s_regions[0].original_width == 5u) &&
                  (s_regions[0].original_height == 4u) && (s_regions[1].x == 0u) && (s_regions[1].width == 1u) &&
                  (s_regions[1].height == 48u),
              "a rect with a part of a pixel is a region of each pixel that it touches");
    cli_check((s_regions[0].pivot_fixed[0] == 163840) && (s_regions[0].pivot_x == 3) &&
                  (s_regions[0].pivot_fixed[1] == (2 * 65536)) && (s_regions[1].pivot_fixed[0] == 0) &&
                  (s_regions[1].pivot_y == 48),
              "the pivot of such a rect keeps its exact place");
    cli_check((s_regions[0].split[0] == 2) && (s_regions[0].split[1] == 1) && (s_regions[0].split[2] == 0) &&
                  (s_regions[0].split[3] == 1) && (s_regions[1].has_split == 0u),
              "each side of its border goes to the nearest pixel, and a side of 0 stays 0");
}

static void out_checked(void)
{
    static const char s_two[] = CHECK_HEAD "  spriteMode: 2\n  spriteSheet:\n    sprites:\n"
                                           "    - name: a\n      rect: {x: 0, y: 40, width: 1, height: 9}\n"
                                           "    - name: b\n      rect: {x: 1, y: 0, width: 1, height: 1}\n";
    cli_check((texture_of(s_two, "Assets/hero.png") == REDDO2D_READ) && (s_atlas.regions_count == 1u) &&
                  same(s_regions[0].name, "hero/b") && (s_noted == 1u) && (s_reason == REDDO2D_RANGE) &&
                  same(s_name, "hero/a"),
              "a sprite outside its image stays out alone");
    // the change of the texture of the plan, and the reason of its sprite
    static const struct
    {
        const char *from;
        const char *to;
        unsigned int reason;
    } s_changes[] = {{"x: 16\n", "x: 17\n", REDDO2D_RANGE},
                     {"x: 16\n", "x: -1\n", REDDO2D_RANGE},
                     {"width: 16", "width: 0", REDDO2D_RANGE},
                     {"width: 16", "width: Infinity", REDDO2D_NUMBER},
                     {"height: 24", "height: 1e9", REDDO2D_RANGE},
                     {"        y: 8\n", "", REDDO2D_NAME_UNKNOWN},
                     {"y: 2, z", "y: Infinity, z", REDDO2D_NUMBER},
                     {"y: 2, z", "y: -2, z", REDDO2D_RANGE},
                     {"alignment: 9", "alignment: 10", REDDO2D_RANGE},
                     {"x: 0.25", "x: 1e5", REDDO2D_RANGE},
                     {"x: 0.25", "x: Infinity", REDDO2D_NUMBER},
                     {"      name: run", "      other: run", REDDO2D_NAME_UNKNOWN},
                     {"      name: run", "      name: \"\\q\"", REDDO2D_MARKUP}};
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_changes) / EMBED_SIZEOF(s_changes[0]));
    unsigned int out = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        out +=
            ((texture_of(meta_with(s_cut, s_changes[at].from, s_changes[at].to), "Assets/hero.png") == REDDO2D_READ) &&
             (s_atlas.regions_count == 0u) && (s_sprites_count == 0u) && (s_noted == 1u) &&
             (s_reason == s_changes[at].reason))
                ? 1u
                : 0u;
    }
    cli_check(out == count, "each damaged sprite stays out with its reason");
    cli_check((texture_of("guid: 12\nTextureImporter:\n  spriteMode: 1\n", "Assets/a.png") == REDDO2D_MARKUP) &&
                  (texture_of("guid: eff080ca3ace8a04d895f3147e146c55\nMonoImporter:\n  spriteMode: 1\n",
                              "Assets/a.png") == REDDO2D_MARKUP) &&
                  (texture_of("", "Assets/a.png") == REDDO2D_MARKUP),
              "a `.meta` that is not of a texture is a refusal");
    cli_check(
        (texture_of(CHECK_HEAD "  spriteMode: 1\n  spritePixelsToUnits: 1e39\n", "Assets/a.png") == REDDO2D_RANGE) &&
            (s_sprites_count == 0u),
        "pixels to a unit past a float are a refusal");
    cli_check((texture_of(CHECK_HEAD "  spriteMode: 1\n  spritePixelsToUnits: 0\n", "Assets/a.png") == REDDO2D_RANGE) &&
                  (texture_of(CHECK_HEAD "  spriteMode: 1\n  textureSettings:\n    filterMode: 3\n", "Assets/a.png") ==
                   REDDO2D_RANGE),
              "pixels to a unit of 0 and a filter that is not there are a refusal");
    tables_begun();
    cli_check(meta_read(s_cut, length_of(s_cut)) && (texture_put("Assets/a.png", 0u, 48u) == REDDO2D_RANGE) &&
                  (s_atlas.pages_count == 0u),
              "an image with a side of 0 is a refusal");
    s_atlas.regions_room = 0u;
    cli_check(texture_put("Assets/a.png", 32u, 48u) == REDDO2D_TABLE_FULL, "a table with no room is a refusal");
    tables_begun();
    s_atlas.pages_room = 0u;
    cli_check((texture_put("Assets/a.png", 32u, 48u) == REDDO2D_TABLE_FULL) && (s_atlas.pages_count == 0u),
              "a page with no room is a refusal");
    meta_ended();
}

static void names_checked(void)
{
    cli_check((texture_of(meta_with(s_cut, "      name: run", "      name: \"a\\\"b\\nc: d\""), "Assets/.hero") ==
               REDDO2D_READ) &&
                  same(s_regions[0].name, ".hero/a_b_c: d"),
              "a quote and a line end in a name are `_`");
    char path[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, "Assets/");
    for (unsigned int at = 0u; at < 251u; at += 1u)
    {
        mmgr_line_ch(&line, 'a');
    }
    mmgr_line_put(&line, ".png");
    (void)mmgr_line_finish(&line);
    cli_check((texture_of(s_cut, path) == REDDO2D_READ) && (length_of(s_regions[0].name) == 255u) &&
                  (s_regions[0].name[251] == '/'),
              "a name of 255 bytes is whole");
    char other[REDDO2D_CHAIN_BYTES];
    const int long_one = texture_of(meta_with(s_cut, "      name: run", "      name: runs"), path) == REDDO2D_READ;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = other, .src = s_regions[0].name, .bytes = EMBED_SIZEOF(other));
    const int long_two = texture_of(meta_with(s_cut, "      name: run", "      name: runt"), path) == REDDO2D_READ;
    cli_check(long_one && long_two && (length_of(other) == 237u) && (other[220] == '_') && (other[219] == 'a') &&
                  (length_of(s_regions[0].name) == 237u) && !same(s_regions[0].name, other),
              "two longer names keep their first 220 bytes, and the digits of their digests keep them apart");
}

static void secondary_checked(void)
{
    unsigned char guid[UNITY_GUID_BYTES] = {0};
    cli_check(meta_read(s_cut, length_of(s_cut)) && unity_texture_secondary(&s_meta, "_NormalMap", guid) &&
                  (guid[0] == 0x01u) && (guid[15] == 0xefu) && !unity_texture_secondary(&s_meta, "_MaskTex", guid) &&
                  (unity_texture_counted(&s_meta) == 1u),
              "a secondary texture has its guid by its name");
    meta_ended();
}

// the first bytes of a PNG file of 300 by 70000
static const unsigned char s_png[] = {0x89u, 'P',   'N',   'G',   0x0du, 0x0au, 0x1au, 0x0au, 0x00u,
                                      0x00u, 0x00u, 0x0du, 'I',   'H',   'D',   'R',   0x00u, 0x00u,
                                      0x01u, 0x2cu, 0x00u, 0x01u, 0x11u, 0x70u, 0x08u};

// the first `size` bytes of the PNG file in a file of the check, with its byte `at` as `byte`, measured
static unsigned int measured(unsigned int size, unsigned int at, unsigned char byte, unsigned int *width,
                             unsigned int *height)
{
    unsigned char bytes[EMBED_SIZEOF(s_png)];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes, .src = s_png, .bytes = EMBED_SIZEOF(bytes));
    bytes[at] = byte;
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/a.png");
    (void)mmgr_line_finish(&line);
    return platform_file_written(path, bytes, size) ? unity_image_measured(path, width, height) : REDDO2D_UNWRITTEN;
}

static void image_checked(void)
{
    unsigned int width = 0u;
    unsigned int height = 0u;
    cli_check((measured(25u, 24u, 0u, &width, &height) == REDDO2D_READ) && (width == 300u) && (height == 70000u),
              "the size of a PNG file comes from its first 24 bytes");
    cli_check((measured(23u, 24u, 0u, &width, &height) == REDDO2D_MARKUP) &&
                  (measured(25u, 0u, 0u, &width, &height) == REDDO2D_MARKUP) &&
                  (measured(25u, 12u, 'i', &width, &height) == REDDO2D_MARKUP) &&
                  (measured(0u, 0u, 0u, &width, &height) == REDDO2D_MARKUP),
              "a file that is no PNG is a refusal");
    cli_check(unity_image_measured(s_folder, &width, &height) != REDDO2D_READ, "a folder has no size");
}

// whether the terminated `path` ends in `.png`
static int png_is(const char *path)
{
    const unsigned int length = length_of(path);
    return (length > 4u) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = path + length - 4u, .other = ".png", .bytes = 4u) == 0);
}

// each texture of the project of the samples put into one atlas
static void samples_checked(void)
{
    static UnityProject project;
    if (!platform_folder_is("../unity_samples/unity_2d_techdemos"))
    {
        return;
    }
    int read = EMBED_CALL(unity_project.begun, UnityProjectCfg, .project = &project,
                          .path = "../unity_samples/unity_2d_techdemos", .owner = g_view_owner) == REDDO2D_READ;
    tables_begun();
    unsigned int border = REDDO2D_NONE;
    for (unsigned int at = 0u; read && (at < project.count); at += 1u)
    {
        const char *const asset = project.paths + project.assets[at].path_at;
        char path[REDDO2D_ART_PATH];
        VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&line, project.top);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, asset);
        (void)mmgr_line_finish(&line);
        unsigned int width = 0u;
        unsigned int height = 0u;
        unsigned long long size = 0ULL;
        if (!png_is(asset))
        {
            continue;
        }
        read = unity_image_measured(path, &width, &height) == REDDO2D_READ;
        mmgr_line_put(&line, ".meta");
        (void)mmgr_line_finish(&line);
        read = read && platform_file_read(path, s_file, EMBED_SIZEOF(s_file), &size) &&
               meta_read(s_file, (unsigned int)size);
        const unsigned int first = s_sprites_count;
        const int last = same(asset, "Assets/Tilemap/Destructible/Sprites/dungeon2border.png");
        read = read && (texture_put(asset, width, height) == REDDO2D_READ) &&
               ((s_sprites_count - first) == unity_texture_counted(&s_meta));
        border = last ? first : border;
        meta_ended();
    }
    cli_check(read && (s_noted == 0u) && (s_sprites_count == s_atlas.regions_count),
              "each texture of a project of Unity reads with no sprite out");
    cli_check((border != REDDO2D_NONE) && (s_sprites_count >= (border + 4u)) &&
                  (s_sprites[border].file_id == 21300000) && (s_sprites[border + 3u].file_id == 21300006) &&
                  same(s_regions[s_sprites[border].region].name,
                       "Tilemap/Destructible/Sprites/dungeon2border/dungeon2border_0"),
              "a texture of the project has four cuts, each with its file ID");
    EMBED_CALL(unity_project.ended, UnityProjectCfg, .project = &project, .owner = g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("unity_texture", s_folder);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    cut_checked();
    whole_checked();
    ids_checked();
    parts_checked();
    out_checked();
    names_checked();
    secondary_checked();
    image_checked();
    samples_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a texture goes back");
    return cli_on_check();
}
