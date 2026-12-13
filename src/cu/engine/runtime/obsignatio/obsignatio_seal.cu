// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_seal.cu: levels, bits, the seal and the lanes
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "obsignatio_internal.h"
#if defined(__CUDACC__)
#include "../daemon/tessera_job.h"
#endif

#if (defined(__CUDACC__))

// the index of the thread in its grid, where a kernel walk starts
__device__ static unsigned long long obsignatio_thread_first(void)
{
    return ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
}

// the threads of the grid, the jump of a kernel walk
__device__ static unsigned long long obsignatio_thread_jump(void)
{
    return (unsigned long long)gridDim.x * blockDim.x;
}

__device__ void obsignatio_level_span(const unsigned int *from, unsigned long long messages, unsigned long long width,
                                      ObsignatioKey key, unsigned int mode, unsigned int *to, unsigned char *signa,
                                      unsigned long long first, unsigned long long jump)
{
    const unsigned long long half = (width + 1ULL) / 2ULL;
    for (unsigned long long index = first; index < (messages * half); index += jump)
    {
        const unsigned long long message = index / half;
        const unsigned long long pair = index % half;
        const unsigned int *const left = &from[((message * width) + (2ULL * pair)) * OBSIGNATIO_CHAINING_WORDS];
        unsigned int *const out = &to[index * OBSIGNATIO_CHAINING_WORDS];
        if (((2ULL * pair) + 1ULL) < width)
        {
            ObsignatioNode node;
            obsignatio_parent(key.words, mode, left, left + OBSIGNATIO_CHAINING_WORDS, &node);
            if (width == 2ULL)
            {
                obsignatio_root(&node, &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
            }
            else
            {
                obsignatio_chaining(&node, out);
            }
        }
        else
        {
            for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
            {
                out[word] = left[word];
            }
        }
    }
}

PLATFORM_DEVICE_KERNEL(obsignatio_level_kernel, const unsigned int *from, unsigned long long messages,
                       unsigned long long width, ObsignatioKey key, unsigned int mode, unsigned int *to,
                       unsigned char *signa)
#if defined(__CUDACC__)
{
    obsignatio_level_span(from, messages, width, key, mode, to, signa, obsignatio_thread_first(),
                          obsignatio_thread_jump());
}
#endif

// the threads of a block of the seal
#define OBSIGNATIO_SEAL_THREADS 256ULL

static int obsignatio_launch_config(const void *kernel, unsigned long long work, unsigned int *grid,
                                    unsigned int *threads, EngineError *error)
{
    PlatformDeviceFacts facts;
    if (OBSIGNATIO_STATUS_CHECK(!platform_device_facts_read(&facts), kernel, error) == 0)
    {
        return 0;
    }
    // Blocks of OBSIGNATIO_SEAL_THREADS threads, as many as the processors hold at once. Each thread walks the work by
    // the width of the grid. The shape thus changes the speed alone
    const unsigned long long block = OBSIGNATIO_SEAL_THREADS;
    const unsigned long long resident =
        ((unsigned long long)facts.processors * facts.threads_each_processor) / OBSIGNATIO_SEAL_THREADS;
    const unsigned long long wanted = (work + block - 1ULL) / block;
    const unsigned long long blocks = (wanted < resident) ? wanted : resident;
    // a count of blocks at max the threads of the device, which an unsigned int holds
    *grid = (unsigned int)((blocks != 0ULL) ? blocks : 1ULL);
    *threads = (unsigned int)block;
    return 1;
}

extern "C" long obsignatio_many(const ObsignatioManyRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK(
            ((request->messages == 0ULL) || ((request->device_bytes != NULL) && (request->device_signa != NULL))) &&
                obsignatio_mode_valid(request->mode, request->key),
            request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    if (request->messages == 0ULL)
    {
        return 0L;
    }
    const ObsignatioKey key = obsignatio_key_load(request->key);
    const unsigned long long chunks =
        (request->length == 0ULL) ? 1ULL
                                  : ((request->length + OBSIGNATIO_CHUNK_BYTES - 1ULL) >> OBSIGNATIO_CHUNK_SHIFT);
    const unsigned long long halves = (chunks + 1ULL) / 2ULL;
    const unsigned long long wide_bytes = request->messages * chunks * OBSIGNATIO_CHAINING_WORDS * sizeof(unsigned int);
    const unsigned long long narrow_bytes =
        request->messages * halves * OBSIGNATIO_CHAINING_WORDS * sizeof(unsigned int);
    // The chaining values of each level are temporary cells of the pool of the device. The call gives them back last
    // first before it returns. A message of one chunk seals with none
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, (unsigned int)platform_place_g_engine_owner);
    void *wide_cell = NULL;
    void *narrow_cell = NULL;
    unsigned int grid = 0u;
    unsigned int threads = 0u;
    int ok = ((chunks == 1ULL) || OBSIGNATIO_CHECK(tessera_job_cells_room(&cells, wide_bytes, &wide_cell) &&
                                                       tessera_job_cells_room(&cells, narrow_bytes, &narrow_cell),
                                                   &wide_cell, error)) &&
             obsignatio_launch_config((const void *)obsignatio_chunk_kernel, request->messages * chunks, &grid,
                                      &threads, error);
    // Explicit casts read the cells as the chaining words that they hold
    unsigned int *const wide = (unsigned int *)wide_cell;
    unsigned int *const narrow = (unsigned int *)narrow_cell;
    if (ok)
    {
        PLATFORM_DEVICE_LAUNCH(obsignatio_chunk_kernel, grid, threads, 0u, request->device_bytes, request->messages,
                               request->length, request->stride, chunks, key, request->mode, wide,
                               request->device_signa);
        ok = OBSIGNATIO_STATUS_CHECK(!platform_device_waited(), request->device_bytes, error);
    }
    unsigned int *from = wide;
    unsigned int *to = narrow;
    for (unsigned long long width = chunks; ok && (width > 1ULL); width = (width + 1ULL) / 2ULL)
    {
        ok = obsignatio_launch_config((const void *)obsignatio_level_kernel,
                                      request->messages * ((width + 1ULL) / 2ULL), &grid, &threads, error);
        if (ok)
        {
            PLATFORM_DEVICE_LAUNCH(obsignatio_level_kernel, grid, threads, 0u, from, request->messages, width, key,
                                   request->mode, to, request->device_signa);
            ok = OBSIGNATIO_STATUS_CHECK(!platform_device_waited(), from, error);
        }
        unsigned int *const swapped = from;
        from = to;
        to = swapped;
    }
    ok = ok && OBSIGNATIO_STATUS_CHECK(!platform_device_waited(), request->device_signa, error);
    tessera_job_cells_given(&cells);
    return ok ? 0L : OBSIGNATIO_ERROR;
}

__device__ void obsignatio_bits_check_span(const unsigned long long *offsets, unsigned long long messages,
                                           unsigned long long bits, unsigned int *broken, unsigned long long first,
                                           unsigned long long jump)
{
    for (unsigned long long message = first; message < messages; message += jump)
    {
        const unsigned long long end = ((message + 1ULL) < messages) ? offsets[message + 1ULL] : bits;
        if ((offsets[message] > end) || (end > bits))
        {
            atomicOr(broken, 1u);
        }
    }
}

PLATFORM_DEVICE_KERNEL(obsignatio_bits_check_kernel, const unsigned long long *offsets, unsigned long long messages,
                       unsigned long long bits, unsigned int *broken)
#if defined(__CUDACC__)
{
    obsignatio_bits_check_span(offsets, messages, bits, broken, obsignatio_thread_first(), obsignatio_thread_jump());
}
#endif

__device__ void obsignatio_bits_span(const unsigned int *limbs, const unsigned long long *offsets,
                                     unsigned long long messages, unsigned long long bits, ObsignatioKey key,
                                     unsigned int mode, unsigned char *signa, unsigned long long first,
                                     unsigned long long jump)
{
    for (unsigned long long message = first; message < messages; message += jump)
    {
        const unsigned long long end = ((message + 1ULL) < messages) ? offsets[message + 1ULL] : bits;
        const unsigned long long length = end - offsets[message];
        const ObsignatioSource source = {NULL, limbs, offsets[message], length,
                                         OBSIGNATIO_LENGTH_BYTES + ((length + 7ULL) / 8ULL)};
        obsignatio_digest(key.words, mode, &source, &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
    }
}

PLATFORM_DEVICE_KERNEL(obsignatio_bits_kernel, const unsigned int *limbs, const unsigned long long *offsets,
                       unsigned long long messages, unsigned long long bits, ObsignatioKey key, unsigned int mode,
                       unsigned char *signa)
#if defined(__CUDACC__)
{
    obsignatio_bits_span(limbs, offsets, messages, bits, key, mode, signa, obsignatio_thread_first(),
                         obsignatio_thread_jump());
}
#endif

extern "C" long obsignatio_bits(const ObsignatioBitsRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK(
            ((request->messages == 0ULL) || ((request->device_offsets != NULL) && (request->device_signa != NULL) &&
                                             ((request->device_limbs != NULL) || (request->bits == 0ULL)))) &&
                obsignatio_mode_valid(request->mode, request->key),
            request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    if (request->messages == 0ULL)
    {
        return 0L;
    }
    const ObsignatioKey key = obsignatio_key_load(request->key);
    // the mark of a broken offset, a temporary cell of the pool of the device, 0 at the take
    void *cell = NULL;
    unsigned int broken = 0u;
    unsigned int grid = 0u;
    unsigned int threads = 0u;
    int ok =
        OBSIGNATIO_CHECK(
            tessera_job_cell_taken(sizeof(unsigned int), (unsigned int)platform_place_g_engine_owner, &cell), &cell,
            error) &&
        obsignatio_launch_config((const void *)obsignatio_bits_check_kernel, request->messages, &grid, &threads, error);
    // Explicit cast reads the cell as the mark that it holds
    unsigned int *const device_broken = (unsigned int *)cell;
    if (ok)
    {
        PLATFORM_DEVICE_LAUNCH(obsignatio_bits_check_kernel, grid, threads, 0u, request->device_offsets,
                               request->messages, request->bits, device_broken);
        ok = OBSIGNATIO_STATUS_CHECK(!platform_device_waited(), request->device_offsets, error) &&
             OBSIGNATIO_CHECK(tessera_job_crossed_out(&broken, device_broken, sizeof(unsigned int)), device_broken,
                              error) &&
             OBSIGNATIO_CHECK(broken == 0u, request->device_offsets, error) &&
             obsignatio_launch_config((const void *)obsignatio_bits_kernel, request->messages, &grid, &threads, error);
    }
    if (ok)
    {
        PLATFORM_DEVICE_LAUNCH(obsignatio_bits_kernel, grid, threads, 0u, request->device_limbs,
                               request->device_offsets, request->messages, request->bits, key, request->mode,
                               request->device_signa);
        ok = OBSIGNATIO_STATUS_CHECK(!platform_device_waited(), request->device_limbs, error) &&
             OBSIGNATIO_STATUS_CHECK(!platform_device_waited(), request->device_signa, error);
    }
    tessera_job_given(cell, (unsigned int)platform_place_g_engine_owner);
    return ok ? 0L : OBSIGNATIO_ERROR;
}
#endif
#if !(defined(__CUDACC__))
// a part with no CUDA toolchain has no device memory to seal: a request for it errors, a resource the part lacks
extern "C" long obsignatio_many(const ObsignatioManyRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    engine_error_check(0, ENGINE_ERROR_RESOURCE, ENGINE_MODULE_OBSIGNATIO, (unsigned int)__LINE__,
                       (const void *)request, request->error);
    return OBSIGNATIO_ERROR;
}

extern "C" long obsignatio_bits(const ObsignatioBitsRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    engine_error_check(0, ENGINE_ERROR_RESOURCE, ENGINE_MODULE_OBSIGNATIO, (unsigned int)__LINE__,
                       (const void *)request, request->error);
    return OBSIGNATIO_ERROR;
}
#endif

extern "C" const char *obsignatio_level_context(ObsignatioLevel level)
{
    return obsignatio_context_of(level);
}

extern "C" long obsignatio_level_key(ObsignatioLevel level, unsigned char *key, EngineError *error)
{
    if (error == NULL)
    {
        return OBSIGNATIO_ERROR;
    }
    const char *const context = obsignatio_level_context(level);
    if (OBSIGNATIO_CHECK((context != NULL) && (key != NULL), key, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    // The hash reads the chars of the context as the unsigned bytes that hold them
    const ObsignatioSignumRequest request = {
        (const unsigned char *)context,
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = context, .cap = PLATFORM_TEXT_TO_TERMINATOR),
        NULL,
        OBSIGNATIO_MODE_CONTEXT,
        key,
        OBSIGNATIO_KEY_BYTES,
        error};
    return obsignatio_signum(&request);
}

extern "C" long obsignatio_seal(const ObsignatioSealRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    unsigned char key[OBSIGNATIO_KEY_BYTES];
    if ((OBSIGNATIO_CHECK(request->signum != NULL, request, request->error) == 0) ||
        (obsignatio_level_key(OBSIGNATIO_LEVEL_FILE, key, request->error) != 0L))
    {
        return OBSIGNATIO_ERROR;
    }
    const ObsignatioSignumRequest signum = {request->bytes,        request->count,  key,
                                            OBSIGNATIO_MODE_KEYED, request->signum, OBSIGNATIO_SIGNUM_BYTES,
                                            request->error};
    return obsignatio_signum(&signum);
}

extern "C" long obsignatio_seal_verify(const ObsignatioSealRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    unsigned char rebuilt[OBSIGNATIO_SIGNUM_BYTES];
    const ObsignatioSealRequest again = {request->bytes, request->count, rebuilt, request->error};
    if ((OBSIGNATIO_CHECK(request->signum != NULL, request, request->error) == 0) || (obsignatio_seal(&again) != 0L))
    {
        return OBSIGNATIO_ERROR;
    }
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = rebuilt, .other = request->signum,
                       .bytes = OBSIGNATIO_SIGNUM_BYTES) == 0)
               ? 1L
               : 0L;
}

extern "C" unsigned long long obsignatio_lanes_nodes(const unsigned long long *extent)
{
    if ((extent == NULL) || (extent[0] == 0ULL) || (extent[1] == 0ULL) || (extent[2] == 0ULL) || (extent[3] == 0ULL))
    {
        return 0ULL;
    }
    const unsigned long long volumes = extent[0];
    const unsigned long long planes = volumes * extent[1];
    const unsigned long long rows = planes * extent[2];
    return rows + planes + volumes + 1ULL;
}

extern "C" long obsignatio_lanes(const ObsignatioLanesRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK((request->device_lanes != NULL) && (request->device_nodes != NULL) &&
                             (obsignatio_lanes_nodes(request->extent) != 0ULL),
                         request, error) == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    unsigned char row_key[OBSIGNATIO_KEY_BYTES];
    unsigned char plane_key[OBSIGNATIO_KEY_BYTES];
    unsigned char volume_key[OBSIGNATIO_KEY_BYTES];
    unsigned char lanes_key[OBSIGNATIO_KEY_BYTES];
    const int keyed = (obsignatio_level_key(OBSIGNATIO_LEVEL_ROW, row_key, error) == 0L) &&
                      (obsignatio_level_key(OBSIGNATIO_LEVEL_PLANE, plane_key, error) == 0L) &&
                      (obsignatio_level_key(OBSIGNATIO_LEVEL_VOLUME, volume_key, error) == 0L) &&
                      (obsignatio_level_key(OBSIGNATIO_LEVEL_LANES, lanes_key, error) == 0L);
    if (keyed == 0)
    {
        return OBSIGNATIO_ERROR;
    }
    const unsigned long long *const extent = request->extent;
    const unsigned long long volumes = extent[0];
    const unsigned long long planes = volumes * extent[1];
    const unsigned long long rows = planes * extent[2];
    const unsigned long long row_bytes = extent[3] * sizeof(unsigned short);
    unsigned char *const row_nodes = request->device_nodes;
    unsigned char *const plane_nodes = &row_nodes[rows * OBSIGNATIO_SIGNUM_BYTES];
    unsigned char *const volume_nodes = &plane_nodes[planes * OBSIGNATIO_SIGNUM_BYTES];
    unsigned char *const lanes_node = &volume_nodes[volumes * OBSIGNATIO_SIGNUM_BYTES];
    // the device is little-endian. The lanes' bytes are their little-endian u16 form
    const unsigned char *const lane_bytes = (const unsigned char *)request->device_lanes;
    const ObsignatioManyRequest levels[OBSIGNATIO_EXTENT_AXES] = {
        {lane_bytes, rows, row_bytes, row_bytes, row_key, OBSIGNATIO_MODE_KEYED, row_nodes, error},
        {row_nodes, planes, extent[2] * OBSIGNATIO_SIGNUM_BYTES, extent[2] * OBSIGNATIO_SIGNUM_BYTES, plane_key,
         OBSIGNATIO_MODE_KEYED, plane_nodes, error},
        {plane_nodes, volumes, extent[1] * OBSIGNATIO_SIGNUM_BYTES, extent[1] * OBSIGNATIO_SIGNUM_BYTES, volume_key,
         OBSIGNATIO_MODE_KEYED, volume_nodes, error},
        {volume_nodes, 1ULL, volumes * OBSIGNATIO_SIGNUM_BYTES, volumes * OBSIGNATIO_SIGNUM_BYTES, lanes_key,
         OBSIGNATIO_MODE_KEYED, lanes_node, error}};
    for (unsigned int level = 0u; level < OBSIGNATIO_EXTENT_AXES; level += 1u)
    {
        if (obsignatio_many(&levels[level]) != 0L)
        {
            return OBSIGNATIO_ERROR;
        }
    }
    return 0L;
}

// `messages` messages of `length` bytes, `stride` apart, each sealed on the host with `key` into `signa`
static void obsignatio_host_many(const unsigned char *bytes, unsigned long long messages, unsigned long long length,
                                 unsigned long long stride, const unsigned char *key, unsigned char *signa)
{
    for (unsigned long long message = 0ULL; message < messages; message += 1ULL)
    {
        obsignatio_host_digest(key, OBSIGNATIO_MODE_KEYED, &bytes[message * stride], length,
                               &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
    }
}

extern "C" long obsignatio_lanes_host(const ObsignatioLanesJobRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK((request->lanes != NULL) && (request->nodes != NULL) &&
                             (obsignatio_lanes_nodes(request->extent) != 0ULL),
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
    const unsigned long long row_bytes = extent[3] * sizeof(unsigned short);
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
    obsignatio_host_many(plane_nodes, volumes, extent[1] * OBSIGNATIO_SIGNUM_BYTES,
                         extent[1] * OBSIGNATIO_SIGNUM_BYTES, keys[2], volume_nodes);
    obsignatio_host_many(volume_nodes, 1ULL, volumes * OBSIGNATIO_SIGNUM_BYTES, volumes * OBSIGNATIO_SIGNUM_BYTES,
                         keys[3], lanes_node);
    return 0L;
}

extern "C" long obsignatio_bits_host(const ObsignatioBitsJobRequest *request)
{
    if ((request == NULL) || (request->error == NULL))
    {
        return OBSIGNATIO_ERROR;
    }
    EngineError *const error = request->error;
    if (OBSIGNATIO_CHECK(((request->messages == 0ULL) || ((request->offsets != NULL) && (request->signa != NULL) &&
                                                          ((request->limbs != NULL) || (request->bits == 0ULL)))) &&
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
        const ObsignatioSource source = {NULL, request->limbs, request->offsets[message], length,
                                         OBSIGNATIO_LENGTH_BYTES + ((length + 7ULL) / 8ULL)};
        obsignatio_digest(key.words, request->mode, &source, &request->signa[message * OBSIGNATIO_SIGNUM_BYTES],
                          OBSIGNATIO_SIGNUM_BYTES);
    }
    return 0L;
}
