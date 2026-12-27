// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the obsignatio_*.cu pieces share: its includes, types and the functions one piece calls in another
#ifndef OBSIGNATIO_INTERNAL_H
#define OBSIGNATIO_INTERNAL_H

#include "../../platform/platform.h"
#include "../../platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "obsignatio.h"

// A part with no CUDA toolchain (the Pi, tessera on every target) compiles the seal as C++. There the functions that
// the host and the device share are the functions of the host alone. That part has no kernels and no calls that launch
// them
#if defined(__CUDACC__)
#define OBSIGNATIO_SHARED __host__ __device__
#else
#define OBSIGNATIO_SHARED
#endif

#if defined(__CUDACC__)
#endif

// the status of a call of the platform: 0 for success, and 1 for a refusal
#define OBSIGNATIO_STATUS_CHECK(call_, evacaddr_, error_)                                                              \
    engine_status_check((int)(call_), ENGINE_MODULE_OBSIGNATIO, (unsigned int)__LINE__, (const void *)(evacaddr_),     \
                        (error_))

#define OBSIGNATIO_CHECK(condition_, evacaddr_, error_)                                                                \
    engine_error_check((condition_), ENGINE_ERROR_REQUEST, ENGINE_MODULE_OBSIGNATIO, (unsigned int)__LINE__,           \
                       (const void *)(evacaddr_), (error_))

#define OBSIGNATIO_BLOCK_BYTES 64u

#define OBSIGNATIO_CHUNK_SHIFT 10u

#define OBSIGNATIO_CHUNK_BYTES (1u << OBSIGNATIO_CHUNK_SHIFT)

#define OBSIGNATIO_DEPTH (64u - OBSIGNATIO_CHUNK_SHIFT)

#define OBSIGNATIO_CHAINING_WORDS 8u

#define OBSIGNATIO_BLOCK_WORDS 16u

#define OBSIGNATIO_ROUNDS 7u

#define OBSIGNATIO_CHUNK_START 1u

#define OBSIGNATIO_CHUNK_END 2u

#define OBSIGNATIO_PARENT 4u

#define OBSIGNATIO_ROOT 8u

#define OBSIGNATIO_IV0 0x6A09E667u
#define OBSIGNATIO_IV1 0xBB67AE85u
#define OBSIGNATIO_IV2 0x3C6EF372u
#define OBSIGNATIO_IV3 0xA54FF53Au
#define OBSIGNATIO_IV4 0x510E527Fu
#define OBSIGNATIO_IV5 0x9B05688Cu
#define OBSIGNATIO_IV6 0x1F83D9ABu
#define OBSIGNATIO_IV7 0x5BE0CD19u

typedef struct
{
    unsigned int words[OBSIGNATIO_CHAINING_WORDS];
} ObsignatioKey;

typedef struct
{
    unsigned int chaining[OBSIGNATIO_CHAINING_WORDS];
    unsigned int block[OBSIGNATIO_BLOCK_WORDS];
    unsigned long long counter;
    unsigned int block_bytes;
    unsigned int flags;
} ObsignatioNode;

#define OBSIGNATIO_LENGTH_BYTES 8ULL

typedef struct
{
    const unsigned char *bytes;
    const unsigned int *limbs;
    unsigned long long first_bit;
    unsigned long long bits;
    unsigned long long count;
} ObsignatioSource;

OBSIGNATIO_SHARED static inline unsigned int obsignatio_rotate(unsigned int word, unsigned int count)
{
    return (word >> count) | (word << (32u - count));
}

OBSIGNATIO_SHARED static inline void obsignatio_mix(unsigned int *state, unsigned int first, unsigned int second,
                                                    unsigned int third, unsigned int fourth, unsigned int message_first,
                                                    unsigned int message_second)
{
    state[first] = state[first] + state[second] + message_first;
    state[fourth] = obsignatio_rotate(state[fourth] ^ state[first], 16u);
    state[third] = state[third] + state[fourth];
    state[second] = obsignatio_rotate(state[second] ^ state[third], 12u);
    state[first] = state[first] + state[second] + message_second;
    state[fourth] = obsignatio_rotate(state[fourth] ^ state[first], 8u);
    state[third] = state[third] + state[fourth];
    state[second] = obsignatio_rotate(state[second] ^ state[third], 7u);
}

OBSIGNATIO_SHARED static inline void obsignatio_round(unsigned int *state, const unsigned int *message)
{
    obsignatio_mix(state, 0u, 4u, 8u, 12u, message[0], message[1]);
    obsignatio_mix(state, 1u, 5u, 9u, 13u, message[2], message[3]);
    obsignatio_mix(state, 2u, 6u, 10u, 14u, message[4], message[5]);
    obsignatio_mix(state, 3u, 7u, 11u, 15u, message[6], message[7]);
    obsignatio_mix(state, 0u, 5u, 10u, 15u, message[8], message[9]);
    obsignatio_mix(state, 1u, 6u, 11u, 12u, message[10], message[11]);
    obsignatio_mix(state, 2u, 7u, 8u, 13u, message[12], message[13]);
    obsignatio_mix(state, 3u, 4u, 9u, 14u, message[14], message[15]);
}

OBSIGNATIO_SHARED static inline void obsignatio_permute(unsigned int *message)
{
    const unsigned int permuted[OBSIGNATIO_BLOCK_WORDS] = {
        message[2], message[6],  message[3],  message[10], message[7], message[0],  message[4],  message[13],
        message[1], message[11], message[12], message[5],  message[9], message[14], message[15], message[8]};
    for (unsigned int word = 0u; word < OBSIGNATIO_BLOCK_WORDS; word += 1u)
    {
        message[word] = permuted[word];
    }
}

OBSIGNATIO_SHARED static inline void obsignatio_compress(const unsigned int *chaining, const unsigned int *block,
                                                         unsigned long long counter, unsigned int block_bytes,
                                                         unsigned int flags, unsigned int *out)
{
    unsigned int message[OBSIGNATIO_BLOCK_WORDS];
    for (unsigned int word = 0u; word < OBSIGNATIO_BLOCK_WORDS; word += 1u)
    {
        message[word] = block[word];
    }
    // the counter splits into its low and high 32-bit halves, each preserved whole
    unsigned int state[OBSIGNATIO_BLOCK_WORDS] = {chaining[0],           chaining[1],
                                                  chaining[2],           chaining[3],
                                                  chaining[4],           chaining[5],
                                                  chaining[6],           chaining[7],
                                                  OBSIGNATIO_IV0,        OBSIGNATIO_IV1,
                                                  OBSIGNATIO_IV2,        OBSIGNATIO_IV3,
                                                  (unsigned int)counter, (unsigned int)(counter >> 32u),
                                                  block_bytes,           flags};
    for (unsigned int round = 0u; round < OBSIGNATIO_ROUNDS; round += 1u)
    {
        obsignatio_round(state, message);
        obsignatio_permute(message);
    }
    for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
    {
        out[word] = state[word] ^ state[word + OBSIGNATIO_CHAINING_WORDS];
        out[word + OBSIGNATIO_CHAINING_WORDS] = state[word + OBSIGNATIO_CHAINING_WORDS] ^ chaining[word];
    }
}

OBSIGNATIO_SHARED static inline unsigned int obsignatio_source_byte(const ObsignatioSource *source,
                                                                    unsigned long long at)
{
    if (source->bytes != EMBED_NULL)
    {
        return source->bytes[at];
    }
    if (at < OBSIGNATIO_LENGTH_BYTES)
    {
        // one byte of the bit length, shifted down and masked, fits an unsigned int
        return (unsigned int)((source->bits >> (8ULL * at)) & 0xFFULL);
    }
    const unsigned long long first = (at - OBSIGNATIO_LENGTH_BYTES) * 8ULL;
    const unsigned long long remain = source->bits - first;
    // the take is at max one byte's 8 bits. It fits an unsigned int
    const unsigned int take = (remain < 8ULL) ? (unsigned int)remain : 8u;
    const unsigned long long place = source->first_bit + first;
    // a place taken modulo 32 fits an unsigned int
    const unsigned int shift = (unsigned int)(place % 32ULL);
    unsigned long long pair = source->limbs[place / 32ULL];
    if ((shift + take) > 32u)
    {
        pair |= (unsigned long long)source->limbs[(place / 32ULL) + 1ULL] << 32u;
    }
    // The mask keeps at max 8 bits of the value, which an unsigned int holds
    return (unsigned int)((pair >> shift) & ((1ULL << take) - 1ULL));
}

OBSIGNATIO_SHARED static inline void obsignatio_block_load(const ObsignatioSource *source, unsigned long long start,
                                                           unsigned int count, unsigned int *block)
{
    for (unsigned int word = 0u; word < OBSIGNATIO_BLOCK_WORDS; word += 1u)
    {
        block[word] = 0u;
    }
    for (unsigned int byte = 0u; byte < count; byte += 1u)
    {
        block[byte / 4u] |= obsignatio_source_byte(source, start + byte) << (8u * (byte % 4u));
    }
}

OBSIGNATIO_SHARED static inline void obsignatio_chunk(const unsigned int *key, unsigned int mode,
                                                      const ObsignatioSource *source, unsigned long long offset,
                                                      unsigned int count, unsigned long long chunk,
                                                      ObsignatioNode *node)
{
    for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
    {
        node->chaining[word] = key[word];
    }
    const unsigned int blocks = (count == 0u) ? 1u : ((count + OBSIGNATIO_BLOCK_BYTES - 1u) / OBSIGNATIO_BLOCK_BYTES);
    for (unsigned int block = 0u; block < blocks; block += 1u)
    {
        const unsigned int start = block * OBSIGNATIO_BLOCK_BYTES;
        const unsigned int take = ((count - start) < OBSIGNATIO_BLOCK_BYTES) ? (count - start) : OBSIGNATIO_BLOCK_BYTES;
        obsignatio_block_load(source, offset + start, take, node->block);
        node->counter = chunk;
        node->block_bytes = take;
        node->flags = mode | ((block == 0u) ? OBSIGNATIO_CHUNK_START : 0u) |
                      (((block + 1u) == blocks) ? OBSIGNATIO_CHUNK_END : 0u);
        if ((block + 1u) < blocks)
        {
            unsigned int out[OBSIGNATIO_BLOCK_WORDS];
            obsignatio_compress(node->chaining, node->block, node->counter, node->block_bytes, node->flags, out);
            for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
            {
                node->chaining[word] = out[word];
            }
        }
    }
}

OBSIGNATIO_SHARED static inline void obsignatio_parent(const unsigned int *key, unsigned int mode,
                                                       const unsigned int *left, const unsigned int *right,
                                                       ObsignatioNode *node)
{
    for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
    {
        node->chaining[word] = key[word];
        node->block[word] = left[word];
        node->block[word + OBSIGNATIO_CHAINING_WORDS] = right[word];
    }
    node->counter = 0ULL;
    node->block_bytes = OBSIGNATIO_BLOCK_BYTES;
    node->flags = mode | OBSIGNATIO_PARENT;
}

OBSIGNATIO_SHARED static inline void obsignatio_chaining(const ObsignatioNode *node, unsigned int *chaining)
{
    unsigned int out[OBSIGNATIO_BLOCK_WORDS];
    obsignatio_compress(node->chaining, node->block, node->counter, node->block_bytes, node->flags, out);
    for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
    {
        chaining[word] = out[word];
    }
}

OBSIGNATIO_SHARED static inline void obsignatio_root(const ObsignatioNode *node, unsigned char *out,
                                                     unsigned long long out_bytes)
{
    for (unsigned long long start = 0ULL; start < out_bytes; start += OBSIGNATIO_BLOCK_BYTES)
    {
        unsigned int words[OBSIGNATIO_BLOCK_WORDS];
        obsignatio_compress(node->chaining, node->block, start / OBSIGNATIO_BLOCK_BYTES, node->block_bytes,
                            node->flags | OBSIGNATIO_ROOT, words);
        const unsigned long long remain = out_bytes - start;
        // the take is at max one block's 64 bytes. It fits an unsigned int
        const unsigned int take = (remain < OBSIGNATIO_BLOCK_BYTES) ? (unsigned int)remain : OBSIGNATIO_BLOCK_BYTES;
        for (unsigned int byte = 0u; byte < take; byte += 1u)
        {
            // a word shifted down to its low byte retains only that byte
            out[start + byte] = (unsigned char)(words[byte / 4u] >> (8u * (byte % 4u)));
        }
    }
}

OBSIGNATIO_SHARED static inline void obsignatio_digest(const unsigned int *key, unsigned int mode,
                                                       const ObsignatioSource *source, unsigned char *out,
                                                       unsigned long long out_bytes)
{
    const unsigned long long chunks =
        (source->count == 0ULL) ? 1ULL : ((source->count + OBSIGNATIO_CHUNK_BYTES - 1ULL) >> OBSIGNATIO_CHUNK_SHIFT);
    unsigned int stack[OBSIGNATIO_DEPTH][OBSIGNATIO_CHAINING_WORDS];
    unsigned int depth = 0u;
    // chunks is 1 at least. Thus the first chunk fills the node. The compiler cannot prove it, and the node starts at 0
    ObsignatioNode node = {0};
    for (unsigned long long chunk = 0ULL; chunk < chunks; chunk += 1ULL)
    {
        const unsigned long long start = chunk << OBSIGNATIO_CHUNK_SHIFT;
        const unsigned long long remain = source->count - start;
        // the take is at max one chunk's 1024 bytes. It fits an unsigned int
        const unsigned int take = (remain < OBSIGNATIO_CHUNK_BYTES) ? (unsigned int)remain : OBSIGNATIO_CHUNK_BYTES;
        obsignatio_chunk(key, mode, source, start, take, chunk, &node);
        if ((chunk + 1ULL) == chunks)
        {
            break;
        }
        unsigned int chaining[OBSIGNATIO_CHAINING_WORDS];
        obsignatio_chaining(&node, chaining);
        for (unsigned long long total = chunk + 1ULL; (total & 1ULL) == 0ULL; total >>= 1u)
        {
            depth -= 1u;
            ObsignatioNode parent;
            obsignatio_parent(key, mode, stack[depth], chaining, &parent);
            obsignatio_chaining(&parent, chaining);
        }
        for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
        {
            stack[depth][word] = chaining[word];
        }
        depth += 1u;
    }
    while (depth > 0u)
    {
        depth -= 1u;
        unsigned int chaining[OBSIGNATIO_CHAINING_WORDS];
        obsignatio_chaining(&node, chaining);
        obsignatio_parent(key, mode, stack[depth], chaining, &node);
    }
    obsignatio_root(&node, out, out_bytes);
}

// whether a mode and a key go together: the unkeyed modes take none, the keyed ones one
static inline int obsignatio_mode_valid(unsigned int mode, const unsigned char *key)
{
    const int unkeyed = (mode == OBSIGNATIO_MODE_HASH) || (mode == OBSIGNATIO_MODE_CONTEXT);
    const int keyed = (mode == OBSIGNATIO_MODE_KEYED) || (mode == OBSIGNATIO_MODE_MATERIAL);
    return (unkeyed && (key == EMBED_NULL)) || (keyed && (key != EMBED_NULL));
}

// a key's 32 bytes as eight words, low byte first, or the IV where there is no key
static inline ObsignatioKey obsignatio_key_load(const unsigned char *key)
{
    ObsignatioKey loaded;
    if (key == EMBED_NULL)
    {
        loaded.words[0] = OBSIGNATIO_IV0;
        loaded.words[1] = OBSIGNATIO_IV1;
        loaded.words[2] = OBSIGNATIO_IV2;
        loaded.words[3] = OBSIGNATIO_IV3;
        loaded.words[4] = OBSIGNATIO_IV4;
        loaded.words[5] = OBSIGNATIO_IV5;
        loaded.words[6] = OBSIGNATIO_IV6;
        loaded.words[7] = OBSIGNATIO_IV7;
        return loaded;
    }
    for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
    {
        loaded.words[word] = 0u;
        for (unsigned int byte = 0u; byte < 4u; byte += 1u)
        {
            // an unsigned char widens to unsigned int exactly. The shift into the top byte stays defined
            loaded.words[word] |= (unsigned int)key[(word * 4u) + byte] << (8u * byte);
        }
    }
    return loaded;
}

// the signum of `count` bytes in `mode` with `key`, `out_bytes` of it into `out`, on the host: the one hash every host
// caller makes, from C or C++
static inline void obsignatio_host_digest(const unsigned char *key, unsigned int mode, const unsigned char *bytes,
                                          unsigned long long count, unsigned char *out, unsigned long long out_bytes)
{
    const ObsignatioKey loaded = obsignatio_key_load(key);
    const ObsignatioSource source = {bytes, EMBED_NULL, 0ULL, 0ULL, count};
    obsignatio_digest(loaded.words, mode, &source, out, out_bytes);
}

#define OBSIGNATIO_CONTEXT_PREFIX "obsignatio aeterna 2026-09-23 "

// the context that the key of a level comes from, EMBED_NULL for no level
static inline const char *obsignatio_context_of(ObsignatioLevel level)
{
    switch (level)
    {
    case OBSIGNATIO_LEVEL_ROW:
        return OBSIGNATIO_CONTEXT_PREFIX "row";
    case OBSIGNATIO_LEVEL_PLANE:
        return OBSIGNATIO_CONTEXT_PREFIX "plane";
    case OBSIGNATIO_LEVEL_VOLUME:
        return OBSIGNATIO_CONTEXT_PREFIX "volume";
    case OBSIGNATIO_LEVEL_LANES:
        return OBSIGNATIO_CONTEXT_PREFIX "lanes";
    case OBSIGNATIO_LEVEL_CHUNK:
        return OBSIGNATIO_CONTEXT_PREFIX "chunk";
    case OBSIGNATIO_LEVEL_STREAM:
        return OBSIGNATIO_CONTEXT_PREFIX "stream";
    case OBSIGNATIO_LEVEL_SIDE:
        return OBSIGNATIO_CONTEXT_PREFIX "side";
    case OBSIGNATIO_LEVEL_MEMBERS:
        return OBSIGNATIO_CONTEXT_PREFIX "members";
    case OBSIGNATIO_LEVEL_SAMPLE:
        return OBSIGNATIO_CONTEXT_PREFIX "sample";
    case OBSIGNATIO_LEVEL_SET:
        return OBSIGNATIO_CONTEXT_PREFIX "set";
    case OBSIGNATIO_LEVEL_FILE:
        return OBSIGNATIO_CONTEXT_PREFIX "file";
    case OBSIGNATIO_LEVEL_UNIVERSAL:
        return OBSIGNATIO_CONTEXT_PREFIX "universal";
    default:
        return EMBED_NULL;
    }
}

// a level's key, the signum of its context in the context mode, into `key`, which has room for OBSIGNATIO_KEY_BYTES: 1,
// or 0 for no level
static inline int obsignatio_host_level_key(ObsignatioLevel level, unsigned char *key)
{
    const char *const context = obsignatio_context_of(level);
    if (context == EMBED_NULL)
    {
        return 0;
    }
    // The hash reads the chars of the context as the unsigned bytes that hold them
    obsignatio_host_digest(EMBED_NULL, OBSIGNATIO_MODE_CONTEXT, (const unsigned char *)context,
                           EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = context, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                           key, OBSIGNATIO_KEY_BYTES);
    return 1;
}

// the body of obsignatio_signum: the request checked, then the digest on the host
static inline long obsignatio_host_signum(const ObsignatioSignumRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK(((request->bytes != EMBED_NULL) || (request->count == 0ULL)) &&
                             ((request->out != EMBED_NULL) || (request->out_bytes == 0ULL)) &&
                             obsignatio_mode_valid(request->mode, request->key),
                         request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    obsignatio_host_digest(request->key, request->mode, request->bytes, request->count, request->out,
                           request->out_bytes);
    return 0L;
}

// the body of obsignatio_level_key: a level's key, with a level that has no context an error
static inline long obsignatio_host_key(ObsignatioLevel level, unsigned char *key, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return OBSIGNATIO_ERROR;
    }
    if (OBSIGNATIO_CHECK((obsignatio_context_of(level) != EMBED_NULL) && (key != EMBED_NULL), key, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    return obsignatio_host_level_key(level, key) ? 0L : OBSIGNATIO_ERROR;
}

// The host's half of the seal lives here beside the digest. C and C++ callers thus run one body each, and every
// build of the seal keeps its one set of sources. The externs of obsignatio_hash.cu and obsignatio_seal.cu call these,
// and the crystal's C seal (entry_seal.c) calls them directly

// the signa of the lanes' nodes: the rows, the planes, the volumes and one for the lanes, or 0 for an empty extent
static inline unsigned long long obsignatio_host_lanes_nodes(const unsigned long long *extent)
{
    if ((extent == EMBED_NULL) || (extent[0] == 0ULL) || (extent[1] == 0ULL) || (extent[2] == 0ULL) ||
        (extent[3] == 0ULL))
    {
        return 0ULL;
    }
    const unsigned long long volumes = extent[0];
    const unsigned long long planes = volumes * extent[1];
    const unsigned long long rows = planes * extent[2];
    return rows + planes + volumes + 1ULL;
}

// `messages` messages of `length` bytes, `stride` apart, each sealed on the host with `key` into `signa`
static inline void obsignatio_host_many(const unsigned char *bytes, unsigned long long messages,
                                        unsigned long long length, unsigned long long stride, const unsigned char *key,
                                        unsigned char *signa)
{
    for (unsigned long long message = 0ULL; message < messages; message += 1ULL)
    {
        obsignatio_host_digest(key, OBSIGNATIO_MODE_KEYED, &bytes[message * stride], length,
                               &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
    }
}

static inline long obsignatio_host_lanes(const ObsignatioLanesJobRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK((request->lanes != EMBED_NULL) && (request->nodes != EMBED_NULL) &&
                             (obsignatio_host_lanes_nodes(request->extent) != 0ULL),
                         request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    unsigned char keys[OBSIGNATIO_EXTENT_AXES][OBSIGNATIO_KEY_BYTES];
    const int keyed = obsignatio_host_level_key(OBSIGNATIO_LEVEL_ROW, keys[0]) &&
                      obsignatio_host_level_key(OBSIGNATIO_LEVEL_PLANE, keys[1]) &&
                      obsignatio_host_level_key(OBSIGNATIO_LEVEL_VOLUME, keys[2]) &&
                      obsignatio_host_level_key(OBSIGNATIO_LEVEL_LANES, keys[3]);
    if (OBSIGNATIO_CHECK(keyed, request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    const unsigned long long *const extent = request->extent;
    const unsigned long long volumes = extent[0];
    const unsigned long long planes = volumes * extent[1];
    const unsigned long long rows = planes * extent[2];
    const unsigned long long row_bytes = extent[3] * EMBED_SIZEOF(unsigned short);
    unsigned char *const row_nodes = request->nodes;
    unsigned char *const plane_nodes = &row_nodes[rows * OBSIGNATIO_SIGNUM_BYTES];
    unsigned char *const volume_nodes = &plane_nodes[planes * OBSIGNATIO_SIGNUM_BYTES];
    unsigned char *const lanes_node = &volume_nodes[volumes * OBSIGNATIO_SIGNUM_BYTES];
    // Every host the engine runs on is little-endian, as the device is. The lanes' bytes are thus their little-endian
    // u16 form, which the job seals
    const unsigned char *const lane_bytes = (const unsigned char *)request->lanes;
    obsignatio_host_many(lane_bytes, rows, row_bytes, row_bytes, keys[0], row_nodes);
    obsignatio_host_many(row_nodes, planes, extent[2] * OBSIGNATIO_SIGNUM_BYTES, extent[2] * OBSIGNATIO_SIGNUM_BYTES,
                         keys[1], plane_nodes);
    obsignatio_host_many(plane_nodes, volumes, extent[1] * OBSIGNATIO_SIGNUM_BYTES, extent[1] * OBSIGNATIO_SIGNUM_BYTES,
                         keys[2], volume_nodes);
    obsignatio_host_many(volume_nodes, 1ULL, volumes * OBSIGNATIO_SIGNUM_BYTES, volumes * OBSIGNATIO_SIGNUM_BYTES,
                         keys[3], lanes_node);
    return 0L;
}

static inline long obsignatio_host_bits(const ObsignatioBitsJobRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK(
            ((request->messages == 0ULL) || ((request->offsets != EMBED_NULL) && (request->signa != EMBED_NULL) &&
                                             ((request->limbs != EMBED_NULL) || (request->bits == 0ULL)))) &&
                obsignatio_mode_valid(request->mode, request->key),
            request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    // each offset lies within its message and the stream, as the job checks before it seals
    int broken = 0;
    for (unsigned long long message = 0ULL; message < request->messages; message += 1ULL)
    {
        const unsigned long long end =
            ((message + 1ULL) < request->messages) ? request->offsets[message + 1ULL] : request->bits;
        broken = broken || (request->offsets[message] > end) || (end > request->bits);
    }
    if (OBSIGNATIO_CHECK(broken == 0, request->offsets, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    const ObsignatioKey key = obsignatio_key_load(request->key);
    for (unsigned long long message = 0ULL; message < request->messages; message += 1ULL)
    {
        const unsigned long long end =
            ((message + 1ULL) < request->messages) ? request->offsets[message + 1ULL] : request->bits;
        const unsigned long long length = end - request->offsets[message];
        const ObsignatioSource source = {EMBED_NULL, request->limbs, request->offsets[message], length,
                                         OBSIGNATIO_LENGTH_BYTES + ((length + 7ULL) / 8ULL)};
        obsignatio_digest(key.words, request->mode, &source, &request->signa[message * OBSIGNATIO_SIGNUM_BYTES],
                          OBSIGNATIO_SIGNUM_BYTES);
    }
    return 0L;
}

#if defined(__cplusplus)
extern "C" long obsignatio_signum(const ObsignatioSignumRequest *request);
#endif
#if (defined(__CUDACC__))

// The body of each kernel of obsignatio as a walk of its own: the indexes from `first` on, `jump` apart. The kernel
// walks from the index of its thread in its grid. A job kernel (obsignatio_job.cu) walks from the rank of its thread in
// the whole grid, between the syncs of its stages
__device__ void obsignatio_chunk_span(const unsigned char *bytes, unsigned long long messages,
                                      unsigned long long length, unsigned long long stride, unsigned long long chunks,
                                      ObsignatioKey key, unsigned int mode, unsigned int *chaining,
                                      unsigned char *signa, unsigned long long first, unsigned long long jump);
__device__ void obsignatio_level_span(const unsigned int *from, unsigned long long messages, unsigned long long width,
                                      ObsignatioKey key, unsigned int mode, unsigned int *to, unsigned char *signa,
                                      unsigned long long first, unsigned long long jump);
__device__ void obsignatio_bits_check_span(const unsigned long long *offsets, unsigned long long messages,
                                           unsigned long long bits, unsigned int *broken, unsigned long long first,
                                           unsigned long long jump);
__device__ void obsignatio_bits_span(const unsigned int *limbs, const unsigned long long *offsets,
                                     unsigned long long messages, unsigned long long bits, ObsignatioKey key,
                                     unsigned int mode, unsigned char *signa, unsigned long long first,
                                     unsigned long long jump);

PLATFORM_DEVICE_KERNEL(obsignatio_chunk_kernel, const unsigned char *bytes, unsigned long long messages,
                       unsigned long long length, unsigned long long stride, unsigned long long chunks,
                       ObsignatioKey key, unsigned int mode, unsigned int *chaining, unsigned char *signa);
#endif

#endif
