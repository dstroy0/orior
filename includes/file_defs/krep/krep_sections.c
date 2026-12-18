// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_sections.c: the crystal, side, history, bodies and forms
#include "../../platform/platform.h"
#include "krep_internal.h"
#include "memoria_operor/memoria_operor.h"

int krep_crystal_head(const char *path, EngineStream *stream, EngineSignum *root, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (stream != NULL), &stream, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = sizeof(*stream), .val = 0);
    unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
    KrepFileRead crystal;
    (void)krep_file_taken(&crystal, path);
    int ok = krep_crystal_head_from(path, &crystal, NULL, stream, head, error);
    if (ok && (root != NULL))
    {
        ok = KREP_IO(krep_bytes_read(&crystal, root, sizeof(EngineSignum)) != 0, root, error);
    }
    krep_file_given(&crystal);
    return ok;
}

int krep_crystal_read(const KrepCrystalRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return 0;
    }
    EngineError *const error = request->error;
    if (!KREP_CHECK((request->path != NULL) && (request->stream != NULL) && (request->seal != NULL), request, error,
                    ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    KrepFileRead read;
    (void)krep_file_taken(&read, request->path);
    const int ok = krep_crystal_parse(&read, request->stream, request->seal, NULL, error);
    krep_file_given(&read);
    return ok;
}

int krep_crystal_parse(KrepFileRead *crystal, EngineStream *stream, EngineSeal *seal, const unsigned long long *base,
                       EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = sizeof(*stream), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = seal, .bytes = sizeof(*seal), .val = 0);
    unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
    int ok = krep_crystal_head_from(crystal, crystal, base, stream, head, error) &&
             krep_seal_read(crystal, head, krep_crystal_roots(base), seal, error);
    const size_t limbs = ok ? (size_t)((stream->bits + 31ULL) / 32ULL) : 0u;
    // The head bounds the bits by 64 lanes, below 2^47. The stream fits the bytes left before the reader asks the pool
    // for cells. The chunks are the ones that the bits make, and each starts at KREP_CRYSTAL_CHUNK_BITS times its index
    ok = ok && KREP_CHECK((4ULL * (unsigned long long)limbs) <= krep_remaining(crystal), head, error,
                          ENGINE_ERROR_LOGIC) &&
         KREP_CHECK(stream->chunks == ((stream->bits + KREP_CRYSTAL_CHUNK_BITS - 1ULL) / KREP_CRYSTAL_CHUNK_BITS), head,
                    error, ENGINE_ERROR_LOGIC);
    // the caller gives the stream back with krep_crystal_release before its call returns: cells of the temporary tier
    unsigned long long *const offsets =
        ok ? (unsigned long long *)platform_cell_cleared((size_t)stream->chunks + 1u, sizeof(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : NULL;
    unsigned int *const limb_table = ok ? (unsigned int *)platform_cell_cleared(limbs + 1u, sizeof(unsigned int),
                                                                                platform_place_g_program_owner,
                                                                                PLATFORM_TIER_TEMPORARY)
                                        : NULL;
    ok = ok && KREP_CHECK(offsets != NULL, &offsets, error, ENGINE_ERROR_RESOURCE) &&
         KREP_CHECK(limb_table != NULL, &limb_table, error, ENGINE_ERROR_RESOURCE) &&
         KREP_IO(krep_limbs_read(crystal, limb_table, limbs) != 0, limb_table, error) &&
         KREP_CHECK(crystal->at == crystal->size, crystal, error, ENGINE_ERROR_LOGIC);
    // The seal covers the stream's bits and no bit of the last limb past them. The writer leaves those bits 0, and
    // the reader refuses any other. Then each byte of the file is one that the seal or the head fixes
    const unsigned int tail = (unsigned int)(stream->bits % 32ULL);
    ok = ok &&
         KREP_CHECK((tail == 0u) || ((limb_table[limbs - 1u] >> tail) == 0u), limb_table, error, ENGINE_ERROR_LOGIC);
    for (unsigned long long chunk = 0ULL; ok && (chunk < stream->chunks); chunk += 1ULL)
    {
        offsets[chunk] = chunk * KREP_CRYSTAL_CHUNK_BITS;
    }
    stream->offsets = offsets;
    stream->stream = limb_table;
    if (ok == 0)
    {
        krep_crystal_release(stream);
        krep_seal_release(seal);
    }
    return ok;
}

int krep_shard_base(const char *path, const KrepShardPart *parts, unsigned long long count,
                    unsigned long long base[KREP_CRYSTAL_HEAD_WORDS], EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = base, .bytes = KREP_CRYSTAL_HEAD_WORDS * sizeof(unsigned long long),
               .val = 0);
    unsigned long long first = 0ULL;
    while ((first < count) && (parts[first].kind != KSH_PART_CRYSTAL))
    {
        first += 1ULL;
    }
    if (first == count)
    {
        return 1;
    }
    // The first crystal's head is all its base needs, and it takes at most KREP_CRYSTAL_HEAD_BYTES_MAX bytes. The read
    // thus holds a few bytes of a crystal of any size
    KrepShardPart head_part = parts[first];
    head_part.count = (head_part.count < KREP_CRYSTAL_HEAD_BYTES_MAX) ? head_part.count : KREP_CRYSTAL_HEAD_BYTES_MAX;
    unsigned char bytes[KREP_CRYSTAL_HEAD_BYTES_MAX];
    KrepFileRead read = {bytes, head_part.count, 0ULL, 0};
    const unsigned long long none[KREP_CRYSTAL_HEAD_WORDS] = {0ULL};
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = sizeof(stream), .val = 0);
    return (krep_shard_part_read(path, &head_part, bytes, error) != 0) &&
           krep_crystal_head_from(path, &read, none, &stream, base, error);
}

void krep_seal_release(EngineSeal *seal)
{
    platform_cell_released(seal->lane_nodes, platform_place_g_program_owner);
    platform_cell_released(seal->chunk_leaves, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = seal, .bytes = sizeof(*seal), .val = 0);
}

void krep_side_release(EngineSideBytes *side)
{
    platform_cell_released(side->pixel_at, platform_place_g_program_owner);
    platform_cell_released(side->pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side->byte_start, platform_place_g_program_owner);
    platform_cell_released(side->bytes, platform_place_g_program_owner);
    platform_cell_released(side->name_start, platform_place_g_program_owner);
    platform_cell_released(side->names, platform_place_g_program_owner);
    platform_cell_released(side->member_crc, platform_place_g_program_owner);
    platform_cell_released(side->member_bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
}

void krep_crystal_release(EngineStream *stream)
{
    platform_cell_released((void *)stream->offsets, platform_place_g_program_owner);
    platform_cell_released((void *)stream->stream, platform_place_g_program_owner);
    stream->offsets = NULL;
    stream->stream = NULL;
}

static size_t krep_history_words(const EngineHistory *history)
{
    return (size_t)(history->windows * history->extent[1] * history->extent[2] * history->extent[3]);
}

int krep_history_write(const char *path, const EngineHistory *history, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (history != NULL), &history, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned long long head[4] = {ENGINE_HISTORY_WINDOW, history->windows, history->payload_crc,
                                        history->cloud_crc};
    // the head, the extent and the four counts, the sample, the cloud and the history
    const unsigned long long bytes = KREP_HEAD_BYTES + (8ULL * 8ULL) + sizeof(EngineSignum) +
                                     (8ULL * history->windows * history->windows) +
                                     (8ULL * (unsigned long long)krep_history_words(history));
    KrepFileWrite write;
    VerbaLinea *const out = &write.line;
    const int begun = KREP_CHECK(krep_file_begun(&write, bytes) != 0, &write, error, ENGINE_ERROR_RESOURCE);
    const int ok =
        begun && KREP_IO(krep_head_write(out, KREP_TYPE_NOISE_FLOOR) != 0, out, error) &&
        KREP_IO(krep_words_write(out, history->extent, 4u) != 0, history->extent, error) &&
        KREP_IO(krep_words_write(out, head, 4u) != 0, head, error) &&
        KREP_IO(krep_bytes_write(out, &history->sample, sizeof(EngineSignum)) != 0, &history->sample, error) &&
        KREP_IO(krep_words_write(out, history->cloud, (size_t)(history->windows * history->windows)) != 0,
                history->cloud, error) &&
        KREP_IO(krep_words_write(out, history->history, krep_history_words(history)) != 0, history->history, error);
    return begun && KREP_IO(krep_file_ended(&write, path, ok) != 0, path, error) && ok;
}

int krep_history_read(const char *path, EngineHistory *history, unsigned int payload, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (history != NULL), &history, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = history, .bytes = sizeof(*history), .val = 0);
    KrepFileRead read;
    KrepFileRead *const back = &read;
    unsigned long long head[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    int ok = KREP_IO(krep_file_taken(back, path) != 0, path, error) &&
             KREP_IO(krep_head_read(back, KREP_TYPE_NOISE_FLOOR) != 0, back, error) &&
             KREP_IO(krep_words_read(back, history->extent, 4u) != 0, history->extent, error) &&
             KREP_IO(krep_words_read(back, head, 4u) != 0, head, error) &&
             KREP_IO(krep_bytes_read(back, &history->sample, sizeof(EngineSignum)) != 0, &history->sample, error) &&
             KREP_CHECK((head[0] == ENGINE_HISTORY_WINDOW) && (history->extent[0] >= 2ULL) &&
                            (head[1] ==
                             (((history->extent[0] - 1ULL) + ENGINE_HISTORY_WINDOW - 1ULL) / ENGINE_HISTORY_WINDOW)) &&
                            (head[1] <= ENGINE_HISTORY_WINDOWS_MAX) && (history->extent[1] <= (1ULL << 20u)) &&
                            (history->extent[2] <= (1ULL << 20u)) && (history->extent[3] <= (1ULL << 20u)),
                        head, error, ENGINE_ERROR_LOGIC);
    history->windows = ok ? head[1] : 0ULL;
    history->payload_crc = head[2];
    history->cloud_crc = head[3];
    const size_t entries = (size_t)(history->windows * history->windows);
    // the caller gives the history back with krep_history_release before its call returns: cells of the temporary tier
    history->cloud = ok ? (unsigned long long *)platform_cell_cleared(entries, sizeof(unsigned long long),
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY)
                        : NULL;
    ok = ok && KREP_CHECK(history->cloud != NULL, &history->cloud, error, ENGINE_ERROR_RESOURCE) &&
         KREP_IO(krep_words_read(back, history->cloud, entries) != 0, history->cloud, error) &&
         KREP_CHECK(crc_words(CRC_TABLE, history->cloud, entries) == history->cloud_crc, &history->cloud_crc, error,
                    ENGINE_ERROR_LOGIC);
    if (ok && (payload != 0u))
    {
        const size_t words = krep_history_words(history);
        history->history = (unsigned long long *)platform_cell_cleared(words, sizeof(unsigned long long),
                                                                       platform_place_g_program_owner,
                                                                       PLATFORM_TIER_TEMPORARY);
        ok = KREP_CHECK(history->history != NULL, &history->history, error, ENGINE_ERROR_RESOURCE) &&
             KREP_IO(krep_words_read(back, history->history, words) != 0, history->history, error) &&
             KREP_CHECK(back->at == back->size, back, error, ENGINE_ERROR_LOGIC) &&
             KREP_CHECK(crc_words(CRC_TABLE, history->history, words) == history->payload_crc, &history->payload_crc,
                        error, ENGINE_ERROR_LOGIC);
    }
    krep_file_given(back);
    if (ok == 0)
    {
        krep_history_release(history);
    }
    return ok;
}

void krep_history_release(EngineHistory *history)
{
    platform_cell_released(history->cloud, platform_place_g_program_owner);
    platform_cell_released(history->history, platform_place_g_program_owner);
    history->cloud = NULL;
    history->history = NULL;
}

int krep_bodies_write(const char *path, const EngineBodyTable *table, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (table != NULL), &table, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned long long counts[3] = {table->frames, table->bodies, table->crc};
    // the head, the extent and the three counts, the starts of the frames and the words of the bodies
    const unsigned long long bytes =
        KREP_HEAD_BYTES + (8ULL * 7ULL) + (8ULL * (table->frames + 1ULL)) + (8ULL * table->bodies * ENGINE_BODY_WORDS);
    KrepFileWrite write;
    VerbaLinea *const out = &write.line;
    const int begun = KREP_CHECK(krep_file_begun(&write, bytes) != 0, &write, error, ENGINE_ERROR_RESOURCE);
    const int ok = begun && KREP_IO(krep_head_write(out, KREP_TYPE_BODIES) != 0, out, error) &&
                   KREP_IO(krep_words_write(out, table->extent, 4u) != 0, table->extent, error) &&
                   KREP_IO(krep_words_write(out, counts, 3u) != 0, counts, error) &&
                   KREP_IO(krep_words_write(out, table->frame_start, (size_t)table->frames + 1u) != 0,
                           table->frame_start, error) &&
                   KREP_IO(krep_words_write(out, table->words, (size_t)(table->bodies * ENGINE_BODY_WORDS)) != 0,
                           table->words, error);
    return begun && KREP_IO(krep_file_ended(&write, path, ok) != 0, path, error) && ok;
}

int krep_bodies_read(const char *path, EngineBodyTable *table, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (table != NULL), &table, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = table, .bytes = sizeof(*table), .val = 0);
    KrepFileRead read;
    KrepFileRead *const back = &read;
    unsigned long long counts[3] = {0ULL, 0ULL, 0ULL};
    int ok = KREP_IO(krep_file_taken(back, path) != 0, path, error) &&
             KREP_IO(krep_head_read(back, KREP_TYPE_BODIES) != 0, back, error) &&
             KREP_IO(krep_words_read(back, table->extent, 4u) != 0, table->extent, error) &&
             KREP_IO(krep_words_read(back, counts, 3u) != 0, counts, error) &&
             KREP_CHECK((counts[0] == table->extent[0]) && (krep_lanes(table->extent) != 0ULL) &&
                            (counts[1] <= krep_lanes(table->extent)),
                        counts, error, ENGINE_ERROR_LOGIC);
    table->frames = ok ? counts[0] : 0ULL;
    table->bodies = ok ? counts[1] : 0ULL;
    table->crc = counts[2];
    // the caller gives the table back with krep_bodies_release before its call returns: cells of the temporary tier
    table->frame_start =
        ok ? (unsigned long long *)platform_cell_cleared((size_t)table->frames + 1u, sizeof(unsigned long long),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : NULL;
    table->words = ok ? (unsigned long long *)platform_cell_cleared((size_t)(table->bodies * ENGINE_BODY_WORDS) + 1u,
                                                                    sizeof(unsigned long long),
                                                                    platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY)
                      : NULL;
    ok =
        ok && KREP_CHECK(table->frame_start != NULL, &table->frame_start, error, ENGINE_ERROR_RESOURCE) &&
        KREP_CHECK(table->words != NULL, &table->words, error, ENGINE_ERROR_RESOURCE) &&
        KREP_IO(krep_words_read(back, table->frame_start, (size_t)table->frames + 1u) != 0, table->frame_start,
                error) &&
        KREP_IO(krep_words_read(back, table->words, (size_t)(table->bodies * ENGINE_BODY_WORDS)) != 0, table->words,
                error) &&
        KREP_CHECK(back->at == back->size, back, error, ENGINE_ERROR_LOGIC) &&
        KREP_CHECK(table->frame_start[table->frames] == table->bodies, table->frame_start, error, ENGINE_ERROR_LOGIC) &&
        KREP_CHECK(crc_words(CRC_TABLE, table->words, (size_t)(table->bodies * ENGINE_BODY_WORDS)) == table->crc,
                   &table->crc, error, ENGINE_ERROR_LOGIC);
    krep_file_given(back);
    if (ok == 0)
    {
        krep_bodies_release(table);
    }
    return ok;
}

void krep_bodies_release(EngineBodyTable *table)
{
    platform_cell_released(table->frame_start, platform_place_g_program_owner);
    platform_cell_released(table->words, platform_place_g_program_owner);
    table->frame_start = NULL;
    table->words = NULL;
}

int krep_forms_write(const char *path, const KrepFormTable *table, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (table != NULL), &table, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned long long counts[4] = {KREP_CONSTRUCTION_FORMS, table->forms, table->name_words, table->crc};
    // the head, the kind and the three counts, and the words of the forms and their names
    const unsigned long long bytes = KREP_HEAD_BYTES + (8ULL * 4ULL) + (8ULL * (table->forms + table->name_words));
    KrepFileWrite write;
    VerbaLinea *const out = &write.line;
    const int begun = KREP_CHECK(krep_file_begun(&write, bytes) != 0, &write, error, ENGINE_ERROR_RESOURCE);
    const int ok = begun && KREP_IO(krep_head_write(out, KREP_TYPE_CONSTRUCTION_SET) != 0, out, error) &&
                   KREP_IO(krep_words_write(out, counts, 4u) != 0, counts, error) &&
                   KREP_IO(krep_words_write(out, table->words, (size_t)(table->forms + table->name_words)) != 0,
                           table->words, error);
    return begun && KREP_IO(krep_file_ended(&write, path, ok) != 0, path, error) && ok;
}

int krep_forms_read(const char *path, KrepFormTable *table, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (table != NULL), &table, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = table, .bytes = sizeof(*table), .val = 0);
    KrepFileRead read;
    KrepFileRead *const back = &read;
    unsigned long long counts[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    int ok = KREP_IO(krep_file_taken(back, path) != 0, path, error) &&
             KREP_IO(krep_head_read(back, KREP_TYPE_CONSTRUCTION_SET) != 0, back, error) &&
             KREP_IO(krep_words_read(back, counts, 4u) != 0, counts, error) &&
             KREP_CHECK((counts[0] == KREP_CONSTRUCTION_FORMS) && (counts[1] <= KREP_FORMS_MAX) &&
                            (counts[2] <= KREP_FORMS_MAX),
                        counts, error, ENGINE_ERROR_LOGIC);
    table->forms = ok ? counts[1] : 0ULL;
    table->name_words = ok ? counts[2] : 0ULL;
    table->crc = counts[3];
    // the caller gives the table back with krep_forms_release before its call returns: a cell of the temporary tier
    table->words = ok ? (unsigned long long *)platform_cell_cleared((size_t)(table->forms + table->name_words) + 1u,
                                                                    sizeof(unsigned long long),
                                                                    platform_place_g_program_owner,
                                                                    PLATFORM_TIER_TEMPORARY)
                      : NULL;
    ok = ok && KREP_CHECK(table->words != NULL, &table->words, error, ENGINE_ERROR_RESOURCE) &&
         KREP_IO(krep_words_read(back, table->words, (size_t)(table->forms + table->name_words)) != 0, table->words,
                 error) &&
         KREP_CHECK(back->at == back->size, back, error, ENGINE_ERROR_LOGIC) &&
         KREP_CHECK(crc_words(CRC_TABLE, table->words, (size_t)(table->forms + table->name_words)) == table->crc,
                    &table->crc, error, ENGINE_ERROR_LOGIC);
    krep_file_given(back);
    if (ok == 0)
    {
        krep_forms_release(table);
    }
    return ok;
}

void krep_forms_release(KrepFormTable *table)
{
    platform_cell_released(table->words, platform_place_g_program_owner);
    table->words = NULL;
}
