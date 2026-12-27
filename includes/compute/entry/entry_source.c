// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_source.c: zip names, the source's type, its description and its bytes
#include "../../base/error_frame/error_note.h"
#include "../../platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "entry_crystal.h"
#include "memoria_operor/memoria_operor.h"

int entry_ends(const char *path, const char *suffix)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = suffix, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    int same = (length >= size);
    for (embed_word at = 0u; same && (at < size); at += 1u)
    {
        const char character = path[length - size + at];
        // Explicit cast reads the byte as its code point
        const char lowered = (char)EMBED_CALL(ascii.lower, AsciiCfg, .byte = (embed_u8)character);
        same = (lowered == suffix[at]);
    }
    return same;
}

static int entry_zip_names(const char *path, const char *member)
{
    EngineError probe;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &probe, .bytes = EMBED_SIZEOF(probe), .val = 0);
    const ZipArchive *const archive = zip_archive_cached(entry_ingest_tools(), path, &probe);
    unsigned long long first = 0ULL;
    unsigned long long count = 0ULL;
    if ((archive == EMBED_NULL) || (zip_folder_find(archive, member, &first, &count) && (count != 0ULL)))
    {
        return archive != EMBED_NULL;
    }
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    int named = 0;
    for (unsigned long long at = 0ULL; (named == 0) && (at < archive->entries); at += 1ULL)
    {
        ZipEntry entry;
        if (!zip_entry_at(archive, at, &entry, &probe))
        {
            return 0;
        }
        const int stem = (entry.name_length >= length) &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = entry.name, .other = member, .bytes = length) == 0);
        named = stem &&
                ((entry.name_length == length) ||
                 ((entry.name_length == (length + 4u)) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = entry.name + length, .other = ".npy", .bytes = 4u) == 0)));
    }
    return named;
}

static EntrySourceType entry_source_type(const char *path, const char *member)
{
    char probe[ENTRY_PATH_CAPACITY];
    static const char *const MARKS[4] = {"zarr.json", ".zarray", ".zgroup", "attributes.json"};
    for (unsigned int mark = 0u; mark < 4u; mark += 1u)
    {
        if (entry_joined(probe, EMBED_SIZEOF(probe), path, MARKS[mark]) && (stack_file_size(probe) >= 0LL))
        {
            return ENTRY_SOURCE_ZARR;
        }
    }
    if (entry_ends(path, ".stack"))
    {
        return ENTRY_SOURCE_STACK;
    }
    // The code reads a file's first bytes once and keeps them with its path. A run that describes many samples of one
    // archive reads its head once
    static char cached_path[ENTRY_PATH_CAPACITY];
    static unsigned char cached_head[352];
    static long long cached_read = -1LL;
    unsigned char head[352];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = head, .bytes = EMBED_SIZEOF(head), .val = 0);
    long long bytes_read = -1LL;
    if ((cached_read >= 0LL) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = cached_path,
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = path, .ci = EMBED_FALSE)))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head, .src = cached_head, .bytes = EMBED_SIZEOF(head));
        bytes_read = cached_read;
    }
    else
    {
        EngineFileRange range;
        range.path = path;
        range.offset = 0ULL;
        range.bytes = EMBED_SIZEOF(head);
        range.out = head;
        bytes_read = stack_file_read(&range);
        const int cacheable =
            (bytes_read >= 0LL) && (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path,
                                               .cap = PLATFORM_TEXT_TO_TERMINATOR) < EMBED_SIZEOF(cached_path));
        cached_read = cacheable ? bytes_read : -1LL;
        if (cacheable)
        {
            EMBED_CALL(
                memor.cpy, MemoriaCfg, .dst = cached_path, .src = path,
                .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cached_head, .src = head, .bytes = EMBED_SIZEOF(head));
        }
    }
    if (bytes_read < 8LL)
    {
        return ENTRY_SOURCE_NONE;
    }
    const unsigned int little_header = (unsigned int)head[0] | ((unsigned int)head[1] << 8u) |
                                       ((unsigned int)head[2] << 16u) | ((unsigned int)head[3] << 24u);
    const unsigned int big_header = ((unsigned int)head[0] << 24u) | ((unsigned int)head[1] << 16u) |
                                    ((unsigned int)head[2] << 8u) | (unsigned int)head[3];
    // A DICOM file holds "DICM" after a preamble of 128 bytes. The preamble may hold the header of another format, as
    // TIFF's, and a reader shall not decide by it (DICOM PS3.10 Sect. 7.1). The prefix thus goes before TIFF's
    if ((bytes_read >= (long long)(DICOM_PREAMBLE_BYTES + 4u)) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head + DICOM_PREAMBLE_BYTES, .other = "DICM", .bytes = 4u) == 0))
    {
        return ENTRY_SOURCE_DICOM;
    }
    if (((head[0] == 'I') && (head[1] == 'I') && ((head[2] == 42u) || (head[2] == 43u)) && (head[3] == 0u)) ||
        ((head[0] == 'M') && (head[1] == 'M') && (head[2] == 0u) && ((head[3] == 42u) || (head[3] == 43u))))
    {
        return ENTRY_SOURCE_TIFF;
    }
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "\x89HDF\r\n\x1a\n", .bytes = 8u) == 0) ||
        entry_ends(path, ".h5") || entry_ends(path, ".hdf5") || entry_ends(path, ".ims"))
    {
        return ENTRY_SOURCE_HDF5;
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "PAR1", .bytes = 4u) == 0)
    {
        return ENTRY_SOURCE_PARQUET;
    }
    // a FITS file opens with its primary header, whose first card is SIMPLE (FITS Standard 4.0, Sect. 4.4.1.1)
    if ((bytes_read >= 10LL) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "SIMPLE  = ", .bytes = 10u) == 0))
    {
        return ENTRY_SOURCE_FITS;
    }
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "PK\x03\x04", .bytes = 4u) == 0) &&
        dicom_zip_has_member(entry_ingest_tools(), path, member))
    {
        return ENTRY_SOURCE_DICOM;
    }
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "PK\x03\x04", .bytes = 4u) == 0) &&
        (member != EMBED_NULL) && !entry_zip_names(path, member))
    {
        return ENTRY_SOURCE_NO_MEMBER;
    }
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "\x93NUMPY", .bytes = 6u) == 0) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "PK\x03\x04", .bytes = 4u) == 0))
    {
        return ENTRY_SOURCE_NPY;
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = head, .other = "NRRD000", .bytes = 7u) == 0)
    {
        return ENTRY_SOURCE_NRRD;
    }
    if ((little_header == 348u) || (big_header == 348u) || (little_header == 540u) || (big_header == 540u) ||
        entry_ends(path, ".nii.gz") || entry_ends(path, ".nii"))
    {
        return ENTRY_SOURCE_NIFTI;
    }
    return ENTRY_SOURCE_NONE;
}

static int entry_source_describe(const char *path, const char *member, EntrySource *source, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = source, .bytes = EMBED_SIZEOF(*source), .val = 0);
    source->type = entry_source_type(path, member);
    source->member = member;
    const EngineIngestTools *const tools = entry_ingest_tools();
    EngineDescribeRequest describe;
    describe.path = path;
    describe.member = member;
    describe.tools = tools;
    describe.extent = &source->extent;
    describe.error = error;
    {
        VerbaLinea buffer_line = mmgr_line_over(source->path, EMBED_SIZEOF(source->path));
        mmgr_line_put(&buffer_line, path);
        (void)mmgr_line_finish(&buffer_line);
    }
    switch (source->type)
    {
    case ENTRY_SOURCE_ZARR: {
        const int ok = entry_zarr_describe(path, member, &source->layout, source->path, EMBED_SIZEOF(source->path));
        source->extent = source->layout.extent;
        return ok;
    }
    case ENTRY_SOURCE_TIFF:
        return tiff_describe(&describe) == 0L;
    case ENTRY_SOURCE_HDF5:
        return hdf5_describe(&describe) == 0L;
    case ENTRY_SOURCE_NPY:
        return npy_describe(&describe) == 0L;
    case ENTRY_SOURCE_DICOM:
        return dicom_describe(&describe) == 0L;
    case ENTRY_SOURCE_NRRD:
        return nrrd_describe(&describe) == 0L;
    case ENTRY_SOURCE_NIFTI:
        return nifti_describe(&describe) == 0L;
    case ENTRY_SOURCE_PARQUET:
        return parquet_describe(&describe) == 0L;
    case ENTRY_SOURCE_FITS:
        return fits_describe(&describe) == 0L;
    case ENTRY_SOURCE_STACK: {
        unsigned int header[4] = {0u, 0u, 0u, 0u};
        PlatformFile *const stack = stack_open(path, header);
        if (stack == EMBED_NULL)
        {
            return 0;
        }
        platform_file_close(stack);
        source->extent.rank = 4u;
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            source->extent.sizes[axis] = header[axis];
            source->extent.axes[axis] = "tzyx"[axis];
        }
        source->extent.element_bytes = 2u;
        source->extent.element_type = ENGINE_ELEMENT_UNSIGNED;
        return 1;
    }
    case ENTRY_SOURCE_NO_MEMBER: {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_put(&engine_note.line, ": the archive contains no member named ");
        mmgr_line_put(&engine_note.line, member);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
        return ENGINE_CHECK(0, member, error, ENGINE_ERROR_REQUEST);
    }
    default: {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_put(&engine_note.line, ": not a dataset format the engine reads\n");
        engine_note_written(&engine_note);
        return 0;
    }
    }
}

static long long entry_source_bytes(const EntrySource *source, unsigned char *out, unsigned long long capacity,
                                    EngineSideBytes *side, EngineError *error)
{
    const EngineIngestTools *const tools = entry_ingest_tools();
    EngineArrayRead read;
    read.path = source->path;
    read.member = source->member;
    read.tools = tools;
    read.extent = &source->extent;
    read.first = 0ULL;
    read.end = source->extent.sizes[0];
    read.out = out;
    read.out_capacity = capacity;
    read.side = side;
    read.error = error;
    switch (source->type)
    {
    case ENTRY_SOURCE_ZARR: {
        ZarrReadRequest zarr;
        zarr.root = source->path;
        zarr.layout = &source->layout;
        zarr.tools = tools;
        zarr.first = 0ULL;
        zarr.end = source->extent.sizes[0];
        zarr.out = out;
        zarr.out_capacity = capacity;
        zarr.low = EMBED_NULL;
        zarr.high = EMBED_NULL;
        return zarr_read(&zarr);
    }
    case ENTRY_SOURCE_TIFF:
        return tiff_read(&read);
    case ENTRY_SOURCE_HDF5:
        return hdf5_read(&read);
    case ENTRY_SOURCE_NPY:
        return npy_read(&read);
    case ENTRY_SOURCE_DICOM:
        return dicom_read(&read);
    case ENTRY_SOURCE_NRRD:
        return nrrd_read(&read);
    case ENTRY_SOURCE_NIFTI:
        return nifti_read(&read);
    case ENTRY_SOURCE_PARQUET:
        return parquet_read(&read);
    case ENTRY_SOURCE_FITS:
        return fits_read(&read);
    case ENTRY_SOURCE_STACK:
        return stack_read_uncached(source->path, capacity / 2ULL, (unsigned short *)out) ? (long long)capacity : -1LL;
    default:
        return -1LL;
    }
}

// The crystal's name of each source type (kcr.h), by EntrySourceType. A type that reads no file names none
static const unsigned long long ENTRY_SOURCE_PARENTS[ENTRY_SOURCE_FITS + 1] = {0ULL,
                                                                               KREP_PARENT_ZARR,
                                                                               KREP_PARENT_TIFF,
                                                                               KREP_PARENT_HDF5,
                                                                               KREP_PARENT_NPY,
                                                                               KREP_PARENT_NRRD,
                                                                               KREP_PARENT_NIFTI,
                                                                               KREP_PARENT_STACK,
                                                                               KREP_PARENT_DICOM,
                                                                               0ULL,
                                                                               KREP_PARENT_PARQUET,
                                                                               KREP_PARENT_FITS};

EMBED_STATIC_ASSERT(ENGINE_ARRAY_RANK <= KREP_PARENT_AXES_MAX,
                    "every axis of a source has its letter in the axes word");

unsigned int entry_parent_format(const char *path)
{
    return (unsigned int)ENTRY_SOURCE_PARENTS[entry_source_type(path, EMBED_NULL)];
}

// The file that the read took its lanes from, in the crystal's words: what a bridge needs to undo the read
static void entry_source_parent(const EntrySource *source, const char axes[ENGINE_ARRAY_RANK], int channel_axis,
                                unsigned int channel, EngineParent *parent)
{
    const EngineArrayExtent *const extent = &source->extent;
    parent->format = ENTRY_SOURCE_PARENTS[source->type];
    parent->element = KREP_PARENT_ELEMENT(extent->element_bytes, extent->element_type);
    parent->axes = 0ULL;
    for (unsigned int axis = 0u; axis < extent->rank; axis += 1u)
    {
        parent->axes |= (unsigned long long)(unsigned char)axes[axis] << (8u * axis);
    }
    parent->channels = (channel_axis >= 0) ? extent->sizes[channel_axis] : 1ULL;
    parent->channel = (channel_axis >= 0) ? channel : 0u;
}

long engine_source_read(const EngineSourceRequest *request, unsigned long long extent[4], unsigned short **volume)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    EngineError *const error = request->error;
    *volume = EMBED_NULL;
    EntrySource *const source = (EntrySource *)platform_cell_cleared(
        1u, EMBED_SIZEOF(EntrySource), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((ENGINE_CHECK(source != EMBED_NULL, &source, error, ENGINE_ERROR_RESOURCE) == 0) ||
        (entry_source_describe(request->path, request->member, source, error) == 0))
    {
        platform_cell_released(source, platform_place_g_program_owner);
        return ENGINE_ERROR;
    }
    const EngineArrayExtent *const array_extent = &source->extent;
    const unsigned int rank = array_extent->rank;
    char axes[ENGINE_ARRAY_RANK];
    const embed_word stated =
        (request->axes != EMBED_NULL)
            ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = request->axes, .cap = PLATFORM_TEXT_TO_TERMINATOR)
            : 0u;
    int ok = (rank != 0u) && ((request->axes == EMBED_NULL) || (stated == rank));
    // a c axis, at max one, gives its lanes at the channel requested; every other axis is one of t z y x
    int channel_axis = -1;
    for (unsigned int axis = 0u; ok && (axis < rank); axis += 1u)
    {
        axes[axis] = (request->axes != EMBED_NULL) ? request->axes[axis] : array_extent->axes[axis];
        const int channel = (axes[axis] == 'c') && (channel_axis < 0) && (request->channel < array_extent->sizes[axis]);
        channel_axis = channel ? (int)axis : channel_axis;
        ok = (axes[axis] == 't') || (axes[axis] == 'z') || (axes[axis] == 'y') || (axes[axis] == 'x') || channel;
    }
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, request->path);
            mmgr_line_put(&engine_note.line, ": the source's ");
            mmgr_line_decimal(&engine_note.line, rank, 1u);
            mmgr_line_put(&engine_note.line, " axes are not all named t z y x and one c containing channel ");
            mmgr_line_decimal(&engine_note.line, request->channel, 1u);
            mmgr_line_put(&engine_note.line,
                          "; name them in the .cfg's input axes and the channel in its input channel");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(source, platform_place_g_program_owner);
        return ENGINE_ERROR;
    }
    const int one_channel = (channel_axis < 0) || (array_extent->sizes[channel_axis] == 1ULL);
    if ((array_extent->element_bytes != 1u) && (array_extent->element_bytes != 2u) &&
        (array_extent->element_bytes != 4u) && (array_extent->element_bytes != 8u))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, request->path);
            mmgr_line_put(&engine_note.line, ": ");
            mmgr_line_decimal(&engine_note.line, array_extent->element_bytes, 1u);
            mmgr_line_put(&engine_note.line, " byte ");
            mmgr_line_put(&engine_note.line,
                          (array_extent->element_type == ENGINE_ELEMENT_FLOAT)
                              ? "float"
                              : ((array_extent->element_type == ENGINE_ELEMENT_SIGNED) ? "signed" : "unsigned"));
            mmgr_line_put(&engine_note.line,
                          " elements are not supported; the engine takes elements of 1, 2, 4 and 8 bytes");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(source, platform_place_g_program_owner);
        return ENGINE_ERROR;
    }
    int placed[4] = {-1, -1, -1, -1};
    unsigned long long stride[ENGINE_ARRAY_RANK];
    unsigned long long elements = 1ULL;
    for (unsigned int axis = rank; axis > 0u; axis -= 1u)
    {
        stride[axis - 1u] = elements;
        elements *= array_extent->sizes[axis - 1u];
    }
    for (unsigned int target = 0u; ok && (target < 4u); target += 1u)
    {
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            ok = ok && !((axes[axis] == "tzyx"[target]) && (placed[target] >= 0));
            placed[target] = (axes[axis] == "tzyx"[target]) ? (int)axis : placed[target];
        }
        extent[target] = (placed[target] >= 0) ? array_extent->sizes[placed[target]] : 1ULL;
    }
    int ordered = ok;
    int last = -1;
    for (unsigned int target = 0u; target < 4u; target += 1u)
    {
        ordered = ordered && ((placed[target] < 0) || (placed[target] > last));
        last = (placed[target] >= 0) ? placed[target] : last;
    }
    // An element wider than a lane goes in as planes of 16-bit words, the most significant word first. The planes
    // lie along t, each a whole lattice and a tower of its own (compression.h). A lane holds one word, and the lift
    // never takes a high word against a low one
    const unsigned int planes = entry_parent_planes(KREP_PARENT_ELEMENT(array_extent->element_bytes, 0u));
    extent[0] *= planes;
    const unsigned long long bytes = elements * array_extent->element_bytes;
    unsigned char *const raw = ok ? (unsigned char *)platform_cell_taken(
                                        (embed_word)bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                                  : EMBED_NULL;
    ok =
        ok && (raw != EMBED_NULL) && (entry_source_bytes(source, raw, bytes, request->side, error) == (long long)bytes);
    if (ok == 0)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, request->path);
            mmgr_line_put(&engine_note.line, ": the source was not read whole");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_cell_released(raw, platform_place_g_program_owner);
        platform_cell_released(source, platform_place_g_program_owner);
        return ENGINE_ERROR;
    }
    const int signed_lanes = (array_extent->element_type == ENGINE_ELEMENT_SIGNED);
    const unsigned int lane_offset = signed_lanes ? 0x8000u : 0u;
    if (request->lane_offset != EMBED_NULL)
    {
        *request->lane_offset = lane_offset;
    }
    if (request->parent != EMBED_NULL)
    {
        entry_source_parent(source, axes, channel_axis, request->channel, request->parent);
    }
    if (ordered && one_channel && (array_extent->element_bytes == 2u))
    {
        unsigned short *const words = (unsigned short *)raw;
        for (unsigned long long word = 0ULL; signed_lanes && (word < elements); word += 1ULL)
        {
            // a two's complement word plus 2^15 is the word with its top bit flipped, exactly, and stays 16 bits
            words[word] = (unsigned short)(words[word] ^ 0x8000u);
        }
        *volume = words;
        platform_cell_released(source, platform_place_g_program_owner);
        return 0L;
    }
    unsigned short *const lanes =
        (unsigned short *)platform_cell_taken((embed_word)elements * planes * EMBED_SIZEOF(unsigned short),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (lanes == EMBED_NULL)
    {
        platform_cell_released(raw, platform_place_g_program_owner);
        platform_cell_released(source, platform_place_g_program_owner);
        return ENGINE_ERROR;
    }
    const unsigned int element_bytes = array_extent->element_bytes;
    const unsigned long long times = extent[0] / planes;
    unsigned long long at = 0ULL;
    for (unsigned int plane = 0u; plane < planes; plane += 1u)
    {
        // the plane's word sits this far into the element's little-endian bytes
        const unsigned long long word_at = 2ULL * (planes - 1u - plane);
        // only the most significant word of a signed element carries its sign, and only it shifts by 2^15
        const int shifted_plane = signed_lanes && (plane == 0u);
        for (unsigned long long time = 0ULL; time < times; time += 1ULL)
        {
            for (unsigned long long depth = 0ULL; depth < extent[1]; depth += 1ULL)
            {
                for (unsigned long long row = 0ULL; row < extent[2]; row += 1ULL)
                {
                    for (unsigned long long column = 0ULL; column < extent[3]; column += 1ULL)
                    {
                        const unsigned long long where[4] = {time, depth, row, column};
                        unsigned long long from =
                            (channel_axis >= 0) ? ((unsigned long long)request->channel * stride[channel_axis]) : 0ULL;
                        for (unsigned int target = 0u; target < 4u; target += 1u)
                        {
                            from += (placed[target] >= 0) ? (where[target] * stride[placed[target]]) : 0ULL;
                        }
                        const unsigned char *const element = raw + (from * element_bytes) + word_at;
                        const unsigned int word = (element_bytes == 1u)
                                                      ? (unsigned int)element[0]
                                                      : ((unsigned int)element[0] | ((unsigned int)element[1] << 8u));
                        const unsigned int sign_bit = (element_bytes == 1u) ? 0x80u : 0x8000u;
                        const unsigned int value_span = (element_bytes == 1u) ? 0x100u : 0x10000u;
                        const unsigned int shifted =
                            ((word & sign_bit) != 0u) ? ((lane_offset + word) - value_span) : (lane_offset + word);
                        // an unsigned word, or a signed one plus 2^15, lies in 0 to 65535 and fits in an unsigned
                        // short
                        lanes[at] = (unsigned short)(shifted_plane ? shifted : word);
                        at += 1ULL;
                    }
                }
            }
        }
    }
    platform_cell_released(raw, platform_place_g_program_owner);
    platform_cell_released(source, platform_place_g_program_owner);
    *volume = lanes;
    return 0L;
}

// The parent's shape from the crystal's words, each of its axes in its own order. A t z y x axis is as long as the
// lanes' axis of its letter. A c axis is 1 long, since the lanes hold one channel. A lanes' axis that the parent
// lacks is 1 long. The parent's axes are those that the source read named. Any other shape is thus a broken head
int entry_parent_shape(const EngineStream *stream, unsigned int *rank, unsigned long long sizes[ENGINE_ARRAY_RANK],
                       char axes[ENGINE_ARRAY_RANK], int placed[4], EngineError *error)
{
    const EngineParent *const parent = &stream->parent;
    for (unsigned int target = 0u; target < 4u; target += 1u)
    {
        placed[target] = -1;
    }
    unsigned int count = 0u;
    int ok = 1;
    while (ok && (count < ENGINE_ARRAY_RANK) && (((parent->axes >> (8u * count)) & 0xFFULL) != 0ULL))
    {
        const char letter = (char)((parent->axes >> (8u * count)) & 0xFFULL);
        axes[count] = letter;
        sizes[count] = 1ULL;
        for (unsigned int target = 0u; target < 4u; target += 1u)
        {
            const int named = (letter == "tzyx"[target]);
            ok = ok && !(named && (placed[target] >= 0));
            placed[target] = named ? (int)count : placed[target];
            sizes[count] = named ? stream->extent[target] : sizes[count];
        }
        ok = ok && ((letter == 'c') || (letter == 't') || (letter == 'z') || (letter == 'y') || (letter == 'x'));
        count += 1u;
    }
    // the lanes' t axis is the parent's t times the planes of its element (engine_source_read)
    const unsigned long long planes = entry_parent_planes(parent->element);
    ok = ok && ((stream->extent[0] % planes) == 0ULL);
    if (ok && (placed[0] >= 0))
    {
        sizes[placed[0]] = stream->extent[0] / planes;
    }
    for (unsigned int target = 0u; target < 4u; target += 1u)
    {
        ok = ok && ((placed[target] >= 0) || (stream->extent[target] == ((target == 0u) ? planes : 1ULL)));
    }
    *rank = count;
    return ENGINE_CHECK(ok && (count != 0u) && (stream->parent.channels == 1ULL), &stream->parent, error,
                        ENGINE_ERROR_REQUEST);
}

// The planes of 16-bit words that one element of the parent spreads over in the lanes. That is 1 for an element of
// a byte or two, and the element's words above that
unsigned int entry_parent_planes(unsigned long long element)
{
    const unsigned int element_bytes = KREP_PARENT_ELEMENT_BYTES(element);
    return (element_bytes <= 2u) ? 1u : (element_bytes / 2u);
}

// The walk between a crystal's lanes and its parent's elements. It holds the parent's strides, the axis of each of t z
// y x, and the words of an element. Each element's bytes lie little end first in the parent's own order
typedef struct
{
    int placed[4];
    unsigned long long stride[ENGINE_ARRAY_RANK];
    unsigned int element_bytes;
    unsigned int planes;
    unsigned long long times;
    unsigned long long mask;
    unsigned long long offset;
} EntryParentWalk;

// The walk of `stream` over `capacity` bytes of elements. 1, or 0 with the error set where the stream's lanes are not
// its parent's elements or the elements pass `capacity`
static int entry_parent_walk(const EngineStream *stream, unsigned long long capacity, EntryParentWalk *walk,
                             EngineError *error)
{
    unsigned int rank = 0u;
    unsigned long long sizes[ENGINE_ARRAY_RANK];
    char axes[ENGINE_ARRAY_RANK];
    if (!entry_parent_shape(stream, &rank, sizes, axes, walk->placed, error))
    {
        return 0;
    }
    walk->element_bytes = KREP_PARENT_ELEMENT_BYTES(stream->parent.element);
    const int signed_lanes = (KREP_PARENT_ELEMENT_TYPE(stream->parent.element) == ENGINE_ELEMENT_SIGNED);
    walk->planes = entry_parent_planes(stream->parent.element);
    unsigned long long elements = 1ULL;
    for (unsigned int axis = rank; axis > 0u; axis -= 1u)
    {
        walk->stride[axis - 1u] = elements;
        elements *= sizes[axis - 1u];
    }
    walk->mask = (walk->element_bytes == 1u) ? 0xFFULL : 0xFFFFULL;
    // a signed source's lanes are its words plus 2^15, and an unsigned one's are its words
    walk->offset = signed_lanes ? 0x8000ULL : 0ULL;
    walk->times = stream->extent[0] / walk->planes;
    return ENGINE_CHECK(((elements * walk->planes) == entry_lanes(stream->extent)) &&
                            ((elements * walk->element_bytes) <= capacity) && (stream->lane_offset == walk->offset),
                        stream, error, ENGINE_ERROR_REQUEST);
}

// the place of the element at t z y x in the parent's own order
static unsigned long long entry_parent_place(const EntryParentWalk *walk, unsigned long long time,
                                             unsigned long long depth, unsigned long long row,
                                             unsigned long long column)
{
    const unsigned long long where[4] = {time, depth, row, column};
    unsigned long long to = 0ULL;
    for (unsigned int target = 0u; target < 4u; target += 1u)
    {
        to += (walk->placed[target] >= 0) ? (where[target] * walk->stride[walk->placed[target]]) : 0ULL;
    }
    return to;
}

// The lanes put back as the parent's elements, each its bytes little end first, in the parent's own order: the
// reverse of engine_source_read. A lane outside the parent's element is a broken crystal, and the call errors
int entry_parent_elements(const unsigned short *lanes, const EngineStream *stream, unsigned char *out,
                          unsigned long long capacity, EngineError *error)
{
    EntryParentWalk walk;
    if (!entry_parent_walk(stream, capacity, &walk, error))
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    unsigned long long outside = 0ULL;
    for (unsigned int plane = 0u; plane < walk.planes; plane += 1u)
    {
        const unsigned long long word_at = 2ULL * (walk.planes - 1u - plane);
        // the read shifted the most significant word of a signed element alone (engine_source_read)
        const unsigned long long plane_offset = (plane == 0u) ? walk.offset : 0ULL;
        for (unsigned long long time = 0ULL; time < walk.times; time += 1ULL)
        {
            for (unsigned long long depth = 0ULL; depth < stream->extent[1]; depth += 1ULL)
            {
                for (unsigned long long row = 0ULL; row < stream->extent[2]; row += 1ULL)
                {
                    for (unsigned long long column = 0ULL; column < stream->extent[3]; column += 1ULL)
                    {
                        // The lane less the offset, kept to the element's bits, is the two's complement word of a
                        // signed element. For an unsigned element it is the word, which must fit the element
                        const unsigned long long lane = (unsigned long long)lanes[at];
                        const unsigned long long word = (lane - plane_offset) & walk.mask;
                        outside += ((plane_offset == 0ULL) && (lane > walk.mask)) ? 1ULL : 0ULL;
                        unsigned char *const element =
                            out + (entry_parent_place(&walk, time, depth, row, column) * walk.element_bytes) + word_at;
                        element[0] = (unsigned char)(word & 0xFFULL);
                        if (walk.element_bytes != 1u)
                        {
                            element[1] = (unsigned char)(word >> 8u);
                        }
                        at += 1ULL;
                    }
                }
            }
        }
    }
    return ENGINE_CHECK(outside == 0ULL, &outside, error, ENGINE_ERROR_LOGIC);
}

int entry_parent_lanes(const unsigned char *elements, unsigned long long count, const EngineStream *stream,
                       unsigned short *lanes, EngineError *error)
{
    EntryParentWalk walk;
    if (!entry_parent_walk(stream, count, &walk, error))
    {
        return 0;
    }
    const unsigned long long sign = (walk.mask + 1ULL) >> 1u;
    unsigned long long at = 0ULL;
    for (unsigned int plane = 0u; plane < walk.planes; plane += 1u)
    {
        const unsigned long long word_at = 2ULL * (walk.planes - 1u - plane);
        const unsigned long long plane_offset = (plane == 0u) ? walk.offset : 0ULL;
        for (unsigned long long time = 0ULL; time < walk.times; time += 1ULL)
        {
            for (unsigned long long depth = 0ULL; depth < stream->extent[1]; depth += 1ULL)
            {
                for (unsigned long long row = 0ULL; row < stream->extent[2]; row += 1ULL)
                {
                    for (unsigned long long column = 0ULL; column < stream->extent[3]; column += 1ULL)
                    {
                        const unsigned char *const element =
                            elements + (entry_parent_place(&walk, time, depth, row, column) * walk.element_bytes) +
                            word_at;
                        const unsigned long long word =
                            (unsigned long long)element[0] |
                            ((walk.element_bytes != 1u) ? ((unsigned long long)element[1] << 8u) : 0ULL);
                        // A signed element's top word plus 2^15 lies in 0 to 65535, its sign bit taken as the read
                        // takes it. Any other word is the lane as it is
                        const unsigned long long lane = ((plane_offset != 0ULL) && ((word & sign) != 0ULL))
                                                            ? ((plane_offset + word) - (walk.mask + 1ULL))
                                                            : (plane_offset + word);
                        lanes[at] = (unsigned short)(lane & 0xFFFFULL);
                        at += 1ULL;
                    }
                }
            }
        }
    }
    return 1;
}

// 1 where the crystal's parent has a bridge that writes it again. A TIFF file has one only where its read filled the
// side bytes. Its chunks then hold uncompressed or lossless JPEG samples, which give the chunks back
int entry_parent_bridged(const EngineParent *parent, const EngineSideBytes *side)
{
    return (parent->format == KREP_PARENT_DICOM) || (parent->format == KREP_PARENT_FITS) ||
           ((parent->format == KREP_PARENT_TIFF) && (side->leaves != 0ULL));
}

// Each member of the parent written again from its elements and the side bytes of its construction set. Where `each`
// is not EMBED_NULL, the call hands it each member with its name. Every member's bytes and CRC-32 must be those that
// the source read gave. A crystal whose parent does not come back byte for byte is broken. The call errors at the first
// member that differs
int entry_parent_members(const EngineParent *parent, const EngineSideBytes *side, const unsigned char *elements,
                         unsigned long long count, EntryMemberEach each, void *context, EngineError *error)
{
    const unsigned long long leaves = side->leaves;
    const unsigned long long pixels = count * KREP_PARENT_ELEMENT_BYTES(parent->element);
    // the read gave the series slice after slice in the order of the side's leaves, each slice as many bytes as the
    // next
    if (!ENGINE_CHECK(entry_parent_bridged(parent, side) && (leaves != 0ULL) && ((pixels % leaves) == 0ULL), parent,
                      error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned long long slice_bytes = pixels / leaves;
    unsigned long long largest = 0ULL;
    for (unsigned long long leaf = 0ULL; leaf < leaves; leaf += 1ULL)
    {
        largest = (side->member_bytes[leaf] > largest) ? side->member_bytes[leaf] : largest;
    }
    // the cell takes one byte more, and so the largest word would wrap to a cell of no bytes
    if (!ENGINE_CHECK((largest + 1ULL) != 0ULL, side, error, ENGINE_ERROR_LOGIC))
    {
        return 0;
    }
    unsigned char *const member = (unsigned char *)platform_cell_taken(
        (embed_word)largest + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK(member != EMBED_NULL, &member, error, ENGINE_ERROR_RESOURCE);
    for (unsigned long long leaf = 0ULL; ok && (leaf < leaves); leaf += 1ULL)
    {
        const unsigned char *const slice = elements + (leaf * slice_bytes);
        const long long written = (parent->format == KREP_PARENT_FITS)
                                      ? fits_member_write(side, leaf, slice, slice_bytes, member, largest, error)
                                  : (parent->format == KREP_PARENT_TIFF)
                                      ? tiff_member_write(side, leaf, slice, slice_bytes, member, largest, error)
                                      : dicom_member_write(side, leaf, slice, slice_bytes, member, largest, error);
        ok = (written >= 0LL) &&
             ENGINE_CHECK(((unsigned long long)written == side->member_bytes[leaf]) &&
                              (zip_crc32(member, (unsigned long long)written) == side->member_crc[leaf]),
                          &side->member_crc[leaf], error, ENGINE_ERROR_LOGIC);
        const unsigned long long name_at = side->name_start[leaf];
        ok =
            ok && ((each == EMBED_NULL) || each(context, side->names + name_at, side->name_start[leaf + 1ULL] - name_at,
                                                member, (unsigned long long)written));
    }
    platform_cell_released(member, platform_place_g_program_owner);
    return ok;
}

int engine_source_find(const char *source, const char *sample, char *out, embed_word capacity)
{
    for (unsigned int suffix = 0u; suffix < ENTRY_SOURCE_SUFFIX_COUNT; suffix += 1u)
    {
        VerbaLinea formed_line_1 = mmgr_line_over(out, capacity);
        mmgr_line_put(&formed_line_1, source);
        mmgr_line_put(&formed_line_1, "/");
        mmgr_line_put(&formed_line_1, sample);
        mmgr_line_put(&formed_line_1, ENTRY_SOURCE_SUFFIXES[suffix]);
        (void)mmgr_line_finish(&formed_line_1);
        const int written = (int)formed_line_1.at;
        if ((written > 0) && ((embed_word)written < capacity) && entry_exists(out))
        {
            return 1;
        }
    }
    return 0;
}

long engine_source_lanes(const char *source, const char *sample, unsigned long long *lanes, EngineError *error)
{
    // the code finds the sample's source as ingest finds it, and only describes it. It reads no voxel
    if ((error == EMBED_NULL) || (lanes == EMBED_NULL))
    {
        return ENGINE_ERROR;
    }
    *lanes = 0ULL;
    char path[ENTRY_PATH_CAPACITY];
    const int archived = (source != EMBED_NULL) && entry_is_file(source);
    int placed = 0;
    if ((sample != EMBED_NULL) && archived)
    {
        // an archive is its own path
        VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&path_line, source);
        (void)mmgr_line_finish(&path_line);
        placed = (int)path_line.at > 0;
    }
    else if ((source != EMBED_NULL) && (sample != EMBED_NULL))
    {
        placed = engine_source_find(source, sample, path, EMBED_SIZEOF(path));
    }
    EntrySource *const described =
        placed ? (EntrySource *)platform_cell_cleared(1u, EMBED_SIZEOF(EntrySource), platform_place_g_program_owner,
                                                      PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
    int ok = ENGINE_CHECK(placed != 0, sample, error, ENGINE_ERROR_REQUEST) &&
             ENGINE_CHECK(described != EMBED_NULL, &described, error, ENGINE_ERROR_RESOURCE) &&
             entry_source_describe(path, archived ? sample : EMBED_NULL, described, error);
    unsigned long long elements = ok ? 1ULL : 0ULL;
    for (unsigned int axis = 0u; ok && (axis < described->extent.rank); axis += 1u)
    {
        const unsigned long long extent = described->extent.sizes[axis];
        ok = (extent != 0ULL) && (elements <= (~0ULL / extent));
        elements = ok ? (elements * extent) : 0ULL;
    }
    platform_cell_released(described, platform_place_g_program_owner);
    *lanes = elements;
    return (ok && (elements != 0ULL)) ? 0L : ENGINE_ERROR;
}
