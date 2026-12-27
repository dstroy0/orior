// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stack.c: the host's reads of a .stack. Its cross into the device is stack.cu. Every read goes through the platform,
// which takes a UTF-8 path on each system
#include "stack.h"
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"

PlatformFile *stack_open(const char *path, unsigned int header[4])
{
    PlatformFile *const file = platform_file_open(path, "rb");
    unsigned int words[5] = {0u, 0u, 0u, 0u, 0u};
    if ((file == EMBED_NULL) || (platform_file_read_items(words, EMBED_SIZEOF(unsigned int), 5u, file) != 5u))
    {
        if (file != EMBED_NULL)
        {
            platform_file_close(file);
        }
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = header, .src = words, .bytes = 4u * EMBED_SIZEOF(unsigned int));
    return file;
}

long long stack_file_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    // a folder is no file, and so it has no size
    const int sized = (path != EMBED_NULL) && !platform_folder_is(path) && platform_file_size(path, &bytes);
    // Explicit cast widens no value: a file's size on each file system is below 2^63 bytes
    return sized ? (long long)bytes : ENGINE_BYTES_ERROR;
}

long long stack_file_read(const EngineFileRange *range)
{
    if ((range == EMBED_NULL) || (range->path == EMBED_NULL) || ((range->out == EMBED_NULL) && (range->bytes != 0ULL)))
    {
        return ENGINE_BYTES_ERROR;
    }
    unsigned long long got = 0ULL;
    // Explicit cast widens no value: a read gives at max the bytes of the range, below 2^63
    return platform_file_read_uncached(range->path, range->offset, range->out, range->bytes, &got) ? (long long)got
                                                                                                   : ENGINE_BYTES_ERROR;
}

int stack_read_uncached(const char *path, unsigned long long lanes, unsigned short *volume)
{
    // the voxels start after the head, and the file ends with the last of them
    const unsigned long long first = (unsigned long long)STACK_VOXELS_AT;
    const unsigned long long count = 2ULL * lanes;
    unsigned long long size = 0ULL;
    unsigned long long got = 0ULL;
    return platform_file_size(path, &size) && (size == (first + count)) &&
           platform_file_read_uncached(path, first, volume, count, &got) && (got == count);
}
