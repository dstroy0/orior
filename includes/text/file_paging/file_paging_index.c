// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_index.c: a file open paged, its index read a chunk at a time, and its cells given back as it closes
#include "file_paging_internal.h"

typedef struct
{
    FilePaged *paged;
    unsigned long long size;
    const char *path;
    char *into;
} FilePagingIndexCtx;

unsigned char *file_paging_window_alloc(const FilePagingWindowCfg *args)
{
    unsigned long long *size = args->size;
    *size = 0ULL;
    // a cell of no bytes is no cell, and a read of no bytes takes one
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((args->count != 0ULL) ? args->count : 1ULL, args->owner);
    if (cell == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if (!platform_file_read_at(args->path, args->from, cell, args->count, size) && (args->count != 0ULL))
    {
        g_platform_guard->buf_release(cell, args->owner);
        *size = 0ULL;
        return EMBED_NULL;
    }
    return cell;
}

// the index's two lists and the one piece that a file opens with, each in a movable cell of its size. The return
// is 1, or 0 with every cell given back. A file of `size` bytes has no more than size + 1 lines. The index records no
// more than size / FILE_PAGE_STEP starts by their lines, size / FILE_PAGE_SPAN by their bytes, and the first
EMBED_INLINE int index_cells_alloc(const FilePagingIndexCtx *args)
{
    FilePaged *const paged = args->paged;
    const unsigned long long starts = (args->size / FILE_PAGE_STEP) + (args->size / FILE_PAGE_SPAN) + 2ULL;
    paged->index.starts_max = (starts < FILE_PAGE_STARTS) ? starts : FILE_PAGE_STARTS;
    paged->index.start = g_platform_guard->movable_buf_alloc(
        (embed_word)paged->index.starts_max * EMBED_SIZEOF(unsigned long long), paged->owner);
    paged->index.line = g_platform_guard->movable_buf_alloc(
        (embed_word)paged->index.starts_max * EMBED_SIZEOF(unsigned long long), paged->owner);
    paged->piece = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(FilePagePiece), paged->owner);
    const int reserved =
        (paged->index.start != EMBED_NULL) && (paged->index.line != EMBED_NULL) && (paged->piece != EMBED_NULL);
    if (!reserved)
    {
        (void)g_platform_guard->movable_buf_release(paged->piece, paged->owner);
        (void)g_platform_guard->movable_buf_release(paged->index.start, paged->owner);
        (void)g_platform_guard->movable_buf_release(paged->index.line, paged->owner);
        paged->piece = EMBED_NULL;
        paged->index.start = EMBED_NULL;
        paged->index.line = EMBED_NULL;
    }
    return reserved;
}

// the text `path` copied into `into` of PLATFORM_PATH_BYTES: 1, or 0 where it does not fit
EMBED_INLINE int index_path_copied(const FilePagingIndexCtx *args)
{
    VerbaLinea line = mmgr_line_over(args->into, PLATFORM_PATH_BYTES);
    mmgr_line_put(&line, args->path);
    return mmgr_line_finish(&line) != 0ULL;
}

// the end of line that the file's first line ends with: "\r\n" where it does, and "\n" otherwise
EMBED_INLINE const char *index_eol(const FilePagingIndexCtx *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->path, .from = 0ULL,
                   .count = FILE_PAGE_HEAD, .size = &size, .owner = args->paged->owner);
    const unsigned char *const newline =
        (bytes != EMBED_NULL) ? memor.chr(&(MemoriaCfg){.src = bytes, .val = '\n', .bytes = size}) : EMBED_NULL;
    const int crlf = (newline != EMBED_NULL) && (newline > bytes) && (newline[-1] == '\r');
    g_platform_guard->buf_release((void *)(embed_word)bytes, args->paged->owner);
    return crlf ? "\r\n" : "\n";
}

FilePageAnswer file_paging_open(const FilePagingOpenCfg *args)
{
    FilePaged *const paged = args->paged;
    unsigned long long size = 0ULL;
    memor.set(&(MemoriaCfg){.dst = paged, .val = 0, .bytes = EMBED_SIZEOF(*paged)});
    paged->owner = args->owner;
    // an empty shadow opens the file for reads alone (file_paging_put)
    if (!platform_file_size(args->path, &size) ||
        !EMBED_CALL(index_path_copied, FilePagingIndexCtx, .path = args->path, .into = paged->path) ||
        ((args->shadow[0] != '\0') &&
         !EMBED_CALL(index_path_copied, FilePagingIndexCtx, .path = args->shadow, .into = paged->shadow)))
    {
        return FILE_PAGE_UNREAD;
    }
    if (!EMBED_CALL(index_cells_alloc, FilePagingIndexCtx, .paged = paged, .size = size))
    {
        return FILE_PAGE_NO_ROOM;
    }
    const unsigned long long first = 0ULL;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = paged->index.start, .offset = 0u, .src = &first, .bytes = EMBED_SIZEOF(first)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = paged->index.line, .offset = 0u, .src = &first, .bytes = EMBED_SIZEOF(first)});
    EMBED_ATOMIC_STORE(&paged->index.starts, 1ULL);
    EMBED_ATOMIC_STORE(&paged->index.lines, 1ULL);
    EMBED_ATOMIC_STORE(&paged->index.read_state, 1u);
    paged->size = size;
    paged->eol = EMBED_CALL(index_eol, FilePagingIndexCtx, .paged = paged);
    const FilePagePiece whole = {0, 0ULL, 0ULL, 1, 0ULL};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = paged->piece, .src = &whole, .bytes = EMBED_SIZEOF(whole)});
    paged->pieces = 1u;
    return FILE_PAGE_DONE;
}

// The line that starts at `at`, put in the index where the index has room. The line must lie FILE_PAGE_STEP lines or
// FILE_PAGE_SPAN bytes after the last start that the index records
EMBED_INLINE void index_start_put(FilePageIndex *index, unsigned long long at, unsigned long long line)
{
    const unsigned long long last = EMBED_ATOMIC_LOAD(&index->starts) - 1ULL;
    unsigned long long last_line = 0ULL;
    unsigned long long last_start = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->line,
                                                                 .offset = (embed_word)last * EMBED_SIZEOF(last_line),
                                                                 .dst = &last_line,
                                                                 .bytes = EMBED_SIZEOF(last_line)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->start,
                                                                 .offset = (embed_word)last * EMBED_SIZEOF(last_start),
                                                                 .dst = &last_start,
                                                                 .bytes = EMBED_SIZEOF(last_start)});
    const int far = ((line - last_line) >= FILE_PAGE_STEP) || ((at - last_start) >= FILE_PAGE_SPAN);
    if (far && (EMBED_ATOMIC_LOAD(&index->starts) < index->starts_max))
    {
        const embed_word place = (embed_word)EMBED_ATOMIC_LOAD(&index->starts) * EMBED_SIZEOF(at);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = index->start, .offset = place, .src = &at, .bytes = EMBED_SIZEOF(at)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = index->line, .offset = place, .src = &line, .bytes = EMBED_SIZEOF(line)});
        (void)EMBED_ATOMIC_ADD_64(&index->starts, 1ULL);
    }
}

void file_paging_index_read(const FilePagingCfg *args)
{
    FilePaged *const paged = args->paged;
    FilePageIndex *const index = &paged->index;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        EMBED_ATOMIC_STORE(&index->read_state, 0u);
        return;
    }
    unsigned long long size = 0ULL;
    const int sized = platform_file_size(paged->path, &size);
    unsigned long long lines = 1ULL;
    int stop = 0;
    // a chunk at a time in a cell, with its newlines found where they lie. A line that runs over a chunk's end counts
    // at its newline in the next chunk
    for (unsigned long long offset = 0ULL; sized && !stop && (offset < size); offset += FILE_PAGE_CHUNK)
    {
        unsigned long long len = 0ULL;
        const unsigned char *const chunk =
            EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = paged->path, .from = offset,
                       .count = FILE_PAGE_CHUNK, .size = &len, .owner = paged->owner);
        const unsigned long long end = offset + len;
        const unsigned char *newline =
            (chunk != EMBED_NULL) ? memor.chr(&(MemoriaCfg){.src = chunk, .val = '\n', .bytes = len}) : EMBED_NULL;
        while (newline != EMBED_NULL)
        {
            // a newline found lies in the chunk
            const unsigned long long at = offset + (unsigned long long)(newline - chunk) + 1ULL;
            index_start_put(index, at, lines);
            lines += 1ULL;
            newline = (at < end)
                          ? memor.chr(&(MemoriaCfg){.src = chunk + (at - offset), .val = '\n', .bytes = end - at})
                          : EMBED_NULL;
        }
        EMBED_ATOMIC_STORE(&index->lines, lines);
        stop = EMBED_ATOMIC_LOAD(&index->cancel) || (chunk == EMBED_NULL) || (len == 0ULL);
        g_platform_guard->buf_release((void *)(embed_word)chunk, paged->owner);
        platform_pool_pass_left(&pass);
        if (!platform_pool_pass_entered(&pass))
        {
            EMBED_ATOMIC_STORE(&index->read_state, 0u);
            return;
        }
    }
    EMBED_ATOMIC_STORE(&index->lines, lines);
    EMBED_ATOMIC_STORE(&index->done, 1u);
    EMBED_ATOMIC_STORE(&index->read_state, 0u);
    platform_pool_pass_left(&pass);
}

void file_paging_close(const FilePagingCfg *args)
{
    FilePaged *const paged = args->paged;
    (void)g_platform_guard->movable_buf_release(paged->piece, paged->owner);
    (void)g_platform_guard->movable_buf_release(paged->index.start, paged->owner);
    (void)g_platform_guard->movable_buf_release(paged->index.line, paged->owner);
    paged->piece = EMBED_NULL;
    paged->index.start = EMBED_NULL;
    paged->index.line = EMBED_NULL;
    paged->pieces = 0u;
    if (paged->shadow_used > 0ULL)
    {
        (void)platform_file_removed(paged->shadow);
        paged->shadow_used = 0ULL;
    }
}

unsigned long long file_paging_indexed(const FilePagingCfg *args)
{
    return EMBED_ATOMIC_LOAD(&args->paged->index.lines);
}

unsigned long long file_paging_piece_lines(const FilePagingPieceCfg *args)
{
    if (args->piece->written)
    {
        return args->piece->lines;
    }
    const unsigned long long to = args->piece->open ? args->indexed : args->piece->to;
    return (to > args->piece->from) ? (to - args->piece->from) : 0ULL;
}

unsigned long long file_paging_total(const FilePagingCfg *args)
{
    const FilePaged *const paged = args->paged;
    int *done = args->done;
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    *done = (int)EMBED_ATOMIC_LOAD(&paged->index.done);
    unsigned long long lines = 0ULL;
    for (unsigned int at = 0u; at < paged->pieces; at += 1u)
    {
        FilePagePiece piece = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = paged->piece,
                                                                     .offset = (embed_word)at * EMBED_SIZEOF(piece),
                                                                     .dst = &piece,
                                                                     .bytes = EMBED_SIZEOF(piece)});
        lines += EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
    }
    return lines;
}
