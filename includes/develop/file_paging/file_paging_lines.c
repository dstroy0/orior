// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_lines.c: the lines that a read of a paged file gives, in one cell sized to the lines requested and the
// bytes read. The read goes through the pieces. A run of the file reads a window of it from the nearest start that
// the index records. A written piece reads its bytes of the shadow
#include "file_paging_internal.h"

typedef struct
{
    FilePaged *paged;
    const FilePagePiece *piece;
    unsigned long long from;
    unsigned long long to;
    unsigned long long whole;
    unsigned long long skip;
    unsigned long long count;
    unsigned long long *start;
    unsigned long long *first_line;
    unsigned long long lines_max;
    unsigned long long text_max;
    unsigned long long required;
    unsigned long long max;
    unsigned char *cell;
    FilePageLines *lines;
} FilePagingLinesCtx;

// the bytes that the starts and the lengths of `lines_max` lines take ahead of the text
EMBED_INLINE unsigned long long lines_heads(const FilePagingLinesCtx *args)
{
    return 2ULL * args->lines_max * sizeof(unsigned long long);
}

// `required` bounded by `max`
EMBED_INLINE unsigned long long lines_bound(const FilePagingLinesCtx *args)
{
    return (args->required < args->max) ? args->required : args->max;
}

// `lines` put over `cell`, sized for the starts and lengths of `lines_max` lines and `text_max` bytes of text
EMBED_INLINE void lines_layout(const FilePagingLinesCtx *args)
{
    FilePageLines *const lines = args->lines;
    lines->cell = args->cell;
    // the cell starts at the pool's alignment, which a count's alignment divides
    lines->start = (unsigned long long *)(void *)args->cell;
    lines->length = lines->start + args->lines_max;
    lines->lines_max = args->lines_max;
    // Explicit cast reads the text's bytes as chars
    lines->text = (char *)(args->cell + EMBED_CALL(lines_heads, FilePagingLinesCtx, .lines_max = args->lines_max));
    lines->text_max = args->text_max;
}

FilePageAnswer file_paging_lines_reserve(const FilePagingLinesCfg *args)
{
    const unsigned long long lines_max =
        (args->lines_first < 1ULL)
            ? 1ULL
            : EMBED_CALL(lines_bound, FilePagingLinesCtx, .required = args->lines_first, .max = FILE_PAGE_READ_LINES);
    const unsigned long long text_max =
        (args->text_first < 1ULL)
            ? 1ULL
            : EMBED_CALL(lines_bound, FilePagingLinesCtx, .required = args->text_first, .max = FILE_PAGE_READ_TEXT);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        EMBED_CALL(lines_heads, FilePagingLinesCtx, .lines_max = lines_max) + text_max, args->lines->owner);
    if (cell == NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    EMBED_CALL(lines_layout, FilePagingLinesCtx, .lines = args->lines, .cell = cell, .lines_max = lines_max,
               .text_max = text_max);
    file_paging_lines_clear(args);
    return FILE_PAGE_DONE;
}

void file_paging_lines_clear(const FilePagingLinesCfg *args)
{
    args->lines->count = 0ULL;
    args->lines->used = 0ULL;
    args->lines->full = 0;
}

int file_paging_lines_capacity(const FilePagingLinesCfg *args)
{
    FilePageLines *const lines = args->lines;
    const int fits =
        ((lines->count + args->lines_more) <= lines->lines_max) && ((lines->used + args->text_more) <= lines->text_max);
    lines->full = lines->full || !fits;
    return fits;
}

void file_paging_lines_append(const FilePagingLinesCfg *args)
{
    FilePageLines *const lines = args->lines;
    if (!EMBED_CALL(file_paging_lines_capacity, FilePagingLinesCfg, .lines = lines, .lines_more = 1ULL,
                    .text_more = args->size))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = lines->text + lines->used, .src = args->bytes, .bytes = args->size});
    lines->start[lines->count] = lines->used;
    lines->length[lines->count] = args->size;
    lines->used += args->size;
    lines->count += 1ULL;
}

void file_paging_lines_free(const FilePagingLinesCfg *args)
{
    FilePageLines *const lines = args->lines;
    if (lines->cell != NULL)
    {
        g_platform_guard->buf_release(lines->cell, lines->owner);
    }
    lines->cell = NULL;
    lines->start = NULL;
    lines->length = NULL;
    lines->text = NULL;
    lines->lines_max = 0ULL;
    lines->text_max = 0ULL;
    file_paging_lines_clear(args);
}

// the start at or before line `from` that the index records, into `start`, and its line into `first_line`: 1, or 0
// where the index records no start
EMBED_INLINE int index_adjacent(const FilePagingLinesCtx *args)
{
    const FilePageIndex *const index = &args->paged->index;
    unsigned long long low = 0ULL;
    unsigned long long high = EMBED_ATOMIC_LOAD(&index->starts);
    while ((high - low) > 1ULL)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        unsigned long long line = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = index->line, .offset = (embed_word)middle * sizeof(line), .dst = &line, .bytes = sizeof(line)});
        low = (line <= args->from) ? middle : low;
        high = (line <= args->from) ? high : middle;
    }
    const int indexed = EMBED_ATOMIC_LOAD(&index->starts) != 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long line = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = index->start, .offset = (embed_word)low * sizeof(start), .dst = &start, .bytes = sizeof(start)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = index->line, .offset = (embed_word)low * sizeof(line), .dst = &line, .bytes = sizeof(line)});
    *args->start = indexed ? start : 0ULL;
    *args->first_line = indexed ? line : 0ULL;
    return indexed;
}

// The byte that the lines before `to` end by, in a file of `whole` bytes. That is the start of the first line that the
// index records at or past `to`. Past the last that it records, it is FILE_PAGE_SPAN bytes past the last, the most that
// the read lets pass between two. It is the file's end once the index read the file or has no more room
EMBED_INLINE unsigned long long index_end(const FilePagingLinesCtx *args)
{
    const FilePageIndex *const index = &args->paged->index;
    const unsigned long long starts = EMBED_ATOMIC_LOAD(&index->starts);
    unsigned long long low = 0ULL;
    unsigned long long high = starts;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        unsigned long long line = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = index->line, .offset = (embed_word)middle * sizeof(line), .dst = &line, .bytes = sizeof(line)});
        low = (line < args->to) ? (middle + 1ULL) : low;
        high = (line < args->to) ? high : middle;
    }
    unsigned long long end = args->whole;
    if (low < starts)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = index->start, .offset = (embed_word)low * sizeof(end), .dst = &end, .bytes = sizeof(end)});
    }
    else if (!EMBED_ATOMIC_LOAD(&index->done) && (starts != 0ULL) && (starts < index->starts_max))
    {
        unsigned long long last = 0ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = index->start,
                                .offset = (embed_word)(starts - 1ULL) * sizeof(last),
                                .dst = &last,
                                .bytes = sizeof(last)});
        end = last + FILE_PAGE_SPAN;
    }
    return (end < args->whole) ? end : args->whole;
}

// The file's lines from `from` to before `to`, read from the nearest start that the index records before `from`. They
// go after the lines read, as many as requested, and empty past the file's end
EMBED_INLINE FilePageAnswer file_lines(const FilePagingLinesCtx *args)
{
    FilePageLines *const lines = args->lines;
    if (args->from >= args->to)
    {
        return FILE_PAGE_DONE;
    }
    unsigned long long start = 0ULL;
    unsigned long long first_line = 0ULL;
    if (!EMBED_CALL(index_adjacent, FilePagingLinesCtx, .paged = args->paged, .from = args->from, .start = &start,
                    .first_line = &first_line))
    {
        return FILE_PAGE_UNINDEXED;
    }
    unsigned long long whole = 0ULL;
    if (!platform_file_size(args->paged->path, &whole))
    {
        return FILE_PAGE_UNREAD;
    }
    const unsigned long long begin = (start < whole) ? start : whole;
    const unsigned long long end_at =
        EMBED_CALL(index_end, FilePagingLinesCtx, .paged = args->paged, .to = args->to, .whole = whole);
    const unsigned long long window = (end_at > begin) ? (end_at - begin) : 0ULL;
    // The window is no wider than the text that the lines hold, and one more word of the pool's alignment. The code
    // cannot keep what lies past that. A cut window ends the lines at its last whole line and marks them full. The
    // caller then reads again with fewer lines
    const unsigned long long cap = lines->text_max + (unsigned long long)MMGR_CARCER_ALIGN;
    const int cut = window > cap;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->path, .from = begin,
                   .count = cut ? cap : window, .size = &size, .owner = lines->owner);
    if (bytes == NULL)
    {
        return FILE_PAGE_UNREAD;
    }
    const unsigned long long first = lines->count;
    unsigned long long at = 0ULL;
    int more = 1;
    for (unsigned long long line = first_line; more && (line < args->to); line += 1ULL)
    {
        const unsigned char *const newline =
            (at < size) ? memor.chr(&(MemoriaCfg){.src = bytes + at, .val = '\n', .bytes = size - at}) : NULL;
        // the code reads no part of a line that a cut window does not end. Thus the lines are full here
        lines->full = lines->full || ((newline == NULL) && cut);
        // a newline found lies in the window, at or past `at`
        const unsigned long long end = (newline != NULL) ? (unsigned long long)(newline - bytes) : size;
        unsigned long long length = end - at;
        length -= ((newline != NULL) && (length > 0ULL) && (bytes[end - 1ULL] == '\r')) ? 1ULL : 0ULL;
        if ((line >= args->from) && !lines->full)
        {
            // Explicit cast reads the window's bytes as chars
            EMBED_CALL(file_paging_lines_append, FilePagingLinesCfg, .lines = lines, .bytes = (const char *)bytes + at,
                       .size = length);
        }
        more = (newline != NULL) && !lines->full;
        at = (newline != NULL) ? (end + 1ULL) : size;
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, lines->owner);
    while (((lines->count - first) < (args->to - args->from)) && !lines->full)
    {
        EMBED_CALL(file_paging_lines_append, FilePagingLinesCfg, .lines = lines, .bytes = "", .size = 0ULL);
    }
    return FILE_PAGE_DONE;
}

// `count` lines of a written piece from its line `skip`, read from the shadow and put after the lines read
EMBED_INLINE FilePageAnswer shadow_lines(const FilePagingLinesCtx *args)
{
    FilePageLines *const lines = args->lines;
    const unsigned long long whole = args->piece->to - args->piece->from;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->shadow,
                   .from = args->piece->from, .count = whole, .size = &size, .owner = lines->owner);
    if ((bytes == NULL) || (size < whole))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, lines->owner);
        return FILE_PAGE_SHADOW_UNREAD;
    }
    unsigned long long at = 0ULL;
    for (unsigned long long line = 0ULL; line < (args->skip + args->count); line += 1ULL)
    {
        const unsigned char *const newline =
            (at < size) ? memor.chr(&(MemoriaCfg){.src = bytes + at, .val = '\n', .bytes = size - at}) : NULL;
        // a newline found lies in the piece, at or past `at`
        const unsigned long long end = (newline != NULL) ? (unsigned long long)(newline - bytes) : size;
        if (line >= args->skip)
        {
            // Explicit cast reads the shadow's bytes as chars
            EMBED_CALL(file_paging_lines_append, FilePagingLinesCfg, .lines = lines, .bytes = (const char *)bytes + at,
                       .size = end - at);
        }
        at = (end < size) ? (end + 1ULL) : size;
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, lines->owner);
    return FILE_PAGE_DONE;
}

// the piece `at` of `paged`, into `piece`
EMBED_INLINE void piece_read(const FilePaged *paged, unsigned int at, FilePagePiece *piece)
{
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = paged->piece, .offset = (embed_word)at * sizeof(*piece), .dst = piece, .bytes = sizeof(*piece)});
}

unsigned long long file_paging_reach(const FilePagingReadCfg *args)
{
    FilePaged *const paged = args->paged;
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    unsigned long long whole = 0ULL;
    (void)platform_file_size(paged->path, &whole);
    unsigned long long bytes = 0ULL;
    unsigned long long at = 0ULL;
    for (unsigned int index = 0u; (index < paged->pieces) && (at < args->to); index += 1u)
    {
        FilePagePiece piece = {0};
        piece_read(paged, index, &piece);
        const unsigned long long count =
            EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
        const unsigned long long start = (args->from > at) ? args->from : at;
        const unsigned long long end = (args->to < (at + count)) ? args->to : (at + count);
        if ((start < end) && piece.written)
        {
            bytes += piece.to - piece.from;
        }
        else if (start < end)
        {
            unsigned long long adjacent = 0ULL;
            unsigned long long first_line = 0ULL;
            (void)EMBED_CALL(index_adjacent, FilePagingLinesCtx, .paged = paged, .from = piece.from + start - at,
                             .start = &adjacent, .first_line = &first_line);
            bytes +=
                EMBED_CALL(index_end, FilePagingLinesCtx, .paged = paged, .to = piece.from + end - at, .whole = whole) -
                adjacent;
        }
        at += count;
    }
    return bytes;
}

// the lines of the pieces from `from` to before `to` read into `lines`
EMBED_INLINE FilePageAnswer pieces_read(const FilePagingLinesCtx *args)
{
    FilePaged *const paged = args->paged;
    EMBED_CALL(file_paging_lines_clear, FilePagingLinesCfg, .lines = args->lines);
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    FilePageAnswer answer = FILE_PAGE_DONE;
    unsigned long long at = 0ULL;
    for (unsigned int index = 0u; (index < paged->pieces) && (at < args->to) && (answer == FILE_PAGE_DONE); index += 1u)
    {
        FilePagePiece piece = {0};
        piece_read(paged, index, &piece);
        const unsigned long long count =
            EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
        const unsigned long long start = (args->from > at) ? args->from : at;
        const unsigned long long end = (args->to < (at + count)) ? args->to : (at + count);
        if ((start < end) && !piece.written)
        {
            answer = EMBED_CALL(file_lines, FilePagingLinesCtx, .paged = paged, .from = piece.from + start - at,
                                .to = piece.from + end - at, .lines = args->lines);
        }
        else if (start < end)
        {
            answer = EMBED_CALL(shadow_lines, FilePagingLinesCtx, .paged = paged, .piece = &piece, .skip = start - at,
                                .count = end - start, .lines = args->lines);
        }
        at += count;
    }
    return answer;
}

FilePageAnswer file_paging_lines_get(const FilePagingReadCfg *args)
{
    FilePageLines *const lines = args->lines;
    const unsigned long long count = (args->to > args->from) ? (args->to - args->from) : 1ULL;
    const unsigned long long bytes =
        EMBED_CALL(file_paging_reach, FilePagingReadCfg, .paged = args->paged, .from = args->from, .to = args->to) +
        1ULL;
    if ((lines->lines_max < count) || (lines->text_max < bytes))
    {
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = lines);
        const FilePageAnswer reserved = EMBED_CALL(file_paging_lines_reserve, FilePagingLinesCfg, .lines = lines,
                                                   .lines_first = count, .text_first = bytes);
        if (reserved != FILE_PAGE_DONE)
        {
            return reserved;
        }
    }
    return EMBED_CALL(pieces_read, FilePagingLinesCtx, .paged = args->paged, .from = args->from, .to = args->to,
                      .lines = lines);
}

FilePageAnswer file_paging_block_read(const FilePagingBlockCfg *args)
{
    unsigned long long *const block_max = args->block_max;
    unsigned long long *const to = args->to;
    for (;;)
    {
        *to = ((args->from + *block_max) < args->total) ? (args->from + *block_max) : args->total;
        const FilePageAnswer answer = EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = args->paged,
                                                 .from = args->from, .to = *to, .lines = args->lines);
        if ((answer != FILE_PAGE_DONE) || !args->lines->full)
        {
            return answer;
        }
        if (*block_max == 1ULL)
        {
            *args->line = args->from + 1ULL;
            return FILE_PAGE_LINE_LONGER;
        }
        *block_max /= 2ULL;
    }
}
