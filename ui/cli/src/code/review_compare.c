// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// review_compare.c: the files that a change touched, compared by their declarations. That is each declaration added,
// taken out, changed or moved a piece, and each piece with the pieces that it calls
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../editor/files_internal.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "review_internal.h"
#include "../../../../includes/code/symbols.h"

// A declaration of one side of a file: its name and type and text as places in the pieces' texts, and its line
typedef struct
{
    unsigned int name;
    unsigned int type;
    unsigned int line;
    unsigned int text;
} CliDecl;
// One side of a file, before or after the change: its lines, each where it starts and its bytes, and its declarations.
// Also its lines before the first of them. The lines and declarations are parts of a cell sized to the file's two sides
// by their newlines. The call takes it as it compares the file, and gives it back after
typedef struct
{
    const char *text;
    unsigned int *start;
    unsigned int *length;
    unsigned int lines;
    unsigned int lines_max;
    CliDecl *decl;
    unsigned int decls;
    unsigned int decls_max;
    unsigned int head;
    unsigned char *matched;
    struct CliReview *review;
} CliSide;
// the least share of a piece's lines a move retains to count as one, in hundredths, and the max declarations of a
// file's text
#define CLI_MOVE_MIN_SHARE 60ULL
#define CLI_REVIEW_DECLS 16384u

// The comparison: the two sides of the file compared, the pieces added and taken out across the files, and capacity to
// sort the pieces
typedef struct
{
    CliSide was;
    CliSide now;
    CliReviewPiece added[CLI_REVIEW_PIECES];
    unsigned int addeds;
    unsigned char reserved[CLI_REVIEW_PIECES];
    CliReviewPiece removed[CLI_REVIEW_PIECES];
    unsigned int removeds;
    CliReviewPiece reserve[CLI_REVIEW_PIECES];
} CliCompare;

// the comparison, in the review's capacity for it

unsigned long long cli_review_compared_bytes(void)
{
    return sizeof(CliCompare);
}

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned char **at;
    unsigned long long bytes;
    CliSide *side;
    unsigned int lines;
    const CliSide *side_read;
    unsigned int from;
    unsigned int to;
    unsigned int line;
    const char *path_text;
    unsigned int at_u32;
    const char *one;
    const char *other;
    unsigned int path;
    const CliDecl *decl;
    const char *how;
    unsigned int was;
    unsigned int now;
    CliReviewPiece *list;
    unsigned int *count;
    CliReviewPiece piece;
    const CliReviewFile *file;
    const CliReviewPiece *one_review_piece_pointer;
    const CliReviewPiece *other_review_piece_pointer;
    struct CliReview *review;
    CliCompare *compare;
} ReviewCompareCtx;
// the lines of `size` bytes of `text`: one more than its newlines
EMBED_INLINE unsigned int cli_lines_count(const ReviewCompareCtx *args)
{
    unsigned int lines = 1u;
    for (unsigned long long at = 0ULL; at < args->size; lines += 1u)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = args->text + at, .val = '\n', .bytes = args->size - at});
        if (newline == NULL)
        {
            break;
        }
        at = (unsigned long long)(newline - args->text) + 1ULL;
    }
    return lines;
}

// the next part of a cell, `bytes` long, taken from `*at`, its start aligned to a word's boundary: its start
EMBED_INLINE void *cli_side_part(const ReviewCompareCtx *args)
{
    unsigned char **at = args->at;
    void *const part = *at;
    *at += (args->bytes + 7ULL) & ~7ULL;
    return part;
}

// a side's parts set into a cell from `*at` for `lines` lines, its declarations at max CLI_REVIEW_DECLS of them
EMBED_INLINE void cli_side_set(const ReviewCompareCtx *args)
{
    const unsigned int decls = (args->lines < CLI_REVIEW_DECLS) ? args->lines : CLI_REVIEW_DECLS;
    args->side->start = EMBED_CALL(cli_side_part, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                                   .at = args->at, .bytes = (unsigned long long)args->lines * sizeof(unsigned int));
    args->side->length = EMBED_CALL(cli_side_part, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                                    .at = args->at, .bytes = (unsigned long long)args->lines * sizeof(unsigned int));
    args->side->lines_max = args->lines;
    args->side->decl = EMBED_CALL(cli_side_part, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                                  .at = args->at, .bytes = (unsigned long long)decls * sizeof(CliDecl));
    args->side->decls_max = decls;
    args->side->matched = EMBED_CALL(cli_side_part, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                                     .at = args->at, .bytes = decls);
}

// the bytes a side's parts take for `lines` lines
EMBED_INLINE unsigned long long cli_side_bytes(const ReviewCompareCtx *args)
{
    const unsigned int decls = (args->lines < CLI_REVIEW_DECLS) ? args->lines : CLI_REVIEW_DECLS;
    return ((unsigned long long)args->lines * 2ULL * sizeof(unsigned int)) +
           ((unsigned long long)decls * sizeof(CliDecl)) + decls + (4ULL * 8ULL);
}

unsigned int cli_review_piece_text_append(const CliReviewTextLengthCtx *args)
{
    if ((args->length + 1ULL) > (args->review->texts_capacity - args->review->texts_used))
    {
        return 0u;
    }
    const unsigned int at = args->review->texts_used;
    memor.cpy(&(MemoriaCfg){.dst = args->review->texts + at, .src = args->text, .bytes = args->length});
    args->review->texts[at + args->length] = '\0';
    // the texts are below CLI_REVIEW_TEXTS_MAX bytes, which an unsigned int stores
    args->review->texts_used += (unsigned int)args->length + 1u;
    return at;
}

// a text's lines read into a side, each less a carriage return before its newline
EMBED_INLINE void cli_lines_get(const ReviewCompareCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    args->side->text = text;
    args->side->lines = 0u;
    for (unsigned long long at = 0ULL; (at < size) && (args->side->lines < args->side->lines_max);)
    {
        const CliTextLine bounds = EMBED_CALL(cli_text_at.line_at, CliTextAtCfg, .text = text, .at = at, .size = size);
        const unsigned long long end = bounds.stop;
        unsigned long long length = end - at;
        length -= bounds.stop - bounds.cut;
        // a text is below CLI_REVIEW_TEXT bytes, which an unsigned int stores
        args->side->start[args->side->lines] = (unsigned int)at;
        args->side->length[args->side->lines] = (unsigned int)length;
        args->side->lines += 1u;
        at = end + 1ULL;
    }
}

// the side's lines from `from` to `to` joined by newlines, put in the pieces' texts: their place
EMBED_INLINE unsigned int cli_join(const ReviewCompareCtx *args)
{
    const unsigned int at = args->review->texts_used;
    unsigned long long size = 0ULL;
    for (unsigned int line = args->from; line < args->to; line += 1u)
    {
        size += args->side_read->length[line] + ((line != args->from) ? 1ULL : 0ULL);
    }
    if ((size + 1ULL) > (args->review->texts_capacity - at))
    {
        return 0u;
    }
    char *write = args->review->texts + at;
    for (unsigned int line = args->from; line < args->to; line += 1u)
    {
        if (line != args->from)
        {
            write[0] = '\n';
            write += 1;
        }
        memor.cpy(&(MemoriaCfg){.dst = write,
                                .src = args->side_read->text + args->side_read->start[line],
                                .bytes = args->side_read->length[line]});
        write += args->side_read->length[line];
    }
    write[0] = '\0';
    // the texts are below CLI_REVIEW_TEXTS_MAX bytes, which an unsigned int stores
    args->review->texts_used += (unsigned int)size + 1u;
    return at;
}

// whether a line of a side contains nothing but whitespace
EMBED_INLINE int cli_blank_line(const ReviewCompareCtx *args)
{
    const char *text = args->side_read->text + args->side_read->start[args->line];
    unsigned long long length = args->side_read->length[args->line];
    EMBED_CALL(cli_review_text_length_type_internal.trim, CliReviewTextLengthTypeCtx, .review = args->review,
               .text_pointer = &text, .length_pointer = &length);
    return length == 0ULL;
}

static void cli_declare(const CliDeclaredCfg *args)
{
    unsigned long long length = args->length;
    CliSide *const side = (CliSide *)args->context;
    if (side->decls < side->decls_max)
    {
        side->decl[side->decls] =
            (CliDecl){EMBED_CALL(cli_review_text_length_internal.piece_text_append, CliReviewTextLengthCtx,
                                 .review = side->review, .text = args->name, .length = length),
                      EMBED_CALL(cli_review_text_length_internal.piece_text_append, CliReviewTextLengthCtx,
                                 .review = side->review, .text = args->type,
                                 .length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_POOL_BYTES})),
                      args->line, 0u};
        side->decls += 1u;
    }
}

// the declarations of a side's text, read in the language of `path`, each with its text, and its lines before the
// first of them
EMBED_INLINE void cli_spans(const ReviewCompareCtx *args)
{
    const char *path = args->path_text;
    const char *text = args->text;
    unsigned long long size = args->size;
    EMBED_CALL(cli_lines_get, ReviewCompareCtx, .review = args->review, .compare = args->compare, .text = text,
               .size = size, .side = args->side);
    args->side->decls = 0u;
    args->side->review = args->review;
    EMBED_CALL(cli_symbols_path_text_size.declare, CliSymbolsPathTextSizeCfg, .path = path, .text = text, .size = size,
               .each_declared = cli_declare, .context = args->side);
    const unsigned int lines = args->side->lines;
    for (unsigned int at = 0u; at < args->side->decls; at += 1u)
    {
        const unsigned int start = args->side->decl[at].line;
        unsigned int end = ((at + 1u) < args->side->decls) ? args->side->decl[at + 1u].line : lines;
        end = (end < lines) ? end : lines;
        while ((end > (start + 1u)) && EMBED_CALL(cli_blank_line, ReviewCompareCtx, .review = args->review,
                                                  .compare = args->compare, .side_read = args->side, .line = end - 1u))
        {
            end -= 1u;
        }
        const unsigned int from = (start < lines) ? start : lines;
        const unsigned int last = (end > start) ? end : start;
        const unsigned int to = (last < lines) ? last : lines;
        args->side->decl[at].text =
            EMBED_CALL(cli_join, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                       .side_read = args->side, .from = from, .to = to);
        args->side->matched[at] = 0u;
    }
    const unsigned int first = (args->side->decls > 0u) ? args->side->decl[0].line : lines;
    args->side->head = EMBED_CALL(cli_join, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                                  .side_read = args->side, .from = 0u, .to = (first < lines) ? first : lines);
}

// how many declarations of a side before `at` share its name and type
EMBED_INLINE unsigned int cli_occurrence(const ReviewCompareCtx *args)
{
    unsigned int count = 0u;
    for (unsigned int before = 0u; before < args->at_u32; before += 1u)
    {
        count += ((cellul.eq(&(CatenaFinitaCfg){.src = args->review->texts + args->side_read->decl[before].name,
                                                .other = args->review->texts + args->side_read->decl[args->at_u32].name,
                                                .cap = CLI_POOL_BYTES})) &&
                  (cellul.eq(&(CatenaFinitaCfg){.src = args->review->texts + args->side_read->decl[before].type,
                                                .other = args->review->texts + args->side_read->decl[args->at_u32].type,
                                                .cap = CLI_POOL_BYTES})))
                     ? 1u
                     : 0u;
    }
    return count;
}

// whether two texts are the same once the call leaves off the whitespace at either end of each
EMBED_INLINE int cli_same_trim(const ReviewCompareCtx *args)
{
    const char *one = args->one;
    const char *other = args->other;
    unsigned long long one_length = cellul.len(&(CatenaFinitaCfg){.src = one, .cap = CLI_POOL_BYTES});
    unsigned long long other_length = cellul.len(&(CatenaFinitaCfg){.src = other, .cap = CLI_POOL_BYTES});
    EMBED_CALL(cli_review_text_length_type_internal.trim, CliReviewTextLengthTypeCtx, .review = args->review,
               .text_pointer = &one, .length_pointer = &one_length);
    EMBED_CALL(cli_review_text_length_type_internal.trim, CliReviewTextLengthTypeCtx, .review = args->review,
               .text_pointer = &other, .length_pointer = &other_length);
    return (one_length == other_length) &&
           (memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = one_length}) == 0);
}

// a file named apart
EMBED_INLINE void cli_other_append(const ReviewCompareCtx *args)
{
    if (args->review->others < CLI_REVIEW_FILES)
    {
        args->review->other[args->review->others] = args->path;
        args->review->others += 1u;
    }
}

// a piece made: its file, its declaration and how the change touched it, its line and its texts
EMBED_INLINE CliReviewPiece cli_piece(const ReviewCompareCtx *args)
{
    return (CliReviewPiece){EMBED_CALL(cli_review_text_length_internal.piece_text_append, CliReviewTextLengthCtx,
                                       .review = args->review, .text = args->review->text + args->path,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->review->text + args->path,
                                                                               .cap = CLI_POOL_BYTES})),
                            args->decl->name,
                            args->decl->type,
                            args->how,
                            0,
                            0u,
                            args->decl->line,
                            args->was,
                            args->now,
                            0u,
                            0u};
}

// a piece put after `list`, sized for CLI_REVIEW_PIECES
EMBED_INLINE void cli_piece_append(const ReviewCompareCtx *args)
{
    unsigned int *count = args->count;
    if (*count < CLI_REVIEW_PIECES)
    {
        args->list[*count] = args->piece;
        *count += 1u;
    }
}

// one file's declarations compared: those changed put among the pieces, those added and taken out retained for the
// moves
EMBED_INLINE void cli_file_compare(const ReviewCompareCtx *args)
{
    const char *const path = args->review->text + args->file->path;
    if (!EMBED_CALL(cli_symbols_path_name.reads, CliSymbolsPathNameCfg, .path = path))
    {
        EMBED_CALL(cli_other_append, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                   .path = args->file->path);
        return;
    }
    CliSide *const was = &args->compare->was;
    CliSide *const now = &args->compare->now;
    const char *const was_text = args->file->has_was ? (args->review->text + args->file->was) : "";
    const char *const now_text = args->file->has_now ? (args->review->text + args->file->now) : "";
    const unsigned long long was_size = args->file->has_was ? args->file->was_size : 0ULL;
    const unsigned long long now_size = args->file->has_now ? args->file->now_size : 0ULL;
    // the two sides' lines and declarations in one cell sized to the file's newlines
    const unsigned int was_lines = EMBED_CALL(cli_lines_count, ReviewCompareCtx, .review = args->review,
                                              .compare = args->compare, .text = was_text, .size = was_size);
    const unsigned int now_lines = EMBED_CALL(cli_lines_count, ReviewCompareCtx, .review = args->review,
                                              .compare = args->compare, .text = now_text, .size = now_size);
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(EMBED_CALL(cli_side_bytes, ReviewCompareCtx, .review = args->review,
                                                         .compare = args->compare, .lines = was_lines) +
                                                  EMBED_CALL(cli_side_bytes, ReviewCompareCtx, .review = args->review,
                                                             .compare = args->compare, .lines = now_lines),
                                              g_cli_code_owner);
    if (cell == NULL)
    {
        EMBED_CALL(cli_other_append, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                   .path = args->file->path);
        return;
    }
    unsigned char *at_cell = cell;
    EMBED_CALL(cli_side_set, ReviewCompareCtx, .review = args->review, .compare = args->compare, .side = was,
               .at = &at_cell, .lines = was_lines);
    EMBED_CALL(cli_side_set, ReviewCompareCtx, .review = args->review, .compare = args->compare, .side = now,
               .at = &at_cell, .lines = now_lines);
    const unsigned int empty = EMBED_CALL(cli_review_text_length_internal.piece_text_append, CliReviewTextLengthCtx,
                                          .review = args->review, .text = "", .length = 0ULL);
    EMBED_CALL(cli_spans, ReviewCompareCtx, .review = args->review, .compare = args->compare,
               .path_text = args->review->text + args->file->was_path, .text = was_text, .size = was_size, .side = was);
    EMBED_CALL(cli_spans, ReviewCompareCtx, .review = args->review, .compare = args->compare, .path_text = path,
               .text = now_text, .size = now_size, .side = now);
    if (!EMBED_CALL(cli_same_trim, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                    .one = args->review->texts + was->head, .other = args->review->texts + now->head) &&
        args->file->has_was && args->file->has_now)
    {
        EMBED_CALL(cli_other_append, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                   .path = args->file->path);
    }
    for (unsigned int at = 0u; at < now->decls; at += 1u)
    {
        const CliDecl *const one = &now->decl[at];
        const unsigned int occurrence = EMBED_CALL(cli_occurrence, ReviewCompareCtx, .review = args->review,
                                                   .compare = args->compare, .side_read = now, .at_u32 = at);
        unsigned int match = was->decls;
        for (unsigned int old = 0u; (match == was->decls) && (old < was->decls); old += 1u)
        {
            const int same = (cellul.eq(&(CatenaFinitaCfg){.src = args->review->texts + was->decl[old].name,
                                                           .other = args->review->texts + one->name,
                                                           .cap = CLI_POOL_BYTES})) &&
                             (cellul.eq(&(CatenaFinitaCfg){.src = args->review->texts + was->decl[old].type,
                                                           .other = args->review->texts + one->type,
                                                           .cap = CLI_POOL_BYTES})) &&
                             (EMBED_CALL(cli_occurrence, ReviewCompareCtx, .review = args->review,
                                         .compare = args->compare, .side_read = was, .at_u32 = old) == occurrence);
            match = same ? old : match;
        }
        if (match == was->decls)
        {
            EMBED_CALL(cli_piece_append, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                       .list = args->compare->added, .count = &args->compare->addeds,
                       .piece = EMBED_CALL(cli_piece, ReviewCompareCtx, .review = args->review,
                                           .compare = args->compare, .path = args->file->path, .decl = one,
                                           .how = "added", .was = empty, .now = one->text));
            continue;
        }
        was->matched[match] = 1u;
        if (!cellul.eq(&(CatenaFinitaCfg){.src = args->review->texts + was->decl[match].text,
                                          .other = args->review->texts + one->text,
                                          .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_piece_append, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                       .list = args->review->piece, .count = &args->review->pieces,
                       .piece = EMBED_CALL(cli_piece, ReviewCompareCtx, .review = args->review,
                                           .compare = args->compare, .path = args->file->path, .decl = one,
                                           .how = "changed", .was = was->decl[match].text, .now = one->text));
        }
    }
    // those taken out, by their lines
    for (unsigned int line_order = 0u; line_order < was->decls; line_order += 1u)
    {
        unsigned int min = was->decls;
        for (unsigned int old = 0u; old < was->decls; old += 1u)
        {
            const int open = !was->matched[old];
            min = (open && ((min == was->decls) || (was->decl[old].line < was->decl[min].line))) ? old : min;
        }
        if (min == was->decls)
        {
            break;
        }
        was->matched[min] = 1u;
        EMBED_CALL(cli_piece_append, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                   .list = args->compare->removed, .count = &args->compare->removeds,
                   .piece = EMBED_CALL(cli_piece, ReviewCompareCtx, .review = args->review, .compare = args->compare,
                                       .path = args->file->was_path, .decl = &was->decl[min], .how = "removed",
                                       .was = was->decl[min].text, .now = empty));
    }
    g_platform_guard->buf_release(cell, g_cli_code_owner);
}

// whether a piece comes before another: by path, then line
EMBED_INLINE int cli_piece_before(const ReviewCompareCtx *args)
{
    const CliReviewPiece *one = args->one_review_piece_pointer;
    const CliReviewPiece *other = args->other_review_piece_pointer;
    const int order = EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = args->review->texts + one->path,
                                 .other_pointer = args->review->texts + other->path);
    return (order < 0) || ((order == 0) && (one->line < other->line));
}

// the pieces sorted by path, then line, those alike retained in their order
static void cli_pieces_sort(CliReview *review)
{
    // Explicit cast reads the comparison's capacity as the comparison that it holds
    CliCompare *const compare = (CliCompare *)review->compared;
    CliReviewPiece *from = review->piece;
    CliReviewPiece *into = compare->reserve;
    const unsigned int count = review->pieces;
    for (unsigned int width = 1u; width < count; width *= 2u)
    {
        for (unsigned int start = 0u; start < count; start += 2u * width)
        {
            const unsigned int middle = ((start + width) < count) ? (start + width) : count;
            const unsigned int end = ((middle + width) < count) ? (middle + width) : count;
            unsigned int left = start;
            unsigned int right = middle;
            for (unsigned int at = start; at < end; at += 1u)
            {
                const int take_left =
                    (left < middle) &&
                    ((right >= end) ||
                     !EMBED_CALL(cli_piece_before, ReviewCompareCtx, .review = review, .compare = compare,
                                 .one_review_piece_pointer = &from[right], .other_review_piece_pointer = &from[left]));
                into[at] = take_left ? from[left] : from[right];
                left += take_left ? 1u : 0u;
                right += take_left ? 0u : 1u;
            }
        }
        CliReviewPiece *const turned = from;
        from = into;
        into = turned;
    }
    if (from != review->piece)
    {
        memor.cpy(&(MemoriaCfg){.dst = review->piece, .src = from, .bytes = count * sizeof(CliReviewPiece)});
    }
}

// a piece taken out matched to one added of its name and type that retains the max of its lines, a move
static void cli_moves(CliReview *review)
{
    // Explicit cast reads the comparison's capacity as the comparison that it holds
    CliCompare *const compare = (CliCompare *)review->compared;
    for (unsigned int index = 0u; index < compare->removeds; index += 1u)
    {
        const CliReviewPiece *const deleted = &compare->removed[index];
        unsigned int best = compare->addeds;
        unsigned long long best_same = 0ULL;
        unsigned long long best_longest = 1ULL;
        for (unsigned int at = 0u; at < compare->addeds; at += 1u)
        {
            const CliReviewPiece *const one = &compare->added[at];
            if (compare->reserved[at] ||
                (!cellul.eq(&(CatenaFinitaCfg){.src = review->texts + one->name,
                                               .other = review->texts + deleted->name,
                                               .cap = CLI_POOL_BYTES})) ||
                (!cellul.eq(&(CatenaFinitaCfg){
                    .src = review->texts + one->type, .other = review->texts + deleted->type, .cap = CLI_POOL_BYTES})))
            {
                continue;
            }
            unsigned long long same = 0ULL;
            unsigned long long longest = 1ULL;
            if (!EMBED_CALL(cli_review_one_internal.share, CliReviewOneCtx, .review = review,
                            .one = review->texts + deleted->was, .other = review->texts + one->now, .same = &same,
                            .longest = &longest))
            {
                continue;
            }
            // a share as large as the best yet takes its place, and the later one wins a tie
            const int is_move = (same * 100ULL) >= (CLI_MOVE_MIN_SHARE * longest);
            if (is_move && ((best == compare->addeds) || ((same * best_longest) >= (best_same * longest))))
            {
                best = at;
                best_same = same;
                best_longest = longest;
            }
        }
        if (best == compare->addeds)
        {
            EMBED_CALL(cli_piece_append, ReviewCompareCtx, .review = review, .compare = compare, .list = review->piece,
                       .count = &review->pieces, .piece = *deleted);
            continue;
        }
        compare->reserved[best] = 1u;
        CliReviewPiece moved = compare->added[best];
        moved.how = "moved";
        moved.was = deleted->was;
        moved.has_from = !cellul.eq(&(CatenaFinitaCfg){
            .src = review->texts + deleted->path, .other = review->texts + moved.path, .cap = CLI_POOL_BYTES});
        moved.from = deleted->path;
        EMBED_CALL(cli_piece_append, ReviewCompareCtx, .review = review, .compare = compare, .list = review->piece,
                   .count = &review->pieces, .piece = moved);
    }
    for (unsigned int at = 0u; at < compare->addeds; at += 1u)
    {
        if (!compare->reserved[at])
        {
            EMBED_CALL(cli_piece_append, ReviewCompareCtx, .review = review, .compare = compare, .list = review->piece,
                       .count = &review->pieces, .piece = compare->added[at]);
        }
    }
}

// The declarations of one side as the count reads them: how many, and the bytes of their names and types, each with
// its zero
typedef struct
{
    unsigned long long decls;
    unsigned long long bytes;
} CliDeclsCounted;

static void cli_declare_counted(const CliDeclaredCfg *args)
{
    CliDeclsCounted *const counted = (CliDeclsCounted *)args->context;
    counted->decls += 1ULL;
    counted->bytes += args->length + cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_POOL_BYTES}) + 2ULL;
}

// The declarations come in the order of their lines. Thus the texts of a side's declarations and its head do not
// overlap, and all of them together hold no more bytes than the side. Each has its zero. A side's declarations put
// their names and types in the texts. Each piece of a declaration puts its path there too. A file puts its empty text
// there once
unsigned long long cli_review_texts_bytes(const CliReview *review)
{
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < review->files; at += 1u)
    {
        const CliReviewFile *const file = &review->file[at];
        const char *const path = review->text + file->path;
        if (!EMBED_CALL(cli_symbols_path_name.reads, CliSymbolsPathNameCfg, .path = path))
        {
            continue;
        }
        bytes += 1ULL;
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const int has = (side == 0u) ? file->has_was : file->has_now;
            const char *const text = has ? (review->text + ((side == 0u) ? file->was : file->now)) : "";
            const unsigned long long size = has ? ((side == 0u) ? file->was_size : file->now_size) : 0ULL;
            const char *const side_path = (side == 0u) ? (review->text + file->was_path) : path;
            CliDeclsCounted counted = {0ULL, 0ULL};
            EMBED_CALL(cli_symbols_path_text_size.declare, CliSymbolsPathTextSizeCfg, .path = side_path, .text = text,
                       .size = size, .each_declared = cli_declare_counted, .context = &counted);
            const unsigned long long path_bytes =
                cellul.len(&(CatenaFinitaCfg){.src = side_path, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
            bytes += size + counted.decls + 1ULL + counted.bytes + (counted.decls * path_bytes);
        }
    }
    return bytes;
}

// capacity made for one call more. 1, or 0 where the review contains the max or the pool refuses the cell
static int compare_call_capacity(const CliReview *review)
{
    return review->calls < CLI_REVIEW_CALLS;
}

void cli_review_compare(CliReview *review)
{
    // Explicit cast reads the comparison's capacity as the comparison that it holds
    CliCompare *const compare = (CliCompare *)review->compared;
    review->pieces = 0u;
    review->texts_used = 0u;
    review->calls = 0u;
    review->others = 0u;
    compare->addeds = 0u;
    compare->removeds = 0u;
    for (unsigned int at = 0u; at < review->files; at += 1u)
    {
        EMBED_CALL(cli_file_compare, ReviewCompareCtx, .review = review, .compare = compare, .file = &review->file[at]);
    }
    memor.set(&(MemoriaCfg){.dst = compare->reserved, .val = 0, .bytes = sizeof(compare->reserved)});
    cli_moves(review);
    cli_pieces_sort(review);
    for (unsigned int at = 0u; at < review->pieces; at += 1u)
    {
        CliReviewPiece *const piece = &review->piece[at];
        const char *const text = review->texts + ((review->texts[piece->now] != '\0') ? piece->now : piece->was);
        const char *const newline = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES, .byte = '\n'});
        const char *const body = (newline != NULL) ? (newline + 1) : "";
        piece->first = review->calls;
        for (unsigned int other = 0u; other < review->pieces; other += 1u)
        {
            const char *const name = review->texts + review->piece[other].name;
            if ((other != at) &&
                (!cellul.eq(
                    &(CatenaFinitaCfg){.src = name, .other = review->texts + piece->name, .cap = CLI_POOL_BYTES})) &&
                EMBED_CALL(cli_review_internal.calls, CliReviewCtx, .review = review, .text = body, .name = name) &&
                compare_call_capacity(review))
            {
                review->call[review->calls] = other;
                review->calls += 1u;
            }
        }
        piece->count = review->calls - piece->first;
    }
    // the files named apart sorted, each once
    for (unsigned int at = 1u; at < review->others; at += 1u)
    {
        const unsigned int pivot = review->other[at];
        unsigned int place = at;
        while ((place > 0u) &&
               (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = review->text + review->other[place - 1u],
                           .other_pointer = review->text + pivot) > 0))
        {
            review->other[place] = review->other[place - 1u];
            place -= 1u;
        }
        review->other[place] = pivot;
    }
    unsigned int remaining = 0u;
    for (unsigned int at = 0u; at < review->others; at += 1u)
    {
        if ((remaining == 0u) || (!cellul.eq(&(CatenaFinitaCfg){.src = review->text + review->other[remaining - 1u],
                                                                .other = review->text + review->other[at],
                                                                .cap = CLI_POOL_BYTES})))
        {
            review->other[remaining] = review->other[at];
            remaining += 1u;
        }
    }
    review->others = remaining;
}
