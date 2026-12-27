// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hdf5_chunks.c: the decode and the place of chunks
#include "../../platform/platform.h"
#include "embed_types.h"
#include "hdf5_internal.h"
#include "memoria_operor/memoria_operor.h"

static long long hdf5_decode(const Hdf5File *file, EngineCodec codec, const unsigned char *in, embed_word in_bytes,
                             unsigned char *out, embed_word capacity)
{
    const EngineBytesDecode decode = file->tools->decode[codec];
    if (decode == EMBED_NULL)
    {
        return -1LL;
    }
    const EngineBytesRequest request = {in, in_bytes, out, capacity};
    const long long made = decode(&request);
    return ((made < 0LL) || ((unsigned long long)made > (unsigned long long)capacity)) ? -1LL : made;
}

static long long hdf5_lz4_frames(const Hdf5File *file, const unsigned char *in, embed_word length, unsigned char *out,
                                 embed_word capacity)
{
    if (length < 12u)
    {
        return -1LL;
    }
    const unsigned long long total = EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = in, .width = MMGR_ENDIAN_64);
    const unsigned long long declared =
        EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &in[8u], .width = MMGR_ENDIAN_32);
    const unsigned long long block = (declared > total) ? total : declared;
    if ((total > (unsigned long long)capacity) || ((block == 0ULL) && (total != 0ULL)))
    {
        return -1LL;
    }
    embed_word at = 12u;
    unsigned long long made = 0ULL;
    while (made < total)
    {
        const unsigned long long piece = ((total - made) < block) ? (total - made) : block;
        if ((length - at) < 4u)
        {
            return -1LL;
        }
        const unsigned long long packed =
            EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = &in[at], .width = MMGR_ENDIAN_32);
        at += 4u;
        if (packed > (unsigned long long)(length - at))
        {
            return -1LL;
        }
        if (packed == piece)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[made], .src = &in[at], .bytes = (embed_word)piece);
        }
        else if (hdf5_decode(file, ENGINE_CODEC_LZ4, &in[at], (embed_word)packed, &out[made], (embed_word)piece) !=
                 (long long)piece)
        {
            return -1LL;
        }
        at += (embed_word)packed;
        made += piece;
    }
    return (long long)made;
}

static long long hdf5_unshuffle(const unsigned char *in, embed_word length, unsigned char *out, unsigned int width)
{
    const embed_word count = (width > 1u) ? (length / width) : 0u;
    for (embed_word lane = 0u; lane < ((count > 0u) ? width : 0u); lane += 1u)
    {
        for (embed_word element = 0u; element < count; element += 1u)
        {
            out[(element * width) + lane] = in[(lane * count) + element];
        }
    }
    const embed_word settled = count * width;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[settled], .src = &in[settled], .bytes = length - settled);
    return (long long)length;
}

static long long hdf5_fletcher(const unsigned char *in, embed_word length, unsigned char *out)
{
    if (length < HDF5_SEAL_BYTES)
    {
        return -1LL;
    }
    const embed_word body = length - HDF5_SEAL_BYTES;
    const embed_u32 stored =
        (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[body], .width = MMGR_ENDIAN_32);
    const embed_u32 computed = hdf5_fletcher32(in, body);
    const embed_u32 swapped = ((computed & 0x00FF00FFu) << 8u) | ((computed >> 8u) & 0x00FF00FFu);
    if ((stored != computed) && (stored != swapped))
    {
        return -1LL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = in, .bytes = body);
    return (long long)body;
}

static int hdf5_unfilter(Hdf5Gather *gather, unsigned char **data, unsigned char **spare, embed_word *length,
                         embed_word capacity, unsigned int mask)
{
    Hdf5File *const file = gather->file;
    const Hdf5Object *const object = gather->object;
    for (unsigned int step = object->filter_count; step > 0u; step -= 1u)
    {
        const unsigned int place = step - 1u;
        const Hdf5Filter *const filter = &object->filters[place];
        const unsigned int identifier = filter->identifier;
        const int skipped = ((mask >> place) & 1u) != 0u;
        const unsigned char *const in = *data;
        unsigned char *const out = *spare;
        const long long made =
            skipped              ? (long long)*length
            : (identifier == 1u) ? hdf5_decode(file, ENGINE_CODEC_ZLIB, in, *length, out, capacity)
            : (identifier == 2u)
                ? hdf5_unshuffle(in, *length, out,
                                 (filter->value_count > 0u) ? filter->values[0u] : object->element_bytes)
            : (identifier == 3u)     ? hdf5_fletcher(in, *length, out)
            : (identifier == 32001u) ? hdf5_decode(file, ENGINE_CODEC_BLOSC, in, *length, out, capacity)
            : (identifier == 32004u) ? hdf5_lz4_frames(file, in, *length, out, capacity)
            : (identifier == 32015u) ? hdf5_decode(file, ENGINE_CODEC_ZSTD, in, *length, out, capacity)
                                     : -1LL;
        if (made < 0LL)
        {
            return hdf5_error_number(file, "a chunk its filter would not decode, or whose checksum failed; filter",
                                     identifier);
        }
        if (!skipped)
        {
            *spare = *data;
            *data = out;
            *length = (embed_word)made;
        }
    }
    return 1;
}

static void hdf5_chunk_copy(const Hdf5Gather *gather, const unsigned char *chunk, const unsigned long long *origin,
                            const unsigned long long *low, const unsigned long long *high)
{
    const unsigned int rank = gather->object->rank;
    const unsigned long long element = gather->object->element_bytes;
    const embed_word run = (embed_word)((high[rank - 1u] - low[rank - 1u]) * element);
    unsigned long long position[ENGINE_ARRAY_RANK];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = position, .src = low, .bytes = rank * EMBED_SIZEOF(position[0u]));
    int more = 1;
    while (more)
    {
        unsigned long long source = 0ULL;
        unsigned long long target = 0ULL;
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            source += (position[axis] - origin[axis]) * gather->chunk_stride[axis];
            target += (position[axis] - ((axis == 0u) ? gather->first : 0ULL)) * gather->out_stride[axis];
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &gather->out[target * element], .src = &chunk[source * element],
                   .bytes = run);
        more = 0;
        for (unsigned int axis = rank - 1u; axis > 0u; axis -= 1u)
        {
            const unsigned int moving = axis - 1u;
            position[moving] += 1ULL;
            if (position[moving] < high[moving])
            {
                more = 1;
                break;
            }
            position[moving] = low[moving];
        }
    }
}

int hdf5_chunk_place(Hdf5Gather *gather, const unsigned long long *origin, unsigned long long address,
                     unsigned long long stored, unsigned int mask)
{
    Hdf5File *const file = gather->file;
    const Hdf5Object *const object = gather->object;
    unsigned long long low[ENGINE_ARRAY_RANK];
    unsigned long long high[ENGINE_ARRAY_RANK];
    int edge = 0;
    int overlaps = 1;
    for (unsigned int axis = 0u; overlaps && (axis < object->rank); axis += 1u)
    {
        const unsigned long long span = object->chunk[axis];
        if ((origin[axis] % span) != 0ULL)
        {
            return hdf5_error(file, "a chunk that does not sit on the chunk grid");
        }
        const unsigned long long bottom = (axis == 0u) ? gather->first : 0ULL;
        const unsigned long long top = (axis == 0u) ? gather->end : object->extent[axis];
        const unsigned long long end = (origin[axis] > (~0ULL - span)) ? ~0ULL : (origin[axis] + span);
        low[axis] = (origin[axis] > bottom) ? origin[axis] : bottom;
        high[axis] = (end < top) ? end : top;
        overlaps = (low[axis] < high[axis]);
        edge = edge || (end > object->extent[axis]);
    }
    if (!overlaps || hdf5_undefined(file, address))
    {
        return 1;
    }
    const int filtered = (object->filter_count > 0u) && !(edge && ((object->chunk_flags & 1u) != 0u));
    if (!filtered && (stored != gather->chunk_bytes))
    {
        return hdf5_error(file, "an unfiltered chunk whose stored size is not the chunk size");
    }
    if ((stored == 0ULL) || (stored > hdf5_bytes_remaining(file, address)))
    {
        return hdf5_error(file, "a chunk that lies past the end of the file");
    }
    const embed_word capacity =
        (((embed_word)stored > gather->chunk_bytes) ? (embed_word)stored : gather->chunk_bytes) + 64u;
    // the chunk and its spare end with this call: cells of the temporary tier
    unsigned char *data =
        (unsigned char *)platform_cell_taken(capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *spare = filtered ? (unsigned char *)platform_cell_taken(capacity, platform_place_g_program_owner,
                                                                           PLATFORM_TIER_TEMPORARY)
                                    : EMBED_NULL;
    int ok = (data != EMBED_NULL) && (!filtered || (spare != EMBED_NULL));
    ok = ok ? hdf5_fetch(file, address, stored, data) : hdf5_error(file, "no memory for a chunk");
    embed_word length = (embed_word)stored;
    ok = ok && (!filtered || hdf5_unfilter(gather, &data, &spare, &length, capacity, mask));
    ok = ok && ((length == gather->chunk_bytes) || hdf5_error(file, "a chunk that does not decode to the chunk size"));
    if (ok)
    {
        hdf5_chunk_copy(gather, data, origin, low, high);
    }
    platform_cell_released(data, platform_place_g_program_owner);
    platform_cell_released(spare, platform_place_g_program_owner);
    return ok;
}

int hdf5_chunk_tree(Hdf5Gather *gather, unsigned long long address, unsigned int level, int root, unsigned int depth)
{
    Hdf5File *const file = gather->file;
    const Hdf5Object *const object = gather->object;
    const unsigned int dimensions = object->rank + 1u;
    const embed_word key_bytes = 8u + (8u * (embed_word)dimensions);
    const embed_word pointer_bytes = file->offset_bytes;
    const embed_word head = 8u + (2u * pointer_bytes);
    unsigned char prefix[24u];
    if (depth > HDF5_TREE_LEVELS)
    {
        return hdf5_error(file, "a chunk B-tree deeper than any real file");
    }
    if (!hdf5_fetch(file, address, head, prefix))
    {
        return 0;
    }
    const unsigned int node_level = prefix[5u];
    const embed_word entries =
        (embed_word)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &prefix[6u], .width = MMGR_ENDIAN_16);
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = prefix, .other = "TREE", .bytes = 4u) != 0) || (prefix[4u] != 1u) ||
        (!root && (node_level != level)))
    {
        return hdf5_error(file, "a chunk B-tree node whose signature, type or level is wrong");
    }
    if (entries == 0u)
    {
        return root ? 1 : hdf5_error(file, "an empty chunk B-tree node below the root");
    }
    unsigned char *const node = hdf5_load(file, address, head + (entries * (key_bytes + pointer_bytes)) + key_bytes);
    if (node == EMBED_NULL)
    {
        return 0;
    }
    int ok = 1;
    for (embed_word child = 0u; ok && (child < entries); child += 1u)
    {
        const unsigned char *const key = &node[head + (child * (key_bytes + pointer_bytes))];
        const unsigned char *const next = &key[key_bytes + pointer_bytes];
        const unsigned long long child_address = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[key_bytes],
                                                            .width = (mmgr_endian_width)file->offset_bytes);
        unsigned long long origin[ENGINE_ARRAY_RANK + 1u];
        for (unsigned int axis = 0u; axis < dimensions; axis += 1u)
        {
            origin[axis] =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[8u + (8u * axis)], .width = MMGR_ENDIAN_64);
        }
        if (node_level == 0u)
        {
            int after = !gather->keyed;
            for (unsigned int axis = 0u; !after && (axis < dimensions); axis += 1u)
            {
                if (origin[axis] != gather->last_key[axis])
                {
                    after = (origin[axis] > gather->last_key[axis]) ? 1 : -1;
                }
            }
            ok = (after > 0) ? 1 : hdf5_error(file, "chunk B-tree keys that repeat or run out of order");
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gather->last_key, .src = origin,
                       .bytes = dimensions * EMBED_SIZEOF(origin[0u]));
            gather->keyed = 1;
            ok = ok && hdf5_chunk_place(gather, origin, child_address,
                                        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = key, .width = MMGR_ENDIAN_32),
                                        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[4u],
                                                                 .width = MMGR_ENDIAN_32));
        }
        else
        {
            const unsigned long long upper =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &next[8u], .width = MMGR_ENDIAN_64);
            const int ranges = (upper > (~0ULL - object->chunk[0u])) || ((upper + object->chunk[0u]) > gather->first);
            const int needed = (origin[0u] < gather->end) && ranges;
            ok = !needed || hdf5_chunk_tree(gather, child_address, node_level - 1u, 0, depth + 1u);
        }
    }
    platform_cell_released(node, platform_place_g_program_owner);
    return ok;
}

void hdf5_fixed_close(Hdf5Fixed *fixed)
{
    platform_cell_released(fixed->prefix, platform_place_g_program_owner);
    platform_cell_released(fixed->page, platform_place_g_program_owner);
    fixed->prefix = EMBED_NULL;
    fixed->page = EMBED_NULL;
}

int hdf5_fixed_open(Hdf5File *file, const Hdf5Object *object, const Hdf5Gather *gather, Hdf5Fixed *fixed)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = fixed, .bytes = EMBED_SIZEOF(*fixed), .val = 0);
    fixed->prefix = EMBED_NULL;
    fixed->page = EMBED_NULL;
    if (hdf5_undefined(file, object->data_address))
    {
        return 1;
    }
    const unsigned int offset_bytes = file->offset_bytes;
    const embed_word header_bytes = 8u + (embed_word)file->length_bytes + offset_bytes + HDF5_SEAL_BYTES;
    unsigned char *const header = hdf5_load(file, object->data_address, header_bytes);
    if (header == EMBED_NULL)
    {
        return 0;
    }
    const int sound = hdf5_sealed(header, header_bytes) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = header, .other = "FAHD", .bytes = 4u) == 0) &&
                      (header[4u] == 0u);
    const unsigned int client = header[5u];
    fixed->entry_bytes = header[6u];
    const unsigned int page_bits = header[7u];
    fixed->count =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &header[8u], .width = (mmgr_endian_width)file->length_bytes);
    fixed->block = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &header[8u + file->length_bytes],
                              .width = (mmgr_endian_width)offset_bytes);
    platform_cell_released(header, platform_place_g_program_owner);
    if (!sound)
    {
        return hdf5_error(file, "a fixed array header whose signature or checksum does not match");
    }
    unsigned long long expected = 0ULL;
    fixed->filtered = (client == 1u);
    const int entry_fits =
        fixed->filtered ? ((fixed->entry_bytes > (offset_bytes + 4u)) && (fixed->entry_bytes <= (offset_bytes + 12u)))
                        : (fixed->entry_bytes == offset_bytes);
    const int shaped = (client <= 1u) && (fixed->filtered == (object->filter_count > 0u)) && entry_fits &&
                       (page_bits < 32u) && hdf5_product(gather->range, object->rank, 1ULL, &expected) &&
                       (fixed->count == expected) && (fixed->count <= file->file_bytes);
    if (!shaped)
    {
        return hdf5_error(file, "a fixed array header that does not fit the dataset");
    }
    fixed->size_bytes = fixed->filtered ? (fixed->entry_bytes - offset_bytes - 4u) : 0u;
    if (hdf5_undefined(file, fixed->block))
    {
        return 1;
    }
    fixed->page_elements = 1ULL << page_bits;
    fixed->page_count = (fixed->count > fixed->page_elements)
                            ? ((fixed->count + fixed->page_elements - 1ULL) / fixed->page_elements)
                            : 0ULL;
    fixed->head_bytes = 6u + (embed_word)offset_bytes;
    fixed->prefix_bytes = fixed->head_bytes + (embed_word)((fixed->page_count + 7ULL) / 8ULL) + HDF5_SEAL_BYTES;
    const unsigned long long loaded = (fixed->page_count == 0ULL)
                                          ? (fixed->head_bytes + (fixed->count * fixed->entry_bytes) + HDF5_SEAL_BYTES)
                                          : fixed->prefix_bytes;
    fixed->prefix = hdf5_load(file, fixed->block, loaded);
    if (fixed->prefix == EMBED_NULL)
    {
        return 0;
    }
    const int block_sound =
        hdf5_sealed(fixed->prefix, (embed_word)loaded) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = fixed->prefix, .other = "FADB", .bytes = 4u) == 0) &&
        (fixed->prefix[4u] == 0u) && (fixed->prefix[5u] == client) &&
        (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &fixed->prefix[6u],
                    .width = (mmgr_endian_width)offset_bytes) == object->data_address);
    if (!block_sound)
    {
        hdf5_fixed_close(fixed);
        return hdf5_error(file, "a fixed array data block whose signature or checksum does not match");
    }
    return 1;
}

int hdf5_fixed_entry(Hdf5File *file, Hdf5Fixed *fixed, unsigned long long linear, unsigned long long *address,
                     unsigned long long *stored, unsigned int *mask)
{
    *address = hdf5_all_ones(file->offset_bytes);
    if (fixed->prefix == EMBED_NULL)
    {
        return 1;
    }
    if (linear >= fixed->count)
    {
        return hdf5_error(file, "a chunk outside the fixed array");
    }
    const unsigned char *entry = EMBED_NULL;
    if (fixed->page_count == 0ULL)
    {
        entry = &fixed->prefix[fixed->head_bytes + (embed_word)(linear * fixed->entry_bytes)];
    }
    else
    {
        const unsigned long long page = linear / fixed->page_elements;
        const unsigned long long within = linear % fixed->page_elements;
        if ((fixed->prefix[fixed->head_bytes + (embed_word)(page / 8ULL)] & (0x80u >> (unsigned int)(page % 8ULL))) ==
            0u)
        {
            return 1;
        }
        if ((fixed->page == EMBED_NULL) || (fixed->page_loaded != (page + 1ULL)))
        {
            platform_cell_released(fixed->page, platform_place_g_program_owner);
            fixed->page = EMBED_NULL;
            const unsigned long long elements = ((page + 1ULL) == fixed->page_count)
                                                    ? (fixed->count - (page * fixed->page_elements))
                                                    : fixed->page_elements;
            const unsigned long long page_bytes = (elements * fixed->entry_bytes) + HDF5_SEAL_BYTES;
            const unsigned long long stride = (fixed->page_elements * fixed->entry_bytes) + HDF5_SEAL_BYTES;
            fixed->page = hdf5_load(file, fixed->block + fixed->prefix_bytes + (page * stride), page_bytes);
            if (fixed->page == EMBED_NULL)
            {
                return 0;
            }
            if (!hdf5_sealed(fixed->page, (embed_word)page_bytes))
            {
                platform_cell_released(fixed->page, platform_place_g_program_owner);
                fixed->page = EMBED_NULL;
                return hdf5_error(file, "a fixed array page whose checksum does not match");
            }
            fixed->page_loaded = page + 1ULL;
        }
        entry = &fixed->page[(embed_word)(within * fixed->entry_bytes)];
    }
    *address = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = entry, .width = (mmgr_endian_width)file->offset_bytes);
    if (fixed->filtered)
    {
        *stored = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &entry[file->offset_bytes],
                             .width = (mmgr_endian_width)fixed->size_bytes);
        *mask =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                     .src = &entry[file->offset_bytes + fixed->size_bytes], .width = MMGR_ENDIAN_32);
    }
    return 1;
}
