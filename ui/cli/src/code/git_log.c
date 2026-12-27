// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_log.c: the Git pane's rows. The query, the authors setting and the chosen repository are here. A change marks the
// start of the rest. The step that finds the rest passed, or the watch's mark that the graph is stale, starts a list.
// The list gets the tree's repositories, and reads the chosen one's graph through git_graph.c into cells of the list.
// Then it writes the repositories and the graph's commits and strokes into movable cells that stay until the next list.
//
// The call reads every row out of them by copy. It writes the label `name: branch` and the commits' count as text once
// a list into the pane's own bytes. It writes each commit's day into a movable cell with their size, and reads it into
// a row as the row asks for it.
//
// For an opened commit, the call reads the files that it changed once, through git_lists.c. They go into a movable cell
// of its own, with their paths under the tree. The call reads that cell a record at a time. It finds the commit again
// by its id as the graph lists again. The opened commits' records are in a movable cell of their count.
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/text/messages/messages.h"
#include "embed_types.h"
#include "git.h"
#include "git_work.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_atomic.h"

// the key in orior's folder that holds the authors setting, and the branch row's text where the repository is on no
// branch. Also the notice under a commit that changed no file under the tree
#define GIT_LOG_AUTHORS_KEY "git.authors"
#define GIT_LOG_NO_BRANCH command_line_message("git-log.no-branch")
#define GIT_LOG_NONE command_line_message("git-log.no-files-changed")
// the bytes the label `name: branch` and the commits' count as text take at max, each with its end
#define GIT_LOG_LABEL ((2u * NAME_MAX_LEN) + 3u)
#define GIT_LOG_COUNT 64u

// A file that a commit changed: the place of its path under the tree in the commit's text. Also the place of its name
// in that path, and its state character
typedef struct
{
    unsigned int path;
    unsigned int name;
    char state;
} GitLogFile;

// A commit whose files the call read: the first sixteen hex digits of its id as a number. That number finds it again as
// the graph lists again. Also its place in the graph, CLI_GIT_GRAPH where the graph no longer lists it, and its first
// row. Then whether its files show, and how many files. Last, its movable cell, a GitLogFile for each file with their
// paths' text after them, EMBED_NULL where it changed none
typedef struct
{
    unsigned long long id;
    unsigned int commit;
    unsigned int row;
    int displayed;
    unsigned int count;
    const CarcerMovableEntry *cell;
} GitLogOpened;

// The pane's data: the query, whether a change waits and since when, the authors setting, and whether rows are there.
// Also the repositories as git lists them in a movable cell, a CliRepository each, how many, their texts, and the
// chosen one. Then the graph's commits as git_graph.c sets them out in a movable cell, a CliDrawn each, then every
// stroke of four words. With them go how many of each, and their texts.
//
// Then the label `name: branch` and the commits' count as text, with their bytes. Then the days in a movable cell,
// CLI_GIT_LOG_DAY bytes a commit, and the rows counted. Last, the commits whose files the call read: records in a
// movable cell of their count, in the graph's order
typedef struct
{
    Typed query;
    int waits;
    unsigned long long changed_ms;
    int authors;
    int listed;
    const CarcerMovableEntry *repositories_cell;
    unsigned int repositories;
    CliGitText repositories_text;
    unsigned int chosen;
    const CarcerMovableEntry *graph_cell;
    unsigned int commits;
    unsigned int strokes;
    CliGitText graph_text;
    char label[GIT_LOG_LABEL];
    unsigned long long label_length;
    char count[GIT_LOG_COUNT];
    unsigned long long count_length;
    const CarcerMovableEntry *days;
    unsigned int rows;
    const CarcerMovableEntry *opened;
    unsigned int opens;
} GitLog;

static GitLog s_log;

// The jobs of the commit graph, on a claim and job ring of their own. Only a job reads and writes them
static JobRing s_log_jobs = JOB_RING_INIT(s_log_jobs);
static void (*s_woken)(void);
static embed_atomic_u32 s_stale;

// The read of the graph that a worker runs: the tree, the query, and a record of the pane for its list alone. `whole`
// is 1 where the cells met the list. `asked` is 1 where a caller asked for a read that no worker has yet
typedef struct
{
    CliGitWork work;
    char root[PATH_MAX_LEN];
    char query[CLI_GIT_LOG_QUERY_MAX];
    GitLog log;
    int whole;
    int asked;
} GitLogRead;

static GitLogRead s_read;

// the place of the record of the opened commit `at` in the records' cell, and of the file `at`'s record in a commit's
// cell. Also the place of the repository `at`'s record in the repositories' cell. Last, the place of the commit `at`'s
// record, and of the stroke `at`, in the graph's cell, with the strokes after every commit
#define GIT_LOG_OPENED_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(GitLogOpened))
#define GIT_LOG_FILE_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(GitLogFile))
#define GIT_LOG_REPOSITORY_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliRepository))
#define GIT_LOG_DRAWN_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliDrawn))
#define GIT_LOG_STROKE_AT(at_)                                                                                         \
    (GIT_LOG_DRAWN_AT(s_log.commits) + ((unsigned long long)(at_) * 4ULL * EMBED_SIZEOF(unsigned int)))

typedef struct
{
    const char *text;
    unsigned int at;
    unsigned int which;
    unsigned int *under_out;
    GitLogOpened *record_out;
    int *opened_out;
    char *out;
    long long seconds;
    const char *root;
    unsigned long long now_ms;
    unsigned long long id;
    GitLog *log;
    const char *query;
} GitLogCtx;

// the first sixteen hexadecimal digits of the id `text` as a number
EMBED_INLINE unsigned long long id_number(const GitLogCtx *args)
{
    unsigned long long number = 0ULL;
    for (unsigned int at = 0u; (at < 16u) && (args->text[at] != '\0'); at += 1u)
    {
        // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
        const embed_u8 digit = (embed_u8)args->text[at];
        const unsigned int value = !ascii.in(&(AsciiCfg){.type = MMGR_ASCII_HEX, .byte = digit}) ? 0u
                                   : ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = digit})
                                       ? (unsigned int)(digit - '0')
                                       : (unsigned int)(ascii.lower(&(AsciiCfg){.byte = digit}) - 'a') + 10u;
        number = (number << 4u) | value;
    }
    return number;
}

// `seconds` since 1970 written as YYYY-MM-DD on the machine's calendar into `out`, CLI_GIT_LOG_DAY bytes
EMBED_INLINE void day_write(const GitLogCtx *args)
{
    Civil civil;
    EMBED_CALL(clock_civil, ClockCivilCtx, .seconds = args->seconds, .civil_out = &civil);
    VerbaLinea line = {args->out, CLI_GIT_LOG_DAY, 0ULL};
    mmgr_line_decimal(&line, civil.year, 4u);
    mmgr_line_ch(&line, '-');
    mmgr_line_decimal(&line, civil.month, 2u);
    mmgr_line_ch(&line, '-');
    mmgr_line_decimal(&line, civil.day, 2u);
    (void)mmgr_line_finish(&line);
}

// the chosen repository's folder under the tree at `root`, the tree itself where the chosen one is its own, written
// into `out`, PATH_MAX_LEN bytes
EMBED_INLINE void root_write(const GitLogCtx *args)
{
    char copied[PATH_MAX_LEN];
    CliRepository chosen = {0};
    const int listed = (s_log.repositories_cell != EMBED_NULL) && (s_log.chosen < s_log.repositories);
    if (listed)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_log.repositories_cell,
                                                                     .offset = GIT_LOG_REPOSITORY_AT(s_log.chosen),
                                                                     .dst = &chosen,
                                                                     .bytes = EMBED_SIZEOF(CliRepository)});
    }
    const char *const relative =
        listed ? EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &s_log.repositories_text,
                            .at = chosen.path, .dst = copied, .capacity = EMBED_SIZEOF(copied))
               : "";
    if (relative[0] != '\0')
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = relative, .joined = args->out);
        return;
    }
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    (void)mmgr_line_finish(&line);
}

// the id of the commit `at` of the graph copied into `out`, CLI_GIT_LOG_ID bytes
EMBED_INLINE const char *commit_id(const GitLogCtx *args)
{
    CliDrawn drawn;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_log.graph_cell,
                                                                 .offset = GIT_LOG_DRAWN_AT(args->at),
                                                                 .dst = &drawn,
                                                                 .bytes = EMBED_SIZEOF(CliDrawn)});
    return EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &s_log.graph_text, .at = drawn.id,
                      .dst = args->out, .capacity = CLI_GIT_LOG_ID);
}

// the place of the opened commit's record at the graph's place `which`: the pane's `opens` where none is there
EMBED_INLINE unsigned int opened_at(const GitLogCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = s_log.opens;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        GitLogOpened record;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_log.opened, .offset = GIT_LOG_OPENED_AT(middle), .dst = &record, .bytes = EMBED_SIZEOF(record)});
        if (record.commit == args->which)
        {
            return middle;
        }
        low = (record.commit < args->which) ? middle + 1u : low;
        high = (record.commit < args->which) ? high : middle;
    }
    return s_log.opens;
}

// the records in the graph's order, each record's first row, and the rows counted. The rows are the branch's row and a
// row for each commit. Under a commit whose files show, there is a row for each file, or the notice's row where it has
// none. The call reads the records whole into the temporary tier, orders them there, and writes them back
EMBED_INLINE void rows_index(const GitLogCtx *args)
{
    (void)args;
    GitLog *const log = &s_log;
    const unsigned long long bytes = GIT_LOG_OPENED_AT(log->opens);
    GitLogOpened *const opened =
        (log->opens != 0u) ? g_platform_guard->temporary_buf_alloc(bytes, g_git_log_owner) : EMBED_NULL;
    if (opened != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = log->opened, .offset = 0ULL, .dst = opened, .bytes = bytes});
        for (unsigned int at = 1u; at < log->opens; at += 1u)
        {
            const GitLogOpened record = opened[at];
            unsigned int put = at;
            while ((put > 0u) && (opened[put - 1u].commit > record.commit))
            {
                opened[put] = opened[put - 1u];
                put -= 1u;
            }
            opened[put] = record;
        }
    }
    // a record the graph does not list now has no row, one past every row
    unsigned int extra = 0u;
    for (unsigned int at = 0u; (opened != EMBED_NULL) && (at < log->opens); at += 1u)
    {
        GitLogOpened *const record = &opened[at];
        const int listed = record->commit != CLI_GIT_GRAPH;
        record->row = listed ? 1u + record->commit + extra : 0xffffffffu;
        extra += (listed && record->displayed) ? ((record->count != 0u) ? record->count : 1u) : 0u;
    }
    if (opened != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = log->opened, .offset = 0ULL, .src = opened, .bytes = bytes});
        g_platform_guard->buf_release(opened, g_git_log_owner);
    }
    log->rows = log->listed ? 1u + log->commits + extra : 0u;
}

// the commit whose rows the row `at` is in. The row's place under the commit's own row goes into `under_out`. Where the
// call read its files, its record goes into `record_out` with `opened_out` 1, else 0. The call returns the commit, or
// CLI_GIT_GRAPH where the row is the branch's or is past the commits
EMBED_INLINE unsigned int commit_of(const GitLogCtx *args)
{
    const GitLog *const log = &s_log;
    *args->under_out = 0u;
    *args->opened_out = 0;
    if ((args->at == 0u) || (args->at >= log->rows))
    {
        return CLI_GIT_GRAPH;
    }
    // the last opened commit whose first row is at or before the row
    unsigned int low = 0u;
    unsigned int high = log->opens;
    GitLogOpened record;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_log.opened, .offset = GIT_LOG_OPENED_AT(middle), .dst = &record, .bytes = EMBED_SIZEOF(record)});
        low = (record.row <= args->at) ? middle + 1u : low;
        high = (record.row <= args->at) ? high : middle;
    }
    if (low == 0u)
    {
        return args->at - 1u;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_log.opened, .offset = GIT_LOG_OPENED_AT((low - 1u)), .dst = &record, .bytes = EMBED_SIZEOF(record)});
    const unsigned int block = 1u + (record.displayed ? ((record.count != 0u) ? record.count : 1u) : 0u);
    if (args->at < record.row + block)
    {
        *args->under_out = args->at - record.row;
        *args->record_out = record;
        *args->opened_out = 1;
        return record.commit;
    }
    return record.commit + 1u + (args->at - (record.row + block));
}

// the files that the commit at the graph's place `which` changed, whose id is `text`, and `id` as a number. The call
// reads them from the chosen repository under the tree at `root`, into a cell of their own. Each path is under the
// tree, with the repository's folder before git's path. The call appends the commit's record with its files on show
EMBED_INLINE void files_read(const GitLogCtx *args)
{
    GitLog *const log = &s_log;
    // the touched list, the repository's path and the error line for this read alone
    CliTouchedList *const touched = g_platform_guard->temporary_buf_alloc(
        EMBED_SIZEOF(CliTouchedList) + PATH_MAX_LEN + ERR_MSG_MAX_LEN, g_git_log_owner);
    if (touched == EMBED_NULL)
    {
        return;
    }
    char *const root = (char *)(void *)(touched + 1);
    VerbaLinea err_msg = {root + PATH_MAX_LEN, ERR_MSG_MAX_LEN, 0ULL};
    touched->count = 0u;
    touched->text = (CliGitText){EMBED_NULL, 0ULL, 0ULL, 0, 0};
    EMBED_CALL(root_write, GitLogCtx, .root = args->root, .out = root);
    if (!EMBED_CALL(cli_git_root_err_msg.touch, CliGitRootErrMsgCfg, .root = root, .err_msg = &err_msg,
                    .id = args->text, .found_touched_list_pointer = touched))
    {
        touched->count = 0u;
    }
    char folder[PATH_MAX_LEN];
    CliRepository chosen = {0};
    if (log->chosen < log->repositories)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_log.repositories_cell,
                                                                     .offset = GIT_LOG_REPOSITORY_AT(log->chosen),
                                                                     .dst = &chosen,
                                                                     .bytes = EMBED_SIZEOF(CliRepository)});
    }
    (void)EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->repositories_text,
                     .at = chosen.path, .dst = folder, .capacity = EMBED_SIZEOF(folder));
    const unsigned long long folder_length = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = PATH_MAX_LEN});
    // the record's cell, set out in the temporary tier first: a GitLogFile for each file, then each path under the tree
    // with its end. Also the records' cell grown by one, with the records before read into it
    const unsigned long long files_bytes = GIT_LOG_FILE_AT(touched->count);
    const unsigned long long text_bytes =
        touched->text.used + ((unsigned long long)touched->count * (folder_length + 1ULL));
    const unsigned long long before_bytes = GIT_LOG_OPENED_AT(log->opens);
    GitLogFile *const file = g_platform_guard->temporary_buf_alloc(files_bytes + text_bytes + 1ULL, g_git_log_owner);
    GitLogOpened *const opened =
        g_platform_guard->temporary_buf_alloc(before_bytes + EMBED_SIZEOF(GitLogOpened), g_git_log_owner);
    const CarcerMovableEntry *const records =
        g_platform_guard->movable_buf_alloc(before_bytes + EMBED_SIZEOF(GitLogOpened), g_git_log_owner);
    const CarcerMovableEntry *const cell =
        (touched->count != 0u) ? g_platform_guard->movable_buf_alloc(files_bytes + text_bytes, g_git_log_owner)
                               : EMBED_NULL;
    if ((file == EMBED_NULL) || (opened == EMBED_NULL) || (records == EMBED_NULL) ||
        ((touched->count != 0u) && (cell == EMBED_NULL)))
    {
        if (cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(cell, g_git_log_owner);
        }
        if (records != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(records, g_git_log_owner);
        }
        g_platform_guard->buf_release(opened, g_git_log_owner);
        g_platform_guard->buf_release(file, g_git_log_owner);
        EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &touched->text);
        g_platform_guard->buf_release(touched, g_git_log_owner);
        return;
    }
    char *const text = (char *)(void *)(file + touched->count);
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < touched->count; at += 1u)
    {
        VerbaLinea line = {text + used, text_bytes - used, 0ULL};
        if (folder_length != 0ULL)
        {
            mmgr_line_put(&line, folder);
            mmgr_line_ch(&line, '/');
        }
        mmgr_line_put(&line, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &touched->text,
                                        .at = touched->item[at].path));
        (void)mmgr_line_finish(&line);
        // the places are below the cell's bytes, which an unsigned int counts
        file[at] = (GitLogFile){(unsigned int)used,
                                (unsigned int)EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                         .text = text + used, .at = line.at, .set = "/"),
                                touched->item[at].state};
        used += line.at + 1ULL;
    }
    if (cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = file, .bytes = files_bytes + text_bytes});
    }
    if (log->opens != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = log->opened, .offset = 0ULL, .dst = opened, .bytes = before_bytes});
        (void)g_platform_guard->movable_buf_release(log->opened, g_git_log_owner);
    }
    opened[log->opens] = (GitLogOpened){args->id, args->which, 0u, 1, touched->count, cell};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = records, .offset = 0ULL, .src = opened, .bytes = before_bytes + EMBED_SIZEOF(GitLogOpened)});
    log->opened = records;
    log->opens += 1u;
    g_platform_guard->buf_release(opened, g_git_log_owner);
    g_platform_guard->buf_release(file, g_git_log_owner);
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &touched->text);
    g_platform_guard->buf_release(touched, g_git_log_owner);
}

// the opened commits found again in the graph by their ids. A query can leave one out, and the graph then does not list
// it. It is at CLI_GIT_GRAPH with its files until a list has it again
EMBED_INLINE void opened_found(const GitLogCtx *args)
{
    (void)args;
    const GitLog *const log = &s_log;
    for (unsigned int record = 0u; record < log->opens; record += 1u)
    {
        GitLogOpened opened;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_log.opened, .offset = GIT_LOG_OPENED_AT(record), .dst = &opened, .bytes = EMBED_SIZEOF(opened)});
        opened.commit = CLI_GIT_GRAPH;
        for (unsigned int at = 0u; (opened.commit == CLI_GIT_GRAPH) && (at < log->commits); at += 1u)
        {
            char id[CLI_GIT_LOG_ID];
            (void)EMBED_CALL(commit_id, GitLogCtx, .at = at, .out = id);
            opened.commit = (EMBED_CALL(id_number, GitLogCtx, .text = id) == opened.id) ? at : CLI_GIT_GRAPH;
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = log->opened, .offset = GIT_LOG_OPENED_AT(record), .src = &opened, .bytes = EMBED_SIZEOF(opened)});
    }
}

// the days' cell given back, and the label and the count emptied
EMBED_INLINE void listing_released(const GitLogCtx *args)
{
    GitLog *const log = args->log;
    if (log->days != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(log->days, g_git_log_owner);
    }
    log->days = EMBED_NULL;
    log->label[0] = '\0';
    log->label_length = 0ULL;
    log->count[0] = '\0';
    log->count_length = 0ULL;
}

// the repositories' and the graph's cells given back, none listed
EMBED_INLINE void lists_released(const GitLogCtx *args)
{
    GitLog *const log = args->log;
    if (log->repositories_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(log->repositories_cell, g_git_log_owner);
    }
    if (log->graph_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(log->graph_cell, g_git_log_owner);
    }
    log->repositories_cell = EMBED_NULL;
    log->repositories = 0u;
    log->graph_cell = EMBED_NULL;
    log->commits = 0u;
    log->strokes = 0u;
}

// the repositories `text` and the graph `out` that git read for the list, written into movable cells with their size.
// The repositories are a record each, and the graph is its commits then its strokes. 1, or 0 where the cells cannot
// meet them
EMBED_INLINE int lists_stored(const GitLogCtx *args)
{
    GitLog *const log = args->log;
    const CliRepositories *const repositories = (const CliRepositories *)(const void *)args->text;
    const CliGraph *const graph = (const CliGraph *)(const void *)args->out;
    const unsigned long long repositories_bytes = GIT_LOG_REPOSITORY_AT(repositories->count);
    const unsigned long long drawn_bytes = GIT_LOG_DRAWN_AT(graph->count);
    const unsigned long long strokes_bytes = (unsigned long long)graph->strokes * 4ULL * EMBED_SIZEOF(unsigned int);
    log->repositories_cell = (repositories->count != 0u)
                                 ? g_platform_guard->movable_buf_alloc(repositories_bytes, g_git_log_owner)
                                 : EMBED_NULL;
    log->graph_cell = (graph->count != 0u)
                          ? g_platform_guard->movable_buf_alloc(drawn_bytes + strokes_bytes, g_git_log_owner)
                          : EMBED_NULL;
    if (((repositories->count != 0u) && (log->repositories_cell == EMBED_NULL)) ||
        ((graph->count != 0u) && (log->graph_cell == EMBED_NULL)))
    {
        EMBED_CALL(lists_released, GitLogCtx, .log = log);
        return 0;
    }
    if (log->repositories_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = log->repositories_cell, .offset = 0ULL, .src = repositories->item, .bytes = repositories_bytes});
    }
    if (log->graph_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = log->graph_cell, .offset = 0ULL, .src = graph->item, .bytes = drawn_bytes});
    }
    if ((log->graph_cell != EMBED_NULL) && (strokes_bytes != 0ULL))
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = log->graph_cell, .offset = drawn_bytes, .src = graph->stroke, .bytes = strokes_bytes});
    }
    log->repositories = repositories->count;
    log->commits = graph->count;
    log->strokes = graph->strokes;
    return 1;
}

// The list read for the tree at `root` into the record `log`, whose chosen repository and authors setting it takes. The
// call reads the repositories and the graph of `query` anew, and the list's texts. It writes the label `name: branch`
// and the commits' count in the bytes of the record, and each commit's day in a movable cell with their size. 1, or 0
// where the cells cannot meet it. It touches that record alone, and thus runs on a worker
EMBED_INLINE int listing_read(const GitLogCtx *args)
{
    GitLog *const log = args->log;
    EMBED_CALL(listing_released, GitLogCtx, .log = log);
    EMBED_CALL(lists_released, GitLogCtx, .log = log);
    // the lists' texts stay between the frames, and the call releases them before each list. The call reads the lists
    // into cells of the list alone, then writes them into their movable cells
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &log->repositories_text);
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &log->graph_text);
    log->repositories_text.located = 1;
    log->graph_text.located = 1;
    CliRepositories *const repositories =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(CliRepositories), g_git_log_owner);
    CliGraph *const graph = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(CliGraph), g_git_log_owner);
    char *const root = g_platform_guard->temporary_buf_alloc(PATH_MAX_LEN, g_git_log_owner);
    if ((repositories == EMBED_NULL) || (graph == EMBED_NULL) || (root == EMBED_NULL))
    {
        g_platform_guard->buf_release(root, g_git_log_owner);
        g_platform_guard->buf_release(graph, g_git_log_owner);
        g_platform_guard->buf_release(repositories, g_git_log_owner);
        return 0;
    }
    repositories->count = 0u;
    repositories->text = log->repositories_text;
    EMBED_CALL(cli_git_root_found_repositories.repositories, CliGitRootFoundRepositoriesCfg, .root = args->root,
               .found_repositories_pointer = repositories);
    log->repositories_text = repositories->text;
    log->chosen = (log->chosen < repositories->count) ? log->chosen : 0u;
    // the chosen repository's folder, written out of the repositories read for this listing
    char relative[PATH_MAX_LEN];
    const char *const folder =
        (repositories->count != 0u)
            ? EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->repositories_text,
                         .at = repositories->item[log->chosen].path, .dst = relative,
                         .capacity = EMBED_SIZEOF(relative))
            : "";
    if (folder[0] != '\0')
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = folder, .joined = root);
    }
    else
    {
        VerbaLinea root_line = {root, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&root_line, args->root);
        (void)mmgr_line_finish(&root_line);
    }
    graph->count = 0u;
    graph->strokes = 0u;
    graph->text = log->graph_text;
    EMBED_CALL(cli_git_root_query.graph, CliGitRootQueryCfg, .root = root, .query = args->query,
               .authors = log->authors, .found_graph_pointer = graph);
    log->graph_text = graph->text;
    g_platform_guard->buf_release(root, g_git_log_owner);
    // the listing's texts: the label `name: branch`, the commits' count, and each commit's day, sized to them
    const CliRepository *const chosen = (repositories->count != 0u) ? &repositories->item[log->chosen] : EMBED_NULL;
    char name_copied[NAME_MAX_LEN];
    char branch_copied[NAME_MAX_LEN];
    const char *const name =
        (chosen != EMBED_NULL)
            ? EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->repositories_text,
                         .at = chosen->name, .dst = name_copied, .capacity = EMBED_SIZEOF(name_copied))
            : "";
    const char *const branch =
        ((chosen != EMBED_NULL) && chosen->has_branch)
            ? EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->repositories_text,
                         .at = chosen->branch, .dst = branch_copied, .capacity = EMBED_SIZEOF(branch_copied))
            : EMBED_NULL;
    const unsigned int commits = graph->count;
    // the days positioned in the temporary tier, then written into their movable cell whole
    const unsigned long long days_bytes = (unsigned long long)commits * CLI_GIT_LOG_DAY;
    char *const days =
        (commits != 0u) ? g_platform_guard->temporary_buf_alloc(days_bytes, g_git_log_owner) : EMBED_NULL;
    log->days = (commits != 0u) ? g_platform_guard->movable_buf_alloc(days_bytes, g_git_log_owner) : EMBED_NULL;
    const int stored = ((commits == 0u) || ((days != EMBED_NULL) && (log->days != EMBED_NULL))) &&
                       EMBED_CALL(lists_stored, GitLogCtx, .log = log, .text = (const char *)(const void *)repositories,
                                  .out = (char *)(void *)graph);
    if (!stored)
    {
        g_platform_guard->buf_release(days, g_git_log_owner);
        g_platform_guard->buf_release(graph, g_git_log_owner);
        g_platform_guard->buf_release(repositories, g_git_log_owner);
        EMBED_CALL(listing_released, GitLogCtx, .log = log);
        return 0;
    }
    VerbaLinea label = {log->label, EMBED_SIZEOF(log->label), 0ULL};
    mmgr_line_put(&label, name);
    if (branch != EMBED_NULL)
    {
        mmgr_line_put(&label, ": ");
        mmgr_line_put(&label, branch);
    }
    log->label_length = mmgr_line_finish(&label) ? label.at : 0ULL;
    VerbaLinea count = {log->count, EMBED_SIZEOF(log->count), 0ULL};
    const unsigned long long counted = commits;
    const int found = args->query[0] != '\0';
    command_line_message_put(&(MessageCfg){.id = (commits == 1u)
                                                     ? (found ? "git-log.commit-found" : "git-log.commit-displayed")
                                                     : (found ? "git-log.commits-found" : "git-log.commits-displayed"),
                                           .out = &count,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = &counted,
                                           .number_count = 1u});
    log->count_length = mmgr_line_finish(&count) ? count.at : 0ULL;
    for (unsigned int at = 0u; at < commits; at += 1u)
    {
        EMBED_CALL(day_write, GitLogCtx, .seconds = graph->item[at].when,
                   .out = days + ((unsigned long long)at * CLI_GIT_LOG_DAY));
    }
    if (commits != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = log->days, .offset = 0ULL, .src = days, .bytes = days_bytes});
        g_platform_guard->buf_release(days, g_git_log_owner);
    }
    g_platform_guard->buf_release(graph, g_git_log_owner);
    g_platform_guard->buf_release(repositories, g_git_log_owner);
    return 1;
}

// the cells and the texts of the list of `log` given back, none listed
static void list_dropped(GitLog *log)
{
    EMBED_CALL(listing_released, GitLogCtx, .log = log);
    EMBED_CALL(lists_released, GitLogCtx, .log = log);
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &log->repositories_text);
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &log->graph_text);
}

// the list of the read at `context` read from git, on a worker or in the job of the caller
static void list_gathered(void *context)
{
    // Explicit cast reads the context as the read that the work names
    GitLogRead *const read = (GitLogRead *)context;
    read->whole = EMBED_CALL(listing_read, GitLogCtx, .log = &read->log, .root = read->root, .query = read->query);
}

// the read made ready for the tree at `root`, with the query and the choices of the pane as they are now. The stale
// mark and the rest end
static void list_prepared(const char *root)
{
    EMBED_ATOMIC_STORE(&s_stale, 0u);
    s_log.waits = 0;
    s_read.asked = 0;
    VerbaLinea line = {s_read.root, EMBED_SIZEOF(s_read.root), 0ULL};
    mmgr_line_put(&line, root);
    (void)mmgr_line_finish(&line);
    // the query copied out of the typed text's cell for git
    s_read.query[0] = '\0';
    (void)EMBED_CALL(text_typed.copy, TypedCfg, .typed = &s_log.query, .dst = s_read.query,
                     .capacity = EMBED_SIZEOF(s_read.query));
    s_read.log.authors = s_log.authors;
    s_read.log.chosen = s_log.chosen;
    s_read.work.run = list_gathered;
    s_read.work.context = &s_read;
    s_read.work.woken = s_woken;
}

// The list of the read put in the place of the list of the pane. The call finds every opened commit again, and indexes
// the rows. Where the read is not whole, the pane lists nothing. It then releases the cells of every opened commit too
static void list_placed(void)
{
    GitLog *const log = &s_log;
    GitLog *const read = &s_read.log;
    log->listed = 0;
    log->rows = 0u;
    list_dropped(log);
    if (s_read.whole)
    {
        // the pane has the cells and the texts now, and the read has none
        log->repositories_cell = read->repositories_cell;
        log->repositories = read->repositories;
        log->repositories_text = read->repositories_text;
        log->chosen = read->chosen;
        log->graph_cell = read->graph_cell;
        log->commits = read->commits;
        log->strokes = read->strokes;
        log->graph_text = read->graph_text;
        log->days = read->days;
        memor.cpy(&(MemoriaCfg){.dst = log->label, .src = read->label, .bytes = EMBED_SIZEOF(log->label)});
        log->label_length = read->label_length;
        memor.cpy(&(MemoriaCfg){.dst = log->count, .src = read->count, .bytes = EMBED_SIZEOF(log->count)});
        log->count_length = read->count_length;
        memor.set(&(MemoriaCfg){.dst = read, .val = 0, .bytes = EMBED_SIZEOF(*read)});
        s_read.whole = 0;
        log->listed = 1;
        EMBED_CALL(opened_found, GitLogCtx, .at = 0u);
        EMBED_CALL(rows_index, GitLogCtx, .at = 0u);
        return;
    }
    list_dropped(read);
    for (unsigned int at = 0u; at < log->opens; at += 1u)
    {
        GitLogOpened record;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_log.opened, .offset = GIT_LOG_OPENED_AT(at), .dst = &record, .bytes = EMBED_SIZEOF(record)});
        if (record.cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(record.cell, g_git_log_owner);
        }
    }
    if (log->opened != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(log->opened, g_git_log_owner);
    }
    log->opened = EMBED_NULL;
    log->opens = 0u;
    log->listed = 0;
    log->rows = 0u;
}

// The graph listed anew for the tree at `root` before the call returns, or no list where `root` is EMBED_NULL. A read
// that a worker has is older than this one
EMBED_INLINE void list(const GitLogCtx *args)
{
    if (cli_git_work_waited(&s_read.work))
    {
        list_dropped(&s_read.log);
    }
    s_read.whole = 0;
    if (args->root != EMBED_NULL)
    {
        list_prepared(args->root);
        list_gathered(&s_read);
    }
    else
    {
        EMBED_ATOMIC_STORE(&s_stale, 0u);
        s_log.waits = 0;
        s_read.asked = 0;
    }
    list_placed();
}

// a change to the query or the settings at `now_ms`: the rest begins
EMBED_INLINE void changed(const GitLogCtx *args)
{
    s_log.waits = 1;
    s_log.changed_ms = args->now_ms;
}

static void cli_git_log_begin_run(const CliGitLogCfg *args)
{
    s_woken = args->woken;
    char saved_text[16];
    const char *const saved = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = GIT_LOG_AUTHORS_KEY, .out = saved_text, .capacity = EMBED_SIZEOF(saved_text)});
    s_log.authors = (saved != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = saved, .other = "true", .cap = 8ULL});
}

// One cli_git_log_begin as a job: what the caller asks
typedef struct
{
    const CliGitLogCfg *args;
} CliGitLogBeginJob;

static void cli_git_log_begin_job(void *context)
{
    const CliGitLogBeginJob *const job = context;
    cli_git_log_begin_run(job->args);
}

void cli_git_log_begin(const CliGitLogCfg *args)
{
    CliGitLogBeginJob job = {args};
    job_ring_run(&s_log_jobs, cli_git_log_begin_job, &job);
}

static void cli_git_log_type_run(const CliGitLogCfg *args)
{
    const unsigned long long before = s_log.query.length;
    EMBED_CALL(text_typed.put, TypedCfg, .typed = &s_log.query, .text = args->text, .size = args->size,
               .max = CLI_GIT_LOG_QUERY_MAX, .owner = g_git_log_owner);
    if (s_log.query.length != before)
    {
        EMBED_CALL(changed, GitLogCtx, .now_ms = args->now_ms);
    }
}

// One cli_git_log_type as a job: what the caller asks
typedef struct
{
    const CliGitLogCfg *args;
} CliGitLogTypeJob;

static void cli_git_log_type_job(void *context)
{
    const CliGitLogTypeJob *const job = context;
    cli_git_log_type_run(job->args);
}

void cli_git_log_type(const CliGitLogCfg *args)
{
    CliGitLogTypeJob job = {args};
    job_ring_run(&s_log_jobs, cli_git_log_type_job, &job);
}

static int cli_git_log_key_run(const CliGitLogCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        EMBED_CALL(text_typed.erase, TypedCfg, .typed = &s_log.query, .owner = g_git_log_owner);
        EMBED_CALL(changed, GitLogCtx, .now_ms = args->now_ms);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        // the rest is over: the next step reads the graph
        EMBED_CALL(changed, GitLogCtx, .now_ms = args->now_ms - CLI_GIT_LOG_REST_MS);
        return 1;
    }
    return 0;
}

// One cli_git_log_key as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogKeyJob;

static void cli_git_log_key_job(void *context)
{
    CliGitLogKeyJob *const job = context;
    job->out = cli_git_log_key_run(job->args);
}

int cli_git_log_key(const CliGitLogCfg *args)
{
    CliGitLogKeyJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_key_job, &job);
    return job.out;
}

static void cli_git_log_option_run(const CliGitLogCfg *args)
{
    if ((args->which != CLI_GIT_LOG_REPO) || (s_log.repositories < 2u))
    {
        return;
    }
    s_log.chosen = (s_log.chosen + 1u < s_log.repositories) ? s_log.chosen + 1u : 0u;
    s_read.asked = 1;
}

// One cli_git_log_option as a job: what the caller asks
typedef struct
{
    const CliGitLogCfg *args;
} CliGitLogOptionJob;

static void cli_git_log_option_job(void *context)
{
    const CliGitLogOptionJob *const job = context;
    cli_git_log_option_run(job->args);
}

void cli_git_log_option(const CliGitLogCfg *args)
{
    CliGitLogOptionJob job = {args};
    job_ring_run(&s_log_jobs, cli_git_log_option_job, &job);
    if (s_woken != EMBED_NULL)
    {
        s_woken();
    }
}

static void cli_git_log_authors_set_run(const CliGitLogCfg *args)
{
    s_log.authors = args->on;
    // the folder that the setting goes into and the error line, for the save alone
    char *const folder = g_platform_guard->temporary_buf_alloc(PATH_MAX_LEN + ERR_MSG_MAX_LEN, g_git_log_owner);
    if (folder != EMBED_NULL)
    {
        VerbaLinea err_msg = {folder + PATH_MAX_LEN, ERR_MSG_MAX_LEN, 0ULL};
        if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
        {
            (void)state_value_save(&(StateValueCfg){.folder = folder,
                                                    .key = GIT_LOG_AUTHORS_KEY,
                                                    .value = args->on ? "true" : "false",
                                                    .err_msg = &err_msg});
        }
        g_platform_guard->buf_release(folder, g_git_log_owner);
    }
    EMBED_CALL(changed, GitLogCtx, .now_ms = args->now_ms - CLI_GIT_LOG_REST_MS);
}

// One cli_git_log_authors_set as a job: what the caller asks
typedef struct
{
    const CliGitLogCfg *args;
} CliGitLogAuthorsSetJob;

static void cli_git_log_authors_set_job(void *context)
{
    const CliGitLogAuthorsSetJob *const job = context;
    cli_git_log_authors_set_run(job->args);
}

void cli_git_log_authors_set(const CliGitLogCfg *args)
{
    CliGitLogAuthorsSetJob job = {args};
    job_ring_run(&s_log_jobs, cli_git_log_authors_set_job, &job);
}

static int cli_git_log_authors_run(const CliGitLogCfg *args)
{
    (void)args;
    return s_log.authors;
}

// One cli_git_log_authors as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogAuthorsJob;

static void cli_git_log_authors_job(void *context)
{
    CliGitLogAuthorsJob *const job = context;
    job->out = cli_git_log_authors_run(job->args);
}

int cli_git_log_authors(const CliGitLogCfg *args)
{
    CliGitLogAuthorsJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_authors_job, &job);
    return job.out;
}

static unsigned long long cli_git_log_query_run(const CliGitLogCfg *args)
{
    return EMBED_CALL(text_typed.copy, TypedCfg, .typed = &s_log.query, .dst = args->text_out,
                      .capacity = CLI_GIT_LOG_QUERY_MAX);
}

// One cli_git_log_query as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    unsigned long long out;
} CliGitLogQueryJob;

static void cli_git_log_query_job(void *context)
{
    CliGitLogQueryJob *const job = context;
    job->out = cli_git_log_query_run(job->args);
}

unsigned long long cli_git_log_query(const CliGitLogCfg *args)
{
    CliGitLogQueryJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_query_job, &job);
    return job.out;
}

static const char *cli_git_log_repo_run(const CliGitLogCfg *args)
{
    *args->count_out = s_log.listed ? s_log.repositories : 0u;
    return s_log.label;
}

// One cli_git_log_repo as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    const char *out;
} CliGitLogRepoJob;

static void cli_git_log_repo_job(void *context)
{
    CliGitLogRepoJob *const job = context;
    job->out = cli_git_log_repo_run(job->args);
}

const char *cli_git_log_repo(const CliGitLogCfg *args)
{
    CliGitLogRepoJob job = {args, EMBED_NULL};
    job_ring_run(&s_log_jobs, cli_git_log_repo_job, &job);
    return job.out;
}

static void cli_git_log_relist_run(const CliGitLogCfg *args)
{
    EMBED_CALL(list, GitLogCtx, .root = args->root);
}

// One cli_git_log_relist as a job: what the caller asks
typedef struct
{
    const CliGitLogCfg *args;
} CliGitLogRelistJob;

static void cli_git_log_relist_job(void *context)
{
    const CliGitLogRelistJob *const job = context;
    cli_git_log_relist_run(job->args);
}

void cli_git_log_relist(const CliGitLogCfg *args)
{
    CliGitLogRelistJob job = {args};
    job_ring_run(&s_log_jobs, cli_git_log_relist_job, &job);
}

// the job of cli_git_log_ask. With no tree there is nothing to wait for, and the list empties at once
static void cli_git_log_ask_job(void *context)
{
    const CliGitLogRelistJob *const job = context;
    if (job->args->root == EMBED_NULL)
    {
        cli_git_log_relist_run(job->args);
        return;
    }
    s_read.asked = 1;
}

void cli_git_log_ask(const CliGitLogCfg *args)
{
    CliGitLogRelistJob job = {args};
    job_ring_run(&s_log_jobs, cli_git_log_ask_job, &job);
    if (s_woken != EMBED_NULL)
    {
        s_woken();
    }
}

static int cli_git_log_step_run(const CliGitLogCfg *args)
{
    int placed = 0;
    if (cli_git_work_ended(&s_read.work))
    {
        // a list goes in place where the window has its tree still, and the reader asked for no other one since
        placed = (args->root != EMBED_NULL) && !s_log.waits && !s_read.asked &&
                 cellul.eq(&(CatenaFinitaCfg){.src = args->root, .other = s_read.root, .cap = PATH_MAX_LEN});
        if (placed)
        {
            list_placed();
        }
        else
        {
            list_dropped(&s_read.log);
        }
    }
    if (!args->on || s_read.work.going)
    {
        return placed;
    }
    const int stale = (EMBED_ATOMIC_EXCHANGE_32(&s_stale, 0u) != 0u) && s_log.listed;
    const int rested = s_log.waits && (args->now_ms - s_log.changed_ms >= CLI_GIT_LOG_REST_MS);
    if (!stale && !rested && !s_read.asked)
    {
        return placed;
    }
    if (args->root != EMBED_NULL)
    {
        list_prepared(args->root);
        if (cli_git_work_begin(&s_read.work))
        {
            return placed;
        }
    }
    EMBED_CALL(list, GitLogCtx, .root = args->root);
    return 1;
}

// One cli_git_log_step as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogStepJob;

static void cli_git_log_step_job(void *context)
{
    CliGitLogStepJob *const job = context;
    job->out = cli_git_log_step_run(job->args);
}

int cli_git_log_step(const CliGitLogCfg *args)
{
    CliGitLogStepJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_step_job, &job);
    return job.out;
}

static unsigned long long cli_git_log_deadline_ms_run(const CliGitLogCfg *args)
{
    (void)args;
    // the end of a read wakes the window, and the rest that passed in its course needs no clock
    return (s_log.waits && !s_read.work.going) ? s_log.changed_ms + CLI_GIT_LOG_REST_MS : 0ULL;
}

// One cli_git_log_deadline_ms as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    unsigned long long out;
} CliGitLogDeadlineMsJob;

static void cli_git_log_deadline_ms_job(void *context)
{
    CliGitLogDeadlineMsJob *const job = context;
    job->out = cli_git_log_deadline_ms_run(job->args);
}

unsigned long long cli_git_log_deadline_ms(const CliGitLogCfg *args)
{
    CliGitLogDeadlineMsJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_deadline_ms_job, &job);
    return job.out;
}

void cli_git_log_stale(const CliGitLogCfg *args)
{
    (void)args;
    EMBED_ATOMIC_STORE(&s_stale, 1u);
    if (s_woken != EMBED_NULL)
    {
        s_woken();
    }
}

static unsigned int cli_git_log_rows_run(const CliGitLogCfg *args)
{
    (void)args;
    return s_log.rows;
}

// One cli_git_log_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    unsigned int out;
} CliGitLogRowsJob;

static void cli_git_log_rows_job(void *context)
{
    CliGitLogRowsJob *const job = context;
    job->out = cli_git_log_rows_run(job->args);
}

unsigned int cli_git_log_rows(const CliGitLogCfg *args)
{
    CliGitLogRowsJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_rows_job, &job);
    return job.out;
}

static int cli_git_log_row_run(const CliGitLogCfg *args)
{
    const GitLog *const log = &s_log;
    CliGitLogRow *const row = args->row;
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = EMBED_SIZEOF(*row)});
    if (args->at >= log->rows)
    {
        return 0;
    }
    if (args->at == 0u)
    {
        CliRepository chosen = {0};
        const int listed = (log->repositories != 0u) && (log->chosen < log->repositories);
        if (listed)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_log.repositories_cell,
                                                                         .offset = GIT_LOG_REPOSITORY_AT(log->chosen),
                                                                         .dst = &chosen,
                                                                         .bytes = EMBED_SIZEOF(CliRepository)});
        }
        row->type = CLI_GIT_LOG_ROW_BRANCH;
        row->text =
            (listed && chosen.has_branch)
                ? EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->repositories_text,
                             .at = chosen.branch, .dst = row->text_copied, .capacity = CLI_GIT_LOG_TEXT)
                : GIT_LOG_NO_BRANCH;
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = NAME_MAX_LEN});
        memor.cpy(&(MemoriaCfg){.dst = row->second_copied, .src = log->count, .bytes = log->count_length + 1ULL});
        row->second = row->second_copied;
        row->second_length = log->count_length;
        return 1;
    }
    unsigned int under = 0u;
    GitLogOpened record;
    int opened = 0;
    const unsigned int commit = EMBED_CALL(commit_of, GitLogCtx, .at = args->at, .under_out = &under,
                                           .record_out = &record, .opened_out = &opened);
    CliDrawn drawn_read_out;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_log.graph_cell,
                                                                 .offset = GIT_LOG_DRAWN_AT(commit),
                                                                 .dst = &drawn_read_out,
                                                                 .bytes = EMBED_SIZEOF(CliDrawn)});
    const CliDrawn *const drawn = &drawn_read_out;
    row->id = EMBED_CALL(commit_id, GitLogCtx, .at = commit, .out = row->id_copied);
    if (under == 0u)
    {
        row->type = CLI_GIT_LOG_ROW_COMMIT;
        row->text = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->graph_text,
                               .at = drawn->subject, .dst = row->text_copied, .capacity = CLI_GIT_LOG_TEXT);
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = CLI_GIT_LOG_TEXT});
        if (log->authors)
        {
            row->second = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->graph_text,
                                     .at = drawn->author, .dst = row->second_copied, .capacity = NAME_MAX_LEN);
            row->second_length = cellul.len(&(CatenaFinitaCfg){.src = row->second, .cap = NAME_MAX_LEN});
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = log->days,
                                .offset = (unsigned long long)commit * CLI_GIT_LOG_DAY,
                                .dst = row->day_copied,
                                .bytes = CLI_GIT_LOG_DAY});
        row->day = row->day_copied;
        row->open = opened && record.displayed;
        row->merge = drawn->parents > 1u;
        row->lane_at = drawn->lane_at;
        row->color = drawn->color;
        // the commit's strokes copied out of the graph's cell into the row's own, cut to CLI_GIT_LOG_ROW_STROKES
        row->strokes = (drawn->stroke_count < CLI_GIT_LOG_ROW_STROKES) ? drawn->stroke_count : CLI_GIT_LOG_ROW_STROKES;
        if (row->strokes != 0u)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = log->graph_cell,
                                    .offset = GIT_LOG_STROKE_AT(drawn->first_stroke),
                                    .dst = row->stroke_copied,
                                    .bytes = (unsigned long long)row->strokes * 4ULL * EMBED_SIZEOF(unsigned int)});
        }
        row->stroke = row->stroke_copied;
        row->refs = drawn->refs;
        row->across = drawn->across;
        return 1;
    }
    if (record.count == 0u)
    {
        row->type = CLI_GIT_LOG_ROW_NONE;
        row->text = GIT_LOG_NONE;
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = NAME_MAX_LEN});
        return 1;
    }
    // the file's record, then its path copied out of the commit's cell into the row's text, its end measured first
    GitLogFile file;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = record.cell, .offset = GIT_LOG_FILE_AT(under - 1u), .dst = &file, .bytes = EMBED_SIZEOF(file)});
    const unsigned long long path_at = GIT_LOG_FILE_AT(record.count) + file.path;
    const unsigned long long measured =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = record.cell, .offset = path_at});
    const unsigned long long path_length = (measured < PATH_MAX_LEN - 1ULL) ? measured : PATH_MAX_LEN - 1ULL;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = record.cell, .offset = path_at, .dst = row->text_copied, .bytes = path_length});
    row->text_copied[path_length] = '\0';
    row->type = CLI_GIT_LOG_ROW_FILE;
    row->path = row->text_copied;
    row->state = file.state;
    row->text = row->path + ((file.name < path_length) ? file.name : path_length);
    row->text_length = path_length - ((file.name < path_length) ? file.name : path_length);
    row->second = row->path;
    row->second_length = (file.name > 0u) ? file.name - 1u : 0u;
    return 1;
}

// One cli_git_log_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogRowJob;

static void cli_git_log_row_job(void *context)
{
    CliGitLogRowJob *const job = context;
    job->out = cli_git_log_row_run(job->args);
}

int cli_git_log_row(const CliGitLogCfg *args)
{
    CliGitLogRowJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_row_job, &job);
    return job.out;
}

static int cli_git_log_ref_run(const CliGitLogCfg *args)
{
    const GitLog *const log = &s_log;
    CliGitLogRef *const ref = args->ref;
    memor.set(&(MemoriaCfg){.dst = ref, .val = 0, .bytes = EMBED_SIZEOF(*ref)});
    unsigned int under = 0u;
    GitLogOpened record;
    int opened = 0;
    const unsigned int commit = EMBED_CALL(commit_of, GitLogCtx, .at = args->at, .under_out = &under,
                                           .record_out = &record, .opened_out = &opened);
    CliDrawn drawn = {0};
    if (commit != CLI_GIT_GRAPH)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_log.graph_cell,
                                                                     .offset = GIT_LOG_DRAWN_AT(commit),
                                                                     .dst = &drawn,
                                                                     .bytes = EMBED_SIZEOF(CliDrawn)});
    }
    if ((commit == CLI_GIT_GRAPH) || (under != 0u) || (args->which >= drawn.refs))
    {
        return 0;
    }
    // a name as git writes it: `HEAD -> ` before the branch HEAD is on, `HEAD` alone where it is on none,
    // and `tag: ` before a tag
    const char *name = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &log->graph_text,
                                  .at = drawn.ref[args->which], .dst = ref->copied, .capacity = NAME_MAX_LEN);
    if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "HEAD -> ", .cap = NAME_MAX_LEN}))
    {
        ref->head = 1;
        name += 8;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "HEAD", .cap = NAME_MAX_LEN}))
    {
        ref->head = 1;
    }
    else if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "tag: ", .cap = NAME_MAX_LEN}))
    {
        ref->tag = 1;
        name += 5;
    }
    ref->name = name;
    ref->length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN});
    return 1;
}

// One cli_git_log_ref as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogRefJob;

static void cli_git_log_ref_job(void *context)
{
    CliGitLogRefJob *const job = context;
    job->out = cli_git_log_ref_run(job->args);
}

int cli_git_log_ref(const CliGitLogCfg *args)
{
    CliGitLogRefJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_ref_job, &job);
    return job.out;
}

// the commit at the graph's place `which` opened or closed, its files read from the tree at `root` as it first opens,
// and the rows indexed again
EMBED_INLINE void commit_toggle(const GitLogCtx *args)
{
    const unsigned int at = EMBED_CALL(opened_at, GitLogCtx, .which = args->which);
    if (at < s_log.opens)
    {
        GitLogOpened record;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_log.opened, .offset = GIT_LOG_OPENED_AT(at), .dst = &record, .bytes = EMBED_SIZEOF(record)});
        record.displayed = !record.displayed;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_log.opened, .offset = GIT_LOG_OPENED_AT(at), .src = &record, .bytes = EMBED_SIZEOF(record)});
    }
    else
    {
        char id[CLI_GIT_LOG_ID];
        (void)EMBED_CALL(commit_id, GitLogCtx, .at = args->which, .out = id);
        EMBED_CALL(files_read, GitLogCtx, .which = args->which, .text = id,
                   .id = EMBED_CALL(id_number, GitLogCtx, .text = id), .root = args->root);
    }
    EMBED_CALL(rows_index, GitLogCtx, .at = 0u);
}

static void cli_git_log_toggle_run(const CliGitLogCfg *args)
{
    unsigned int under = 0u;
    GitLogOpened record;
    int opened = 0;
    const unsigned int commit = EMBED_CALL(commit_of, GitLogCtx, .at = args->at, .under_out = &under,
                                           .record_out = &record, .opened_out = &opened);
    if ((commit != CLI_GIT_GRAPH) && (under == 0u))
    {
        EMBED_CALL(commit_toggle, GitLogCtx, .which = commit, .root = args->root);
    }
}

// One cli_git_log_toggle as a job: what the caller asks
typedef struct
{
    const CliGitLogCfg *args;
} CliGitLogToggleJob;

static void cli_git_log_toggle_job(void *context)
{
    const CliGitLogToggleJob *const job = context;
    cli_git_log_toggle_run(job->args);
}

void cli_git_log_toggle(const CliGitLogCfg *args)
{
    CliGitLogToggleJob job = {args};
    job_ring_run(&s_log_jobs, cli_git_log_toggle_job, &job);
}

static int cli_git_log_toggle_id_run(const CliGitLogCfg *args)
{
    for (unsigned int at = 0u; s_log.listed && (at < s_log.commits); at += 1u)
    {
        char id[CLI_GIT_LOG_ID];
        (void)EMBED_CALL(commit_id, GitLogCtx, .at = at, .out = id);
        if (cellul.eq(&(CatenaFinitaCfg){.src = id, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            EMBED_CALL(commit_toggle, GitLogCtx, .which = at, .root = args->root);
            return 1;
        }
    }
    return 0;
}

// One cli_git_log_toggle_id as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogToggleIdJob;

static void cli_git_log_toggle_id_job(void *context)
{
    CliGitLogToggleIdJob *const job = context;
    job->out = cli_git_log_toggle_id_run(job->args);
}

int cli_git_log_toggle_id(const CliGitLogCfg *args)
{
    CliGitLogToggleIdJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_toggle_id_job, &job);
    return job.out;
}

static int cli_git_log_message_run(const CliGitLogCfg *args)
{
    if (!s_log.listed || (args->root == EMBED_NULL))
    {
        return 0;
    }
    // the repository's path and the error line, for the read alone
    char *const root = g_platform_guard->temporary_buf_alloc(PATH_MAX_LEN + ERR_MSG_MAX_LEN, g_git_log_owner);
    if (root == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea err_msg = {root + PATH_MAX_LEN, ERR_MSG_MAX_LEN, 0ULL};
    EMBED_CALL(root_write, GitLogCtx, .root = args->root, .out = root);
    const char *const request[4] = {"log", "-1", "--format=%B", args->name};
    const int read = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = root,
                                .out = args->out, .count = 4u, .err_msg = &err_msg, .request = request);
    g_platform_guard->buf_release(root, g_git_log_owner);
    return read;
}

// One cli_git_log_message as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogMessageJob;

static void cli_git_log_message_job(void *context)
{
    CliGitLogMessageJob *const job = context;
    job->out = cli_git_log_message_run(job->args);
}

int cli_git_log_message(const CliGitLogCfg *args)
{
    CliGitLogMessageJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_message_job, &job);
    return job.out;
}

static int cli_git_log_menu_run(const CliGitLogCfg *args)
{
    CliGitLogRow row;
    if (!EMBED_CALL(cli_git_log.row, CliGitLogCfg, .at = args->at, .row = &row) ||
        ((row.type != CLI_GIT_LOG_ROW_COMMIT) && (row.type != CLI_GIT_LOG_ROW_FILE)))
    {
        return 0;
    }
    // the rows run with the commit's id or the file's path, which are in the cells while the menu is open
    menus_own_begin();
    if (row.type == CLI_GIT_LOG_ROW_FILE)
    {
        // A file's rows show the file in its commit against the file as it is. They also show the commit's changes to
        // the file. Each row has the catalog's label. A tab parts the row's two words, and the row copies them. Copy
        // Path comes after them
        char file_commit_words[PATH_MAX_LEN];
        char commit_file_words[PATH_MAX_LEN];
        VerbaLinea file_commit = {file_commit_words, EMBED_SIZEOF(file_commit_words), 0ULL};
        mmgr_line_put(&file_commit, row.path);
        mmgr_line_ch(&file_commit, '\t');
        mmgr_line_put(&file_commit, row.id);
        VerbaLinea commit_file = {commit_file_words, EMBED_SIZEOF(commit_file_words), 0ULL};
        mmgr_line_put(&commit_file, row.id);
        mmgr_line_ch(&commit_file, '\t');
        mmgr_line_put(&commit_file, row.path);
        if ((mmgr_line_finish(&file_commit) != 0ULL) && (mmgr_line_finish(&commit_file) != 0ULL))
        {
            const int compared =
                menus_own_named(&(MenusCfg){.command = "commit-compare", .item_args = file_commit_words});
            const int changed =
                menus_own_named(&(MenusCfg){.command = "commit-file-changes", .item_args = commit_file_words});
            if (compared || changed)
            {
                menus_own_line();
            }
        }
        menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.files.file-copy-path"),
                                                             "file-copy-path", "", row.path, "", "", 0, 0, 0, 0, 0u}});
        return 1;
    }
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){row.open ? command_line_message("own-menu.close-files")
                                                                  : command_line_message("menu.commits.commit-files"),
                                                         "commit-files", "", row.id, "", "", 0, 0, 0, 0, 0u}});
    menus_own_line();
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.commits.commit-copy-id"),
                                                         "commit-copy-id", "", row.id, "", "", 0, 0, 0, 0, 0u}});
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.commits.commit-copy-message"),
                                                         "commit-copy-message", "", row.id, "", "", 0, 0, 0, 0, 0u}});
    return 1;
}

// One cli_git_log_menu as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliGitLogCfg *args;
    int out;
} CliGitLogMenuJob;

static void cli_git_log_menu_job(void *context)
{
    CliGitLogMenuJob *const job = context;
    job->out = cli_git_log_menu_run(job->args);
}

int cli_git_log_menu(const CliGitLogCfg *args)
{
    CliGitLogMenuJob job = {args, 0};
    job_ring_run(&s_log_jobs, cli_git_log_menu_job, &job);
    return job.out;
}
