// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hdf5_heap.c: the fractal heap, version 2 B-trees and dense links
#include "../../platform/platform.h"
#include "embed_types.h"
#include "hdf5_internal.h"
#include "memoria_operor/memoria_operor.h"

static int hdf5_heap_open(Hdf5File *file, unsigned long long address, Hdf5Heap *heap)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = heap, .bytes = EMBED_SIZEOF(*heap), .val = 0);
    heap->block = EMBED_NULL;
    const unsigned int offset_bytes = file->offset_bytes;
    const unsigned int length_bytes = file->length_bytes;
    const unsigned long long total = 26ULL + (12ULL * length_bytes) + (3ULL * offset_bytes);
    unsigned char *const header = hdf5_load(file, address, total);
    if (header == EMBED_NULL)
    {
        return 0;
    }
    Hdf5Cursor cursor = {header, (embed_word)total, 4u, 0};
    const unsigned int version = (unsigned int)hdf5_take(&cursor, 1u);
    (void)hdf5_take(&cursor, 2u);
    const unsigned int filter_length = (unsigned int)hdf5_take(&cursor, 2u);
    heap->flags = (unsigned int)hdf5_take(&cursor, 1u);
    const unsigned long long managed_largest = hdf5_take(&cursor, 4u);
    (void)hdf5_take(&cursor, length_bytes);
    (void)hdf5_take(&cursor, offset_bytes);
    (void)hdf5_take(&cursor, length_bytes);
    (void)hdf5_take(&cursor, offset_bytes);
    for (unsigned int skipped = 0u; skipped < 8u; skipped += 1u)
    {
        (void)hdf5_take(&cursor, length_bytes);
    }
    heap->width = hdf5_take(&cursor, 2u);
    heap->start_block = hdf5_take(&cursor, length_bytes);
    heap->largest_direct = hdf5_take(&cursor, length_bytes);
    heap->heap_bits = (unsigned int)hdf5_take(&cursor, 2u);
    (void)hdf5_take(&cursor, 2u);
    heap->root = hdf5_take(&cursor, offset_bytes);
    heap->root_rows = (unsigned int)hdf5_take(&cursor, 2u);
    const int signed_right =
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = header, .other = "FRHP", .bytes = 4u) == 0) && (version == 0u);
    const int sealed = (filter_length == 0u) && hdf5_sealed(header, (embed_word)total);
    platform_cell_released(header, platform_place_g_program_owner);
    if (filter_length != 0u)
    {
        return hdf5_error(file, "a filtered fractal heap for dense links");
    }
    if (cursor.broken || !signed_right || !sealed)
    {
        return hdf5_error(file, "a fractal heap header whose signature or checksum does not match");
    }
    const int shaped = hdf5_power_of_two(heap->width) && hdf5_power_of_two(heap->start_block) &&
                       hdf5_power_of_two(heap->largest_direct) && (heap->largest_direct >= heap->start_block) &&
                       (heap->largest_direct <= HDF5_LARGEST_DIRECT_BLOCK) && (heap->heap_bits >= 1u) &&
                       (heap->heap_bits <= 64u) && (managed_largest > 0ULL);
    if (!shaped)
    {
        return hdf5_error(file, "a fractal heap with an impossible doubling table");
    }
    heap->header = address;
    heap->start_bits = hdf5_log2(heap->start_block);
    heap->first_row_bits = heap->start_bits + hdf5_log2(heap->width);
    heap->direct_rows = (hdf5_log2(heap->largest_direct) - heap->start_bits) + 2u;
    heap->position_bytes = (heap->heap_bits + 7u) / 8u;
    const unsigned int direct_offset_bytes = (hdf5_log2(heap->largest_direct) + 7u) / 8u;
    const unsigned int managed_bytes = (hdf5_log2(managed_largest) / 8u) + 1u;
    heap->size_bytes = (direct_offset_bytes < managed_bytes) ? direct_offset_bytes : managed_bytes;
    if ((heap->first_row_bits >= 63u) || (heap->root_rows > (64u - heap->start_bits)))
    {
        return hdf5_error(file, "a fractal heap with an impossible doubling table");
    }
    return 1;
}

static unsigned long long hdf5_heap_row_block(const Hdf5Heap *heap, unsigned int row)
{
    return (row == 0u) ? heap->start_block : (heap->start_block << (row - 1u));
}

static unsigned long long hdf5_heap_row_start(const Hdf5Heap *heap, unsigned int row)
{
    return (row == 0u) ? 0ULL : ((heap->width * heap->start_block) << (row - 1u));
}

static int hdf5_heap_locate(Hdf5File *file, const Hdf5Heap *heap, unsigned long long offset, unsigned long long *block,
                            unsigned long long *block_bytes, unsigned long long *block_offset)
{
    if (heap->root_rows == 0u)
    {
        *block = heap->root;
        *block_bytes = heap->start_block;
        *block_offset = 0ULL;
        return (offset < heap->start_block) ? 1 : hdf5_error(file, "a fractal heap object past its root block");
    }
    unsigned long long indirect = heap->root;
    unsigned int rows = heap->root_rows;
    unsigned long long base_offset = 0ULL;
    const embed_word head = 5u + (embed_word)file->offset_bytes + heap->position_bytes;
    for (unsigned int descent = 0u; descent < HDF5_HEAP_DESCENT; descent += 1u)
    {
        const unsigned long long relative = offset - base_offset;
        const int first_row = (relative < (heap->width * heap->start_block));
        const unsigned int high = hdf5_log2(relative);
        const unsigned int row = first_row ? 0u : ((high - heap->first_row_bits) + 1u);
        if ((row >= rows) || (row >= (64u - heap->start_bits)))
        {
            return hdf5_error(file, "a fractal heap object outside its indirect block");
        }
        const unsigned long long column =
            first_row ? (relative / heap->start_block) : ((relative - (1ULL << high)) / hdf5_heap_row_block(heap, row));
        const unsigned int direct = (rows < heap->direct_rows) ? rows : heap->direct_rows;
        const unsigned long long entries = (unsigned long long)rows * heap->width;
        const unsigned long long bytes = head + (entries * file->offset_bytes) + HDF5_SEAL_BYTES;
        unsigned char *const node = hdf5_load(file, indirect, bytes);
        if (node == EMBED_NULL)
        {
            return 0;
        }
        const int sound = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = node, .other = "FHIB", .bytes = 4u) == 0) &&
                          (node[4u] == 0u) && hdf5_sealed(node, (embed_word)bytes) &&
                          (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &node[5u],
                                      .width = (mmgr_endian_width)file->offset_bytes) == heap->header) &&
                          (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &node[5u + file->offset_bytes],
                                      .width = (mmgr_endian_width)heap->position_bytes) == base_offset);
        const unsigned long long entry = ((unsigned long long)row * heap->width) + column;
        const unsigned long long child = sound
                                             ? EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                                          .src = &node[head + (embed_word)(entry * file->offset_bytes)],
                                                          .width = (mmgr_endian_width)file->offset_bytes)
                                             : 0ULL;
        platform_cell_released(node, platform_place_g_program_owner);
        if (!sound || hdf5_undefined(file, child))
        {
            return hdf5_error(file, "a fractal heap indirect block whose signature, checksum or entry is wrong");
        }
        const unsigned long long child_offset =
            base_offset + hdf5_heap_row_start(heap, row) + (column * hdf5_heap_row_block(heap, row));
        if (row < direct)
        {
            *block = child;
            *block_bytes = hdf5_heap_row_block(heap, row);
            *block_offset = child_offset;
            return 1;
        }
        indirect = child;
        rows = (hdf5_log2(hdf5_heap_row_block(heap, row)) - heap->first_row_bits) + 1u;
        base_offset = child_offset;
    }
    return hdf5_error(file, "a fractal heap nested deeper than any real file");
}

static int hdf5_heap_block(Hdf5File *file, Hdf5Heap *heap, unsigned long long address, unsigned long long bytes,
                           unsigned long long block_offset)
{
    if ((heap->block != EMBED_NULL) && (heap->block_address == address))
    {
        return 1;
    }
    platform_cell_released(heap->block, platform_place_g_program_owner);
    heap->block = EMBED_NULL;
    unsigned char *const block = hdf5_load(file, address, bytes);
    if (block == EMBED_NULL)
    {
        return 0;
    }
    const embed_word head = 5u + (embed_word)file->offset_bytes + heap->position_bytes;
    const int summed = (heap->flags & 2u) != 0u;
    const embed_word prefix = head + (summed ? HDF5_SEAL_BYTES : 0u);
    int sound = (bytes > prefix) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = block, .other = "FHDB", .bytes = 4u) == 0) &&
                (block[4u] == 0u) &&
                (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[5u],
                            .width = (mmgr_endian_width)file->offset_bytes) == heap->header) &&
                (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[5u + file->offset_bytes],
                            .width = (mmgr_endian_width)heap->position_bytes) == block_offset);
    if (sound && summed)
    {
        const embed_u32 stored =
            (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[head], .width = MMGR_ENDIAN_32);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &block[head], .bytes = HDF5_SEAL_BYTES, .val = 0);
        sound = (stored == hdf5_lookup3(block, (embed_word)bytes));
    }
    if (!sound)
    {
        platform_cell_released(block, platform_place_g_program_owner);
        return hdf5_error(file, "a fractal heap direct block whose signature, offset or checksum does not match");
    }
    heap->block = block;
    heap->block_address = address;
    heap->block_bytes = bytes;
    heap->block_prefix = prefix;
    return 1;
}

static int hdf5_heap_object(Hdf5File *file, Hdf5Heap *heap, const unsigned char *identifier,
                            embed_word identifier_bytes, const unsigned char **object, embed_word *object_bytes)
{
    if (identifier_bytes == 0u)
    {
        return hdf5_error(file, "an empty fractal heap identifier");
    }
    const unsigned int flags = identifier[0u];
    const unsigned int type = (flags >> 4u) & 3u;
    if ((flags >> 6u) != 0u)
    {
        return hdf5_error(file, "a fractal heap identifier of an unknown version");
    }
    if (type == 1u)
    {
        return hdf5_error(file, "a huge object in a fractal heap");
    }
    if (type == 2u)
    {
        const int extended = (identifier_bytes > 18u);
        const embed_word head = extended ? 2u : 1u;
        const embed_word length = extended ? ((((embed_word)(flags & 0x0Fu)) << 8u) | identifier[1u]) + 1u
                                           : ((embed_word)(flags & 0x0Fu) + 1u);
        if (identifier_bytes < (head + length))
        {
            return hdf5_error(file, "a tiny fractal heap object longer than its identifier");
        }
        *object = &identifier[head];
        *object_bytes = length;
        return 1;
    }
    if ((type != 0u) || (identifier_bytes < (1u + (embed_word)heap->position_bytes + heap->size_bytes)))
    {
        return hdf5_error(file, "a malformed fractal heap identifier");
    }
    const unsigned long long offset = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &identifier[1u],
                                                 .width = (mmgr_endian_width)heap->position_bytes);
    const unsigned long long length =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &identifier[1u + heap->position_bytes],
                   .width = (mmgr_endian_width)heap->size_bytes);
    unsigned long long block = 0ULL;
    unsigned long long block_bytes = 0ULL;
    unsigned long long block_offset = 0ULL;
    if (!hdf5_heap_locate(file, heap, offset, &block, &block_bytes, &block_offset) ||
        !hdf5_heap_block(file, heap, block, block_bytes, block_offset))
    {
        return 0;
    }
    const unsigned long long within = offset - block_offset;
    if ((offset < block_offset) || (within < heap->block_prefix) || (length == 0ULL) || (within > block_bytes) ||
        (length > (block_bytes - within)))
    {
        return hdf5_error(file, "a fractal heap object outside its direct block");
    }
    *object = &heap->block[within];
    *object_bytes = (embed_word)length;
    return 1;
}

static int hdf5_tree2_ordered(Hdf5Tree2 *tree, const unsigned char *record)
{
    const embed_u32 hash =
        (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record, .width = MMGR_ENDIAN_32);
    if (tree->ordered_any && (hash < tree->last_hash))
    {
        return 0;
    }
    tree->run_count = (!tree->ordered_any || (hash > tree->last_hash)) ? 0u : tree->run_count;
    tree->ordered_any = 1;
    tree->last_hash = hash;
    for (unsigned int place = 0u; place < tree->run_count; place += 1u)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = tree->run[place], .other = record, .bytes = tree->record_bytes) ==
            0)
        {
            return 0;
        }
    }
    if (tree->run_count == HDF5_RUN_RECORDS)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tree->run[tree->run_count], .src = record, .bytes = tree->record_bytes);
    tree->run_count += 1u;
    return 1;
}

static Hdf5Walk hdf5_tree2_node(Hdf5File *file, Hdf5Tree2 *tree, unsigned long long address, unsigned long long records,
                                unsigned int level, int root)
{
    if ((records > tree->max[level]) || (!root && (records == 0ULL)))
    {
        return hdf5_walk_error(file,
                               "a version 2 B-tree node with more records than it can contain, or none below the root");
    }
    const embed_word pointer = (level == 0u) ? 0u
                                             : ((embed_word)file->offset_bytes + tree->count_bytes +
                                                ((level > 1u) ? tree->total_bytes[level - 1u] : 0u));
    const embed_word records_bytes = (embed_word)records * tree->record_bytes;
    const embed_word bytes =
        6u + records_bytes + ((level == 0u) ? 0u : ((embed_word)(records + 1ULL) * pointer)) + HDF5_SEAL_BYTES;
    if (bytes > tree->node_bytes)
    {
        return hdf5_walk_error(file, "a version 2 B-tree node larger than its node size");
    }
    unsigned char *const node = hdf5_load(file, address, bytes);
    if (node == EMBED_NULL)
    {
        return HDF5_WALK_FAILED;
    }
    const int sound =
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = node, .other = (level == 0u) ? "BTLF" : "BTIN", .bytes = 4u) == 0) &&
        (node[4u] == 0u) && (node[5u] == tree->type) && hdf5_sealed(node, bytes);
    Hdf5Walk step = sound ? HDF5_WALK_ON
                          : hdf5_walk_error(file, "a version 2 B-tree node whose signature or checksum does not match");
    for (unsigned long long place = 0ULL; (step == HDF5_WALK_ON) && (place <= records); place += 1ULL)
    {
        const unsigned char *const record = &node[6u + ((embed_word)place * tree->record_bytes)];
        const unsigned char *const before =
            (place > 0ULL) ? &node[6u + ((embed_word)(place - 1ULL) * tree->record_bytes)] : record;
        const int after_low = !tree->hashed || (place == 0ULL) ||
                              ((embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = before,
                                                     .width = MMGR_ENDIAN_32) <= tree->hash);
        const int before_high = !tree->hashed || (place == records) ||
                                ((embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record,
                                                       .width = MMGR_ENDIAN_32) >= tree->hash);
        if ((level > 0u) && after_low && before_high)
        {
            const unsigned char *const entry = &node[6u + records_bytes + ((embed_word)place * pointer)];
            const unsigned long long child = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = entry,
                                                        .width = (mmgr_endian_width)file->offset_bytes);
            const unsigned long long child_records =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &entry[file->offset_bytes],
                           .width = (mmgr_endian_width)tree->count_bytes);
            step = hdf5_tree2_node(file, tree, child, child_records, level - 1u, 0);
        }
        const int matches =
            !tree->hashed || ((place < records) && ((embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record,
                                                                          .width = MMGR_ENDIAN_32) == tree->hash));
        if ((step == HDF5_WALK_ON) && (place < records) && matches)
        {
            step = hdf5_tree2_ordered(tree, record)
                       ? tree->visit(file, tree->state, record, tree->record_bytes)
                       : hdf5_walk_error(file, "version 2 B-tree records that repeat or run out of order");
        }
    }
    platform_cell_released(node, platform_place_g_program_owner);
    return step;
}

static Hdf5Walk hdf5_tree2_walk(Hdf5File *file, unsigned long long address, unsigned int type, Hdf5RecordVisit visit,
                                void *state, int hashed, embed_u32 hash)
{
    if (hdf5_undefined(file, address))
    {
        return HDF5_WALK_ON;
    }
    Hdf5Tree2 tree;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tree, .bytes = EMBED_SIZEOF(tree), .val = 0);
    tree.type = type;
    tree.visit = visit;
    tree.state = state;
    tree.hashed = hashed;
    tree.hash = hash;
    const unsigned long long total = 22ULL + file->offset_bytes + file->length_bytes;
    unsigned char *const header = hdf5_load(file, address, total);
    if (header == EMBED_NULL)
    {
        return HDF5_WALK_FAILED;
    }
    Hdf5Cursor cursor = {header, (embed_word)total, 4u, 0};
    const unsigned int version = (unsigned int)hdf5_take(&cursor, 1u);
    const unsigned int stated_type = (unsigned int)hdf5_take(&cursor, 1u);
    tree.node_bytes = (unsigned int)hdf5_take(&cursor, 4u);
    tree.record_bytes = (unsigned int)hdf5_take(&cursor, 2u);
    tree.depth = (unsigned int)hdf5_take(&cursor, 2u);
    (void)hdf5_take(&cursor, 2u);
    const unsigned long long root = hdf5_take(&cursor, file->offset_bytes);
    const unsigned long long root_records = hdf5_take(&cursor, 2u);
    const int sound = !cursor.broken &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = header, .other = "BTHD", .bytes = 4u) == 0) &&
                      (version == 0u) && (stated_type == type) && hdf5_sealed(header, (embed_word)total);
    platform_cell_released(header, platform_place_g_program_owner);
    if (!sound)
    {
        return hdf5_walk_error(file, "a version 2 B-tree header whose signature, type or checksum does not match");
    }
    if ((tree.depth > HDF5_TREE2_LEVELS) || (tree.record_bytes < 4u) || (tree.record_bytes > HDF5_RECORD_CAPACITY) ||
        (tree.node_bytes <= (10u + tree.record_bytes)))
    {
        return hdf5_walk_error(file, "a version 2 B-tree of an impossible shape");
    }
    tree.max[0u] = (tree.node_bytes - 10u) / tree.record_bytes;
    tree.count_bytes = (hdf5_log2(tree.max[0u]) / 8u) + 1u;
    unsigned long long cumulative = tree.max[0u];
    for (unsigned int level = 1u; level <= tree.depth; level += 1u)
    {
        const unsigned int pointer =
            file->offset_bytes + tree.count_bytes + ((level > 1u) ? tree.total_bytes[level - 1u] : 0u);
        tree.max[level] = (tree.node_bytes - 10u) / (tree.record_bytes + pointer);
        const unsigned long long fanout = tree.max[level] + 1ULL;
        if ((tree.max[level] == 0ULL) || (cumulative > ((~0ULL - tree.max[level]) / fanout)))
        {
            return hdf5_walk_error(file, "a version 2 B-tree of an impossible shape");
        }
        cumulative = (fanout * cumulative) + tree.max[level];
        tree.total_bytes[level] = (hdf5_log2(cumulative) / 8u) + 1u;
    }
    return hdf5_undefined(file, root) ? HDF5_WALK_ON : hdf5_tree2_node(file, &tree, root, root_records, tree.depth, 1);
}

static Hdf5Walk hdf5_dense_record(Hdf5File *file, void *state, const unsigned char *record, embed_word record_bytes)
{
    Hdf5DenseWalk *const dense = (Hdf5DenseWalk *)state;
    if (record_bytes <= 4u)
    {
        return hdf5_walk_error(file, "a link name record too short to contain a heap identifier");
    }
    const unsigned char *object = EMBED_NULL;
    embed_word object_bytes = 0u;
    if (!hdf5_heap_object(file, dense->heap, &record[4u], record_bytes - 4u, &object, &object_bytes))
    {
        return HDF5_WALK_FAILED;
    }
    return hdf5_link_decode(file, object, object_bytes, dense->walk->visit, dense->walk->state);
}

Hdf5Walk hdf5_dense_links(Hdf5File *file, const Hdf5GroupWalk *walk)
{
    Hdf5Heap heap;
    if (!hdf5_heap_open(file, walk->dense_heap, &heap))
    {
        return HDF5_WALK_FAILED;
    }
    Hdf5DenseWalk dense = {walk, &heap};
    const Hdf5Walk step =
        hdf5_tree2_walk(file, walk->dense_names, 5u, hdf5_dense_record, &dense, walk->hashed, walk->hash);
    platform_cell_released(heap.block, platform_place_g_program_owner);
    return step;
}
