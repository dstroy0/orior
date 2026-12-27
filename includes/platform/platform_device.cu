// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device.cu: the hooks of embedded_types and MMgr in the device pass of nvcc, and the device copy of the owner
// table. It also holds the crossings of the host and the device. A device has no weak default, and the device link of a
// program that links MMgr's device objects names each of them. The host pass of this unit defines no hook. The platform
// files of each system and platform_pool.c define the host copy of each hook and of the table. Thus no hook has two
// definitions in the host link. theory/crossing models the crossings.
//
// The device pass defines each hook as the contract of its declaration says. The wait spins on the word for its time,
// as a device has no address wait. The wake has nothing to do, as a spin sees the word move. The clock is the global
// timer of the device, in nanoseconds. The place of a thread is its index in the grid
#include "platform_device.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_turnstile.h"
#include "locus_carcerum/locus_carcerum.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

#include "platform.h"
#include "platform_places.h"

// The device copy of the owner table and its count, the device half of MMGR_OWNERS. Its places and its records come
// from the list that platform_pool.c positions the host copy from. Both passes see the two objects, as the host pass
// registers each device object of the unit. Neither pass defines the host copy, which platform_pool.c defines
enum
{
    PLATFORM_OWNERS(MMGR_OWNER_PLACE) platform_device_owners_positioned
};
EMBED_STATIC_ASSERT((embed_word)platform_device_owners_positioned <= (embed_word)MMGR_CARCER_OWNERS,
                    "more owners are declared than MMGR_CARCER_OWNERS allows");
#if defined(__CUDACC__)
__device__ CellOwner mmgr_owner_table_device[] = {PLATFORM_OWNERS(MMGR_OWNER_RECORD)};
__device__ const embed_word mmgr_owner_table_count_device = (embed_word)platform_device_owners_positioned;
#endif

// The cells of the movable option of the pool of the device, and the rows of its touches. Then the lanes that its
// turnstiles may have open while it reads quiet. Nothing moves a cell on its own on the device, as it has no thread for
// a mover
#define PLATFORM_DEVICE_MOVABLE 4096u
#define PLATFORM_DEVICE_WIDTH 32u
#define PLATFORM_DEVICE_TOUCH_ROWS 64u

// The memory of the pool of the device and its bytes. Before the first kernel that opens the pool,
// platform_device_storage_taken takes them from the system, and the storage kernel writes them here. The regions of the
// temporary tier come off its top beside the bytes that the program declares, as they do on the host
#if defined(__CUDACC__)
static __device__ embed_u8 *s_device_storage;
static __device__ unsigned long long s_device_storage_bytes;
#endif

// The record of the note of the device (theory/crossing, Crossing/Note.lean), in the host memory that the device sees.
// A thread of the device claims it with atomicOr of 1 on `claim`. The thread whose claim answers 0 writes `text`,
// then stores 1 into `ready`. Each other thread adds 1 to `dropped`. The host writes the note out at its next wait,
// and then stores 0 into each word
#define PLATFORM_DEVICE_NOTE_TEXT 192u
typedef struct
{
    embed_atomic_word claim;
    embed_atomic_word ready;
    embed_atomic_word dropped;
    char text[PLATFORM_DEVICE_NOTE_TEXT];
} PlatformDeviceNote;

// the address on the device of the record of the note, which the storage kernel writes
#if defined(__CUDACC__)
static __device__ PlatformDeviceNote *s_device_note;
#endif

// The arrival word of the crossings. Each block of a crossing adds 1 to it after its spans (theory/crossing,
// Crossing/Arrival.lean). The word only rises. Each crossing thus counts its blocks from the arrivals before it
#if defined(__CUDACC__)
static __device__ embed_atomic_word s_device_arrived;
#endif

// The arrival of a crossing: the arrivals before it, its blocks, its epoch, and the device address of the done word
typedef struct
{
    unsigned long long base;
    unsigned long long blocks;
    unsigned long long epoch;
    embed_atomic_word *done;
} PlatformDeviceArrival;

// The arrival of the block that calls. Every thread orders its writes out to the host with the system fence (H2 of
// Crossing/Protocol.lean), and the block waits for all of them. The first thread then adds 1 to the arrival word. The
// add that answers base + blocks - 1 is the last add (last_is_final), and it alone stores the epoch into the done word
#if defined(__CUDACC__)
static __device__ void platform_device_arrived(const PlatformDeviceArrival *arrival)
{
    __threadfence_system();
    __syncthreads();
    if (threadIdx.x == 0u)
    {
        const embed_word before =
            EMBED_CALL(embed_atomic_word_fetch_add, EmbedAtomicWordFetchAddCfg, &s_device_arrived, (embed_word)1u);
        if (before == (embed_word)(arrival->base + arrival->blocks - 1u))
        {
            __threadfence_system();
            EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, arrival->done, (embed_word)arrival->epoch);
        }
    }
}
#endif

// One thread: the memory of the pool written where the device reads it, and the arrival
PLATFORM_DEVICE_KERNEL(platform_device_storage_kernel, embed_u8 *storage, unsigned long long bytes,
                       PlatformDeviceNote *note, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    s_device_storage = storage;
    s_device_storage_bytes = bytes;
    s_device_note = note;
    platform_device_arrived(&arrival);
}
#endif

// The answer of a take in the head of the staging region: the cell, and the free bytes of the persistent tier
// after the take
typedef struct
{
    void *cell;
    unsigned long long available;
} PlatformDeviceAnswer;

// One thread: the pool placed, a cell of `bytes` taken by the take of MMgr, the answer written to `answer` in the
// staging region, and the arrival
PLATFORM_DEVICE_KERNEL(platform_device_taken_kernel, unsigned long long bytes, unsigned int place, int ephemeral,
                       PlatformDeviceAnswer *answer, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    const int opened = platform_device_open();
    answer->cell = (opened != 0) ? platform_device_cell_taken(bytes, place, ephemeral) : EMBED_NULL;
    answer->available = (opened != 0) ? platform_device_available() : 0ULL;
    platform_device_arrived(&arrival);
}
#endif

// The processors that a probe of the facts reached, one bit for each id of a processor
#define PLATFORM_DEVICE_PROCESSOR_WORDS 4u
#if defined(__CUDACC__)
static __device__ embed_atomic_word s_device_processors[PLATFORM_DEVICE_PROCESSOR_WORDS];
#endif

// What the probe measures: the processors that it reaches, and the architecture of the device pass that runs it
typedef struct
{
    unsigned int processors;
    unsigned int arch;
} PlatformDeviceProbe;

// The probe of the facts of the device, which runs once. The first thread of each block sets the bit of its processor
// with the fetch-or of embedded_types. The last block to arrive counts the bits, and writes them with the architecture
// into `probe` in the staging region. It then stores the epoch, as the arrival of Crossing/Protocol.lean does
PLATFORM_DEVICE_KERNEL(platform_device_probe_kernel, PlatformDeviceProbe *probe, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    if (threadIdx.x == 0u)
    {
        unsigned int processor = 0u;
        asm volatile("mov.u32 %0, %%smid;" : "=r"(processor));
        const unsigned int word = (processor / 64u) % PLATFORM_DEVICE_PROCESSOR_WORDS;
        (void)EMBED_CALL(embed_atomic_word_fetch_or, EmbedAtomicWordFetchOrCfg, &s_device_processors[word],
                         (embed_word)1u << (processor % 64u));
    }
    __threadfence();
    __syncthreads();
    if (threadIdx.x != 0u)
    {
        return;
    }
    const embed_word before =
        EMBED_CALL(embed_atomic_word_fetch_add, EmbedAtomicWordFetchAddCfg, &s_device_arrived, (embed_word)1u);
    if (before != (embed_word)(arrival.base + arrival.blocks - 1u))
    {
        return;
    }
    unsigned int processors = 0u;
    for (unsigned int word = 0u; word < PLATFORM_DEVICE_PROCESSOR_WORDS; word += 1u)
    {
        processors += (unsigned int)__popcll(
            (unsigned long long)EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, &s_device_processors[word]));
    }
    probe->processors = processors;
#if defined(__CUDA_ARCH__)
    probe->arch = (unsigned int)__CUDA_ARCH__;
#endif
    __threadfence_system();
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, arrival.done, (embed_word)arrival.epoch);
}
#endif

// One thread: the pool placed, its free bytes written to `answer` in the staging region, and the arrival
PLATFORM_DEVICE_KERNEL(platform_device_available_kernel, PlatformDeviceAnswer *answer, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    const int opened = platform_device_open();
    answer->cell = EMBED_NULL;
    answer->available = (opened != 0) ? platform_device_available() : 0ULL;
    platform_device_arrived(&arrival);
}
#endif

// The words of the barrier of the grid of a job (Crossing/Barrier.lean)
#if defined(__CUDACC__)
static __device__ embed_atomic_word s_grid_arrived;
static __device__ embed_atomic_word s_grid_generation;
#endif

// One thread: both words of the barrier at 0, on the stream before the launch of a job, which H3 runs after it
PLATFORM_DEVICE_KERNEL(platform_device_grid_kernel)
#if defined(__CUDACC__)
{
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &s_grid_arrived, (embed_word)0u);
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &s_grid_generation, (embed_word)0u);
}
#endif

// The threads of a block of the prefix sum, and the tiles of a prefix sum at max (theory/crossing, Crossing/Scan.lean)
#define PLATFORM_DEVICE_SCAN_THREADS 256u
#define PLATFORM_DEVICE_SCAN_TILES PLATFORM_DEVICE_SCAN_TILES_MOST

// The first phase of the prefix sum. Block b sums the words of tile b, from b * tile on, into sums[b] (`tileSum`)
#if defined(__CUDACC__)
template <typename Word>
static __device__ void platform_device_tiles_summed(const Word *in, Word *sums, unsigned long long count,
                                                    unsigned long long tile)
{
    __shared__ Word partial[PLATFORM_DEVICE_SCAN_THREADS];
    const unsigned long long first = (unsigned long long)blockIdx.x * tile;
    const unsigned long long end = ((first + tile) < count) ? (first + tile) : count;
    Word sum = 0u;
    for (unsigned long long at = first + threadIdx.x; at < end; at += blockDim.x)
    {
        sum += in[at];
    }
    partial[threadIdx.x] = sum;
    __syncthreads();
    if (threadIdx.x == 0u)
    {
        Word total = 0u;
        for (unsigned int thread = 0u; thread < blockDim.x; thread += 1u)
        {
            total += partial[thread];
        }
        sums[blockIdx.x] = total;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_tiles_summed_u32_kernel, const unsigned int *in, unsigned int *sums,
                       unsigned long long count, unsigned long long tile)
#if defined(__CUDACC__)
{
    platform_device_tiles_summed<unsigned int>(in, sums, count, tile);
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_tiles_summed_u64_kernel, const unsigned long long *in, unsigned long long *sums,
                       unsigned long long count, unsigned long long tile)
#if defined(__CUDACC__)
{
    platform_device_tiles_summed<unsigned long long>(in, sums, count, tile);
}
#endif

// The second phase of the prefix sum. One thread writes the exclusive prefix of the `tiles` tile sums in place
#if defined(__CUDACC__)
template <typename Word> static __device__ void platform_device_sums_scanned(Word *sums, unsigned long long tiles)
{
    Word running = 0u;
    for (unsigned long long at = 0ULL; at < tiles; at += 1u)
    {
        const Word sum = sums[at];
        sums[at] = running;
        running += sum;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_sums_scanned_u32_kernel, unsigned int *sums, unsigned long long tiles)
#if defined(__CUDACC__)
{
    platform_device_sums_scanned<unsigned int>(sums, tiles);
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_sums_scanned_u64_kernel, unsigned long long *sums, unsigned long long tiles)
#if defined(__CUDACC__)
{
    platform_device_sums_scanned<unsigned long long>(sums, tiles);
}
#endif

// The third phase of the prefix sum (`written`). Each thread of block b takes one run of the words of tile b, in order,
// and sums it. The first thread writes the exclusive prefix of the sums of the runs. Each thread then writes the prefix
// of each word of its run. That is the prefix of the tile, plus that of its run, plus the words of the run before
// the word. An inclusive prefix takes the word too.
//
// Each thread reads a word before it writes it. `out` may thus be `in`
#if defined(__CUDACC__)
template <typename Word>
static __device__ void platform_device_tiles_written(const Word *in, Word *out, unsigned long long count,
                                                     unsigned long long tile, const Word *sums, int inclusive)
{
    __shared__ Word partial[PLATFORM_DEVICE_SCAN_THREADS];
    const unsigned long long first = (unsigned long long)blockIdx.x * tile;
    const unsigned long long tile_end = ((first + tile) < count) ? (first + tile) : count;
    const unsigned long long run = (tile + blockDim.x - 1u) / blockDim.x;
    const unsigned long long begin = first + ((unsigned long long)threadIdx.x * run);
    const unsigned long long end = ((begin + run) < tile_end) ? (begin + run) : tile_end;
    Word sum = 0u;
    for (unsigned long long at = begin; at < end; at += 1u)
    {
        sum += in[at];
    }
    partial[threadIdx.x] = sum;
    __syncthreads();
    if (threadIdx.x == 0u)
    {
        Word running = 0u;
        for (unsigned int thread = 0u; thread < blockDim.x; thread += 1u)
        {
            const Word value = partial[thread];
            partial[thread] = running;
            running += value;
        }
    }
    __syncthreads();
    Word running = sums[blockIdx.x] + partial[threadIdx.x];
    for (unsigned long long at = begin; at < end; at += 1u)
    {
        const Word value = in[at];
        running += (inclusive != 0) ? value : (Word)0u;
        out[at] = running;
        running += (inclusive != 0) ? (Word)0u : value;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_tiles_written_u32_kernel, const unsigned int *in, unsigned int *out,
                       unsigned long long count, unsigned long long tile, const unsigned int *sums, int inclusive)
#if defined(__CUDACC__)
{
    platform_device_tiles_written<unsigned int>(in, out, count, tile, sums, inclusive);
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_tiles_written_u64_kernel, const unsigned long long *in, unsigned long long *out,
                       unsigned long long count, unsigned long long tile, const unsigned long long *sums, int inclusive)
#if defined(__CUDACC__)
{
    platform_device_tiles_written<unsigned long long>(in, out, count, tile, sums, inclusive);
}
#endif

// The flags of a selection (Crossing/Select.lean, `flag`): 1 for each byte that is not 0, else 0
PLATFORM_DEVICE_KERNEL(platform_device_flags_kernel, const unsigned char *in, unsigned int *flags,
                       unsigned long long count)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long at = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; at < count; at += jump)
    {
        flags[at] = (in[at] != 0u) ? 1u : 0u;
    }
}
#endif

// The scatter of a selection. Each thread writes each byte that is not 0 at its place, the exclusive prefix of the
// flags (`place`). No two kept bytes share a place, and the places keep the order of the input (`place_order`)
PLATFORM_DEVICE_KERNEL(platform_device_selected_kernel, const unsigned char *in, const unsigned int *places,
                       unsigned char *out, unsigned long long count)
#if defined(__CUDACC__)
{
    const unsigned long long jump = (unsigned long long)gridDim.x * blockDim.x;
    for (unsigned long long at = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; at < count; at += jump)
    {
        if (in[at] != 0u)
        {
            out[places[at]] = in[at];
        }
    }
}
#endif

// The counts of a pass. Thread t counts each digit of its run of `run` keys into counts[digit * runs + t], in the order
// of the digit and then the run
#if defined(__CUDACC__)
template <typename Key>
static __device__ void platform_device_digits_counted(const Key *keys, unsigned long long count, unsigned long long run,
                                                      unsigned int shift, unsigned int *counts)
{
    const unsigned int thread = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (thread >= PLATFORM_DEVICE_SORT_RUNS)
    {
        return;
    }
    for (unsigned int digit = 0u; digit < PLATFORM_DEVICE_SORT_DIGITS; digit += 1u)
    {
        counts[(digit * PLATFORM_DEVICE_SORT_RUNS) + thread] = 0u;
    }
    const unsigned long long begin = (unsigned long long)thread * run;
    const unsigned long long end = ((begin + run) < count) ? (begin + run) : count;
    for (unsigned long long at = begin; at < end; at += 1u)
    {
        // Explicit cast keeps the digit of the key, below PLATFORM_DEVICE_SORT_DIGITS
        const unsigned int digit = (unsigned int)((keys[at] >> shift) & (Key)(PLATFORM_DEVICE_SORT_DIGITS - 1u));
        counts[(digit * PLATFORM_DEVICE_SORT_RUNS) + thread] += 1u;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_digits_counted_u32_kernel, const unsigned int *keys, unsigned long long count,
                       unsigned long long run, unsigned int shift, unsigned int *counts)
#if defined(__CUDACC__)
{
    platform_device_digits_counted<unsigned int>(keys, count, run, shift, counts);
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_digits_counted_u64_kernel, const unsigned long long *keys,
                       unsigned long long count, unsigned long long run, unsigned int shift, unsigned int *counts)
#if defined(__CUDACC__)
{
    platform_device_digits_counted<unsigned long long>(keys, count, run, shift, counts);
}
#endif

// The scatter of a pass (`placeAt`). Thread t places the keys of its run in order. Each key goes at the first free
// place of its digit for its run, which the prefix sum of the counts gives. A value goes with its key where `values`
// is not EMBED_NULL
#if defined(__CUDACC__)
template <typename Key>
static __device__ void platform_device_digits_placed(const Key *keys, const unsigned int *values, Key *keys_out,
                                                     unsigned int *values_out, unsigned long long count,
                                                     unsigned long long run, unsigned int shift, unsigned int *places)
{
    const unsigned int thread = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (thread >= PLATFORM_DEVICE_SORT_RUNS)
    {
        return;
    }
    const unsigned long long begin = (unsigned long long)thread * run;
    const unsigned long long end = ((begin + run) < count) ? (begin + run) : count;
    for (unsigned long long at = begin; at < end; at += 1u)
    {
        // Explicit cast keeps the digit of the key, below PLATFORM_DEVICE_SORT_DIGITS
        const unsigned int digit = (unsigned int)((keys[at] >> shift) & (Key)(PLATFORM_DEVICE_SORT_DIGITS - 1u));
        unsigned int *const slot = &places[(digit * PLATFORM_DEVICE_SORT_RUNS) + thread];
        const unsigned int place = *slot;
        *slot = place + 1u;
        keys_out[place] = keys[at];
        if (values != EMBED_NULL)
        {
            values_out[place] = values[at];
        }
    }
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_digits_placed_u32_kernel, const unsigned int *keys, const unsigned int *values,
                       unsigned int *keys_out, unsigned int *values_out, unsigned long long count,
                       unsigned long long run, unsigned int shift, unsigned int *places)
#if defined(__CUDACC__)
{
    platform_device_digits_placed<unsigned int>(keys, values, keys_out, values_out, count, run, shift, places);
}
#endif

PLATFORM_DEVICE_KERNEL(platform_device_digits_placed_u64_kernel, const unsigned long long *keys,
                       const unsigned int *values, unsigned long long *keys_out, unsigned int *values_out,
                       unsigned long long count, unsigned long long run, unsigned int shift, unsigned int *places)
#if defined(__CUDACC__)
{
    platform_device_digits_placed<unsigned long long>(keys, values, keys_out, values_out, count, run, shift, places);
}
#endif

// The threads of a block of the maximum, and its tiles at most (Crossing/Reduce.lean)
#define PLATFORM_DEVICE_MOST_THREADS 256u
#define PLATFORM_DEVICE_MOST_TILES 1024ULL

// The maximum of each tile of `tile` signed words into most[b] (`tileMost`). Each word goes into the order of the
// unsigned words, its sign bit flipped. In that order 0 is the value that no word lies below
PLATFORM_DEVICE_KERNEL(platform_device_tiles_most_kernel, const int *in, unsigned int *most, unsigned long long count,
                       unsigned long long tile)
#if defined(__CUDACC__)
{
    __shared__ unsigned int partial[PLATFORM_DEVICE_MOST_THREADS];
    const unsigned long long first = (unsigned long long)blockIdx.x * tile;
    const unsigned long long end = ((first + tile) < count) ? (first + tile) : count;
    unsigned int largest = 0u;
    for (unsigned long long at = first + threadIdx.x; at < end; at += blockDim.x)
    {
        // Explicit cast reads the bits of the signed word as unsigned, which the flip of the sign bit puts in order
        const unsigned int word = ((unsigned int)in[at]) ^ 0x80000000u;
        largest = (word > largest) ? word : largest;
    }
    partial[threadIdx.x] = largest;
    __syncthreads();
    if (threadIdx.x == 0u)
    {
        unsigned int total = 0u;
        for (unsigned int thread = 0u; thread < blockDim.x; thread += 1u)
        {
            total = (partial[thread] > total) ? partial[thread] : total;
        }
        most[blockIdx.x] = total;
    }
}
#endif

// One thread: the maximum of the tile maxima into `out` (`tiled_most`). The flip of the sign bit maps it back into
// the order of the signed words
PLATFORM_DEVICE_KERNEL(platform_device_most_kernel, const unsigned int *most, unsigned long long tiles, int *out)
#if defined(__CUDACC__)
{
    unsigned int total = 0u;
    for (unsigned long long at = 0ULL; at < tiles; at += 1u)
    {
        total = (most[at] > total) ? most[at] : total;
    }
    // Explicit cast writes the bits of the unsigned word back as the signed word that they came from
    *out = (int)(total ^ 0x80000000u);
}
#endif

// The barrier. The first thread of a block reads the generation: the round of the block. It then adds 1 to
// the arrival word with the fetch-add of embedded_types. The add that answers (round + 1) * gridDim.x - 1 raises the
// generation. Each other first thread reads the generation until it moves past the round. The block then passes
#if defined(__CUDACC__)
extern "C" __device__ void platform_device_grid_synced(void)
{
    __syncthreads();
    if ((threadIdx.x == 0u) && (threadIdx.y == 0u) && (threadIdx.z == 0u))
    {
        __threadfence();
        const embed_word round = EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, &s_grid_generation);
        const embed_word before =
            EMBED_CALL(embed_atomic_word_fetch_add, EmbedAtomicWordFetchAddCfg, &s_grid_arrived, (embed_word)1u);
        // the blocks of the barrier are the blocks of the launch
        if (before == (((round + 1u) * (embed_word)gridDim.x) - 1u))
        {
            EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &s_grid_generation, round + 1u);
        }
        else
        {
            while (EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, &s_grid_generation) == round)
            {
                EMBED_TURNSTILE_SPIN_PAUSE();
            }
        }
        __threadfence();
    }
    __syncthreads();
}
#endif

// One thread: the cell given back by the give of MMgr
PLATFORM_DEVICE_KERNEL(platform_device_given_kernel, void *cell, unsigned int place)
#if defined(__CUDACC__)
{
    platform_device_cell_released(cell, place);
}
#endif

// The answer of a movable take, at the place in the staging region of the answer of a take
typedef struct
{
    const void *cell;
    unsigned long long available;
} PlatformDeviceMovableAnswer;

// One thread places the pool, and the movable take of MMgr takes a movable cell of `bytes`. The thread writes the
// answer to `answer` in the staging region, then arrives
PLATFORM_DEVICE_KERNEL(platform_device_movable_taken_kernel, unsigned long long bytes, unsigned int place,
                       PlatformDeviceMovableAnswer *answer, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    const int opened = platform_device_open();
    answer->cell = (opened != 0) ? platform_device_movable_taken(bytes, place) : EMBED_NULL;
    answer->available = (opened != 0) ? platform_device_available() : 0ULL;
    platform_device_arrived(&arrival);
}
#endif

// One thread: the movable cell given back by the movable give of MMgr
PLATFORM_DEVICE_KERNEL(platform_device_movable_given_kernel, const void *cell, unsigned int place)
#if defined(__CUDACC__)
{
    platform_device_movable_released(cell, place);
}
#endif

// the bytes of `value` that one write of a fill of a movable cell puts into the cell
#define PLATFORM_DEVICE_MOVABLE_FILL 256u

// The grid of a crossing of a movable cell. Thread k takes the span from k * chunk, as the span kernel does. Where
// `out` is not EMBED_NULL, it reads the span of the cell at `offset` into `out`. Else it writes the span of `in` into
// the cell, or the span filled with `value` where `in` is EMBED_NULL. A thread whose read or write the cell refuses
// stores 1 into `refused`. Each block then arrives
PLATFORM_DEVICE_KERNEL(platform_device_movable_span_kernel, const void *cell, unsigned long long offset,
                       unsigned char *out, const unsigned char *in, unsigned char value, unsigned long long count,
                       unsigned long long chunk, unsigned int *refused, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    const unsigned long long thread = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    const unsigned long long start = thread * chunk;
    if (start < count)
    {
        const unsigned long long left = count - start;
        const unsigned long long bytes = (left < chunk) ? left : chunk;
        int done = 1;
        if (out != EMBED_NULL)
        {
            done = platform_device_movable_read(cell, offset + start, out + start, bytes);
        }
        else if (in != EMBED_NULL)
        {
            done = platform_device_movable_written(cell, offset + start, in + start, bytes);
        }
        else
        {
            unsigned char fill[PLATFORM_DEVICE_MOVABLE_FILL];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = fill, .bytes = EMBED_SIZEOF(fill), .val = value);
            for (unsigned long long at = 0ULL; (done != 0) && (at < bytes); at += PLATFORM_DEVICE_MOVABLE_FILL)
            {
                const unsigned long long piece =
                    ((bytes - at) < PLATFORM_DEVICE_MOVABLE_FILL) ? (bytes - at) : PLATFORM_DEVICE_MOVABLE_FILL;
                done = platform_device_movable_written(cell, offset + start + at, fill, piece);
            }
        }
        if (done == 0)
        {
            *refused = 1u;
        }
    }
    platform_device_arrived(&arrival);
}
#endif

// The grid of a crossing (Crossing/Span.lean). Thread k takes the span from k * chunk, min(chunk, count - k * chunk)
// bytes of it. It copies the span from `from` with memor.cpy, or it fills the span with `value` through memor.set where
// `from` is EMBED_NULL. Each block then arrives
PLATFORM_DEVICE_KERNEL(platform_device_span_kernel, unsigned char *into, const unsigned char *from, unsigned char value,
                       unsigned long long count, unsigned long long chunk, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    const unsigned long long thread = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    const unsigned long long start = thread * chunk;
    if (start < count)
    {
        const unsigned long long left = count - start;
        // Explicit cast takes the bytes of one span, at max `chunk`, which an embed_word counts
        const embed_word bytes = (embed_word)((left < chunk) ? left : chunk);
        if (from != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into + start, .src = from + start, .bytes = bytes);
        }
        else
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = into + start, .bytes = bytes, .val = value);
        }
    }
    platform_device_arrived(&arrival);
}
#endif

// One thread of a fence of a bounded launch (theory/crossing, Crossing/Fence.lean). The thread stamps the clock of
// the device into `stamp`, then arrives. The first fence stamps before the launch on the stream, the second after it
PLATFORM_DEVICE_KERNEL(platform_device_stamp_kernel, unsigned long long *stamp, PlatformDeviceArrival arrival)
#if defined(__CUDACC__)
{
    *stamp = (unsigned long long)embed_clock_ns();
    platform_device_arrived(&arrival);
}
#endif

#if !defined(__CUDA_ARCH__)

// the threads of a block of a crossing, and the threads of a crossing at max
#define PLATFORM_DEVICE_SPAN_THREADS 256u
#define PLATFORM_DEVICE_SPAN_THREADS_MOST (4096ULL * PLATFORM_DEVICE_SPAN_THREADS)

// the bytes of a span at least, so that a short crossing takes few threads
#define PLATFORM_DEVICE_SPAN_LEAST 64ULL

// The staging region: its head, and the body past the head that holds the probe of the device, in whole lines of 64
// bytes. The head holds the done word and the answer of a take. A page aligns its start, as the system maps it for the
// device by whole pages. The record of the note and the round come past the body
#define PLATFORM_DEVICE_STAGE_HEAD 64u
#define PLATFORM_DEVICE_STAGE_BYTES ((((unsigned long long)EMBED_SIZEOF(PlatformDeviceProbe) + 63ULL) / 64ULL) * 64ULL)
#define PLATFORM_DEVICE_PAGE_BYTES 4096ULL

// The round of the staging region: its place, on a line of 64 bytes past the record of the note, and its bytes. Each
// crossing goes through it in pieces. The copy engines thus read and write only pages that the platform registered
#define PLATFORM_DEVICE_ROUND_PLACE                                                                                    \
    (((PLATFORM_DEVICE_STAGE_HEAD + PLATFORM_DEVICE_STAGE_BYTES +                                                      \
       (unsigned long long)EMBED_SIZEOF(PlatformDeviceNote) + 63ULL) /                                                 \
      64ULL) *                                                                                                         \
     64ULL)
#define PLATFORM_DEVICE_ROUND_BYTES (1ULL << 20u)
#define PLATFORM_DEVICE_STAGE_WHOLE (PLATFORM_DEVICE_ROUND_PLACE + PLATFORM_DEVICE_ROUND_BYTES)

// The place in the head of the two stamps of a bounded launch, past the done word and the answer of a take
#define PLATFORM_DEVICE_STAMP_PLACE 32u
static_assert(PLATFORM_DEVICE_STAMP_PLACE + (2u * EMBED_SIZEOF(unsigned long long)) <= PLATFORM_DEVICE_STAGE_HEAD,
              "platform: the two stamps of a bounded launch fit in the head of the staging region");

// The place in the head of the word that a refused span of a crossing of a movable cell sets. It is past the answer of
// a take and before the two stamps
#define PLATFORM_DEVICE_REFUSED_PLACE 24u
static_assert((EMBED_SIZEOF(embed_atomic_word) + EMBED_SIZEOF(PlatformDeviceAnswer) <= PLATFORM_DEVICE_REFUSED_PLACE) &&
                  (EMBED_SIZEOF(embed_atomic_word) + EMBED_SIZEOF(PlatformDeviceMovableAnswer) <=
                   PLATFORM_DEVICE_REFUSED_PLACE) &&
                  (PLATFORM_DEVICE_REFUSED_PLACE + EMBED_SIZEOF(unsigned int) <= PLATFORM_DEVICE_STAMP_PLACE),
              "platform: the refused word lies between the answer of a take and the two stamps");

// the nanoseconds that a wait for the device lasts at max where the program declares none
#define PLATFORM_DEVICE_WAIT_NS (3600ULL * 1000000000ULL)

// The cell of the host pool that holds the staging region, the start of the region, and its address on the device.
// The cell lives for the program, as the pool of the device does. Thus it is on the persistent tier
static void *s_stage_cell;
static unsigned char *s_stage;
static unsigned char *s_stage_device;

// the arrivals of the blocks of every crossing so far, and the epoch of the last crossing
static unsigned long long s_arrivals;
static unsigned long long s_epoch;

// 1 once the host took the memory of the pool of the device
static int s_device_storage_taken;

// The memory of the pool of the device, EMBED_NULL before the take. A storage kernel that did not arrive can still
// write it. Thus the memory stays, and the next take places it again. The close of the device sets it back to
// EMBED_NULL
static void *s_device_pool_memory;

// the bytes of the pool that the process declared through platform_device_pool_declared, 0 for none
static unsigned long long s_device_declared_bytes;

extern "C" int platform_device_pool_declared(unsigned long long bytes)
{
    // a pool that the system gave keeps its bytes. Thus a declaration after it does not apply
    if ((s_device_storage_taken != 0) || (s_device_pool_memory != EMBED_NULL))
    {
        return 0;
    }
    s_device_declared_bytes = bytes;
    return 1;
}

// The done word in the staging region, as the host reads it
static embed_atomic_word *platform_device_done_host(void)
{
    return (embed_atomic_word *)(void *)s_stage;
}

// The arrival of the next crossing of `blocks` blocks, its epoch the epoch after the last
static PlatformDeviceArrival platform_device_arrival_next(unsigned long long blocks)
{
    s_epoch += 1u;
    const PlatformDeviceArrival arrival = {s_arrivals, blocks, s_epoch, (embed_atomic_word *)(void *)s_stage_device};
    s_arrivals += blocks;
    return arrival;
}

// the blocks of the probe of the facts, many past the processors of any device, so that it reaches each of them
#define PLATFORM_DEVICE_PROBE_BLOCKS 4096u

// the facts that the take of the pool measured, for the life of the program
static PlatformDeviceFacts s_device_facts;

// the bytes of the pool of the device as the system gave them, 0 before the take
static unsigned long long s_device_pool_bytes;

// A note to the error stream that the device refused a part of the platform: the text, and the count after it
static void platform_device_noted(const char *what, unsigned long long count, const char *after)
{
    EMBED_ALIGN(MMGR_ALIGN_BYTES) char text[256];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "  platform: ");
    mmgr_line_put(&line, what);
    mmgr_line_decimal(&line, count, 1u);
    mmgr_line_put(&line, after);
    const embed_word length = mmgr_line_finish(&line);
    platform_terminal_write(1, text, (unsigned long long)length);
}

// A note that the pool of the device refused a cell of `bytes` on a tier to the owner at `place`. It gives the bytes
// that the persistent tier could still give, as the note of the host pool does
static void platform_device_refused(unsigned long long bytes, unsigned int place, int tier,
                                    unsigned long long available)
{
    static const char *const s_tier_names[3] = {" bytes on the persistent tier", " bytes on the temporary tier",
                                                " bytes as a movable cell"};
    EMBED_ALIGN(MMGR_ALIGN_BYTES) char text[512];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "  platform: the pool of the device of ");
    mmgr_line_decimal(&line, s_device_pool_bytes, 1u);
    mmgr_line_put(&line, " bytes cannot meet a cell of ");
    mmgr_line_decimal(&line, bytes, 1u);
    mmgr_line_put(&line, s_tier_names[((tier >= 0) && (tier <= PLATFORM_TIER_MOVABLE)) ? tier : 0]);
    mmgr_line_put(&line, " for ");
    mmgr_line_put(&line, (place < (unsigned int)platform_place_count) ? mmgr_owner_table[place].name : "no owner");
    mmgr_line_put(&line, ", with ");
    mmgr_line_decimal(&line, available, 1u);
    mmgr_line_put(&line, " bytes between the tiers; a program that needs more declares more\n");
    const embed_word length = mmgr_line_finish(&line);
    platform_terminal_write(1, text, (unsigned long long)length);
}

// The note of the device written out where a thread of the device wrote one (Crossing/Note.lean). The count of the
// notes after it that found the record taken goes out with it. The words of the record then go back to 0, the claim
// last
static void platform_device_note_drained(void)
{
    if (s_stage == EMBED_NULL)
    {
        return;
    }
    PlatformDeviceNote *const note =
        (PlatformDeviceNote *)(void *)(s_stage + PLATFORM_DEVICE_STAGE_HEAD + PLATFORM_DEVICE_STAGE_BYTES);
    if (EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, &note->ready) == (embed_word)0u)
    {
        return;
    }
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = note->text, .cap = EMBED_SIZEOF(note->text));
    platform_terminal_write(1, note->text, (unsigned long long)length);
    const embed_word dropped = EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, &note->dropped);
    if (dropped != (embed_word)0u)
    {
        platform_device_noted("the device found the record of its note taken for ", (unsigned long long)dropped,
                              " notes after it\n");
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = note->text, .bytes = EMBED_SIZEOF(note->text), .val = 0);
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &note->dropped, (embed_word)0u);
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &note->ready, (embed_word)0u);
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &note->claim, (embed_word)0u);
}

// the error that the context of the device holds, read with no wait: 0, or the status of the driver for it
static int platform_device_context_error(void);

// the steps of a wait between two reads of the error of the context
#define PLATFORM_DEVICE_WAIT_CHECK_STEPS 64u

// The wait for the crossing of `epoch`: the done word read until it holds the epoch (crossing_read of
// Crossing/Protocol.lean). A pause of the backoff comes between two reads. 1, or 0 where the wait passes its bound
// first or the context holds an error, which the call notes
static int platform_device_epoch_waited(unsigned long long epoch)
{
    const unsigned long long bound_ns = (device_wait_ns() != 0ULL) ? device_wait_ns() : PLATFORM_DEVICE_WAIT_NS;
    embed_atomic_word *const done = platform_device_done_host();
    EmbedTurnstileBackoff backoff;
    EMBED_CALL(embed_turnstile_backoff_begin, EmbedTurnstileBackoffBeginCfg, &backoff);
    for (unsigned int step = 1u;; step += 1u)
    {
        const embed_word found = EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, done);
        if (found == (embed_word)epoch)
        {
            platform_device_note_drained();
            return 1;
        }
        // Explicit cast takes the difference modulo the word, which is correct across a roll of the clock
        if ((unsigned long long)(embed_word)(embed_clock_ns() - backoff.start_ns) >= bound_ns)
        {
            platform_device_noted("the device did not end a crossing within ", bound_ns,
                                  " ns; a kernel before it failed, or a program that waits longer defines "
                                  "device_wait_ns\n");
            return 0;
        }
        // a launch that faulted leaves its error in the context, and the done word then never comes
        if (((step % PLATFORM_DEVICE_WAIT_CHECK_STEPS) == 0u) && (platform_device_context_error() != 0))
        {
            platform_device_noted("the context of the device holds the error ",
                                  (unsigned long long)platform_device_context_error(),
                                  " of a launch before the crossing\n");
            return 0;
        }
        EMBED_CALL(embed_turnstile_backoff_step, EmbedTurnstileBackoffStepCfg, done, found, 0u, &backoff, EMBED_FALSE);
    }
}

// The driver opened, and four calls through it. They read and set the stack of each thread, take the memory of the
// pool, and map the staging region. The table of the driver below defines them
static int platform_device_driver_opened(void);
static int platform_device_status_recorded(int status);
static int platform_device_stack_read(unsigned long long *bytes);
static int platform_device_stack_set(unsigned long long bytes);
static int platform_device_memory_taken(unsigned long long bytes, void **memory);
static int platform_device_host_mapped(void *host, unsigned long long bytes, void **device);

// A crossing on the copy engines, which the carries below define: `count` bytes into the device at `device` from
// `host` where `into` is 1, else out of `device` into `host`. 1, or 0 where the driver refuses the carry or the wait
// passes its bound
static int platform_device_crossing_carried(int into, void *host, void *device, unsigned long long count);

// the bytes of the stack of each device thread: those that the program declares, else PLATFORM_DEVICE_STACK_BYTES
static unsigned long long platform_device_stack_bytes(void)
{
    return (device_stack_bytes() != 0ULL) ? device_stack_bytes() : (unsigned long long)PLATFORM_DEVICE_STACK_BYTES;
}

// 1 once the driver opened, the staging region mapped and the probe measured the facts of the device
static int s_device_probed;

// The driver opened, the staging region mapped, and the facts of the device measured, one time for the life of the
// program. None of these takes the pool. Thus a program reads the facts before it declares its pool. 1, or 0 with
// the reason noted
static int platform_device_probed(void)
{
    if (s_device_probed != 0)
    {
        return 1;
    }
    if (!platform_device_driver_opened())
    {
        return 0;
    }
    // The staging region: a cell of the host pool that the system maps for the device, whole pages from a page. A probe
    // that did not arrive keeps the region, because the probe can still write it. The next call then uses it again
    if (s_stage_device == EMBED_NULL)
    {
        // the record of the note of the device comes past the probe, and the round of the crossings past the record
        const unsigned long long stage_bytes = PLATFORM_DEVICE_STAGE_WHOLE;
        // The device keeps its staging region until the platform closes, and no call holds that life. The region
        // thus goes on the persistent tier
        s_stage_cell = platform_cell_taken(stage_bytes + PLATFORM_DEVICE_PAGE_BYTES, platform_place_g_program_owner,
                                           PLATFORM_TIER_PERSISTENT);
        // Explicit casts take the address of the cell as a word, and the word of the first page in it as an address
        const embed_word page = ((embed_word)s_stage_cell + (embed_word)(PLATFORM_DEVICE_PAGE_BYTES - 1u)) &
                                ~(embed_word)(PLATFORM_DEVICE_PAGE_BYTES - 1u);
        void *stage_device = EMBED_NULL;
        const int taken = (s_stage_cell != EMBED_NULL) &&
                          platform_device_host_mapped((unsigned char *)page, stage_bytes, &stage_device);
        if (!taken)
        {
            // the device has no map of the cell. Thus the cell goes back to the pool
            platform_cell_released(s_stage_cell, platform_place_g_program_owner);
            s_stage_cell = EMBED_NULL;
            platform_device_noted("the host cannot map a staging region of ", stage_bytes,
                                  " bytes for the device from its pool; a program that needs it defines more "
                                  "program_pool_bytes\n");
            return 0;
        }
        s_stage = (unsigned char *)page;
        s_stage_device = (unsigned char *)stage_device;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_stage, .bytes = PLATFORM_DEVICE_STAGE_HEAD, .val = 0);
    // The cell can hold the bytes of an earlier cell of the pool. The record of the note starts at 0, or the drain
    // writes those bytes out as a note
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_stage + PLATFORM_DEVICE_STAGE_HEAD + PLATFORM_DEVICE_STAGE_BYTES,
               .bytes = EMBED_SIZEOF(PlatformDeviceNote), .val = 0);
    // The facts of the device. The probe writes them into the body of the staging region, which the host maps. Each
    // limit of a processor then comes from the table
    PlatformDeviceProbe *const probe_host = (PlatformDeviceProbe *)(void *)(s_stage + PLATFORM_DEVICE_STAGE_HEAD);
    PlatformDeviceProbe *const probe_device =
        (PlatformDeviceProbe *)(void *)(s_stage_device + PLATFORM_DEVICE_STAGE_HEAD);
    const PlatformDeviceArrival probed = platform_device_arrival_next(PLATFORM_DEVICE_PROBE_BLOCKS);
    PLATFORM_DEVICE_LAUNCH(platform_device_probe_kernel, PLATFORM_DEVICE_PROBE_BLOCKS, 32u, 0u, probe_device, probed);
    if (!platform_device_epoch_waited(probed.epoch) || !PLATFORM_DEVICE_ARCH_KNOWN(probe_host->arch))
    {
        platform_device_noted(
            "the device runs an architecture that the table of processors does not hold: ", probe_host->arch, "\n");
        return 0;
    }
    s_device_facts.processors = probe_host->processors;
    s_device_facts.arch = probe_host->arch;
    s_device_facts.major = probe_host->arch / 100u;
    s_device_facts.minor = (probe_host->arch % 100u) / 10u;
    s_device_facts.threads_each_processor = PLATFORM_DEVICE_ARCH_THREADS(probe_host->arch);
    s_device_probed = 1;
    return 1;
}

extern "C" int platform_device_storage_taken(void)
{
    if (s_device_storage_taken != 0)
    {
        return 1;
    }
    // The acquisition of the program from the system, one time for its life, as the host pool comes. The stack of each
    // device thread comes up to platform_device_stack_bytes before the pool, as the CUDA guide of MMgr asks. Every
    // kernel that takes a cell then runs on it, the kernels of one thread among them
    if (!platform_device_probed())
    {
        return 0;
    }
    // A pool that an earlier call took stays. That call's kernel can still write it
    if (s_device_pool_memory == EMBED_NULL)
    {
        // the bytes that the process declared, else the bytes that the program defines, else the default
        const unsigned long long declared = (s_device_declared_bytes != 0ULL) ? s_device_declared_bytes
                                            : (device_pool_bytes() != 0ULL)   ? device_pool_bytes()
                                                                              : PLATFORM_DEVICE_POOL_BYTES;
        // The pool rounds up to the grain of a cell, as each cell rounds. The temporary tier starts at the end of the
        // pool. Thus its headers fall on the grain that the atomic words of MMgr need
        const unsigned long long bytes =
            (unsigned long long)mmgr_buf_align_up((embed_word)declared) + (unsigned long long)MMGR_CARCER_REGION_AREA;
        unsigned long long stack = 0ULL;
        const int stacked =
            platform_device_stack_read(&stack) &&
            ((stack >= platform_device_stack_bytes()) || platform_device_stack_set(platform_device_stack_bytes()));
        // The memory of the pool of the device. The system aligns it to 256 bytes, past MMGR_ALIGN_BYTES
        void *storage = EMBED_NULL;
        const int taken = stacked && platform_device_memory_taken(bytes, &storage);
        if (!taken)
        {
            platform_device_noted("the device cannot meet a pool of ", bytes,
                                  " bytes and the stack of its threads; a program that needs less defines "
                                  "device_pool_bytes\n");
            return 0;
        }
        s_device_pool_memory = storage;
        s_device_pool_bytes = bytes;
    }
    // The pool goes to the device as the argument of one kernel, which H1 of Crossing/Protocol.lean delivers. The
    // kernel of an earlier call runs first, on the same stream
    const PlatformDeviceArrival arrival = platform_device_arrival_next(1u);
    PlatformDeviceNote *const note_device =
        (PlatformDeviceNote *)(void *)(s_stage_device + PLATFORM_DEVICE_STAGE_HEAD + PLATFORM_DEVICE_STAGE_BYTES);
    PLATFORM_DEVICE_LAUNCH(platform_device_storage_kernel, 1, 1, 0u, (embed_u8 *)s_device_pool_memory,
                           s_device_pool_bytes, note_device, arrival);
    if (!platform_device_epoch_waited(arrival.epoch))
    {
        return 0;
    }
    s_device_facts.pool_bytes = s_device_pool_bytes;
    s_device_storage_taken = 1;
    return 1;
}

// The grid of a crossing of `count` bytes: the bytes of the span of each thread, and the blocks. The threads reach
// `count` with spans of `chunk` bytes (grid_exact, Crossing/Span.lean)
static void platform_device_span_grid(unsigned long long count, unsigned long long *chunk, unsigned long long *blocks)
{
    const unsigned long long wanted = (count + (PLATFORM_DEVICE_SPAN_LEAST - 1u)) / PLATFORM_DEVICE_SPAN_LEAST;
    const unsigned long long threads_all = (wanted == 0ULL) ? 1ULL
                                           : (wanted < PLATFORM_DEVICE_SPAN_THREADS_MOST)
                                               ? wanted
                                               : PLATFORM_DEVICE_SPAN_THREADS_MOST;
    *chunk = (count == 0ULL) ? 1ULL : ((count + (threads_all - 1u)) / threads_all);
    *blocks = (threads_all + (PLATFORM_DEVICE_SPAN_THREADS - 1u)) / PLATFORM_DEVICE_SPAN_THREADS;
}

// The grid of a crossing of `count` bytes into `into`, from `from` or filled with `value`, and the wait for it. 1, or 0
// where the wait passes its bound
static int platform_device_spans_ran(unsigned char *into, const unsigned char *from, unsigned char value,
                                     unsigned long long count)
{
    unsigned long long chunk = 0ULL;
    unsigned long long blocks = 0ULL;
    platform_device_span_grid(count, &chunk, &blocks);
    const PlatformDeviceArrival arrival = platform_device_arrival_next(blocks);
    // Explicit cast takes a count of blocks at max 4096, which an unsigned int holds
    PLATFORM_DEVICE_LAUNCH(platform_device_span_kernel, (unsigned int)blocks, PLATFORM_DEVICE_SPAN_THREADS, 0u, into,
                           from, value, count, chunk, arrival);
    return platform_device_epoch_waited(arrival.epoch);
}

// A cell of `bytes` taken as platform_device_room_taken takes it, with its bytes as the pool left them. 1, or 0 where
// the pool cannot meet the bytes, which the call notes
static int platform_device_room_held(unsigned long long bytes, unsigned int place, int ephemeral, void **cell)
{
    *cell = EMBED_NULL;
    if (!platform_device_storage_taken())
    {
        return 0;
    }
    const PlatformDeviceAnswer *const answer_host =
        (const PlatformDeviceAnswer *)(const void *)(s_stage + EMBED_SIZEOF(embed_atomic_word));
    PlatformDeviceAnswer *const answer_device =
        (PlatformDeviceAnswer *)(void *)(s_stage_device + EMBED_SIZEOF(embed_atomic_word));
    const PlatformDeviceArrival arrival = platform_device_arrival_next(1u);
    PLATFORM_DEVICE_LAUNCH(platform_device_taken_kernel, 1, 1, 0u, bytes, place, ephemeral, answer_device, arrival);
    if (!platform_device_epoch_waited(arrival.epoch))
    {
        return 0;
    }
    *cell = answer_host->cell;
    if ((*cell == EMBED_NULL) && (bytes != 0ULL))
    {
        platform_device_refused(bytes, place, (ephemeral != 0) ? PLATFORM_TIER_TEMPORARY : PLATFORM_TIER_PERSISTENT,
                                answer_host->available);
        return 0;
    }
    return 1;
}

extern "C" int platform_device_room_taken(unsigned long long bytes, unsigned int place, int ephemeral, void **cell)
{
    return platform_device_room_held(bytes, place, ephemeral, cell) &&
           ((*cell == EMBED_NULL) || platform_device_spans_ran((unsigned char *)*cell, EMBED_NULL, 0u, bytes));
}

extern "C" void platform_device_given(void *cell, unsigned int place)
{
    if (cell != EMBED_NULL)
    {
        PLATFORM_DEVICE_LAUNCH(platform_device_given_kernel, 1, 1, 0u, cell, place);
    }
}

// The grid of a crossing of `count` bytes of a movable cell at `offset`, and the wait for it. It reads the bytes into
// `out` where `out` is not EMBED_NULL. Else it writes them from `in`, or fills them with `value` where `in` is
// EMBED_NULL. 1, or 0 where the cell refuses a span or the wait passes its bound
static int platform_device_movable_spans_ran(const void *cell, unsigned long long offset, unsigned char *out,
                                             const unsigned char *in, unsigned char value, unsigned long long count)
{
    unsigned long long chunk = 0ULL;
    unsigned long long blocks = 0ULL;
    platform_device_span_grid(count, &chunk, &blocks);
    volatile unsigned int *const refused_host =
        (volatile unsigned int *)(void *)(s_stage + PLATFORM_DEVICE_REFUSED_PLACE);
    *refused_host = 0u;
    const PlatformDeviceArrival arrival = platform_device_arrival_next(blocks);
    // Explicit cast takes a count of blocks at max 4096, which an unsigned int holds
    PLATFORM_DEVICE_LAUNCH(platform_device_movable_span_kernel, (unsigned int)blocks, PLATFORM_DEVICE_SPAN_THREADS, 0u,
                           cell, offset, out, in, value, count, chunk,
                           (unsigned int *)(void *)(s_stage_device + PLATFORM_DEVICE_REFUSED_PLACE), arrival);
    return platform_device_epoch_waited(arrival.epoch) && (*refused_host == 0u);
}

// A movable cell of `bytes` taken by a one-thread kernel, as platform_device_room_taken takes a cell. The bytes are as
// the pool left them. 1, or 0 where the pool cannot meet the cell, which the note of a refusal reports
static int platform_device_movable_room(unsigned long long bytes, unsigned int place, const void **cell)
{
    *cell = EMBED_NULL;
    if (!platform_device_storage_taken())
    {
        return 0;
    }
    const PlatformDeviceMovableAnswer *const answer_host =
        (const PlatformDeviceMovableAnswer *)(const void *)(s_stage + EMBED_SIZEOF(embed_atomic_word));
    PlatformDeviceMovableAnswer *const answer_device =
        (PlatformDeviceMovableAnswer *)(void *)(s_stage_device + EMBED_SIZEOF(embed_atomic_word));
    const PlatformDeviceArrival arrival = platform_device_arrival_next(1u);
    PLATFORM_DEVICE_LAUNCH(platform_device_movable_taken_kernel, 1, 1, 0u, bytes, place, answer_device, arrival);
    if (!platform_device_epoch_waited(arrival.epoch))
    {
        return 0;
    }
    *cell = answer_host->cell;
    if ((*cell == EMBED_NULL) && (bytes != 0ULL))
    {
        platform_device_refused(bytes, place, PLATFORM_TIER_MOVABLE, answer_host->available);
        return 0;
    }
    return 1;
}

extern "C" int platform_device_movable_room_taken(unsigned long long bytes, unsigned int place, const void **cell)
{
    return platform_device_movable_room(bytes, place, cell) &&
           ((*cell == EMBED_NULL) || platform_device_movable_spans_ran(*cell, 0ULL, EMBED_NULL, EMBED_NULL, 0u, bytes));
}

extern "C" void platform_device_movable_given(const void *cell, unsigned int place)
{
    if (cell != EMBED_NULL)
    {
        PLATFORM_DEVICE_LAUNCH(platform_device_movable_given_kernel, 1, 1, 0u, cell, place);
    }
}

extern "C" const void *platform_device_movable_grown(const void *cell, unsigned long long held,
                                                     unsigned long long bytes, unsigned int place)
{
    const void *grown = EMBED_NULL;
    if ((bytes == 0ULL) || !platform_device_movable_room(bytes, place, &grown) || (grown == EMBED_NULL))
    {
        return EMBED_NULL;
    }
    const unsigned long long kept = (held < bytes) ? held : bytes;
    // The kept bytes stay on the device. The span grid reads them out of the old cell into a temporary cell of `kept`
    // bytes. It then writes them from there into the new cell. The temporary cell goes back before the call returns
    void *working = EMBED_NULL;
    const int moved =
        (kept == 0ULL) ||
        (platform_device_room_held(kept, place, 1, &working) &&
         platform_device_movable_spans_ran(cell, 0ULL, (unsigned char *)working, EMBED_NULL, 0u, kept) &&
         platform_device_movable_spans_ran(grown, 0ULL, EMBED_NULL, (const unsigned char *)working, 0u, kept));
    platform_device_given(working, place);
    if ((moved == 0) || !platform_device_movable_spans_ran(grown, kept, EMBED_NULL, EMBED_NULL, 0u, bytes - kept))
    {
        platform_device_movable_given(grown, place);
        return EMBED_NULL;
    }
    platform_device_movable_given(cell, place);
    return grown;
}

// A crossing of a movable cell. The copy engines carry the bytes between the host and a temporary cell of `count`
// bytes. The span grid copies them between that cell and the movable cell. The owner at `place` takes the temporary
// cell. The cell goes back before the call returns
extern "C" int platform_device_movable_crossed_into(const void *cell, unsigned long long offset, const void *bytes,
                                                    unsigned long long count, unsigned int place)
{
    void *working = EMBED_NULL;
    // Explicit cast takes the bytes of the host as the source of the carry, which the carry only reads
    const int crossed =
        platform_device_room_held(count, place, 1, &working) &&
        ((count == 0ULL) ||
         (platform_device_crossing_carried(1, (void *)bytes, working, count) &&
          platform_device_movable_spans_ran(cell, offset, EMBED_NULL, (const unsigned char *)working, 0u, count)));
    platform_device_given(working, place);
    return crossed;
}

extern "C" int platform_device_movable_crossed_out(void *bytes, const void *cell, unsigned long long offset,
                                                   unsigned long long count, unsigned int place)
{
    void *working = EMBED_NULL;
    // Explicit cast takes the address of the device as its bytes
    const int crossed = platform_device_room_held(count, place, 1, &working) &&
                        ((count == 0ULL) || (platform_device_movable_spans_ran(cell, offset, (unsigned char *)working,
                                                                               EMBED_NULL, 0u, count) &&
                                             platform_device_crossing_carried(0, bytes, working, count)));
    platform_device_given(working, place);
    return crossed;
}

extern "C" int platform_device_movable_copied_out(void *into, const void *cell, unsigned long long offset,
                                                  unsigned long long count)
{
    // Explicit cast takes the address of the device as its bytes
    return platform_device_storage_taken() &&
           platform_device_movable_spans_ran(cell, offset, (unsigned char *)into, EMBED_NULL, 0u, count);
}

extern "C" int platform_device_movable_copied_in(const void *cell, unsigned long long offset, const void *from,
                                                 unsigned long long count)
{
    // Explicit cast takes the address of the device as its bytes
    return platform_device_storage_taken() &&
           platform_device_movable_spans_ran(cell, offset, EMBED_NULL, (const unsigned char *)from, 0u, count);
}

extern "C" int platform_device_movable_filled(const void *cell, unsigned long long offset, unsigned char value,
                                              unsigned long long count)
{
    return platform_device_storage_taken() &&
           platform_device_movable_spans_ran(cell, offset, EMBED_NULL, EMBED_NULL, value, count);
}

// The crossings of the host and the device go on the copy engines (platform_device_crossing_carried)
extern "C" int platform_device_crossed_into(void *into, const void *bytes, unsigned long long count)
{
    // Explicit cast takes the bytes of the host as the source of the carry, which the carry only reads
    return platform_device_crossing_carried(1, (void *)bytes, into, count);
}

extern "C" int platform_device_crossed_out(void *bytes, const void *from, unsigned long long count)
{
    // Explicit cast takes the cell of the device as the source of the carry, which the carry only reads
    return platform_device_crossing_carried(0, bytes, (void *)from, count);
}

extern "C" int platform_device_filled(void *into, unsigned char value, unsigned long long count)
{
    return platform_device_storage_taken() &&
           platform_device_spans_ran((unsigned char *)into, EMBED_NULL, value, count);
}

extern "C" int platform_device_copied(void *into, const void *from, unsigned long long count)
{
    return platform_device_storage_taken() &&
           platform_device_spans_ran((unsigned char *)into, (const unsigned char *)from, 0u, count);
}

// 1 where the driver refused a launch since the last wait, which that wait then answers 0 for
static int s_launch_refused;

extern "C" int platform_device_waited(void)
{
    if (s_launch_refused != 0)
    {
        s_launch_refused = 0;
        platform_device_noted("the driver refused a launch before the wait, with the status ",
                              (unsigned long long)platform_device_status_last(), "\n");
        return 0;
    }
    // a fence: a crossing of no bytes after every launch before it, which H3 of Crossing/Protocol.lean orders
    return platform_device_storage_taken() && platform_device_spans_ran(EMBED_NULL, EMBED_NULL, 0u, 0ULL);
}

extern "C" unsigned int platform_device_job_blocks(unsigned int threads)
{
    // the same count as PLATFORM_DEVICE_JOB gives the kernel in the device pass, at the architecture that runs it
    return (s_device_storage_taken != 0)
               ? PLATFORM_DEVICE_BLOCKS_EACH(s_device_facts.arch, threads, PLATFORM_DEVICE_JOB_REGISTERS, 0u)
               : 0u;
}

extern "C" int platform_device_grid_begun(unsigned int wanted, unsigned int threads, unsigned int *blocks)
{
    *blocks = 0u;
    if (!platform_device_storage_taken() || (wanted == 0u) || (threads == 0u))
    {
        return 0;
    }
    // the processors times the blocks that one of them holds, so that every block is resident at once (H4 of
    // Crossing/Barrier.lean, by Crossing/Residency.lean)
    const unsigned long long resident =
        (unsigned long long)s_device_facts.processors * platform_device_job_blocks(threads);
    // Explicit cast takes a count of blocks at max `wanted`, which an unsigned int holds
    const unsigned int count = (unsigned int)((wanted < resident) ? wanted : resident);
    if (count == 0u)
    {
        return 0;
    }
    // the barrier at 0 on the stream before the launch, which H3 runs first with no wait of the host
    PLATFORM_DEVICE_LAUNCH(platform_device_grid_kernel, 1, 1, 0u);
    *blocks = count;
    return 1;
}

extern "C" int platform_device_stack_given(void)
{
    unsigned long long stack = 0ULL;
    if (!platform_device_storage_taken() || !platform_device_driver_opened() || !platform_device_stack_read(&stack))
    {
        return 0;
    }
    return (stack <= platform_device_stack_bytes()) ||
           (platform_device_waited() && platform_device_stack_set(platform_device_stack_bytes()));
}

// The prefix sum of `count` words of the device at `in` into `out` (Crossing/Scan.lean). It takes at most
// PLATFORM_DEVICE_SCAN_TILES tiles, with their sums in a temporary cell of the pool. The three phases run in order on
// the stream. 1, or 0 where the pool or the wait refuses
template <typename Word>
static int platform_device_scanned(const Word *in, Word *out, unsigned long long count, int inclusive)
{
    if (count == 0ULL)
    {
        return 1;
    }
    const unsigned long long wanted = (count + (PLATFORM_DEVICE_SCAN_THREADS - 1u)) / PLATFORM_DEVICE_SCAN_THREADS;
    const unsigned long long tiles = (wanted < PLATFORM_DEVICE_SCAN_TILES) ? wanted : PLATFORM_DEVICE_SCAN_TILES;
    const unsigned long long tile = (count + (tiles - 1u)) / tiles;
    void *sums = EMBED_NULL;
    if (!platform_device_room_taken(tiles * EMBED_SIZEOF(Word), platform_place_g_program_owner, 1, &sums))
    {
        return 0;
    }
    // Explicit casts take a count of tiles at max PLATFORM_DEVICE_SCAN_TILES, which an unsigned int holds
    // the kernels of the width of the word
    if constexpr (EMBED_SIZEOF(Word) == EMBED_SIZEOF(unsigned int))
    {
        PLATFORM_DEVICE_LAUNCH(platform_device_tiles_summed_u32_kernel, (unsigned int)tiles,
                               PLATFORM_DEVICE_SCAN_THREADS, 0u, in, (Word *)sums, count, tile);
        PLATFORM_DEVICE_LAUNCH(platform_device_sums_scanned_u32_kernel, 1u, 1u, 0u, (Word *)sums, tiles);
        PLATFORM_DEVICE_LAUNCH(platform_device_tiles_written_u32_kernel, (unsigned int)tiles,
                               PLATFORM_DEVICE_SCAN_THREADS, 0u, in, out, count, tile, (const Word *)sums, inclusive);
    }
    else
    {
        PLATFORM_DEVICE_LAUNCH(platform_device_tiles_summed_u64_kernel, (unsigned int)tiles,
                               PLATFORM_DEVICE_SCAN_THREADS, 0u, in, (Word *)sums, count, tile);
        PLATFORM_DEVICE_LAUNCH(platform_device_sums_scanned_u64_kernel, 1u, 1u, 0u, (Word *)sums, tiles);
        PLATFORM_DEVICE_LAUNCH(platform_device_tiles_written_u64_kernel, (unsigned int)tiles,
                               PLATFORM_DEVICE_SCAN_THREADS, 0u, in, out, count, tile, (const Word *)sums, inclusive);
    }
    const int ran = platform_device_waited();
    platform_device_given(sums, platform_place_g_program_owner);
    return ran;
}

extern "C" int platform_device_scanned_u32(const unsigned int *in, unsigned int *out, unsigned long long count,
                                           int inclusive)
{
    return platform_device_scanned<unsigned int>(in, out, count, inclusive);
}

extern "C" int platform_device_scanned_u64(const unsigned long long *in, unsigned long long *out,
                                           unsigned long long count, int inclusive)
{
    return platform_device_scanned<unsigned long long>(in, out, count, inclusive);
}

// the blocks of PLATFORM_DEVICE_SPAN_THREADS threads of a grid that walks `count` words, at most 4096 of them
static unsigned int platform_device_walk_blocks(unsigned long long count)
{
    const unsigned long long wanted = (count + (PLATFORM_DEVICE_SPAN_THREADS - 1u)) / PLATFORM_DEVICE_SPAN_THREADS;
    // Explicit cast takes a count of blocks at max 4096, which an unsigned int holds
    return (unsigned int)((wanted < 4096ULL) ? ((wanted != 0ULL) ? wanted : 1ULL) : 4096ULL);
}

extern "C" int platform_device_bytes_selected(const unsigned char *in, unsigned char *out, unsigned long long count,
                                              unsigned long long *retained)
{
    *retained = 0ULL;
    if (count == 0ULL)
    {
        return 1;
    }
    if (count > 0xFFFFFFFFULL)
    {
        return 0;
    }
    void *places = EMBED_NULL;
    if (!platform_device_room_taken(count * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1, &places))
    {
        return 0;
    }
    unsigned int *const place_words = (unsigned int *)places;
    PLATFORM_DEVICE_LAUNCH(platform_device_flags_kernel, platform_device_walk_blocks(count),
                           PLATFORM_DEVICE_SPAN_THREADS, 0u, in, place_words, count);
    unsigned int last_flag = 0u;
    unsigned int last_place = 0u;
    // the flag of the last byte, before the prefix sum writes its place over it (count_split)
    int ok = platform_device_crossed_out(&last_flag, &place_words[count - 1ULL], EMBED_SIZEOF(last_flag)) &&
             platform_device_scanned_u32(place_words, place_words, count, 0);
    if (ok)
    {
        PLATFORM_DEVICE_LAUNCH(platform_device_selected_kernel, platform_device_walk_blocks(count),
                               PLATFORM_DEVICE_SPAN_THREADS, 0u, in, place_words, out, count);
        ok = platform_device_crossed_out(&last_place, &place_words[count - 1ULL], EMBED_SIZEOF(last_place));
    }
    platform_device_given(places, platform_place_g_program_owner);
    *retained = (ok != 0) ? ((unsigned long long)last_place + last_flag) : 0ULL;
    return ok;
}

// The radix sort of `count` keys of the device at `keys`, with a value of each at `values` where it is not EMBED_NULL
// (Crossing/Sort.lean, `placed_order`). Each pass of 8 bits places the keys in the second cells of the caller, and the
// next pass places them back. A key of 32 or 64 bits takes an even count of passes. The sorted keys are thus at `keys`
// at the end. 1, or 0 where the pool or the wait refuses, or where `count` passes 2^32 - 1
template <typename Key>
static int platform_device_sorted(Key *keys, Key *keys_other, unsigned int *values, unsigned int *values_other,
                                  unsigned long long count)
{
    if (count < 2ULL)
    {
        return 1;
    }
    if (count > 0xFFFFFFFFULL)
    {
        return 0;
    }
    void *counts = EMBED_NULL;
    int ok = platform_device_room_taken((unsigned long long)PLATFORM_DEVICE_SORT_DIGITS * PLATFORM_DEVICE_SORT_RUNS *
                                            EMBED_SIZEOF(unsigned int),
                                        platform_place_g_program_owner, 1, &counts);
    const unsigned long long run = (count + (PLATFORM_DEVICE_SORT_RUNS - 1u)) / PLATFORM_DEVICE_SORT_RUNS;
    const unsigned int blocks = PLATFORM_DEVICE_SORT_RUNS / PLATFORM_DEVICE_SPAN_THREADS;
    Key *from_keys = keys;
    Key *to_keys = keys_other;
    unsigned int *from_values = values;
    unsigned int *to_values = values_other;
    for (unsigned int shift = 0u; (ok != 0) && (shift < (8u * EMBED_SIZEOF(Key))); shift += 8u)
    {
        // the kernels of the width of the key
        if constexpr (EMBED_SIZEOF(Key) == EMBED_SIZEOF(unsigned int))
        {
            PLATFORM_DEVICE_LAUNCH(platform_device_digits_counted_u32_kernel, blocks, PLATFORM_DEVICE_SPAN_THREADS, 0u,
                                   from_keys, count, run, shift, (unsigned int *)counts);
        }
        else
        {
            PLATFORM_DEVICE_LAUNCH(platform_device_digits_counted_u64_kernel, blocks, PLATFORM_DEVICE_SPAN_THREADS, 0u,
                                   from_keys, count, run, shift, (unsigned int *)counts);
        }
        ok =
            platform_device_scanned_u32((const unsigned int *)counts, (unsigned int *)counts,
                                        (unsigned long long)PLATFORM_DEVICE_SORT_DIGITS * PLATFORM_DEVICE_SORT_RUNS, 0);
        if (ok != 0)
        {
            if constexpr (EMBED_SIZEOF(Key) == EMBED_SIZEOF(unsigned int))
            {
                PLATFORM_DEVICE_LAUNCH(platform_device_digits_placed_u32_kernel, blocks, PLATFORM_DEVICE_SPAN_THREADS,
                                       0u, from_keys, from_values, to_keys, to_values, count, run, shift,
                                       (unsigned int *)counts);
            }
            else
            {
                PLATFORM_DEVICE_LAUNCH(platform_device_digits_placed_u64_kernel, blocks, PLATFORM_DEVICE_SPAN_THREADS,
                                       0u, from_keys, from_values, to_keys, to_values, count, run, shift,
                                       (unsigned int *)counts);
            }
        }
        Key *const keys_held = from_keys;
        from_keys = to_keys;
        to_keys = keys_held;
        unsigned int *const values_held = from_values;
        from_values = to_values;
        to_values = values_held;
    }
    ok = ok && platform_device_waited();
    platform_device_given(counts, platform_place_g_program_owner);
    return ok;
}

extern "C" int platform_device_pairs_sorted_u32(unsigned int *keys, unsigned int *keys_other, unsigned int *values,
                                                unsigned int *values_other, unsigned long long count)
{
    return platform_device_sorted<unsigned int>(keys, keys_other, values, values_other, count);
}

extern "C" int platform_device_keys_sorted_u64(unsigned long long *keys, unsigned long long *keys_other,
                                               unsigned long long count)
{
    return platform_device_sorted<unsigned long long>(keys, keys_other, EMBED_NULL, EMBED_NULL, count);
}

extern "C" int platform_device_most_i32(const int *in, int *out, unsigned long long count)
{
    if (count == 0ULL)
    {
        return 0;
    }
    const unsigned long long wanted = (count + (PLATFORM_DEVICE_MOST_THREADS - 1u)) / PLATFORM_DEVICE_MOST_THREADS;
    const unsigned long long tiles = (wanted < PLATFORM_DEVICE_MOST_TILES) ? wanted : PLATFORM_DEVICE_MOST_TILES;
    const unsigned long long tile = (count + (tiles - 1u)) / tiles;
    void *most = EMBED_NULL;
    if (!platform_device_room_taken(tiles * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1, &most))
    {
        return 0;
    }
    // Explicit cast takes a count of tiles at max PLATFORM_DEVICE_MOST_TILES, which an unsigned int holds
    PLATFORM_DEVICE_LAUNCH(platform_device_tiles_most_kernel, (unsigned int)tiles, PLATFORM_DEVICE_MOST_THREADS, 0u, in,
                           (unsigned int *)most, count, tile);
    PLATFORM_DEVICE_LAUNCH(platform_device_most_kernel, 1, 1, 0u, (const unsigned int *)most, tiles, out);
    const int ran = platform_device_waited();
    platform_device_given(most, platform_place_g_program_owner);
    return ran;
}

// the tiles of a walk of `count` words, `threads` words to a tile and at most `most` tiles
static unsigned long long platform_device_tiles(unsigned long long count, unsigned long long threads,
                                                unsigned long long most)
{
    const unsigned long long wanted = (count + (threads - 1ULL)) / threads;
    return (wanted < most) ? wanted : most;
}

extern "C" unsigned long long platform_device_scanned_bytes(unsigned long long count, unsigned long long word_bytes)
{
    // the cell of the sums of the tiles
    const unsigned long long tiles =
        platform_device_tiles(count, PLATFORM_DEVICE_SCAN_THREADS, PLATFORM_DEVICE_SCAN_TILES);
    return (count == 0ULL) ? 0ULL : platform_cell_bytes(tiles * word_bytes);
}

extern "C" unsigned long long platform_device_selected_bytes(unsigned long long count)
{
    // the cell of the places of the bytes, and the prefix sum of the places that runs while the call holds it
    return ((count == 0ULL) || (count > 0xFFFFFFFFULL))
               ? 0ULL
               : (platform_cell_bytes(count * EMBED_SIZEOF(unsigned int)) +
                  platform_device_scanned_bytes(count, EMBED_SIZEOF(unsigned int)));
}

extern "C" unsigned long long platform_device_sorted_bytes(unsigned long long count)
{
    // the cell of the counts of each digit in each run, and the prefix sum of the counts that runs while the call
    // holds it
    const unsigned long long counts = (unsigned long long)PLATFORM_DEVICE_SORT_DIGITS * PLATFORM_DEVICE_SORT_RUNS;
    return ((count < 2ULL) || (count > 0xFFFFFFFFULL))
               ? 0ULL
               : (platform_cell_bytes(counts * EMBED_SIZEOF(unsigned int)) +
                  platform_device_scanned_bytes(counts, EMBED_SIZEOF(unsigned int)));
}

extern "C" unsigned long long platform_device_most_bytes(unsigned long long count)
{
    // the cell of the maximum of each tile
    const unsigned long long tiles =
        platform_device_tiles(count, PLATFORM_DEVICE_MOST_THREADS, PLATFORM_DEVICE_MOST_TILES);
    return (count == 0ULL) ? 0ULL : platform_cell_bytes(tiles * EMBED_SIZEOF(unsigned int));
}

extern "C" int platform_device_counted(int *count)
{
    *count = platform_device_storage_taken() ? 1 : 0;
    return 1;
}

// the bytes of the cell that platform_device_storage_taken takes for the staging region
extern "C" unsigned long long platform_device_stage_held(void)
{
    return PLATFORM_DEVICE_STAGE_WHOLE + PLATFORM_DEVICE_PAGE_BYTES;
}

extern "C" int platform_device_facts_read(PlatformDeviceFacts *facts)
{
    if (!platform_device_probed())
    {
        return 0;
    }
    *facts = s_device_facts;
    return 1;
}

extern "C" int platform_device_free_read(unsigned long long *bytes)
{
    *bytes = 0ULL;
    if (!platform_device_storage_taken())
    {
        return 0;
    }
    const PlatformDeviceAnswer *const answer_host =
        (const PlatformDeviceAnswer *)(const void *)(s_stage + EMBED_SIZEOF(embed_atomic_word));
    PlatformDeviceAnswer *const answer_device =
        (PlatformDeviceAnswer *)(void *)(s_stage_device + EMBED_SIZEOF(embed_atomic_word));
    const PlatformDeviceArrival arrival = platform_device_arrival_next(1u);
    PLATFORM_DEVICE_LAUNCH(platform_device_available_kernel, 1, 1, 0u, answer_device, arrival);
    if (!platform_device_epoch_waited(arrival.epoch))
    {
        return 0;
    }
    *bytes = answer_host->available;
    return 1;
}

// The entry points of the driver that the platform takes, each by the name that the driver exports it under. A status
// of 0 is success
typedef struct
{
    int (*init)(unsigned int);
    int (*device_get)(int *, int);
    int (*context_retain)(void **, int);
    int (*context_released)(int);
    int (*context_set)(void *);
    int (*module_load)(void **, const void *);
    int (*function_get)(void **, void *, const char *);
    int (*module_unload)(void *);
    int (*launch)(void *, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int,
                  unsigned int, void *, void **, void **);
    int (*function_attribute_set)(void *, int, int);
    int (*function_attribute_get)(int *, int, void *);
    int (*blocks_each)(int *, void *, int, embed_word);
    int (*device_attribute)(int *, int, int);
    int (*uuid)(unsigned char *, int);
    int (*luid)(unsigned char *, unsigned int *, int);
    int (*memory_total)(embed_word *, int);
    int (*context_synchronize)(void);
    int (*stream_query)(void *);
    int (*error_name)(int, const char **);
    int (*limit_get)(embed_word *, int);
    int (*limit_set)(int, embed_word);
    int (*memory_allocated)(unsigned long long *, embed_word);
    int (*host_registered)(void *, embed_word, unsigned int);
    int (*host_device_pointer)(unsigned long long *, void *, unsigned int);
    int (*host_unregistered)(void *);
    int (*stream_created)(void **, unsigned int);
    int (*event_created)(void **, unsigned int);
    int (*event_destroyed)(void *);
    int (*event_recorded)(void *, void *);
    int (*event_synchronized)(void *);
    int (*event_queried)(void *);
    int (*stream_event_waited)(void *, void *, unsigned int);
    int (*copied_into_async)(unsigned long long, const void *, embed_word, void *);
    int (*copied_out_async)(void *, unsigned long long, embed_word, void *);
} PlatformDeviceDriver;

// the attributes of the driver that the platform reads and sets, by their values in the interface of the driver
#define PLATFORM_DEVICE_FUNCTION_THREADS_MOST 0
#define PLATFORM_DEVICE_FUNCTION_SHARED 1
#define PLATFORM_DEVICE_FUNCTION_LOCAL 3
#define PLATFORM_DEVICE_FUNCTION_REGISTERS 4
#define PLATFORM_DEVICE_FUNCTION_SHARED_DYNAMIC 8
#define PLATFORM_DEVICE_FUNCTION_CARVEOUT 9
#define PLATFORM_DEVICE_CARVEOUT_SHARED_MOST 100
#define PLATFORM_DEVICE_ATTRIBUTE_SHARED_OPTIN 97
#define PLATFORM_DEVICE_ATTRIBUTE_MAJOR 75
#define PLATFORM_DEVICE_ATTRIBUTE_MINOR 76
#define PLATFORM_DEVICE_LIMIT_STACK 0
#define PLATFORM_DEVICE_HOST_MAPPED 2u

// the driver, its device and 1 once both are open, and the primary context, which the runtime of the pool shares
static PlatformDeviceDriver s_driver;
static int s_driver_device;
static void *s_driver_context;
static int s_driver_open;
// the last status other than 0 that the driver gave a call of a library, or 0
static int s_driver_status;

// the address of the entry point `name` of the driver, or EMBED_NULL
static void *platform_device_entry(void *library, const char *name)
{
    return platform_library_symbol(library, name);
}

// the device let go at the close of the platform, defined after the stream of the copy engines
static void platform_device_closed(void);

// The driver opened by name once, with its entry points taken. The call retains the primary context of the device
// once, and makes it current for the thread that calls. It places the hook of the close at the same time. 1, or 0
// where the driver, an entry point or the room for the hook is not there
static int platform_device_driver_opened(void)
{
    if (s_driver_open == 0)
    {
#if defined(_WIN32)
        void *const library = platform_library_opened("nvcuda.dll");
#else
        void *const library = platform_library_opened("libcuda.so.1");
#endif
        if (library == EMBED_NULL)
        {
            return 0;
        }
        // the address of each entry point is the function that the driver exports under that name, which takes what
        // its member allows. The platform turns an object pointer into a function pointer here and nowhere else
        *(void **)&s_driver.init = platform_device_entry(library, "cuInit");
        *(void **)&s_driver.device_get = platform_device_entry(library, "cuDeviceGet");
        *(void **)&s_driver.context_retain = platform_device_entry(library, "cuDevicePrimaryCtxRetain");
        *(void **)&s_driver.context_released = platform_device_entry(library, "cuDevicePrimaryCtxRelease_v2");
        *(void **)&s_driver.context_set = platform_device_entry(library, "cuCtxSetCurrent");
        *(void **)&s_driver.module_load = platform_device_entry(library, "cuModuleLoadData");
        *(void **)&s_driver.function_get = platform_device_entry(library, "cuModuleGetFunction");
        *(void **)&s_driver.module_unload = platform_device_entry(library, "cuModuleUnload");
        *(void **)&s_driver.launch = platform_device_entry(library, "cuLaunchKernel");
        *(void **)&s_driver.function_attribute_set = platform_device_entry(library, "cuFuncSetAttribute");
        *(void **)&s_driver.function_attribute_get = platform_device_entry(library, "cuFuncGetAttribute");
        *(void **)&s_driver.blocks_each = platform_device_entry(library, "cuOccupancyMaxActiveBlocksPerMultiprocessor");
        *(void **)&s_driver.device_attribute = platform_device_entry(library, "cuDeviceGetAttribute");
        *(void **)&s_driver.uuid = platform_device_entry(library, "cuDeviceGetUuid_v2");
        *(void **)&s_driver.luid = platform_device_entry(library, "cuDeviceGetLuid");
        *(void **)&s_driver.memory_total = platform_device_entry(library, "cuDeviceTotalMem_v2");
        *(void **)&s_driver.context_synchronize = platform_device_entry(library, "cuCtxSynchronize");
        *(void **)&s_driver.error_name = platform_device_entry(library, "cuGetErrorName");
        *(void **)&s_driver.stream_query = platform_device_entry(library, "cuStreamQuery");
        *(void **)&s_driver.limit_get = platform_device_entry(library, "cuCtxGetLimit");
        *(void **)&s_driver.limit_set = platform_device_entry(library, "cuCtxSetLimit");
        *(void **)&s_driver.memory_allocated = platform_device_entry(library, "cuMemAlloc_v2");
        *(void **)&s_driver.host_registered = platform_device_entry(library, "cuMemHostRegister_v2");
        *(void **)&s_driver.host_device_pointer = platform_device_entry(library, "cuMemHostGetDevicePointer_v2");
        *(void **)&s_driver.host_unregistered = platform_device_entry(library, "cuMemHostUnregister");
        *(void **)&s_driver.stream_created = platform_device_entry(library, "cuStreamCreate");
        *(void **)&s_driver.event_created = platform_device_entry(library, "cuEventCreate");
        *(void **)&s_driver.event_destroyed = platform_device_entry(library, "cuEventDestroy_v2");
        *(void **)&s_driver.event_recorded = platform_device_entry(library, "cuEventRecord");
        *(void **)&s_driver.event_synchronized = platform_device_entry(library, "cuEventSynchronize");
        *(void **)&s_driver.event_queried = platform_device_entry(library, "cuEventQuery");
        *(void **)&s_driver.stream_event_waited = platform_device_entry(library, "cuStreamWaitEvent");
        *(void **)&s_driver.copied_into_async = platform_device_entry(library, "cuMemcpyHtoDAsync_v2");
        *(void **)&s_driver.copied_out_async = platform_device_entry(library, "cuMemcpyDtoHAsync_v2");
        const int taken = (s_driver.init != EMBED_NULL) & (s_driver.device_get != EMBED_NULL) &
                          (s_driver.context_retain != EMBED_NULL) & (s_driver.context_released != EMBED_NULL) &
                          (s_driver.context_set != EMBED_NULL) & (s_driver.module_load != EMBED_NULL) &
                          (s_driver.function_get != EMBED_NULL) & (s_driver.module_unload != EMBED_NULL) &
                          (s_driver.launch != EMBED_NULL) & (s_driver.function_attribute_set != EMBED_NULL) &
                          (s_driver.function_attribute_get != EMBED_NULL) & (s_driver.blocks_each != EMBED_NULL) &
                          (s_driver.device_attribute != EMBED_NULL) & (s_driver.uuid != EMBED_NULL) &
                          (s_driver.luid != EMBED_NULL) & (s_driver.memory_total != EMBED_NULL) &
                          (s_driver.context_synchronize != EMBED_NULL) & (s_driver.error_name != EMBED_NULL) &
                          (s_driver.stream_query != EMBED_NULL) & (s_driver.limit_get != EMBED_NULL) &
                          (s_driver.limit_set != EMBED_NULL) & (s_driver.memory_allocated != EMBED_NULL) &
                          (s_driver.host_registered != EMBED_NULL) & (s_driver.host_device_pointer != EMBED_NULL) &
                          (s_driver.host_unregistered != EMBED_NULL) & (s_driver.stream_created != EMBED_NULL) &
                          (s_driver.event_created != EMBED_NULL) & (s_driver.event_destroyed != EMBED_NULL) &
                          (s_driver.event_recorded != EMBED_NULL) & (s_driver.event_synchronized != EMBED_NULL) &
                          (s_driver.event_queried != EMBED_NULL) & (s_driver.stream_event_waited != EMBED_NULL) &
                          (s_driver.copied_into_async != EMBED_NULL) & (s_driver.copied_out_async != EMBED_NULL);
        if (!taken || (s_driver.init(0u) != 0) || (s_driver.device_get(&s_driver_device, 0) != 0) ||
            (s_driver.context_retain(&s_driver_context, s_driver_device) != 0))
        {
            platform_device_noted("the driver is not there, or it refused the primary context of device ", 0ULL, "\n");
            return 0;
        }
        // The device lets go of the context at the close, before the pool of the host gives its pages back. Without
        // the hook, a page that the device maps goes back to the system while the driver holds it. The device then
        // stays closed
        if (!platform_at_close(platform_device_closed))
        {
            (void)s_driver.context_released(s_driver_device);
            s_driver_context = EMBED_NULL;
            platform_device_noted("the close has no room for the hook of the device, which stays closed: ",
                                  (unsigned long long)PLATFORM_CLOSE_HOOKS, " hooks\n");
            return 0;
        }
        s_driver_open = 1;
    }
    return s_driver.context_set(s_driver_context) == 0;
}

// 1 once the platform tried to load the cubin of the program, and the module of the driver that it loaded
static int s_program_tried;
static void *s_program_module;

// The count of the openings of the device so far. The close adds 1, because it destroys the module and every kernel in
// it. A handle that an earlier opening found is then not used
static unsigned long long s_program_opening;

// The cubin beside the module that holds the platform, loaded once: <stem>.sm_<major><minor>.cubin. The stem is the
// path of the module, past its extension where it has one. The architecture is that of the device, which the driver
// gives. A cell of the temporary tier holds its bytes until the driver takes them. 1, or 0 where the file or
// the load is not there, which the call notes
static int platform_device_program_loaded(void)
{
    if (s_program_tried == 0)
    {
        s_program_tried = 1;
        char path[PLATFORM_PATH_BYTES];
        const embed_word length = platform_module_path(path, EMBED_SIZEOF(path) - 8u);
        const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
        const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
        const char *const folder = (back > slash) ? back : slash;
        const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '.');
        // Explicit cast takes the place of the extension, past the folder, as the end of the stem
        const embed_word stem =
            ((dot != EMBED_NULL) && ((folder == EMBED_NULL) || (dot > folder))) ? (embed_word)(dot - path) : length;
        int major = 0;
        int minor = 0;
        const int known = (s_driver.device_attribute(&major, PLATFORM_DEVICE_ATTRIBUTE_MAJOR, s_driver_device) == 0) &&
                          (s_driver.device_attribute(&minor, PLATFORM_DEVICE_ATTRIBUTE_MINOR, s_driver_device) == 0);
        VerbaLinea line = mmgr_line_over(path + stem, EMBED_SIZEOF(path) - stem);
        mmgr_line_put(&line, ".sm_");
        mmgr_line_decimal_signed(&line, major);
        mmgr_line_decimal_signed(&line, minor);
        mmgr_line_put(&line, ".cubin");
        const int named = known && (mmgr_line_finish(&line) != 0u) && mmgr_line_ok(&line);
        PlatformFile *const file = ((length != 0u) && named) ? platform_file_open(path, "rb") : EMBED_NULL;
        const long long size = ((file != EMBED_NULL) && (platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_END) == 0))
                                   ? platform_file_tell(file)
                                   : -1LL;
        // Explicit casts take the size of the file, which a cell counts
        void *const image = (size > 0LL) ? platform_cell_taken((unsigned long long)size, platform_place_g_program_owner,
                                                               PLATFORM_TIER_TEMPORARY)
                                         : EMBED_NULL;
        const int read = (image != EMBED_NULL) && (platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_START) == 0) &&
                         (platform_file_read_items(image, 1u, (embed_word)size, file) == (embed_word)size);
        if (file != EMBED_NULL)
        {
            (void)platform_file_close(file);
        }
        const int loaded = read && platform_device_status_recorded(s_driver.module_load(&s_program_module, image));
        platform_cell_released(image, platform_place_g_program_owner);
        if (!loaded)
        {
            s_program_module = EMBED_NULL;
            platform_device_noted("the cubin beside the program is not there, or the driver refused it, status ",
                                  (unsigned long long)s_driver_status, "\n");
        }
    }
    return s_program_module != EMBED_NULL;
}

extern "C" int platform_device_kernel_launched(PlatformDeviceKernelHandle *handle, PlatformDeviceDims blocks,
                                               PlatformDeviceDims threads, unsigned int shared_bytes, void **args)
{
    if (!platform_device_driver_opened() || !platform_device_program_loaded())
    {
        s_launch_refused = 1;
        return 0;
    }
    if (((handle->kernel == EMBED_NULL) || (handle->opening != s_program_opening)) &&
        !platform_device_status_recorded(s_driver.function_get(&handle->kernel, s_program_module, handle->name)))
    {
        handle->kernel = EMBED_NULL;
        s_launch_refused = 1;
        return 0;
    }
    handle->opening = s_program_opening;
    const int launched = platform_device_status_recorded(s_driver.launch(handle->kernel, blocks.x, blocks.y, blocks.z,
                                                                         threads.x, threads.y, threads.z, shared_bytes,
                                                                         EMBED_NULL, args, EMBED_NULL));
    s_launch_refused = s_launch_refused || !launched;
    return launched;
}

// The pool of the device taken, then the primary context made current for the thread that calls. 1, or 0 where the
// driver or the pool is not there
static int platform_device_driver(void)
{
    return platform_device_storage_taken() && platform_device_driver_opened();
}

// The bytes of the stack of each thread of the device into `*bytes`. 1, or 0 where the driver refuses
static int platform_device_stack_read(unsigned long long *bytes)
{
    embed_word stack = 0u;
    const int read = s_driver.limit_get(&stack, PLATFORM_DEVICE_LIMIT_STACK) == 0;
    *bytes = read ? (unsigned long long)stack : 0ULL;
    return read;
}

// The stack of each thread of the device set to `bytes`. 1, or 0 where the driver refuses
static int platform_device_stack_set(unsigned long long bytes)
{
    // Explicit cast takes the bytes of a stack, which an embed_word counts
    return s_driver.limit_set(PLATFORM_DEVICE_LIMIT_STACK, (embed_word)bytes) == 0;
}

// `bytes` of the memory of the device at `*memory`. 1, or 0 where the driver refuses
static int platform_device_memory_taken(unsigned long long bytes, void **memory)
{
    unsigned long long address = 0ULL;
    // Explicit casts take the count of bytes in memory, which an embed_word counts. They take the address of the device
    // as an address of the program, which the unified address space shares
    const int taken = s_driver.memory_allocated(&address, (embed_word)bytes) == 0;
    *memory = taken ? (void *)address : EMBED_NULL;
    return taken;
}

// `bytes` of the host at `host` mapped for the device, and their address on the device at `*device`. 1, or 0 where
// the driver refuses. A refusal of the address undoes the register. Thus a refusal leaves no part of the map
static int platform_device_host_mapped(void *host, unsigned long long bytes, void **device)
{
    unsigned long long address = 0ULL;
    // Explicit cast takes the count of bytes, which an embed_word counts
    const int registered = s_driver.host_registered(host, (embed_word)bytes, PLATFORM_DEVICE_HOST_MAPPED) == 0;
    const int mapped = registered && (s_driver.host_device_pointer(&address, host, 0u) == 0);
    // no kernel has the address of the region. Thus the device does not write it
    if (registered && !mapped)
    {
        // a page that the driver keeps registered stays with the process
        if (s_driver.host_unregistered(host) != 0)
        {
            platform_pool_pages_kept();
        }
    }
    // Explicit cast takes the address of the device as an address of the program, which the unified address space
    // shares
    *device = mapped ? (void *)address : EMBED_NULL;
    return mapped;
}

// The flags of a stream that does not wait for the stream of the launches, and of an event with no time
#define PLATFORM_DEVICE_STREAM_NON_BLOCKING 1u
#define PLATFORM_DEVICE_EVENT_NO_TIME 2u

// The stream of the copy engines, apart from the stream of the launches. 0 until the first carry makes it, 1 once it
// is there, and -1 where the driver refused it
static void *s_carry_stream;
static int s_carry_stream_state;

// The two marks of a crossing: the end of the launches before it, and the end of its carry. The stream makes them
static PlatformDeviceMark s_crossing_after;
static PlatformDeviceMark s_crossing_done;

// 1 where the pool is there and the stream of the copy engines and the marks of a crossing are there, which the first
// call makes
static int platform_device_carry_stream_made(void)
{
    if (!platform_device_storage_taken())
    {
        return 0;
    }
    if (s_carry_stream_state == 0)
    {
        s_carry_stream_state = ((s_driver.stream_created(&s_carry_stream, PLATFORM_DEVICE_STREAM_NON_BLOCKING) == 0) &&
                                (s_driver.event_created(&s_crossing_after.event, PLATFORM_DEVICE_EVENT_NO_TIME) == 0) &&
                                (s_driver.event_created(&s_crossing_done.event, PLATFORM_DEVICE_EVENT_NO_TIME) == 0))
                                   ? 1
                                   : -1;
    }
    return s_carry_stream_state == 1;
}

extern "C" int platform_device_host_pinned(void *host, unsigned long long bytes)
{
    // Explicit cast takes the count of bytes, which an embed_word counts
    return platform_device_storage_taken() && (s_driver.host_registered(host, (embed_word)bytes, 0u) == 0);
}

// `host` unpinned, or unmapped, after the wait for every stream of the context. A wait that gives an error does not
// show that the work ended. The pin then stays, and so do the pages of the pool. The pages stay also where the driver
// refuses the unpin. The return is 1 where the driver took the pin back, else 0 with a note
static int platform_device_host_let_go(void *host)
{
    const int waited = s_driver.context_synchronize();
    const int refused = (waited == 0) ? s_driver.host_unregistered(host) : waited;
    if (refused != 0)
    {
        platform_pool_pages_kept();
        // Explicit cast takes a status of the driver, which is 0 or more
        platform_device_noted("the driver keeps pinned pages, and the pool keeps them too, status ",
                              (unsigned long long)refused, "\n");
    }
    return refused == 0;
}

// The copy engines and the kernels can still write the pinned pages. Thus the call waits for every stream of the
// context before it unpins them. A page that the driver unpins goes back to the system, which can give it to its own
// heap
extern "C" int platform_device_host_unpinned(void *host)
{
    if (!platform_device_storage_taken())
    {
        return 0;
    }
    return platform_device_host_let_go(host);
}

// The hook of the close. platform_close runs it before the pool of the host gives its pages back. The staging region
// lies in that pool, and the device maps it. The stamps and the done words of each launch go into it.
//
// A launch that no call waits for can still run at the close, as the give of a cell does. A launch past its bound can
// also still run, and the fence after it then writes the region. Thus the call waits for every stream of the context
// first. It then unregisters the region, because the pool frees those pages next. Where the wait or the unregister
// fails, the pool keeps its pages until the process ends (platform_device_host_let_go).
//
// The call then releases the primary context. The driver destroys the context with its last reference.
//
// Every handle of the driver that the device kept then goes back to 0. A take after the close opens the driver again
static void platform_device_closed(void)
{
    if (s_driver_open != 0)
    {
        (void)s_driver.context_set(s_driver_context);
        if (s_stage != EMBED_NULL)
        {
            (void)platform_device_host_let_go(s_stage);
        }
        (void)s_driver.context_released(s_driver_device);
    }
    s_driver_open = 0;
    s_driver_context = EMBED_NULL;
    // the next open maps a new staging region, which the probe does
    s_device_probed = 0;
    s_device_storage_taken = 0;
    s_device_pool_memory = EMBED_NULL;
    s_device_pool_bytes = 0ULL;
    s_stage_cell = EMBED_NULL;
    s_stage = EMBED_NULL;
    s_stage_device = EMBED_NULL;
    s_arrivals = 0ULL;
    s_epoch = 0ULL;
    s_program_tried = 0;
    s_program_module = EMBED_NULL;
    s_program_opening += 1ULL;
    s_launch_refused = 0;
    s_carry_stream = EMBED_NULL;
    s_carry_stream_state = 0;
    s_crossing_after.event = EMBED_NULL;
    s_crossing_done.event = EMBED_NULL;
}

extern "C" int platform_device_mark_begun(PlatformDeviceMark *mark)
{
    mark->event = EMBED_NULL;
    return platform_device_storage_taken() &&
           (s_driver.event_created(&mark->event, PLATFORM_DEVICE_EVENT_NO_TIME) == 0);
}

extern "C" void platform_device_mark_ended(PlatformDeviceMark *mark)
{
    if (mark->event != EMBED_NULL)
    {
        (void)s_driver.event_destroyed(mark->event);
        mark->event = EMBED_NULL;
    }
}

extern "C" int platform_device_marked(PlatformDeviceMark *mark)
{
    return (mark->event != EMBED_NULL) && (s_driver.event_recorded(mark->event, EMBED_NULL) == 0);
}

extern "C" int platform_device_mark_ordered(const PlatformDeviceMark *mark)
{
    return (mark->event != EMBED_NULL) && (s_driver.stream_event_waited(EMBED_NULL, mark->event, 0u) == 0);
}

extern "C" int platform_device_mark_waited(const PlatformDeviceMark *mark)
{
    return (mark->event != EMBED_NULL) && (s_driver.event_synchronized(mark->event) == 0);
}

// The stream of the copy engines waits for `after` where it is not EMBED_NULL. `done` marks the end of the copy that
// the caller puts on the stream next
static int platform_device_carry_ordered(const PlatformDeviceMark *after)
{
    return platform_device_carry_stream_made() &&
           ((after == EMBED_NULL) ||
            ((after->event != EMBED_NULL) && (s_driver.stream_event_waited(s_carry_stream, after->event, 0u) == 0)));
}

extern "C" int platform_device_carried_into(void *into, const void *bytes, unsigned long long count,
                                            const PlatformDeviceMark *after, PlatformDeviceMark *done)
{
    // Explicit casts take the address of the device as an integer of the driver, which the unified address space
    // shares. They take the count of bytes as an embed_word
    return platform_device_carry_ordered(after) && (done->event != EMBED_NULL) &&
           (s_driver.copied_into_async((unsigned long long)into, bytes, (embed_word)count, s_carry_stream) == 0) &&
           (s_driver.event_recorded(done->event, s_carry_stream) == 0);
}

extern "C" int platform_device_carried_out(void *bytes, const void *from, unsigned long long count,
                                           const PlatformDeviceMark *after, PlatformDeviceMark *done)
{
    // Explicit casts take the address of the device as an integer of the driver, which the unified address space
    // shares. They take the count of bytes as an embed_word
    return platform_device_carry_ordered(after) && (done->event != EMBED_NULL) &&
           (s_driver.copied_out_async(bytes, (unsigned long long)from, (embed_word)count, s_carry_stream) == 0) &&
           (s_driver.event_recorded(done->event, s_carry_stream) == 0);
}

// the status of the driver for a mark that it did not reach yet
#define PLATFORM_DEVICE_NOT_READY 600

// The wait of the host for the mark `done` of a carry: the mark queried until the driver reached it, with a pause
// between two queries. 1, or 0 where the wait passes the bound of platform_device_epoch_waited first or the driver
// gives an error, which the call notes
static int platform_device_carry_waited(const PlatformDeviceMark *done)
{
    const unsigned long long bound_ns = (device_wait_ns() != 0ULL) ? device_wait_ns() : PLATFORM_DEVICE_WAIT_NS;
    embed_atomic_word *const word = platform_device_done_host();
    EmbedTurnstileBackoff backoff;
    EMBED_CALL(embed_turnstile_backoff_begin, EmbedTurnstileBackoffBeginCfg, &backoff);
    for (;;)
    {
        const int status = s_driver.event_queried(done->event);
        if (status == 0)
        {
            return 1;
        }
        if (status != PLATFORM_DEVICE_NOT_READY)
        {
            (void)platform_device_status_recorded(status);
            // Explicit cast takes the status of the driver, which is not negative, as the count of the note
            platform_device_noted("the copy engines ended a crossing with the error ", (unsigned long long)status,
                                  "\n");
            return 0;
        }
        // Explicit cast takes the difference modulo the word, which is correct across a roll of the clock
        if ((unsigned long long)(embed_word)(embed_clock_ns() - backoff.start_ns) >= bound_ns)
        {
            platform_device_noted("the copy engines did not end a crossing within ", bound_ns,
                                  " ns; a kernel before it failed, or a program that waits longer defines "
                                  "device_wait_ns\n");
            return 0;
        }
        // the pause alone: the driver reaches the mark with no change of the word
        EMBED_CALL(embed_turnstile_backoff_step, EmbedTurnstileBackoffStepCfg, word,
                   EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, word), 0u, &backoff, EMBED_FALSE);
    }
}

// A crossing on the copy engines. The carry starts after every launch before the call, and the host waits for its end.
// The caller can then reuse the bytes of the host, and each launch after the call reads the bytes that it carried in.
//
// The bytes go through the round of the staging region, a piece at a time. The copy engines never have the address of
// the caller's bytes. The region stays registered until the close of the device.
//
// A carry that failed can still run on the copy engines, and it then uses the round. The next crossing uses the round
// again. Thus the call waits for every stream of the context before it refuses.
static int platform_device_crossing_carried(int into, void *host, void *device, unsigned long long count)
{
    if (!platform_device_carry_stream_made())
    {
        return 0;
    }
    if (count == 0ULL)
    {
        return 1;
    }
    unsigned char *const round = s_stage + PLATFORM_DEVICE_ROUND_PLACE;
    // Explicit casts take the bytes of the host and of the device as bytes, for the place of each piece
    unsigned char *const host_bytes = (unsigned char *)host;
    unsigned char *const device_bytes = (unsigned char *)device;
    int crossed = platform_device_marked(&s_crossing_after);
    for (unsigned long long at = 0ULL; (crossed != 0) && (at < count); at += PLATFORM_DEVICE_ROUND_BYTES)
    {
        const unsigned long long left = count - at;
        const unsigned long long piece = (left < PLATFORM_DEVICE_ROUND_BYTES) ? left : PLATFORM_DEVICE_ROUND_BYTES;
        if (into != 0)
        {
            // Explicit cast takes the bytes of the piece, which the round bounds, as an embed_word
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = round, .src = host_bytes + at, .bytes = (embed_word)piece);
        }
        const int carried =
            (into != 0)
                ? platform_device_carried_into(device_bytes + at, round, piece, &s_crossing_after, &s_crossing_done)
                : platform_device_carried_out(round, device_bytes + at, piece, &s_crossing_after, &s_crossing_done);
        crossed = carried && platform_device_carry_waited(&s_crossing_done);
        if ((into == 0) && (crossed != 0))
        {
            // Explicit cast takes the bytes of the piece, which the round bounds, as an embed_word
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = host_bytes + at, .src = round, .bytes = (embed_word)piece);
        }
    }
    if (!crossed)
    {
        // a context with an error holds no work that runs. Thus the refusal is safe also where the wait gives the error
        (void)s_driver.context_synchronize();
    }
    return crossed;
}

// The versions of the toolkit of the build, which name the libraries of its compiler and its linker
#define PLATFORM_DEVICE_TOOLKIT_MAJOR __CUDACC_VER_MAJOR__
#define PLATFORM_DEVICE_TOOLKIT_MINOR __CUDACC_VER_MINOR__

static PlatformDeviceCompiler s_compiler;
static int s_compiler_tried;
static int s_compiler_open;

static PlatformDeviceLinker s_linker;
static int s_linker_tried;
static int s_linker_open;

// The library `stem` of the toolkit of the build opened by name: <stem>64_<major>0_0.dll on Windows, else
// lib<stem>.so.<major>, then lib<stem>.so. The handle, or EMBED_NULL
static void *platform_device_toolkit_opened(const char *windows_stem, const char *stem)
{
    char name[64];
    VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
#if defined(_WIN32)
    mmgr_line_put(&line, windows_stem);
    mmgr_line_decimal_signed(&line, PLATFORM_DEVICE_TOOLKIT_MAJOR);
    mmgr_line_put(&line, "0_0.dll");
    (void)mmgr_line_finish(&line);
    return platform_library_opened(name);
#else
    (void)windows_stem;
    mmgr_line_put(&line, "lib");
    mmgr_line_put(&line, stem);
    mmgr_line_put(&line, ".so.");
    mmgr_line_decimal_signed(&line, PLATFORM_DEVICE_TOOLKIT_MAJOR);
    (void)mmgr_line_finish(&line);
    void *const library = platform_library_opened(name);
    if (library != EMBED_NULL)
    {
        return library;
    }
    VerbaLinea bare = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&bare, "lib");
    mmgr_line_put(&bare, stem);
    mmgr_line_put(&bare, ".so");
    (void)mmgr_line_finish(&bare);
    return platform_library_opened(name);
#endif
}

extern "C" const PlatformDeviceCompiler *platform_device_compiler_opened(void)
{
    if (s_compiler_tried == 0)
    {
        s_compiler_tried = 1;
        void *const library = platform_device_toolkit_opened("nvrtc64_", "nvrtc");
        if (library == EMBED_NULL)
        {
            platform_device_noted("the compiler of the device, NVRTC, is not there ", 0ULL, "\n");
            return EMBED_NULL;
        }
        int (*version)(int *, int *) = EMBED_NULL;
        // the address of each entry point is the function that NVRTC exports under that name, which takes what its
        // member allows. The platform turns an object pointer into a function pointer here and nowhere else
        *(void **)&version = platform_device_entry(library, "nvrtcVersion");
        *(void **)&s_compiler.create = platform_device_entry(library, "nvrtcCreateProgram");
        *(void **)&s_compiler.compile = platform_device_entry(library, "nvrtcCompileProgram");
        *(void **)&s_compiler.cubin_size = platform_device_entry(library, "nvrtcGetCUBINSize");
        *(void **)&s_compiler.cubin = platform_device_entry(library, "nvrtcGetCUBIN");
        *(void **)&s_compiler.ltoir_size = platform_device_entry(library, "nvrtcGetLTOIRSize");
        *(void **)&s_compiler.ltoir = platform_device_entry(library, "nvrtcGetLTOIR");
        *(void **)&s_compiler.ptx_size = platform_device_entry(library, "nvrtcGetPTXSize");
        *(void **)&s_compiler.ptx = platform_device_entry(library, "nvrtcGetPTX");
        *(void **)&s_compiler.log_size = platform_device_entry(library, "nvrtcGetProgramLogSize");
        *(void **)&s_compiler.log = platform_device_entry(library, "nvrtcGetProgramLog");
        *(void **)&s_compiler.destroy = platform_device_entry(library, "nvrtcDestroyProgram");
        s_compiler_open = (version != EMBED_NULL) && (s_compiler.create != EMBED_NULL) &&
                          (s_compiler.compile != EMBED_NULL) && (s_compiler.cubin_size != EMBED_NULL) &&
                          (s_compiler.cubin != EMBED_NULL) && (s_compiler.ltoir_size != EMBED_NULL) &&
                          (s_compiler.ltoir != EMBED_NULL) && (s_compiler.log_size != EMBED_NULL) &&
                          (s_compiler.log != EMBED_NULL) && (s_compiler.destroy != EMBED_NULL) &&
                          (version(&s_compiler.major, &s_compiler.minor) == PLATFORM_DEVICE_COMPILER_DONE);
    }
    return (s_compiler_open != 0) ? &s_compiler : EMBED_NULL;
}

// the address of one call of nvJitLink by its versioned name, __nvJitLink<call>_<major>_<minor> of the toolkit of the
// build, or EMBED_NULL
static void *platform_device_linker_entry(void *library, const char *call)
{
    char name[64];
    VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&line, "__nvJitLink");
    mmgr_line_put(&line, call);
    mmgr_line_put(&line, "_");
    mmgr_line_decimal_signed(&line, PLATFORM_DEVICE_TOOLKIT_MAJOR);
    mmgr_line_put(&line, "_");
    mmgr_line_decimal_signed(&line, PLATFORM_DEVICE_TOOLKIT_MINOR);
    (void)mmgr_line_finish(&line);
    return platform_device_entry(library, name);
}

extern "C" const PlatformDeviceLinker *platform_device_linker_opened(void)
{
    if (s_linker_tried == 0)
    {
        s_linker_tried = 1;
        void *const library = platform_device_toolkit_opened("nvJitLink_", "nvJitLink");
        if (library == EMBED_NULL)
        {
            platform_device_noted("the linker of the device, nvJitLink, is not there ", 0ULL, "\n");
            return EMBED_NULL;
        }
        // the address of each entry point is the function that nvJitLink exports under that name, which takes what
        // its member allows. The platform turns an object pointer into a function pointer here and nowhere else
        *(void **)&s_linker.create = platform_device_linker_entry(library, "Create");
        *(void **)&s_linker.add = platform_device_linker_entry(library, "AddData");
        *(void **)&s_linker.complete = platform_device_linker_entry(library, "Complete");
        *(void **)&s_linker.cubin_size = platform_device_linker_entry(library, "GetLinkedCubinSize");
        *(void **)&s_linker.cubin = platform_device_linker_entry(library, "GetLinkedCubin");
        *(void **)&s_linker.log_size = platform_device_linker_entry(library, "GetErrorLogSize");
        *(void **)&s_linker.log = platform_device_linker_entry(library, "GetErrorLog");
        *(void **)&s_linker.destroy = platform_device_linker_entry(library, "Destroy");
        s_linker_open = (s_linker.create != EMBED_NULL) && (s_linker.add != EMBED_NULL) &&
                        (s_linker.complete != EMBED_NULL) && (s_linker.cubin_size != EMBED_NULL) &&
                        (s_linker.cubin != EMBED_NULL) && (s_linker.log_size != EMBED_NULL) &&
                        (s_linker.log != EMBED_NULL) && (s_linker.destroy != EMBED_NULL);
    }
    return (s_linker_open != 0) ? &s_linker : EMBED_NULL;
}

// the `parts` texts at `part` end to end into `folder` of `bytes`: 1, or 0 where they do not fit
static int platform_device_folder_joined(char *folder, embed_word bytes, const char *const *part, unsigned int parts)
{
    VerbaLinea line = mmgr_line_over(folder, bytes);
    for (unsigned int at = 0u; at < parts; at += 1u)
    {
        mmgr_line_put(&line, part[at]);
    }
    return (mmgr_line_finish(&line) != 0u) && (mmgr_line_ok(&line) != 0);
}

extern "C" int platform_device_cache_folder(char *folder, embed_word bytes)
{
    char named[PLATFORM_ENVIRONMENT_BYTES];
    if ((platform_environment("CYCLE_CACHE", named, EMBED_SIZEOF(named)) != 0ULL) && (named[0] != '\0'))
    {
        const char *const parts[1] = {named};
        return platform_device_folder_joined(folder, bytes, parts, 1u);
    }
#if defined(_WIN32)
    char local[PLATFORM_ENVIRONMENT_BYTES];
    if (platform_environment("LOCALAPPDATA", local, EMBED_SIZEOF(local)) == 0ULL)
    {
        return 0;
    }
    const char *const parts[2] = {local, "\\cycle"};
    return platform_device_folder_joined(folder, bytes, parts, 2u);
#else
    char cache[PLATFORM_ENVIRONMENT_BYTES];
    if ((platform_environment("XDG_CACHE_HOME", cache, EMBED_SIZEOF(cache)) != 0ULL) && (cache[0] != '\0'))
    {
        const char *const parts[2] = {cache, "/cycle"};
        return platform_device_folder_joined(folder, bytes, parts, 2u);
    }
    char home[PLATFORM_ENVIRONMENT_BYTES];
    if (platform_environment("HOME", home, EMBED_SIZEOF(home)) == 0ULL)
    {
        return 0;
    }
    const char *const above[2] = {home, "/.cache"};
    if (platform_device_folder_joined(folder, bytes, above, 2u) != 0)
    {
        (void)platform_folder_made(folder);
    }
    const char *const parts[2] = {home, "/.cache/cycle"};
    return platform_device_folder_joined(folder, bytes, parts, 2u);
#endif
}

// the head of a file of the cache, before the bytes of its source, the count of them and the image
static const char s_platform_device_cache_magic[] = "cycle image 2\n";

// The file of the cache of a source of `length` bytes into `path` of `bytes`, in the folder `folder`. Its name is the
// FNV-1a of the source in hex, and the name need not be unique. Each byte of the source is a step of the hash
static void platform_device_image_path(const char *folder, const char *source, unsigned long long length, char *path,
                                       embed_word bytes)
{
    unsigned long long hash = 0xCBF29CE484222325ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        // the call reads a source byte as its unsigned value
        hash = (hash ^ (unsigned long long)(unsigned char)source[at]) * 0x100000001B3ULL;
    }
    VerbaLinea line = mmgr_line_over(path, bytes);
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, platform_separator());
    mmgr_line_hex(&line, hash, 16u);
    mmgr_line_put(&line, ".image");
    (void)mmgr_line_finish(&line);
}

extern "C" int platform_device_image_found(const char *source, unsigned long long length, unsigned char **image,
                                           unsigned long long *count)
{
    *image = EMBED_NULL;
    *count = 0ULL;
    char folder[PLATFORM_PATH_BYTES];
    char path[PLATFORM_PATH_BYTES];
    if (platform_device_cache_folder(folder, EMBED_SIZEOF(folder)) == 0)
    {
        return 0;
    }
    platform_device_image_path(folder, source, length, path, EMBED_SIZEOF(path));
    // the file read whole into a cell of the temporary tier, as platform_device_program_loaded reads the cubin
    PlatformFile *const file = platform_file_open(path, "rb");
    const long long size = ((file != EMBED_NULL) && (platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_END) == 0))
                               ? platform_file_tell(file)
                               : -1LL;
    // Explicit casts take the size of the file, which a cell counts
    unsigned char *const bytes =
        (size > 0LL) ? (unsigned char *)platform_cell_taken((unsigned long long)size + 1ULL,
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                     : EMBED_NULL;
    const int read = (bytes != EMBED_NULL) && (platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_START) == 0) &&
                     (platform_file_read_items(bytes, 1u, (embed_word)size, file) == (embed_word)size);
    if (file != EMBED_NULL)
    {
        (void)platform_file_close(file);
    }
    const unsigned long long whole = read ? (unsigned long long)size : 0ULL;
    const unsigned long long magic = EMBED_SIZEOF(s_platform_device_cache_magic) - 1u;
    const unsigned long long head = magic + EMBED_SIZEOF(unsigned long long);
    unsigned long long stored = 0ULL;
    if (whole >= head)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &stored, .src = bytes + magic, .bytes = EMBED_SIZEOF(stored));
    }
    const int same =
        (whole >= head) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = s_platform_device_cache_magic,
                    .bytes = (embed_word)magic) == 0) &&
        (stored == length) && ((whole - head) > stored) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes + head, .other = source, .bytes = (embed_word)length) == 0);
    if (!same)
    {
        platform_cell_released(bytes, platform_place_g_program_owner);
        return 0;
    }
    // the image moved down to the start of the cell, a byte 0 after it
    const unsigned long long image_bytes = whole - (head + stored);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = bytes, .src = bytes + head + stored,
               .bytes = (embed_word)image_bytes);
    bytes[image_bytes] = 0u;
    *image = bytes;
    *count = image_bytes;
    return 1;
}

extern "C" void platform_device_image_kept(const char *source, unsigned long long length, const void *image,
                                           unsigned long long count)
{
    char folder[PLATFORM_PATH_BYTES];
    char path[PLATFORM_PATH_BYTES];
    if (platform_device_cache_folder(folder, EMBED_SIZEOF(folder)) == 0)
    {
        return;
    }
    (void)platform_folder_made(folder);
    platform_device_image_path(folder, source, length, path, EMBED_SIZEOF(path));
    // a process id of the system is positive and fits an int
    const int process = (int)platform_process_id();
    char partial[PLATFORM_PATH_BYTES];
    {
        VerbaLinea buffer_line = mmgr_line_over(partial, EMBED_SIZEOF(partial));
        mmgr_line_put(&buffer_line, path);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_decimal_signed(&buffer_line, process);
        mmgr_line_put(&buffer_line, ".partial");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const file = platform_file_open(partial, "wb");
    if (file == EMBED_NULL)
    {
        return;
    }
    const embed_word magic = EMBED_SIZEOF(s_platform_device_cache_magic) - 1u;
    const int written = (platform_file_write_items(s_platform_device_cache_magic, 1u, magic, file) == magic) &&
                        (platform_file_write_items(&length, EMBED_SIZEOF(length), 1u, file) == 1u) &&
                        (platform_file_write_items(source, 1u, (embed_word)length, file) == length) &&
                        (platform_file_write_items(image, 1u, (embed_word)count, file) == count);
    const int closed = platform_file_close(file) == 0;
    if (!written || !closed || (platform_file_relocated(partial, path) != PLATFORM_MOVE_DONE))
    {
        (void)platform_file_removed(partial);
    }
}

// 1 where the driver gave the call the status 0. Else the status stays for platform_device_failure_named, and 0
static int platform_device_status_recorded(int status)
{
    s_driver_status = (status != 0) ? status : s_driver_status;
    return status == 0;
}

extern "C" int platform_device_status_last(void)
{
    return s_driver_status;
}

extern "C" int platform_device_status_named(int status, const char **name)
{
    *name = EMBED_NULL;
    return (status != 0) && platform_device_driver() && (s_driver.error_name(status, name) == 0);
}

extern "C" int platform_device_bounded_launched(void *kernel, unsigned int blocks, unsigned int threads,
                                                unsigned int shared_bytes, void **args, PlatformDeviceBounded *bounded)
{
    bounded->epoch = 0ULL;
    bounded->status = 0;
    if (!platform_device_driver() || (kernel == EMBED_NULL))
    {
        return 0;
    }
    unsigned long long *const stamps = (unsigned long long *)(void *)(s_stage_device + PLATFORM_DEVICE_STAMP_PLACE);
    // the three on stream 0 in order, which H3 of Crossing/Protocol.lean orders (Crossing/Fence.lean)
    const PlatformDeviceArrival first = platform_device_arrival_next(1u);
    PLATFORM_DEVICE_LAUNCH(platform_device_stamp_kernel, 1, 1, 0u, &stamps[0], first);
    bounded->status =
        s_driver.launch(kernel, blocks, 1u, 1u, threads, 1u, 1u, shared_bytes, EMBED_NULL, args, EMBED_NULL);
    if (!platform_device_status_recorded(bounded->status))
    {
        return 0;
    }
    const PlatformDeviceArrival second = platform_device_arrival_next(1u);
    PLATFORM_DEVICE_LAUNCH(platform_device_stamp_kernel, 1, 1, 0u, &stamps[1], second);
    bounded->epoch = second.epoch;
    return 1;
}

extern "C" int platform_device_bounded_reached(PlatformDeviceBounded *bounded)
{
    const embed_word found = EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, platform_device_done_host());
    if ((bounded->epoch != 0ULL) && (found == (embed_word)bounded->epoch))
    {
        bounded->status = 0;
        return 1;
    }
    // the stream answers PLATFORM_DEVICE_STATUS_NOT_READY while the part runs, else the error that the context holds
    bounded->status = (bounded->epoch != 0ULL) ? s_driver.stream_query(EMBED_NULL) : bounded->status;
    return 0;
}

extern "C" unsigned long long platform_device_bounded_nanoseconds(void)
{
    const unsigned long long *const stamps =
        (const unsigned long long *)(const void *)(s_stage + PLATFORM_DEVICE_STAMP_PLACE);
    // the clock of the device never goes back (H5 of Crossing/Fence.lean)
    return (stamps[1] >= stamps[0]) ? (stamps[1] - stamps[0]) : 0ULL;
}

static int platform_device_context_error(void)
{
    if (s_driver_open == 0)
    {
        return 0;
    }
    const int status = s_driver.stream_query(EMBED_NULL);
    return (status != PLATFORM_DEVICE_STATUS_NOT_READY) ? status : 0;
}

extern "C" int platform_device_failure_read(int *status, const char **name)
{
    *name = EMBED_NULL;
    *status = 0;
    if (s_driver_open == 0)
    {
        return 0;
    }
    // the context holds the error of a launch that faulted, which the stream gives with no wait
    *status = (s_driver_status != 0) ? s_driver_status : platform_device_context_error();
    return (*status != 0) && (s_driver.error_name(*status, name) == 0);
}

extern "C" int platform_device_failure_named(const char **name)
{
    int status = 0;
    return platform_device_failure_read(&status, name);
}

extern "C" int platform_device_library_loaded(const void *image, void **library)
{
    *library = EMBED_NULL;
    return platform_device_driver() && platform_device_status_recorded(s_driver.module_load(library, image));
}

extern "C" int platform_device_library_kernel(void *library, const char *name, void **kernel)
{
    *kernel = EMBED_NULL;
    return platform_device_driver() && (library != EMBED_NULL) &&
           platform_device_status_recorded(s_driver.function_get(kernel, library, name));
}

extern "C" void platform_device_library_unloaded(void *library)
{
    if ((library != EMBED_NULL) && platform_device_driver())
    {
        (void)s_driver.module_unload(library);
    }
}

extern "C" int platform_device_library_launched(void *kernel, unsigned int blocks, unsigned int threads,
                                                unsigned int shared_bytes, void **args)
{
    // the stream 0 of the driver is the stream of every launch of the runtime. H3 thus orders the two alike
    return platform_device_driver() && (kernel != EMBED_NULL) &&
           platform_device_status_recorded(
               s_driver.launch(kernel, blocks, 1u, 1u, threads, 1u, 1u, shared_bytes, EMBED_NULL, args, EMBED_NULL));
}

extern "C" int platform_device_kernel_shared_set(void *kernel, unsigned int shared_bytes)
{
    // Explicit cast takes a count of shared bytes below 2^31, which an int holds
    return platform_device_driver() && (kernel != EMBED_NULL) &&
           (s_driver.function_attribute_set(kernel, PLATFORM_DEVICE_FUNCTION_SHARED_DYNAMIC, (int)shared_bytes) == 0) &&
           (s_driver.function_attribute_set(kernel, PLATFORM_DEVICE_FUNCTION_CARVEOUT,
                                            PLATFORM_DEVICE_CARVEOUT_SHARED_MOST) == 0);
}

extern "C" int platform_device_kernel_facts_read(void *kernel, PlatformDeviceKernelFacts *facts)
{
    int registers = 0;
    int threads_most = 0;
    int local_bytes = 0;
    int shared_bytes = 0;
    if (!platform_device_driver() || (kernel == EMBED_NULL) ||
        (s_driver.function_attribute_get(&registers, PLATFORM_DEVICE_FUNCTION_REGISTERS, kernel) != 0) ||
        (s_driver.function_attribute_get(&threads_most, PLATFORM_DEVICE_FUNCTION_THREADS_MOST, kernel) != 0) ||
        (s_driver.function_attribute_get(&local_bytes, PLATFORM_DEVICE_FUNCTION_LOCAL, kernel) != 0) ||
        (s_driver.function_attribute_get(&shared_bytes, PLATFORM_DEVICE_FUNCTION_SHARED, kernel) != 0))
    {
        return 0;
    }
    // Explicit casts take counts that the driver gives as non-negative ints
    facts->registers = (unsigned int)registers;
    facts->threads_most = (unsigned int)threads_most;
    facts->local_bytes = (unsigned long long)local_bytes;
    facts->shared_bytes = (unsigned long long)shared_bytes;
    return 1;
}

extern "C" int platform_device_kernel_blocks_each(void *kernel, unsigned int threads, unsigned int shared_bytes,
                                                  unsigned int *blocks)
{
    int each = 0;
    *blocks = 0u;
    // Explicit casts take a count of threads below 2^31, which an int holds, and the shared bytes as a size
    if (!platform_device_driver() || (kernel == EMBED_NULL) ||
        (s_driver.blocks_each(&each, kernel, (int)threads, (embed_word)shared_bytes) != 0))
    {
        return 0;
    }
    *blocks = (each > 0) ? (unsigned int)each : 0u;
    return 1;
}

extern "C" int platform_device_attribute_read(int attribute, int *value)
{
    *value = 0;
    return platform_device_driver() && (s_driver.device_attribute(value, attribute, s_driver_device) == 0);
}

extern "C" int platform_device_shared_most(unsigned int *bytes)
{
    int most = 0;
    *bytes = 0u;
    if (!platform_device_driver() ||
        (s_driver.device_attribute(&most, PLATFORM_DEVICE_ATTRIBUTE_SHARED_OPTIN, s_driver_device) != 0))
    {
        return 0;
    }
    *bytes = (most > 0) ? (unsigned int)most : 0u;
    return 1;
}

extern "C" int platform_device_identity_read(PlatformDeviceIdentity *identity)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = identity, .bytes = EMBED_SIZEOF(*identity), .val = 0);
    embed_word memory_bytes = 0u;
    if (!platform_device_driver() || (s_driver.uuid(identity->uuid, s_driver_device) != 0) ||
        (s_driver.memory_total(&memory_bytes, s_driver_device) != 0))
    {
        return 0;
    }
    identity->memory_bytes = (unsigned long long)memory_bytes;
    // a driver of a system with no LUID, as on Linux, answers no LUID, and the call keeps it at 0
    if (s_driver.luid(identity->luid, &identity->node_mask, s_driver_device) != 0)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = identity->luid, .bytes = EMBED_SIZEOF(identity->luid), .val = 0);
        identity->node_mask = 0u;
    }
    return 1;
}

// The last of --host and --device that the words give, 1 for the host. Each goes out of the words
static int platform_device_word_read(int *count, char **words)
{
    int on_host = 0;
    int retained = (*count > 0) ? 1 : 0;
    for (int at = 1; at < *count; at += 1)
    {
        const int host = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = "--host", .ci = EMBED_FALSE);
        const int device = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "--device", .ci = EMBED_FALSE);
        if (host || device)
        {
            on_host = host;
            continue;
        }
        words[retained] = words[at];
        retained += 1;
    }
    *count = retained;
    return on_host;
}

extern "C" int platform_device_chosen(int *count, char **words, int *on_host)
{
    *on_host = platform_device_word_read(count, words);
    // the choice opens the driver and leaves the pool untaken. Thus a job declares the pool before its first take
    if (!*on_host && !platform_device_driver_opened())
    {
        static const char s_none[] = "no device on this machine: run with --host to run the job on the host\n";
        platform_terminal_write(1, s_none, EMBED_SIZEOF(s_none) - 1u);
        return 0;
    }
    return 1;
}

extern "C" int platform_device_required(int *count, char **words)
{
    // a program of the device alone has no run on the host, and its line on a machine with no device names none
    if (platform_device_word_read(count, words))
    {
        static const char s_device[] = "this program measures the device: run it with --device\n";
        platform_terminal_write(1, s_device, EMBED_SIZEOF(s_device) - 1u);
        return 0;
    }
    if (!platform_device_driver_opened())
    {
        static const char s_none[] = "no device on this machine: this program runs on the device alone\n";
        platform_terminal_write(1, s_none, EMBED_SIZEOF(s_none) - 1u);
        return 0;
    }
    return 1;
}

#endif

// The cellblock of the device over that pool, and the storage of its movable option. Each pass of nvcc has its own copy
// of the two records, and a kernel reads the copy of the device. Minimum security: a release leaves the bytes of a cell
// as they are
ParsMemoriaeHospes(platform_device_pool);
LocusCarcerum(platform_device_site, MMGR_MINIMUM_SECURITY_HOSPES(platform_device_pool));
ParsMemoriaeInternae(platform_device_movable, MMGR_MOVABLE_STORAGE_BYTES(PLATFORM_DEVICE_MOVABLE, PLATFORM_DEVICE_WIDTH,
                                                                         PLATFORM_DEVICE_TOUCH_ROWS));

// 1 once the pool lies on the memory of the device. Both passes see it, as the host pass registers each device object
#if defined(__CUDACC__)
static __device__ int s_device_placed;
#endif

#if defined(__CUDA_ARCH__)

// the id of the thread that calls, in the width that MMgr badges a pass with: its index in the grid
static __device__ embed_word platform_device_thread_id(void)
{
    return (embed_word)embed_thread_place();
}

extern "C" __device__ int platform_device_open(void)
{
    if (s_device_placed != 0)
    {
        return 1;
    }
    // Explicit cast takes the count of bytes in memory, which an embed_word counts
    if ((s_device_storage == EMBED_NULL) ||
        !mmgr_series_cellularum_placed(&platform_device_site_platform_device_pool_ctx, s_device_storage,
                                       (embed_word)s_device_storage_bytes))
    {
        return 0;
    }
    // a refusal leaves the pool with no movable option, and its movable takes then answer EMBED_NULL
    (void)EMBED_CALL(platform_device_site.platform_device_pool.movable_init, CarcerMovableInitCfg,
                     .storage = mmgr_pars_storage_platform_device_movable,
                     .storage_bytes = platform_device_movable_bytes, .cells = PLATFORM_DEVICE_MOVABLE,
                     .width = PLATFORM_DEVICE_WIDTH, .rows = PLATFORM_DEVICE_TOUCH_ROWS, .thread_started = EMBED_NULL,
                     .thread_id = platform_device_thread_id, .thread_wait = EMBED_NULL, .thread_yield = EMBED_NULL,
                     .thread_moving = EMBED_NULL);
    s_device_placed = 1;
    return 1;
}

extern "C" __device__ void *platform_device_cell_taken(unsigned long long bytes, unsigned int place, int ephemeral)
{
    if ((s_device_placed == 0) || (place >= (unsigned int)platform_device_owners_positioned))
    {
        return EMBED_NULL;
    }
    const CellOwner *const owner = &mmgr_owner_table_device[place];
    // Explicit casts take the count of bytes in memory, which an embed_word counts
    return (ephemeral != 0) ? platform_device_site.platform_device_pool.temporary_buf_alloc((embed_word)bytes, owner)
                            : platform_device_site.platform_device_pool.persistent_buf_alloc((embed_word)bytes, owner);
}

extern "C" __device__ void *platform_device_cell_cleared(unsigned long long bytes, unsigned int place, int ephemeral)
{
    void *const cell = platform_device_cell_taken(bytes, place, ephemeral);
    if (cell != EMBED_NULL)
    {
        // Explicit cast takes the count of bytes in memory, which an embed_word counts
        EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .bytes = (embed_word)bytes, .val = 0u);
    }
    return cell;
}

extern "C" __device__ void platform_device_cell_released(void *cell, unsigned int place)
{
    if ((cell != EMBED_NULL) && (s_device_placed != 0) && (place < (unsigned int)platform_device_owners_positioned))
    {
        (void)platform_device_site.platform_device_pool.buf_release(cell, &mmgr_owner_table_device[place]);
    }
}

extern "C" __device__ const void *platform_device_movable_taken(unsigned long long bytes, unsigned int place)
{
    if ((s_device_placed == 0) || (place >= (unsigned int)platform_device_owners_positioned))
    {
        return EMBED_NULL;
    }
    // Explicit cast takes the count of bytes in memory, which an embed_word counts
    return platform_device_site.platform_device_pool.movable_buf_alloc((embed_word)bytes,
                                                                       &mmgr_owner_table_device[place]);
}

extern "C" __device__ int platform_device_movable_written(const void *cell, unsigned long long offset, const void *from,
                                                          unsigned long long count)
{
    // Explicit casts read the handle as the entry of the pool that it is, and the counts as sizes in memory
    return (cell != EMBED_NULL) && EMBED_CALL(platform_device_site.platform_device_pool.movable_buf_write,
                                              CarcerMovableCfg, .cell = (const CarcerMovableEntry *)cell,
                                              .offset = (embed_word)offset, .src = from, .bytes = (embed_word)count);
}

extern "C" __device__ int platform_device_movable_read(const void *cell, unsigned long long offset, void *into,
                                                       unsigned long long count)
{
    // Explicit casts read the handle as the entry of the pool that it is, and the counts as sizes in memory
    return (cell != EMBED_NULL) && EMBED_CALL(platform_device_site.platform_device_pool.movable_buf_read,
                                              CarcerMovableCfg, .cell = (const CarcerMovableEntry *)cell,
                                              .offset = (embed_word)offset, .dst = into, .bytes = (embed_word)count);
}

extern "C" __device__ void platform_device_movable_released(const void *cell, unsigned int place)
{
    if ((cell != EMBED_NULL) && (s_device_placed != 0) && (place < (unsigned int)platform_device_owners_positioned))
    {
        // Explicit cast reads the handle as the entry of the pool that it is
        (void)platform_device_site.platform_device_pool.movable_buf_release((const CarcerMovableEntry *)cell,
                                                                            &mmgr_owner_table_device[place]);
    }
}

extern "C" __device__ unsigned long long platform_device_available(void)
{
    return (s_device_placed != 0) ? (unsigned long long)platform_device_site.platform_device_pool.buf_available()
                                  : 0ULL;
}

EMBED_HOST_DEVICE embed_word embed_clock_ns(void)
{
    unsigned long long clock_ns;
    asm volatile("mov.u64 %0, %%globaltimer;" : "=l"(clock_ns));
    // Explicit cast takes the nanoseconds modulo the word, as the contract of the clock says
    return (embed_word)clock_ns;
}

EMBED_HOST_DEVICE int embed_word_wait(const EmbedWordWaitCfg *args)
{
    const embed_word start_ns = embed_clock_ns();
    while (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = args->word) == args->old_value)
    {
        // Explicit cast takes the difference modulo the word, which is correct across a roll of the clock
        const embed_word elapsed_ns = (embed_word)(embed_clock_ns() - start_ns);
        if ((args->nanoseconds != EMBED_WAIT_INFINITE) && (elapsed_ns >= args->nanoseconds))
        {
            return 0;
        }
    }
    return 1;
}

EMBED_HOST_DEVICE void embed_word_wake(const EmbedWordWakeCfg *args)
{
    (void)args;
}

EMBED_HOST_DEVICE embed_u32 embed_thread_place(void)
{
    const embed_u32 block = blockIdx.x + (gridDim.x * (blockIdx.y + (gridDim.y * blockIdx.z)));
    const embed_u32 thread = threadIdx.x + (blockDim.x * (threadIdx.y + (blockDim.y * threadIdx.z)));
    return (block * (blockDim.x * blockDim.y * blockDim.z)) + thread;
}

// the clock that badges a take of a cell, the clock of the device, as the host's badges a take on the host
EMBED_HOST_DEVICE embed_u64 mmgr_carcer_hw_clock_ns(void)
{
    return (embed_u64)embed_clock_ns();
}

// The note that platform_pool.c writes on the host for a give that names an owner other than the cell's, written by
// the device. It names both owners, and a reader then finds the give in the wrong place
EMBED_HOST_DEVICE void mmgr_carcer_owner_misnamed(const CellOwner *named, const CellOwner *cell_owner, embed_word bytes)
{
    PlatformDeviceNote *const note = s_device_note;
    if (note == EMBED_NULL)
    {
        return;
    }
    // the claim of the record (one_writer): the thread whose atomicOr answers 0 alone writes the note
    if (EMBED_CALL(embed_atomic_word_fetch_or, EmbedAtomicWordFetchOrCfg, &note->claim, (embed_word)1u) !=
        (embed_word)0u)
    {
        (void)EMBED_CALL(embed_atomic_word_fetch_add, EmbedAtomicWordFetchAddCfg, &note->dropped, (embed_word)1u);
        return;
    }
    VerbaLinea line = mmgr_line_over(note->text, EMBED_SIZEOF(note->text));
    mmgr_line_put(&line, "  platform: a cell of ");
    mmgr_line_decimal(&line, bytes, 1u);
    mmgr_line_put(&line, " bytes went back on the device as a cell of ");
    mmgr_line_put(&line, (named != EMBED_NULL) ? named->name : "no owner");
    mmgr_line_put(&line, ", and it counts to ");
    mmgr_line_put(&line, (cell_owner != EMBED_NULL) ? cell_owner->name : "no owner");
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    // the text reaches the host before the word that marks it ready (H2 of Crossing/Protocol.lean)
    __threadfence_system();
    EMBED_CALL(embed_atomic_word_store, EmbedAtomicWordStoreCfg, &note->ready, (embed_word)1u);
}

#endif
