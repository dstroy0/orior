// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_internal.h: what the sources of file_paging share. That is the read of a window of a file into a cell of
// the temporary tier
#ifndef FILE_PAGING_INTERNAL_H
#define FILE_PAGING_INTERNAL_H
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "file_paging.h"
#include "memoria_operor/memoria_operor.h"

typedef struct FilePagingWindowCfg FilePagingWindowCfg;

// `count` bytes of the file at `path` from its byte `from`, read into a cell of the temporary tier that `owner` holds.
// Their count goes into `size`, fewer where the file ends. The caller gives the cell back before it returns. EMBED_NULL
// where the pool does not meet the cell or the file does not open (file_paging_index.c)
unsigned char *file_paging_window_alloc(const FilePagingWindowCfg *args);

struct FilePagingWindowCfg
{
    const char *path;
    unsigned long long from;
    unsigned long long count;
    unsigned long long *size;
    const CellOwner *owner;
};

#endif
