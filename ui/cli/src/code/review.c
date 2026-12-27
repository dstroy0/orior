// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// review.c: a change read file by file, with its texts before and now, and compared by its structure. Then its pieces
// laid as the rows that the window shows. Each group of the pieces that call one another comes in turn, and the files
// named apart come last.
//
// The files' paths and texts grow in one movable text as the code reads them. After the last file, the code copies
// them into one cell of their size. The code counts a bound of the pieces' texts from the files' texts, and their cell
// takes that bound. The work state, the review and those cells belong to the open alone, on the temporary tier, and go
// back as the open ends.
//
// The rows go in one movable cell sized to them. The texts that the rows show go in one movable cell sized to them.
// Both stay until the review closes.
//
// A worker reads the change into a record of its own, and the thread of the window goes on. At the end, the window's
// thread puts that record in the place of the open review
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/reply.h"
#include "git.h"
#include "git_work.h"
#include "review_internal.h"

// A row as the review keeps it: what it is, how the change touched its piece, and its line in its file. Also the
// places of its file's path and of its text in the texts cell, with the bytes of its text
typedef struct
{
    unsigned int type;
    unsigned int how;
    unsigned int line;
    unsigned int path;
    unsigned int text;
    unsigned int length;
} ReviewKept;

// the max bytes of a bar's sentence with its end, and of a head row's text. Also the bytes of a commit's short id
#define REVIEW_SENTENCE_MAX (NAME_MAX_LEN + 64u)
#define REVIEW_HEAD_MAX ((2u * PATH_MAX_LEN) + (2u * NAME_MAX_LEN) + 64u)
#define REVIEW_SHORT_ID 7ULL

// The open review: the bar's two sentences, the rows cell, and the texts cell with its bytes. Also the count of the
// rows, and whether a review is open
typedef struct
{
    char sides[REVIEW_SENTENCE_MAX];
    char empty[REVIEW_SENTENCE_MAX];
    const CarcerMovableEntry *rows_cell;
    const CarcerMovableEntry *texts_cell;
    unsigned long long texts_bytes;
    unsigned int rows;
    int open;
} ReviewOpen;

static ReviewOpen s_open;

// A change that a caller asks for: the tree, and the commit where `named` is 1
typedef struct
{
    char root[PATH_MAX_LEN];
    char commit[NAME_MAX_LEN];
    int named;
} ReviewAsk;

// The read of a change. While `work` goes on, the worker alone uses `ask`, `built`, `why` and `why_length`. The
// window's thread alone uses the rest: the ask that takes the place of the one that goes on, and whether one waits.
// `here` is 1 where the window's thread did the read, because no worker runs
typedef struct
{
    CliGitWork work;
    ReviewAsk ask;
    ReviewOpen built;
    char why[ERR_MSG_MAX_LEN];
    unsigned long long why_length;
    ReviewAsk next;
    int waits;
    int here;
} ReviewRead;

static ReviewRead s_read;

// The work state of one open: the lists that git gives, and the review. Also the arrays that put the pieces in groups
// and in the order that the rows show them
typedef struct
{
    CliRepositories repositories;
    CliTouchedList touched;
    CliChangedList changed;
    CliReview review;
    unsigned int caller_first[CLI_REVIEW_PIECES];
    unsigned int caller_count[CLI_REVIEW_PIECES];
    unsigned int caller[CLI_REVIEW_CALLS];
    unsigned int group[CLI_REVIEW_PIECES];
    unsigned int group_first[CLI_REVIEW_PIECES + 1u];
    unsigned int members[CLI_REVIEW_PIECES];
    unsigned int queue[CLI_REVIEW_PIECES];
    unsigned char visited[CLI_REVIEW_PIECES];
    unsigned int stack[CLI_REVIEW_CALLS];
    unsigned int order[CLI_REVIEW_PIECES];
    unsigned int groups;
} ReviewWork;

// One side of a piece as its rows read it: its text, its bytes, and the place of its text in the texts cell. Also the
// start of the line that comes next, and that line's number
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned int place;
    unsigned long long at;
    unsigned int line;
} ReviewSide;

typedef struct
{
    ReviewOpen *open;
    ReviewWork *work;
    PlatformText *files;
    const char *root;
    const char *id;
    const char *at;
    const char *path;
    const char *was_path;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    ReviewKept *kept;
    unsigned int *count;
    char *texts;
    unsigned long long *texts_used;
    unsigned int piece;
    const char *text;
    unsigned long long size;
    unsigned int type;
    unsigned int *at_out;
    unsigned long long *size_out;
    Lines *lines;
    unsigned char **cell_out;
    ReviewSide *side;
    unsigned int line;
    unsigned int path_at;
} ReviewCtx;

// the cells of the review `open` given back, and no review open there
static void review_released(ReviewOpen *open)
{
    if (open->rows_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(open->rows_cell, g_review_owner);
    }
    if (open->texts_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(open->texts_cell, g_review_owner);
    }
    open->rows_cell = EMBED_NULL;
    open->texts_cell = EMBED_NULL;
    open->texts_bytes = 0ULL;
    open->rows = 0u;
    open->open = 0;
}

// `size` bytes of `text` put after the files' texts in `files`, with a zero after them: their place
EMBED_INLINE unsigned int files_put(const ReviewCtx *args)
{
    // the files' texts stop at CLI_REVIEW_TEXT bytes, which an unsigned int counts
    const unsigned int place = (unsigned int)platform_text_size(args->files);
    mmgr_line_put_n(&args->files->line, args->text, args->size);
    mmgr_line_ch(&args->files->line, '\0');
    return place;
}

// a file of the change put after the files: its path now and before, each after `at`. EMBED_NULL where the files are
// full
EMBED_INLINE CliReviewFile *file_begun(const ReviewCtx *args)
{
    CliReview *const review = &args->work->review;
    if (review->files >= CLI_REVIEW_FILES)
    {
        return EMBED_NULL;
    }
    char joined[PATH_MAX_LEN];
    CliReviewFile *const file = &review->file[review->files];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    mmgr_line_put(&line, args->at);
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
    file->path = EMBED_CALL(files_put, ReviewCtx, .files = args->files, .text = joined, .size = line.at);
    line.at = 0ULL;
    mmgr_line_put(&line, args->at);
    mmgr_line_put(&line, args->was_path);
    (void)mmgr_line_finish(&line);
    file->was_path = EMBED_CALL(files_put, ReviewCtx, .files = args->files, .text = joined, .size = line.at);
    file->has_was = 0;
    file->has_now = 0;
    review->files += 1u;
    return file;
}

// A text that git reads, put after the files' texts, with its place into `at_out` and its bytes into `size_out`. That
// is the file `path` as the last commit has it where `type` is 0. It is the file as commit `id` has it where `type` is
// 1, and as its first parent has it where `type` is 2. 1 where the call stored it
EMBED_INLINE int git_text_put(const ReviewCtx *args)
{
    PlatformText text;
    platform_text_begun(&text, CLI_REVIEW_TEXT_CAPACITY, platform_place_g_review_owner, PLATFORM_TIER_TEMPORARY);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea quiet = {why, EMBED_SIZEOF(why), 0ULL};
    int read = 0;
    if (args->type == 0u)
    {
        read = EMBED_CALL(cli_git_root_file_stage.head_text, CliGitRootFileStageCfg, .root = args->root,
                          .file = args->path, .out = &text.line);
    }
    else if (args->type == 1u)
    {
        read = EMBED_CALL(cli_git_root_file.text_at, CliGitRootFileCfg, .root = args->root, .file = args->path,
                          .out = &text.line, .err_msg = &quiet, .id = args->id);
    }
    else
    {
        read = EMBED_CALL(cli_git_root_file.text_before, CliGitRootFileCfg, .root = args->root, .file = args->path,
                          .out = &text.line, .err_msg = &quiet, .id = args->id);
    }
    const int stored = read && mmgr_line_ok(&text.line);
    if (stored)
    {
        *args->size_out = platform_text_size(&text);
        *args->at_out = EMBED_CALL(files_put, ReviewCtx, .files = args->files, .text = platform_text_bytes(&text),
                                   .size = *args->size_out);
    }
    platform_text_ended(&text);
    return stored;
}

// The files that commit `id` changed against its first parent, in the first repository of the tree that holds it, each
// with its texts. 1, or 0 with why in `err_msg`
EMBED_INLINE int commit_read(const ReviewCtx *args)
{
    ReviewWork *const work = args->work;
    EMBED_CALL(cli_git_root_found_repositories.repositories, CliGitRootFoundRepositoriesCfg, .root = args->root,
               .found_repositories_pointer = &work->repositories);
    const char *repo = EMBED_NULL;
    char folder[PATH_MAX_LEN];
    for (unsigned int at = 0u; (repo == EMBED_NULL) && (at < work->repositories.count); at += 1u)
    {
        const char *const path =
            EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &work->repositories.text,
                       .at = work->repositories.item[at].path);
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = path, .joined = folder);
        EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &work->touched.text);
        work->touched.count = 0u;
        if (EMBED_CALL(cli_git_root_err_msg.touch, CliGitRootErrMsgCfg, .root = folder, .id = args->id,
                       .found_touched_list_pointer = &work->touched, .err_msg = &unread) &&
            (work->touched.count > 0u))
        {
            repo = path;
        }
    }
    if (repo == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "git-branches.not-commit",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->id},
                                               .count = 1u});
        return 0;
    }
    char prefix[PATH_MAX_LEN];
    VerbaLinea before = {prefix, EMBED_SIZEOF(prefix), 0ULL};
    if (repo[0] != '\0')
    {
        mmgr_line_put(&before, repo);
        mmgr_line_ch(&before, '/');
    }
    (void)mmgr_line_finish(&before);
    for (unsigned int index = 0u; index < work->touched.count; index += 1u)
    {
        const CliTouched *const one = &work->touched.item[index];
        const char *const path = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                            .text_read = &work->touched.text, .at = one->path);
        const char *const was = one->has_was ? EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                                          .text_read = &work->touched.text, .at = one->was)
                                             : path;
        CliReviewFile *const file = EMBED_CALL(file_begun, ReviewCtx, .work = work, .files = args->files, .at = prefix,
                                               .path = path, .was_path = was);
        if (file == EMBED_NULL)
        {
            break;
        }
        file->has_was = (one->state != 'A') &&
                        EMBED_CALL(git_text_put, ReviewCtx, .files = args->files, .root = folder, .id = args->id,
                                   .path = was, .type = 2u, .at_out = &file->was, .size_out = &file->was_size);
        file->has_now = (one->state != 'D') &&
                        EMBED_CALL(git_text_put, ReviewCtx, .files = args->files, .root = folder, .id = args->id,
                                   .path = path, .type = 1u, .at_out = &file->now, .size_out = &file->now_size);
    }
    return 1;
}

// The files of the tree that differ from the last commit, each as the last commit has it and as the disk has it. A
// file with a zero byte on the disk reads as no text there
EMBED_INLINE void tree_read(const ReviewCtx *args)
{
    ReviewWork *const work = args->work;
    EMBED_CALL(cli_git_root_repos.change, CliGitRootReposCfg, .root = args->root, .repos = EMBED_NULL, .count = 0u,
               .named = 0, .found_changed_list_pointer = &work->changed);
    for (unsigned int index = 0u; index < work->changed.count; index += 1u)
    {
        const char *const path = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg,
                                            .text_read = &work->changed.text, .at = work->changed.item[index].path);
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
        if ((length == 0ULL) || (path[length - 1ULL] == '/'))
        {
            continue;
        }
        CliReviewFile *const file = EMBED_CALL(file_begun, ReviewCtx, .work = work, .files = args->files, .at = "",
                                               .path = path, .was_path = path);
        if (file == EMBED_NULL)
        {
            break;
        }
        file->has_was = EMBED_CALL(git_text_put, ReviewCtx, .files = args->files, .root = args->root, .path = path,
                                   .type = 0u, .at_out = &file->was, .size_out = &file->was_size);
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = path, .joined = full);
        Reply mapped = {EMBED_NULL, 0ULL};
        if (EMBED_CALL(reply_path.read, ReplyPathCfg, .path = full, .reply_out = &mapped))
        {
            if ((mapped.size == 0ULL) ||
                (memor.chr(&(MemoriaCfg){.src = mapped.text, .val = '\0', .bytes = mapped.size}) == EMBED_NULL))
            {
                file->now =
                    EMBED_CALL(files_put, ReviewCtx, .files = args->files, .text = mapped.text, .size = mapped.size);
                file->now_size = mapped.size;
                file->has_now = 1;
            }
            EMBED_CALL(reply_path.let_go, ReplyPathCfg, .path = full, .reply_out = &mapped);
        }
    }
}

// The pieces put in groups of those that call one another, and each group in the order that it reads. A group starts
// from each piece that no other in it calls, then from every piece. A depth first walk puts what a piece calls after
// it. The groups come in the order of their first pieces, and `order` holds every piece once
EMBED_INLINE void pieces_ordered(const ReviewCtx *args)
{
    ReviewWork *const work = args->work;
    const CliReview *const review = &work->review;
    const unsigned int count = review->pieces;
    const CliReviewPiece *const piece = review->piece;
    memor.set(&(MemoriaCfg){.dst = work->caller_count, .val = 0, .bytes = count * EMBED_SIZEOF(unsigned int)});
    for (unsigned int at = 0u; at < review->calls; at += 1u)
    {
        work->caller_count[review->call[at]] += 1u;
    }
    unsigned int first = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        work->caller_first[at] = first;
        first += work->caller_count[at];
        work->caller_count[at] = 0u;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int call = piece[at].first; call < (piece[at].first + piece[at].count); call += 1u)
        {
            const unsigned int to = review->call[call];
            work->caller[work->caller_first[to] + work->caller_count[to]] = at;
            work->caller_count[to] += 1u;
        }
    }
    // each piece's group by a breadth first walk of the calls either way, the groups in the order of their first pieces
    memor.set(&(MemoriaCfg){.dst = work->group, .val = 0xff, .bytes = count * EMBED_SIZEOF(unsigned int)});
    work->groups = 0u;
    for (unsigned int start = 0u; start < count; start += 1u)
    {
        if (work->group[start] != CLI_REVIEW_NONE)
        {
            continue;
        }
        unsigned int head = 0u;
        unsigned int tail = 1u;
        work->queue[0] = start;
        work->group[start] = work->groups;
        while (head < tail)
        {
            const unsigned int at = work->queue[head];
            head += 1u;
            for (unsigned int side = 0u; side < 2u; side += 1u)
            {
                const unsigned int from = (side == 0u) ? piece[at].first : work->caller_first[at];
                const unsigned int many = (side == 0u) ? piece[at].count : work->caller_count[at];
                for (unsigned int one = 0u; one < many; one += 1u)
                {
                    const unsigned int next = (side == 0u) ? review->call[from + one] : work->caller[from + one];
                    if (work->group[next] == CLI_REVIEW_NONE)
                    {
                        work->group[next] = work->groups;
                        work->queue[tail] = next;
                        tail += 1u;
                    }
                }
            }
        }
        work->groups += 1u;
    }
    // each group's members in the order of their places, by a count of each group
    memor.set(
        &(MemoriaCfg){.dst = work->group_first, .val = 0, .bytes = (work->groups + 1u) * EMBED_SIZEOF(unsigned int)});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        work->group_first[work->group[at] + 1u] += 1u;
    }
    for (unsigned int group = 0u; group < work->groups; group += 1u)
    {
        work->group_first[group + 1u] += work->group_first[group];
    }
    memor.set(&(MemoriaCfg){.dst = work->queue, .val = 0, .bytes = (work->groups + 1u) * EMBED_SIZEOF(unsigned int)});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int group = work->group[at];
        work->members[work->group_first[group] + work->queue[group]] = at;
        work->queue[group] += 1u;
    }
    memor.set(&(MemoriaCfg){.dst = work->visited, .val = 0, .bytes = count});
    unsigned int written = 0u;
    for (unsigned int group = 0u; group < work->groups; group += 1u)
    {
        for (unsigned int pass = 0u; pass < 2u; pass += 1u)
        {
            for (unsigned int member = work->group_first[group]; member < work->group_first[group + 1u]; member += 1u)
            {
                const unsigned int root = work->members[member];
                if ((pass == 0u) && (work->caller_count[root] != 0u))
                {
                    continue;
                }
                unsigned int stacked = 1u;
                work->stack[0] = root;
                while (stacked > 0u)
                {
                    stacked -= 1u;
                    const unsigned int at = work->stack[stacked];
                    if (work->visited[at])
                    {
                        continue;
                    }
                    work->visited[at] = 1u;
                    work->order[written] = at;
                    written += 1u;
                    for (unsigned int call = piece[at].count; (call > 0u) && (stacked < CLI_REVIEW_CALLS); call -= 1u)
                    {
                        work->stack[stacked] = review->call[piece[at].first + call - 1u];
                        stacked += 1u;
                    }
                }
            }
        }
    }
}

// the lines of `size` bytes of `text`: one more than its newlines, and none for an empty text
EMBED_INLINE unsigned int lines_counted(const ReviewCtx *args)
{
    if (args->size == 0ULL)
    {
        return 0u;
    }
    unsigned int lines = 1u;
    for (unsigned long long at = 0ULL; at < args->size; lines += 1u)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = args->text + at, .val = '\n', .bytes = args->size - at});
        if (newline == EMBED_NULL)
        {
            break;
        }
        // the newline lies in the text, at or past `at`
        at = (unsigned long long)(newline - args->text) + 1ULL;
    }
    return lines;
}

// the head row's text of the piece `piece` written after `out`: how the change touched it, its type and its name.
// Then the path that it moved from where it has one, its path and its line from 1
EMBED_INLINE void head_written(const ReviewCtx *args)
{
    const CliReview *const review = &args->work->review;
    const CliReviewPiece *const piece = &review->piece[args->piece];
    mmgr_line_put(args->out, piece->how);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_put(args->out, review->texts + piece->type);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_put(args->out, review->texts + piece->name);
    mmgr_line_put(args->out, " \xc2\xb7 ");
    if (piece->has_from)
    {
        mmgr_line_put(args->out, review->texts + piece->from);
        mmgr_line_put(args->out, " \xe2\x86\x92 ");
    }
    mmgr_line_put(args->out, review->texts + piece->path);
    mmgr_line_ch(args->out, ':');
    mmgr_line_decimal(args->out, piece->line + 1u, 0u);
}

// how the change touched the piece `piece`, as one of CLI_REVIEW_HOW_*
EMBED_INLINE unsigned int how_of(const ReviewCtx *args)
{
    const char *const how = args->work->review.piece[args->piece].how;
    unsigned int found = CLI_REVIEW_HOW_CHANGED;
    if (cellul.eq(&(CatenaFinitaCfg){.src = how, .other = "added", .cap = 16ULL}))
    {
        found = CLI_REVIEW_HOW_ADDED;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = how, .other = "removed", .cap = 16ULL}))
    {
        found = CLI_REVIEW_HOW_REMOVED;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = how, .other = "moved", .cap = 16ULL}))
    {
        found = CLI_REVIEW_HOW_MOVED;
    }
    return found;
}

// The changes that the diff passes: four numbers each, the newer text's first line and the line after its last, then
// the older's. Also how many, and how many fit
typedef struct
{
    unsigned int *hunk;
    unsigned int hunks;
    unsigned int capacity;
} ReviewHunks;

static void hunk_found(const EachHunkCfg *args)
{
    ReviewHunks *const found = args->context;
    if (found->hunks >= found->capacity)
    {
        return;
    }
    unsigned int *const hunk = found->hunk + (4u * found->hunks);
    hunk[0] = args->now_from;
    hunk[1] = args->now_to;
    hunk[2] = args->then_from;
    hunk[3] = args->then_to;
    found->hunks += 1u;
}

// `size` bytes of `text` laid as lines of units into a cell of the call alone, into `lines`, with the cell into
// `cell_out`. 1, or 0 where the cells cannot meet it
EMBED_INLINE int lines_positioned(const ReviewCtx *args)
{
    Lines *const lines = args->lines;
    *lines = (Lines){0};
    const unsigned long long count =
        (unsigned long long)EMBED_CALL(lines_counted, ReviewCtx, .text = args->text, .size = args->size) + 1ULL;
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((16ULL * count) + (2ULL * args->size) + 2ULL, g_review_owner);
    *args->cell_out = cell;
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    lines->start = (unsigned long long *)(void *)cell;
    lines->length = lines->start + count;
    lines->unit = (unsigned short *)(void *)(lines->length + count);
    lines->units_max = args->size + 1ULL;
    // a piece's lines are far fewer than an unsigned int counts
    lines->lines_max = (unsigned int)count;
    EMBED_CALL(document_text_size.lines_get, DocumentTextSizeCfg, .text = args->text, .size = args->size,
               .lines_out = lines);
    return !lines->full;
}

// The next line of `side` put as a row of `type` after the rows where `kept` is not EMBED_NULL, and counted. Its line
// in the file is `line`, and its file's path is at `path_at`. A carriage return at its end stays out of its text
EMBED_INLINE void line_row(const ReviewCtx *args)
{
    ReviewSide *const side = args->side;
    const char *const from = side->text + side->at;
    const unsigned long long left = side->size - side->at;
    const char *const newline = memor.chr(&(MemoriaCfg){.src = from, .val = '\n', .bytes = left});
    // the newline lies in the side's text, at or past its start
    const unsigned long long whole = (newline != EMBED_NULL) ? (unsigned long long)(newline - from) : left;
    const unsigned long long length = ((whole != 0ULL) && (from[whole - 1ULL] == '\r')) ? (whole - 1ULL) : whole;
    if (args->kept != EMBED_NULL)
    {
        // a line's place and bytes lie inside the texts, which an unsigned int counts
        args->kept[*args->count] = (ReviewKept){
            args->type, 0u, args->line, args->path_at, side->place + (unsigned int)side->at, (unsigned int)length};
    }
    *args->count += 1u;
    side->at += whole + ((newline != EMBED_NULL) ? 1ULL : 0ULL);
    side->line += 1u;
}

// The rows of the piece `piece`, put after the rows where `kept` is not EMBED_NULL, and counted, with the bytes of its
// head into `texts_used`. Its head row comes first, then its lines. The lines of a piece added or taken out come alone.
// Those of another come as the shortest edit of its two texts. Texts too far apart show each line as taken out and put
// in. 1, or 0 where the cells cannot meet the edit
EMBED_INLINE int piece_rows(const ReviewCtx *args)
{
    const CliReview *const review = &args->work->review;
    const CliReviewPiece *const piece = &review->piece[args->piece];
    const unsigned int how = EMBED_CALL(how_of, ReviewCtx, .work = args->work, .piece = args->piece);
    char head[REVIEW_HEAD_MAX];
    VerbaLinea written = {head, EMBED_SIZEOF(head), 0ULL};
    EMBED_CALL(head_written, ReviewCtx, .work = args->work, .piece = args->piece, .out = &written);
    const unsigned long long length = mmgr_line_ok(&written) ? written.at : 0ULL;
    if (args->kept != EMBED_NULL)
    {
        // the texts cell holds the pieces' texts and then the heads, below what an unsigned int counts
        args->kept[*args->count] = (ReviewKept){
            CLI_REVIEW_ROW_PIECE, how, piece->line, piece->path, (unsigned int)*args->texts_used, (unsigned int)length};
        memor.cpy(&(MemoriaCfg){.dst = args->texts + *args->texts_used, .src = head, .bytes = length});
    }
    *args->count += 1u;
    *args->texts_used += length;
    ReviewSide was = {review->texts + piece->was, 0ULL, piece->was, 0ULL, 0u};
    ReviewSide now = {review->texts + piece->now, 0ULL, piece->now, 0ULL, 0u};
    was.size = cellul.len(&(CatenaFinitaCfg){.src = was.text, .cap = CLI_REVIEW_TEXTS_MAX});
    now.size = cellul.len(&(CatenaFinitaCfg){.src = now.text, .cap = CLI_REVIEW_TEXTS_MAX});
    const unsigned int was_lines = EMBED_CALL(lines_counted, ReviewCtx, .text = was.text, .size = was.size);
    const unsigned int now_lines = EMBED_CALL(lines_counted, ReviewCtx, .text = now.text, .size = now.size);
    if (how == CLI_REVIEW_HOW_ADDED)
    {
        while (now.line < now_lines)
        {
            EMBED_CALL(line_row, ReviewCtx, .kept = args->kept, .count = args->count, .type = CLI_REVIEW_ROW_ADDED,
                       .side = &now, .line = piece->line + now.line, .path_at = piece->path);
        }
        return 1;
    }
    if (how == CLI_REVIEW_HOW_REMOVED)
    {
        while (was.line < was_lines)
        {
            EMBED_CALL(line_row, ReviewCtx, .kept = args->kept, .count = args->count, .type = CLI_REVIEW_ROW_REMOVED,
                       .side = &was, .line = CLI_REVIEW_NONE, .path_at = piece->path);
        }
        return 1;
    }
    Lines lines[2];
    unsigned char *cells[2] = {EMBED_NULL, EMBED_NULL};
    ReviewHunks found = {EMBED_NULL, 0u, 0u};
    const unsigned long long capacity = (unsigned long long)was_lines + now_lines + 1ULL;
    int ready = EMBED_CALL(lines_positioned, ReviewCtx, .text = was.text, .size = was.size, .lines = &lines[0],
                           .cell_out = &cells[0]) &&
                EMBED_CALL(lines_positioned, ReviewCtx, .text = now.text, .size = now.size, .lines = &lines[1],
                           .cell_out = &cells[1]);
    if (ready)
    {
        found.hunk = g_platform_guard->temporary_buf_alloc(16ULL * capacity, g_review_owner);
        ready = found.hunk != EMBED_NULL;
    }
    // a piece's lines are far fewer than an unsigned int counts
    found.capacity = (unsigned int)capacity;
    const int changed = ready && EMBED_CALL(document_out_then.line_changes, DocumentOutThenCfg, .then = &lines[0],
                                            .now = &lines[1], .each = hunk_found, .context = &found);
    if (ready && !changed)
    {
        found.hunks = 1u;
        found.hunk[0] = 0u;
        found.hunk[1] = now_lines;
        found.hunk[2] = 0u;
        found.hunk[3] = was_lines;
    }
    for (unsigned int at = 0u; ready && (at <= found.hunks); at += 1u)
    {
        const unsigned int *const hunk = (at < found.hunks) ? (found.hunk + (4u * at)) : EMBED_NULL;
        const unsigned int now_from = (hunk != EMBED_NULL) ? hunk[0] : now_lines;
        while ((now.line < now_from) && (now.line < now_lines))
        {
            // a line both texts share moves the older side on with it
            EMBED_CALL(line_row, ReviewCtx, .kept = args->kept, .count = args->count, .type = CLI_REVIEW_ROW_SAME,
                       .side = &now, .line = piece->line + now.line, .path_at = piece->path);
            const char *const newline =
                memor.chr(&(MemoriaCfg){.src = was.text + was.at, .val = '\n', .bytes = was.size - was.at});
            // the newline lies in the older text, at or past its start
            was.at = (newline != EMBED_NULL) ? ((unsigned long long)(newline - was.text) + 1ULL) : was.size;
            was.line += 1u;
        }
        if (hunk == EMBED_NULL)
        {
            break;
        }
        while ((was.line < hunk[3]) && (was.line < was_lines))
        {
            EMBED_CALL(line_row, ReviewCtx, .kept = args->kept, .count = args->count, .type = CLI_REVIEW_ROW_REMOVED,
                       .side = &was, .line = CLI_REVIEW_NONE, .path_at = piece->path);
        }
        while ((now.line < hunk[1]) && (now.line < now_lines))
        {
            EMBED_CALL(line_row, ReviewCtx, .kept = args->kept, .count = args->count, .type = CLI_REVIEW_ROW_ADDED,
                       .side = &now, .line = piece->line + now.line, .path_at = piece->path);
        }
    }
    g_platform_guard->buf_release(found.hunk, g_review_owner);
    g_platform_guard->buf_release(cells[0], g_review_owner);
    g_platform_guard->buf_release(cells[1], g_review_owner);
    return ready;
}

// a gap row put after the rows where `kept` is not EMBED_NULL, and counted
EMBED_INLINE void gap_row(const ReviewCtx *args)
{
    if (args->kept != EMBED_NULL)
    {
        args->kept[*args->count] = (ReviewKept){CLI_REVIEW_ROW_GAP, 0u, CLI_REVIEW_NONE, 0u, 0u, 0u};
    }
    *args->count += 1u;
}

// Every row put after the rows where `kept` is not EMBED_NULL, and counted, with the bytes of their texts into
// `texts_used`. The pieces come in their order, with a gap row before each group past the first. Then come the files
// named apart. 1, or 0 where the cells cannot meet a piece's edit
EMBED_INLINE int rows_laid(const ReviewCtx *args)
{
    ReviewWork *const work = args->work;
    const CliReview *const review = &work->review;
    *args->count = 0u;
    *args->texts_used = review->texts_used;
    for (unsigned int at = 0u; at < review->pieces; at += 1u)
    {
        const unsigned int piece = work->order[at];
        if ((at != 0u) && (work->group[piece] != work->group[work->order[at - 1u]]))
        {
            EMBED_CALL(gap_row, ReviewCtx, .kept = args->kept, .count = args->count);
        }
        if (!EMBED_CALL(piece_rows, ReviewCtx, .work = work, .piece = piece, .kept = args->kept, .count = args->count,
                        .texts = args->texts, .texts_used = args->texts_used))
        {
            return 0;
        }
    }
    if ((review->others != 0u) && (review->pieces != 0u))
    {
        EMBED_CALL(gap_row, ReviewCtx, .kept = args->kept, .count = args->count);
    }
    for (unsigned int at = 0u; at < review->others; at += 1u)
    {
        const char *const path = review->text + review->other[at];
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
        // the texts cell holds the paths after the heads, below what an unsigned int counts
        const unsigned int place = (unsigned int)*args->texts_used;
        if (args->kept != EMBED_NULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = args->texts + place, .src = path, .bytes = length});
            args->texts[place + length] = '\0';
            args->kept[*args->count] = (ReviewKept){CLI_REVIEW_ROW_OTHER, 0u, 0u, place, place, (unsigned int)length};
        }
        *args->count += 1u;
        *args->texts_used += length + 1ULL;
    }
    return 1;
}

// the bar's two sentences written into `open` for the change of the tree, or of commit `id` where it is not EMBED_NULL
EMBED_INLINE void sentences_written(const ReviewCtx *args)
{
    VerbaLinea sides = {args->open->sides, EMBED_SIZEOF(args->open->sides), 0ULL};
    VerbaLinea empty = {args->open->empty, EMBED_SIZEOF(args->open->empty), 0ULL};
    if (args->id == EMBED_NULL)
    {
        mmgr_line_put(&sides, command_line_message("diff-view-open.last-commit-then-working"));
        mmgr_line_put(&empty, command_line_message("diff-view-open.no-changes-since-commit"));
    }
    else
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = NAME_MAX_LEN});
        command_line_message_put(
            &(MessageCfg){.id = "diff-view-open.commit",
                          .out = &sides,
                          .names = (const char *const[]){"commit"},
                          .values = (const char *const[]){args->id},
                          .sizes = (const unsigned long long[]){(length < REVIEW_SHORT_ID) ? length : REVIEW_SHORT_ID},
                          .count = 1u});
        mmgr_line_put(&empty, command_line_message("diff-view-open.texts-same"));
    }
    args->open->sides[mmgr_line_ok(&sides) ? sides.at : 0ULL] = '\0';
    args->open->empty[mmgr_line_ok(&empty) ? empty.at : 0ULL] = '\0';
}

// The review's rows laid from `work` and kept in the cells of `open`. The first pass counts the rows and the bytes of
// their texts, and the second lays them into cells of those sizes. 1, or 0 where the cells cannot meet them
EMBED_INLINE int rows_kept(const ReviewCtx *args)
{
    ReviewWork *const work = args->work;
    const CliReview *const review = &work->review;
    unsigned int count = 0u;
    unsigned long long texts_used = 0ULL;
    if (!EMBED_CALL(rows_laid, ReviewCtx, .work = work, .kept = EMBED_NULL, .count = &count, .texts_used = &texts_used))
    {
        return 0;
    }
    const unsigned long long rows_bytes = ((unsigned long long)count * EMBED_SIZEOF(ReviewKept)) + 1ULL;
    const unsigned long long texts_bytes = texts_used + 1ULL;
    ReviewKept *const kept = g_platform_guard->temporary_buf_alloc(rows_bytes, g_review_owner);
    char *const texts = g_platform_guard->temporary_buf_alloc(texts_bytes, g_review_owner);
    int laid = (kept != EMBED_NULL) && (texts != EMBED_NULL);
    if (laid)
    {
        memor.cpy(&(MemoriaCfg){.dst = texts, .src = review->texts, .bytes = review->texts_used});
        laid = EMBED_CALL(rows_laid, ReviewCtx, .work = work, .kept = kept, .count = &count, .texts = texts,
                          .texts_used = &texts_used);
        texts[texts_used] = '\0';
    }
    if (laid)
    {
        args->open->rows_cell = g_platform_guard->movable_buf_alloc(rows_bytes, g_review_owner);
        args->open->texts_cell = g_platform_guard->movable_buf_alloc(texts_bytes, g_review_owner);
        laid = (args->open->rows_cell != EMBED_NULL) && (args->open->texts_cell != EMBED_NULL);
    }
    if (laid)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = args->open->rows_cell, .offset = 0ULL, .src = kept, .bytes = rows_bytes - 1ULL});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->open->texts_cell, .offset = 0ULL, .src = texts, .bytes = texts_bytes});
        args->open->rows = count;
        args->open->texts_bytes = texts_bytes;
    }
    g_platform_guard->buf_release(kept, g_review_owner);
    g_platform_guard->buf_release(texts, g_review_owner);
    return laid;
}

// the reason that the cells cannot meet the review, written after `err_msg`
EMBED_INLINE void memory_refused(const ReviewCtx *args)
{
    command_line_message_put(
        &(MessageCfg){.id = "archive-path.not-enough-memory",
                      .out = args->err_msg,
                      .names = (const char *const[]){"what"},
                      .values = (const char *const[]){command_line_message("menu.git.review-structure")},
                      .count = 1u});
}

// The review compared, its pieces ordered and its rows kept, with the bar's sentences for commit `id`. The pieces'
// texts and the calls take one cell, and the comparison takes another. 1, or 0 with why in `err_msg`
EMBED_INLINE int review_compared(const ReviewCtx *args)
{
    ReviewWork *const work = args->work;
    CliReview *const review = &work->review;
    const unsigned long long texts_bytes = cli_review_texts_bytes(review) + 1ULL;
    unsigned int *const calls =
        (texts_bytes <= CLI_REVIEW_TEXTS_MAX)
            ? g_platform_guard->temporary_buf_alloc(
                  ((unsigned long long)CLI_REVIEW_CALLS * EMBED_SIZEOF(unsigned int)) + texts_bytes, g_review_owner)
            : EMBED_NULL;
    void *const compared = (calls != EMBED_NULL)
                               ? g_platform_guard->temporary_buf_alloc(cli_review_compared_bytes(), g_review_owner)
                               : EMBED_NULL;
    int compared_whole = compared != EMBED_NULL;
    if (compared_whole)
    {
        review->call = calls;
        review->texts = (char *)(void *)(calls + CLI_REVIEW_CALLS);
        review->texts_capacity = texts_bytes;
        review->compared = compared;
        cli_review_compare(review);
        EMBED_CALL(pieces_ordered, ReviewCtx, .work = work);
        EMBED_CALL(sentences_written, ReviewCtx, .open = args->open, .id = args->id);
        compared_whole = EMBED_CALL(rows_kept, ReviewCtx, .open = args->open, .work = work);
    }
    if (!compared_whole)
    {
        review_released(args->open);
        EMBED_CALL(memory_refused, ReviewCtx, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release(compared, g_review_owner);
    g_platform_guard->buf_release(calls, g_review_owner);
    return compared_whole;
}

// The change of the tree at `root`, or of its commit `id`, read into the review `open`. 1, or 0 with why in
// `err_msg`, and `open` then has no review
static int review_read(const ReviewCtx *args)
{
    ReviewWork *const work = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(ReviewWork), g_review_owner);
    if (work == EMBED_NULL)
    {
        EMBED_CALL(memory_refused, ReviewCtx, .err_msg = args->err_msg);
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = work, .val = 0, .bytes = EMBED_SIZEOF(ReviewWork)});
    CliReview *const review = &work->review;
    PlatformText files;
    platform_text_begun(&files, CLI_REVIEW_TEXT, platform_place_g_review_owner, PLATFORM_TIER_MOVABLE);
    int opened = 1;
    if (args->id != EMBED_NULL)
    {
        opened = EMBED_CALL(commit_read, ReviewCtx, .work = work, .files = &files, .root = args->root, .id = args->id,
                            .err_msg = args->err_msg);
    }
    else
    {
        EMBED_CALL(tree_read, ReviewCtx, .work = work, .files = &files, .root = args->root);
    }
    // the files' texts past CLI_REVIEW_TEXT bytes, or a copy that the pool cannot meet, refuse the review
    const int whole = mmgr_line_ok(&files.line) && (platform_text_bytes(&files) != EMBED_NULL);
    if (opened && !whole)
    {
        EMBED_CALL(memory_refused, ReviewCtx, .err_msg = args->err_msg);
        opened = 0;
    }
    if (opened)
    {
        review->text = files.view;
        // the files' texts stop at CLI_REVIEW_TEXT bytes, which an unsigned int counts
        review->used = (unsigned int)platform_text_size(&files);
        review->text_capacity = (unsigned long long)review->used + 1ULL;
        opened = EMBED_CALL(review_compared, ReviewCtx, .open = args->open, .work = work, .id = args->id,
                            .err_msg = args->err_msg);
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &work->repositories.text);
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &work->touched.text);
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &work->changed.text);
    platform_text_ended(&files);
    g_platform_guard->buf_release(work, g_review_owner);
    args->open->open = opened;
    return opened;
}

// the ask of the read, read by the thread that runs the work
static void review_gathered(void *context)
{
    // Explicit cast reads the context as the read that the work names
    ReviewRead *const read = (ReviewRead *)context;
    VerbaLinea why = {read->why, EMBED_SIZEOF(read->why), 0ULL};
    (void)EMBED_CALL(review_read, ReviewCtx, .open = &read->built, .root = read->ask.root,
                     .id = read->ask.named ? read->ask.commit : EMBED_NULL, .err_msg = &why);
    read->why_length = mmgr_line_finish(&why);
}

// The ask that waits given to a worker. Where no worker runs, this thread reads the change
static void review_begun(void)
{
    s_read.waits = 0;
    s_read.ask = s_read.next;
    s_read.work.run = review_gathered;
    s_read.work.context = &s_read;
    if (!cli_git_work_begin(&s_read.work))
    {
        review_gathered(&s_read);
        s_read.here = 1;
    }
}

int cli_review_begin(const CliReviewOpenCfg *args)
{
    s_read.next.named = args->commit != EMBED_NULL;
    VerbaLinea root = {s_read.next.root, EMBED_SIZEOF(s_read.next.root), 0ULL};
    VerbaLinea commit = {s_read.next.commit, EMBED_SIZEOF(s_read.next.commit), 0ULL};
    mmgr_line_put(&root, args->root);
    mmgr_line_put(&commit, s_read.next.named ? args->commit : "");
    const int fits = mmgr_line_ok(&root) && mmgr_line_ok(&commit);
    (void)mmgr_line_finish(&root);
    (void)mmgr_line_finish(&commit);
    if (!fits)
    {
        command_line_message_put(&(MessageCfg){.id = "git-branches.not-commit",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){s_read.next.named ? args->commit : ""},
                                               .count = 1u});
        return 0;
    }
    s_read.waits = 1;
    if (!s_read.work.going && !s_read.here)
    {
        review_begun();
    }
    return 1;
}

int cli_review_ended(const CliReviewOpenCfg *args)
{
    if (!s_read.here && !cli_git_work_ended(&s_read.work))
    {
        return 0;
    }
    s_read.here = 0;
    if (s_read.waits)
    {
        // a later ask took the place of this one
        review_released(&s_read.built);
        review_begun();
        return 0;
    }
    if ((args->root == EMBED_NULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = s_read.ask.root, .other = args->root, .cap = PATH_MAX_LEN}))
    {
        // the window opened another tree since
        review_released(&s_read.built);
        return 0;
    }
    *args->open_out = s_read.built.open;
    if (s_read.built.open)
    {
        review_released(&s_open);
        s_open = s_read.built;
        s_read.built = (ReviewOpen){0};
    }
    else
    {
        mmgr_line_put_n(args->err_msg, s_read.why, s_read.why_length);
    }
    return 1;
}

int cli_review_reading(const CliReviewOpenCfg *args)
{
    (void)args;
    return s_read.work.going || s_read.here;
}

void cli_review_close(const CliReviewOpenCfg *args)
{
    (void)args;
    review_released(&s_open);
}

int cli_review_is_open(const CliReviewOpenCfg *args)
{
    (void)args;
    return s_open.open;
}

unsigned int cli_review_rows(const CliReviewRowCfg *args)
{
    (void)args;
    return s_open.open ? s_open.rows : 0u;
}

int cli_review_row(const CliReviewRowCfg *args)
{
    CliReviewRow *const row = args->row_out;
    if (!s_open.open || (args->at >= s_open.rows))
    {
        return 0;
    }
    ReviewKept kept;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_open.rows_cell,
                            .offset = (unsigned long long)args->at * EMBED_SIZEOF(ReviewKept),
                            .dst = &kept,
                            .bytes = EMBED_SIZEOF(kept)});
    row->type = kept.type;
    row->how = kept.how;
    row->line = kept.line;
    row->path[0] = '\0';
    if ((kept.type != CLI_REVIEW_ROW_GAP) && (kept.path < s_open.texts_bytes))
    {
        const unsigned long long left = s_open.texts_bytes - kept.path;
        const unsigned long long bytes = (left < PATH_MAX_LEN) ? left : PATH_MAX_LEN;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_open.texts_cell, .offset = kept.path, .dst = row->path, .bytes = bytes});
        // the texts cell ends in a zero, and a path cut at the max ends in one here
        row->path[PATH_MAX_LEN - 1u] = '\0';
    }
    const unsigned long long length =
        (kept.length < (CLI_REVIEW_ROW_TEXT_MAX - 1u)) ? kept.length : (CLI_REVIEW_ROW_TEXT_MAX - 1u);
    if (length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_open.texts_cell, .offset = kept.text, .dst = row->text, .bytes = length});
    }
    row->text[length] = '\0';
    row->length = length;
    return 1;
}

void cli_review_sentence(const CliReviewRowCfg *args)
{
    if (s_open.open)
    {
        mmgr_line_put(args->out, (args->part == CLI_REVIEW_SENTENCE_EMPTY) ? s_open.empty : s_open.sides);
    }
}
