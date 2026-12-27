// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_lines.c: the lines that a read of a paged file gives, in one cell sized to the lines requested and the
// bytes read. The read goes through the pieces with a sorted list of ranges. A run of the file reads a window of it
// from the nearest start that the index records, one window for ranges that lie close. A written piece reads its bytes
// of the shadow once
#include "file_paging_internal.h"

// A window of the file that one read takes for ranges that lie close. That is its bytes, the line that starts it, and
// the range after its last. Also the bytes that the ranges reach apart from each other, and whether it has a range
typedef struct
{
    unsigned long long begin;
    unsigned long long end;
    unsigned long long first_line;
    unsigned long long next;
    unsigned long long reach;
    int taken;
} FilePageWindow;

typedef struct
{
    FilePaged *paged;
    const FilePagePiece *piece;
    const FilePageRange *range;
    unsigned long long ranges;
    unsigned long long at;
    unsigned long long start_line;
    unsigned long long end_line;
    FilePageWindow *window;
    unsigned long long *required_out;
    unsigned long long from;
    unsigned long long to;
    unsigned long long whole;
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
    return 2ULL * args->lines_max * EMBED_SIZEOF(unsigned long long);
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
    if (cell == EMBED_NULL)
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
    if (lines->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(lines->cell, lines->owner);
    }
    lines->cell = EMBED_NULL;
    lines->start = EMBED_NULL;
    lines->length = EMBED_NULL;
    lines->text = EMBED_NULL;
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
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->line,
                                                                     .offset = (embed_word)middle * EMBED_SIZEOF(line),
                                                                     .dst = &line,
                                                                     .bytes = EMBED_SIZEOF(line)});
        low = (line <= args->from) ? middle : low;
        high = (line <= args->from) ? high : middle;
    }
    const int indexed = EMBED_ATOMIC_LOAD(&index->starts) != 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long line = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->start,
                                                                 .offset = (embed_word)low * EMBED_SIZEOF(start),
                                                                 .dst = &start,
                                                                 .bytes = EMBED_SIZEOF(start)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->line,
                                                                 .offset = (embed_word)low * EMBED_SIZEOF(line),
                                                                 .dst = &line,
                                                                 .bytes = EMBED_SIZEOF(line)});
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
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->line,
                                                                     .offset = (embed_word)middle * EMBED_SIZEOF(line),
                                                                     .dst = &line,
                                                                     .bytes = EMBED_SIZEOF(line)});
        low = (line < args->to) ? (middle + 1ULL) : low;
        high = (line < args->to) ? high : middle;
    }
    unsigned long long end = args->whole;
    if (low < starts)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = index->start,
                                                                     .offset = (embed_word)low * EMBED_SIZEOF(end),
                                                                     .dst = &end,
                                                                     .bytes = EMBED_SIZEOF(end)});
    }
    else if (!EMBED_ATOMIC_LOAD(&index->done) && (starts != 0ULL) && (starts < index->starts_max))
    {
        unsigned long long last = 0ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = index->start,
                                .offset = (embed_word)(starts - 1ULL) * EMBED_SIZEOF(last),
                                .dst = &last,
                                .bytes = EMBED_SIZEOF(last)});
        end = last + FILE_PAGE_SPAN;
    }
    return (end < args->whole) ? end : args->whole;
}

// the part of the range `at` of the list that lies in the piece from line `start_line` to before `end_line` of the
// text, as lines of the piece. The part is empty where none does
EMBED_INLINE FilePageRange range_part(const FilePagingLinesCtx *args)
{
    const FilePageRange *const range = &args->range[args->at];
    const unsigned long long from = (range->from > args->start_line) ? range->from : args->start_line;
    const unsigned long long to = (range->to < args->end_line) ? range->to : args->end_line;
    return (from < to) ? (FilePageRange){from - args->start_line, to - args->start_line} : (FilePageRange){0ULL, 0ULL};
}

// The window of the file, of `whole` bytes, that holds the parts of the ranges from `at` on in a piece of the file. It
// takes each next range while it stays within FILE_PAGE_CHUNK bytes, so that ranges that lie close make one read. The
// first range can take more. The return is 1, or 0 where the index records no start
EMBED_INLINE int file_window(const FilePagingLinesCtx *args)
{
    FilePageWindow *const window = args->window;
    *window = (FilePageWindow){.next = args->at};
    int more = 1;
    for (unsigned long long at = args->at; more && (at < args->ranges) && (args->range[at].from < args->end_line);
         at += 1ULL)
    {
        const FilePageRange part = EMBED_CALL(range_part, FilePagingLinesCtx, .range = args->range, .at = at,
                                              .start_line = args->start_line, .end_line = args->end_line);
        if (part.from == part.to)
        {
            window->next = at + 1ULL;
            continue;
        }
        unsigned long long start = 0ULL;
        unsigned long long first_line = 0ULL;
        if (!EMBED_CALL(index_adjacent, FilePagingLinesCtx, .paged = args->paged, .from = args->piece->from + part.from,
                        .start = &start, .first_line = &first_line))
        {
            return 0;
        }
        const unsigned long long begin = (start < args->whole) ? start : args->whole;
        const unsigned long long stop = EMBED_CALL(index_end, FilePagingLinesCtx, .paged = args->paged,
                                                   .to = args->piece->from + part.to, .whole = args->whole);
        const unsigned long long end = (stop > begin) ? stop : begin;
        if (!window->taken)
        {
            window->begin = begin;
            window->end = end;
            window->first_line = first_line;
        }
        more = !window->taken || (end <= window->end) || ((end - window->begin) <= FILE_PAGE_CHUNK);
        if (more)
        {
            window->taken = 1;
            window->end = (end > window->end) ? end : window->end;
            window->reach += end - begin;
            window->next = at + 1ULL;
        }
    }
    return 1;
}

// The parts of the ranges from `at` to before the window's `next`, read from the window of the file. Their lines go
// after the lines read, and they are empty past the file's end
EMBED_INLINE FilePageAnswer file_lines(const FilePagingLinesCtx *args)
{
    FilePageLines *const lines = args->lines;
    const FilePageWindow *const window = args->window;
    const unsigned long long count = window->end - window->begin;
    // The window is no wider than the text that the lines hold, and one more word of the pool's alignment. The code
    // cannot keep what lies past that. A cut window ends the lines at its last whole line and marks them full. The
    // caller then reads again with fewer lines
    const unsigned long long cap = lines->text_max + (unsigned long long)MMGR_CARCER_ALIGN;
    const int cut = count > cap;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->path, .from = window->begin,
                   .count = cut ? cap : count, .size = &size, .owner = lines->owner);
    if (bytes == EMBED_NULL)
    {
        return FILE_PAGE_UNREAD;
    }
    // the line that starts at `at` in the window, and whether the window holds no line more
    unsigned long long line = window->first_line;
    unsigned long long at = 0ULL;
    int ended = 0;
    for (unsigned long long each = args->at; !lines->full && (each < window->next); each += 1ULL)
    {
        const FilePageRange part = EMBED_CALL(range_part, FilePagingLinesCtx, .range = args->range, .at = each,
                                              .start_line = args->start_line, .end_line = args->end_line);
        const unsigned long long to = args->piece->from + part.to;
        for (unsigned long long wanted = args->piece->from + part.from; !lines->full && (wanted < to);)
        {
            const unsigned char *const newline =
                (!ended && (at < size)) ? memor.chr(&(MemoriaCfg){.src = bytes + at, .val = '\n', .bytes = size - at})
                                        : EMBED_NULL;
            // the code reads no part of a line that a cut window does not end. Thus the lines are full here
            lines->full = (newline == EMBED_NULL) && cut;
            // a newline found lies in the window, at or past `at`
            const unsigned long long end = (newline != EMBED_NULL) ? (unsigned long long)(newline - bytes) : size;
            if (!lines->full && (line >= wanted))
            {
                const int carriage = (newline != EMBED_NULL) && (end > at) && (bytes[end - 1ULL] == '\r');
                // Explicit cast reads the window's bytes as chars
                EMBED_CALL(file_paging_lines_append, FilePagingLinesCfg, .lines = lines,
                           .bytes = (const char *)bytes + at, .size = (end - at) - (carriage ? 1ULL : 0ULL));
            }
            // past the file's end, each line that a range still wants is empty
            wanted += ((line >= wanted) || (newline == EMBED_NULL)) ? 1ULL : 0ULL;
            if ((newline == EMBED_NULL) && !lines->full && (line < (wanted - 1ULL)))
            {
                EMBED_CALL(file_paging_lines_append, FilePagingLinesCfg, .lines = lines, .bytes = "", .size = 0ULL);
            }
            line += 1ULL;
            ended = ended || (newline == EMBED_NULL);
            at = (newline != EMBED_NULL) ? (end + 1ULL) : size;
        }
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, lines->owner);
    return FILE_PAGE_DONE;
}

// the parts of the ranges from `at` on in a written piece, read from the shadow and put after the lines read
EMBED_INLINE FilePageAnswer shadow_lines(const FilePagingLinesCtx *args)
{
    FilePageLines *const lines = args->lines;
    const unsigned long long whole = args->piece->to - args->piece->from;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->shadow,
                   .from = args->piece->from, .count = whole, .size = &size, .owner = lines->owner);
    if ((bytes == EMBED_NULL) || (size < whole))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, lines->owner);
        return FILE_PAGE_SHADOW_UNREAD;
    }
    unsigned long long line = 0ULL;
    unsigned long long at = 0ULL;
    for (unsigned long long each = args->at;
         !lines->full && (each < args->ranges) && (args->range[each].from < args->end_line); each += 1ULL)
    {
        const FilePageRange part = EMBED_CALL(range_part, FilePagingLinesCtx, .range = args->range, .at = each,
                                              .start_line = args->start_line, .end_line = args->end_line);
        while (!lines->full && (line < part.to))
        {
            const unsigned char *const newline =
                (at < size) ? memor.chr(&(MemoriaCfg){.src = bytes + at, .val = '\n', .bytes = size - at}) : EMBED_NULL;
            // a newline found lies in the piece, at or past `at`
            const unsigned long long end = (newline != EMBED_NULL) ? (unsigned long long)(newline - bytes) : size;
            if (line >= part.from)
            {
                // Explicit cast reads the shadow's bytes as chars
                EMBED_CALL(file_paging_lines_append, FilePagingLinesCfg, .lines = lines,
                           .bytes = (const char *)bytes + at, .size = end - at);
            }
            at = (end < size) ? (end + 1ULL) : size;
            line += 1ULL;
        }
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, lines->owner);
    return FILE_PAGE_DONE;
}

// the piece `at` of `paged`, into `piece`
EMBED_INLINE void piece_read(const FilePaged *paged, unsigned int at, FilePagePiece *piece)
{
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = paged->piece,
                                                                 .offset = (embed_word)at * EMBED_SIZEOF(*piece),
                                                                 .dst = piece,
                                                                 .bytes = EMBED_SIZEOF(*piece)});
}

// The walk of the ranges over the pieces. With `lines`, it reads their lines into them, until the lines are full. With
// `required_out`, it reads nothing, and gives the bytes that the lines take at max
EMBED_INLINE FilePageAnswer ranges_walked(const FilePagingLinesCtx *args)
{
    FilePaged *const paged = args->paged;
    FilePageLines *const lines = args->lines;
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    unsigned long long whole = 0ULL;
    const int sized = platform_file_size(paged->path, &whole);
    FilePageAnswer answer = FILE_PAGE_DONE;
    unsigned long long start_line = 0ULL;
    unsigned long long next = 0ULL;
    for (unsigned int index = 0u; (answer == FILE_PAGE_DONE) && (index < paged->pieces) && (next < args->ranges) &&
                                  ((lines == EMBED_NULL) || !lines->full);
         index += 1u)
    {
        FilePagePiece piece = {0};
        piece_read(paged, index, &piece);
        const unsigned long long end_line =
            start_line + EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
        FilePageWindow window = {0};
        FilePagingLinesCtx part = {.paged = paged,
                                   .piece = &piece,
                                   .range = args->range,
                                   .ranges = args->ranges,
                                   .at = next,
                                   .start_line = start_line,
                                   .end_line = end_line,
                                   .whole = whole,
                                   .window = &window,
                                   .lines = lines};
        // an empty range or an empty piece has no line to read
        while ((next < args->ranges) && (args->range[next].to <= start_line))
        {
            next += 1ULL;
        }
        part.at = next;
        const int reached = (next < args->ranges) && (args->range[next].from < end_line) && (start_line < end_line);
        if (reached && piece.written && (lines == EMBED_NULL))
        {
            *args->required_out += piece.to - piece.from;
        }
        else if (reached && piece.written)
        {
            answer = shadow_lines(&part);
        }
        while (reached && !piece.written && (answer == FILE_PAGE_DONE) && (part.at < args->ranges) &&
               (args->range[part.at].from < end_line) && ((lines == EMBED_NULL) || !lines->full))
        {
            const int indexed_there = file_window(&part);
            const unsigned long long bytes = window.end - window.begin;
            if (lines == EMBED_NULL)
            {
                // the lines of the ranges take at most their own reach, and at most the window
                *args->required_out += (window.reach < bytes) ? window.reach : bytes;
            }
            else if (!indexed_there || !sized)
            {
                answer = indexed_there ? FILE_PAGE_UNREAD : FILE_PAGE_UNINDEXED;
            }
            else if (window.taken)
            {
                answer = file_lines(&part);
            }
            part.at = (window.next > part.at) ? window.next : args->ranges;
        }
        // a range that goes on past the piece stays for the next one
        while ((next < args->ranges) && (args->range[next].to <= end_line))
        {
            next += 1ULL;
        }
        start_line = end_line;
    }
    return answer;
}

unsigned long long file_paging_reach(const FilePagingReadCfg *args)
{
    const FilePageRange range = {args->from, args->to};
    unsigned long long bytes = 0ULL;
    (void)EMBED_CALL(ranges_walked, FilePagingLinesCtx, .paged = args->paged, .range = &range, .ranges = 1ULL,
                     .required_out = &bytes);
    return bytes;
}

FilePageAnswer file_paging_ranges_get(const FilePagingRangesCfg *args)
{
    FilePageLines *const lines = args->lines;
    unsigned long long count = 0ULL;
    unsigned long long before = 0ULL;
    for (unsigned long long at = 0ULL; at < args->count; at += 1ULL)
    {
        if ((args->range[at].from < before) || (args->range[at].from > args->range[at].to))
        {
            return FILE_PAGE_PAST_TEXT;
        }
        before = args->range[at].to;
        count += args->range[at].to - args->range[at].from;
    }
    unsigned long long bytes = 0ULL;
    (void)EMBED_CALL(ranges_walked, FilePagingLinesCtx, .paged = args->paged, .range = args->range,
                     .ranges = args->count, .required_out = &bytes);
    bytes += 1ULL;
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
    EMBED_CALL(file_paging_lines_clear, FilePagingLinesCfg, .lines = lines);
    return EMBED_CALL(ranges_walked, FilePagingLinesCtx, .paged = args->paged, .range = args->range,
                      .ranges = args->count, .lines = lines);
}

FilePageAnswer file_paging_lines_get(const FilePagingReadCfg *args)
{
    const FilePageRange range = {args->from, (args->to > args->from) ? args->to : args->from};
    return EMBED_CALL(file_paging_ranges_get, FilePagingRangesCfg, .paged = args->paged, .range = &range, .count = 1ULL,
                      .lines = args->lines);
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
