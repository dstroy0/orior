// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// aseprite_draw.c: the draw of a frame of Aseprite, as the export of a sheet draws it. The cels of the frame go one
// over the other, from the lowest up, each with the blend mode and the opacity of its layer. A hidden layer and a
// reference layer do not draw.
//
// Where the header says that the blend mode and the opacity of a group count, the group draws on a raster of its own.
// That raster then goes over the one below it. A walk with the open groups on a stack does this, as a file can nest
// more groups than calls can. One cell holds the stack, the rasters of the groups and the pixels of one cel. The begin
// takes it, and thus the draw of a frame takes nothing
#include "../../base/arith/arith.h"
#include "../../codecs/inflate/inflate.h"
#include "../../platform/platform_pool.h"
#include "aseprite_internal.h"
#include "blend_mode.h"
#include "memoria_operor/memoria_operor.h"

// One byte of deflate gives 1032 bytes at the most: a match of 258 bytes takes 2 bits. The second number is for the
// first bytes of a stream
#define ASE_INFLATE_MOST 1032ULL
#define ASE_INFLATE_FIRST 1024ULL

// the bytes after the pixels of a cel, and so the room for them is never 0
#define ASE_ROOM_LEAST 8ULL

// The color `over` put on `under` by the mode `mode`, with its alpha times `share`. Both are straight 0xAARRGGBB, and
// so is the answer. The rule is that of the compositing of the W3C. A pixel whose alpha rounds to 0 is 0 whole, as the
// trim of an image counts each byte
static Color ase_over(unsigned int mode, Color under, Color over, float share)
{
    const float over_alpha = ((float)ALPHA_OF(over) / 255.0f) * share;
    if (over_alpha <= 0.0f)
    {
        return under;
    }
    if ((mode == REDDO2D_BLEND_NORMAL) && (over_alpha >= 1.0f))
    {
        return over;
    }
    const float under_alpha = (float)ALPHA_OF(under) / 255.0f;
    const float alpha = over_alpha + (under_alpha * (1.0f - over_alpha));
    const float below[3] = {(float)RED_OF(under) / 255.0f, (float)GREEN_OF(under) / 255.0f,
                            (float)BLUE_OF(under) / 255.0f};
    const float above[3] = {(float)RED_OF(over) / 255.0f, (float)GREEN_OF(over) / 255.0f,
                            (float)BLUE_OF(over) / 255.0f};
    float mixed[3];
    EMBED_CALL(reddo2d_blend.mixed, Reddo2dBlendCfg, .mode = mode, .under = below, .over = above, .made = mixed);
    unsigned int byte[3];
    for (unsigned int channel = 0u; channel < 3u; channel += 1u)
    {
        const float whole = (over_alpha * (1.0f - under_alpha) * above[channel]) +
                            (over_alpha * under_alpha * mixed[channel]) +
                            ((1.0f - over_alpha) * under_alpha * below[channel]);
        // a channel is from 0 to 1 after the bounds, and its byte from 0 to 255
        byte[channel] =
            (unsigned int)arith_round_whole_f32(arith_min_f32(arith_max_f32(0.0f, whole / alpha), 1.0f) * 255.0f);
    }
    // an alpha is from 0 to 1, and its byte from 0 to 255
    const unsigned int covered = (unsigned int)arith_round_whole_f32(alpha * 255.0f);
    return (covered != 0u) ? RGBA(byte[0], byte[1], byte[2], covered) : 0u;
}

// The mode and the share of the opacity of the layer `layer`. The background has neither, and the opacity of a layer
// counts where the header says so
static float ase_layer_share(const Aseprite *ase, const AseLayer *layer, unsigned int *mode)
{
    const int background = (layer->flags & ASE_LAYER_BACKGROUND) != 0u;
    *mode = background ? REDDO2D_BLEND_NORMAL : layer->blend;
    return (background || ((ase->flags & ASE_FILE_OPACITY) == 0u)) ? 1.0f : ((float)layer->opacity / 255.0f);
}

// the color of the pixel at `pixel` in the depth of the file. `cleared` is the index that is clear, or ASE_COLORS
static Color ase_pixel(const Aseprite *ase, const unsigned char *pixel, unsigned int cleared)
{
    if (ase->depth == 32u)
    {
        return RGBA(pixel[0], pixel[1], pixel[2], pixel[3]);
    }
    if (ase->depth == 16u)
    {
        return RGBA(pixel[0], pixel[0], pixel[0], pixel[1]);
    }
    return (pixel[0] == cleared) ? 0u : ase->palette[pixel[0]];
}

// whether the image of a cel has pixels of its own. A tilemap and a cel of a type past it have none
static int ase_cel_pixels(const AseCel *cel)
{
    return ((cel->image == ASE_CEL_RAW) || (cel->image == ASE_CEL_ZLIB)) && (cel->width != 0u) && (cel->height != 0u);
}

// the bytes of the pixels of the cel `cel` at its size
static unsigned long long ase_cel_bytes(const Aseprite *ase, const AseCel *cel)
{
    // the sides of a cel are 65535 at the most, and their product times 4 fits 64 bits
    return (unsigned long long)cel->width * cel->height * (ase->depth / 8u);
}

// the bytes that the zlib data of the cel `cel` can give, `bytes` at the most
static unsigned long long ase_cel_room(const AseCel *cel, unsigned long long bytes)
{
    const unsigned long long most = ((unsigned long long)cel->data_size * ASE_INFLATE_MOST) + ASE_INFLATE_FIRST;
    return (bytes < most) ? bytes : most;
}

// The bytes of the pixels of the zlib cel `cel` put into the room of the draw: their count. Data with a fault gives
// the bytes before the fault. `*exact` becomes 1 where the data has no fault and gives `bytes`, else 0
static unsigned long long ase_cel_inflated(const AseDraw *draw, const AseCel *cel, unsigned long long bytes, int *exact)
{
    const EngineBytesRequest request = {.in = draw->ase->bytes + cel->data_at,
                                        .in_bytes = cel->data_size,
                                        .out = draw->room,
                                        .out_capacity = ase_cel_room(cel, bytes)};
    const long long made = inflate_zlib_decode(&request);
    // the bytes of a cel are far below the most of 63 bits
    *exact = made == (long long)bytes;
    // a count that is not an error is not negative
    return (unsigned long long)((made != ENGINE_BYTES_ERROR) ? made : inflate_zlib_part(&request));
}

// The cel `cel` drawn onto `raster`, with the part of it outside the raster left out. A pixel that its data does not
// give stays clear, and the caller of the import then gets the place of the cel
static void ase_cel_drawn(const AseDraw *draw, AseCel *cel, const Raster *raster)
{
    const Aseprite *const ase = draw->ase;
    const AseLayer *const layer = &ase->layers[cel->layer];
    const unsigned int bytes_each = ase->depth / 8u;
    const unsigned char *pixels = ase->bytes + cel->data_at;
    const unsigned long long bytes = ase_cel_bytes(ase, cel);
    unsigned long long given = cel->data_size;
    int exact = given == bytes;
    if (cel->image == ASE_CEL_ZLIB)
    {
        given = ase_cel_inflated(draw, cel, bytes, &exact);
        pixels = draw->room;
    }
    if (!exact)
    {
        aseprite_cel_noted(ase, cel, REDDO2D_UNREAD);
    }
    unsigned int mode = REDDO2D_BLEND_NORMAL;
    const float share = ase_layer_share(ase, layer, &mode) * ((float)cel->opacity / 255.0f);
    const unsigned int cleared = ((layer->flags & ASE_LAYER_BACKGROUND) == 0u) ? ase->clear_index : ASE_COLORS;
    // a side of a cel and a side of a sprite are 65535 at the most, and a place is a number of 16 bits
    const embed_i32 left = (cel->x > 0) ? cel->x : 0;
    const embed_i32 top = (cel->y > 0) ? cel->y : 0;
    const embed_i32 cel_right = cel->x + (embed_i32)cel->width;
    const embed_i32 cel_bottom = cel->y + (embed_i32)cel->height;
    const embed_i32 right = (cel_right < (embed_i32)raster->width) ? cel_right : (embed_i32)raster->width;
    const embed_i32 bottom = (cel_bottom < (embed_i32)raster->height) ? cel_bottom : (embed_i32)raster->height;
    for (embed_i32 y = top; y < bottom; y += 1)
    {
        // a place inside the raster and inside the cel is not negative, and it widens to a size
        Color *const row = raster->pixels + ((embed_word)y * raster->width);
        const embed_word row_at = (embed_word)(y - cel->y) * cel->width * bytes_each;
        const unsigned long long left_bytes = (given > row_at) ? (given - row_at) : 0ULL;
        // the pixels of the row that the data gives are the width of the cel at the most
        const embed_i32 there = (left_bytes >= ((unsigned long long)cel->width * bytes_each))
                                    ? right
                                    : (cel->x + (embed_i32)(left_bytes / bytes_each));
        const embed_i32 past = (there < right) ? there : right;
        const unsigned char *const from = (left_bytes != 0ULL) ? (pixels + row_at) : pixels;
        for (embed_i32 x = left; x < past; x += 1)
        {
            const Color color = ase_pixel(ase, from + ((embed_word)(x - cel->x) * bytes_each), cleared);
            row[x] = ase_over(mode, row[x], color, share);
        }
    }
}

// the raster of the group at the depth `depth` of the stack, 1 for a group at the top
static Raster ase_group_raster(const AseDraw *draw, unsigned int depth)
{
    const Aseprite *const ase = draw->ase;
    // the rasters are in the pool, and so the place of each fits a size
    return (Raster){.width = ase->width,
                    .height = ase->height,
                    .pixels = draw->groups + ((embed_word)(depth - 1u) * ase->width * ase->height)};
}

// the raster `over` of the group `layer` put on the raster `under` with the blend mode and the opacity of the group
static void ase_group_put(const Aseprite *ase, unsigned int layer, const Raster *over, const Raster *under)
{
    unsigned int mode = REDDO2D_BLEND_NORMAL;
    const float share = ase_layer_share(ase, &ase->layers[layer], &mode);
    const embed_word count = (embed_word)over->width * over->height;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        under->pixels[at] = ase_over(mode, under->pixels[at], over->pixels[at], share);
    }
}

// The order of two items: by their group, then from the lowest up as the cels of a frame. The items at the top come
// last, as REDDO2D_NONE is past each group
static int ase_item_order(const void *left, const void *right)
{
    const AseItem *const one = (const AseItem *)left;
    const AseItem *const other = (const AseItem *)right;
    if (one->parent != other->parent)
    {
        return (one->parent < other->parent) ? -1 : 1;
    }
    if (one->order != other->order)
    {
        return (one->order < other->order) ? -1 : 1;
    }
    if (one->z != other->z)
    {
        return (one->z < other->z) ? -1 : 1;
    }
    return (one->cel < other->cel) ? -1 : ((one->cel > other->cel) ? 1 : 0);
}

// The items of the frame `frame` laid: each cel that draws, in the order of the table. Where the groups of the file
// count, each group that shows is an item too. The order of an item is then the place of its layer in its group, with
// the z-index added. A sort puts the items of one group side by side. The answer is the count of the items
static unsigned int ase_items_laid(const AseDraw *draw, const AseFrame *frame)
{
    const Aseprite *const ase = draw->ase;
    const int grouped = (ase->flags & ASE_FILE_GROUPS) != 0u;
    unsigned int count = 0u;
    for (unsigned int at = frame->cel_first; at < (frame->cel_first + frame->cels); at += 1u)
    {
        const AseCel *const cel = &ase->cels[at];
        const AseLayer *const layer = &ase->layers[cel->layer];
        if ((layer->shown == 0u) || ((layer->flags & ASE_LAYER_REFERENCE) != 0u) || !ase_cel_pixels(cel))
        {
            continue;
        }
        // the layer of a cel is a number of 16 bits, and its place in its group is not past it
        draw->items[count] = (AseItem){.parent = grouped ? layer->parent : REDDO2D_NONE,
                                       .order = (embed_i32)layer->place + cel->z,
                                       .z = cel->z,
                                       .cel = at};
        count += 1u;
    }
    if (!grouped)
    {
        return count;
    }
    for (unsigned int at = 0u; at < ase->count.layers; at += 1u)
    {
        const AseLayer *const layer = &ase->layers[at];
        if ((layer->type == ASE_LAYER_GROUP) && (layer->shown != 0u))
        {
            // a layer has 24 bytes in the file at the least, and thus its place fits 31 bits
            draw->items[count] =
                (AseItem){.parent = layer->parent, .order = (embed_i32)layer->place, .cel = REDDO2D_NONE, .group = at};
            count += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = draw->items, .bytes = EMBED_SIZEOF(AseItem),
                     .scratch = draw->scratch, .count = count, .order = ase_item_order);
    return count;
}

// the first of the `count` items whose group is `group`, by a binary search, `count` where none is there
static unsigned int ase_items_first(const AseDraw *draw, unsigned int count, unsigned int group)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = draw->items[middle].parent < group;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

unsigned int aseprite_frame_drawn(void *context, unsigned int at, Raster *raster)
{
    const AseDraw *const draw = (const AseDraw *)context;
    Aseprite *const ase = draw->ase;
    if (ase->depth == 8u)
    {
        aseprite_palette_set(ase, at);
    }
    const unsigned int count = ase_items_laid(draw, &ase->frames[at]);
    unsigned int depth = 0u;
    Raster target = *raster;
    draw->open[0] = (AseOpenGroup){.group = REDDO2D_NONE, .next = ase_items_first(draw, count, REDDO2D_NONE)};
    for (;;)
    {
        AseOpenGroup *const open = &draw->open[depth];
        const int more = (open->next < count) && (draw->items[open->next].parent == open->group);
        if (!more && (depth == 0u))
        {
            return REDDO2D_READ;
        }
        if (!more)
        {
            const Raster over = target;
            depth -= 1u;
            target = (depth == 0u) ? *raster : ase_group_raster(draw, depth);
            ase_group_put(ase, open->group, &over, &target);
            continue;
        }
        const AseItem *const item = &draw->items[open->next];
        open->next += 1u;
        if (item->cel != REDDO2D_NONE)
        {
            ase_cel_drawn(draw, &ase->cels[item->cel], &target);
            continue;
        }
        const unsigned int first = ase_items_first(draw, count, item->group);
        if ((first < count) && (draw->items[first].parent == item->group))
        {
            depth += 1u;
            draw->open[depth] = (AseOpenGroup){.group = item->group, .next = first};
            target = ase_group_raster(draw, depth);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = target.pixels, .val = 0u,
                       .bytes = (embed_word)target.width * target.height * EMBED_SIZEOF(Color));
        }
    }
}

// The most bytes of the pixels of a zlib cel. No cel takes more than its data can give
static unsigned long long ase_room_counted(const Aseprite *ase)
{
    unsigned long long room = 0ULL;
    for (unsigned int at = 0u; at < ase->count.cels; at += 1u)
    {
        const AseCel *const cel = &ase->cels[at];
        const unsigned long long bytes =
            (cel->type == ASE_CEL_ZLIB) ? ase_cel_room(cel, ase_cel_bytes(ase, cel)) : 0ULL;
        room = (bytes > room) ? bytes : room;
    }
    return room;
}

unsigned int aseprite_draw_begun(AseDraw *draw, Aseprite *ase, const CellOwner *owner)
{
    *draw = (AseDraw){.ase = ase};
    const unsigned long long room = ase_room_counted(ase);
    unsigned int items = 0u;
    for (unsigned int at = 0u; at < ase->count.frames; at += 1u)
    {
        items = (ase->frames[at].cels > items) ? ase->frames[at].cels : items;
    }
    // the groups that show, and the most groups that are open at once
    unsigned int depth = 0u;
    for (unsigned int at = 0u; ((ase->flags & ASE_FILE_GROUPS) != 0u) && (at < ase->count.layers); at += 1u)
    {
        const AseLayer *const layer = &ase->layers[at];
        const int open = (layer->type == ASE_LAYER_GROUP) && (layer->shown != 0u);
        items += open ? 1u : 0u;
        depth = (open && (layer->depth >= depth)) ? (layer->depth + 1u) : depth;
    }
    // the counts widen before the products, and the pool refuses more bytes than it has
    const unsigned long long item_bytes = (((unsigned long long)items * EMBED_SIZEOF(AseItem)) + 7ULL) & ~7ULL;
    const unsigned long long open_bytes =
        (((unsigned long long)depth + 1ULL) * EMBED_SIZEOF(AseOpenGroup) + 7ULL) & ~7ULL;
    const unsigned long long group_bytes = (unsigned long long)ase->width * ase->height * EMBED_SIZEOF(Color) * depth;
    unsigned char *const cell = (unsigned char *)g_platform_guard->temporary_buf_alloc(
        (2ULL * item_bytes) + open_bytes + group_bytes + room + ASE_ROOM_LEAST, owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    draw->cell = cell;
    draw->items = (AseItem *)(void *)cell;
    draw->scratch = (AseItem *)(void *)(cell + item_bytes);
    draw->open = (AseOpenGroup *)(void *)(cell + (2ULL * item_bytes));
    draw->groups = (Color *)(void *)(cell + (2ULL * item_bytes) + open_bytes);
    draw->room = cell + (2ULL * item_bytes) + open_bytes + group_bytes;
    return REDDO2D_READ;
}

void aseprite_draw_ended(AseDraw *draw, const CellOwner *owner)
{
    if (draw->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(draw->cell, owner);
        draw->cell = EMBED_NULL;
    }
}
