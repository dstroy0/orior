// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import_test.c: the check of the import of a PSD file. The check makes each file with layers of one color, imports
// it, and reads the text and the PNG files that come out. The bake then draws the skeleton, and its setup pose has the
// pixels of the PSD
#include "../../../../../../includes/formats/psd/psd_read.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../../../includes/reddo/reddo2d/png_art.h"
#include "../../../../../../includes/reddo/reddo2d/psd_import.h"
#include "../../../../../../includes/reddo/reddo2d/sheet.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton_line.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_ROOM (1u << 18u)
#define CHECK_SIDE 16u

static unsigned char s_file[CHECK_ROOM];
static unsigned long long s_size;
static char s_root[PATH_MAX_LEN];
static char s_text[CHECK_ROOM];
static char s_layer[REDDO2D_CHAIN_BYTES];
static Reddo2dPsdSettings s_settings;
static unsigned int s_written;
static unsigned int s_kept;
static unsigned int s_read;

// a layer of the check: its name after its mark, its place, its size, its color, its opacity and its blend. The marks
// are those of psd_layers_test.c. A name after `#` begins a group with a mask, which keeps the 4 columns at the left.
// The byte after `@` is the source of a smart object, and that after `%` is one in the block of older files
#define CHECK_MASK 4u
typedef struct
{
    const char *name;
    int left;
    int top;
    unsigned int width;
    unsigned int height;
    unsigned int color;
    unsigned int opacity;
    const char *blend;
} CheckLayer;

static void word_put(unsigned int value)
{
    s_size += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = s_file + s_size, .val = value, .width = MMGR_ENDIAN_32);
}

static void half_put(unsigned int value)
{
    s_size += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = s_file + s_size, .val = value, .width = MMGR_ENDIAN_16);
}

static void bytes_put(const void *bytes, embed_word count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + s_size, .src = bytes, .bytes = count);
    s_size += count;
}

static void length_ended(unsigned long long at)
{
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = s_file + at, .val = s_size - at - 4ULL,
                     .width = MMGR_ENDIAN_32);
}

static void record_put(const CheckLayer *layer)
{
    static const unsigned int s_channels[4] = {0xffffu, 0u, 1u, 2u};
    const char mark = layer->name[0];
    const int marked = (mark == '>') || (mark == '<') || (mark == '-') || (mark == '^') || (mark == '#');
    const int masked = mark == '#';
    const int smart = (mark == '@') || (mark == '%');
    const char *const name = layer->name + (smart ? 2u : (marked ? 1u : 0u));
    // Explicit casts keep the bits of a side below 0
    word_put((unsigned int)layer->top);
    word_put((unsigned int)layer->left);
    word_put((unsigned int)layer->top + layer->height);
    word_put((unsigned int)layer->left + layer->width);
    half_put(masked ? 5u : 4u);
    for (unsigned int channel = 0u; channel < 4u; channel += 1u)
    {
        half_put(s_channels[channel]);
        word_put(2u + (layer->width * layer->height));
    }
    if (masked)
    {
        half_put(0xfffeu);
        word_put(2u + (CHECK_MASK * CHECK_MASK));
    }
    bytes_put("8BIM", 4u);
    bytes_put((layer->blend != EMBED_NULL) ? layer->blend : "norm", 4u);
    const unsigned int opacity = (layer->opacity != 0u) ? layer->opacity : 255u;
    word_put((opacity * 0x01000000u) | ((mark == '^') ? 0x00010000u : 0u) | ((mark == '-') ? 0x00000200u : 0u));
    const unsigned long long extra = s_size;
    word_put(0u);
    word_put(masked ? 20u : 0u);
    if (masked)
    {
        word_put(0u);
        word_put(0u);
        word_put(CHECK_MASK);
        word_put(CHECK_MASK);
        word_put(0u);
    }
    word_put(0u);
    word_put(0u);
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = 256u);
    bytes_put("8BIMluni", 8u);
    word_put(4u + (2u * length));
    word_put(length);
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        // Explicit cast reads a byte with no sign
        half_put((unsigned char)name[at]);
    }
    if ((mark == '>') || (mark == '<') || masked)
    {
        bytes_put("8BIMlsct", 8u);
        word_put(4u);
        word_put((mark == '<') ? 3u : 1u);
    }
    if (mark == '@')
    {
        bytes_put("8BIMSoLd", 8u);
        word_put(50u);
        bytes_put("soLD\0\0\0\4\0\0\0\x10\0\0\0\1\0\0\0\0\0\0null\0\0\0\1\0\0\0\0IdntTEXT\0\0\0\2\0", 47u);
        bytes_put(layer->name + 1u, 1u);
        half_put(0u);
    }
    if (mark == '%')
    {
        bytes_put("8BIMPlLd", 8u);
        word_put(10u);
        bytes_put("plcL\0\0\0\3\1", 9u);
        bytes_put(layer->name + 1u, 1u);
    }
    length_ended(extra);
}

// a file of `width` by `height` with the `count` layers at `layers`, from the top down
static void file_made(unsigned int width, unsigned int height, const CheckLayer *layers, unsigned int count)
{
    s_size = 0ULL;
    bytes_put("8BPS\0\1\0\0\0\0\0\0\0\4", 14u);
    word_put(height);
    word_put(width);
    half_put(8u);
    half_put(3u);
    word_put(0u);
    word_put(0u);
    const unsigned long long section = s_size;
    word_put(0u);
    const unsigned long long own = s_size;
    word_put(0u);
    half_put(count);
    for (unsigned int left = count; left != 0u; left -= 1u)
    {
        record_put(&layers[left - 1u]);
    }
    for (unsigned int left = count; left != 0u; left -= 1u)
    {
        const CheckLayer *const layer = &layers[left - 1u];
        for (unsigned int channel = 0u; channel < 4u; channel += 1u)
        {
            const unsigned int byte = (layer->color >> (24u - (8u * channel))) & 0xffu;
            half_put(0u);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = s_file + s_size, .val = byte,
                       .bytes = layer->width * layer->height);
            s_size += layer->width * layer->height;
        }
        if (layer->name[0] == '#')
        {
            half_put(0u);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = s_file + s_size, .val = 0xffu, .bytes = CHECK_MASK * CHECK_MASK);
            s_size += CHECK_MASK * CHECK_MASK;
        }
    }
    length_ended(own);
    length_ended(section);
}
#define FILE_MADE(width_, height_, ...)                                                                                \
    file_made((width_), (height_), (const CheckLayer[]){__VA_ARGS__},                                                  \
              EMBED_SIZEOF(((const CheckLayer[]){__VA_ARGS__})) / EMBED_SIZEOF(CheckLayer))

// the path `name` in the folder of the check, whole
static const char *path_of(const char *name)
{
    static char s_path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(s_path, EMBED_SIZEOF(s_path));
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return s_path;
}

// The skeleton that takes the import and its text, EMBED_NULL for a new skeleton. Then come the two ends of the lines
// that change
static const Reddo2dSkeleton *s_into;
static const char *s_into_text;
static unsigned int s_places[2];
// the path of the file in the statement of the skeleton, EMBED_NULL for no statement
static const char *s_source;

// the file of the check imported as the skeleton `hero`, with its text into s_text. The answer of the import
static unsigned int file_imported(void)
{
    PlatformText text;
    Reddo2dImportRecord record;
    platform_text_begun(&text, REDDO2D_FILE_BYTES, platform_place_g_view_owner, PLATFORM_TIER_MOVABLE);
    unsigned int answer =
        EMBED_CALL(reddo2d_import_record.begun, Reddo2dImportRecordCfg, .record = &record, .folder = s_root,
                   .name = "hero", .kind = "psd", .source = "hero.psd", .bytes = s_file, .size = s_size,
                   .owner = g_view_owner, .text_place = platform_place_g_view_owner);
    cli_check(answer == REDDO2D_READ, "the record of the import begins");
    answer = EMBED_CALL(reddo2d_psd_import.made, Reddo2dPsdImportCfg, .bytes = s_file, .size = s_size, .name = "hero",
                        .images = "./images/", .settings_read = &s_settings, .text_out = &text, .record = &record,
                        .owner = g_view_owner, .read_out = &s_read, .layer_out = s_layer, .written_out = &s_written,
                        .kept_out = &s_kept, .skeleton_read = s_into, .text = s_into_text,
                        .length = (s_into != EMBED_NULL)
                                      ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_into_text, .cap = CHECK_ROOM)
                                      : 0ULL,
                        .places_out = s_places, .source = s_source);
    cli_check(EMBED_CALL(reddo2d_import_record.ended, Reddo2dImportRecordCfg, .record = &record,
                         .path = (answer == REDDO2D_READ) ? path_of("hero.import") : EMBED_NULL,
                         .owner = g_view_owner) == REDDO2D_READ,
              "the record of the import ends");
    const char *const bytes = platform_text_bytes(&text);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_text, .src = (bytes != EMBED_NULL) ? bytes : "",
               .cap = EMBED_SIZEOF(s_text));
    platform_text_ended(&text);
    return answer;
}

static int text_has(const char *part)
{
    const int has = EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_text, .cap = EMBED_SIZEOF(s_text), .other = part,
                               .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = 4096u));
    if (!has)
    {
        cli_check(0, part);
    }
    return has;
}

// 1 where the PNG file `name` of the check is `width` by `height`, and has the color `color` at `x`, `y`
static int image_is(const char *name, unsigned int width, unsigned int height, unsigned int x, unsigned int y,
                    Color color)
{
    static unsigned char s_png[CHECK_ROOM];
    unsigned long long size = 0ULL;
    Raster raster = {0};
    if (!platform_file_read(path_of(name), s_png, EMBED_SIZEOF(s_png), &size) ||
        (EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = s_png, .size = size, .raster_out = &raster,
                    .owner = g_view_owner) != REDDO2D_READ))
    {
        return 0;
    }
    const Color own = raster.pixels[((embed_word)y * raster.width) + x];
    const int same = (raster.width == width) && (raster.height == height) && (own == color);
    g_platform_guard->buf_release(raster.pixels, g_view_owner);
    return same;
}

// the settings of the checks: no padding, so that each image has the size of its layer
static void settings_begun(void)
{
    EMBED_CALL(reddo2d_psd_import.begun, Reddo2dPsdImportCfg, .settings = &s_settings);
    s_settings.pad = 0u;
}

static void plain_checked(void)
{
    settings_begun();
    FILE_MADE(40u, 20u, {"head", 2, 4, 8, 6, 0xffff0000u, 0, EMBED_NULL},
              {"glow", 30, 10, 20, 4, 0x8000ff00u, 0, "lddg"}, {"-notes", 0, 0, 4, 4, 0xffffffffu, 0, EMBED_NULL},
              {"none", 0, 0, 0, 0, 0u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && (s_written == 2u) && (s_kept == 0u), "a file of layers imports");
    cli_check(text_has("skeleton hero\nx -20\ny -10\nsize 40 20\nfps 30\nimages ./images/\nbone root\n") &&
                  text_has("slot root.glow attachment glow blend additive\nslot root.head attachment head\n"
                           "skin default\n") &&
                  text_has("attachment root.head.head region x -14 y -3 width 8 height 6\n") &&
                  text_has("attachment root.glow.glow region x 15 y 2 width 10 height 4\nattachment root.head"),
              "each layer is a region at its place from the middle, in the order that they draw");
    cli_check(image_is("images/head.png", 8u, 6u, 3u, 3u, 0xffff0000u) &&
                  image_is("images/glow.png", 10u, 4u, 0u, 0u, 0x8000ff00u),
              "an image has the pixels of its layer, and none outside of the file");
    s_settings.pad = 2u;
    s_settings.scale = 0.5f;
    cli_check((file_imported() == REDDO2D_READ) && text_has("size 20 10\n") &&
                  text_has("head region x -7 y -1.5 width 8 height 7\n") &&
                  image_is("images/head.png", 8u, 7u, 1u, 1u, 0u) &&
                  image_is("images/head.png", 8u, 7u, 2u, 2u, 0xffff0000u),
              "the scale and the padding of the import change each image");
    settings_begun();
    s_settings.trim = 0u;
    cli_check((file_imported() == REDDO2D_READ) && text_has("head region x 0 y 0 width 40 height 20\n") &&
                  image_is("images/head.png", 40u, 20u, 2u, 4u, 0xffff0000u),
              "with no trim, each image has the size of the file");
}

static void tagged_checked(void)
{
    settings_begun();
    FILE_MADE(40u, 40u, {">body [bone]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"chest", 10, 10, 10, 10, 0xff0000ffu, 0, EMBED_NULL},
              {">arm [bone] [slot:arm]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {">[skin:blue]", 0, 0, 0, 0, 0u, 0, EMBED_NULL}, {"hand", 30, 20, 4, 4, 0xff0000ffu, 0, EMBED_NULL},
              {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL}, {">[skin:red]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"hand", 30, 20, 4, 8, 0xffff0000u, 0, EMBED_NULL}, {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL}, {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"cross [origin]", 0, 0, 20, 20, 0xffffffffu, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && (s_written == 3u) && text_has("x -10\ny -10\n") &&
                  text_has("bone root\nbone root.body x 5 y 5\nbone root.body.arm x 17 y 7\n") &&
                  text_has("slot root.body.arm.arm attachment hand\nslot root.body.chest attachment chest\n"),
              "a bone stands at the middle of its first image, and the origin is that of its layer");
    cli_check(text_has("skin default\nattachment root.body.chest.chest region x 0 y 0 width 10 height 10\nend\n") &&
                  text_has("skin red\nattachment root.body.arm.arm.hand region path red/hand x 0 y 2 width 4 height "
                           "8\nend\n") &&
                  text_has("skin blue\nattachment root.body.arm.arm.hand region path blue/hand x 0 y 0 width 4 "
                           "height 4\nend\n"),
              "each skin has its image of the placeholder");
}

static void changed_checked(void)
{
    settings_begun();
    FILE_MADE(40u, 40u, {"wide [rotate:90]", 0, 0, 12, 4, 0xff112233u, 0, EMBED_NULL},
              {"small [scale:0.5] [slot:a]", 20, 20, 8, 8, 0xff445566u, 0, EMBED_NULL},
              {"face [mesh]", 0, 20, 8, 4, 0xff778899u, 0, EMBED_NULL},
              {"mask [mesh:face]", 0, 20, 8, 4, 0xff0a0b0cu, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) &&
                  text_has("wide region x -14 y -18 rotation -90 width 4 height 12\n") &&
                  image_is("images/wide.png", 4u, 12u, 0u, 0u, 0xff112233u) &&
                  image_is("images/wide.png", 4u, 12u, 3u, 11u, 0xff112233u),
              "a turned image takes its turn back on the skeleton");
    cli_check(text_has("small region x 4 y 4 scaleX 2 scaleY 2 width 4 height 4\n") &&
                  image_is("images/small.png", 4u, 4u, 1u, 1u, 0xff445566u),
              "a scaled image keeps its size on the skeleton");
    cli_check(text_has("attachment root.face.face mesh width 8 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 "
                       "0 2 3\nvertices -20 0 -12 0 -12 4 -20 4\nend\n") &&
                  text_has("attachment root.mask.mask linkedmesh parent face skin default slot root.face width 8 "
                           "height 4\n"),
              "a mesh has the corners of its image, and a linked mesh has its mesh");
}

static void merged_checked(void)
{
    settings_begun();
    // half of blue over red. The clip multiplies the whole color, and the alpha of the layer stays
    FILE_MADE(20u, 20u, {"^shade", 0, 0, 20, 5, 0xff808080u, 0, "mul "},
              {"base", 0, 0, 10, 10, 0x80ff4000u, 0, EMBED_NULL}, {">face [merge]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"eye", 12, 12, 2, 2, 0xff0000ffu, 128, EMBED_NULL}, {"skin", 10, 10, 6, 6, 0xffff0000u, 0, EMBED_NULL},
              {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && (s_written == 2u) &&
                  image_is("images/face.png", 6u, 6u, 0u, 0u, 0xffff0000u) &&
                  image_is("images/face.png", 6u, 6u, 2u, 2u, 0xff7f0080u),
              "the layers of a merge draw into one image, with their opacity");
    cli_check(image_is("images/base.png", 10u, 10u, 0u, 9u, 0x80ff4000u) &&
                  image_is("images/base.png", 10u, 10u, 0u, 0u, 0x80802000u),
              "a clip draws on the color of its layer and keeps the alpha of the layer");
    FILE_MADE(20u, 20u, {"dirt [overlay]", 0, 0, 20, 2, 0xff00ff00u, 0, EMBED_NULL},
              {"a", 0, 0, 4, 4, 0xffff0000u, 0, EMBED_NULL}, {"b", 10, 0, 4, 4, 0x40ff0000u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && image_is("images/a.png", 4u, 4u, 0u, 0u, 0xff00ff00u) &&
                  image_is("images/a.png", 4u, 4u, 0u, 3u, 0xffff0000u) &&
                  image_is("images/b.png", 4u, 4u, 0u, 1u, 0x4000ff00u),
              "an overlay draws onto each image under it, inside its pixels");
}

// the mask of a group cuts each layer in it, also inside a group of its own
static void masks_checked(void)
{
    settings_begun();
    FILE_MADE(20u, 20u, {"#shown", 0, 0, 0, 0, 0u, 0, EMBED_NULL}, {">", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"cut", 2, 2, 8, 8, 0xffff0000u, 0, EMBED_NULL}, {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"gone", 10, 10, 4, 4, 0xffff0000u, 0, EMBED_NULL}, {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"free", 2, 2, 8, 8, 0xff00ff00u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && (s_written == 2u) &&
                  image_is("images/cut.png", 2u, 2u, 1u, 1u, 0xffff0000u) &&
                  image_is("images/free.png", 8u, 8u, 7u, 7u, 0xff00ff00u),
              "a mask of a group cuts its layers, and a layer with no pixel left has no image");
}

// The skeleton `text` with the file of the check imported into it, whole into s_text. 1 where both read
static int file_merged(const char *text, unsigned int replaces)
{
    static char s_whole[CHECK_ROOM];
    Reddo2dSkeletonCounts counts;
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    // the text of the check is short, and fits an unsigned int
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_ROOM);
    if (EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                   .counts_out = &counts) != REDDO2D_READ)
    {
        return 0;
    }
    const unsigned long long bytes = EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    void *const cell = g_platform_guard->temporary_buf_alloc((embed_word)bytes, g_view_owner);
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
    int whole = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                           .skeleton = &skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
    s_into = &skeleton;
    s_into_text = text;
    s_settings.replace = replaces;
    whole = whole && (file_imported() == REDDO2D_READ);
    s_into = EMBED_NULL;
    g_platform_guard->buf_release(cell, g_view_owner);
    // the lines between the two places go out, and those of the import come in
    const char *const end = text + length;
    const char *from[2] = {end, end};
    for (unsigned int at = 0u; whole && (at < 2u); at += 1u)
    {
        from[at] = (s_places[at] != 0u) ? EMBED_CALL(reddo2d_skeleton_line.passed, Reddo2dSkeletonLineCfg, .text = text,
                                                     .end = end, .lines = s_places[at] - 1u)
                                        : end;
    }
    VerbaLinea out = mmgr_line_over(s_whole, EMBED_SIZEOF(s_whole));
    mmgr_line_put_n(&out, text, (embed_word)(from[0] - text));
    mmgr_line_put(&out, s_text);
    mmgr_line_put_n(&out, from[1], (embed_word)(end - from[1]));
    whole = whole && (mmgr_line_finish(&out) != 0u);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_text, .src = s_whole, .cap = EMBED_SIZEOF(s_text));
    return whole;
}

// 1 where s_text is the terminated `text`
static int text_is(const char *text)
{
    const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_text, .other = text, .cap = EMBED_SIZEOF(s_text));
    if (!same)
    {
        cli_check(0, s_text);
    }
    return same;
}

// the import into a skeleton that is there
static void merges_checked(void)
{
    static const char s_hero[] = "skeleton hero\nsize 40 40\nimages ./images/\nbone root\n"
                                 "bone root.arm x 10 rotation 90 scaleX 2 scaleY 2\n; a word of a person\n"
                                 "slot root.arm.hand attachment hand\nslot root.body attachment body\n"
                                 "skin default\nattachment root.arm.hand.hand region x 9 y 9 width 1 height 1\n"
                                 "attachment root.body.body mesh width 4 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n"
                                 "triangles 0 1 2 0 2 3\nvertices 0 0 4 0 4 4 0 4\nend\nend\n"
                                 "animation wave\ntime 0\nroot.arm.rotate(deg 5)\nend\n";
    settings_begun();
    FILE_MADE(40u, 40u, {"hat [bone]", 18, 2, 4, 4, 0xffff0000u, 0, EMBED_NULL},
              {">[skin:red]", 0, 0, 0, 0, 0u, 0, EMBED_NULL}, {"hand", 28, 23, 4, 2, 0xffff0000u, 0, EMBED_NULL},
              {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL}, {"body", 16, 16, 8, 8, 0xff00ff00u, 0, EMBED_NULL},
              {">arm [bone] [slot:hand]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"hand", 28, 23, 4, 2, 0xff0000ffu, 0, EMBED_NULL}, {"thumb", 28, 23, 4, 2, 0xff0000ffu, 0, EMBED_NULL},
              {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL});
    cli_check(file_merged(s_hero, 0u) &&
                  text_is("skeleton hero\nsize 40 40\nimages ./images/\nbone root\n"
                          "bone root.arm x 10 rotation 90 scaleX 2 scaleY 2\nbone root.hat x 0 y -16\n"
                          "; a word of a person\nslot root.arm.hand attachment hand\n"
                          "slot root.body attachment body\nslot root.hat.hat attachment hat\n"
                          "skin default\nattachment root.arm.hand.hand region x 9 y 9 width 1 height 1\n"
                          "attachment root.body.body mesh width 4 height 4 hull 4\nuvs 0 0 1 0 1 1 0 1\n"
                          "triangles 0 1 2 0 2 3\nvertices 0 0 4 0 4 4 0 4\nend\n"
                          "attachment root.arm.hand.thumb region x 2 y 0 rotation -90 scaleX 0.5 scaleY 0.5 width 4 "
                          "height 2\nattachment root.hat.hat.hat region x 0 y 0 width 4 height 4\nend\n"
                          "skin red\nattachment root.arm.hand.hand region path red/hand x 2 y 0 rotation -90 "
                          "scaleX 0.5 scaleY 0.5 width 4 height 2\nend\n"
                          "animation wave\ntime 0\nroot.arm.rotate(deg 5)\nend\n"),
              "a skeleton gets what it does not have, through the turn and the scale of its bones, and keeps the rest");
    cli_check(file_merged(s_hero, 1u) &&
                  text_has("attachment root.arm.hand.hand region x 2 y 0 rotation -90 scaleX 0.5 scaleY 0.5 width 4 "
                           "height 2\nattachment root.body.body region x 0 y 0 width 8 height 8\nattachment "
                           "root.arm.hand.thumb") &&
                  text_has("bone root.arm x 10 rotation 90 scaleX 2 scaleY 2\n"),
              "with Replace, each new attachment takes the place of the old one, and the bones stay");
    static char s_once[CHECK_ROOM];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_once, .src = s_text, .cap = EMBED_SIZEOF(s_once));
    cli_check(file_merged(s_once, 0u) && text_is(s_once) && (s_places[0] == 0u) && (s_places[1] == 0u),
              "a second import with Ignore changes nothing");
    cli_check(file_merged(s_once, 1u) && text_is(s_once), "a second import with Replace gives the same text");
    FILE_MADE(40u, 40u, {">arm [bone]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"arm", 18, 18, 4, 4, 0xffff0000u, 0, EMBED_NULL}, {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"arm [slot] [path:low]", 18, 18, 4, 4, 0xffff0000u, 0, EMBED_NULL});
    cli_check(file_imported() == REDDO2D_TWICE, "one placeholder of one slot twice is a refusal here too");
    FILE_MADE(40u, 40u, {">leg [bone]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"foot", 18, 18, 4, 4, 0xffff0000u, 0, EMBED_NULL}, {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"leg", 18, 18, 4, 4, 0xffff0000u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) &&
                  text_has("slot root.leg2 attachment leg\nslot root.leg.foot attachment foot\n") &&
                  text_has("attachment root.leg2.leg region"),
              "a slot with the chain of a bone takes the first number that is free");
    cli_check(file_merged("skeleton bare\nsize 4 4\nbone root", 0u) &&
                  text_is("skeleton bare\nsize 4 4\nimages ./images/\nbone root\nbone root.leg x 0 y 0\n"
                          "slot root.leg2 attachment leg\nslot root.leg.foot attachment foot\nskin default\n"
                          "attachment root.leg2.leg region x 0 y 0 width 4 height 4\n"
                          "attachment root.leg.foot.foot region x 0 y 0 width 4 height 4\nend\n"),
              "a skeleton with no images and no skin gets both, after a last line with no end");
}

// the statement of the PSD file that the import gives the skeleton
static void sources_checked(void)
{
    static char s_first[CHECK_ROOM];
    static char s_full[CHECK_ROOM];
    s_source = "art/the hero.psd";
    settings_begun();
    s_settings.pad = 1u;
    FILE_MADE(20u, 20u, {"a", 8, 8, 4, 4, 0xffff0000u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && text_has("images ./images/\npsd \"art/the hero.psd\"\nbone root\n"),
              "a new skeleton names its PSD file, with no setting that has its default");
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_first, .src = s_text, .cap = EMBED_SIZEOF(s_first));
    cli_check(file_merged(s_first, 0u) && text_is(s_first), "the same import again leaves the statement");
    s_settings.scale = 0.3f;
    s_settings.pad = 0u;
    s_settings.trim = 0u;
    s_settings.hidden = 0u;
    s_settings.clears = 1u;
    static const char s_settled[] =
        "psd \"art/the hero.psd\" scale 0.3 pad 0 trim false hidden true delete true replace true\nbone root\n";
    cli_check(file_merged(s_first, 1u) && text_has(s_settled),
              "an import with other settings puts them into the statement of its file");
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_first, .src = s_text, .cap = EMBED_SIZEOF(s_first));
    cli_check(file_merged(s_first, 1u) && text_is(s_first), "those settings read back as they are");
    s_source = "other.psd";
    settings_begun();
    s_settings.pad = 1u;
    cli_check(file_merged(s_first, 0u) && text_has("replace true\npsd other.psd\nbone root\n"),
              "another file has a statement of its own");
    VerbaLinea out = mmgr_line_over(s_full, EMBED_SIZEOF(s_full));
    mmgr_line_put(&out, "skeleton full\n");
    for (unsigned int at = 0u; at < REDDO2D_PSDS; at += 1u)
    {
        mmgr_line_put(&out, "psd ");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_put(&out, ".psd\n");
    }
    mmgr_line_put(&out, "bone root\n");
    cli_check((mmgr_line_finish(&out) != 0u) && !file_merged(s_full, 0u) && text_is(s_full),
              "a skeleton with no room for a record refuses the import, and its text stays");
    s_source = EMBED_NULL;
}

static void refusals_checked(void)
{
    settings_begun();
    FILE_MADE(20u, 20u, {"a", 0, 0, 4, 4, 0xffff0000u, 0, EMBED_NULL}, {"a", 8, 0, 4, 4, 0xffff0000u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_TWICE) && (s_text[0] == '\0') &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_layer, .other = "a", .cap = EMBED_SIZEOF(s_layer)),
              "two layers of one name are a refusal, which names the layer");
    FILE_MADE(20u, 20u, {"a [mesh:none]", 0, 0, 4, 4, 0xffff0000u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_NAME_UNKNOWN) && (s_text[0] == '\0'),
              "a linked mesh of no mesh is a refusal, and no text stays");
    FILE_MADE(20u, 20u, {"a [path:/../../out]", 0, 0, 4, 4, 0xffff0000u, 0, EMBED_NULL});
    unsigned long long size = 0ULL;
    cli_check((file_imported() == REDDO2D_UNKNOWN) && !platform_file_size(path_of("../out.png"), &size),
              "a path that leaves the folder of the import is a refusal");
    s_file[23] = 16u;
    cli_check((file_imported() == REDDO2D_UNREAD) && (s_read == PSD_READ_DEPTH), "a depth of 16 bits is a refusal");
    s_size = 30ULL;
    s_file[23] = 8u;
    cli_check((file_imported() == REDDO2D_MARKUP) && (s_read == PSD_READ_DAMAGED), "a file that ends early is too");
}

// the smart objects that share an image, and those that do not
static void smart_checked(void)
{
    settings_begun();
    unsigned long long size = 0ULL;
    FILE_MADE(40u, 40u, {"@1leaf", 0, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"@1twig", 8, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL}, {"@2stem", 16, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"@1wide", 0, 8, 6, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"@1own [path:kept]", 8, 8, 4, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"plain", 16, 8, 4, 4, 0xff00ff00u, 0, EMBED_NULL}, {"%3old", 0, 16, 4, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"%3older", 8, 16, 4, 4, 0xff00ff00u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && (s_written == 6u) &&
                  text_has("attachment root.leaf.leaf region path twig x -18 y -18 width 4 height 4\n") &&
                  text_has("attachment root.twig.twig region x -10 y -18 width 4 height 4\n") &&
                  text_has("attachment root.old.old region path older x -18 y -2 width 4 height 4\n") &&
                  !platform_file_size(path_of("images/leaf.png"), &size) &&
                  !platform_file_size(path_of("images/old.png"), &size),
              "a smart object with the source and the pixels of one under it takes its image");
    cli_check(platform_file_size(path_of("images/stem.png"), &size) &&
                  platform_file_size(path_of("images/wide.png"), &size) &&
                  platform_file_size(path_of("images/kept.png"), &size) &&
                  platform_file_size(path_of("images/plain.png"), &size),
              "another source, other pixels, a path of its own and a plain layer each have an image");
    FILE_MADE(20u, 20u, {"@1leaf", 0, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"@1twig", 8, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL});
    cli_check(file_merged("skeleton hero\nimages ./images/\nbone root\nslot root.leaf attachment leaf\nskin default\n"
                          "attachment root.leaf.leaf region width 4 height 4\nend\n",
                          0u) &&
                  text_has("attachment root.leaf.leaf region width 4 height 4\n") &&
                  platform_file_size(path_of("images/leaf.png"), &size),
              "an image that the open skeleton uses keeps its own file");
}

// an image that a person changed stays, and one of the last import goes over itself
static void again_checked(void)
{
    settings_begun();
    FILE_MADE(20u, 20u, {"own", 0, 0, 4, 4, 0xffff0000u, 0, EMBED_NULL},
              {"new", 8, 0, 4, 4, 0xff0000ffu, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && (s_written == 2u), "the first import writes both images");
    cli_check(platform_file_written(path_of("images/own.png"), "mine", 4u), "a person changes one");
    FILE_MADE(20u, 20u, {"own", 0, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"new", 8, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL});
    unsigned long long size = 0ULL;
    cli_check((file_imported() == REDDO2D_READ) && (s_written == 1u) && (s_kept == 1u) &&
                  platform_file_size(path_of("images/own.png"), &size) && (size == 4ULL) &&
                  image_is("images/new.png", 4u, 4u, 0u, 0u, 0xff00ff00u),
              "the next import writes the other one alone");
    s_settings.clears = 1u;
    FILE_MADE(20u, 20u, {"last", 0, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && !platform_file_size(path_of("images/new.png"), &size) &&
                  platform_file_size(path_of("images/own.png"), &size) &&
                  platform_file_size(path_of("images/last.png"), &size),
              "with the delete, an image that no layer gives goes, and that of a person stays");
    FILE_MADE(20u, 20u, {"a [path:/deep/one/a]", 0, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL},
              {"b [path:/deep/b]", 8, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && platform_folder_is(path_of("images/deep/one")),
              "an import makes the folders of its images");
    FILE_MADE(20u, 20u, {"b [path:/deep/b]", 8, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && !platform_folder_is(path_of("images/deep/one")) &&
                  platform_file_size(path_of("images/deep/b.png"), &size),
              "a folder that the delete empties goes, and one with an image stays");
    FILE_MADE(20u, 20u, {"last", 0, 0, 4, 4, 0xff00ff00u, 0, EMBED_NULL});
    cli_check((file_imported() == REDDO2D_READ) && !platform_folder_is(path_of("images/deep")) &&
                  platform_folder_is(path_of("images")),
              "the folder of the images stays while it has one");
}

static void page_passed(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    (void)raster;
}

// the text of the import read by the bake, with the images on the disk
static void baked_checked(void)
{
    static Reddo2dSheet s_sheet;
    unsigned int line = 0u;
    unsigned int step = 0u;
    settings_begun();
    FILE_MADE(CHECK_SIDE, CHECK_SIDE, {">b c [bone]", 0, 0, 0, 0, 0u, 0, EMBED_NULL},
              {"red [rotate:30] [scale:2]", 2, 2, 4, 4, 0xffff0000u, 0, EMBED_NULL},
              {"m (x) [mesh] [rotate:-90]", 8, 2, 4, 2, 0xff00ff00u, 0, EMBED_NULL},
              {"l [mesh:m (x)] [skin:s t]", 8, 2, 4, 2, 0xff0000ffu, 0, EMBED_NULL},
              {"<", 0, 0, 0, 0, 0u, 0, EMBED_NULL});
    cli_check(file_imported() == REDDO2D_READ, "a file with each kind of attachment imports");
    // the text ends inside its room, and its length fits an unsigned int
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_text, .cap = EMBED_SIZEOF(s_text));
    const unsigned int answer = EMBED_CALL(
        reddo2d_sheet.made, Reddo2dSheetCfg, .text = s_text, .length = length, .folder = s_root, .page_side = 256u,
        .page_put = page_passed, .sheet = &s_sheet, .owner = g_view_owner, .line_out = &line, .step_out = &step);
    cli_check(answer == REDDO2D_READ, "the bake reads the skeleton of the import and its images");
    if (answer != REDDO2D_READ)
    {
        cli_check(0, s_text);
        cli_check(0, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer));
    }
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("psd_import", s_root);
    plain_checked();
    tagged_checked();
    changed_checked();
    merged_checked();
    masks_checked();
    merges_checked();
    sources_checked();
    refusals_checked();
    smart_checked();
    again_checked();
    // the bake reads each image of its folder
    cli_check_folder("psd_import_bake", s_root);
    baked_checked();
    return cli_on_check();
}
