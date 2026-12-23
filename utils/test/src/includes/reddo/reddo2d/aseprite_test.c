// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// aseprite_test.c: the check of the import of Aseprite. A file of 355 bytes reads into its frames, its layers, its cels
// and its tag. The check cuts it at each length and damages each of its bytes, and each cell goes back. The check also
// writes files of its own for the groups, the links, the palettes, the slices, the tilesets and the user data.
//
// Each sprite of the samples under build/aseprite_samples reads too. A sample that is not there has no check
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/aseprite_internal.h"
#include "../../../ui/cli/cli_check.h"
#include "endian/endian.h"

// the bytes of a file that the check writes or reads, at most
#define CHECK_FILE 65536u

// a sprite of 2 by 2 with 2 frames, 2 layers, a tag, a raw cel, a zlib cel and a linked cel
#define TINY_BYTES 355u
static const unsigned char s_tiny[TINY_BYTES] = {
    0x63, 0x01, 0x00, 0x00, 0xe0,        0xa5, 0x02,        0x00, 0x02, 0x00,         0x02, 0x00, 0x20, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x64, [34] = 0x01, 0x01, [40] = 0x10, 0x00, 0x10, [128] = 0xbb, 0x00, 0x00, 0x00, 0xfa, 0xf1,
    0x05, 0x00, 0x64, 0x00, 0x00,        0x00, 0x05,        0x00, 0x00, 0x00,         0x19, 0x00, 0x00, 0x00, 0x04,
    0x20, 0x03, 0x00, 0x00, 0x00,        0x00, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0xff, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x61,        0x19, 0x00,        0x00, 0x00, 0x04,         0x20, 0x03, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00,        0x00, 0x01,        0x00, 0xff, 0x00,         0x00, 0x00, 0x01, 0x00, 0x62,
    0x26, 0x00, 0x00, 0x00, 0x18,        0x20, 0x01,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x00,        0x02, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x03, 0x00,        0x72, 0x75,        0x6e, 0x2a, 0x00,         0x00, 0x00, 0x05, 0x20, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00,        0xff, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x00, 0x02, 0x00, 0xc8,        0x64, 0x32,        0xff, 0xc8, 0x64,         0x32, 0xff, 0xc8, 0x64, 0x32,
    0xff, 0xc8, 0x64, 0x32, 0xff,        0x29, 0x00,        0x00, 0x00, 0x05,         0x20, 0x01, 0x00, 0x01, 0x00,
    0x00, 0x00, 0xff, 0x02, 0x00,        0x00, 0x00,        0x00, 0x00, 0x00,         0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x78, 0x01, 0x01, 0x04,        0x00, 0xfb,        0xff, 0x64, 0xc8,         0x64, 0x80, 0x05, 0x34, 0x02,
    0x11, 0x28, 0x00, 0x00, 0x00,        0xfa, 0xf1,        0x01, 0x00, 0xc8,         0x00, 0x00, 0x00, 0x01, 0x00,
    0x00, 0x00, 0x18, 0x00, 0x00,        0x00, 0x05,        0x20, 0x00, 0x00,         0x00, 0x00, 0x00, 0x00, 0xff,
    0x01, 0x00, 0x00, 0x00, 0x00,        0x00, 0x00,        0x00, 0x00, 0x00,         0x00};

// the places of the parts of the fixture that the check damages: the first chunk, the tag, and the linked cel
#define TINY_CHUNK 144u
#define TINY_TAG 210u
#define TINY_LINKED 331u
#define TINY_LINK 353u

// the bytes of the file that the check writes or reads, and their count
static unsigned char s_file[CHECK_FILE];
static unsigned int s_size;
static Aseprite s_ase;

// `width` bytes of `value`, little endian, put after the last byte of the file
static void put(unsigned int width, unsigned int value)
{
    if ((s_size + width) <= CHECK_FILE)
    {
        // a width of 1, 2 or 4 is a value of the enumeration of widths
        EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s_file + s_size, .val = value,
                   .width = (mmgr_endian_width)width);
        s_size += width;
    }
}

// `count` bytes of 0 put after the last byte of the file
static void zeros_put(unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        put(1u, 0u);
    }
}

// the text `text` put as its count of bytes and its bytes
static void text_put(const char *text)
{
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_FILE);
    put(2u, length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + s_size, .src = text, .bytes = length);
    s_size += length;
}

// a file begun with its header, with the clear index 0
static void file_begun(unsigned int frames, unsigned int width, unsigned int height, unsigned int depth,
                       unsigned int flags)
{
    s_size = 0u;
    put(4u, 0u);
    put(2u, 0xa5e0u);
    put(2u, frames);
    put(2u, width);
    put(2u, height);
    put(2u, depth);
    put(4u, flags);
    put(2u, 70u);
    zeros_put(108u);
}

// a frame of `chunks` chunks begun, with its time: its place, which the end of the frame takes
static unsigned int frame_begun(unsigned int chunks, unsigned int duration)
{
    const unsigned int start = s_size;
    put(4u, 0u);
    put(2u, 0xf1fau);
    put(2u, chunks);
    put(2u, duration);
    put(2u, 0u);
    put(4u, 0u);
    return start;
}

// a chunk begun: its place, which the end of the chunk takes
static unsigned int chunk_begun(unsigned int type)
{
    const unsigned int start = s_size;
    put(4u, 0u);
    put(2u, type);
    return start;
}

// the frame or the chunk at `start` ended: its size goes into its first bytes
static void part_ended(unsigned int start)
{
    const unsigned int end = s_size;
    s_size = start;
    put(4u, end - start);
    s_size = end;
}

static void layer_put(unsigned int flags, unsigned int type, unsigned int level, unsigned int blend,
                      unsigned int opacity, const char *name)
{
    const unsigned int start = chunk_begun(ASE_CHUNK_LAYER);
    put(2u, flags);
    put(2u, type);
    put(2u, level);
    put(4u, 0u);
    put(2u, blend);
    put(1u, opacity);
    zeros_put(3u);
    text_put(name);
    part_ended(start);
}

// the fields of a cel up to those of its type
static unsigned int cel_begun(unsigned int layer, embed_i32 x, embed_i32 y, unsigned int opacity, unsigned int type,
                              embed_i32 z)
{
    const unsigned int start = chunk_begun(ASE_CHUNK_CEL);
    put(2u, layer);
    // the low 16 bits of a number with a sign are its bytes in the file
    put(2u, (unsigned int)x & 0xffffu);
    put(2u, (unsigned int)y & 0xffffu);
    put(1u, opacity);
    put(2u, type);
    put(2u, (unsigned int)z & 0xffffu);
    zeros_put(5u);
    return start;
}

// a raw cel of one pixel of `width` bytes
static void pixel_put(unsigned int layer, embed_i32 x, embed_i32 z, unsigned int width, unsigned int pixel)
{
    const unsigned int start = cel_begun(layer, x, 0, 255u, ASE_CEL_RAW, z);
    put(2u, 1u);
    put(2u, 1u);
    put(width, pixel);
    part_ended(start);
}

static void linked_put(unsigned int layer, unsigned int frame)
{
    const unsigned int start = cel_begun(layer, 0, 0, 255u, ASE_CEL_LINKED, 0);
    put(2u, frame);
    part_ended(start);
}

// the `size` bytes at `bytes` read into s_ase, whose tables stay up to file_ended: the answer
static unsigned int file_read(const unsigned char *bytes, unsigned int size)
{
    return aseprite_read(&s_ase, bytes, size, g_view_owner);
}

static void file_ended(void)
{
    aseprite_ended(&s_ase, g_view_owner);
}

// the file of the check with the import: the answer, with the place of its byte into `at`
static unsigned int imported(unsigned int size, unsigned int *at)
{
    return EMBED_CALL(reddo2d_aseprite.imported, Reddo2dAsepriteCfg, .bytes = s_file, .length = size,
                      .owner = g_view_owner, .at_out = at);
}

// the fixture put into the file of the check with the byte `at` set to `value`, and its import
static unsigned int tiny_damaged(unsigned int at, unsigned int value, unsigned int *refused_at)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_tiny, .bytes = TINY_BYTES);
    // the check gives a value of a byte
    s_file[at] = (unsigned char)value;
    return imported(TINY_BYTES, refused_at);
}

// whether the name of `length` bytes at `at` of the file that s_ase holds is `name`
static int name_is(unsigned int at, unsigned int length, const char *name)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = CHECK_FILE) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_ase.bytes + at, .other = name, .bytes = length) == 0);
}

static void tiny_checked(void)
{
    cli_check(file_read(s_tiny, TINY_BYTES) == REDDO2D_READ, "a file of Aseprite reads");
    cli_check((s_ase.width == 2u) && (s_ase.height == 2u) && (s_ase.depth == 32u) && (s_ase.count.frames == 2u) &&
                  (s_ase.count.layers == 2u) && (s_ase.count.cels == 3u) && (s_ase.count.tags == 1u),
              "the counts of the file are its frames, its layers, its cels and its tags");
    cli_check((s_ase.frames[0].duration == 100u) && (s_ase.frames[1].duration == 200u) &&
                  (s_ase.frames[0].cel_first == 0u) && (s_ase.frames[0].cels == 2u) &&
                  (s_ase.frames[1].cel_first == 2u) && (s_ase.frames[1].cels == 1u),
              "each frame has its time and its cels");
    cli_check((s_ase.layers[0].blend == 0u) && (s_ase.layers[1].blend == 1u) && (s_ase.layers[1].opacity == 255u) &&
                  (s_ase.layers[1].shown == 1u) && (s_ase.layers[1].parent == REDDO2D_NONE) &&
                  name_is(s_ase.layers[1].name_at, s_ase.layers[1].name_length, "b"),
              "a layer has its blend mode, its opacity and its name");
    cli_check((s_ase.cels[0].type == ASE_CEL_RAW) && (s_ase.cels[0].width == 2u) && (s_ase.cels[0].data_size == 16u) &&
                  (s_ase.cels[1].type == ASE_CEL_ZLIB) && (s_ase.cels[1].width == 1u) && (s_ase.cels[1].x == 1) &&
                  (s_ase.cels[1].data_size == 15u),
              "a cel has its type, its place, its size and its bytes");
    cli_check((s_ase.cels[2].type == ASE_CEL_LINKED) && (s_ase.cels[2].link == 0u) &&
                  (s_ase.cels[2].image == ASE_CEL_RAW) && (s_ase.cels[2].width == 2u) &&
                  (s_ase.cels[2].data_at == s_ase.cels[0].data_at),
              "a linked cel has the image of the cel of its layer in the frame of its link");
    cli_check((s_ase.tags[0].from == 0u) && (s_ase.tags[0].to == 1u) && (s_ase.tags[0].direction == 2u) &&
                  (s_ase.tags[0].repeat == 0u) && name_is(s_ase.tags[0].name_at, s_ase.tags[0].name_length, "run"),
              "a tag has its frames, its direction and its name");
    file_ended();
}

static void damage_checked(void)
{
    unsigned int at = 0u;
    cli_check((tiny_damaged(0u, 0u, &at) == REDDO2D_READ) && (at == 0u),
              "the size of the file in its header has no effect");
    cli_check((tiny_damaged(4u, 0u, &at) == REDDO2D_MARKUP) && (at == 4u),
              "bytes that are not a file of Aseprite are a refusal at their number");
    cli_check((tiny_damaged(12u, 24u, &at) == REDDO2D_MARKUP) && (at == 12u), "a depth of 24 bits is a refusal");
    cli_check((tiny_damaged(132u, 0u, &at) == REDDO2D_MARKUP) && (at == 132u),
              "a frame with another number is a refusal at that number");
    cli_check((tiny_damaged(TINY_CHUNK, 5u, &at) == REDDO2D_UNREAD) && (at == TINY_CHUNK),
              "a chunk below 6 bytes is a refusal at its place");
    cli_check((tiny_damaged(TINY_CHUNK + 1u, 1u, &at) == REDDO2D_UNREAD) && (at == TINY_CHUNK),
              "a chunk past the end of its frame is a refusal at its place");
    cli_check((tiny_damaged(TINY_LINK, 9u, &at) == REDDO2D_NAME_UNKNOWN) && (at == TINY_LINKED),
              "a link to a frame that is not there is a refusal");
    cli_check((tiny_damaged(TINY_LINK, 1u, &at) == REDDO2D_NAME_UNKNOWN) && (at == TINY_LINKED),
              "a cel that links to itself is a refusal");
    cli_check((tiny_damaged(TINY_LINKED + 6u, 1u, &at) == REDDO2D_READ), "a link goes to the cel of its own layer");
    cli_check((tiny_damaged(TINY_LINKED + 6u, 2u, &at) == REDDO2D_NAME_UNKNOWN) && (at == TINY_LINKED),
              "a cel of a layer that is not there is a refusal");
    cli_check((tiny_damaged(TINY_TAG, 2u, &at) == REDDO2D_NAME_UNKNOWN) && (at == TINY_TAG),
              "a tag whose first frame is after its last frame is a refusal");
    cli_check((tiny_damaged(TINY_TAG + 2u, 2u, &at) == REDDO2D_NAME_UNKNOWN) && (at == TINY_TAG),
              "a tag with a frame that is not there is a refusal");
    cli_check((tiny_damaged(TINY_TAG - 10u, 2u, &at) == REDDO2D_UNREAD) && (at == (TINY_TAG - 16u)),
              "a count of tags past the bytes of its chunk is a refusal");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_tiny, .bytes = TINY_BYTES);
    cli_check((imported(TINY_BYTES - 1u, &at) == REDDO2D_UNREAD) && (at == 315u),
              "a frame past the end of the file is a refusal at its place");
}

// The fixture cut at each length, and each of its bytes set to four values. The count of the cells in use stays
static void cuts_checked(void)
{
    const size_t before = mmgr_owner_in_use(g_view_owner);
    unsigned int refused = 0u;
    unsigned int kept = 0u;
    unsigned int at = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_tiny, .bytes = TINY_BYTES);
    for (unsigned int size = 0u; size < TINY_BYTES; size += 1u)
    {
        refused += (imported(size, &at) != REDDO2D_READ) ? 1u : 0u;
        kept += (mmgr_owner_in_use(g_view_owner) == before) ? 1u : 0u;
    }
    cli_check((refused == TINY_BYTES) && (kept == TINY_BYTES),
              "each cut of the file is a refusal, and each cell goes back");
    static const unsigned int s_values[4] = {0x00u, 0x01u, 0x7fu, 0xffu};
    kept = 0u;
    for (unsigned int byte = 0u; byte < (4u * TINY_BYTES); byte += 1u)
    {
        (void)tiny_damaged(byte / 4u, s_values[byte % 4u], &at);
        kept += (mmgr_owner_in_use(g_view_owner) == before) ? 1u : 0u;
    }
    cli_check(kept == (4u * TINY_BYTES), "each cell goes back after damage to any byte");
}

// Three groups, one in another, with a layer in each and one hidden group. The layers after a group with a lower level
// are out of it
static void groups_checked(void)
{
    file_begun(1u, 1u, 1u, 32u, 1u);
    const unsigned int frame = frame_begun(6u, 0u);
    layer_put(1u, ASE_LAYER_GROUP, 0u, 0u, 0u, "outer");
    layer_put(1u, ASE_LAYER_GROUP, 1u, 0u, 0u, "inner");
    layer_put(1u, ASE_LAYER_IMAGE, 2u, 0u, 255u, "deep");
    layer_put(0u, ASE_LAYER_GROUP, 1u, 0u, 0u, "hidden");
    layer_put(1u, ASE_LAYER_IMAGE, 2u, 0u, 255u, "covered");
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "top");
    part_ended(frame);
    cli_check((file_read(s_file, s_size) == REDDO2D_READ) && (s_ase.frames[0].duration == 70u),
              "a frame with no time takes the speed of the header");
    const AseLayer *const layers = s_ase.layers;
    cli_check((layers[0].parent == REDDO2D_NONE) && (layers[1].parent == 0u) && (layers[2].parent == 1u) &&
                  (layers[3].parent == 0u) && (layers[4].parent == 3u) && (layers[5].parent == REDDO2D_NONE),
              "the group of a layer is the last group before it with a lower level");
    cli_check((layers[2].shown == 1u) && (layers[3].shown == 0u) && (layers[4].shown == 0u) && (layers[5].shown == 1u),
              "a layer in a hidden group does not show");
    file_ended();
    // the number of the group in the first field of its only cel
    file_begun(1u, 1u, 1u, 32u, 1u);
    const unsigned int other = frame_begun(2u, 0u);
    layer_put(1u, ASE_LAYER_GROUP, 0u, 0u, 0u, "outer");
    pixel_put(0u, 0, 0, 4u, 0xff0000ffu);
    part_ended(other);
    unsigned int at = 0u;
    cli_check(imported(s_size, &at) == REDDO2D_NAME_UNKNOWN, "a cel of a group is a refusal");
}

// Links from frame to frame, up and down, and a ring of links. The cel at the end gives its image to each
static void links_checked(void)
{
    for (unsigned int ring = 0u; ring < 2u; ring += 1u)
    {
        file_begun(4u, 1u, 1u, 32u, 1u);
        unsigned int frame = frame_begun(2u, 0u);
        layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
        linked_put(0u, 2u);
        part_ended(frame);
        frame = frame_begun(1u, 0u);
        if (ring == 0u)
        {
            pixel_put(0u, 0, 0, 4u, 0xff0000ffu);
        }
        else
        {
            linked_put(0u, 0u);
        }
        part_ended(frame);
        frame = frame_begun(1u, 0u);
        linked_put(0u, 3u);
        part_ended(frame);
        frame = frame_begun(1u, 0u);
        linked_put(0u, 1u);
        part_ended(frame);
        const unsigned int answer = file_read(s_file, s_size);
        cli_check(answer == ((ring == 0u) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN),
                  (ring == 0u) ? "a link to a link reads" : "links in a ring are a refusal");
        cli_check((ring != 0u) || ((s_ase.cels[0].image == ASE_CEL_RAW) && (s_ase.cels[0].type == ASE_CEL_LINKED) &&
                                   (s_ase.cels[0].data_at == s_ase.cels[1].data_at) &&
                                   (s_ase.cels[2].data_at == s_ase.cels[1].data_at) &&
                                   (s_ase.cels[3].data_at == s_ase.cels[1].data_at)),
                  "each link of a way has the image at its end");
        file_ended();
    }
}

// Whether the cels of four layers draw in the order of `names`, the letters of their layers from the lowest up. The cel
// of each layer has its z-index of `z`, and a layer whose bit is not in `present` has no cel
static int order_is(const embed_i32 z[4], unsigned int present, const char *names)
{
    file_begun(1u, 1u, 1u, 32u, 1u);
    unsigned int chunks = 4u;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        chunks += (present >> at) & 1u;
    }
    const unsigned int frame = frame_begun(chunks, 0u);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "layer");
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (((present >> at) & 1u) != 0u)
        {
            pixel_put(at, 0, z[at], 4u, 0xff0000ffu);
        }
    }
    part_ended(frame);
    int same = file_read(s_file, s_size) == REDDO2D_READ;
    for (unsigned int at = 0u; same && (at < s_ase.count.cels); at += 1u)
    {
        // the names of the layers are the letters from `a`
        same = s_ase.cels[at].layer == (unsigned int)(names[at] - 'a');
    }
    file_ended();
    return same;
}

// an order of the cels of four layers, as order_is takes it
typedef struct
{
    embed_i32 z[4];
    unsigned int present;
    const char *names;
} CheckOrder;

static void orders_checked(void)
{
    static const CheckOrder s_orders[] = {
        {{0, 0, 0, 0}, 15u, "abcd"},     {{1, 0, 0, 0}, 15u, "bacd"},     {{2, 0, 0, 0}, 15u, "bcad"},
        {{3, 0, 0, 0}, 15u, "bcda"},     {{4, 0, 0, 0}, 15u, "bcda"},     {{1000, 0, 0, 0}, 15u, "bcda"},
        {{0, -1, 0, 0}, 15u, "bacd"},    {{0, -2, 0, 0}, 15u, "bacd"},    {{0, -3, 0, 0}, 15u, "bacd"},
        {{0, -1000, 0, 0}, 15u, "bacd"}, {{-1, -1, -1, -1}, 15u, "abcd"}, {{2, -1, 0, -1}, 15u, "bdca"},
        {{0, 0, 0, -1}, 11u, "abd"},     {{0, 0, 0, -2}, 11u, "adb"},     {{0, 0, 0, -3}, 11u, "dab"},
    };
    unsigned int right = 0u;
    // the orders are a few rows, and so their count fits an unsigned int
    const unsigned int count = (unsigned int)(sizeof(s_orders) / sizeof(s_orders[0]));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        right += order_is(s_orders[at].z, s_orders[at].present, s_orders[at].names) ? 1u : 0u;
    }
    cli_check(right == count, "the cels of a frame stand in the order of their layers with the z-index added");
}

// one entry of a new palette, with the name `name` where it is not NULL
static void entry_put(Color color, const char *name)
{
    put(2u, (name != NULL) ? 1u : 0u);
    put(1u, RED_OF(color));
    put(1u, GREEN_OF(color));
    put(1u, BLUE_OF(color));
    put(1u, ALPHA_OF(color));
    if (name != NULL)
    {
        text_put(name);
    }
}

// an old palette chunk of two packets: the entries 1 and 2, and the entry 5 after a skip of 4 more
static void palette_old_put(unsigned int type)
{
    const unsigned int start = chunk_begun(type);
    put(2u, 2u);
    put(1u, 1u);
    put(1u, 2u);
    put(4u, 0x3f201000u);
    put(2u, 0x0000u);
    put(1u, 4u);
    put(1u, 1u);
    put(1u, 0x3fu);
    put(2u, 0x0001u);
    part_ended(start);
}

static void palettes_checked(void)
{
    file_begun(3u, 1u, 1u, 8u, 1u);
    unsigned int frame = frame_begun(2u, 0u);
    palette_old_put(ASE_CHUNK_PALETTE_OLD);
    unsigned int chunk = chunk_begun(ASE_CHUNK_PALETTE);
    put(4u, 300u);
    put(4u, 1u);
    put(4u, 2u);
    zeros_put(8u);
    entry_put(0x80112233u, "blue");
    entry_put(0xff445566u, NULL);
    part_ended(chunk);
    part_ended(frame);
    frame = frame_begun(0u, 0u);
    part_ended(frame);
    frame = frame_begun(1u, 0u);
    chunk = chunk_begun(ASE_CHUNK_PALETTE);
    put(4u, 300u);
    put(4u, 255u);
    put(4u, 256u);
    zeros_put(8u);
    entry_put(0xff778899u, NULL);
    entry_put(0xffaabbccu, NULL);
    part_ended(chunk);
    part_ended(frame);
    cli_check((file_read(s_file, s_size) == REDDO2D_READ) && (s_ase.count.palettes == 2u),
              "an old palette chunk does not count beside a new one");
    aseprite_palette_set(&s_ase, 1u);
    cli_check((s_ase.palette[0] == 0xff000000u) && (s_ase.palette[1] == 0x80112233u) &&
                  (s_ase.palette[2] == 0xff445566u) && (s_ase.palette[5] == 0xff000000u) &&
                  (s_ase.palette[255] == 0xff000000u),
              "a palette holds the entries of its chunk, and each other entry is opaque black");
    aseprite_palette_set(&s_ase, 2u);
    cli_check((s_ase.palette[1] == 0x80112233u) && (s_ase.palette[255] == 0xff778899u),
              "a palette chunk of a later frame changes its entries alone, and an entry past 255 has no place");
    aseprite_palette_set(&s_ase, 0u);
    cli_check(s_ase.palette[255] == 0xff000000u, "a frame before a palette chunk does not have its entries");
    file_ended();
    static const unsigned int s_types[2] = {ASE_CHUNK_PALETTE_OLD, ASE_CHUNK_PALETTE_64};
    static const Color s_colors[2][3] = {{0xff001020u, 0xff3f0000u, 0xff3f0100u},
                                         {0xff004182u, 0xffff0000u, 0xffff0400u}};
    for (unsigned int type = 0u; type < 2u; type += 1u)
    {
        file_begun(1u, 1u, 1u, 8u, 1u);
        frame = frame_begun(1u, 0u);
        palette_old_put(s_types[type]);
        part_ended(frame);
        const unsigned int answer = file_read(s_file, s_size);
        aseprite_palette_set(&s_ase, 0u);
        cli_check((answer == REDDO2D_READ) && (s_ase.palette[1] == s_colors[type][0]) &&
                      (s_ase.palette[2] == s_colors[type][1]) && (s_ase.palette[5] == s_colors[type][2]),
                  (type == 0u) ? "an old palette chunk has channels up to 255, and its skips add up"
                               : "an old palette chunk of 64 levels has channels up to 63");
        file_ended();
    }
    file_begun(1u, 1u, 1u, 8u, 1u);
    frame = frame_begun(1u, 0u);
    chunk = chunk_begun(ASE_CHUNK_PALETTE);
    put(4u, 256u);
    put(4u, 0u);
    put(4u, 0xffffffffu);
    zeros_put(8u);
    entry_put(0xff778899u, NULL);
    part_ended(chunk);
    part_ended(frame);
    unsigned int at = 0u;
    cli_check((imported(s_size, &at) == REDDO2D_UNREAD) && (at == s_size),
              "a palette with more entries than its bytes is a refusal at the end of the chunk");
}

// a slice with a center and a pivot, a tileset with its tiles, and the user data of each kind of chunk
static void records_checked(void)
{
    file_begun(1u, 1u, 1u, 32u, 1u);
    const unsigned int frame = frame_begun(9u, 0u);
    unsigned int chunk = chunk_begun(ASE_CHUNK_USER_DATA);
    put(4u, 0u);
    part_ended(chunk);
    chunk = chunk_begun(ASE_CHUNK_TILESET);
    put(4u, 7u);
    put(4u, ASE_TILESET_EXTERNAL | ASE_TILESET_INSIDE);
    put(4u, 3u);
    put(2u, 16u);
    put(2u, 8u);
    put(2u, 0xffffu);
    zeros_put(14u);
    text_put("ground");
    put(4u, 11u);
    put(4u, 12u);
    put(4u, 5u);
    zeros_put(5u);
    part_ended(chunk);
    const unsigned int layer = s_size;
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    chunk = chunk_begun(ASE_CHUNK_USER_DATA);
    put(4u, 0u);
    part_ended(chunk);
    const unsigned int cel = s_size;
    pixel_put(0u, 0, 0, 4u, 0xff0000ffu);
    chunk = chunk_begun(ASE_CHUNK_CEL_EXTRA);
    zeros_put(36u);
    part_ended(chunk);
    chunk = chunk_begun(ASE_CHUNK_USER_DATA);
    put(4u, 0u);
    part_ended(chunk);
    chunk = chunk_begun(ASE_CHUNK_SLICE);
    put(4u, 2u);
    put(4u, ASE_SLICE_CENTER | ASE_SLICE_PIVOT);
    put(4u, 0u);
    text_put("box");
    for (unsigned int number = 0u; number < 22u; number += 1u)
    {
        put(4u, (number == 1u) ? 0xfffffffeu : number);
    }
    part_ended(chunk);
    chunk = chunk_begun(0x3000u);
    put(2u, 0xabcdu);
    part_ended(chunk);
    part_ended(frame);
    cli_check(file_read(s_file, s_size) == REDDO2D_READ, "a file with each kind of chunk reads");
    const AseTileset *const tileset = &s_ase.tilesets[0];
    cli_check((s_ase.count.tilesets == 1u) && (tileset->id == 7u) && (tileset->tiles == 3u) &&
                  (tileset->width == 16u) && (tileset->height == 8u) && (tileset->base == -1) &&
                  (tileset->file_id == 11u) && (tileset->file_tileset == 12u) && (tileset->data_size == 5u) &&
                  name_is(tileset->name_at, tileset->name_length, "ground"),
              "a tileset has its id, its tiles, its name, its external file and its data");
    const AseSliceKey *const keys = s_ase.slice_keys;
    cli_check((s_ase.count.slices == 1u) && (s_ase.count.slice_keys == 2u) && (s_ase.slices[0].keys == 2u) &&
                  (keys[0].frame == 0u) && (keys[0].box[0] == -2) && (keys[0].box[3] == 4) &&
                  (keys[0].center[0] == 5) && (keys[0].pivot[1] == 10) && (keys[1].frame == 11u) &&
                  (keys[1].pivot[1] == 21),
              "a slice has its keys, each with its box, its center and its pivot");
    const AseChunk *const chunks = s_ase.chunks;
    cli_check((s_ase.count.chunks == 5u) && (chunks[0].of == 0u) && (chunks[1].of == layer) && (chunks[2].of == cel) &&
                  (chunks[2].type == ASE_CHUNK_CEL_EXTRA) && (chunks[3].of == cel),
              "a user data belongs to the layer or the cel before it, and to the sprite where none is");
    cli_check((chunks[4].type == 0x3000u) && (chunks[4].size == 2u) && (s_file[chunks[4].at] == 0xcdu),
              "a chunk of another type keeps its place and its size");
    file_ended();
    // the second count of the chunk of the slice, past its bytes
    file_begun(1u, 1u, 1u, 32u, 1u);
    const unsigned int other = frame_begun(1u, 0u);
    chunk = chunk_begun(ASE_CHUNK_SLICE);
    put(4u, 0xffffffffu);
    put(4u, 0u);
    put(4u, 0u);
    text_put("box");
    part_ended(chunk);
    part_ended(other);
    unsigned int at = 0u;
    cli_check((imported(s_size, &at) == REDDO2D_UNREAD) && (at == chunk),
              "a count of keys past the bytes of its chunk is a refusal");
}

// A sprite of the samples: its file, and the counts of its frames, its layers, its cels and its tags
typedef struct
{
    const char *file;
    unsigned int frames;
    unsigned int layers;
    unsigned int cels;
    unsigned int tags;
} CheckSample;

static const CheckSample s_samples[] = {
    {"1empty3.aseprite", 3u, 2u, 4u, 2u},      {"2f-index-3x3.aseprite", 2u, 1u, 2u, 0u},
    {"abcd.aseprite", 1u, 4u, 4u, 0u},         {"bg-index-3.aseprite", 1u, 2u, 2u, 0u},
    {"groups2.aseprite", 1u, 6u, 4u, 0u},      {"groups3abc.aseprite", 1u, 12u, 9u, 0u},
    {"link.aseprite", 2u, 3u, 6u, 1u},         {"point2frames.aseprite", 2u, 1u, 2u, 0u},
    {"point4frames.aseprite", 4u, 2u, 6u, 0u}, {"tags3.aseprite", 12u, 3u, 28u, 3u},
};

// the sample `file` read into the file of the check: 1, or 0 where it is not there
static int sample_read(const char *file)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, "../aseprite_samples/");
    mmgr_line_put(&line, file);
    (void)mmgr_line_finish(&line);
    unsigned long long size = 0ULL;
    const int read = platform_file_read(path, s_file, sizeof(s_file), &size);
    // a sample is a few hundred bytes
    s_size = (unsigned int)size;
    return read;
}

static void samples_checked(void)
{
    // the samples are a few rows, and so their count fits an unsigned int
    for (unsigned int at = 0u; at < (unsigned int)(sizeof(s_samples) / sizeof(s_samples[0])); at += 1u)
    {
        const CheckSample *const sample = &s_samples[at];
        if (!sample_read(sample->file))
        {
            continue;
        }
        const unsigned int answer = file_read(s_file, s_size);
        cli_check((answer == REDDO2D_READ) && (s_ase.count.frames == sample->frames) &&
                      (s_ase.count.layers == sample->layers) && (s_ase.count.cels == sample->cels) &&
                      (s_ase.count.tags == sample->tags),
                  sample->file);
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = sample->file, .cap = PATH_MAX_LEN, .other = "groups2",
                       .other_len = 7u))
        {
            unsigned int hidden = 0u;
            for (unsigned int layer = 0u; layer < s_ase.count.layers; layer += 1u)
            {
                const AseLayer *const record = &s_ase.layers[layer];
                hidden += ((record->shown == 0u) && name_is(record->name_at, record->name_length, "gun")) ? 1u : 0u;
                hidden += ((record->shown == 0u) || (record->type == ASE_LAYER_GROUP)) ? 0u : 16u;
            }
            cli_check(hidden == 49u, "the layer gun of the sample is hidden, and the three other layers show");
        }
        file_ended();
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const size_t before = mmgr_owner_in_use(g_view_owner);
    tiny_checked();
    damage_checked();
    cuts_checked();
    groups_checked();
    links_checked();
    orders_checked();
    palettes_checked();
    records_checked();
    samples_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of an import goes back");
    return cli_on_check();
}
