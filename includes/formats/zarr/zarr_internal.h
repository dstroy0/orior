// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the zarr_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef ZARR_INTERNAL_H
#define ZARR_INTERNAL_H

#include "zarr.h"

#include "endian/endian.h"

#define ZARR_PATH_CAPACITY ENGINE_PATH_CAPACITY

#define ZARR_N5_HEAD_MAX (4u + (4u * ENGINE_ARRAY_RANK))

#define ZARR_EMPTY_ENTRY 0xFFFFFFFFFFFFFFFFULL

#define ZARR_CHECK(condition_, evacaddr_, error_, type_)                                                               \
    engine_error_check((condition_), (type_), ENGINE_MODULE_ZARR, (unsigned int)__LINE__, (const void *)(evacaddr_),   \
                       (error_))

#define ZARR_IO(condition_, evacaddr_, error_)                                                                         \
    engine_io_check((condition_), ENGINE_MODULE_ZARR, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

typedef struct
{
    const ZarrReadRequest *request;
    unsigned int rank;
    unsigned int element_bytes;
    const unsigned long long *leaf;
    unsigned long long grid[ENGINE_ARRAY_RANK];
    // the box of the read on each axis: its first place, and its end
    unsigned long long low[ENGINE_ARRAY_RANK];
    unsigned long long high[ENGINE_ARRAY_RANK];
    unsigned long long row_bytes;
    unsigned char *chunk;
    unsigned long long chunk_capacity;
    unsigned char *raw;
    unsigned long long raw_capacity;
    unsigned long long cached_shard[ENGINE_ARRAY_RANK];
    unsigned int shard_valid;
    unsigned long long *shard_index;
    unsigned long long shard_entries;
} ZarrWalk;

unsigned int zarr_crc32c(const unsigned char *bytes, unsigned long long count);

int zarr_reserve(unsigned char **buffer, unsigned long long *capacity, unsigned long long wanted);

int zarr_key(const ZarrLayout *layout, const char *root, const unsigned long long *position, unsigned int rank,
             char *path);

long long zarr_file_read(const ZarrWalk *walk, const char *path, unsigned long long offset, unsigned long long bytes,
                         unsigned char *out);

long long zarr_unchain(const ZarrWalk *walk, const ZarrChain *chain, const unsigned char *raw,
                       unsigned long long raw_bytes, unsigned char *out, unsigned long long expected);

void zarr_swap(unsigned char *bytes, unsigned long long elements, unsigned int element_bytes);

void zarr_place(const ZarrWalk *walk, const unsigned long long *position, const unsigned long long *actual,
                unsigned long long elements);

#endif
