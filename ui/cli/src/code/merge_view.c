// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// merge_view.c: the parts of a file in conflict, and how the reader settles each. The file's text and the start and
// length of each line lie in cells of their own while the view is open. A part is a stretch of lines that the three
// share, or a conflict with the lines of each side. The rows of the view come from the parts in order, and each row
// read walks them. The text that the reader writes lies in one table, and the conflict that the reader writes now has
// its text at the table's end
#include "merge_view.h"
#include "../../../../includes/text/messages/messages.h"
#include "git.h"
#include "git_internal.h"
#include "git_work.h"

// A part of the file. Whether it is a conflict. Its first line and how many: a stretch's own, or a conflict's lines
// of Yours. Then a conflict's lines of Theirs, and the lines of its marks before and after it, which hold git's names
// for the sides. Last, how the reader settled it, and where its written text lies in the table, with its bytes
typedef struct
{
    int conflict;
    unsigned int first;
    unsigned int count;
    unsigned int theirs_first;
    unsigned int theirs_count;
    unsigned int head;
    unsigned int tail;
    unsigned int choice;
    unsigned int written_at;
    unsigned int written_length;
} MergePart;

// The view. Whether it is open, the tree and the file's path under it. The file's text with its bytes, and each line's
// start and length, in their cells, with how many lines there are. Whether the file's lines end in a return and a
// line feed, and whether its last line has its end. The parts and how many, of them how many conflicts. The written
// texts with the bytes in use, and the conflict that the reader writes now
static struct
{
    int open;
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char *text;
    unsigned long long size;
    unsigned int *line_at;
    unsigned int *line_length;
    unsigned int lines;
    int crlf;
    int ended;
    MergePart part[CLI_MERGE_PARTS];
    unsigned int parts;
    unsigned int conflicts;
    char written[CLI_MERGE_WRITTEN_BYTES];
    unsigned int written_used;
    unsigned int writing;
} s_merge = {.writing = CLI_MERGE_NONE};

// The work of git for the view, one at a time. A search for a file in conflict thus begins after the stage before it
// ended. While `work` goes on, the worker alone uses `which`, `root`, `path`, `done`, `why` and `why_length`.
//
// The window's thread alone uses the rest. `here` is 1 where that thread ran the work, because no worker runs. `finds`
// is 1 where a search of the tree at `find_root` waits, and `stages` is 1 where the stage of a file waits. `dropped`
// is 1 where a file that a caller named opened after the search began
static struct
{
    CliGitWork work;
    unsigned int which;
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    int done;
    char why[ERR_MSG_MAX_LEN];
    unsigned long long why_length;
    int here;
    int finds;
    char find_root[PATH_MAX_LEN];
    int stages;
    char stage_root[PATH_MAX_LEN];
    char stage_path[PATH_MAX_LEN];
    int dropped;
} s_merge_git;

typedef struct
{
    unsigned int line;
    const char *mark;
    const MergePart *part_read;
    unsigned int at;
    const char **text_out;
    unsigned long long *length_out;
} MergeCtx;

// whether the line `line` begins with the mark `mark` of seven characters
EMBED_INLINE int merge_marked(const MergeCtx *args)
{
    return (s_merge.line_length[args->line] >= 7u) &&
           (memor.cmp(&(MemoriaCfg){
                .src = s_merge.text + s_merge.line_at[args->line], .other = args->mark, .bytes = 7ULL}) == 0);
}

// the lines of the result of the part `part_read`: none while its conflict is open
EMBED_INLINE unsigned int merge_result_count(const MergeCtx *args)
{
    const MergePart *const part = args->part_read;
    switch (part->choice)
    {
    case CLI_MERGE_YOURS:
        return part->count;
    case CLI_MERGE_THEIRS:
        return part->theirs_count;
    case CLI_MERGE_BOTH:
        return part->count + part->theirs_count;
    case CLI_MERGE_WRITTEN: {
        // a written text holds a line more than its line feeds, and an empty text holds none
        unsigned int count = (part->written_length != 0u) ? 1u : 0u;
        for (unsigned int at = 0u; at < part->written_length; at += 1u)
        {
            count += (s_merge.written[part->written_at + at] == '\n') ? 1u : 0u;
        }
        return count;
    }
    default:
        return 0u;
    }
}

// the line `at` of the result of the part `part_read` into `text_out` and `length_out`
EMBED_INLINE void merge_result_line(const MergeCtx *args)
{
    const MergePart *const part = args->part_read;
    unsigned int line = CLI_MERGE_NONE;
    if (part->choice == CLI_MERGE_WRITTEN)
    {
        unsigned int start = 0u;
        unsigned int seen = 0u;
        for (unsigned int at = 0u; (at < part->written_length) && (seen < args->at); at += 1u)
        {
            if (s_merge.written[part->written_at + at] == '\n')
            {
                seen += 1u;
                start = at + 1u;
            }
        }
        unsigned int end = start;
        while ((end < part->written_length) && (s_merge.written[part->written_at + end] != '\n'))
        {
            end += 1u;
        }
        *args->text_out = s_merge.written + part->written_at + start;
        *args->length_out = end - start;
        return;
    }
    if (part->choice == CLI_MERGE_YOURS)
    {
        line = part->first + args->at;
    }
    else if (part->choice == CLI_MERGE_THEIRS)
    {
        line = part->theirs_first + args->at;
    }
    else
    {
        line = (args->at < part->count) ? (part->first + args->at) : (part->theirs_first + args->at - part->count);
    }
    *args->text_out = s_merge.text + s_merge.line_at[line];
    *args->length_out = s_merge.line_length[line];
}

// the rows under a conflict's head: as many as its longest column, and one for an empty conflict
EMBED_INLINE unsigned int merge_body_rows(const MergeCtx *args)
{
    const MergePart *const part = args->part_read;
    const unsigned int result = EMBED_CALL(merge_result_count, MergeCtx, .part_read = part);
    unsigned int most = (part->count > part->theirs_count) ? part->count : part->theirs_count;
    most = (result > most) ? result : most;
    return (most != 0u) ? most : 1u;
}

// git's name for a side, the text of its mark's line past the mark and the space after it
EMBED_INLINE void merge_name(const MergeCtx *args)
{
    const unsigned int length = s_merge.line_length[args->line];
    const unsigned int skip = (length > 8u) ? 8u : length;
    *args->text_out = s_merge.text + s_merge.line_at[args->line] + skip;
    *args->length_out = length - skip;
}

// The lines of the text read: each line's start and length, the return before its feed left out. Whether the file's
// lines end in a return and a feed, and whether its last line has its end. 1, or 0 where the cells refuse
static int merge_lines_read(void)
{
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; at < s_merge.size; at += 1ULL)
    {
        count += (s_merge.text[at] == '\n') ? 1u : 0u;
    }
    s_merge.ended = (s_merge.size != 0ULL) && (s_merge.text[s_merge.size - 1ULL] == '\n');
    // a last line with no end is a line too
    count += s_merge.ended ? 0u : 1u;
    // The lines last until the view closes, past this call: the persistent tier
    s_merge.line_at =
        g_platform_guard->persistent_buf_alloc(2ULL * (count + 1ULL) * EMBED_SIZEOF(unsigned int), g_git_owner);
    if (s_merge.line_at == EMBED_NULL)
    {
        return 0;
    }
    s_merge.line_length = s_merge.line_at + count + 1u;
    s_merge.lines = 0u;
    unsigned long long start = 0ULL;
    for (unsigned long long at = 0ULL; at <= s_merge.size; at += 1ULL)
    {
        const int end = (at == s_merge.size) || (s_merge.text[at] == '\n');
        if (!end || ((at == s_merge.size) && s_merge.ended))
        {
            continue;
        }
        unsigned long long stop = at;
        if ((stop > start) && (s_merge.text[stop - 1ULL] == '\r'))
        {
            stop -= 1ULL;
            s_merge.crlf = 1;
        }
        // a file within CLI_MERGE_FILE has its places and lengths inside an unsigned int
        s_merge.line_at[s_merge.lines] = (unsigned int)start;
        s_merge.line_length[s_merge.lines] = (unsigned int)(stop - start);
        s_merge.lines += 1u;
        start = at + 1ULL;
    }
    return 1;
}

// a stretch from the line `first` to the line before `end` added, where it holds a line. 0 where the parts are full
static int merge_stretch_added(unsigned int first, unsigned int end)
{
    if (end <= first)
    {
        return 1;
    }
    if (s_merge.parts >= CLI_MERGE_PARTS)
    {
        return 0;
    }
    s_merge.part[s_merge.parts] = (MergePart){.first = first, .count = end - first};
    s_merge.parts += 1u;
    return 1;
}

// The parts read from git's marks. A conflict that git did not close stays as text. 1, or 0 where the parts are full
static int merge_parts_read(void)
{
    unsigned int stretch = 0u;
    unsigned int at = 0u;
    while (at < s_merge.lines)
    {
        if (!EMBED_CALL(merge_marked, MergeCtx, .line = at, .mark = "<<<<<<<"))
        {
            at += 1u;
            continue;
        }
        // the sides: Yours, then the base where git writes it, then Theirs
        MergePart conflict = {.conflict = 1, .first = at + 1u, .head = at};
        unsigned int side = 0u;
        unsigned int end = at + 1u;
        int closed = 0;
        for (; !closed && (end < s_merge.lines); end += 1u)
        {
            const int equals =
                (s_merge.line_length[end] == 7u) && EMBED_CALL(merge_marked, MergeCtx, .line = end, .mark = "=======");
            if ((side == 0u) && EMBED_CALL(merge_marked, MergeCtx, .line = end, .mark = "|||||||"))
            {
                conflict.count = end - conflict.first;
                side = 1u;
            }
            else if ((side != 2u) && equals)
            {
                conflict.count = (side == 0u) ? (end - conflict.first) : conflict.count;
                conflict.theirs_first = end + 1u;
                side = 2u;
            }
            else if ((side == 2u) && EMBED_CALL(merge_marked, MergeCtx, .line = end, .mark = ">>>>>>>"))
            {
                conflict.theirs_count = end - conflict.theirs_first;
                conflict.tail = end;
                closed = 1;
            }
        }
        if (!closed)
        {
            at += 1u;
            continue;
        }
        if (!merge_stretch_added(stretch, at) || (s_merge.parts >= CLI_MERGE_PARTS))
        {
            return 0;
        }
        s_merge.part[s_merge.parts] = conflict;
        s_merge.parts += 1u;
        s_merge.conflicts += 1u;
        at = end;
        stretch = at;
    }
    return merge_stretch_added(stretch, s_merge.lines);
}

// The first file that git holds in conflict in the tree at `root`, into `path`: 1, or 0 where git names none
static int merge_first_conflicted(const char *root, char *path)
{
    static const char *const s_request[4] = {"diff", "--name-only", "--diff-filter=U", "--relative"};
    CliGitResult *const result = cli_git_alloc();
    int found = 0;
    if ((result != EMBED_NULL) &&
        EMBED_CALL(cli_git_result_internal.query, CliGitResultCtx, .root = root, .request = s_request, .count = 4u,
                   .result = result) &&
        (result->out_size != 0ULL))
    {
        unsigned long long end = 0ULL;
        while ((end < result->out_size) && (result->out[end] != '\n') && (end + 1ULL < PATH_MAX_LEN))
        {
            end += 1ULL;
        }
        memor.cpy(&(MemoriaCfg){.dst = path, .src = result->out, .bytes = end});
        path[end] = '\0';
        found = end != 0ULL;
    }
    EMBED_CALL(cli_git_result_internal.free, CliGitResultCtx, .result = result);
    return found;
}

void cli_merge_close(const CliMergeCfg *args)
{
    (void)args;
    g_platform_guard->buf_release(s_merge.text, g_git_owner);
    g_platform_guard->buf_release(s_merge.line_at, g_git_owner);
    s_merge.text = EMBED_NULL;
    s_merge.line_at = EMBED_NULL;
    s_merge.line_length = EMBED_NULL;
    s_merge.size = 0ULL;
    s_merge.lines = 0u;
    s_merge.crlf = 0;
    s_merge.ended = 0;
    s_merge.parts = 0u;
    s_merge.conflicts = 0u;
    s_merge.written_used = 0u;
    s_merge.writing = CLI_MERGE_NONE;
    s_merge.open = 0;
}

int cli_merge_open(const CliMergeCfg *args)
{
    cli_merge_close(args);
    char named[PATH_MAX_LEN];
    if ((args->path == EMBED_NULL) || (args->path[0] == '\0'))
    {
        if (!merge_first_conflicted(args->root, named))
        {
            mmgr_line_put(args->err_msg, command_line_message("merge-view.no-file-in-conflict"));
            return 0;
        }
    }
    else
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = named, .src = args->path, .cap = EMBED_SIZEOF(named)});
    }
    char full[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = named, .joined = full,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    unsigned long long size = 0ULL;
    unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                            .size_pointer = &size, .owner = g_git_owner);
    if ((bytes == EMBED_NULL) || (size > CLI_MERGE_FILE))
    {
        g_platform_guard->buf_release(bytes, g_git_owner);
        command_line_message_put(&(MessageCfg){.id = "home.cannot-open",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){named},
                                               .count = 1u});
        return 0;
    }
    // the file's bytes are its text
    s_merge.text = (char *)bytes;
    s_merge.size = size;
    if (!merge_lines_read() || !merge_parts_read())
    {
        cli_merge_close(args);
        mmgr_line_put(args->err_msg, command_line_message("merge-view.larger-than-view"));
        return 0;
    }
    if (s_merge.conflicts == 0u)
    {
        cli_merge_close(args);
        command_line_message_put(&(MessageCfg){.id = "merge-view.no-conflict",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){named},
                                               .count = 1u});
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_merge.root, .src = args->root, .cap = EMBED_SIZEOF(s_merge.root)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_merge.path, .src = named, .cap = EMBED_SIZEOF(s_merge.path)});
    s_merge.open = 1;
    return 1;
}

// the search or the stage, run by the thread that has the work
static void merge_git_ran(void *context)
{
    (void)context;
    VerbaLinea err_msg = {s_merge_git.why, EMBED_SIZEOF(s_merge_git.why), 0ULL};
    s_merge_git.done = (s_merge_git.which == CLI_MERGE_ENDED_FIND)
                           ? merge_first_conflicted(s_merge_git.root, s_merge_git.path)
                           : EMBED_CALL(cli_git_root_err_msg_path.resolve, CliGitRootErrMsgPathCfg,
                                        .root = s_merge_git.root, .path = s_merge_git.path, .err_msg = &err_msg);
    s_merge_git.why_length = mmgr_line_finish(&err_msg);
}

int cli_merge_working(const CliMergeCfg *args)
{
    (void)args;
    return s_merge_git.work.going || s_merge_git.here;
}

// The work that waits given to a worker where none goes on, a stage before a search. Where no worker runs, this thread
// runs it
static void merge_git_begun(void)
{
    if (cli_merge_working(EMBED_NULL) || (!s_merge_git.stages && !s_merge_git.finds))
    {
        return;
    }
    const int stage = s_merge_git.stages;
    s_merge_git.which = stage ? CLI_MERGE_ENDED_STAGE : CLI_MERGE_ENDED_FIND;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_merge_git.root,
                                         .src = stage ? s_merge_git.stage_root : s_merge_git.find_root,
                                         .cap = EMBED_SIZEOF(s_merge_git.root)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_merge_git.path, .src = stage ? s_merge_git.stage_path : "", .cap = EMBED_SIZEOF(s_merge_git.path)});
    s_merge_git.stages = 0;
    s_merge_git.finds = stage ? s_merge_git.finds : 0;
    s_merge_git.dropped = 0;
    s_merge_git.work.run = merge_git_ran;
    s_merge_git.work.context = EMBED_NULL;
    if (!cli_git_work_begin(&s_merge_git.work))
    {
        merge_git_ran(EMBED_NULL);
        s_merge_git.here = 1;
    }
}

int cli_merge_begin(const CliMergeCfg *args)
{
    if ((args->path != EMBED_NULL) && (args->path[0] != '\0'))
    {
        s_merge_git.finds = 0;
        s_merge_git.dropped = 1;
        *args->open_out = cli_merge_open(args);
        return *args->open_out;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_merge_git.find_root, .src = args->root, .cap = EMBED_SIZEOF(s_merge_git.find_root)});
    s_merge_git.finds = 1;
    *args->open_out = 0;
    merge_git_begun();
    return 1;
}

int cli_merge_ended(const CliMergeCfg *args)
{
    if (!s_merge_git.here && !cli_git_work_ended(&s_merge_git.work))
    {
        return 0;
    }
    s_merge_git.here = 0;
    const int find = s_merge_git.which == CLI_MERGE_ENDED_FIND;
    const int stays = (args->root != EMBED_NULL) && (!find || (!s_merge_git.finds && !s_merge_git.dropped)) &&
                      cellul.eq(&(CatenaFinitaCfg){
                          .src = s_merge_git.root, .other = args->root, .cap = EMBED_SIZEOF(s_merge_git.root)});
    if (stays)
    {
        *args->ended_out = s_merge_git.which;
        *args->done_out = s_merge_git.done;
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_merge_git.path, .cap = PATH_MAX_LEN});
        mmgr_line_put_n(args->err_msg, s_merge_git.why, s_merge_git.why_length);
        if (find && s_merge_git.done)
        {
            *args->done_out = EMBED_CALL(cli_merge.open, CliMergeCfg, .root = s_merge_git.root,
                                         .path = s_merge_git.path, .err_msg = args->err_msg);
        }
        else if (find)
        {
            mmgr_line_put(args->err_msg, command_line_message("merge-view.no-file-in-conflict"));
        }
    }
    merge_git_begun();
    return stays;
}

int cli_merge_path(const CliMergeCfg *args)
{
    if (!s_merge.open)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_merge.path, .cap = PATH_MAX_LEN});
    return 1;
}

// The walk of the rows to the row `at`, its row into `row_out` where that is not EMBED_NULL. The return is the count of
// the rows where `at` is past them, else the row itself
static unsigned int merge_walk(unsigned int at, CliMergeRow *row_out)
{
    unsigned int index = 0u;
    unsigned int line[3] = {0u, 0u, 0u};
    unsigned int conflict = 0u;
    for (unsigned int each = 0u; s_merge.open && (each < s_merge.parts); each += 1u)
    {
        const MergePart *const part = &s_merge.part[each];
        if (!part->conflict)
        {
            if ((row_out != EMBED_NULL) && (at < index + part->count))
            {
                const unsigned int source = part->first + (at - index);
                *row_out = (CliMergeRow){.kind = CLI_MERGE_ROW_SHARED, .conflict = CLI_MERGE_NONE};
                for (unsigned int column = 0u; column < 3u; column += 1u)
                {
                    row_out->text[column] = s_merge.text + s_merge.line_at[source];
                    row_out->length[column] = s_merge.line_length[source];
                    row_out->line[column] = line[column] + (at - index);
                }
                return at;
            }
            index += part->count;
            line[0] += part->count;
            line[1] += part->count;
            line[2] += part->count;
            continue;
        }
        const unsigned int result = EMBED_CALL(merge_result_count, MergeCtx, .part_read = part);
        const unsigned int body = EMBED_CALL(merge_body_rows, MergeCtx, .part_read = part);
        if ((row_out != EMBED_NULL) && (at <= index + body))
        {
            *row_out = (CliMergeRow){.kind = (at == index) ? CLI_MERGE_ROW_HEAD : CLI_MERGE_ROW_LINE,
                                     .conflict = conflict,
                                     .choice = part->choice,
                                     .writing = s_merge.writing == conflict,
                                     .text = {"", "", ""},
                                     .line = {CLI_MERGE_NONE, CLI_MERGE_NONE, CLI_MERGE_NONE}};
            if (at == index)
            {
                EMBED_CALL(merge_name, MergeCtx, .line = part->head, .text_out = &row_out->text[0],
                           .length_out = &row_out->length[0]);
                EMBED_CALL(merge_name, MergeCtx, .line = part->tail, .text_out = &row_out->text[2],
                           .length_out = &row_out->length[2]);
                return at;
            }
            const unsigned int k = at - index - 1u;
            if (k < part->count)
            {
                row_out->text[0] = s_merge.text + s_merge.line_at[part->first + k];
                row_out->length[0] = s_merge.line_length[part->first + k];
                row_out->line[0] = line[0] + k;
            }
            if (k < result)
            {
                EMBED_CALL(merge_result_line, MergeCtx, .part_read = part, .at = k, .text_out = &row_out->text[1],
                           .length_out = &row_out->length[1]);
                row_out->line[1] = line[1] + k;
            }
            if (k < part->theirs_count)
            {
                row_out->text[2] = s_merge.text + s_merge.line_at[part->theirs_first + k];
                row_out->length[2] = s_merge.line_length[part->theirs_first + k];
                row_out->line[2] = line[2] + k;
            }
            return at;
        }
        index += 1u + body;
        line[0] += part->count;
        line[1] += result;
        line[2] += part->theirs_count;
        conflict += 1u;
    }
    return index;
}

unsigned int cli_merge_rows(const CliMergeCfg *args)
{
    (void)args;
    return merge_walk(CLI_MERGE_NONE, EMBED_NULL);
}

int cli_merge_row(const CliMergeCfg *args)
{
    return (args->at < merge_walk(CLI_MERGE_NONE, EMBED_NULL)) && (merge_walk(args->at, args->row_out) == args->at);
}

unsigned int cli_merge_conflicts(const CliMergeCfg *args)
{
    (void)args;
    return s_merge.open ? s_merge.conflicts : 0u;
}

unsigned int cli_merge_open_count(const CliMergeCfg *args)
{
    (void)args;
    unsigned int open = 0u;
    for (unsigned int each = 0u; s_merge.open && (each < s_merge.parts); each += 1u)
    {
        open += (s_merge.part[each].conflict && (s_merge.part[each].choice == CLI_MERGE_OPEN)) ? 1u : 0u;
    }
    return open;
}

// the part of the conflict `at`, EMBED_NULL past them
static MergePart *merge_conflict(unsigned int at)
{
    unsigned int seen = 0u;
    for (unsigned int each = 0u; s_merge.open && (each < s_merge.parts); each += 1u)
    {
        if (s_merge.part[each].conflict)
        {
            if (seen == at)
            {
                return &s_merge.part[each];
            }
            seen += 1u;
        }
    }
    return EMBED_NULL;
}

unsigned int cli_merge_head(const CliMergeCfg *args)
{
    unsigned int index = 0u;
    unsigned int conflict = 0u;
    for (unsigned int each = 0u; s_merge.open && (each < s_merge.parts); each += 1u)
    {
        const MergePart *const part = &s_merge.part[each];
        if (!part->conflict)
        {
            index += part->count;
            continue;
        }
        if (conflict == args->at)
        {
            return index;
        }
        index += 1u + EMBED_CALL(merge_body_rows, MergeCtx, .part_read = part);
        conflict += 1u;
    }
    return index;
}

// `length` bytes of `text` put at the end of the written texts: 1, or 0 where they have no room
static int merge_written_put(const char *text, unsigned long long length)
{
    if (length > (unsigned long long)(CLI_MERGE_WRITTEN_BYTES - s_merge.written_used))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_merge.written + s_merge.written_used, .src = text, .bytes = length});
    // the length fits the table, whose bytes an unsigned int counts
    s_merge.written_used += (unsigned int)length;
    return 1;
}

void cli_merge_take(const CliMergeCfg *args)
{
    MergePart *const part = merge_conflict(args->at);
    if ((part == EMBED_NULL) || (args->choice > CLI_MERGE_WRITTEN))
    {
        return;
    }
    if (args->choice != CLI_MERGE_WRITTEN)
    {
        part->choice = args->choice;
        s_merge.writing = (s_merge.writing == args->at) ? CLI_MERGE_NONE : s_merge.writing;
        return;
    }
    // The reader's text begins as the result is, or as both sides where it is open, at the table's end. A conflict
    // written before keeps its text and moves it to the end
    const unsigned int at = s_merge.written_used;
    const MergePart seed = {.first = part->first,
                            .count = part->count,
                            .theirs_first = part->theirs_first,
                            .theirs_count = part->theirs_count,
                            .choice = (part->choice == CLI_MERGE_OPEN) ? CLI_MERGE_BOTH : part->choice,
                            .written_at = part->written_at,
                            .written_length = part->written_length};
    const unsigned int lines = EMBED_CALL(merge_result_count, MergeCtx, .part_read = &seed);
    int room = 1;
    for (unsigned int line = 0u; room && (line < lines); line += 1u)
    {
        const char *text = "";
        unsigned long long length = 0ULL;
        EMBED_CALL(merge_result_line, MergeCtx, .part_read = &seed, .at = line, .text_out = &text,
                   .length_out = &length);
        room = merge_written_put(text, length) && (((line + 1u) == lines) || merge_written_put("\n", 1ULL));
    }
    if (!room)
    {
        s_merge.written_used = at;
        return;
    }
    part->written_at = at;
    part->written_length = s_merge.written_used - at;
    part->choice = CLI_MERGE_WRITTEN;
    s_merge.writing = args->at;
}

void cli_merge_type(const CliMergeCfg *args)
{
    MergePart *const part = merge_conflict(s_merge.writing);
    // the reader's text is the last in the table, and each byte typed goes after it
    if ((part != EMBED_NULL) && merge_written_put(args->text, args->length))
    {
        // the length fits the table, whose bytes an unsigned int counts
        part->written_length += (unsigned int)args->length;
    }
}

int cli_merge_key(const CliMergeCfg *args)
{
    MergePart *const part = merge_conflict(s_merge.writing);
    if (part == EMBED_NULL)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        if (merge_written_put("\n", 1ULL))
        {
            part->written_length += 1u;
        }
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        // the last character goes, each byte that continues it with it
        while ((part->written_length != 0u) &&
               ((s_merge.written[part->written_at + part->written_length - 1u] & 0xc0) == 0x80))
        {
            part->written_length -= 1u;
        }
        part->written_length -= (part->written_length != 0u) ? 1u : 0u;
        s_merge.written_used = part->written_at + part->written_length;
        return 1;
    }
    return 0;
}

void cli_merge_done(const CliMergeCfg *args)
{
    (void)args;
    s_merge.writing = CLI_MERGE_NONE;
}

unsigned int cli_merge_writing(const CliMergeCfg *args)
{
    (void)args;
    return s_merge.writing;
}

// the result's lines put into `out` with the file's own line ends, and the last line's end where the file had one
static void merge_result_put(VerbaLinea *out)
{
    const char *const end = s_merge.crlf ? "\r\n" : "\n";
    int first = 1;
    for (unsigned int each = 0u; each < s_merge.parts; each += 1u)
    {
        const MergePart *const part = &s_merge.part[each];
        const unsigned int count =
            part->conflict ? EMBED_CALL(merge_result_count, MergeCtx, .part_read = part) : part->count;
        for (unsigned int line = 0u; line < count; line += 1u)
        {
            // a stretch's line is the file's own, and a conflict's comes from how the reader settled it
            const char *text = "";
            unsigned long long length = 0ULL;
            if (part->conflict)
            {
                EMBED_CALL(merge_result_line, MergeCtx, .part_read = part, .at = line, .text_out = &text,
                           .length_out = &length);
            }
            else
            {
                text = s_merge.text + s_merge.line_at[part->first + line];
                length = s_merge.line_length[part->first + line];
            }
            mmgr_line_put(out, first ? "" : end);
            mmgr_line_put_n(out, text, length);
            first = 0;
        }
    }
    mmgr_line_put(out, (s_merge.ended && !first) ? end : "");
}

int cli_merge_resolve(const CliMergeCfg *args)
{
    if (!s_merge.open)
    {
        return 0;
    }
    const unsigned int open = cli_merge_open_count(args);
    if (open != 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "merge-view.conflicts-open",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"count"},
                                               .numbers = (const unsigned long long[]){open},
                                               .number_count = 1u});
        return 0;
    }
    if (s_merge_git.stages || (cli_merge_working(args) && (s_merge_git.which == CLI_MERGE_ENDED_STAGE)))
    {
        // the file has the result already, and git stages it now
        return 1;
    }
    // the result is no longer than the file's lines, the written texts, and a line end of two bytes for each line
    const unsigned long long capacity =
        s_merge.size + s_merge.written_used + (2ULL * (s_merge.lines + s_merge.written_used + 1ULL)) + 1ULL;
    char *const result = g_platform_guard->temporary_buf_alloc(capacity, g_git_owner);
    char full[PATH_MAX_LEN];
    VerbaLinea out = {result, capacity, 0ULL};
    if (result != EMBED_NULL)
    {
        merge_result_put(&out);
    }
    const unsigned long long size = (result != EMBED_NULL) ? mmgr_line_finish(&out) : 0ULL;
    const int written = (result != EMBED_NULL) &&
                        EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = s_merge.root, .relative = s_merge.path,
                                   .joined = full, .err_msg = args->err_msg) &&
                        EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = full,
                                   .bytes = result, .size = size);
    g_platform_guard->buf_release(result, g_git_owner);
    if (!written)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){s_merge.path},
                                               .count = 1u});
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_merge_git.stage_root, .src = s_merge.root, .cap = EMBED_SIZEOF(s_merge_git.stage_root)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_merge_git.stage_path, .src = s_merge.path, .cap = EMBED_SIZEOF(s_merge_git.stage_path)});
    s_merge_git.stages = 1;
    merge_git_begun();
    return 1;
}
