// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hdf5_read.c: the chunk grid, the gather and the entry points
#include "../../base/error_frame/error_note.h"
#include "hdf5_internal.h"
#include "memoria_operor/memoria_operor.h"

static int hdf5_chunk_grid(Hdf5Gather *gather)
{
    Hdf5File *const file = gather->file;
    const Hdf5Object *const object = gather->object;
    const unsigned int rank = object->rank;
    unsigned long long down[ENGINE_ARRAY_RANK];
    down[rank - 1u] = 1ULL;
    for (unsigned int axis = rank - 1u; axis > 0u; axis -= 1u)
    {
        down[axis - 1u] = down[axis] * gather->range[axis];
    }
    Hdf5Fixed fixed;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &fixed, .bytes = EMBED_SIZEOF(fixed), .val = 0);
    fixed.prefix = EMBED_NULL;
    fixed.page = EMBED_NULL;
    int ok = (object->chunk_index != HDF5_INDEX_FIXED) || hdf5_fixed_open(file, object, gather, &fixed);
    const unsigned long long start = gather->first / object->chunk[0u];
    const unsigned long long stop =
        (gather->end / object->chunk[0u]) + (((gather->end % object->chunk[0u]) != 0ULL) ? 1ULL : 0ULL);
    unsigned long long scaled[ENGINE_ARRAY_RANK];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scaled, .bytes = EMBED_SIZEOF(scaled), .val = 0);
    scaled[0u] = start;
    int more = ok && (start < stop);
    for (unsigned int axis = 1u; axis < rank; axis += 1u)
    {
        more = more && (gather->grid[axis] > 0ULL);
    }
    while (more)
    {
        unsigned long long origin[ENGINE_ARRAY_RANK];
        unsigned long long linear = 0ULL;
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            origin[axis] = scaled[axis] * object->chunk[axis];
            linear += scaled[axis] * down[axis];
        }
        unsigned long long address = hdf5_all_ones(file->offset_bytes);
        unsigned long long stored = gather->chunk_bytes;
        unsigned int mask = 0u;
        if (object->chunk_index == HDF5_INDEX_SINGLE)
        {
            address = object->data_address;
            stored = (object->filter_count > 0u) ? object->single_bytes : stored;
            mask = object->single_mask;
        }
        else if (object->chunk_index == HDF5_INDEX_IMPLICIT)
        {
            address = hdf5_undefined(file, object->data_address)
                          ? address
                          : (object->data_address + (linear * gather->chunk_bytes));
        }
        else
        {
            ok = hdf5_fixed_entry(file, &fixed, linear, &address, &stored, &mask);
        }
        ok = ok && hdf5_chunk_place(gather, origin, address, stored, mask);
        more = 0;
        for (unsigned int axis = rank; ok && (axis > 0u); axis -= 1u)
        {
            const unsigned int moving = axis - 1u;
            const unsigned long long bound = (moving == 0u) ? stop : gather->grid[moving];
            scaled[moving] += 1ULL;
            if (scaled[moving] < bound)
            {
                more = 1;
                break;
            }
            scaled[moving] = (moving == 0u) ? start : 0ULL;
        }
    }
    hdf5_fixed_close(&fixed);
    return ok;
}

static void hdf5_swap(unsigned char *bytes, embed_word length, unsigned int width)
{
    for (embed_word element = 0u; (element + width) <= length; element += width)
    {
        for (unsigned int lane = 0u; lane < (width / 2u); lane += 1u)
        {
            const unsigned char swapped = bytes[element + lane];
            bytes[element + lane] = bytes[element + width - 1u - lane];
            bytes[element + width - 1u - lane] = swapped;
        }
    }
}

static int hdf5_request_check(Hdf5File *file, const Hdf5Object *object, const EngineArrayRead *request,
                              unsigned long long *bytes)
{
    const EngineArrayExtent *const extent = request->extent;
    int matches =
        (extent == EMBED_NULL) || ((extent->rank == object->rank) && (extent->element_bytes == object->element_bytes) &&
                                   (extent->element_type == object->element_type));
    for (unsigned int axis = 0u; matches && (extent != EMBED_NULL) && (axis < object->rank); axis += 1u)
    {
        matches = (extent->sizes[axis] == object->extent[axis]);
    }
    if (!matches)
    {
        return hdf5_error(file, "a request extent that does not match the dataset");
    }
    if ((request->first > request->end) || (request->end > object->extent[0u]))
    {
        return hdf5_error(file, "a row range outside the dataset");
    }
    unsigned long long row = 0ULL;
    const unsigned long long rows = request->end - request->first;
    if (!hdf5_product(&object->extent[1u], object->rank - 1u, object->element_bytes, &row) ||
        ((rows != 0ULL) && (row > (~0ULL / rows))))
    {
        return hdf5_error(file, "a row range whose byte size overflows");
    }
    const unsigned long long total = rows * row;
    if (((unsigned long long)(embed_word)total != total) || (total > request->out_capacity) ||
        ((total > 0ULL) && (request->out == EMBED_NULL)))
    {
        return hdf5_error(file, "an output buffer too small for the rows requested");
    }
    *bytes = total;
    return 1;
}

static int hdf5_gather_chunks(Hdf5Gather *gather)
{
    const Hdf5Object *const object = gather->object;
    const unsigned int rank = object->rank;
    unsigned long long chunk_bytes = 0ULL;
    (void)hdf5_product(object->chunk, rank + 1u, 1ULL, &chunk_bytes);
    gather->chunk_bytes = (embed_word)chunk_bytes;
    gather->chunk_stride[rank - 1u] = 1ULL;
    for (unsigned int axis = rank - 1u; axis > 0u; axis -= 1u)
    {
        gather->chunk_stride[axis - 1u] = gather->chunk_stride[axis] * object->chunk[axis];
    }
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        const unsigned long long span = object->chunk[axis];
        const unsigned long long bounded =
            (object->max[axis] >= object->extent[axis]) ? object->max[axis] : object->extent[axis];
        gather->grid[axis] = (object->extent[axis] / span) + (((object->extent[axis] % span) != 0ULL) ? 1ULL : 0ULL);
        gather->range[axis] = (bounded / span) + (((bounded % span) != 0ULL) ? 1ULL : 0ULL);
    }
    if (object->chunk_index == HDF5_INDEX_TREE)
    {
        return hdf5_undefined(gather->file, object->data_address) ||
               hdf5_chunk_tree(gather, object->data_address, 0u, 1, 0u);
    }
    return hdf5_chunk_grid(gather);
}

static long long hdf5_gather(Hdf5File *file, const Hdf5Object *object, const EngineArrayRead *request,
                             unsigned long long bytes)
{
    if (bytes == 0ULL)
    {
        return 0LL;
    }
    Hdf5Gather gather;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &gather, .bytes = EMBED_SIZEOF(gather), .val = 0);
    gather.file = file;
    gather.object = object;
    gather.first = request->first;
    gather.end = request->end;
    gather.out = request->out;
    const unsigned int rank = object->rank;
    gather.out_stride[rank - 1u] = 1ULL;
    for (unsigned int axis = rank - 1u; axis > 0u; axis -= 1u)
    {
        gather.out_stride[axis - 1u] = gather.out_stride[axis] * object->extent[axis];
    }
    const unsigned long long row_bytes = gather.out_stride[0u] * object->element_bytes;
    const embed_word length = (embed_word)bytes;
    const unsigned long long fill_bytes = object->has_fill ? object->fill_bytes : object->old_fill_bytes;
    const unsigned char *const fill = object->has_fill ? object->fill : object->old_fill;
    const int unallocated = (object->layout_class == 1u) && hdf5_undefined(file, object->data_address);
    if ((object->layout_class == 2u) || unallocated)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = length, .val = 0);
        for (embed_word element = 0u; (fill_bytes == object->element_bytes) && (element < length);
             element += object->element_bytes)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &request->out[element], .src = fill,
                       .bytes = object->element_bytes);
        }
    }
    int ok = 1;
    if (object->layout_class == 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->out, .src = &object->compact[request->first * row_bytes],
                   .bytes = length);
    }
    else if ((object->layout_class == 1u) && !unallocated)
    {
        ok = hdf5_fetch(file, object->data_address + (request->first * row_bytes), bytes, request->out);
    }
    else if (object->layout_class == 2u)
    {
        ok = hdf5_gather_chunks(&gather);
    }
    if (!ok)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = length, .val = 0);
        return -1LL;
    }
    if (object->big_endian && (object->element_bytes > 1u))
    {
        hdf5_swap(request->out, length, object->element_bytes);
    }
    return (long long)bytes;
}

long hdf5_describe(const EngineDescribeRequest *request)
{
    if ((request == EMBED_NULL) || (request->extent == EMBED_NULL))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "hdf5: a describe request with no extent to fill");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return -1L;
    }
    Hdf5File file;
    Hdf5Object object;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &object, .bytes = EMBED_SIZEOF(object), .val = 0);
    object.compact = EMBED_NULL;
    unsigned long long address = 0ULL;
    int ok = hdf5_open(&file, request->path, request->tools);
    ok = ok && hdf5_locate(&file, request->member, &address);
    ok = ok && hdf5_object_open(&file, address, &object);
    ok = ok && hdf5_dataset_check(&file, &object);
    if (ok)
    {
        EngineArrayExtent *const extent = request->extent;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = extent, .bytes = EMBED_SIZEOF(*extent), .val = 0);
        extent->rank = object.rank;
        for (unsigned int axis = 0u; axis < object.rank; axis += 1u)
        {
            extent->sizes[axis] = object.extent[axis];
            extent->axes[axis] = 0;
        }
        extent->element_bytes = object.element_bytes;
        extent->element_type = object.element_type;
    }
    hdf5_object_close(&object);
    if (!ok)
    {
        hdf5_report(&file);
        return -1L;
    }
    return 0L;
}

long long hdf5_read(const EngineArrayRead *request)
{
    if (request == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "hdf5: a read request that is missing");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return -1LL;
    }
    Hdf5File file;
    Hdf5Object object;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &object, .bytes = EMBED_SIZEOF(object), .val = 0);
    object.compact = EMBED_NULL;
    unsigned long long address = 0ULL;
    unsigned long long bytes = 0ULL;
    int ok = hdf5_open(&file, request->path, request->tools);
    ok = ok && hdf5_locate(&file, request->member, &address);
    ok = ok && hdf5_object_open(&file, address, &object);
    ok = ok && hdf5_dataset_check(&file, &object);
    ok = ok && hdf5_request_check(&file, &object, request, &bytes);
    const long long written = ok ? hdf5_gather(&file, &object, request, bytes) : -1LL;
    hdf5_object_close(&object);
    if (written < 0LL)
    {
        hdf5_report(&file);
    }
    return written;
}
