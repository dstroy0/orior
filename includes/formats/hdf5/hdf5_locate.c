// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hdf5_locate.c: finding a dataset, the survey, and the checks on it
#include "../../../src/cu/engine/engine_note.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "hdf5_internal.h"
#include "memoria_operor/memoria_operor.h"

static Hdf5Walk hdf5_group_links(Hdf5File *file, unsigned long long header, Hdf5LinkVisit visit, void *state,
                                 const char *name, size_t name_length)
{
    const embed_u32 hash = (name != NULL) ? hdf5_lookup3((const unsigned char *)name, name_length) : 0u;
    Hdf5GroupWalk walk = {
        visit,      state, 0, 0ULL, 0ULL, 0, 0ULL, 0ULL, name != NULL, hash, NULL, 0u, (const unsigned char *)name,
        name_length};
    const Hdf5Walk messages = hdf5_header_walk(file, header, hdf5_group_message, &walk);
    if (messages != HDF5_WALK_ON)
    {
        return messages;
    }
    if (walk.table)
    {
        return hdf5_table_links(file, &walk);
    }
    if (walk.dense && !hdf5_undefined(file, walk.dense_heap))
    {
        return hdf5_dense_links(file, &walk);
    }
    return HDF5_WALK_ON;
}

static Hdf5Walk hdf5_find_link(Hdf5File *file, void *state, const unsigned char *name, size_t name_length,
                               unsigned int link_type, unsigned long long address)
{
    Hdf5Find *const find = (Hdf5Find *)state;
    (void)file;
    if ((name_length != find->length) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = find->name, .bytes = name_length) != 0))
    {
        return HDF5_WALK_ON;
    }
    find->found = 1;
    find->link_type = link_type;
    find->address = address;
    return HDF5_WALK_STOPPED;
}

static void hdf5_print_candidate(const char *path, const Hdf5Object *object)
{
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "hdf5: candidate ");
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_put(&engine_note.line, " extent (");
        engine_note_written(&engine_note);
    }
    const unsigned int displayed = (object->rank > ENGINE_ARRAY_RANK) ? 0u : object->rank;
    for (unsigned int axis = 0u; axis < displayed; axis += 1u)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, (axis == 0u) ? "" : ", ");
        mmgr_line_decimal(&engine_note.line, object->extent[axis], 1u);
        engine_note_written(&engine_note);
    }
    if (displayed == 0u)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "rank ");
        mmgr_line_decimal(&engine_note.line, object->rank, 1u);
        engine_note_written(&engine_note);
    }
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, ")");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
}

static int hdf5_survey_mark(Hdf5File *file, Hdf5Survey *survey, unsigned long long address)
{
    for (size_t place = 0u; place < survey->seen_count; place += 1u)
    {
        if (survey->seen[place] == address)
        {
            return 1;
        }
    }
    if (survey->seen_count == survey->seen_capacity)
    {
        const size_t grown = (survey->seen_capacity == 0u) ? 64u : (survey->seen_capacity * 2u);
        unsigned long long *const larger =
            (grown <= HDF5_OBJECTS)
                ? (unsigned long long *)platform_cell_grown(survey->seen, survey->seen_capacity * sizeof(*survey->seen),
                                                            grown * sizeof(*larger), platform_place_g_program_owner, 0)
                : NULL;
        if (larger == NULL)
        {
            return (hdf5_error(file, "more objects than the survey supports") - 1);
        }
        survey->seen = larger;
        survey->seen_capacity = grown;
    }
    survey->seen[survey->seen_count] = address;
    survey->seen_count += 1u;
    return 0;
}

static Hdf5Walk hdf5_survey_link(Hdf5File *file, void *state, const unsigned char *name, size_t name_length,
                                 unsigned int link_type, unsigned long long address)
{
    Hdf5Survey *const survey = (Hdf5Survey *)state;
    if (link_type != 0u)
    {
        return HDF5_WALK_ON;
    }
    const int marked = hdf5_survey_mark(file, survey, address);
    if (marked != 0)
    {
        return (marked < 0) ? HDF5_WALK_FAILED : HDF5_WALK_ON;
    }
    const size_t mark = survey->path_length;
    if ((name_length >= HDF5_PATH_CAPACITY) || ((mark + 1u + name_length) >= HDF5_PATH_CAPACITY))
    {
        return hdf5_walk_error(file, "a member path longer than the survey supports");
    }
    survey->path[mark] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &survey->path[mark + 1u], .src = name, .bytes = name_length);
    survey->path_length = mark + 1u + name_length;
    survey->path[survey->path_length] = '\0';
    Hdf5Object object;
    Hdf5Walk step = hdf5_object_open(file, address, &object) ? HDF5_WALK_ON : HDF5_WALK_FAILED;
    if ((step == HDF5_WALK_ON) && object.has_layout && (object.rank >= 2u))
    {
        survey->candidates += 1u;
        survey->chosen = (survey->candidates == 1u) ? address : survey->chosen;
        if (survey->printing)
        {
            hdf5_print_candidate(survey->path, &object);
        }
    }
    else if ((step == HDF5_WALK_ON) && object.group && !object.has_layout)
    {
        survey->depth += 1u;
        step = (survey->depth > HDF5_GROUP_DEPTH) ? hdf5_walk_error(file, "groups nested deeper than the survey goes")
                                                  : hdf5_group_links(file, address, hdf5_survey_link, survey, NULL, 0u);
        survey->depth -= 1u;
    }
    hdf5_object_close(&object);
    survey->path_length = mark;
    survey->path[mark] = '\0';
    return (step == HDF5_WALK_FAILED) ? HDF5_WALK_FAILED : HDF5_WALK_ON;
}

static int hdf5_survey_pass(Hdf5File *file, Hdf5Survey *survey, int printing)
{
    survey->printing = printing;
    survey->candidates = 0u;
    survey->chosen = 0ULL;
    survey->depth = 0u;
    survey->path_length = 0u;
    survey->path[0u] = '\0';
    survey->seen_count = 0u;
    return (hdf5_survey_mark(file, survey, file->root) >= 0) &&
           (hdf5_group_links(file, file->root, hdf5_survey_link, survey, NULL, 0u) != HDF5_WALK_FAILED);
}

static int hdf5_survey(Hdf5File *file, unsigned long long *address)
{
    Hdf5Survey *const survey =
        (Hdf5Survey *)platform_cell_cleared(1u, sizeof(Hdf5Survey), platform_place_g_program_owner, 0);
    if (survey == NULL)
    {
        return hdf5_error(file, "no memory for the survey");
    }
    survey->seen = NULL;
    int ok = hdf5_survey_pass(file, survey, 0);
    if (ok && (survey->candidates == 0u))
    {
        ok = hdf5_error(file, "no dataset of rank 2 or more in the file");
    }
    if (ok && (survey->candidates > 1u))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "hdf5: ");
            mmgr_line_put(&engine_note.line, file->path);
            mmgr_line_put(&engine_note.line, " contains ");
            mmgr_line_decimal(&engine_note.line, survey->candidates, 1u);
            mmgr_line_put(&engine_note.line, " datasets of rank 2 or more; name one:");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        (void)hdf5_survey_pass(file, survey, 1);
        ok = hdf5_error(file, "more than one dataset of rank 2 or more; name the member");
    }
    *address = survey->chosen;
    platform_cell_released(survey->seen, platform_place_g_program_owner);
    platform_cell_released(survey, platform_place_g_program_owner);
    return ok;
}

int hdf5_locate(Hdf5File *file, const char *member, unsigned long long *address)
{
    if (member == NULL)
    {
        return hdf5_survey(file, address);
    }
    unsigned long long current = file->root;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    size_t at = 0u;
    while (at < length)
    {
        if (member[at] == '/')
        {
            at += 1u;
            continue;
        }
        // the name of this step of the path, up to the next slash
        const size_t end =
            at + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &member[at], .cap = length - at, .other = "/");
        Hdf5Find find = {&member[at], end - at, 0, 0u, 0ULL};
        if (hdf5_group_links(file, current, hdf5_find_link, &find, find.name, find.length) == HDF5_WALK_FAILED)
        {
            return 0;
        }
        if (!find.found)
        {
            if (file->reason[0u] == '\0')
            {
                VerbaLinea formed_line_1 = mmgr_line_over(file->reason, sizeof(file->reason));
                mmgr_line_put(&formed_line_1, "no member named ");
                mmgr_line_put(&formed_line_1, member);
                (void)mmgr_line_finish(&formed_line_1);
                (void)(int)formed_line_1.at;
            }
            return 0;
        }
        if (find.link_type != 0u)
        {
            return hdf5_error_number(file, "a soft or external link on the member path; link type", find.link_type);
        }
        current = find.address;
        at = end;
    }
    *address = current;
    return 1;
}

static int hdf5_codec_ready(const Hdf5File *file, unsigned int identifier)
{
    const EngineBytesDecode *const decode = file->tools->decode;
    return (identifier == 2u) || (identifier == 3u) || ((identifier == 1u) && (decode[ENGINE_CODEC_ZLIB] != NULL)) ||
           ((identifier == 32001u) && (decode[ENGINE_CODEC_BLOSC] != NULL)) ||
           ((identifier == 32004u) && (decode[ENGINE_CODEC_LZ4] != NULL)) ||
           ((identifier == 32015u) && (decode[ENGINE_CODEC_ZSTD] != NULL));
}

static int hdf5_codec_known(unsigned int identifier)
{
    return (identifier == 1u) || (identifier == 2u) || (identifier == 3u) || (identifier == 32001u) ||
           (identifier == 32004u) || (identifier == 32015u);
}

static int hdf5_chunking_check(Hdf5File *file, const Hdf5Object *object)
{
    const unsigned int rank = object->rank;
    if (object->chunk_rank != (rank + 1u))
    {
        return hdf5_error(file, "a chunk rank that does not match the dataspace");
    }
    if (object->chunk[rank] != object->element_bytes)
    {
        return hdf5_error(file, "a chunk element size that does not match the datatype");
    }
    unsigned long long chunk_bytes = 0ULL;
    if (!hdf5_product(object->chunk, rank + 1u, 1ULL, &chunk_bytes) || (chunk_bytes == 0ULL) ||
        ((unsigned long long)(size_t)chunk_bytes != chunk_bytes) || (chunk_bytes > HDF5_LARGEST_CHUNK))
    {
        return hdf5_error(file, "a chunk of zero size or larger than 4 GiB");
    }
    unsigned long long range = 1ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        const int bounded =
            (object->max[axis] != hdf5_all_ones(file->length_bytes)) && (object->max[axis] >= object->extent[axis]);
        const unsigned long long cells = bounded ? ((object->max[axis] / object->chunk[axis]) +
                                                    (((object->max[axis] % object->chunk[axis]) != 0ULL) ? 1ULL : 0ULL))
                                                 : 1ULL;
        if (((object->chunk_index == HDF5_INDEX_FIXED) || (object->chunk_index == HDF5_INDEX_IMPLICIT)) &&
            (!bounded || ((cells != 0ULL) && (range > (~0ULL / cells)))))
        {
            return hdf5_error(file, "an unlimited or impossible dimension on a fixed-size chunk index");
        }
        range *= (cells != 0ULL) ? cells : 1ULL;
        if ((object->chunk_index == HDF5_INDEX_SINGLE) && (object->chunk[axis] < object->extent[axis]))
        {
            return hdf5_error(file, "a single-chunk index whose chunk is smaller than the dataset");
        }
    }
    if ((object->chunk_index == HDF5_INDEX_IMPLICIT) && (object->filter_count > 0u))
    {
        return hdf5_error(file, "a filtered dataset on the implicit chunk index");
    }
    if ((object->chunk_index == HDF5_INDEX_SINGLE) && (object->filter_count > 0u) && ((object->chunk_flags & 2u) == 0u))
    {
        return hdf5_error(file, "a filtered single chunk with no stored size");
    }
    for (unsigned int place = 0u; place < object->filter_count; place += 1u)
    {
        const unsigned int identifier = object->filters[place].identifier;
        if (!hdf5_codec_known(identifier))
        {
            return hdf5_error_number(file, "an unsupported filter; filter", identifier);
        }
        if (!hdf5_codec_ready(file, identifier))
        {
            return hdf5_error_number(file, "a filter whose decoder entry is empty; filter", identifier);
        }
    }
    return 1;
}

int hdf5_dataset_check(Hdf5File *file, const Hdf5Object *object)
{
    if (object->unsupported[0u] != '\0')
    {
        return hdf5_error(file, object->unsupported);
    }
    if (!object->has_layout || !object->has_space || !object->has_type)
    {
        return hdf5_error(file, object->group ? "the member is a group, not a dataset" : "the member is not a dataset");
    }
    if (object->external)
    {
        return hdf5_error(file, "a dataset stored in external data files");
    }
    if (object->rank == 0u)
    {
        return hdf5_error(file, "a scalar or null dataspace; there is no axis 0");
    }
    const unsigned long long fill_bytes = object->has_fill ? object->fill_bytes : object->old_fill_bytes;
    if ((fill_bytes != 0ULL) && (fill_bytes != object->element_bytes))
    {
        return hdf5_error(file, "a fill value whose size is not the element size");
    }
    unsigned long long total = 0ULL;
    if (!hdf5_product(object->extent, object->rank, object->element_bytes, &total))
    {
        return hdf5_error(file, "a dataset whose byte size overflows");
    }
    if ((object->layout_class != 2u) && (object->filter_count > 0u))
    {
        return hdf5_error(file, "a filter pipeline on an unchunked dataset");
    }
    if (object->layout_class == 0u)
    {
        return (object->data_bytes >= total) ? 1 : hdf5_error(file, "compact data shorter than the dataset");
    }
    if (object->layout_class == 1u)
    {
        return (hdf5_undefined(file, object->data_address) || (object->data_bytes >= total))
                   ? 1
                   : hdf5_error(file, "contiguous data shorter than the dataset");
    }
    return hdf5_chunking_check(file, object);
}
