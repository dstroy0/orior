// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_io.c: words, limbs, the head, the seal and the parent's construction set
#include "../../codecs/kcr/kcr_codec.h"
#include "../../platform/platform.h"
#include "../ksg/ksg_writing.h"
#include "krep_internal.h"
#include "memoria_operor/memoria_operor.h"

// The shard in its write. A store that seals the shard gets one writer, which holds the shard and its seal beside their
// places until the end. One shard is in its write at a time. NULL where the shard goes straight to its path
typedef struct
{
    KsgWriting *writing;
} KrepShardCtx;

static KrepShardCtx s_krep_shard;

// `count` bytes at `bytes` after the shard's bytes before, through its writer where it has one, else at its path
static int krep_shard_put(const char *path, const void *bytes, unsigned long long count)
{
    return (s_krep_shard.writing != NULL) ? ksg_writing_put(s_krep_shard.writing, (const char *)bytes, count)
                                          : platform_file_appended(path, bytes, count);
}

int krep_bytes_write(VerbaLinea *line, const void *bytes, size_t count)
{
    return (mmgr_line_put_n(line, (const char *)bytes, count) == count) ? 1 : 0;
}

int krep_bytes_read(KrepFileRead *read, void *to, size_t count)
{
    if ((read->at > read->size) || ((read->size - read->at) < (unsigned long long)count))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = read->bytes + read->at, .bytes = count);
    read->at += (unsigned long long)count;
    return 1;
}

// A k-file holds its words and limbs low byte first. A little-endian host holds them so in memory, and it writes or
// reads them all in one copy. A big-endian host puts each through MMgr endian
int krep_words_write(VerbaLinea *line, const unsigned long long *words, size_t count)
{
    if (EMBED_BIG_ENDIAN == 0)
    {
        return krep_bytes_write(line, words, count * sizeof(unsigned long long));
    }
    for (size_t at = 0u; at < count; at += 1u)
    {
        uint8_t bytes[8];
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = bytes, .val = words[at], .width = MMGR_ENDIAN_64);
        if (krep_bytes_write(line, bytes, 8u) == 0)
        {
            return 0;
        }
    }
    return 1;
}

int krep_words_read(KrepFileRead *read, unsigned long long *words, size_t count)
{
    if (EMBED_BIG_ENDIAN == 0)
    {
        return krep_bytes_read(read, words, count * sizeof(unsigned long long));
    }
    for (size_t word = 0u; word < count; word += 1u)
    {
        uint8_t bytes[8];
        if (krep_bytes_read(read, bytes, 8u) == 0)
        {
            return 0;
        }
        words[word] = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes, .width = MMGR_ENDIAN_64);
    }
    return 1;
}

int krep_limbs_write(VerbaLinea *line, const unsigned int *limbs, size_t count)
{
    if (EMBED_BIG_ENDIAN == 0)
    {
        return krep_bytes_write(line, limbs, count * sizeof(unsigned int));
    }
    for (size_t at = 0u; at < count; at += 1u)
    {
        uint8_t bytes[4];
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = bytes, .val = limbs[at], .width = MMGR_ENDIAN_32);
        if (krep_bytes_write(line, bytes, 4u) == 0)
        {
            return 0;
        }
    }
    return 1;
}

int krep_limbs_read(KrepFileRead *read, unsigned int *limbs, size_t count)
{
    if (EMBED_BIG_ENDIAN == 0)
    {
        return krep_bytes_read(read, limbs, count * sizeof(unsigned int));
    }
    for (size_t limb = 0u; limb < count; limb += 1u)
    {
        uint8_t bytes[4];
        if (krep_bytes_read(read, bytes, 4u) == 0)
        {
            return 0;
        }
        // a read of 4 bytes is below 2^32 and fits an unsigned int
        limbs[limb] = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes, .width = MMGR_ENDIAN_32);
    }
    return 1;
}

int krep_head_write(VerbaLinea *line, const char *type)
{
    const unsigned int version = KREP_VERSION;
    return krep_bytes_write(line, KREP_MAGIC, 8u) && krep_bytes_write(line, type, 4u) &&
           (krep_limbs_write(line, &version, 1u) != 0);
}

int krep_head_read(KrepFileRead *read, const char *type)
{
    unsigned char magic[8];
    unsigned char named[4];
    unsigned int version = 0u;
    // memor.cmp reads whole words, past the end of a type of 4 bytes. The type thus compares as one limb.
    // Explicit cast reads the characters of the type as bytes
    return krep_bytes_read(read, magic, 8u) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = magic, .other = KREP_MAGIC, .bytes = 8u) == 0) &&
           krep_bytes_read(read, named, 4u) &&
           (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = named, .width = MMGR_ENDIAN_32) ==
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = (const unsigned char *)type, .width = MMGR_ENDIAN_32)) &&
           (krep_limbs_read(read, &version, 1u) != 0) && (version == KREP_VERSION);
}

int krep_file_begun(KrepFileWrite *write, unsigned long long bytes)
{
    write->bytes = bytes;
    write->cell = (char *)platform_cell_taken(bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (write->cell == NULL)
    {
        return 0;
    }
    // a k-file is at max the memory of the process, which a size_t counts
    write->line = mmgr_line_over(write->cell, (size_t)(bytes + 1ULL));
    return 1;
}

int krep_file_ended(KrepFileWrite *write, const char *path, int whole)
{
    const int filed = whole && (write->cell != NULL) && mmgr_line_ok(&write->line) &&
                      ((unsigned long long)write->line.at == write->bytes) &&
                      (krep_store_written(path, write->cell, write->bytes) != 0);
    platform_cell_released(write->cell, platform_place_g_program_owner);
    write->cell = NULL;
    return filed;
}

int krep_file_taken(KrepFileRead *read, const char *path)
{
    read->at = 0ULL;
    read->size = 0ULL;
    return krep_store_taken(path, &read->bytes, &read->size, &read->mapped);
}

void krep_file_given(KrepFileRead *read)
{
    if (read->mapped && (read->bytes != NULL))
    {
        platform_file_unmapped(read->bytes, read->size);
    }
    read->bytes = NULL;
}

unsigned long long krep_lanes(const unsigned long long extent[4])
{
    unsigned long long lanes = 1ULL;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        if ((extent[axis] == 0ULL) || (extent[axis] > (1ULL << 40u)) || (lanes > ((1ULL << 40u) / extent[axis])))
        {
            return 0ULL;
        }
        lanes *= extent[axis];
    }
    return lanes;
}

static unsigned long long krep_member_words(unsigned long long leaves)
{
    return (leaves != 0ULL) ? ((6ULL * leaves) + 2ULL) : 0ULL;
}

// A coded part goes behind its length, 7 bits a byte, the low bits first. The construction set's members go as the
// code of a run of bytes (kcr_bytes.c)
#define KREP_LENGTH_BYTES 10u

// the bytes of `value` as a length
static unsigned long long krep_length_bytes(unsigned long long value)
{
    unsigned long long bytes = 1ULL;
    for (unsigned long long rest = value >> 7u; rest != 0ULL; rest >>= 7u)
    {
        bytes += 1ULL;
    }
    return bytes;
}

// `value` as a length on the line. 1, or 0 where the put fails
static int krep_length_put(VerbaLinea *line, unsigned long long value)
{
    unsigned char head[KREP_LENGTH_BYTES];
    unsigned long long at = 0ULL;
    for (unsigned long long rest = value; at < KREP_LENGTH_BYTES; rest >>= 7u)
    {
        head[at] = (unsigned char)((rest & 0x7FULL) | ((rest >= 0x80ULL) ? 0x80ULL : 0ULL));
        at += 1ULL;
        if (rest < 0x80ULL)
        {
            break;
        }
    }
    return krep_bytes_write(line, head, (size_t)at) != 0;
}

// One number from the read's place into `value`, 7 bits a byte. 1, or 0 where it runs past the file or past
// KREP_LENGTH_BYTES. A number has one form alone, the one that krep_length_put writes. A last byte of 0 after another
// byte adds nothing, and the tenth byte holds bit 63 alone. The read refuses every other form
static int krep_number_read(KrepFileRead *read, unsigned long long *value)
{
    unsigned long long number = 0ULL;
    int ended = 0;
    int least = 0;
    for (unsigned int part = 0u; (part < KREP_LENGTH_BYTES) && !ended && (read->at < read->size); part += 1u)
    {
        const unsigned char byte = read->bytes[read->at];
        read->at += 1ULL;
        number |= (unsigned long long)(byte & 0x7Fu) << (7u * part);
        ended = (byte & 0x80u) == 0u;
        least = ((part == 0u) || (byte != 0u)) && (((part + 1u) < KREP_LENGTH_BYTES) || (byte <= 1u));
    }
    *value = number;
    return ended && least;
}

// one length from the read's place into `value`: 1, or 0 where it does not read or the bytes it counts pass the file
static int krep_length_read(KrepFileRead *read, unsigned long long *value)
{
    return krep_number_read(read, value) && (*value <= krep_remaining(read));
}

// The words of a head, each as a number of 7 bits a byte. A head's words are mostly small, and so its numbers take few
// bytes. These calls put them, read them and count their bytes
static int krep_numbers_put(VerbaLinea *line, const unsigned long long *numbers, size_t count)
{
    int ok = 1;
    for (size_t at = 0u; ok && (at < count); at += 1u)
    {
        ok = krep_length_put(line, numbers[at]);
    }
    return ok;
}

static int krep_numbers_read(KrepFileRead *read, unsigned long long *numbers, size_t count)
{
    int ok = 1;
    for (size_t at = 0u; ok && (at < count); at += 1u)
    {
        ok = krep_number_read(read, &numbers[at]);
    }
    return ok;
}

static unsigned long long krep_numbers_bytes(const unsigned long long *numbers, size_t count)
{
    unsigned long long bytes = 0ULL;
    for (size_t at = 0u; at < count; at += 1u)
    {
        bytes += krep_length_bytes(numbers[at]);
    }
    return bytes;
}

void krep_crystal_words(const EngineStream *stream, unsigned long long head[KREP_CRYSTAL_HEAD_WORDS])
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head[KREP_HEAD_EXTENT], .src = stream->extent,
               .bytes = 4u * sizeof(unsigned long long));
    head[KREP_HEAD_BITS] = stream->bits;
    head[KREP_HEAD_LANE_OFFSET] = stream->lane_offset;
    head[KREP_HEAD_LEAVES] = stream->leaves;
    head[KREP_HEAD_PARENT] = stream->parent.format;
    head[KREP_HEAD_PARENT_ELEMENT] = stream->parent.element;
    head[KREP_HEAD_PARENT_AXES] = stream->parent.axes;
    head[KREP_HEAD_PARENT_CHANNELS] = stream->parent.channels;
    head[KREP_HEAD_PARENT_CHANNEL] = stream->parent.channel;
    head[KREP_HEAD_BASIS] = stream->basis;
    head[KREP_HEAD_RANKS] = stream->ranks;
    head[KREP_HEAD_RANK_BITS] = stream->rank_bits;
}

// the base of a crystal file, and of a shard's first crystal
static const unsigned long long krep_no_base[KREP_CRYSTAL_HEAD_WORDS] = {0ULL};

// The mask of `head` against `base` (kcr.h). The bits word goes in every head, as it is the code's own length. A
// shard's crystals can then code at once, each against a base that no code has to finish first
static unsigned long long krep_head_mask(const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS],
                                         const unsigned long long base[KREP_CRYSTAL_HEAD_WORDS])
{
    unsigned long long mask = 1ULL << KREP_HEAD_BITS;
    for (unsigned int word = 0u; word < KREP_CRYSTAL_HEAD_WORDS; word += 1u)
    {
        mask |= (head[word] != base[word]) ? (1ULL << word) : 0ULL;
    }
    return mask;
}

static unsigned long long krep_head_bytes(const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS],
                                          const unsigned long long base[KREP_CRYSTAL_HEAD_WORDS])
{
    const unsigned long long mask = krep_head_mask(head, base);
    unsigned long long bytes = krep_length_bytes(mask);
    for (unsigned int word = 0u; word < KREP_CRYSTAL_HEAD_WORDS; word += 1u)
    {
        bytes += ((mask >> word) & 1ULL) ? krep_length_bytes(head[word]) : 0ULL;
    }
    return bytes;
}

static int krep_head_put(VerbaLinea *line, const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS],
                         const unsigned long long base[KREP_CRYSTAL_HEAD_WORDS])
{
    const unsigned long long mask = krep_head_mask(head, base);
    int ok = krep_length_put(line, mask);
    for (unsigned int word = 0u; ok && (word < KREP_CRYSTAL_HEAD_WORDS); word += 1u)
    {
        ok = ((mask >> word) & 1ULL) ? krep_length_put(line, head[word]) : 1;
    }
    return ok;
}

// The head from the read's place against `base`. 1, or 0 where it does not read, or its mask is not the one that
// krep_head_put writes. Such a mask names a word past the head, leaves out the bits, or names a word that the base
// gives already
static int krep_head_parsed(KrepFileRead *read, const unsigned long long base[KREP_CRYSTAL_HEAD_WORDS],
                            unsigned long long head[KREP_CRYSTAL_HEAD_WORDS])
{
    unsigned long long mask = 0ULL;
    int ok = krep_number_read(read, &mask) && ((mask >> KREP_CRYSTAL_HEAD_WORDS) == 0ULL) &&
             (((mask >> KREP_HEAD_BITS) & 1ULL) != 0ULL);
    for (unsigned int word = 0u; ok && (word < KREP_CRYSTAL_HEAD_WORDS); word += 1u)
    {
        head[word] = base[word];
        ok = ((mask >> word) & 1ULL) ? krep_number_read(read, &head[word]) : 1;
    }
    return ok && (mask == krep_head_mask(head, base));
}

// A crystal file opens with the k-file's head and holds all four roots. A shard's crystal has neither, as the shard
// holds its head and the construction set gives the other two roots
unsigned int krep_crystal_roots(const unsigned long long *base)
{
    return (base == NULL) ? ENGINE_SEAL_ROOTS : KREP_CRYSTAL_SHARD_ROOTS;
}

unsigned long long krep_crystal_bytes(const EngineStream *stream, const unsigned long long *base)
{
    unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
    krep_crystal_words(stream, head);
    return ((base == NULL) ? KREP_HEAD_BYTES : 0ULL) + krep_head_bytes(head, (base == NULL) ? krep_no_base : base) +
           (ENGINE_SIGNUM_BYTES * krep_crystal_roots(base)) + (4ULL * ((stream->bits + 31ULL) / 32ULL));
}

// The crystal holds the first `roots` roots of the seal and no node below them. A node is a signum, which looks random
// to every coder, and the decoded lanes and the stream give each node again. The file's seal beside it (ksg.h) names a
// place that differs
static int krep_seal_write(VerbaLinea *crystal, const EngineSeal *seal, unsigned int roots, EngineError *error)
{
    return KREP_IO(krep_bytes_write(crystal, seal->roots, sizeof(EngineSignum) * roots) != 0, seal->roots, error);
}

// the lane nodes of `extent`: its rows, its planes, its volumes and one for the lanes, as the seal counts them. 0 for
// an empty extent, or for one past 2^42 lanes
static unsigned long long krep_lane_nodes(const unsigned long long extent[4])
{
    unsigned long long lanes = 1ULL;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        if ((extent[axis] == 0ULL) || (extent[axis] > (1ULL << 42u)) || (lanes > ((1ULL << 42u) / extent[axis])))
        {
            return 0ULL;
        }
        lanes *= extent[axis];
    }
    const unsigned long long volumes = extent[0];
    const unsigned long long planes = volumes * extent[1];
    const unsigned long long rows = planes * extent[2];
    return rows + planes + volumes + 1ULL;
}

int krep_seal_read(KrepFileRead *crystal, const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS], unsigned int roots,
                   EngineSeal *seal, EngineError *error)
{
    // The extent gives the count of the lane nodes, and the bits give the chunks. The bits fit the bytes left, and the
    // head's extent is below 2^42 lanes. Thus a check that makes the nodes again asks the pool for cells of a count
    // that the file bounds
    const unsigned long long bits = head[KREP_HEAD_BITS];
    const unsigned long long nodes = krep_lane_nodes(&head[KREP_HEAD_EXTENT]);
    if (!KREP_CHECK((nodes != 0ULL) && ((bits / 8ULL) <= krep_remaining(crystal)), head, error, ENGINE_ERROR_LOGIC))
    {
        return 0;
    }
    seal->lane_count = nodes;
    seal->chunk_count = (bits + KREP_CRYSTAL_CHUNK_BITS - 1ULL) / KREP_CRYSTAL_CHUNK_BITS;
    return KREP_CHECK(roots <= ENGINE_SEAL_ROOTS, seal, error, ENGINE_ERROR_REQUEST) &&
           KREP_IO(krep_bytes_read(crystal, seal->roots, sizeof(EngineSignum) * roots) != 0, seal->roots, error);
}

int krep_crystal_put(VerbaLinea *crystal, const EngineStream *stream, const EngineSeal *seal,
                     const unsigned long long *base, EngineError *error)
{
    unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
    krep_crystal_words(stream, head);
    const size_t limbs = (size_t)((stream->bits + 31ULL) / 32ULL);
    // The chunks of the stream start at the bits that KREP_CRYSTAL_CHUNK_BITS sets, and the file holds no offset. The
    // reader counts the chunks and the lane nodes again, and so the seal must hold those counts
    return KREP_CHECK(
               (seal->chunk_count == stream->chunks) &&
                   (stream->chunks == ((stream->bits + KREP_CRYSTAL_CHUNK_BITS - 1ULL) / KREP_CRYSTAL_CHUNK_BITS)) &&
                   (seal->lane_count == krep_lane_nodes(stream->extent)),
               seal, error, ENGINE_ERROR_REQUEST) &&
           ((base != NULL) || KREP_IO(krep_head_write(crystal, KREP_TYPE_CRYSTAL) != 0, crystal, error)) &&
           KREP_IO(krep_head_put(crystal, head, (base == NULL) ? krep_no_base : base) != 0, head, error) &&
           krep_seal_write(crystal, seal, krep_crystal_roots(base), error) &&
           KREP_IO(krep_limbs_write(crystal, stream->stream, limbs) != 0, stream->stream, error);
}

int krep_crystal_write(const KrepCrystalRequest *request)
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
    KrepFileWrite write;
    const int begun = KREP_CHECK(krep_file_begun(&write, krep_crystal_bytes(request->stream, NULL)) != 0, &write, error,
                                 ENGINE_ERROR_RESOURCE);
    const int ok = begun && krep_crystal_put(&write.line, request->stream, request->seal, NULL, error);
    return begun && KREP_IO(krep_file_ended(&write, request->path, ok) != 0, request->path, error) && ok;
}

int krep_crystal_head_from(const void *subject, KrepFileRead *crystal, const unsigned long long *base,
                           EngineStream *stream, unsigned long long head[KREP_CRYSTAL_HEAD_WORDS], EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = head, .bytes = KREP_CRYSTAL_HEAD_WORDS * sizeof(unsigned long long),
               .val = 0);
    const int ok = KREP_IO(crystal->bytes != NULL, subject, error) &&
                   ((base != NULL) || KREP_IO(krep_head_read(crystal, KREP_TYPE_CRYSTAL) != 0, crystal, error)) &&
                   KREP_IO(krep_head_parsed(crystal, (base == NULL) ? krep_no_base : base, head) != 0, head, error);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream->extent, .src = &head[KREP_HEAD_EXTENT],
               .bytes = 4u * sizeof(unsigned long long));
    stream->chunks = (head[KREP_HEAD_BITS] + KREP_CRYSTAL_CHUNK_BITS - 1ULL) / KREP_CRYSTAL_CHUNK_BITS;
    stream->bits = head[KREP_HEAD_BITS];
    stream->lane_offset = head[KREP_HEAD_LANE_OFFSET];
    stream->leaves = head[KREP_HEAD_LEAVES];
    stream->parent.format = head[KREP_HEAD_PARENT];
    stream->parent.element = head[KREP_HEAD_PARENT_ELEMENT];
    stream->parent.axes = head[KREP_HEAD_PARENT_AXES];
    stream->parent.channels = head[KREP_HEAD_PARENT_CHANNELS];
    stream->parent.channel = head[KREP_HEAD_PARENT_CHANNEL];
    stream->basis = head[KREP_HEAD_BASIS];
    stream->ranks = head[KREP_HEAD_RANKS];
    stream->rank_bits = head[KREP_HEAD_RANK_BITS];
    const unsigned long long lanes = ok ? krep_lanes(stream->extent) : 0ULL;
    // A rule outside tower_level.h's set gives no level, and bits 16 to 31 name nothing. A form outside kcr.h's set
    // names no stream. A crystal of no rule names no crystal, and a crystal of a rule takes the tower form alone
    const unsigned int rule = KREP_BASIS_RULE(stream->basis);
    const unsigned int form = KREP_BASIS_FORM(stream->basis);
    const int based = (rule <= TOWER_LEVEL_LAST) && (((stream->basis >> 16u) & 0xFFFFULL) == 0ULL) &&
                      (form <= KREP_FORM_LAST) &&
                      ((rule != TOWER_LEVEL_NONE) ? (form == KREP_FORM_TOWER)
                                                  : (KREP_BASIS_CRYSTAL(stream->basis) == 0ULL));
    // a bridge reads the parent's words to write its file. A head whose parent no bridge knows is thus broken
    const unsigned int element_bytes = KREP_PARENT_ELEMENT_BYTES(stream->parent.element);
    const int parented = (stream->parent.format != 0ULL) && (stream->parent.format <= KREP_PARENT_LAST) &&
                         ((element_bytes == 1u) || (element_bytes == 2u) || (element_bytes == 4u) ||
                          (element_bytes == 8u)) &&
                         (KREP_PARENT_ELEMENT_TYPE(stream->parent.element) <= 2u) &&
                         (stream->parent.channels != 0ULL) && (stream->parent.channel < stream->parent.channels);
    // A stream of ranks codes an element of 4 or 8 bytes, with no basis. Its ranks' part ends within the stream, and
    // its table starts at the next limb. A head of no ranks holds no rank bits
    const unsigned long long rank_limb_bits = 32ULL * ((stream->rank_bits + 31ULL) / 32ULL);
    const int ranked =
        (stream->ranks == 0ULL)
            ? (stream->rank_bits == 0ULL)
            : ((stream->ranks <= KREP_RANKS_MOST) && (element_bytes >= 4u) && (stream->basis == 0ULL) &&
               (stream->rank_bits != 0ULL) && (stream->rank_bits <= stream->bits) && (rank_limb_bits < stream->bits));
    return ok && KREP_CHECK((lanes != 0ULL) && (stream->chunks <= lanes) && (stream->bits <= (64ULL * lanes)) &&
                                parented && based && ranked,
                            head, error, ENGINE_ERROR_LOGIC);
}

// the bytes of the file that a read has not reached; a read never passes the size
unsigned long long krep_remaining(const KrepFileRead *crystal)
{
    return (crystal->at <= crystal->size) ? (crystal->size - crystal->at) : 0ULL;
}

// 1 where the members' words, names and side bytes fit the bytes left. A size from the head bounds a cell only once the
// file holds it. Thus a broken head errors before it asks the pool for a cell of its size
static int krep_construction_fit(const KrepFileRead *read, const unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS])
{
    const unsigned long long left = krep_remaining(read);
    const unsigned long long leaves = head[KREP_CONSTRUCTION_LEAVES];
    // each leaf takes six words and the two starts take one more each: 8 (6 leaves + 2) bytes
    if ((leaves == 0ULL) || (leaves > ((left / 8ULL) / 6ULL)))
    {
        return 0;
    }
    const unsigned long long words = 8ULL * krep_member_words(leaves);
    const unsigned long long names = head[KREP_CONSTRUCTION_NAMES_BYTES];
    return (words <= left) && (names <= (left - words)) &&
           (head[KREP_CONSTRUCTION_SIDE_BYTES] == (left - words - names));
}

// 1 where no start passes the one after it. With the last start at the count of bytes, each member lies inside them
static int krep_starts_rise(const unsigned long long *starts, unsigned long long leaves)
{
    int rises = 1;
    for (unsigned long long leaf = 0ULL; rises && (leaf < leaves); leaf += 1ULL)
    {
        rises = starts[leaf] <= starts[leaf + 1ULL];
    }
    return rises;
}

static int krep_members_read(KrepFileRead *read, const unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS],
                             EngineSideBytes *side, EngineError *error)
{
    const size_t leaves = (size_t)head[KREP_CONSTRUCTION_LEAVES];
    const unsigned long long names = head[KREP_CONSTRUCTION_NAMES_BYTES];
    const unsigned long long bytes = head[KREP_CONSTRUCTION_SIDE_BYTES];
    side->leaves = head[KREP_CONSTRUCTION_LEAVES];
    // the side is a local of the ingest, which gives it back before its call returns: cells of the temporary tier
    side->pixel_at = (unsigned long long *)platform_cell_cleared(leaves + 1u, sizeof(unsigned long long),
                                                                 platform_place_g_program_owner,
                                                                 PLATFORM_TIER_TEMPORARY);
    side->pixel_stored = (unsigned long long *)platform_cell_cleared(leaves + 1u, sizeof(unsigned long long),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    side->byte_start = (unsigned long long *)platform_cell_cleared(leaves + 1u, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->name_start = (unsigned long long *)platform_cell_cleared(leaves + 1u, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->member_crc = (unsigned long long *)platform_cell_cleared(leaves + 1u, sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->member_bytes = (unsigned long long *)platform_cell_cleared(leaves + 1u, sizeof(unsigned long long),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    side->names =
        (char *)platform_cell_taken((size_t)names + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    side->bytes = (unsigned char *)platform_cell_taken((size_t)bytes + 1u, platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    return KREP_CHECK((side->pixel_at != NULL) && (side->pixel_stored != NULL) && (side->byte_start != NULL) &&
                          (side->name_start != NULL) && (side->member_crc != NULL) && (side->member_bytes != NULL) &&
                          (side->names != NULL) && (side->bytes != NULL),
                      side, error, ENGINE_ERROR_RESOURCE) &&
           KREP_IO(krep_words_read(read, side->pixel_at, leaves) != 0, side->pixel_at, error) &&
           KREP_IO(krep_words_read(read, side->pixel_stored, leaves) != 0, side->pixel_stored, error) &&
           KREP_IO(krep_words_read(read, side->byte_start, leaves + 1u) != 0, side->byte_start, error) &&
           KREP_IO(krep_words_read(read, side->name_start, leaves + 1u) != 0, side->name_start, error) &&
           KREP_CHECK((side->byte_start[leaves] == bytes) && (side->name_start[leaves] == names) &&
                          krep_starts_rise(side->byte_start, side->leaves) &&
                          krep_starts_rise(side->name_start, side->leaves),
                      side, error, ENGINE_ERROR_LOGIC) &&
           KREP_IO(krep_words_read(read, side->member_crc, leaves) != 0, side->member_crc, error) &&
           KREP_IO(krep_words_read(read, side->member_bytes, leaves) != 0, side->member_bytes, error) &&
           KREP_IO(krep_bytes_read(read, side->names, (size_t)names) != 0, side->names, error) &&
           KREP_IO(krep_bytes_read(read, side->bytes, (size_t)bytes) != 0, side->bytes, error);
}

int krep_construction_path(char *out, size_t capacity, const char *crystal)
{
    size_t length = 0u;
    while (crystal[length] != '\0')
    {
        length += 1u;
    }
    const char *const crystal_suffix = ".kcr";
    int suffixed = length >= 4u;
    for (size_t at = 0u; suffixed && (at < 4u); at += 1u)
    {
        suffixed = crystal[length - 4u + at] == crystal_suffix[at];
    }
    const size_t stem = suffixed ? (length - 4u) : length;
    if ((stem + 5u) > capacity)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = crystal, .bytes = stem);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[stem], .src = KREP_CONSTRUCTION_SUFFIX, .bytes = 5u);
    return 1;
}

// the bytes of the set's members before their code: the tables, the names and the side bytes
static unsigned long long krep_members_raw(const EngineSideBytes *side)
{
    const unsigned long long leaves = side->leaves;
    return (8ULL * krep_member_words(leaves)) + side->name_start[leaves] + side->byte_start[leaves];
}

// The members as they go before their code, put on the line: the tables, the names and the side bytes
static int krep_members_put(VerbaLinea *out, const EngineSideBytes *side, EngineError *error)
{
    const size_t leaves = (size_t)side->leaves;
    return KREP_IO(krep_words_write(out, side->pixel_at, leaves) != 0, side->pixel_at, error) &&
           KREP_IO(krep_words_write(out, side->pixel_stored, leaves) != 0, side->pixel_stored, error) &&
           KREP_IO(krep_words_write(out, side->byte_start, leaves + 1u) != 0, side->byte_start, error) &&
           KREP_IO(krep_words_write(out, side->name_start, leaves + 1u) != 0, side->name_start, error) &&
           KREP_IO(krep_words_write(out, side->member_crc, leaves) != 0, side->member_crc, error) &&
           KREP_IO(krep_words_write(out, side->member_bytes, leaves) != 0, side->member_bytes, error) &&
           KREP_IO(krep_bytes_write(out, side->names, (size_t)side->name_start[leaves]) != 0, side->names, error) &&
           KREP_IO(krep_bytes_write(out, side->bytes, (size_t)side->byte_start[leaves]) != 0, side->bytes, error);
}

// The code of the members into a temporary cell, `*code`, which the caller gives back. The members lie in a cell
// above it until the code ends. The answer is the code's length, or ~0 with the error set
static unsigned long long krep_members_coded(const EngineSideBytes *side, unsigned char **code, EngineError *error)
{
    const unsigned long long raw = krep_members_raw(side);
    const unsigned long long bound = kcr_bytes_bound(raw);
    *code = (unsigned char *)platform_cell_taken((size_t)bound, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const laid =
        (*code != NULL) ? (unsigned char *)platform_cell_taken((size_t)raw + 1u, platform_place_g_program_owner,
                                                               PLATFORM_TIER_TEMPORARY)
                        : NULL;
    VerbaLinea line = mmgr_line_over((char *)laid, (size_t)raw + 1u);
    int ok = KREP_CHECK(laid != NULL, &laid, error, ENGINE_ERROR_RESOURCE) && krep_members_put(&line, side, error) &&
             KREP_CHECK(mmgr_line_ok(&line) && ((unsigned long long)line.at == raw), &line, error, ENGINE_ERROR_LOGIC);
    const unsigned long long length = ok ? kcr_bytes_encode(laid, raw, *code, bound) : ~0ULL;
    ok = ok && KREP_CHECK(length <= bound, code, error, ENGINE_ERROR_RESOURCE);
    platform_cell_released(laid, platform_place_g_program_owner);
    return ok ? length : ~0ULL;
}

// the head of the parent's construction set: its kind, its leaves, its side bytes and its names' bytes
static void krep_construction_head(const EngineSideBytes *side, unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS])
{
    const size_t leaves = (size_t)side->leaves;
    head[KREP_CONSTRUCTION_KIND] = KREP_CONSTRUCTION_PARENT;
    head[KREP_CONSTRUCTION_LEAVES] = side->leaves;
    head[KREP_CONSTRUCTION_SIDE_BYTES] = side->byte_start[leaves];
    head[KREP_CONSTRUCTION_NAMES_BYTES] = side->name_start[leaves];
}

// the bytes of the set's k-file head and its own head's numbers
static unsigned long long krep_construction_head_bytes(const EngineSideBytes *side)
{
    unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS];
    krep_construction_head(side, head);
    return KREP_HEAD_BYTES + krep_numbers_bytes(head, KREP_CONSTRUCTION_HEAD_WORDS);
}

unsigned long long krep_construction_held(const EngineSideBytes *side)
{
    return (side->leaves != 0ULL) ? (krep_construction_head_bytes(side) + krep_members_raw(side)) : 0ULL;
}

unsigned long long krep_construction_bytes(const EngineSideBytes *side)
{
    if (side->leaves == 0ULL)
    {
        return 0ULL;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    unsigned char *code = NULL;
    const unsigned long long length = krep_members_coded(side, &code, &error);
    platform_cell_released(code, platform_place_g_program_owner);
    return (length != ~0ULL) ? (krep_construction_head_bytes(side) + krep_length_bytes(length) + length) : 0ULL;
}

int krep_construction_put(VerbaLinea *out, const EngineSideBytes *side, EngineError *error)
{
    unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS];
    krep_construction_head(side, head);
    unsigned char *code = NULL;
    const unsigned long long length = krep_members_coded(side, &code, error);
    const int ok = (length != ~0ULL) && KREP_IO(krep_head_write(out, KREP_TYPE_CONSTRUCTION_SET) != 0, out, error) &&
                   KREP_IO(krep_numbers_put(out, head, KREP_CONSTRUCTION_HEAD_WORDS) != 0, head, error) &&
                   KREP_IO(krep_length_put(out, length) != 0, out, error) &&
                   KREP_IO(krep_bytes_write(out, code, (size_t)length) != 0, code, error);
    platform_cell_released(code, platform_place_g_program_owner);
    return ok;
}

int krep_construction_write(const char *path, const EngineSideBytes *side, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (side != NULL) && (side->leaves != 0ULL), &side, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    KrepFileWrite write;
    const int begun =
        KREP_CHECK(krep_file_begun(&write, krep_construction_bytes(side)) != 0, &write, error, ENGINE_ERROR_RESOURCE);
    const int ok = begun && krep_construction_put(&write.line, side, error);
    return begun && KREP_IO(krep_file_ended(&write, path, ok) != 0, path, error) && ok;
}

int krep_construction_counted(const KrepFileRead *read, unsigned long long *leaves, EngineError *error)
{
    // a copy of the read takes the head, and so the parse after it starts at the set's first byte
    KrepFileRead peek = *read;
    unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS] = {0ULL, 0ULL, 0ULL, 0ULL};
    const int ok = KREP_IO(peek.bytes != NULL, read, error) &&
                   KREP_IO(krep_head_read(&peek, KREP_TYPE_CONSTRUCTION_SET) != 0, read, error) &&
                   KREP_IO(krep_numbers_read(&peek, head, KREP_CONSTRUCTION_HEAD_WORDS) != 0, head, error) &&
                   KREP_CHECK((head[KREP_CONSTRUCTION_KIND] == KREP_CONSTRUCTION_PARENT) &&
                                  (head[KREP_CONSTRUCTION_LEAVES] != 0ULL),
                              head, error, ENGINE_ERROR_LOGIC);
    *leaves = ok ? head[KREP_CONSTRUCTION_LEAVES] : 0ULL;
    return ok;
}

// The members of the set from their code at the read's place, behind its length. The code fills one temporary cell
// of the members' bytes, which the head counts, and the members then read from that cell. 1, or 0 with the error set
static int krep_members_decoded(KrepFileRead *read, const unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS],
                                EngineSideBytes *side, EngineError *error)
{
    const unsigned long long leaves = head[KREP_CONSTRUCTION_LEAVES];
    const unsigned long long names = head[KREP_CONSTRUCTION_NAMES_BYTES];
    const unsigned long long bytes = head[KREP_CONSTRUCTION_SIDE_BYTES];
    unsigned long long length = 0ULL;
    // each count stays below 2^48, and their sum then fits a word
    const int counted = (leaves != 0ULL) && (leaves < (1ULL << 40u)) && (names < (1ULL << 48u)) &&
                        (bytes < (1ULL << 48u)) && krep_length_read(read, &length) &&
                        ((read->at + length) == read->size);
    if (!KREP_CHECK(counted, head, error, ENGINE_ERROR_LOGIC))
    {
        return 0;
    }
    const unsigned long long raw = (8ULL * krep_member_words(leaves)) + names + bytes;
    unsigned char *const laid = (unsigned char *)platform_cell_taken((size_t)raw + 1u, platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    KrepFileRead members = {laid, raw, 0ULL, 0};
    const int ok = KREP_CHECK(laid != NULL, &laid, error, ENGINE_ERROR_RESOURCE) &&
                   KREP_CHECK(kcr_bytes_decode(&read->bytes[read->at], length, laid, raw) != 0, read, error,
                              ENGINE_ERROR_LOGIC) &&
                   KREP_CHECK(krep_construction_fit(&members, head), head, error, ENGINE_ERROR_LOGIC) &&
                   krep_members_read(&members, head, side, error) &&
                   KREP_CHECK(members.at == members.size, &members, error, ENGINE_ERROR_LOGIC);
    read->at += length;
    platform_cell_released(laid, platform_place_g_program_owner);
    return ok;
}

int krep_construction_parse(KrepFileRead *read, unsigned long long leaves, EngineSideBytes *side, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
    unsigned long long head[KREP_CONSTRUCTION_HEAD_WORDS] = {0ULL, 0ULL, 0ULL, 0ULL};
    const int ok = KREP_IO(read->bytes != NULL, read, error) &&
                   KREP_IO(krep_head_read(read, KREP_TYPE_CONSTRUCTION_SET) != 0, read, error) &&
                   KREP_IO(krep_numbers_read(read, head, KREP_CONSTRUCTION_HEAD_WORDS) != 0, head, error) &&
                   KREP_CHECK((head[KREP_CONSTRUCTION_KIND] == KREP_CONSTRUCTION_PARENT) &&
                                  (head[KREP_CONSTRUCTION_LEAVES] == leaves),
                              head, error, ENGINE_ERROR_LOGIC) &&
                   krep_members_decoded(read, head, side, error) &&
                   KREP_CHECK(read->at == read->size, read, error, ENGINE_ERROR_LOGIC);
    if (ok == 0)
    {
        krep_side_release(side);
    }
    return ok;
}

int krep_construction_read(const char *path, unsigned long long leaves, EngineSideBytes *side, EngineError *error)
{
    if (error == NULL)
    {
        return 0;
    }
    if (!KREP_CHECK((path != NULL) && (side != NULL), &side, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
    KrepFileRead read;
    const int ok =
        KREP_IO(krep_file_taken(&read, path) != 0, path, error) && krep_construction_parse(&read, leaves, side, error);
    krep_file_given(&read);
    return ok;
}

int krep_shard_begun(const char *path, unsigned int parent, EngineError *error)
{
    if ((error == NULL) || !KREP_CHECK((path != NULL) && (parent != 0u) && (parent <= (unsigned int)KREP_PARENT_LAST),
                                       &path, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // A shard goes to the disk a part at a time, each part after the last, and so it holds one part in memory. A run
    // keeps each of its files whole, and so it holds no shard yet
    // The head's bytes, then one byte for the terminator. Each write of the line stores that terminator after its
    // bytes, and so the line's room holds it
    unsigned char head[KREP_HEAD_BYTES + (4u * KSH_HEAD_LIMBS) + 1u];
    VerbaLinea line = mmgr_line_over((char *)head, sizeof(head));
    const unsigned int limbs[KSH_HEAD_LIMBS] = {KSH_FORMAT_PARTS, parent};
    if (!KREP_CHECK(krep_store_whole() == 0, path, error, ENGINE_ERROR_REQUEST) ||
        !KREP_IO(krep_head_write(&line, KREP_TYPE_SHARD) != 0, &line, error) ||
        !KREP_IO(krep_limbs_write(&line, limbs, KSH_HEAD_LIMBS) != 0, &line, error))
    {
        return 0;
    }
    // a shard that a write before it left open goes away whole, and this one starts on its own writer
    (void)ksg_writing_closed(s_krep_shard.writing, 0);
    s_krep_shard.writing = krep_store_sealed(path) ? ksg_writing_opened(path) : NULL;
    return KREP_IO((krep_store_sealed(path) == 0) || (s_krep_shard.writing != NULL), path, error) &&
           KREP_IO(((s_krep_shard.writing != NULL) ? krep_shard_put(path, head, sizeof(head) - 1u)
                                                   : platform_file_written(path, head, sizeof(head) - 1u)) != 0,
                   path, error);
}

// a part's tag, its kind and its bytes, after the parts before it
static int krep_shard_tagged(const char *path, unsigned long long kind, unsigned long long count, EngineError *error)
{
    // the tag's numbers, then one byte for the terminator that each write of the line stores
    unsigned char tag[(KSH_TAG_WORDS * KREP_LENGTH_BYTES) + 1u];
    VerbaLinea line = mmgr_line_over((char *)tag, sizeof(tag));
    const unsigned long long words[KSH_TAG_WORDS] = {kind, count};
    return KREP_IO(krep_numbers_put(&line, words, KSH_TAG_WORDS) != 0, &line, error) &&
           KREP_IO(krep_shard_put(path, tag, line.at) != 0, path, error);
}

int krep_shard_appended(const char *path, const KrepShardPart *part, EngineError *error)
{
    return KREP_CHECK((path != NULL) && (part != NULL) &&
                          ((part->kind == KSH_PART_CRYSTAL) || (part->kind == KSH_PART_CONSTRUCTION)) &&
                          (part->bytes != NULL) && (part->count != 0ULL),
                      &part, error, ENGINE_ERROR_REQUEST) &&
           krep_shard_tagged(path, part->kind, part->count, error) &&
           KREP_IO(krep_shard_put(path, part->bytes, part->count) != 0, path, error);
}

int krep_shard_ended(const char *path, int whole, EngineError *error)
{
    int ok = KREP_CHECK(path != NULL, &path, error, ENGINE_ERROR_REQUEST) && (whole != 0) &&
             krep_shard_tagged(path, KSH_PART_END, 0ULL, error);
    // a sealed shard and its seal go into their places now, or away where the shard is not whole
    if (s_krep_shard.writing != NULL)
    {
        ok = KREP_IO(ksg_writing_closed(s_krep_shard.writing, ok) != 0, path, error) && ok;
        s_krep_shard.writing = NULL;
    }
    return ok;
}

// The tag at `*at` of the shard at `path`, `size` bytes long, read alone: its kind and its count of bytes, two
// numbers. `*at` then moves past the tag
static int krep_shard_tag_read(const char *path, unsigned long long *at, unsigned long long size,
                               unsigned long long words[KSH_TAG_WORDS], EngineError *error)
{
    unsigned char tag[KREP_LENGTH_BYTES * KSH_TAG_WORDS];
    const unsigned long long left = (*at <= size) ? (size - *at) : 0ULL;
    const unsigned long long reach = (left < sizeof(tag)) ? left : sizeof(tag);
    unsigned long long got = 0ULL;
    KrepFileRead read = {tag, reach, 0ULL, 0};
    const int ok =
        KREP_CHECK(reach != 0ULL, at, error, ENGINE_ERROR_LOGIC) &&
        KREP_IO((platform_file_read_at(path, *at, tag, reach, &got) != 0) && (got == reach), path, error) &&
        KREP_CHECK(krep_numbers_read(&read, words, KSH_TAG_WORDS) != 0, &read, error, ENGINE_ERROR_LOGIC);
    *at += ok ? read.at : 0ULL;
    return ok;
}

int krep_shard_indexed(const char *path, unsigned int *parent, KrepShardPart *parts, unsigned long long capacity,
                       unsigned long long *count, EngineError *error)
{
    if ((error == NULL) || !KREP_CHECK((path != NULL) && (count != NULL) && ((parts != NULL) || (capacity == 0ULL)),
                                       &path, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    *count = 0ULL;
    // a run holds its files whole, and writes no shard (krep_shard_begun)
    unsigned char head[KREP_HEAD_BYTES + (4u * KSH_HEAD_LIMBS)];
    unsigned long long size = 0ULL;
    unsigned long long got = 0ULL;
    unsigned int limbs[KSH_HEAD_LIMBS] = {0u, 0u};
    KrepFileRead read = {head, sizeof(head), 0ULL, 0};
    int ok =
        KREP_CHECK(krep_store_whole() == 0, &path, error, ENGINE_ERROR_REQUEST) &&
        KREP_IO(platform_file_size(path, &size) != 0, path, error) &&
        KREP_IO((platform_file_read_at(path, 0ULL, head, sizeof(head), &got) != 0) && (got == sizeof(head)), path,
                error) &&
        KREP_IO(krep_head_read(&read, KREP_TYPE_SHARD) != 0, &read, error) &&
        KREP_IO(krep_limbs_read(&read, limbs, KSH_HEAD_LIMBS) != 0, &read, error) &&
        KREP_CHECK((limbs[0] == KSH_FORMAT_PARTS) && (limbs[1] != 0u) && (limbs[1] <= (unsigned int)KREP_PARENT_LAST),
                   limbs, error, ENGINE_ERROR_LOGIC);
    if (parent != NULL)
    {
        *parent = ok ? limbs[1] : 0u;
    }
    // the tags give the parts in turn, each part's bytes after its tag, and the end tag stops them at the file's end
    unsigned long long at = sizeof(head);
    unsigned long long words[KSH_TAG_WORDS] = {KSH_PART_CRYSTAL, 0ULL};
    while (ok && (words[0] != KSH_PART_END))
    {
        ok = krep_shard_tag_read(path, &at, size, words, error);
        const int end = ok && (words[0] == KSH_PART_END);
        ok = ok && KREP_CHECK((end && (words[1] == 0ULL)) ||
                                  (((words[0] == KSH_PART_CRYSTAL) || (words[0] == KSH_PART_CONSTRUCTION)) &&
                                   (words[1] != 0ULL) && (words[1] <= (size - at))),
                              words, error, ENGINE_ERROR_LOGIC);
        if (ok && !end)
        {
            if (*count < capacity)
            {
                parts[*count].kind = words[0];
                parts[*count].bytes = NULL;
                parts[*count].count = words[1];
                parts[*count].at = at;
            }
            *count += 1ULL;
            at += words[1];
        }
    }
    return ok && KREP_CHECK((*count != 0ULL) && (at == size) && ((parts == NULL) || (*count <= capacity)), &at, error,
                            ENGINE_ERROR_LOGIC);
}

int krep_shard_part_read(const char *path, const KrepShardPart *part, unsigned char *out, EngineError *error)
{
    unsigned long long got = 0ULL;
    return (error != NULL) &&
           KREP_CHECK((path != NULL) && (part != NULL) && (out != NULL), &part, error, ENGINE_ERROR_REQUEST) &&
           KREP_IO((platform_file_read_at(path, part->at, out, part->count, &got) != 0) && (got == part->count), path,
                   error);
}

// The bytes of a shard crystal's head at most: its mask, then each word of the head, each one a length
#define KREP_SHARD_HEAD_BYTES ((KREP_CRYSTAL_HEAD_WORDS + 1u) * KREP_LENGTH_BYTES)

int krep_shard_part_head(const char *path, const KrepShardPart *part,
                         const unsigned long long base[KREP_CRYSTAL_HEAD_WORDS], EngineStream *stream,
                         EngineError *error)
{
    if ((error == NULL) || !KREP_CHECK((path != NULL) && (part != NULL) && (base != NULL) && (stream != NULL), &part,
                                       error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .bytes = sizeof(*stream), .val = 0);
    unsigned char bytes[KREP_SHARD_HEAD_BYTES];
    unsigned long long head[KREP_CRYSTAL_HEAD_WORDS];
    const unsigned long long reach = (part->count < KREP_SHARD_HEAD_BYTES) ? part->count : KREP_SHARD_HEAD_BYTES;
    unsigned long long got = 0ULL;
    const int read = KREP_IO((platform_file_read_at(path, part->at, bytes, reach, &got) != 0) && (got == reach), path,
                             error);
    KrepFileRead crystal = {bytes, got, 0ULL, 0};
    return read && krep_crystal_head_from(path, &crystal, base, stream, head, error);
}
