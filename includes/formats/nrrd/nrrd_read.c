// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// nrrd_read.c: the data file, the layout and the read
#include "../../base/error_frame/error_note.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "nrrd_internal.h"

static const char *const nrrd_ignored[] = {
    "content",     "number",      "block size",   "blocksize",        "min",         "max",       "old min",
    "oldmin",      "old max",     "oldmax",       "spacings",         "thicknesses", "axis mins", "axismins",
    "axis maxs",   "axismaxs",    "centers",      "centerings",       "labels",      "units",     "sample units",
    "sampleunits", "space units", "space origin", "measurement frame"};

static const NrrdFields nrrd_empty_fields = {0u,         0u,
                                             0u,         ENGINE_ELEMENT_UNSIGNED,
                                             NRRD_UNSET, NRRD_ENCODING_UNSET,
                                             0u,         {0ULL},
                                             0u,         {NRRD_TYPE_OTHER},
                                             0u,         {0u},
                                             0u,         0u,
                                             0ULL,       0ULL,
                                             0u,         {EMBED_NULL, 0ULL},
                                             0u,         0ULL};

static const NrrdLayout nrrd_empty_layout = {
    {0u, {0ULL}, {'\0'}, 0u, ENGINE_ELEMENT_UNSIGNED}, 0u, 0u, EMBED_NULL, 0ULL, 0ULL, 0ULL, 0ULL};

static unsigned int nrrd_data_file(NrrdSpan value, NrrdFields *fields)
{
    NrrdSpan rest = value;
    NrrdSpan token = {EMBED_NULL, 0ULL};
    const int listed = nrrd_token(&rest, &token) && nrrd_equals(token, "LIST");
    const int formatted = (EMBED_CALL(memor.chr, MemoriaCfg, .src = value.text, .bytes = (embed_word)value.length,
                                      .val = '%') != EMBED_NULL);
    if ((value.length == 0ULL) || listed || formatted)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "nrrd: a multi-file data file errors");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0u;
    }
    fields->data_file = value;
    return 1u;
}

static unsigned int nrrd_field(NrrdSpan line, NrrdFields *fields)
{
    const char *const colon =
        EMBED_CALL(memor.chr, MemoriaCfg, .src = line.text, .bytes = (embed_word)line.length, .val = ':');
    if (colon == EMBED_NULL)
    {
        return 0u;
    }
    const unsigned long long key_length = (unsigned long long)(colon - line.text);
    if (((key_length + 1ULL) < line.length) && (colon[1u] == '='))
    {
        return 1u;
    }
    const NrrdSpan key = {line.text, key_length};
    const NrrdSpan raw_value = {colon + 1u, line.length - key_length - 1ULL};
    const NrrdSpan value = nrrd_trim(raw_value);
    unsigned long long number = 0ULL;
    if (nrrd_equals(key, "dimension"))
    {
        const int ok = (fields->dimension == 0u) && nrrd_single(value, &number) && (number >= 1ULL) &&
                       (number <= ENGINE_ARRAY_RANK);
        fields->dimension = ok ? (unsigned int)number : 0u;
        return ok ? 1u : 0u;
    }
    if (nrrd_equals(key, "type"))
    {
        return nrrd_type(value, fields);
    }
    if (nrrd_equals(key, "encoding"))
    {
        return nrrd_encoding(value, fields);
    }
    if (nrrd_equals(key, "endian"))
    {
        fields->endian = nrrd_equals(value, "little") ? NRRD_LITTLE : nrrd_equals(value, "big") ? NRRD_BIG : NRRD_UNSET;
        return (fields->endian != NRRD_UNSET) ? 1u : 0u;
    }
    if (nrrd_equals(key, "sizes"))
    {
        return nrrd_sizes(value, fields);
    }
    if (nrrd_equals(key, "types"))
    {
        return nrrd_types(value, fields);
    }
    if (nrrd_equals(key, "space directions"))
    {
        return nrrd_directions(value, fields);
    }
    if (nrrd_equals(key, "space"))
    {
        return nrrd_space(value, fields);
    }
    if (nrrd_equals(key, "space dimension"))
    {
        fields->spaced = (nrrd_single(value, &number) && (number >= 1ULL)) ? 1u : 0u;
        return fields->spaced;
    }
    if (nrrd_equals(key, "line skip") || nrrd_equals(key, "lineskip"))
    {
        return nrrd_single(value, &fields->line_skip);
    }
    if (nrrd_equals(key, "byte skip") || nrrd_equals(key, "byteskip"))
    {
        fields->skip_to_end = nrrd_equals(value, "-1");
        return (fields->skip_to_end || nrrd_single(value, &fields->byte_skip)) ? 1u : 0u;
    }
    if (nrrd_equals(key, "data file") || nrrd_equals(key, "datafile"))
    {
        return nrrd_data_file(value, fields);
    }
    if (nrrd_listed(key, nrrd_ignored, EMBED_SIZEOF(nrrd_ignored) / EMBED_SIZEOF(nrrd_ignored[0u])))
    {
        return 1u;
    }
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "nrrd: field ");
        mmgr_line_put_max(&engine_note.line, key.text, (embed_word)((int)key.length));
        mmgr_line_put(&engine_note.line, " is not known");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return 0u;
}

static unsigned int nrrd_fields(const char *header, unsigned long long length, unsigned int complete,
                                NrrdFields *fields)
{
    unsigned long long at = 0ULL;
    unsigned long long line_number = 0ULL;
    while (at < length)
    {
        // the end of the line, or of the header where no line feed follows. Explicit casts take the bytes left as a
        // count in memory, and read the found byte as a byte of the header
        const void *const ended =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = &header[at], .bytes = (embed_word)(length - at), .val = '\n');
        const unsigned long long stop =
            (ended != EMBED_NULL) ? (unsigned long long)((const char *)ended - header) : length;
        if ((stop == length) && !complete)
        {
            return 0u;
        }
        const unsigned long long next = (stop < length) ? (stop + 1ULL) : stop;
        const unsigned long long line_end = ((stop > at) && (header[stop - 1ULL] == '\r')) ? (stop - 1ULL) : stop;
        const NrrdSpan line = {header + at, line_end - at};
        if (line_number == 0ULL)
        {
            const int magic =
                (line.length == 8ULL) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line.text, .other = "NRRD000", .bytes = 7u) == 0) &&
                (line.text[7u] >= '1') && (line.text[7u] <= '5');
            if (!magic)
            {
                return 0u;
            }
        }
        else if (line.length == 0ULL)
        {
            fields->ended = 1u;
            fields->header_end = next;
            return 1u;
        }
        else if ((line.text[0u] != '#') && !nrrd_field(line, fields))
        {
            return 0u;
        }
        line_number += 1ULL;
        at = next;
    }
    return (line_number > 0ULL) ? 1u : 0u;
}

static unsigned int nrrd_extent(const NrrdFields *fields, EngineArrayExtent *extent)
{
    const int complete = fields->typed && (fields->dimension > 0u) && (fields->sizes_count == fields->dimension) &&
                         (fields->encoding != NRRD_ENCODING_UNSET) &&
                         ((fields->endian != NRRD_UNSET) || (fields->element_bytes == 1u)) &&
                         ((fields->types_count == 0u) || (fields->types_count == fields->dimension)) &&
                         ((fields->directions_count == 0u) || (fields->directions_count == fields->dimension));
    if (!complete)
    {
        return 0u;
    }
    char labels[ENGINE_ARRAY_RANK];
    unsigned int spatial = 0u;
    unsigned int timed = 0u;
    for (unsigned int axis = 0u; axis < fields->dimension; axis += 1u)
    {
        const NrrdAxisType type = (fields->types_count != 0u) ? fields->types[axis] : NRRD_TYPE_OTHER;
        const int directed = fields->spaced && !fields->space_timed && (fields->directions_count != 0u) &&
                             (fields->directions[axis] != 0u);
        const int time_axis = (type == NRRD_TYPE_TIME) && (timed == 0u);
        const int space_axis = (type == NRRD_TYPE_SPACE) || ((type != NRRD_TYPE_TIME) && directed);
        labels[axis] = time_axis                         ? 't'
                       : (space_axis && (spatial == 0u)) ? 'x'
                       : (space_axis && (spatial == 1u)) ? 'y'
                       : (space_axis && (spatial == 2u)) ? 'z'
                                                         : '\0';
        timed |= time_axis ? 1u : 0u;
        spatial += space_axis ? 1u : 0u;
    }
    EngineArrayExtent built = nrrd_empty_layout.extent;
    built.rank = fields->dimension;
    built.element_bytes = fields->element_bytes;
    built.element_type = fields->element_type;
    for (unsigned int axis = 0u; axis < fields->dimension; axis += 1u)
    {
        built.sizes[axis] = fields->sizes[fields->dimension - 1u - axis];
        built.axes[axis] = labels[fields->dimension - 1u - axis];
    }
    *extent = built;
    return 1u;
}

static char *nrrd_join(const char *header_path, NrrdSpan name)
{
    const int absolute =
        (name.text[0u] == '/') || (name.text[0u] == '\\') || ((name.length > 1ULL) && (name.text[1u] == ':'));
    // the folder of the header: its path through the last separator of either kind. Explicit casts read each found
    // byte as an offset into the path
    const char *const slash = absolute ? EMBED_NULL
                                       : EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = header_path,
                                                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back = absolute ? EMBED_NULL
                                      : EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = header_path,
                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const last = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
    const embed_word directory_length = (last != EMBED_NULL) ? ((embed_word)(last - header_path) + 1u) : 0u;
    // the describe or the read that asks for the path gives it back before its call returns: the temporary tier
    char *const joined = platform_cell_taken(directory_length + (embed_word)name.length + 1u,
                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (joined == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined, .src = header_path, .bytes = directory_length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined + directory_length, .src = name.text,
               .bytes = (embed_word)name.length);
    joined[directory_length + (embed_word)name.length] = '\0';
    return joined;
}

static unsigned int nrrd_skip_lines(const EngineIngestTools *tools, const char *path, unsigned long long file_bytes,
                                    unsigned long long lines, unsigned long long *position)
{
    unsigned char chunk[NRRD_SKIP_CHUNK];
    unsigned long long at = *position;
    unsigned long long remaining = lines;
    while (remaining > 0ULL)
    {
        if (at >= file_bytes)
        {
            return 0u;
        }
        const unsigned long long want = ((file_bytes - at) < NRRD_SKIP_CHUNK) ? (file_bytes - at) : NRRD_SKIP_CHUNK;
        if (!nrrd_fetch(tools, path, at, want, chunk))
        {
            return 0u;
        }
        unsigned long long used = 0ULL;
        while ((used < want) && (remaining > 0ULL))
        {
            remaining -= (chunk[used] == '\n') ? 1ULL : 0ULL;
            used += 1ULL;
        }
        at += used;
    }
    *position = at;
    return 1u;
}

static unsigned int nrrd_locate(const EngineIngestTools *tools, const NrrdFields *fields, const char *data_path,
                                unsigned long long start, NrrdLayout *layout)
{
    const long long size = tools->size(data_path);
    if (size < 0LL)
    {
        return 0u;
    }
    const unsigned long long file_bytes = (unsigned long long)size;
    unsigned long long base = start;
    if ((base > file_bytes) || !nrrd_skip_lines(tools, data_path, file_bytes, fields->line_skip, &base))
    {
        return 0u;
    }
    layout->file_bytes = file_bytes;
    if (fields->encoding == NRRD_ENCODING_RAW)
    {
        const unsigned long long offset =
            fields->skip_to_end ? (file_bytes - layout->data_bytes) : (base + fields->byte_skip);
        const int fits = (layout->data_bytes <= file_bytes) && (offset >= base) && (offset <= file_bytes) &&
                         (layout->data_bytes <= (file_bytes - offset)) && (fields->byte_skip <= file_bytes);
        layout->data_offset = offset;
        return fits ? 1u : 0u;
    }
    unsigned char opening[2u];
    unsigned char trailer[4u];
    const unsigned long long expected = fields->byte_skip + layout->data_bytes;
    const int framed = (tools->decode[ENGINE_CODEC_GZIP] != EMBED_NULL) && !fields->skip_to_end &&
                       (fields->byte_skip <= NRRD_BYTES_LIMIT - layout->data_bytes) &&
                       ((file_bytes - base) >= NRRD_GZIP_SMALLEST) &&
                       nrrd_fetch(tools, data_path, base, 2ULL, opening) &&
                       nrrd_fetch(tools, data_path, file_bytes - 4ULL, 4ULL, trailer) && (opening[0u] == 0x1Fu) &&
                       (opening[1u] == 0x8Bu);
    if (!framed)
    {
        return 0u;
    }
    const unsigned long long recorded = (unsigned long long)trailer[0u] | ((unsigned long long)trailer[1u] << 8u) |
                                        ((unsigned long long)trailer[2u] << 16u) |
                                        ((unsigned long long)trailer[3u] << 24u);
    layout->data_offset = base;
    layout->byte_skip = fields->byte_skip;
    layout->gzip = 1u;
    return (recorded == (expected & 0xFFFFFFFFULL)) ? 1u : 0u;
}

static unsigned int nrrd_layout(const char *path, const char *member, const EngineIngestTools *tools,
                                NrrdLayout *layout)
{
    if (member != EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "nrrd: ");
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_put(&engine_note.line, " contains one array; a member was named");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0u;
    }
    const long long size = tools->size(path);
    if (size < 8LL)
    {
        return 0u;
    }
    const unsigned long long file_bytes = (unsigned long long)size;
    NrrdFields fields = nrrd_empty_fields;
    NrrdLayout built = nrrd_empty_layout;
    int parsed = 0;
    char *header = EMBED_NULL;
    unsigned long long header_bytes = 1ULL;
    for (;;)
    {
        header_bytes = (header_bytes < file_bytes) ? header_bytes : file_bytes;
        platform_cell_released(header, platform_place_g_program_owner);
        header =
            platform_cell_taken((embed_word)header_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (header == EMBED_NULL)
        {
            return 0u;
        }
        fields = nrrd_empty_fields;
        built = nrrd_empty_layout;
        parsed = nrrd_fetch(tools, path, 0ULL, header_bytes, (unsigned char *)header) &&
                 nrrd_fields(header, header_bytes, (header_bytes == file_bytes) ? 1u : 0u, &fields) &&
                 nrrd_extent(&fields, &built.extent) && ((fields.data_file.length != 0ULL) || (fields.ended != 0u));
        if (parsed || (header_bytes == file_bytes))
        {
            break;
        }
        header_bytes *= 2ULL;
    }
    built.data_bytes = built.extent.element_bytes;
    int ok = parsed;
    for (unsigned int axis = 0u; ok && (axis < built.extent.rank); axis += 1u)
    {
        ok = nrrd_multiply(built.data_bytes, built.extent.sizes[axis], &built.data_bytes);
    }
    if (ok && (fields.data_file.length != 0ULL))
    {
        built.data_path = nrrd_join(path, fields.data_file);
        ok = (built.data_path != EMBED_NULL);
    }
    platform_cell_released(header, platform_place_g_program_owner);
    const char *const data_path = (built.data_path != EMBED_NULL) ? built.data_path : path;
    const unsigned long long start = (built.data_path != EMBED_NULL) ? 0ULL : fields.header_end;
    ok = ok && nrrd_locate(tools, &fields, data_path, start, &built);
    if (!ok)
    {
        platform_cell_released(built.data_path, platform_place_g_program_owner);
        return 0u;
    }
    built.big_endian = ((fields.endian == NRRD_BIG) && (fields.element_bytes > 1u)) ? 1u : 0u;
    *layout = built;
    return 1u;
}

static unsigned int nrrd_same_extent(const EngineArrayExtent *found, const EngineArrayExtent *given)
{
    int same = (found->rank == given->rank) && (found->element_bytes == given->element_bytes) &&
               (found->element_type == given->element_type);
    for (unsigned int axis = 0u; same && (axis < found->rank); axis += 1u)
    {
        same = (found->sizes[axis] == given->sizes[axis]) && (found->axes[axis] == given->axes[axis]);
    }
    return same ? 1u : 0u;
}

static unsigned int nrrd_inflate(const EngineIngestTools *tools, const char *data_path, const NrrdLayout *layout,
                                 unsigned long long offset, unsigned long long wanted, unsigned char *out)
{
    const EngineBytesDecode decode = tools->decode[ENGINE_CODEC_GZIP];
    const unsigned long long compressed = layout->file_bytes - layout->data_offset;
    const unsigned long long expected = layout->byte_skip + layout->data_bytes;
    if ((decode == EMBED_NULL) || !nrrd_fits_memory(compressed) || !nrrd_fits_memory(expected) || (expected == 0ULL))
    {
        return 0u;
    }
    // the packed and the unpacked bytes end with this call: cells of the temporary tier
    unsigned char *const packed =
        platform_cell_taken((embed_word)compressed, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const unpacked =
        platform_cell_taken((embed_word)expected, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (packed != EMBED_NULL) && (unpacked != EMBED_NULL) &&
             nrrd_fetch(tools, data_path, layout->data_offset, compressed, packed);
    if (ok)
    {
        const EngineBytesRequest request = {packed, compressed, unpacked, expected};
        const long long made = decode(&request);
        ok = (made >= 0LL) && ((unsigned long long)made == expected);
    }
    platform_cell_released(packed, platform_place_g_program_owner);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = unpacked + layout->byte_skip + offset,
                   .bytes = (embed_word)wanted);
    }
    platform_cell_released(unpacked, platform_place_g_program_owner);
    return ok ? 1u : 0u;
}

long nrrd_describe(const EngineDescribeRequest *request)
{
    NrrdLayout layout = nrrd_empty_layout;
    if (!nrrd_layout(request->path, request->member, request->tools, &layout))
    {
        return -1L;
    }
    platform_cell_released(layout.data_path, platform_place_g_program_owner);
    *request->extent = layout.extent;
    return 0L;
}

long long nrrd_read(const EngineArrayRead *request)
{
    NrrdLayout layout = nrrd_empty_layout;
    if (!nrrd_layout(request->path, request->member, request->tools, &layout))
    {
        return -1LL;
    }
    const unsigned long long row_bytes = layout.data_bytes / layout.extent.sizes[0u];
    const int agrees = nrrd_same_extent(&layout.extent, request->extent) && (request->first <= request->end) &&
                       (request->end <= layout.extent.sizes[0u]);
    const unsigned long long offset = agrees ? (request->first * row_bytes) : 0ULL;
    const unsigned long long wanted = agrees ? ((request->end - request->first) * row_bytes) : 0ULL;
    if (!agrees || (wanted > request->out_capacity) || !nrrd_fits_memory(wanted))
    {
        platform_cell_released(layout.data_path, platform_place_g_program_owner);
        return -1LL;
    }
    const char *const data_path = (layout.data_path != EMBED_NULL) ? layout.data_path : request->path;
    const unsigned int copied =
        (wanted == 0ULL) ? 1u
        : (layout.gzip != 0u)
            ? nrrd_inflate(request->tools, data_path, &layout, offset, wanted, request->out)
            : nrrd_fetch(request->tools, data_path, layout.data_offset + offset, wanted, request->out);
    platform_cell_released(layout.data_path, platform_place_g_program_owner);
    if (!copied)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = request->out, .bytes = (embed_word)wanted, .val = 0);
        return -1LL;
    }
    if (layout.big_endian != 0u)
    {
        nrrd_swap(request->out, wanted, layout.extent.element_bytes);
    }
    return (long long)wanted;
}
