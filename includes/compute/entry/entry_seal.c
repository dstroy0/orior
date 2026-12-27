// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_seal.c: the seal of a crystal and its construction set, and their verification
#include "../../codecs/obsignatio/obsignatio_internal.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "entry_crystal.h"
#include "memoria_operor/memoria_operor.h"

int entry_side_same(const EngineSideBytes *one, const EngineSideBytes *other)
{
    const embed_word leaves = (embed_word)one->leaves;
    const embed_word words = leaves * EMBED_SIZEOF(unsigned long long);
    const embed_word fenced = (leaves + 1u) * EMBED_SIZEOF(unsigned long long);
    if (one->leaves != other->leaves)
    {
        return 0;
    }
    if (leaves == 0u)
    {
        return 1;
    }
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->pixel_at, .other = other->pixel_at, .bytes = words) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->pixel_stored, .other = other->pixel_stored, .bytes = words) ==
            0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->byte_start, .other = other->byte_start, .bytes = fenced) ==
            0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name_start, .other = other->name_start, .bytes = fenced) ==
            0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->member_crc, .other = other->member_crc, .bytes = words) ==
            0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->member_bytes, .other = other->member_bytes, .bytes = words) ==
            0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->bytes, .other = other->bytes,
                       .bytes = (embed_word)one->byte_start[leaves]) == 0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->names, .other = other->names,
                       .bytes = (embed_word)one->name_start[leaves]) == 0);
}

// The words that the sample's root seals: the head's, and the counts of the chunks and the lane nodes. The reader
// works out these counts from the head, and the head does not hold them. The seal still holds the counts
#define ENTRY_SAMPLE_WORDS (KREP_CRYSTAL_HEAD_WORDS + 2u)

#define ENTRY_SAMPLE_ROOTS 4u

int entry_signum_same(const EngineSignum *one, const EngineSignum *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->bytes, .other = other->bytes, .bytes = ENGINE_SIGNUM_BYTES) ==
           0;
}

static int entry_keyed(ObsignatioLevel level, const unsigned char *bytes, unsigned long long count, EngineSignum *out,
                       EngineError *error)
{
    unsigned char key[OBSIGNATIO_KEY_BYTES] = {0u};
    if (obsignatio_host_key(level, key, error) != 0L)
    {
        return 0;
    }
    const ObsignatioSignumRequest request = {bytes, count, key, OBSIGNATIO_MODE_KEYED, out->bytes, ENGINE_SIGNUM_BYTES,
                                             error};
    return obsignatio_host_signum(&request) == 0L;
}

static void entry_words_place(unsigned char *out, const unsigned long long *words, unsigned long long count)
{
    for (unsigned long long word = 0ULL; word < count; word += 1ULL)
    {
        for (unsigned int place = 0u; place < 8u; place += 1u)
        {
            // one byte of the word, shifted down and masked, fits an unsigned char
            out[(8ULL * word) + place] = (unsigned char)((words[word] >> (8u * place)) & 0xFFULL);
        }
    }
}

// the nodes of the samples `lanes` on the host, sealed into `nodes`. One job of the device seals them, or the host
// where the program reaches no device. Both give the same nodes
static int entry_seal_lanes(const unsigned short *lanes, const unsigned long long extent[4], EngineSignum *nodes,
                            EngineError *error)
{
    const unsigned long long begun = platform_clock_ns();
    // Explicit cast writes the nodes as the bytes of their signa
    const ObsignatioLanesJobRequest request = {lanes, extent, (unsigned char *)nodes, error};
    const int ok = ((entry_on_device() != 0) ? obsignatio_lanes_job(&request) : obsignatio_host_lanes(&request)) == 0L;
    entry_phase_timed(ENTRY_PHASE_SEAL, begun);
    return ok;
}

// the leaves of the chunks of the stream, sealed into `leaves`. One job of the device seals them, or the host where
// the program reaches no device
static int entry_seal_chunks(const EngineStream *stream, EngineSignum *leaves, EngineError *error)
{
    if (stream->chunks == 0ULL)
    {
        return 1;
    }
    const unsigned long long begun = platform_clock_ns();
    unsigned char key[OBSIGNATIO_KEY_BYTES] = {0u};
    // Explicit cast writes the leaves as the bytes of their signa
    const ObsignatioBitsJobRequest request = {
        stream->stream,        stream->offsets,         stream->chunks, stream->bits, key,
        OBSIGNATIO_MODE_KEYED, (unsigned char *)leaves, error};
    const int ok = (obsignatio_host_key(OBSIGNATIO_LEVEL_CHUNK, key, error) == 0L) &&
                   (((entry_on_device() != 0) ? obsignatio_bits_job(&request) : obsignatio_host_bits(&request)) == 0L);
    entry_phase_timed(ENTRY_PHASE_SEAL, begun);
    return ok;
}

static int entry_seal_stream(const EngineStream *stream, const EngineSignum *leaves, EngineSignum *root,
                             EngineError *error)
{
    const unsigned long long offset_bytes = 8ULL * stream->chunks;
    const unsigned long long bytes = offset_bytes + 8ULL + (ENGINE_SIGNUM_BYTES * stream->chunks);
    unsigned char *const buffer = (unsigned char *)platform_cell_taken(
        (embed_word)bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (ENGINE_CHECK(buffer != EMBED_NULL, &buffer, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        return 0;
    }
    entry_words_place(buffer, stream->offsets, stream->chunks);
    entry_words_place(&buffer[offset_bytes], &stream->bits, 1ULL);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &buffer[offset_bytes + 8ULL], .src = leaves,
               .bytes = (embed_word)(ENGINE_SIGNUM_BYTES * stream->chunks));
    const int ok = entry_keyed(OBSIGNATIO_LEVEL_STREAM, buffer, bytes, root, error);
    platform_cell_released(buffer, platform_place_g_program_owner);
    return ok;
}

// the root of the construction set's side bytes, as the set holds them
static int entry_seal_side(const EngineSideBytes *side, EngineSignum *root, EngineError *error)
{
    const unsigned long long bytes = (side->leaves != 0ULL) ? side->byte_start[side->leaves] : 0ULL;
    return entry_keyed(OBSIGNATIO_LEVEL_SIDE, side->bytes, bytes, root, error);
}

static int entry_seal_members(const EngineSideBytes *side, EngineSignum *root, EngineError *error)
{
    const unsigned long long leaves = side->leaves;
    const unsigned long long words = (leaves != 0ULL) ? ((6ULL * leaves) + 2ULL) : 0ULL;
    const unsigned long long names = (leaves != 0ULL) ? side->name_start[leaves] : 0ULL;
    const unsigned long long bytes = (8ULL * words) + names;
    unsigned char *const buffer = (unsigned char *)platform_cell_taken(
        (embed_word)bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (ENGINE_CHECK(buffer != EMBED_NULL, &buffer, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        return 0;
    }
    if (leaves != 0ULL)
    {
        unsigned char *at = buffer;
        entry_words_place(at, side->pixel_at, leaves);
        at = &at[8ULL * leaves];
        entry_words_place(at, side->pixel_stored, leaves);
        at = &at[8ULL * leaves];
        entry_words_place(at, side->byte_start, leaves + 1ULL);
        at = &at[8ULL * (leaves + 1ULL)];
        entry_words_place(at, side->name_start, leaves + 1ULL);
        at = &at[8ULL * (leaves + 1ULL)];
        entry_words_place(at, side->member_crc, leaves);
        at = &at[8ULL * leaves];
        entry_words_place(at, side->member_bytes, leaves);
        at = &at[8ULL * leaves];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = at, .src = side->names, .bytes = (embed_word)names);
    }
    const int ok = entry_keyed(OBSIGNATIO_LEVEL_MEMBERS, buffer, bytes, root, error);
    platform_cell_released(buffer, platform_place_g_program_owner);
    return ok;
}

static int entry_seal_sample(const EngineStream *stream, EngineSeal *seal, EngineError *error)
{
    const unsigned long long words[ENTRY_SAMPLE_WORDS] = {
        stream->extent[0],       stream->extent[1],      stream->extent[2],      stream->extent[3],
        stream->chunks,          stream->bits,           stream->lane_offset,    stream->leaves,
        seal->lane_count,        stream->parent.format,  stream->parent.element, stream->parent.axes,
        stream->parent.channels, stream->parent.channel, stream->basis,          stream->ranks,
        stream->rank_bits};
    unsigned char byte[(8u * ENTRY_SAMPLE_WORDS) + (ENTRY_SAMPLE_ROOTS * ENGINE_SIGNUM_BYTES)];
    entry_words_place(byte, words, ENTRY_SAMPLE_WORDS);
    unsigned char *const roots = &byte[8u * ENTRY_SAMPLE_WORDS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = roots, .src = seal->lane_nodes[seal->lane_count - 1ULL].bytes,
               .bytes = ENGINE_SIGNUM_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &roots[ENGINE_SIGNUM_BYTES], .src = seal->roots[ENGINE_SEAL_STREAM].bytes,
               .bytes = ENGINE_SIGNUM_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &roots[2u * ENGINE_SIGNUM_BYTES],
               .src = seal->roots[ENGINE_SEAL_SIDE].bytes, .bytes = ENGINE_SIGNUM_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &roots[3u * ENGINE_SIGNUM_BYTES],
               .src = seal->roots[ENGINE_SEAL_MEMBERS].bytes, .bytes = ENGINE_SIGNUM_BYTES);
    return entry_keyed(OBSIGNATIO_LEVEL_SAMPLE, byte, EMBED_SIZEOF(byte), &seal->roots[ENGINE_SEAL_SAMPLE], error);
}

static int entry_seal_open(const EngineStream *stream, EngineSeal *seal, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = seal, .bytes = EMBED_SIZEOF(*seal), .val = 0);
    seal->lane_count = obsignatio_host_lanes_nodes(stream->extent);
    seal->chunk_count = stream->chunks;
    // the ingest gives the seal back before its call returns: cells of the temporary tier
    seal->lane_nodes =
        (EngineSignum *)platform_cell_cleared((embed_word)seal->lane_count + 1u, EMBED_SIZEOF(EngineSignum),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    seal->chunk_leaves =
        (EngineSignum *)platform_cell_cleared((embed_word)seal->chunk_count + 1u, EMBED_SIZEOF(EngineSignum),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    return ENGINE_CHECK((seal->lane_count != 0ULL) && (seal->lane_nodes != EMBED_NULL) &&
                            (seal->chunk_leaves != EMBED_NULL),
                        seal, error, ENGINE_ERROR_RESOURCE);
}

int entry_seal_shared(const EngineSideBytes *side, EngineSeal *seal, EngineError *error)
{
    return entry_seal_side(side, &seal->roots[ENGINE_SEAL_SIDE], error) &&
           entry_seal_members(side, &seal->roots[ENGINE_SEAL_MEMBERS], error);
}

int entry_seal_make(const unsigned short *lanes, const EngineStream *stream, const EngineSideBytes *side,
                    EngineSeal *seal, EngineError *error)
{
    const int ok =
        ENGINE_CHECK(stream->leaves == side->leaves, side, error, ENGINE_ERROR_LOGIC) &&
        entry_seal_open(stream, seal, error) && entry_seal_lanes(lanes, stream->extent, seal->lane_nodes, error) &&
        entry_seal_chunks(stream, seal->chunk_leaves, error) &&
        entry_seal_stream(stream, seal->chunk_leaves, &seal->roots[ENGINE_SEAL_STREAM], error) &&
        entry_seal_side(side, &seal->roots[ENGINE_SEAL_SIDE], error) &&
        entry_seal_members(side, &seal->roots[ENGINE_SEAL_MEMBERS], error) && entry_seal_sample(stream, seal, error);
    if (ok == 0)
    {
        krep_seal_release(seal);
    }
    return ok;
}

static unsigned long long entry_roots_differ(const EngineSeal *fresh, const EngineSeal *stored, EngineSealRoot root)
{
    return entry_signum_same(&fresh->roots[root], &stored->roots[root]) ? 0ULL : 1ULL;
}

int entry_crystal_opened(const EngineStream *file, const EngineSideBytes *side, const EngineSeal *seal,
                         EngineSeal *fresh_seal, EngineSampleRecord *record, EngineError *error)
{
    EngineSeal fresh;
    record->crystal_read = 1ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = record->extent, .src = file->extent,
               .bytes = EMBED_SIZEOF(record->extent));
    record->root = seal->roots[ENGINE_SEAL_SAMPLE];
    int ok = entry_seal_open(file, &fresh, error);
    record->extent_differ =
        (ok && ((seal->lane_count != fresh.lane_count) || (seal->chunk_count != fresh.chunk_count))) ? 1ULL : 0ULL;
    // The crystal holds no leaf and no node below its roots (krep_io.c). The stream and the decoded lanes give them
    // again here, and each root that they make must match the stored one. The file's seal beside it names a place
    // that differs
    ok = ok && ENGINE_CHECK(record->extent_differ == 0ULL, seal, error, ENGINE_ERROR_LOGIC) &&
         entry_seal_chunks(file, fresh.chunk_leaves, error) &&
         entry_seal_stream(file, fresh.chunk_leaves, &fresh.roots[ENGINE_SEAL_STREAM], error);
    if (ok)
    {
        record->roots_differ += entry_roots_differ(&fresh, seal, ENGINE_SEAL_STREAM);
    }
    // Where the caller gives no construction set, the crystal's own roots of it stand, and the sample root still
    // seals them. A construction set given must match them, and its members the head's count
    if (ok && (side == EMBED_NULL))
    {
        fresh.roots[ENGINE_SEAL_SIDE] = seal->roots[ENGINE_SEAL_SIDE];
        fresh.roots[ENGINE_SEAL_MEMBERS] = seal->roots[ENGINE_SEAL_MEMBERS];
    }
    ok = ok && ((side == EMBED_NULL) || (ENGINE_CHECK(side->leaves == file->leaves, side, error, ENGINE_ERROR_LOGIC) &&
                                         entry_seal_side(side, &fresh.roots[ENGINE_SEAL_SIDE], error) &&
                                         entry_seal_members(side, &fresh.roots[ENGINE_SEAL_MEMBERS], error)));
    if (ok && (side != EMBED_NULL))
    {
        record->roots_differ +=
            entry_roots_differ(&fresh, seal, ENGINE_SEAL_SIDE) + entry_roots_differ(&fresh, seal, ENGINE_SEAL_MEMBERS);
    }
    ok = ok && ENGINE_CHECK(record->roots_differ == 0ULL, seal, error, ENGINE_ERROR_LOGIC);
    if (ok == 0)
    {
        krep_seal_release(&fresh);
    }
    *fresh_seal = fresh;
    return ok;
}

int entry_crystal_closed(const EngineStream *file, const EngineSeal *seal, EngineSeal *fresh,
                         const unsigned short *samples, EngineSampleRecord *record, EngineError *error)
{
    int ok = entry_seal_lanes(samples, file->extent, fresh->lane_nodes, error) && entry_seal_sample(file, fresh, error);
    if (ok)
    {
        record->rebuilt_root = fresh->roots[ENGINE_SEAL_SAMPLE];
        record->root_rebuilt = 1ULL;
        record->roots_differ += entry_roots_differ(fresh, seal, ENGINE_SEAL_SAMPLE);
    }
    ok = ok && ENGINE_CHECK((record->roots_differ == 0ULL) && (record->voxels_differ == 0ULL), seal, error,
                            ENGINE_ERROR_LOGIC);
    krep_seal_release(fresh);
    return ok;
}

int entry_crystal_verify(const EngineStream *file, const EngineSideBytes *side, const EngineSeal *seal,
                         const unsigned short *source, unsigned short *rebuilt, EngineSampleRecord *record,
                         EngineError *error)
{
    // the room of the rebuilt samples, which the call takes and gives back where the caller gives none
    unsigned short *const room = (rebuilt != EMBED_NULL)
                                     ? EMBED_NULL
                                     : (unsigned short *)platform_cell_taken(
                                           (embed_word)entry_lanes(file->extent) * EMBED_SIZEOF(unsigned short),
                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *const samples = (rebuilt != EMBED_NULL) ? rebuilt : room;
    EngineSeal fresh;
    int ok = entry_crystal_opened(file, side, seal, &fresh, record, error);
    const int decoded = ok && ENGINE_CHECK(samples != EMBED_NULL, &samples, error, ENGINE_ERROR_RESOURCE) &&
                        (entry_iapx_decode(file, source, samples, &record->voxels_differ, error) != 0);
    if ((ok != 0) && (decoded == 0))
    {
        krep_seal_release(&fresh);
    }
    ok = ok && decoded && entry_crystal_closed(file, seal, &fresh, samples, record, error);
    platform_cell_released(room, platform_place_g_program_owner);
    return ok;
}

int entry_set_root(const EngineSignum *roots, unsigned long long count, EngineSignum *root, EngineError *error)
{
    // the roots are 32-byte signa, hashed as their bytes
    return entry_keyed(OBSIGNATIO_LEVEL_SET, (const unsigned char *)roots, count * ENGINE_SIGNUM_BYTES, root, error);
}

void entry_signum_text(VerbaLinea *line, const EngineSignum *signum)
{
    for (unsigned int byte = 0u; byte < ENGINE_SIGNUM_BYTES; byte += 1u)
    {
        mmgr_line_hex(line, signum->bytes[byte], 2u);
    }
}

void entry_percent(VerbaLinea *line, unsigned long long part, unsigned long long total)
{
    mmgr_line_decimal_columns(line, (total != 0ULL) ? ((100ULL * part) / total) : 0ULL, 3u);
    mmgr_line_ch(line, '.');
    mmgr_line_decimal(line, (total != 0ULL) ? (((1000ULL * part) / total) % 10ULL) : 0ULL, 1u);
    mmgr_line_ch(line, '%');
}

unsigned long long entry_report_capacity(char *const *samples, unsigned long long reached, const char *source,
                                         const char *set)
{
    const unsigned long long fixed =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = source, .cap = ENTRY_PATH_CAPACITY) +
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = set, .cap = ENTRY_PATH_CAPACITY);
    unsigned long long needed = (2ULL * ENTRY_ROW_TEXT) + fixed;
    for (unsigned long long sample = 0ULL; sample < reached; sample += 1ULL)
    {
        needed += ENTRY_ROW_TEXT + fixed +
                  EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = samples[sample], .cap = ENTRY_PATH_CAPACITY);
    }
    return needed;
}

void entry_report_total(VerbaLinea *line, const EngineSetReport *report, unsigned int count)
{
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, report->sealed, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " samples verified, ");
    mmgr_line_decimal(line, report->voxels, 1u);
    mmgr_line_put(line, " voxels: ");
    mmgr_line_decimal(line, report->crystal_bytes, 1u);
    mmgr_line_put(line, " bytes of ");
    mmgr_line_decimal(line, report->raw_bytes, 1u);
    mmgr_line_put(line, " raw, ");
    entry_percent(line, report->crystal_bytes, report->raw_bytes);
    mmgr_line_put(line, ", in ");
    mmgr_line_decimal(line, report->microseconds / 1000ULL, 1u);
    if (report->sealed != count)
    {
        mmgr_line_put(line, " ms\n  no set root: it seals every sample's, and not every sample verified\n");
        return;
    }
    mmgr_line_put(line, " ms\n  the set's root, sealing every sample's in the order named: ");
    entry_signum_text(line, &report->set_root);
    mmgr_line_ch(line, '\n');
}

void entry_seal_failure(VerbaLinea *line, const EngineSampleRecord *record)
{
    if (record->crystal_read == 0ULL)
    {
        mmgr_line_put(line, "the file did not read as a crystal (missing, short, or arranged otherwise than its head "
                            "describes), so no node was compared");
        return;
    }
    if (record->extent_differ != 0ULL)
    {
        mmgr_line_put(line, "the head's extent disagrees with its seal's node counts, so no node was compared");
        return;
    }
    // The crystal stores its roots alone. A root thus names the part that differs, and the file's seal beside it,
    // where a program wrote one, names the bytes
    mmgr_line_decimal(line, record->roots_differ, 1u);
    mmgr_line_put(line, " roots differ, ");
    mmgr_line_decimal(line, record->voxels_differ, 1u);
    mmgr_line_put(
        line,
        " voxels differ from the source; a seal beside the crystal (.ksg), where one is there, names the bytes; ");
    if (record->root_rebuilt == 0ULL)
    {
        mmgr_line_put(line, "the check stopped before a root was rebuilt, against the file's ");
        entry_signum_text(line, &record->root);
        return;
    }
    mmgr_line_put(line, "root ");
    entry_signum_text(line, &record->rebuilt_root);
    mmgr_line_put(line, " rebuilt against the file's ");
    entry_signum_text(line, &record->root);
}
