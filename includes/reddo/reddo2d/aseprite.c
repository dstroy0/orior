// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// aseprite.c: the read of a file of Aseprite into its tables. One walk over the frames and their chunks counts each
// kind of record. One take holds every table at its count, and a second walk fills them. The end of a walk is the end
// of the part that holds it, and each read of a number tests it. Thus no size in the file moves a read past its bytes.
//
// The cels sort twice after the fill. The order of frame and layer finds the cel at the end of each link, by a binary
// search. The order of the draw comes last, and the cels of a frame then stand side by side
#include "../../platform/platform_pool.h"
#include "aseprite_internal.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the numbers that begin a file and a frame, and the bytes of their heads
#define ASE_MAGIC 0xa5e0u
#define ASE_FRAME_MAGIC 0xf1fau
#define ASE_HEADER 128u
#define ASE_FRAME_HEADER 16u
#define ASE_CHUNK_HEADER 6u

// The place of the depth in the header. Then the least bytes of a tag and of a key of a slice. Then the bytes of the
// center and of the pivot, which the flags of a slice add to each key
#define ASE_DEPTH_AT 12u
#define ASE_TAG_LEAST 19u
#define ASE_KEY_LEAST 20u
#define ASE_KEY_CENTER 16u
#define ASE_KEY_PIVOT 8u

// the tables of a file, in one cell
#define ASE_TABLES 9u

// A chunk of a frame: its frame, its type, its place in the file, and a walk over its data
typedef struct
{
    unsigned int frame;
    unsigned int type;
    unsigned int at;
    AseWalk walk;
} AseChunkRead;

// The records of the tables that a walk has. `palettes_old` counts the old palette chunks, which count in a file with
// no new one alone. `tops` counts the layers that are in no group. `of` is the chunk that the next user data belongs
// to, and `cel` is the last cel
typedef struct
{
    AseCounts count;
    unsigned int palettes_old;
    unsigned int tops;
    unsigned int of;
    unsigned int cel;
} AseRecords;

// the work of a walk for each chunk, with a refusal that ends the walk
typedef unsigned int (*AseChunkTaken)(Aseprite *ase, AseRecords *records, AseChunkRead *chunk);

// the refusal `answer` at the byte `at` of the file
static unsigned int ase_refused(Aseprite *ase, unsigned int at, unsigned int answer)
{
    ase->at = at;
    return answer;
}

// The number of `width` bytes at the place of the walk, little endian, 0 where it passes the end
static embed_u32 ase_number(AseWalk *walk, unsigned int width)
{
    if ((walk->failed != 0u) || (width > (walk->end - walk->at)))
    {
        walk->failed = 1u;
        return 0u;
    }
    // a width of 1, 2 or 4 is a value of the enumeration of widths, and 4 bytes read as 32 bits
    const embed_u32 number = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk->bytes + walk->at,
                                                   .width = (mmgr_endian_width)width);
    walk->at += width;
    return number;
}

// the number of 2 bytes with a sign at the place of the walk
static embed_i32 ase_short(AseWalk *walk)
{
    // the 16 bits of the number read as a number with a sign, which widens
    return (embed_i32)(embed_i16)ase_number(walk, 2u);
}

// the walk moved past `count` bytes, which it must have
static void ase_passed(AseWalk *walk, unsigned int count)
{
    if ((walk->failed != 0u) || (count > (walk->end - walk->at)))
    {
        walk->failed = 1u;
        return;
    }
    walk->at += count;
}

// the place and the length of the text at the place of the walk, and the walk past it
static void ase_text(AseWalk *walk, unsigned int *text_at, unsigned int *length)
{
    *length = ase_number(walk, 2u);
    *text_at = walk->at;
    ase_passed(walk, *length);
}

// the bytes of a table of `count` records of `size` bytes, whole words of 8 bytes
static unsigned long long ase_table_bytes(unsigned int count, unsigned long long size)
{
    // the count widens before the product, which cannot wrap
    return (((unsigned long long)count * size) + 7ULL) & ~7ULL;
}

// The tables of `ase` laid in one cell of the temporary tier at its counts, each record 0. The answer is REDDO2D_READ
// or REDDO2D_NO_CELL
static unsigned int ase_tables_laid(Aseprite *ase, const CellOwner *owner)
{
    const AseCounts *const count = &ase->count;
    const unsigned long long bytes[ASE_TABLES] = {ase_table_bytes(count->frames, EMBED_SIZEOF(AseFrame)),
                                                  ase_table_bytes(count->layers, EMBED_SIZEOF(AseLayer)),
                                                  ase_table_bytes(count->cels, EMBED_SIZEOF(AseCel)),
                                                  ase_table_bytes(count->tags, EMBED_SIZEOF(AseTag)),
                                                  ase_table_bytes(count->slices, EMBED_SIZEOF(AseSlice)),
                                                  ase_table_bytes(count->slice_keys, EMBED_SIZEOF(AseSliceKey)),
                                                  ase_table_bytes(count->tilesets, EMBED_SIZEOF(AseTileset)),
                                                  ase_table_bytes(count->palettes, EMBED_SIZEOF(AsePalette)),
                                                  ase_table_bytes(count->chunks, EMBED_SIZEOF(AseChunk))};
    unsigned long long whole = 8ULL;
    for (unsigned int at = 0u; at < ASE_TABLES; at += 1u)
    {
        whole += bytes[at];
    }
    unsigned char *place = (unsigned char *)g_platform_guard->temporary_buf_alloc(whole, owner);
    if (place == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = place, .val = 0, .bytes = whole);
    ase->cell = place;
    void *tables[ASE_TABLES];
    for (unsigned int at = 0u; at < ASE_TABLES; at += 1u)
    {
        tables[at] = place;
        place += bytes[at];
    }
    ase->frames = (AseFrame *)tables[0];
    ase->layers = (AseLayer *)tables[1];
    ase->cels = (AseCel *)tables[2];
    ase->tags = (AseTag *)tables[3];
    ase->slices = (AseSlice *)tables[4];
    ase->slice_keys = (AseSliceKey *)tables[5];
    ase->tilesets = (AseTileset *)tables[6];
    ase->palettes = (AsePalette *)tables[7];
    ase->chunks = (AseChunk *)tables[8];
    return REDDO2D_READ;
}

// The header read into `ase`. The answer is REDDO2D_READ, REDDO2D_UNREAD for fewer bytes, or REDDO2D_MARKUP
static unsigned int ase_header_read(Aseprite *ase)
{
    AseWalk walk = {.bytes = ase->bytes, .end = ase->length};
    // the size of the file in its header has no use here, as the call gives the length of the bytes
    ase_passed(&walk, 4u);
    const unsigned int magic = ase_number(&walk, 2u);
    if ((walk.failed == 0u) && (magic != ASE_MAGIC))
    {
        return ase_refused(ase, walk.at - 2u, REDDO2D_MARKUP);
    }
    ase->count.frames = ase_number(&walk, 2u);
    ase->width = ase_number(&walk, 2u);
    ase->height = ase_number(&walk, 2u);
    ase->depth = ase_number(&walk, 2u);
    ase->flags = ase_number(&walk, 4u);
    ase->speed = ase_number(&walk, 2u);
    ase_passed(&walk, 8u);
    ase->clear_index = ase_number(&walk, 1u);
    if ((walk.failed != 0u) || (ase->length < ASE_HEADER))
    {
        return ase_refused(ase, walk.at, REDDO2D_UNREAD);
    }
    const int known = (ase->depth == 8u) || (ase->depth == 16u) || (ase->depth == 32u);
    return known ? REDDO2D_READ : ase_refused(ase, ASE_DEPTH_AT, REDDO2D_MARKUP);
}

// The chunks of the frame `frame` given to `taken`, one after the other. `walk` stands after the header of the frame
// and ends with it. The answer is REDDO2D_READ, a refusal of `taken`, or REDDO2D_UNREAD for a chunk past the frame
static unsigned int ase_chunks_walked(Aseprite *ase, AseRecords *records, AseChunkTaken taken, AseWalk *walk,
                                      unsigned int frame, unsigned int chunks)
{
    for (unsigned int at = 0u; at < chunks; at += 1u)
    {
        const unsigned int start = walk->at;
        const unsigned int size = ase_number(walk, 4u);
        const unsigned int type = ase_number(walk, 2u);
        if ((walk->failed != 0u) || (size < ASE_CHUNK_HEADER) || (size > (walk->end - start)))
        {
            return ase_refused(ase, start, REDDO2D_UNREAD);
        }
        AseChunkRead chunk = {
            .frame = frame,
            .type = type,
            .at = start,
            .walk = {.bytes = walk->bytes, .end = start + size, .at = walk->at},
        };
        const unsigned int answer = taken(ase, records, &chunk);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        walk->at = start + size;
    }
    return REDDO2D_READ;
}

// Each chunk of each frame given to `taken`. Where the tables are there, the time of each frame goes into its record.
// The answer is REDDO2D_READ, or a refusal of `taken`. It is REDDO2D_MARKUP for a frame that does not begin with its
// number, and REDDO2D_UNREAD for a frame past the file
static unsigned int ase_frames_walked(Aseprite *ase, AseRecords *records, AseChunkTaken taken)
{
    AseWalk walk = {.bytes = ase->bytes, .end = ase->length, .at = ASE_HEADER};
    for (unsigned int frame = 0u; frame < ase->count.frames; frame += 1u)
    {
        const unsigned int start = walk.at;
        const unsigned int size = ase_number(&walk, 4u);
        const unsigned int magic = ase_number(&walk, 2u);
        if ((walk.failed == 0u) && (magic != ASE_FRAME_MAGIC))
        {
            return ase_refused(ase, walk.at - 2u, REDDO2D_MARKUP);
        }
        const unsigned int chunks_old = ase_number(&walk, 2u);
        const unsigned int duration = ase_number(&walk, 2u);
        ase_passed(&walk, 2u);
        const unsigned int chunks = ase_number(&walk, 4u);
        if ((walk.failed != 0u) || (size < ASE_FRAME_HEADER) || (size > (walk.end - start)))
        {
            return ase_refused(ase, start, REDDO2D_UNREAD);
        }
        if (ase->frames != EMBED_NULL)
        {
            ase->frames[frame].duration = (duration != 0u) ? duration : ase->speed;
        }
        AseWalk inside = {.bytes = walk.bytes, .end = start + size, .at = walk.at};
        const unsigned int answer =
            ase_chunks_walked(ase, records, taken, &inside, frame, (chunks != 0u) ? chunks : chunks_old);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        walk.at = start + size;
    }
    return REDDO2D_READ;
}

// The records of the chunk counted. A count in the chunk must fit its bytes at the least size of each record. The
// answer is REDDO2D_READ or REDDO2D_UNREAD
static unsigned int ase_chunk_counted(Aseprite *ase, AseRecords *records, AseChunkRead *chunk)
{
    AseCounts *const count = &records->count;
    AseWalk *const walk = &chunk->walk;
    switch (chunk->type)
    {
    case ASE_CHUNK_LAYER:
        count->layers += 1u;
        break;
    case ASE_CHUNK_CEL:
        count->cels += 1u;
        break;
    case ASE_CHUNK_TILESET:
        count->tilesets += 1u;
        break;
    case ASE_CHUNK_PALETTE:
        count->palettes += 1u;
        break;
    case ASE_CHUNK_PALETTE_OLD:
    case ASE_CHUNK_PALETTE_64:
        records->palettes_old += 1u;
        break;
    case ASE_CHUNK_TAGS: {
        const unsigned int tags = ase_number(walk, 2u);
        if ((walk->failed != 0u) || (tags > ((walk->end - walk->at) / ASE_TAG_LEAST)))
        {
            return ase_refused(ase, chunk->at, REDDO2D_UNREAD);
        }
        count->tags += tags;
        break;
    }
    case ASE_CHUNK_SLICE: {
        const unsigned int keys = ase_number(walk, 4u);
        const unsigned int flags = ase_number(walk, 4u);
        const unsigned int least = ASE_KEY_LEAST + (((flags & ASE_SLICE_CENTER) != 0u) ? ASE_KEY_CENTER : 0u) +
                                   (((flags & ASE_SLICE_PIVOT) != 0u) ? ASE_KEY_PIVOT : 0u);
        if ((walk->failed != 0u) || (keys > ((walk->end - walk->at) / least)))
        {
            return ase_refused(ase, chunk->at, REDDO2D_UNREAD);
        }
        count->slices += 1u;
        count->slice_keys += keys;
        break;
    }
    default:
        count->chunks += 1u;
        break;
    }
    return REDDO2D_READ;
}

// The layer of the chunk put into its table. Its group is the nearest group before it with a lower level, as the layers
// of a group follow it
static void ase_layer_filled(Aseprite *ase, AseRecords *records, AseWalk *walk)
{
    AseLayer *const layer = &ase->layers[records->count.layers];
    layer->flags = ase_number(walk, 2u);
    layer->type = ase_number(walk, 2u);
    layer->level = ase_number(walk, 2u);
    ase_passed(walk, 4u);
    layer->blend = ase_number(walk, 2u);
    layer->opacity = ase_number(walk, 1u);
    ase_passed(walk, 3u);
    ase_text(walk, &layer->name_at, &layer->name_length);
    layer->tileset = (layer->type == ASE_LAYER_TILEMAP) ? ase_number(walk, 4u) : 0u;
    unsigned int parent = (records->count.layers != 0u) ? (records->count.layers - 1u) : REDDO2D_NONE;
    while ((parent != REDDO2D_NONE) &&
           ((ase->layers[parent].level >= layer->level) || (ase->layers[parent].type != ASE_LAYER_GROUP)))
    {
        parent = ase->layers[parent].parent;
    }
    layer->parent = parent;
    AseLayer *const group = (parent == REDDO2D_NONE) ? EMBED_NULL : &ase->layers[parent];
    const unsigned int above = (group == EMBED_NULL) ? 1u : group->shown;
    layer->shown = ((layer->flags & ASE_LAYER_VISIBLE) != 0u) ? above : 0u;
    layer->depth = (group == EMBED_NULL) ? 0u : (group->depth + 1u);
    layer->place = (group == EMBED_NULL) ? records->tops : group->children;
    records->tops += (group == EMBED_NULL) ? 1u : 0u;
    if (group != EMBED_NULL)
    {
        group->children += 1u;
    }
    records->count.layers += 1u;
}

// The cel of the chunk put into its table. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN for a layer or a frame
// of a link that is not there
static unsigned int ase_cel_filled(Aseprite *ase, AseRecords *records, AseChunkRead *chunk)
{
    AseWalk *const walk = &chunk->walk;
    AseCel *const cel = &ase->cels[records->count.cels];
    cel->frame = chunk->frame;
    cel->at = chunk->at;
    cel->layer = ase_number(walk, 2u);
    cel->x = ase_short(walk);
    cel->y = ase_short(walk);
    cel->opacity = ase_number(walk, 1u);
    cel->type = ase_number(walk, 2u);
    cel->z = ase_short(walk);
    ase_passed(walk, 5u);
    cel->image = cel->type;
    if (cel->type == ASE_CEL_LINKED)
    {
        cel->link = ase_number(walk, 2u);
    }
    if ((cel->type == ASE_CEL_RAW) || (cel->type == ASE_CEL_ZLIB) || (cel->type == ASE_CEL_TILEMAP))
    {
        cel->width = ase_number(walk, 2u);
        cel->height = ase_number(walk, 2u);
        cel->data_at = walk->at;
        cel->data_size = walk->end - walk->at;
    }
    records->count.cels += 1u;
    const int there = (cel->layer < ase->count.layers) && (cel->link < ase->count.frames);
    return ((walk->failed != 0u) || there) ? REDDO2D_READ : ase_refused(ase, chunk->at, REDDO2D_NAME_UNKNOWN);
}

// The tags of the chunk put into their table. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN for a tag whose
// frames are not there or do not go up
static unsigned int ase_tags_filled(Aseprite *ase, AseRecords *records, AseWalk *walk)
{
    const unsigned int tags = ase_number(walk, 2u);
    ase_passed(walk, 8u);
    for (unsigned int at = 0u; at < tags; at += 1u)
    {
        const unsigned int start = walk->at;
        AseTag *const tag = &ase->tags[records->count.tags];
        tag->from = ase_number(walk, 2u);
        tag->to = ase_number(walk, 2u);
        tag->direction = ase_number(walk, 1u);
        tag->repeat = ase_number(walk, 2u);
        // the bytes after the repeats, the color of the tag, and one byte more
        ase_passed(walk, 6u + 3u + 1u);
        ase_text(walk, &tag->name_at, &tag->name_length);
        records->count.tags += 1u;
        if ((walk->failed == 0u) && ((tag->from > tag->to) || (tag->to >= ase->count.frames)))
        {
            return ase_refused(ase, start, REDDO2D_NAME_UNKNOWN);
        }
    }
    return REDDO2D_READ;
}

// `count` numbers of 4 bytes with a sign put into `numbers`
static void ase_longs(AseWalk *walk, embed_i32 *numbers, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the 32 bits of the number read as a number with a sign
        numbers[at] = (embed_i32)ase_number(walk, 4u);
    }
}

// the slice of the chunk and its keys put into their tables
static void ase_slice_filled(Aseprite *ase, AseRecords *records, AseWalk *walk)
{
    AseSlice *const slice = &ase->slices[records->count.slices];
    slice->keys = ase_number(walk, 4u);
    slice->flags = ase_number(walk, 4u);
    ase_passed(walk, 4u);
    ase_text(walk, &slice->name_at, &slice->name_length);
    slice->key_first = records->count.slice_keys;
    for (unsigned int at = 0u; at < slice->keys; at += 1u)
    {
        AseSliceKey *const key = &ase->slice_keys[slice->key_first + at];
        key->frame = ase_number(walk, 4u);
        ase_longs(walk, key->box, 4u);
        ase_longs(walk, key->center, ((slice->flags & ASE_SLICE_CENTER) != 0u) ? 4u : 0u);
        ase_longs(walk, key->pivot, ((slice->flags & ASE_SLICE_PIVOT) != 0u) ? 2u : 0u);
    }
    records->count.slice_keys += slice->keys;
    records->count.slices += 1u;
}

// the tileset of the chunk put into its table
static void ase_tileset_filled(Aseprite *ase, AseRecords *records, AseWalk *walk)
{
    AseTileset *const tileset = &ase->tilesets[records->count.tilesets];
    tileset->id = ase_number(walk, 4u);
    tileset->flags = ase_number(walk, 4u);
    tileset->tiles = ase_number(walk, 4u);
    tileset->width = ase_number(walk, 2u);
    tileset->height = ase_number(walk, 2u);
    tileset->base = ase_short(walk);
    ase_passed(walk, 14u);
    ase_text(walk, &tileset->name_at, &tileset->name_length);
    if ((tileset->flags & ASE_TILESET_EXTERNAL) != 0u)
    {
        tileset->file_id = ase_number(walk, 4u);
        tileset->file_tileset = ase_number(walk, 4u);
    }
    if ((tileset->flags & ASE_TILESET_INSIDE) != 0u)
    {
        tileset->data_size = ase_number(walk, 4u);
        tileset->data_at = walk->at;
        ase_passed(walk, tileset->data_size);
    }
    records->count.tilesets += 1u;
}

// The colors of the new palette chunk at `walk` put into the palette of `ase`. An entry past the last color of the
// palette has no place there. The names of the entries pass
static void ase_palette_new_put(Aseprite *ase, AseWalk *walk)
{
    ase_passed(walk, 4u);
    const unsigned int first = ase_number(walk, 4u);
    const unsigned int last = ase_number(walk, 4u);
    ase_passed(walk, 8u);
    // an entry has 6 bytes at the least, and thus the bytes of the chunk bound the walk
    walk->failed = (first > last) ? 1u : walk->failed;
    for (unsigned int entry = first; (walk->failed == 0u) && (entry <= last); entry += 1u)
    {
        const unsigned int flags = ase_number(walk, 2u);
        const unsigned int red = ase_number(walk, 1u);
        const unsigned int green = ase_number(walk, 1u);
        const unsigned int blue = ase_number(walk, 1u);
        const unsigned int alpha = ase_number(walk, 1u);
        if ((flags & 1u) != 0u)
        {
            ase_passed(walk, ase_number(walk, 2u));
        }
        if (entry < ASE_COLORS)
        {
            ase->palette[entry] = RGBA(red, green, blue, alpha);
        }
    }
}

// The colors of the old palette chunk at `walk` put into the palette of `ase`. The first entry of a packet is the sum
// of the skips up to it. A channel of the chunk for 64 levels has 6 bits, and its high bits fill the low bits of a byte
static void ase_palette_old_put(Aseprite *ase, AseWalk *walk, unsigned int type)
{
    const unsigned int packets = ase_number(walk, 2u);
    unsigned int first = 0u;
    for (unsigned int packet = 0u; (walk->failed == 0u) && (packet < packets); packet += 1u)
    {
        first += ase_number(walk, 1u);
        const unsigned int colors = ase_number(walk, 1u);
        const unsigned int count = (colors == 0u) ? ASE_COLORS : colors;
        for (unsigned int entry = first; (walk->failed == 0u) && (entry < (first + count)); entry += 1u)
        {
            unsigned int channel[3];
            for (unsigned int at = 0u; at < 3u; at += 1u)
            {
                const unsigned int level = ase_number(walk, 1u);
                channel[at] = (type == ASE_CHUNK_PALETTE_64) ? (((level << 2u) | (level >> 4u)) & 0xffu) : level;
            }
            if (entry < ASE_COLORS)
            {
                ase->palette[entry] = RGBA(channel[0], channel[1], channel[2], 0xffu);
            }
        }
    }
}

// the palette chunk `palette` put into the palette of `ase`: the walk over its data, which failed where a read passed
// the end
static AseWalk ase_palette_put(Aseprite *ase, const AsePalette *palette)
{
    AseWalk walk = {.bytes = ase->bytes, .end = palette->data_at + palette->data_size, .at = palette->data_at};
    if (palette->type == ASE_CHUNK_PALETTE)
    {
        ase_palette_new_put(ase, &walk);
    }
    else
    {
        ase_palette_old_put(ase, &walk, palette->type);
    }
    return walk;
}

void aseprite_palette_set(Aseprite *ase, unsigned int frame)
{
    if ((ase->palette_frame == REDDO2D_NONE) || (frame < ase->palette_frame))
    {
        for (unsigned int entry = 0u; entry < ASE_COLORS; entry += 1u)
        {
            ase->palette[entry] = 0xff000000u;
        }
        ase->palettes_put = 0u;
    }
    while ((ase->palettes_put < ase->count.palettes) && (ase->palettes[ase->palettes_put].frame <= frame))
    {
        // the fill put each palette chunk once and tested its reads
        (void)ase_palette_put(ase, &ase->palettes[ase->palettes_put]);
        ase->palettes_put += 1u;
    }
    ase->palette_frame = frame;
}

// The palette chunk put into its table, and read once as a test. An old chunk of a file with a new one has no use. The
// walk of `chunk` takes the end of that read
static void ase_palette_filled(Aseprite *ase, AseRecords *records, AseChunkRead *chunk)
{
    if ((chunk->type != ASE_CHUNK_PALETTE) && (records->palettes_old == 0u))
    {
        return;
    }
    AsePalette *const palette = &ase->palettes[records->count.palettes];
    *palette = (AsePalette){.frame = chunk->frame,
                            .type = chunk->type,
                            .data_at = chunk->walk.at,
                            .data_size = chunk->walk.end - chunk->walk.at};
    chunk->walk = ase_palette_put(ase, palette);
    records->count.palettes += 1u;
}

// The chunk put into its table. The answer is REDDO2D_READ, REDDO2D_UNREAD for a read past the end of the chunk, or
// REDDO2D_NAME_UNKNOWN
static unsigned int ase_chunk_filled(Aseprite *ase, AseRecords *records, AseChunkRead *chunk)
{
    AseWalk *const walk = &chunk->walk;
    unsigned int answer = REDDO2D_READ;
    unsigned int of = chunk->at;
    switch (chunk->type)
    {
    case ASE_CHUNK_LAYER:
        ase_layer_filled(ase, records, walk);
        break;
    case ASE_CHUNK_CEL:
        answer = ase_cel_filled(ase, records, chunk);
        records->cel = chunk->at;
        break;
    case ASE_CHUNK_TAGS:
        answer = ase_tags_filled(ase, records, walk);
        break;
    case ASE_CHUNK_SLICE:
        ase_slice_filled(ase, records, walk);
        break;
    case ASE_CHUNK_TILESET:
        ase_tileset_filled(ase, records, walk);
        break;
    case ASE_CHUNK_PALETTE:
    case ASE_CHUNK_PALETTE_OLD:
    case ASE_CHUNK_PALETTE_64:
        ase_palette_filled(ase, records, chunk);
        // the user data after the palette of the first frame is that of the sprite
        of = (chunk->frame == 0u) ? 0u : records->of;
        break;
    default:
        of = records->of;
        ase->chunks[records->count.chunks] = (AseChunk){
            .type = chunk->type,
            .at = walk->at,
            .size = walk->end - walk->at,
            .of = (chunk->type == ASE_CHUNK_USER_DATA) ? records->of
                                                       : ((chunk->type == ASE_CHUNK_CEL_EXTRA) ? records->cel : 0u)};
        records->count.chunks += 1u;
        break;
    }
    records->of = of;
    return ((answer == REDDO2D_READ) && (walk->failed != 0u)) ? ase_refused(ase, walk->at, REDDO2D_UNREAD) : answer;
}

// the order of two cels by frame, by layer, and then by their place in the file
static int ase_cel_layer_order(const void *left, const void *right)
{
    const AseCel *const one = (const AseCel *)left;
    const AseCel *const other = (const AseCel *)right;
    if (one->frame != other->frame)
    {
        return (one->frame < other->frame) ? -1 : 1;
    }
    if (one->layer != other->layer)
    {
        return (one->layer < other->layer) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
}

// The order of the draw of two cels: by frame, then by the layer with the z-index added, then by the z-index. Two cels
// of one layer in one frame keep the order of the file
static int ase_cel_draw_order(const void *left, const void *right)
{
    const AseCel *const one = (const AseCel *)left;
    const AseCel *const other = (const AseCel *)right;
    // a layer of a cel is a number of 16 bits, and so is a z-index
    const embed_i32 one_order = (embed_i32)one->layer + one->z;
    const embed_i32 other_order = (embed_i32)other->layer + other->z;
    if (one->frame != other->frame)
    {
        return (one->frame < other->frame) ? -1 : 1;
    }
    if (one_order != other_order)
    {
        return (one_order < other_order) ? -1 : 1;
    }
    if (one->z != other->z)
    {
        return (one->z < other->z) ? -1 : 1;
    }
    return (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
}

// The cel that the linked cel `cel` goes to: the first cel of its layer in the frame of its link. The cels stand in the
// order of frame and layer, and a binary search finds it. REDDO2D_NONE where that frame has none
static unsigned int ase_cel_linked(const Aseprite *ase, const AseCel *cel)
{
    const AseCel target = {.frame = cel->link, .layer = cel->layer};
    unsigned int low = 0u;
    unsigned int high = ase->count.cels;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = ase_cel_layer_order(&ase->cels[middle], &target) < 0;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    const int there =
        (low < ase->count.cels) && (ase->cels[low].frame == target.frame) && (ase->cels[low].layer == target.layer);
    return there ? low : REDDO2D_NONE;
}

void aseprite_cel_noted(const Aseprite *ase, AseCel *cel, unsigned int reason)
{
    if ((cel->noted == 0u) && (ase->noted != EMBED_NULL))
    {
        ase->noted(ase->context, reason, cel->at);
    }
    cel->noted = 1u;
}

// The image of the linked cel `at` taken from the cel at the end of its links. Each linked cel on the way takes the
// image too, and so one walk over the cels follows each link two times at the most. Where no cel is there, or where
// the links make a ring, each cel on the way has no image. The caller of the import then gets its place
static void ase_link_followed(const Aseprite *ase, unsigned int at)
{
    unsigned int end = at;
    for (unsigned int step = 0u; (end != REDDO2D_NONE) && (ase->cels[end].image == ASE_CEL_LINKED); step += 1u)
    {
        end = (step < ase->count.cels) ? ase_cel_linked(ase, &ase->cels[end]) : REDDO2D_NONE;
    }
    const AseCel none = {.image = ASE_CEL_NONE};
    const AseCel source = (end != REDDO2D_NONE) ? ase->cels[end] : none;
    unsigned int way = at;
    while ((way != REDDO2D_NONE) && (ase->cels[way].image == ASE_CEL_LINKED))
    {
        AseCel *const cel = &ase->cels[way];
        way = ase_cel_linked(ase, cel);
        cel->image = source.image;
        cel->width = source.width;
        cel->height = source.height;
        cel->data_at = source.data_at;
        cel->data_size = source.data_size;
        if (source.image == ASE_CEL_NONE)
        {
            aseprite_cel_noted(ase, cel, REDDO2D_NAME_UNKNOWN);
        }
    }
}

// The image of each linked cel found, and the cels put in the order of the draw. The record of each frame takes the
// place and the count of its cels. The answer is REDDO2D_READ, REDDO2D_NAME_UNKNOWN for a cel of a group, or
// REDDO2D_NO_CELL
static unsigned int ase_cels_ordered(Aseprite *ase, const CellOwner *owner)
{
    const unsigned int count = ase->count.cels;
    if (statement_sorted(ase->cels, count, EMBED_SIZEOF(AseCel), ase_cel_layer_order, owner) == REDDO2D_NONE)
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (ase->layers[ase->cels[at].layer].type == ASE_LAYER_GROUP)
        {
            return ase_refused(ase, ase->cels[at].at, REDDO2D_NAME_UNKNOWN);
        }
        ase_link_followed(ase, at);
    }
    if (statement_sorted(ase->cels, count, EMBED_SIZEOF(AseCel), ase_cel_draw_order, owner) == REDDO2D_NONE)
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        AseFrame *const frame = &ase->frames[ase->cels[at - 1u].frame];
        frame->cel_first = at - 1u;
        frame->cels += 1u;
    }
    return REDDO2D_READ;
}

void aseprite_ended(Aseprite *ase, const CellOwner *owner)
{
    if (ase->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(ase->cell, owner);
        ase->cell = EMBED_NULL;
    }
}

unsigned int aseprite_read(Aseprite *ase, const Reddo2dAsepriteCfg *args)
{
    *ase = (Aseprite){.bytes = args->bytes,
                      .length = args->length,
                      .palette_frame = REDDO2D_NONE,
                      .noted = args->noted,
                      .context = args->context};
    unsigned int answer = ase_header_read(ase);
    AseRecords counted = {0};
    answer = (answer == REDDO2D_READ) ? ase_frames_walked(ase, &counted, ase_chunk_counted) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the old palette chunks count where the file has no new one
    AseRecords filled = {.palettes_old = (counted.count.palettes == 0u) ? counted.palettes_old : 0u};
    counted.count.palettes += filled.palettes_old;
    counted.count.frames = ase->count.frames;
    ase->count = counted.count;
    answer = ase_tables_laid(ase, args->owner);
    answer = (answer == REDDO2D_READ) ? ase_frames_walked(ase, &filled, ase_chunk_filled) : answer;
    return (answer == REDDO2D_READ) ? ase_cels_ordered(ase, args->owner) : answer;
}

// an import: its call, and the draw of the frames of its file
typedef struct
{
    const Reddo2dAsepriteCfg *args;
    AseDraw draw;
} AseImport;

// the frame `at` of the import drawn into `raster`, for the pack
static unsigned int ase_import_drawn(void *context, unsigned int at, Raster *raster)
{
    AseImport *const import = (AseImport *)context;
    return aseprite_frame_drawn(&import->draw, at, raster);
}

// the page `page` of the pack given to the caller of the import
static unsigned int ase_import_page_put(void *context, unsigned int page, const Raster *raster)
{
    const Reddo2dAsepriteCfg *const args = ((const AseImport *)context)->args;
    return args->page_put(args->context, page, raster);
}

unsigned int reddo2d_aseprite_imported(const Reddo2dAsepriteCfg *args)
{
    Aseprite ase;
    AseImport import = {.args = args};
    unsigned int answer = aseprite_read(&ase, args);
    answer = (answer == REDDO2D_READ) ? aseprite_draw_begun(&import.draw, &ase, args->owner) : answer;
    // a table of no image has a byte, and the frames are 65535 at the most
    Reddo2dArtImage *const images =
        (answer == REDDO2D_READ) ? (Reddo2dArtImage *)g_platform_guard->temporary_buf_alloc(
                                       ((embed_word)ase.count.frames * EMBED_SIZEOF(Reddo2dArtImage)) + 1u, args->owner)
                                 : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (images == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    unsigned int pages = 0u;
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_art_pack.packed, Reddo2dArtPackCfg, .width = ase.width,
                                                   .height = ase.height, .images = images, .count = ase.count.frames,
                                                   .draw = ase_import_drawn, .page_put = ase_import_page_put,
                                                   .context = &import, .pages_out = &pages, .owner = args->owner)
                                      : answer;
    *args->at_out = (answer == REDDO2D_READ) ? 0u : ase.at;
    if (images != EMBED_NULL)
    {
        g_platform_guard->buf_release(images, args->owner);
    }
    aseprite_draw_ended(&import.draw, args->owner);
    aseprite_ended(&ase, args->owner);
    return answer;
}
