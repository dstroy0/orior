// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_paging_edit.c: the puts of a paged file, each written to its shadow and put over its pieces. Also the write of
// every piece in turn into a file
#include "file_paging_internal.h"

// The pieces that a put keeps as it builds them, in a cell of `max`. That is the file's pieces, and the two more that a
// cut piece's parts about the put add
typedef struct
{
    FilePagePiece *piece;
    unsigned int max;
    unsigned int count;
} FilePagePieces;

typedef struct
{
    FilePaged *paged;
    const FilePagePiece *piece_read;
    FilePagePiece piece;
    FilePagePieces *pieces;
    unsigned long long first;
    unsigned long long last;
    unsigned long long count;
    unsigned long long from;
    unsigned long long to;
    const char *text;
    unsigned long long size;
    const char *path;
    VerbaLinea *stage;
} FilePagingEditCtx;

unsigned long long file_paging_shadow_at(const FilePagingPieceCfg *args)
{
    if (args->line >= args->piece->lines)
    {
        return args->piece->to;
    }
    const unsigned long long whole = args->piece->to - args->piece->from;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(file_paging_window_alloc, FilePagingWindowCfg, .path = args->paged->shadow,
                   .from = args->piece->from, .count = whole, .size = &size, .owner = args->paged->owner);
    unsigned long long at = 0ULL;
    for (unsigned long long passed = 0ULL; (bytes != NULL) && (passed < args->line) && (at < size); passed += 1ULL)
    {
        const unsigned char *const newline =
            memor.chr(&(MemoriaCfg){.src = bytes + at, .val = '\n', .bytes = size - at});
        // a newline found lies in the piece, at or past `at`
        at = (newline != NULL) ? ((unsigned long long)(newline - bytes) + 1ULL) : size;
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, args->paged->owner);
    return args->piece->from + at;
}

// `piece` put after the kept pieces. A written piece of no lines stays out
EMBED_INLINE void piece_append(const FilePagingEditCtx *args)
{
    FilePagePieces *const pieces = args->pieces;
    if ((args->piece.written && (args->piece.lines == 0ULL)) || (pieces->count >= pieces->max))
    {
        return;
    }
    pieces->piece[pieces->count] = args->piece;
    pieces->count += 1u;
}

// the part of the piece `piece_read` of `count` lines from its line `first` to before its line `last`
EMBED_INLINE FilePagePiece piece_cut(const FilePagingEditCtx *args)
{
    const FilePagePiece *const piece = args->piece_read;
    if (piece->written)
    {
        return (FilePagePiece){1,
                               EMBED_CALL(file_paging_shadow_at, FilePagingPieceCfg, .paged = args->paged,
                                          .piece = piece, .line = args->first),
                               EMBED_CALL(file_paging_shadow_at, FilePagingPieceCfg, .paged = args->paged,
                                          .piece = piece, .line = args->last),
                               0, args->last - args->first};
    }
    const int open = (args->last == args->count) && piece->open;
    return (FilePagePiece){0, piece->from + args->first, open ? 0ULL : (piece->from + args->last), open, 0ULL};
}

// The written piece `piece` put in place of the lines from `from` to before `to`. The code builds the pieces in a cell
// of the temporary tier, sized to the file's pieces and the two more that a cut adds. It writes them into a movable
// cell sized to them, and gives the cell before back
EMBED_INLINE FilePageAnswer pieces_replaced(const FilePagingEditCtx *args)
{
    FilePaged *const paged = args->paged;
    const unsigned int max = ((paged->pieces + 2u) < FILE_PAGE_PIECES) ? (paged->pieces + 2u) : FILE_PAGE_PIECES;
    FilePagePieces pieces = {
        g_platform_guard->temporary_buf_alloc((unsigned long long)max * sizeof(FilePagePiece), paged->owner), max, 0u};
    if (pieces.piece == NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    const unsigned long long indexed = EMBED_ATOMIC_LOAD(&paged->index.lines);
    unsigned long long at = 0ULL;
    int placed = 0;
    for (unsigned int index = 0u; index < paged->pieces; index += 1u)
    {
        FilePagePiece piece = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = paged->piece, .offset = (embed_word)index * sizeof(piece), .dst = &piece, .bytes = sizeof(piece)});
        const unsigned long long count =
            EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
        const unsigned long long end = at + count;
        const int apart = (end <= args->from) || (at >= args->to);
        // the put goes before the first piece that starts at or past its end
        if ((at >= args->to) && !placed)
        {
            EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = &pieces, .piece = args->piece);
            placed = 1;
        }
        if (apart)
        {
            EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = &pieces, .piece = piece);
        }
        // the piece's part before `from` stays, then the put, then the piece's part from `to`
        if (!apart && (args->from > at))
        {
            EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = &pieces,
                       .piece = EMBED_CALL(piece_cut, FilePagingEditCtx, .paged = paged, .piece_read = &piece,
                                           .first = 0ULL, .last = args->from - at, .count = count));
        }
        if (!apart && !placed)
        {
            EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = &pieces, .piece = args->piece);
            placed = 1;
        }
        if (!apart && (args->to < end))
        {
            EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = &pieces,
                       .piece = EMBED_CALL(piece_cut, FilePagingEditCtx, .paged = paged, .piece_read = &piece,
                                           .first = args->to - at, .last = count, .count = count));
        }
        at = end;
    }
    if (!placed)
    {
        EMBED_CALL(piece_append, FilePagingEditCtx, .pieces = &pieces, .piece = args->piece);
    }
    const CarcerMovableEntry *const kept =
        g_platform_guard->movable_buf_alloc((embed_word)pieces.count * sizeof(FilePagePiece), paged->owner);
    if (kept == NULL)
    {
        g_platform_guard->buf_release(pieces.piece, paged->owner);
        return FILE_PAGE_NO_ROOM;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = kept, .src = pieces.piece, .bytes = (embed_word)pieces.count * sizeof(FilePagePiece)});
    (void)g_platform_guard->movable_buf_release(paged->piece, paged->owner);
    paged->piece = kept;
    paged->pieces = pieces.count;
    g_platform_guard->buf_release(pieces.piece, paged->owner);
    return FILE_PAGE_DONE;
}

FilePageAnswer file_paging_put(const FilePagingPutCfg *args)
{
    FilePaged *const paged = args->paged;
    int done = 0;
    const unsigned long long total = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = paged, .done = &done);
    if ((args->from > args->to) || (args->to > total))
    {
        return FILE_PAGE_PAST_TEXT;
    }
    if (args->size > FILE_PAGE_PUT)
    {
        return FILE_PAGE_PUT_LARGER;
    }
    // a file opened with no shadow is for reads alone, and no put changes it
    if (paged->shadow[0] == '\0')
    {
        return FILE_PAGE_SHADOW_UNWRITTEN;
    }
    // the put's bytes go after the shadow's, and the shadow starts new where it holds none
    const unsigned long long from = paged->shadow_used;
    const int written =
        (args->size == 0ULL) || ((from == 0ULL) ? platform_file_written(paged->shadow, args->text, args->size)
                                                : platform_file_appended(paged->shadow, args->text, args->size));
    if (!written)
    {
        // a write cut short leaves the shadow its bytes, and the next put goes after them
        (void)platform_file_size(paged->shadow, &paged->shadow_used);
        return FILE_PAGE_SHADOW_UNWRITTEN;
    }
    unsigned long long lines = 0ULL;
    for (const char *at = memor.chr(&(MemoriaCfg){.src = args->text, .val = '\n', .bytes = args->size}); at != NULL;
         at = memor.chr(&(MemoriaCfg){
             .src = at + 1, .val = '\n', .bytes = args->size - (unsigned long long)(at + 1 - args->text)}))
    {
        lines += 1ULL;
    }
    paged->shadow_used = from + args->size;
    return EMBED_CALL(pieces_replaced, FilePagingEditCtx, .paged = paged, .from = args->from, .to = args->to,
                      .piece = (FilePagePiece){1, from, paged->shadow_used, 0, lines});
}

// the bytes of the stage put after the file at `path`, and the stage emptied: 1, or 0 where the write failed
EMBED_INLINE int stage_written(const FilePagingEditCtx *args)
{
    VerbaLinea *const stage = args->stage;
    const int written =
        mmgr_line_ok(stage) && ((stage->at == 0ULL) || platform_file_appended(args->path, stage->out, stage->at));
    stage->at = 0ULL;
    return written;
}

FilePageAnswer file_paging_write(const FilePagingOpenCfg *args)
{
    FilePaged *const paged = args->paged;
    int done = 0;
    const unsigned long long total = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = paged, .done = &done);
    if (!done)
    {
        return FILE_PAGE_INDEX_OPEN;
    }
    // The lines go to the file through a stage of FILE_PAGE_WRITE_STAGE bytes. The code writes the stage whenever the
    // next line does not fit. It writes a line wider than the stage as it lies in the read
    char *const cell = g_platform_guard->temporary_buf_alloc(FILE_PAGE_WRITE_STAGE, paged->owner);
    if (cell == NULL)
    {
        return FILE_PAGE_NO_ROOM;
    }
    if (!platform_file_written(args->path, "", 0ULL))
    {
        g_platform_guard->buf_release(cell, paged->owner);
        return FILE_PAGE_UNWRITTEN;
    }
    VerbaLinea stage = mmgr_line_over(cell, FILE_PAGE_WRITE_STAGE);
    FilePageLines lines = {0};
    lines.owner = paged->owner;
    const unsigned long long eol_size = cellul.len(&(CatenaFinitaCfg){.src = paged->eol, .cap = 3u});
    unsigned long long block_max = FILE_PAGE_BLOCK;
    unsigned long long line_longer = 0ULL;
    FilePageAnswer answer = FILE_PAGE_DONE;
    int written = 1;
    for (unsigned long long from = 0ULL; written && (answer == FILE_PAGE_DONE) && (from < total);)
    {
        unsigned long long to = from;
        answer = EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = paged, .from = from, .total = total,
                            .block_max = &block_max, .to = &to, .line = &line_longer, .lines = &lines);
        for (unsigned long long at = 0ULL; written && (answer == FILE_PAGE_DONE) && (at < lines.count); at += 1ULL)
        {
            const unsigned long long ending = ((from + at) > 0ULL) ? eol_size : 0ULL;
            const char *const line = lines.text + lines.start[at];
            if ((stage.at + ending + lines.length[at]) >= stage.capacity)
            {
                written = EMBED_CALL(stage_written, FilePagingEditCtx, .path = args->path, .stage = &stage);
            }
            if ((ending + lines.length[at]) >= stage.capacity)
            {
                written = written && platform_file_appended(args->path, paged->eol, ending) &&
                          platform_file_appended(args->path, line, lines.length[at]);
            }
            else
            {
                mmgr_line_put_n(&stage, paged->eol, ending);
                mmgr_line_put_n(&stage, line, lines.length[at]);
            }
        }
        from = to;
    }
    written = written && EMBED_CALL(stage_written, FilePagingEditCtx, .path = args->path, .stage = &stage);
    g_platform_guard->buf_release(cell, paged->owner);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    if ((answer != FILE_PAGE_DONE) || !written)
    {
        (void)platform_file_removed(args->path);
    }
    return (answer != FILE_PAGE_DONE) ? answer : (written ? FILE_PAGE_DONE : FILE_PAGE_UNWRITTEN);
}

FilePageAnswer file_paging_copy(const FilePagingCopyCfg *args)
{
    const FilePaged *const paged = args->paged_read;
    const embed_word bytes = (embed_word)paged->pieces * sizeof(FilePagePiece);
    if (!EMBED_ATOMIC_LOAD(&paged->index.done))
    {
        return FILE_PAGE_INDEX_OPEN;
    }
    FilePagePiece *const pieces = g_platform_guard->temporary_buf_alloc(bytes, paged->owner);
    const CarcerMovableEntry *const kept =
        (pieces != NULL) ? g_platform_guard->movable_buf_alloc(bytes, paged->owner) : NULL;
    if (kept == NULL)
    {
        g_platform_guard->buf_release(pieces, paged->owner);
        return FILE_PAGE_NO_ROOM;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = paged->piece, .offset = 0u, .dst = pieces, .bytes = bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = kept, .src = pieces, .bytes = bytes});
    g_platform_guard->buf_release(pieces, paged->owner);
    memor.cpy(&(MemoriaCfg){.dst = args->copy, .src = paged, .bytes = sizeof(*paged)});
    args->copy->piece = kept;
    return FILE_PAGE_DONE;
}

void file_paging_copy_free(const FilePagingCopyCfg *args)
{
    (void)g_platform_guard->movable_buf_release(args->copy->piece, args->copy->owner);
    memor.set(&(MemoriaCfg){.dst = args->copy, .val = 0, .bytes = sizeof(*args->copy)});
}
