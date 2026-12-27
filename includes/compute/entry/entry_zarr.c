// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_zarr.c: zarr v2 and v3, n5, and their description
#include "../../base/error_frame/error_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "entry_crystal.h"
#include "memoria_operor/memoria_operor.h"

// The level and checksum flag of a zstd codec's `configuration` into `chain`. A level may be below 0, and the JSON
// number then starts with a minus sign. An absent setting takes libzstd's default. The answer is 1, or 0 for a
// setting of another kind
static int entry_zarr_zstd_recipe(const EntryJson *json, unsigned int configuration, ZarrChain *chain)
{
    chain->zstd_level = 0;
    chain->zstd_checksum = 0u;
    const unsigned int level = (configuration != 0u) ? entry_json_at(json, configuration, "level") : 0u;
    const unsigned int checksum = (configuration != 0u) ? entry_json_at(json, configuration, "checksum") : 0u;
    if (level != 0u)
    {
        CfgJsonToken magnitude = json->tokens[level];
        const int negative = (magnitude.type == CFG_JSON_NUMBER) && (json->text[magnitude.start] == '-');
        magnitude.start += negative ? 1u : 0u;
        unsigned long long value = 0ULL;
        // libzstd's levels run from -131072 to 22. A level past 2^17 thus names none
        if (!cfg_json_unsigned(json->text, &magnitude, &value) || (value > (1ULL << 17u)))
        {
            return 0;
        }
        chain->zstd_level = negative ? -(int)value : (int)value;
    }
    if (checksum != 0u)
    {
        const CfgJsonType type = json->tokens[checksum].type;
        if ((type != CFG_JSON_TRUE) && (type != CFG_JSON_FALSE))
        {
            return 0;
        }
        chain->zstd_checksum = (type == CFG_JSON_TRUE) ? 1u : 0u;
    }
    return 1;
}

static int entry_zarr_v3_chain(const EntryJson *json, unsigned int codecs, ZarrLayout *layout, int inner)
{
    ZarrChain *const chain = (inner != 0) ? &layout->inner_chain : &layout->chain;
    if ((codecs == 0u) || (json->tokens[codecs].type != CFG_JSON_ARRAY))
    {
        return 0;
    }
    const unsigned int rank = layout->extent.rank;
    int bytes_seen = 0;
    for (unsigned int at = 0u; at < json->tokens[codecs].count; at += 1u)
    {
        const unsigned int codec = entry_json_element(json, codecs, at);
        const unsigned int configuration = entry_json_at(json, codec, "configuration");
        char name[64];
        if ((entry_json_text(json, entry_json_at(json, codec, "name"), name, EMBED_SIZEOF(name)) == 0) ||
            (chain->crc32c != 0u))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  zarr: a codec is unnamed, or follows crc32c");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 0;
        }
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "bytes",
                       .ci = EMBED_FALSE))
        {
            char endian[16] = "little";
            const unsigned int stated = entry_json_at(json, configuration, "endian");
            if ((stated != 0u) && (entry_json_text(json, stated, endian, EMBED_SIZEOF(endian)) == 0))
            {
                return 0;
            }
            layout->big_endian = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = endian,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "big", .ci = EMBED_FALSE))
                                     ? 1u
                                     : 0u;
            bytes_seen = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "transpose", .ci = EMBED_FALSE))
        {
            unsigned long long order[ENGINE_ARRAY_RANK];
            unsigned int count = 0u;
            if ((bytes_seen != 0) ||
                (entry_json_list(json, entry_json_at(json, configuration, "order"), order, &count, ENGINE_ARRAY_RANK) ==
                 0) ||
                (count != rank))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line,
                                  "  zarr: transpose is supported only as an order list before bytes");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 0;
            }
            for (unsigned int axis = 0u; axis < rank; axis += 1u)
            {
                layout->order[axis] = (unsigned int)order[axis];
            }
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "sharding_indexed", .ci = EMBED_FALSE))
        {
            unsigned int count = 0u;
            if ((inner != 0) || (at != 0u) ||
                (entry_json_list(json, entry_json_at(json, configuration, "chunk_shape"), layout->inner, &count,
                                 ENGINE_ARRAY_RANK) == 0) ||
                (count != rank) ||
                (entry_zarr_v3_chain(json, entry_json_at(json, configuration, "codecs"), layout, 1) == 0))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line,
                                  "  zarr: sharding_indexed is supported only as the first codec, with its own chain");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 0;
            }
            layout->sharded = 1u;
            const unsigned int index = entry_json_at(json, configuration, "index_codecs");
            for (unsigned int element = 0u; (index != 0u) && (element < json->tokens[index].count); element += 1u)
            {
                const unsigned int step = entry_json_element(json, index, element);
                char step_name[64];
                char endian[16] = "little";
                if (entry_json_text(json, entry_json_at(json, step, "name"), step_name, EMBED_SIZEOF(step_name)) == 0)
                {
                    return 0;
                }
                const unsigned int stated = entry_json_at(json, entry_json_at(json, step, "configuration"), "endian");
                if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = step_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "bytes", .ci = EMBED_FALSE)) &&
                    (stated != 0u) && entry_json_text(json, stated, endian, EMBED_SIZEOF(endian)))
                {
                    layout->index_big_endian =
                        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = endian, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "big", .ci = EMBED_FALSE))
                            ? 1u
                            : 0u;
                }
                layout->index_chain.crc32c |=
                    (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = step_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "crc32c", .ci = EMBED_FALSE))
                        ? 1u
                        : 0u;
                layout->index_chain.count +=
                    ((!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = step_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "bytes", .ci = EMBED_FALSE)) &&
                     (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = step_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "crc32c", .ci = EMBED_FALSE)))
                        ? 1u
                        : 0u;
            }
            char location[16] = "end";
            const unsigned int placed = entry_json_at(json, configuration, "index_location");
            if ((placed != 0u) && (entry_json_text(json, placed, location, EMBED_SIZEOF(location)) == 0))
            {
                return 0;
            }
            layout->index_at_start =
                (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = location, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "start", .ci = EMBED_FALSE))
                    ? 1u
                    : 0u;
            bytes_seen = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "crc32c", .ci = EMBED_FALSE))
        {
            chain->crc32c = 1u;
        }
        else
        {
            EngineCodec byte_codec = ENGINE_CODEC_RAW;
            if ((bytes_seen == 0) || (entry_codec_named(name, &byte_codec) == 0) || (chain->count >= ZARR_CODECS))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "  zarr: the codec ");
                    mmgr_line_put(&engine_note.line, name);
                    mmgr_line_put(&engine_note.line, " is not supported here");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 0;
            }
            chain->codec[chain->count] = byte_codec;
            chain->count += 1u;
            if ((byte_codec == ENGINE_CODEC_ZSTD) && !entry_zarr_zstd_recipe(json, configuration, chain))
            {
                return 0;
            }
        }
    }
    return bytes_seen;
}

static void entry_fill(const EntryJson *json, unsigned int token, ZarrLayout *layout)
{
    unsigned long long value = 0ULL;
    const int counted = (token != 0u) && cfg_json_unsigned(json->text, &json->tokens[token], &value);
    for (unsigned int place = 0u; place < 8u; place += 1u)
    {
        layout->fill[place] = (counted != 0) ? (unsigned char)((value >> (8u * place)) & 0xFFULL) : 0u;
    }
}

static int entry_zarr_v3(const EntryJson *json, ZarrLayout *layout)
{
    unsigned int rank = 0u;
    char type[32];
    if ((entry_json_list(json, entry_json_at(json, 0u, "shape"), layout->extent.sizes, &rank, ENGINE_ARRAY_RANK) ==
         0) ||
        (rank == 0u) || (entry_json_text(json, entry_json_at(json, 0u, "data_type"), type, EMBED_SIZEOF(type)) == 0) ||
        (entry_element_named(type, &layout->extent, &layout->big_endian) == 0))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  zarr: the array's shape or data type is not supported");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    layout->extent.rank = rank;
    unsigned int chunk_rank = 0u;
    const unsigned int grid = entry_json_at(json, entry_json_at(json, 0u, "chunk_grid"), "configuration");
    if ((entry_json_list(json, entry_json_at(json, grid, "chunk_shape"), layout->chunk, &chunk_rank,
                         ENGINE_ARRAY_RANK) == 0) ||
        (chunk_rank != rank))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  zarr: only a regular chunk grid is supported");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    const unsigned int encoding = entry_json_at(json, 0u, "chunk_key_encoding");
    char encoding_name[16] = "default";
    char separator[4] = "";
    entry_json_text(json, entry_json_at(json, encoding, "name"), encoding_name, EMBED_SIZEOF(encoding_name));
    const int split =
        entry_json_text(json, entry_json_at(json, entry_json_at(json, encoding, "configuration"), "separator"),
                        separator, EMBED_SIZEOF(separator));
    layout->prefixed = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = encoding_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "v2", .ci = EMBED_FALSE))
                           ? 0u
                           : 1u;
    layout->separator = (split != 0) ? separator[0] : ((layout->prefixed != 0u) ? '/' : '.');
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        layout->order[axis] = axis;
    }
    entry_fill(json, entry_json_at(json, 0u, "fill_value"), layout);
    layout->format = ZARR_FORMAT_V3;
    const int chained = entry_zarr_v3_chain(json, entry_json_at(json, 0u, "codecs"), layout, 0);
    if ((chained == 0) || ((layout->sharded != 0u) && ((layout->chain.count != 0u) || (layout->chain.crc32c != 0u))))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  zarr: the codec chain is not supported");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    return 1;
}

static int entry_zarr_v2(const EntryJson *json, ZarrLayout *layout)
{
    unsigned int rank = 0u;
    unsigned int chunk_rank = 0u;
    char type[32];
    if ((entry_json_list(json, entry_json_at(json, 0u, "shape"), layout->extent.sizes, &rank, ENGINE_ARRAY_RANK) ==
         0) ||
        (rank == 0u) ||
        (entry_json_list(json, entry_json_at(json, 0u, "chunks"), layout->chunk, &chunk_rank, ENGINE_ARRAY_RANK) ==
         0) ||
        (chunk_rank != rank) ||
        (entry_json_text(json, entry_json_at(json, 0u, "dtype"), type, EMBED_SIZEOF(type)) == 0) ||
        (entry_element_named(type, &layout->extent, &layout->big_endian) == 0))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  zarr: the v2 array's shape, chunks or dtype is not supported");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    layout->extent.rank = rank;
    const unsigned int filters = entry_json_at(json, 0u, "filters");
    if ((filters != 0u) && (json->tokens[filters].type != CFG_JSON_NULL) &&
        !((json->tokens[filters].type == CFG_JSON_ARRAY) && (json->tokens[filters].count == 0u)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  zarr: v2 filters are not supported");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    const unsigned int compressor = entry_json_at(json, 0u, "compressor");
    if ((compressor != 0u) && (json->tokens[compressor].type == CFG_JSON_OBJECT))
    {
        char name[32];
        EngineCodec codec = ENGINE_CODEC_RAW;
        if ((entry_json_text(json, entry_json_at(json, compressor, "id"), name, EMBED_SIZEOF(name)) == 0) ||
            (entry_codec_named(name, &codec) == 0))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  zarr: the v2 compressor is not supported");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 0;
        }
        layout->chain.codec[0] = codec;
        layout->chain.count = 1u;
        char inner[16] = "";
        (void)entry_json_text(json, entry_json_at(json, compressor, "cname"), inner, EMBED_SIZEOF(inner));
        // lz4hc writes the LZ4 block format, as lz4 does, and blosc names both one codec in a chunk's flags
        const int lz4 = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = inner, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "lz4", .ci = EMBED_FALSE) ||
                        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = inner, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "lz4hc", .ci = EMBED_FALSE);
        layout->chain.blosc_inner = ((codec == ENGINE_CODEC_BLOSC) && lz4) ? ENGINE_CODEC_LZ4 : ENGINE_CODEC_RAW;
        // Blosc codes lz4 by LZ4's fast compressor (blosc.c, get_accel). Its acceleration is 10 less the level.
        // lz4hc has a compressor of its own, and its streams keep their sequences
        unsigned long long level = 0ULL;
        const unsigned int level_token = entry_json_at(json, compressor, "clevel");
        const int leveled = (level_token != 0u) && cfg_json_unsigned(json->text, &json->tokens[level_token], &level);
        const int fast = (inner[3] == '\0') && lz4 && leveled && (level <= 9ULL);
        layout->chain.blosc_acceleration = fast ? (unsigned int)(10ULL - level) : 0u;
        if ((codec == ENGINE_CODEC_ZSTD) && !entry_zarr_zstd_recipe(json, compressor, &layout->chain))
        {
            return 0;
        }
    }
    char order[4] = "C";
    entry_json_text(json, entry_json_at(json, 0u, "order"), order, EMBED_SIZEOF(order));
    char separator[4] = ".";
    entry_json_text(json, entry_json_at(json, 0u, "dimension_separator"), separator, EMBED_SIZEOF(separator));
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        layout->order[axis] = (order[0] == 'F') ? (rank - 1u - axis) : axis;
    }
    layout->separator = separator[0];
    layout->prefixed = 0u;
    entry_fill(json, entry_json_at(json, 0u, "fill_value"), layout);
    layout->format = ZARR_FORMAT_V2;
    return 1;
}

static int entry_n5(const EntryJson *json, ZarrLayout *layout)
{
    unsigned long long dimensions[ENGINE_ARRAY_RANK];
    unsigned long long blocks[ENGINE_ARRAY_RANK];
    unsigned int rank = 0u;
    unsigned int block_rank = 0u;
    char type[32];
    unsigned int ignored = 0u;
    if ((entry_json_list(json, entry_json_at(json, 0u, "dimensions"), dimensions, &rank, ENGINE_ARRAY_RANK) == 0) ||
        (rank == 0u) ||
        (entry_json_list(json, entry_json_at(json, 0u, "blockSize"), blocks, &block_rank, ENGINE_ARRAY_RANK) == 0) ||
        (block_rank != rank) ||
        (entry_json_text(json, entry_json_at(json, 0u, "dataType"), type, EMBED_SIZEOF(type)) == 0) ||
        (entry_element_named(type, &layout->extent, &ignored) == 0))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  n5: the dataset's dimensions, blockSize or dataType is not supported");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    layout->extent.rank = rank;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        layout->extent.sizes[axis] = dimensions[rank - 1u - axis];
        layout->chunk[axis] = blocks[rank - 1u - axis];
        layout->order[axis] = axis;
    }
    const unsigned int compression = entry_json_at(json, 0u, "compression");
    char codec_name[32] = "raw";
    if (compression != 0u)
    {
        entry_json_text(json, entry_json_at(json, compression, "type"), codec_name, EMBED_SIZEOF(codec_name));
    }
    else
    {
        entry_json_text(json, entry_json_at(json, 0u, "compressionType"), codec_name, EMBED_SIZEOF(codec_name));
    }
    const unsigned int zlib = entry_json_at(json, compression, "useZlib");
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = codec_name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "gzip",
                   .ci = EMBED_FALSE))
    {
        layout->chain.codec[0] =
            ((zlib != 0u) && (json->tokens[zlib].type == CFG_JSON_TRUE)) ? ENGINE_CODEC_ZLIB : ENGINE_CODEC_GZIP;
        layout->chain.count = 1u;
    }
    else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = codec_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "blosc", .ci = EMBED_FALSE)) ||
             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = codec_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "zstd", .ci = EMBED_FALSE)))
    {
        layout->chain.codec[0] = (codec_name[0] == 'b') ? ENGINE_CODEC_BLOSC : ENGINE_CODEC_ZSTD;
        layout->chain.count = 1u;
    }
    else if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = codec_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = "raw", .ci = EMBED_FALSE))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  n5: the compression ");
            mmgr_line_put(&engine_note.line, codec_name);
            mmgr_line_put(&engine_note.line, " is not supported");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    layout->big_endian = 1u;
    layout->separator = '/';
    layout->prefixed = 0u;
    layout->format = ZARR_FORMAT_N5;
    const unsigned int axes = entry_json_at(json, 0u, "axes");
    for (unsigned int at = 0u; (axes != 0u) && (json->tokens[axes].count == rank) && (at < rank); at += 1u)
    {
        char name[32];
        layout->extent.axes[rank - 1u - at] =
            entry_json_text(json, entry_json_element(json, axes, at), name, EMBED_SIZEOF(name)) ? entry_axis_named(name)
                                                                                                : '\0';
    }
    return 1;
}

int entry_zarr_describe(const char *root, const char *member, ZarrLayout *layout, char *array_root, embed_word capacity)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0);
    char path[ENTRY_PATH_CAPACITY];
    EntryJson json;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &json, .bytes = EMBED_SIZEOF(json), .val = 0);
    EntryOme ome;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ome, .bytes = EMBED_SIZEOF(ome), .val = 0);
    int ok = 0;
    if (entry_joined(path, EMBED_SIZEOF(path), root, "zarr.json") && entry_json_load(path, &json))
    {
        char node[16] = "";
        entry_json_text(&json, entry_json_at(&json, 0u, "node_type"), node, EMBED_SIZEOF(node));
        const int group = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = node, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "group", .ci = EMBED_FALSE));
        const int described = group ? entry_ome(&json, entry_json_at(&json, 0u, "attributes"), &ome) : 0;
        const char *const leaf = (member != EMBED_NULL) ? member : (described ? ome.path : EMBED_NULL);
        entry_json_release(&json);
        if (group && (leaf == EMBED_NULL))
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  ");
                mmgr_line_put(&engine_note.line, root);
                mmgr_line_put(&engine_note.line, ": a group with no multiscales; name the array");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 0;
        }
        ok = (group ? entry_joined(array_root, capacity, root, leaf) : entry_joined(array_root, capacity, root, ".")) &&
             entry_joined(path, EMBED_SIZEOF(path), array_root, "zarr.json") && entry_json_load(path, &json);
        ok = ok && entry_zarr_v3(&json, layout);
        if (ok)
        {
            entry_json_release(&json);
        }
    }
    else if (entry_joined(path, EMBED_SIZEOF(path), root, ".zarray") && entry_exists(path))
    {
        ok = entry_joined(array_root, capacity, root, ".") && entry_json_load(path, &json);
        ok = ok && entry_zarr_v2(&json, layout);
        if (ok)
        {
            entry_json_release(&json);
        }
    }
    else if (entry_joined(path, EMBED_SIZEOF(path), root, ".zgroup") && entry_exists(path))
    {
        const int attributed = entry_joined(path, EMBED_SIZEOF(path), root, ".zattrs") && entry_json_load(path, &json);
        const int described = attributed && entry_ome(&json, 0u, &ome);
        if (attributed)
        {
            entry_json_release(&json);
        }
        const char *const leaf = (member != EMBED_NULL) ? member : (described ? ome.path : EMBED_NULL);
        ok = (leaf != EMBED_NULL) && entry_joined(array_root, capacity, root, leaf) &&
             entry_joined(path, EMBED_SIZEOF(path), array_root, ".zarray") && entry_json_load(path, &json);
        ok = ok && entry_zarr_v2(&json, layout);
        if (ok)
        {
            entry_json_release(&json);
        }
    }
    else if (entry_joined(path, EMBED_SIZEOF(path), root, "attributes.json") && entry_json_load(path, &json))
    {
        const int dataset = (entry_json_at(&json, 0u, "dimensions") != 0u);
        entry_json_release(&json);
        const char *const leaf = (member != EMBED_NULL) ? member : (dataset ? "." : "s0");
        ok = entry_joined(array_root, capacity, root, leaf) &&
             entry_joined(path, EMBED_SIZEOF(path), array_root, "attributes.json") && entry_json_load(path, &json);
        ok = ok && entry_n5(&json, layout);
        if (ok)
        {
            entry_json_release(&json);
        }
    }
    if (ok == 0)
    {
        entry_json_release(&json);
        return 0;
    }
    for (unsigned int axis = 0u; (ome.rank == layout->extent.rank) && (axis < ome.rank); axis += 1u)
    {
        layout->extent.axes[axis] = ome.axes[axis];
    }
    return 1;
}

// A walk of a store's nodes, each a folder with a zarr.json. `relative` holds the node's path under the root,
// `length` bytes of it. The first pass counts the arrays, and the second fills the store's cells
typedef struct
{
    const char *root;
    const char *axes;
    char relative[ENTRY_PATH_CAPACITY];
    embed_word length;
    EntryZarrStore *store;
    unsigned int count;
    int coded;
    int ok;
} EntryZarrWalk;

// The c axis of an array whose axes are `axes`, or -1. The lanes take each of t z y x at most once and at most one
// c, as the source read does (engine_source_read). The answer is 1, or 0 for an axis they do not take
static int entry_zarr_axes(const char *axes, unsigned int rank, int *channel_axis)
{
    unsigned int seen = 0u;
    int ok = (rank != 0u) && (rank <= ENGINE_ARRAY_RANK);
    *channel_axis = -1;
    for (unsigned int axis = 0u; ok && (axis < rank); axis += 1u)
    {
        const char *const letters = "tzyxc";
        unsigned int letter = 0u;
        while ((letter < 5u) && (letters[letter] != axes[axis]))
        {
            letter += 1u;
        }
        ok = (letter < 5u) && ((seen & (1u << letter)) == 0u);
        seen |= (letter < 5u) ? (1u << letter) : 0u;
        *channel_axis = (letter == 4u) ? (int)axis : *channel_axis;
    }
    return ok;
}

// The answer is 1 where the shard's writer codes each chunk of the array again from its image (zarr_shard.c). The
// array is then zarr v2 or v3, in C order, with no checksum and no inner shards. Its one codec, where it has one, is
// zstd, or blosc of LZ4 streams. Its c axis, where it has one, gives a chunk one channel. A store with another array
// goes as one array with no bridge
static int entry_zarr_coded(const ZarrLayout *layout, const char *axes, int *channel_axis)
{
    const ZarrChain *const chain = &layout->chain;
    const int blosc = (chain->codec[0] == ENGINE_CODEC_BLOSC) && (chain->blosc_inner == ENGINE_CODEC_LZ4);
    int ok = ((layout->format == ZARR_FORMAT_V3) || (layout->format == ZARR_FORMAT_V2)) && (layout->sharded == 0u) &&
             (chain->crc32c == 0u) &&
             ((chain->count == 0u) || ((chain->count == 1u) && ((chain->codec[0] == ENGINE_CODEC_ZSTD) || blosc))) &&
             entry_zarr_axes(axes, layout->extent.rank, channel_axis);
    for (unsigned int axis = 0u; ok && (axis < layout->extent.rank); axis += 1u)
    {
        ok = (layout->order[axis] == axis) && (layout->chunk[axis] != 0ULL) &&
             (((int)axis != *channel_axis) || (layout->chunk[axis] == 1ULL));
    }
    const unsigned int bytes = layout->extent.element_bytes;
    return ok && ((bytes == 1u) || (bytes == 2u) || (bytes == 4u) || (bytes == 8u));
}

// The array at the walk's node described, checked, and put in the store's cells where the second pass has them
static void entry_zarr_array(EntryZarrWalk *walk)
{
    ZarrLayout layout;
    char array_root[ENTRY_PATH_CAPACITY];
    int channel_axis = -1;
    const char *const member = (walk->length != 0u) ? walk->relative : EMBED_NULL;
    const int described = entry_zarr_describe(walk->root, member, &layout, array_root, EMBED_SIZEOF(array_root));
    const embed_word stated = (walk->axes != EMBED_NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = walk->axes,
                                                                      .cap = PLATFORM_TEXT_TO_TERMINATOR)
                                                         : 0u;
    const char *const axes = (walk->axes != EMBED_NULL) ? walk->axes : layout.extent.axes;
    const int coded = described && ((walk->axes == EMBED_NULL) || (stated == layout.extent.rank)) &&
                      entry_zarr_coded(&layout, axes, &channel_axis);
    if (described && !coded)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  zarr: the array ");
        mmgr_line_put(&engine_note.line, (walk->length != 0u) ? walk->relative : ".");
        mmgr_line_put(&engine_note.line, " has chunks that no shard codes again, and so the store goes as one array");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    // an array the read cannot describe goes into no shard, and the store then goes as one array, as before
    walk->coded = walk->coded && coded;
    EntryZarrStore *const store = walk->store;
    if (walk->ok && coded && (store->arrays != EMBED_NULL))
    {
        const unsigned int at = walk->count;
        char *const path = &store->paths[(embed_word)at * ENTRY_PATH_CAPACITY];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = walk->relative, .bytes = walk->length + 1u);
        for (unsigned int axis = 0u; axis < layout.extent.rank; axis += 1u)
        {
            layout.extent.axes[axis] = axes[axis];
        }
        store->layouts[at] = layout;
        ZarrShardArray *const array = &store->arrays[at];
        array->path = path;
        array->layout = &store->layouts[at];
        array->image = store->images;
        array->channel_axis = channel_axis;
        store->images += (channel_axis >= 0) ? layout.extent.sizes[channel_axis] : 1ULL;
    }
    walk->count += 1u;
}

static void entry_zarr_node(EntryZarrWalk *walk);

static void entry_zarr_child(void *context, const char *name, int folder)
{
    EntryZarrWalk *const walk = (EntryZarrWalk *)context;
    if ((folder == 0) || !walk->ok)
    {
        return;
    }
    const embed_word length = walk->length;
    VerbaLinea line = mmgr_line_over(&walk->relative[length], EMBED_SIZEOF(walk->relative) - length);
    if (length != 0u)
    {
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, name);
    const int formed = mmgr_line_ok(&line);
    const embed_word added = mmgr_line_finish(&line);
    walk->ok = formed;
    if (formed)
    {
        walk->length = length + added;
        entry_zarr_node(walk);
    }
    walk->length = length;
    walk->relative[length] = '\0';
}

// The node at the walk's path: an array goes into the store, and a group's folders are each a node in turn. A v3
// node is a folder with a zarr.json, and a v2 node one with a .zarray or a .zgroup (zarr v2, Hierarchies). A folder
// that is neither is no node, and so the walk passes it. A group's folders are few, and an array's folders hold its
// chunks alone, which the walk never lists
static void entry_zarr_node(EntryZarrWalk *walk)
{
    char folder[ENTRY_PATH_CAPACITY];
    char path[ENTRY_PATH_CAPACITY];
    EntryJson json;
    const int placed = (walk->length != 0u) ? entry_joined(folder, EMBED_SIZEOF(folder), walk->root, walk->relative)
                                            : entry_joined(folder, EMBED_SIZEOF(folder), walk->root, ".");
    if (placed && entry_joined(path, EMBED_SIZEOF(path), folder, ".zarray") && entry_exists(path))
    {
        entry_zarr_array(walk);
        return;
    }
    if (placed && entry_joined(path, EMBED_SIZEOF(path), folder, ".zgroup") && entry_exists(path))
    {
        walk->ok = walk->ok && platform_folder_listed(folder, entry_zarr_child, walk);
        return;
    }
    if (!placed || !entry_joined(path, EMBED_SIZEOF(path), folder, "zarr.json") || !entry_json_load(path, &json))
    {
        walk->ok = walk->ok && placed;
        return;
    }
    char node[16] = "";
    (void)entry_json_text(&json, entry_json_at(&json, 0u, "node_type"), node, EMBED_SIZEOF(node));
    entry_json_release(&json);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = node, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "array",
                   .ci = EMBED_FALSE))
    {
        entry_zarr_array(walk);
    }
    else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = node, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "group",
                        .ci = EMBED_FALSE))
    {
        walk->ok = walk->ok && platform_folder_listed(folder, entry_zarr_child, walk);
    }
}

// the order of two arrays by the bytes of their paths, each as an unsigned value
static int entry_zarr_array_order(const void *left, const void *right)
{
    const unsigned char *one = (const unsigned char *)((const ZarrShardArray *)left)->path;
    const unsigned char *other = (const unsigned char *)((const ZarrShardArray *)right)->path;
    while ((*one != 0u) && (*one == *other))
    {
        one += 1;
        other += 1;
    }
    return (int)*one - (int)*other;
}

// The arrays put in the order of their paths' bytes, and each array's first image counted again in that order. The
// system lists a folder in an order of its own, and the order of the paths is one on every system. 1, or 0 where the
// sort found no room
static int entry_zarr_store_ordered(EntryZarrStore *store)
{
    ZarrShardArray *const merged = (ZarrShardArray *)platform_cell_cleared(
        store->count, EMBED_SIZEOF(ZarrShardArray), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int sorted =
        (merged != EMBED_NULL) &&
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = store->arrays, .scratch = merged, .count = store->count,
                   .bytes = EMBED_SIZEOF(ZarrShardArray), .order = entry_zarr_array_order);
    platform_cell_released(merged, platform_place_g_program_owner);
    unsigned long long image = 0ULL;
    for (unsigned int at = 0u; sorted && (at < store->count); at += 1u)
    {
        ZarrShardArray *const array = &store->arrays[at];
        array->image = image;
        image += (array->channel_axis >= 0) ? array->layout->extent.sizes[array->channel_axis] : 1ULL;
    }
    return sorted && (image == store->images);
}

void entry_zarr_store_release(EntryZarrStore *store)
{
    platform_cell_released(store->arrays, platform_place_g_program_owner);
    platform_cell_released(store->layouts, platform_place_g_program_owner);
    platform_cell_released(store->paths, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = store, .bytes = EMBED_SIZEOF(*store), .val = 0);
}

int entry_zarr_store(const char *root, const char *axes, EntryZarrStore *store, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = store, .bytes = EMBED_SIZEOF(*store), .val = 0);
    EntryZarrWalk *const walk = (EntryZarrWalk *)platform_cell_cleared(
        1u, EMBED_SIZEOF(EntryZarrWalk), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = ENGINE_CHECK(walk != EMBED_NULL, &walk, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        walk->root = root;
        walk->axes = axes;
        walk->store = store;
        walk->coded = 1;
        walk->ok = 1;
        entry_zarr_node(walk);
        ok = ENGINE_CHECK(walk->ok, root, error, ENGINE_ERROR_REQUEST);
    }
    // A store with an array that no shard codes again has no shard. The first pass then leaves the count at 0
    const unsigned int count = (ok && walk->coded) ? walk->count : 0u;
    if (count != 0u)
    {
        // The caller gives the store back before its call returns. It outlasts this call, and so it is on the
        // persistent tier
        store->arrays = (ZarrShardArray *)platform_cell_cleared(
            count, EMBED_SIZEOF(ZarrShardArray), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        store->layouts = (ZarrLayout *)platform_cell_cleared(count, EMBED_SIZEOF(ZarrLayout),
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        store->paths = (char *)platform_cell_cleared((embed_word)count * ENTRY_PATH_CAPACITY, EMBED_SIZEOF(char),
                                                     platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        ok = ENGINE_CHECK((store->arrays != EMBED_NULL) && (store->layouts != EMBED_NULL) &&
                              (store->paths != EMBED_NULL),
                          store, error, ENGINE_ERROR_RESOURCE);
        walk->count = 0u;
        walk->length = 0u;
        walk->relative[0] = '\0';
        walk->ok = ok;
        if (ok)
        {
            entry_zarr_node(walk);
            // a store that changed between the passes holds other arrays than the first pass counted
            ok = ENGINE_CHECK(walk->ok && walk->coded && (walk->count == count), root, error, ENGINE_ERROR_LOGIC);
        }
        store->count = count;
        ok = ok && ENGINE_CHECK(entry_zarr_store_ordered(store), store, error, ENGINE_ERROR_RESOURCE);
    }
    platform_cell_released(walk, platform_place_g_program_owner);
    if (!ok)
    {
        entry_zarr_store_release(store);
    }
    return ok;
}
