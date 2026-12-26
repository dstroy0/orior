// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_pages.c: a file opened paged. The code reads its index behind the page, and its lines from the disk and from the
// lines written over it. That is for the page and for the walk of its colors
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/job_ring/job_workers.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/file_paging/file_paging.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "files.h"
#include "pages.h"

#include "embed_dispatch_layout.h"

typedef struct CliPagesLinesCtx CliPagesLinesCtx;
typedef struct CliPagesLinesErrMsgCtx CliPagesLinesErrMsgCtx;
typedef struct CliPagesErrMsgCtx CliPagesErrMsgCtx;
typedef struct CliPagesPathCtx CliPagesPathCtx;
typedef struct CliPagesOneCtx CliPagesOneCtx;
typedef struct CliPagesAnswerCtx CliPagesAnswerCtx;

// the max bytes of text that find searches at a time, with its units and its search each in cells of several times that
#define CLI_PAGE_FIND_TEXT (1u << 22u)

// the end of the shadow's name, after a dot and the file's name, beside the file
#define CLI_PAGE_SHADOW ".~"

// the end of the name that the file before a save takes beside, where edits came while the save went on
#define CLI_PAGE_BEFORE ".~before"

// the bytes of the reason that a save gives, its room beside a path
#define CLI_PAGE_SAVE_WHY (PATH_MAX_LEN + 256u)

// The numbers of a view's place (cli_pages_on_view). That is the lines about a moving view's rows that the code gives
// it. Also one more for each SPREAD lines of the step that it moved. That reaches as far as its next step can differ
// from the last, no more than the lines that a step reads.
//
// Also the lines about the rows of a view at rest and the minimap's that it saves. Also the bytes of whole lines that a
// step toward those reads, 16 lines at the least, and the max lines that it saves. Also the milliseconds within which a
// report follows the last, so that the view moves at the step between them
#define CLI_PAGE_EDGE 8ULL
#define CLI_PAGE_SPREAD 4ULL
#define CLI_PAGE_ADJACENT 100ULL
#define CLI_PAGE_REMAINDER_BYTES (128ULL * 1024ULL)
#define CLI_PAGE_REMAINDER_MIN 16ULL
#define CLI_PAGE_SAVED 2000ULL
#define CLI_PAGE_STILL 100ULL

// the max paged texts open at once
#define CLI_PAGED_MAX 64u

// A paged text in a fixed place of its own, taken when it opens. The code gives it back once the caller lets it go and
// its index stopped. That is the next stored, its key, and its file open paged with the shadow beside it. Also the
// thread that reads its index behind the view.
//
// Also the view that the page reported last: whether it reported one, the line at its top and the millisecond of the
// report
typedef struct CliPaged
{
    int reserved;
    struct CliPaged *next;
    char key[NAME_MAX_LEN];
    FilePaged paged;
    Thread reader;
    int viewed;
    unsigned long long view_top;
    unsigned long long view_at;
    // The file that the text saves to, and whether the text reads the file before its last save, beside it. Then
    // whether an edit since that save asked for a copy of the file, which a refusal of the system does not repeat. Then
    // whether other programs change the file, and the mark of the file as the text read it (view_file_mark). Then the
    // serial of the edits of the text, and how its save stands, with the reason of a refusal
    char file[PATH_MAX_LEN];
    int before;
    int kept;
    int shared;
    unsigned long long mark;
    unsigned int edits;
    CliPagesSave save;
    char save_why[CLI_PAGE_SAVE_WHY];
} CliPaged;

// whether a save of the text goes on
static int pages_saves(const CliPaged *one);
// `run` with `context` run as one job of the pages (cli_pages.c)
static void cli_pages_run(void (*run)(void *context), void *context);
// The end of the save of the text, where one goes on, after the wait for its work. The caller runs in a job of the
// pages
static void pages_saving_ended(const CliPaged *one);
// the copy of the file of the text ended, where one goes on, after the wait for it
static void pages_keeping_ended(const CliPaged *one);

// the paged text stored under `key`, or NULL with why given. The callers of this and of the calls below run in a
// job of the pages (cli_pages.c)
static CliPaged *cli_paged_get(const CliPagesErrMsgCtx *args);
// the answer of a call of file_paging over `one`: 1 where it is FILE_PAGE_DONE, else 0 with why given. A line longer
// than a read names `line`, and a write that failed names `path` (cli_pages.c)
static int cli_page_answered(const CliPagesAnswerCtx *args);
// the text's lines from `from` to before `to`, as far as it holds them, into `lines`. 1, or 0 with why given
// (cli_pages.c)
static int cli_page_lines_get(const CliPagesLinesErrMsgCtx *args);
// the lines of `one` from `from`, up to `*block_max` of them and none past `total`, read whole into `lines`
// (file_paging_block_read). 1, or 0 with why given (cli_pages.c)
static int cli_page_block_read(const CliPagesLinesCtx *args);
// the text's shape, written (cli_pages.c)
static void cli_page_shape_write(const CliPagesOneCtx *args);
// the file at `path`, opened as the text `key`. Its index reads behind where `behind` asks for it, and is whole before
// the call answers where not. 1, or 0 with why given (cli_pages.c)
static int cli_page_open_read_state(const CliPagesErrMsgCtx *args);

// the path beside `path` named a dot, its file's name and `ending` (cli_pages.c)
static void cli_page_adjacent(const CliPagesPathCtx *args);

struct CliPagesLinesCtx
{
    FilePageLines *lines;
    VerbaLinea *err_msg;
    CliPaged *one;
    unsigned long long from;
    unsigned long long total;
    unsigned long long *block_max;
    unsigned long long *to;
};

struct CliPagesLinesErrMsgCtx
{
    FilePageLines *lines;
    VerbaLinea *err_msg;
    CliPaged *one;
    unsigned long long from;
    unsigned long long to_value;
};

struct CliPagesErrMsgCtx
{
    VerbaLinea *err_msg;
    const char *key;
    VerbaLinea *out;
    const char *path;
    int behind;
    int shared;
};

struct CliPagesPathCtx
{
    const char *path;
    const char *ending;
    char *adjacent;
};

struct CliPagesOneCtx
{
    CliPaged *one;
    VerbaLinea *out;
};

struct CliPagesAnswerCtx
{
    FilePageAnswer answer;
    const CliPaged *one;
    unsigned long long line;
    const char *path;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*page_block_read)(const CliPagesLinesCtx *args);
} CliPagesLinesNsTable;
EMBED_TABLE_LAYOUT(CliPagesLinesNsTable, page_block_read);
EMBED_TABLE_STORAGE CliPagesLinesNsTable cli_pages_lines_internal EMBED_UNUSED = {
    .page_block_read = cli_page_block_read,
};

typedef struct
{
    CliPaged *(*paged_get)(const CliPagesErrMsgCtx *args);
    int (*page_open_read_state)(const CliPagesErrMsgCtx *args);
} CliPagesErrMsgNs;
EMBED_TABLE_LAYOUT(CliPagesErrMsgNs, paged_get, page_open_read_state);
EMBED_TABLE_STORAGE CliPagesErrMsgNs cli_pages_err_msg_internal EMBED_UNUSED = {
    .paged_get = cli_paged_get,
    .page_open_read_state = cli_page_open_read_state,
};

typedef struct
{
    void (*page_shape_write)(const CliPagesOneCtx *args);
} CliPagesOneNs;
EMBED_TABLE_LAYOUT(CliPagesOneNs, page_shape_write);
EMBED_TABLE_STORAGE CliPagesOneNs cli_pages_one_internal EMBED_UNUSED = {
    .page_shape_write = cli_page_shape_write,
};

typedef struct
{
    int (*page_lines_get)(const CliPagesLinesErrMsgCtx *args);
} CliPagesLinesErrMsgNs;
EMBED_TABLE_LAYOUT(CliPagesLinesErrMsgNs, page_lines_get);
EMBED_TABLE_STORAGE CliPagesLinesErrMsgNs cli_pages_lines_err_msg_internal EMBED_UNUSED = {
    .page_lines_get = cli_page_lines_get,
};

typedef struct
{
    int (*page_answered)(const CliPagesAnswerCtx *args);
} CliPagesAnswerNs;
EMBED_TABLE_LAYOUT(CliPagesAnswerNs, page_answered);
EMBED_TABLE_STORAGE CliPagesAnswerNs cli_pages_answer_internal EMBED_UNUSED = {
    .page_answered = cli_page_answered,
};

typedef struct
{
    void (*page_adjacent)(const CliPagesPathCtx *args);
} CliPagesPathNsTable;
EMBED_TABLE_LAYOUT(CliPagesPathNsTable, page_adjacent);
EMBED_TABLE_STORAGE CliPagesPathNsTable cli_pages_path_internal EMBED_UNUSED = {
    .page_adjacent = cli_page_adjacent,
};

// the first of the paged texts stored, which only a job of the pages reads and writes (cli_pages.c)
static CliPaged *s_cli_paged = NULL;

// the wake of the indexes (cli_pages.c)
static Wake s_cli_index_wake = WAKE_INIT;

// The jobs of the pages, on a claim and job ring of their own
static JobRing s_pages_jobs = JOB_RING_INIT(s_pages_jobs);

static void cli_pages_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_pages_jobs, run, context);
}

typedef struct
{
    CliPaged *one;
    unsigned long long from;
    unsigned long long to;
    FilePageLines *lines;
    const CliPaged *one_read;
    unsigned long long size;
    const char *text;
    unsigned long long cut;
    unsigned long long *units;
    unsigned long long one_u64;
    unsigned long long other;
    unsigned long long total;
    const FilePageLines *lines_read;
    unsigned long long at;
    unsigned long long width;
    unsigned long long pivot;
    unsigned long long *from_pointer;
    unsigned long long *to_pointer;
    int below;
    int moving;
    const CliPagesView *view;
    unsigned long long last;
    int follows;
} PagesCtx;

// a paged text let go: the code takes it off the texts stored. It stops its index before it gives the cells back, since
// its reader writes into them. Then it closes the file, which removes its shadow, and gives its place back
EMBED_INLINE void pages_let_go(const PagesCtx *args)
{
    pages_saving_ended(args->one);
    pages_keeping_ended(args->one);
    CliPaged **link = &s_cli_paged;
    while ((*link != NULL) && (*link != args->one))
    {
        link = &(*link)->next;
    }
    if (*link != NULL)
    {
        *link = args->one->next;
    }
    FilePageIndex *const index = &args->one->paged.index;
    EMBED_ATOMIC_STORE(&index->cancel, 1u);
    unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_cli_index_wake);
    while (EMBED_ATOMIC_LOAD(&index->read_state))
    {
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_cli_index_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_cli_index_wake);
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &args->one->paged);
    if (args->one->before)
    {
        (void)platform_file_removed(args->one->paged.path);
    }
    args->one->reserved = 0;
}

static CliPaged *cli_paged_get(const CliPagesErrMsgCtx *args)
{
    for (CliPaged *one = s_cli_paged; one != NULL; one = one->next)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = one->key, .other = args->key, .cap = POOL_BYTES}))
        {
            return one;
        }
    }
    command_line_message_put(&(MessageCfg){.id = "pages.no-paged-text-stored",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"key"},
                                           .values = (const char *const[]){args->key},
                                           .count = 1u});
    return NULL;
}

static int cli_page_answered(const CliPagesAnswerCtx *args)
{
    const CliPaged *const one = args->one;
    switch (args->answer)
    {
    case FILE_PAGE_DONE:
        return 1;
    case FILE_PAGE_UNINDEXED:
        mmgr_line_put(args->err_msg, command_line_message("pages.index-did-not-read"));
        break;
    case FILE_PAGE_NO_ROOM:
        mmgr_line_put(args->err_msg, command_line_message("pages-lines.not-enough-memory-lines"));
        break;
    case FILE_PAGE_SHADOW_UNREAD:
    case FILE_PAGE_SHADOW_UNWRITTEN:
        command_line_message_put(&(MessageCfg){
            .id = (args->answer == FILE_PAGE_SHADOW_UNREAD) ? "pages.cannot-read-3" : "pages-edit.cannot-write",
            .out = args->err_msg,
            .names = (const char *const[]){"shadow"},
            .values = (const char *const[]){one->paged.shadow},
            .count = 1u});
        break;
    case FILE_PAGE_LINE_LONGER:
    case FILE_PAGE_PAST_TEXT:
        command_line_message_put(&(MessageCfg){
            .id = (args->answer == FILE_PAGE_LINE_LONGER) ? "pages-lines.line-longer-than-reading"
                                                          : "pages-edit.edit-reaches-past-text",
            .out = args->err_msg,
            .number_names = (const char *const[]){(args->answer == FILE_PAGE_LINE_LONGER) ? "ull" : "line"},
            .numbers = &args->line,
            .number_count = 1u});
        break;
    case FILE_PAGE_PUT_LARGER:
        command_line_message_put(&(MessageCfg){.id = "pages-edit.lines-written-over-more",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){one->key},
                                               .count = 1u});
        break;
    case FILE_PAGE_INDEX_OPEN:
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.file-still-being-read"));
        break;
    case FILE_PAGE_UNWRITTEN:
        command_line_message_put(&(MessageCfg){.id = "archive-write.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"adjacent"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        break;
    case FILE_PAGE_UNREAD:
    default:
        mmgr_line_put(args->err_msg, command_line_message("pages.cannot-read-2"));
        break;
    }
    return 0;
}

// The index of a paged text's file, read a chunk at a time (file_paging_index_read). A reader behind the view is a
// thread that no caller waits for. The waiters on the index wake as the read ends, whole or refused a pass of the pool.
// The index lies in a fixed place of the paged texts, outside the pool. Thus a close of the text that waits on the read
// ends, and the drain of the pool's close ends with it
static void cli_index_read(void *context)
{
    // Explicit cast reads the context as the file whose index the reader writes
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = (FilePaged *)context);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_cli_index_wake);
}

static void cli_page_shape_write(const CliPagesOneCtx *args)
{
    if (args->out == NULL)
    {
        return;
    }
    int done = 0;
    const unsigned long long lines =
        EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &args->one->paged, .done = &done);
    mmgr_line_put(args->out, "{\"lines\":");
    mmgr_line_decimal(args->out, lines, 0u);
    mmgr_line_put(args->out, done ? ",\"indexed\":true,\"size\":" : ",\"indexed\":false,\"size\":");
    mmgr_line_decimal(args->out, args->one->paged.size, 0u);
    mmgr_line_ch(args->out, '}');
}

static int cli_page_open_read_state(const CliPagesErrMsgCtx *args)
{
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = args->path, .size_pointer = &size))
    {
        command_line_message_put(&(MessageCfg){.id = "pages.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    // the code lets go a text stored under the key already first, and stops its index and removes its shadow
    CliPaged *one = s_cli_paged;
    while ((one != NULL) && (!cellul.eq(&(CatenaFinitaCfg){.src = one->key, .other = args->key, .cap = POOL_BYTES})))
    {
        one = one->next;
    }
    if (one != NULL)
    {
        EMBED_CALL(pages_let_go, PagesCtx, .one = one);
    }
    // a paged text's record carries the index that its reader thread writes. The records stay fixed outside the pool,
    // one place for each paged text open at once, where they punch no hole in the persistent tier
    static CliPaged s_places[CLI_PAGED_MAX];
    one = NULL;
    for (unsigned int at = 0u; (one == NULL) && (at < CLI_PAGED_MAX); at += 1u)
    {
        one = (s_places[at].reserved == 0) ? &s_places[at] : NULL;
    }
    if (one == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages.not-enough-memory-paged"));
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = one, .val = 0, .bytes = sizeof(*one)});
    one->shared = args->shared;
    (void)view_file_mark(args->path, &one->mark);
    char shadow[PATH_MAX_LEN];
    EMBED_CALL(cli_pages_path_internal.page_adjacent, CliPagesPathCtx, .path = args->path, .ending = CLI_PAGE_SHADOW,
               .adjacent = shadow);
    const FilePageAnswer opened = EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &one->paged,
                                             .path = args->path, .shadow = shadow, .owner = g_editor_owner);
    if (opened == FILE_PAGE_NO_ROOM)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages.not-enough-memory-paged"));
        return 0;
    }
    if (opened != FILE_PAGE_DONE)
    {
        command_line_message_put(&(MessageCfg){.id = "pages.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    one->reserved = 1;
    VerbaLinea file = {one->file, sizeof(one->file), 0ULL};
    mmgr_line_put(&file, args->path);
    (void)mmgr_line_finish(&file);
    // a view's key holds its file's path, and the record keeps it in a name's room, as the view keeps its own
    VerbaLinea keyed = {one->key, sizeof(one->key), 0ULL};
    mmgr_line_put(&keyed, args->key);
    (void)mmgr_line_finish(&keyed);
    one->next = s_cli_paged;
    s_cli_paged = one;
    one->reader = (Thread){cli_index_read, &one->paged};
    if (!args->behind || !EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &one->reader))
    {
        cli_index_read(&one->paged);
    }
    EMBED_CALL(cli_pages_one_internal.page_shape_write, CliPagesOneCtx, .one = one, .out = args->out);
    return 1;
}

static int cli_pages_open_run(const CliPagesPathCfg *args)
{
    const int opened =
        EMBED_CALL(cli_pages_err_msg_internal.page_open_read_state, CliPagesErrMsgCtx, .key = args->key,
                   .path = args->path, .behind = 1, .shared = args->shared, .out = args->out, .err_msg = args->err_msg);
    return opened;
}

// One call of cli_pages_open as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesPathCfg *args;
    int result;
} CliPagesJobPagesOpen;

// the job of cli_pages_open, run by the thread that holds the claim of the pages
static void cli_pages_open_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesOpen *const call = (CliPagesJobPagesOpen *)context;
    call->result = cli_pages_open_run(call->args);
}

int cli_pages_open(const CliPagesPathCfg *args)
{
    CliPagesJobPagesOpen call = {args, 0};
    cli_pages_run(cli_pages_open_job, &call);
    return call.result;
}

static int cli_pages_shape_run(const CliPagesPathCfg *args)
{
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = args->err_msg);
    if (one != NULL)
    {
        EMBED_CALL(cli_pages_one_internal.page_shape_write, CliPagesOneCtx, .one = one, .out = args->out);
    }
    return one != NULL;
}

// One call of cli_pages_shape as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesPathCfg *args;
    int result;
} CliPagesJobPagesShape;

// the job of cli_pages_shape, run by the thread that holds the claim of the pages
static void cli_pages_shape_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesShape *const call = (CliPagesJobPagesShape *)context;
    call->result = cli_pages_shape_run(call->args);
}

int cli_pages_shape(const CliPagesPathCfg *args)
{
    CliPagesJobPagesShape call = {args, 0};
    cli_pages_run(cli_pages_shape_job, &call);
    return call.result;
}

static int cli_page_lines_get(const CliPagesLinesErrMsgCtx *args)
{
    const FilePageAnswer answer = EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &args->one->paged,
                                             .from = args->from, .to = args->to_value, .lines = args->lines);
    return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = answer, .one = args->one,
                      .err_msg = args->err_msg);
}

static int cli_page_block_read(const CliPagesLinesCtx *args)
{
    unsigned long long line = 0ULL;
    const FilePageAnswer answer = EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = &args->one->paged,
                                             .from = args->from, .total = args->total, .block_max = args->block_max,
                                             .to = args->to, .line = &line, .lines = args->lines);
    return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = answer, .one = args->one,
                      .line = line, .err_msg = args->err_msg);
}

// the bytes of the first `cut` characters of the `size` bytes of UTF-8 at `text`. That is all of them where `cut` is 0
// or they hold no more. Also the length of all of them in UTF-16's units, into `units`
EMBED_INLINE unsigned long long pages_cut_bytes(const PagesCtx *args)
{
    unsigned long long *units = args->units;
    unsigned long long characters = 0ULL;
    unsigned long long bytes = args->size;
    unsigned long long counted = 0ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        const unsigned char byte = (unsigned char)args->text[at];
        // a byte that continues a character starts none, and a character of four bytes is two of UTF-16's units
        if ((byte & 0xc0u) != 0x80u)
        {
            bytes = ((args->cut != 0ULL) && (characters == args->cut) && (bytes == args->size)) ? at : bytes;
            characters += 1ULL;
            counted += (byte >= 0xf0u) ? 2ULL : 1ULL;
        }
    }
    *units = counted;
    return bytes;
}

static int cli_pages_count_run(const CliPagesCfg *args)
{
    unsigned long long *lines = args->lines;
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = &err_msg);
    if (one != NULL)
    {
        *lines = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &one->paged, .done = args->whole);
    }
    return one != NULL;
}

// One call of cli_pages_count as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesCfg *args;
    int result;
} CliPagesJobPagesCount;

// the job of cli_pages_count, run by the thread that holds the claim of the pages
static void cli_pages_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesCount *const call = (CliPagesJobPagesCount *)context;
    call->result = cli_pages_count_run(call->args);
}

int cli_pages_count(const CliPagesCfg *args)
{
    CliPagesJobPagesCount call = {args, 0};
    cli_pages_run(cli_pages_count_job, &call);
    return call.result;
}

// One look of cli_pages_whole as a job of the pages: the key, and the lines read so far. Then whether the text is
// there, and whether its index ended. An index ends whole, or ends where the close of the pool refused its read a pass
typedef struct
{
    const char *key;
    unsigned long long *lines;
    int found;
    int ended;
} CliPagesJobPagesWhole;

// the job of one look of cli_pages_whole, run by the thread that holds the claim of the pages
static void cli_pages_whole_job(void *context)
{
    // Explicit cast reads the context as the look that the job runs
    CliPagesJobPagesWhole *const look = (CliPagesJobPagesWhole *)context;
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = look->key, .err_msg = &err_msg);
    look->found = (one != NULL);
    if (one != NULL)
    {
        int done = 0;
        *look->lines = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &one->paged, .done = &done);
        look->ended = done || (EMBED_ATOMIC_LOAD(&one->paged.index.read_state) == 0u);
    }
}

int cli_pages_whole(const CliPagesCfg *args)
{
    // the call reads the wake before the look. Thus an index that ends between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_cli_index_wake);
        CliPagesJobPagesWhole look = {args->key, args->lines, 0, 0};
        cli_pages_run(cli_pages_whole_job, &look);
        if (!look.found || look.ended)
        {
            return look.found;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_cli_index_wake, .seen = seen);
    }
}

static char *cli_pages_lines_alloc_run(const CliPagesFromCfg *args)
{
    unsigned long long *count = args->count;
    *count = 0ULL;
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned long long required = (args->to > args->from) ? (args->to - args->from) : 1ULL;
    FilePageLines lines = {.owner = g_editor_owner};
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = &err_msg);
    const int read = (one != NULL) &&
                     EMBED_CALL(cli_pages_lines_err_msg_internal.page_lines_get, CliPagesLinesErrMsgCtx, .one = one,
                                .from = args->from, .to_value = args->to, .lines = &lines, .err_msg = &err_msg) &&
                     !lines.full;
    // each line as UTF-8 and its NUL, in a cell of the caller's call, which gives it back as it ends. A byte that
    // starts no whole character goes as U+FFFD, three bytes
    const unsigned long long size = (3ULL * lines.used) + lines.count + 1ULL;
    char *const text = read ? g_platform_guard->temporary_buf_alloc(size, args->owner) : NULL;
    const unsigned long long reserved = (lines.count < required) ? lines.count : required;
    unsigned long long at = 0ULL;
    for (unsigned long long each = 0ULL; (text != NULL) && (each < reserved); each += 1ULL)
    {
        args->line[each] = text + at;
        VerbaLinea lossy = {text + at, size - at, 0ULL};
        // Explicit cast reads the line's chars as bytes
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &lossy,
                   .text_bytes = (const unsigned char *)lines.text + lines.start[each], .length = lines.length[each]);
        at += lossy.at;
        text[at] = '\0';
        at += 1ULL;
    }
    *count = (text != NULL) ? reserved : 0ULL;
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    return text;
}

// One call of cli_pages_lines_alloc as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesFromCfg *args;
    char *result;
} CliPagesJobPagesLinesAlloc;

// the job of cli_pages_lines_alloc, run by the thread that holds the claim of the pages
static void cli_pages_lines_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesLinesAlloc *const call = (CliPagesJobPagesLinesAlloc *)context;
    call->result = cli_pages_lines_alloc_run(call->args);
}

char *cli_pages_lines_alloc(const CliPagesFromCfg *args)
{
    CliPagesJobPagesLinesAlloc call = {args, NULL};
    cli_pages_run(cli_pages_lines_alloc_job, &call);
    return call.result;
}

// the lesser of two lines
EMBED_INLINE unsigned long long pages_min(const PagesCtx *args)
{
    return (args->one_u64 < args->other) ? args->one_u64 : args->other;
}

// the greater of two lines
EMBED_INLINE unsigned long long pages_max(const PagesCtx *args)
{
    return (args->one_u64 > args->other) ? args->one_u64 : args->other;
}

// the lines that a step of `one`, a text of `total` lines, reads: as many as REST_BYTES reach at the text's bytes a
// line. That is its size over its lines, with a line cut after `cut` characters that counts no more than those. The
// count is from REST_LEAST to half of SAVED
EMBED_INLINE unsigned long long pages_step(const PagesCtx *args)
{
    const unsigned long long whole = (args->total != 0ULL) ? ((args->one_read->paged.size / args->total) + 1ULL) : 1ULL;
    const unsigned long long each = ((args->cut != 0ULL) && ((args->cut + 1ULL) < whole)) ? (args->cut + 1ULL) : whole;
    const unsigned long long reached = (each != 0ULL) ? (CLI_PAGE_REMAINDER_BYTES / each) : CLI_PAGE_REMAINDER_BYTES;
    return EMBED_CALL(pages_min, PagesCtx,
                      .one_u64 = EMBED_CALL(pages_max, PagesCtx, .one_u64 = reached, .other = CLI_PAGE_REMAINDER_MIN),
                      .other = CLI_PAGE_SAVED / 2ULL);
}

// the rows the line `at` of `lines` takes in a view that wraps at `width` characters: as many as its UTF-16 units fill,
// one at the least
EMBED_INLINE unsigned long long pages_rows_get(const PagesCtx *args)
{
    unsigned long long units = 0ULL;
    (void)EMBED_CALL(pages_cut_bytes, PagesCtx, .text = args->lines_read->text + args->lines_read->start[args->at],
                     .size = args->lines_read->length[args->at], .cut = 0ULL, .units = &units);
    return ((args->width != 0ULL) && (units > args->width)) ? ((units + args->width - 1ULL) / args->width) : 1ULL;
}

// the lines of `one` from `from` to before `to`, read into `lines`, which the code reserves for them first. Returns 1
// where it read every one whole, else 0. The caller gives `lines` back either way
EMBED_INLINE int pages_positioned_read(const PagesCtx *args)
{
    CliPaged *one = args->one;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    FilePageLines *lines = args->lines;
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned long long required = to - from;
    *lines = (FilePageLines){.owner = g_editor_owner};
    return EMBED_CALL(cli_pages_lines_err_msg_internal.page_lines_get, CliPagesLinesErrMsgCtx, .one = one, .from = from,
                      .to_value = to, .lines = lines, .err_msg = &err_msg) &&
           !lines->full && (lines->count == required);
}

// the lines of `one` from `*from` to before `*to`, placed about the line `pivot` for a view that wraps at `width`
// characters. The code trims them to those that its rows take. That is as many on either side of `pivot` as fill the
// rows placed on that side, a line as many rows as its characters fill. They stay as placed where the view does not
// wrap, or the code cannot read the lines whole
EMBED_INLINE void pages_rows_trim(const PagesCtx *args)
{
    unsigned long long *from = args->from_pointer;
    unsigned long long *to = args->to_pointer;
    const int about = (args->width != 0ULL) && (args->pivot >= *from) && (args->pivot < *to);
    FilePageLines lines;
    if (about &&
        EMBED_CALL(pages_positioned_read, PagesCtx, .one = args->one, .from = *from, .to = *to, .lines = &lines))
    {
        unsigned long long first = args->pivot;
        for (unsigned long long rows = 0ULL; (first > *from) && (rows < (args->pivot - *from)); first -= 1ULL)
        {
            rows += EMBED_CALL(pages_rows_get, PagesCtx, .lines_read = &lines, .at = first - 1ULL - *from,
                               .width = args->width);
        }
        unsigned long long end = args->pivot;
        for (unsigned long long rows = 0ULL; (end < *to) && (rows < (*to - args->pivot)); end += 1ULL)
        {
            rows += EMBED_CALL(pages_rows_get, PagesCtx, .lines_read = &lines, .at = end - *from, .width = args->width);
        }
        *from = first;
        *to = end;
    }
    if (about)
    {
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    }
}

// the lines of `one` from `*from` to before `*to`, a step toward the ends of the page's lines. The step is below them
// where `below` is 1, and above where it is 0. The code trims them to those from the page's side that
// CLI_PAGE_REMAINDER_BYTES of their bytes reach. A line cut after `cut` characters counts no more than those. Where the
// view moves and wraps at `width` characters, they fill the rows placed, a line as many rows as its characters fill.
// The step is one line at the least, and stays as placed where the code cannot read the lines whole
EMBED_INLINE void pages_step_trim(const PagesCtx *args)
{
    unsigned long long *from = args->from_pointer;
    unsigned long long *to = args->to_pointer;
    FilePageLines lines;
    const unsigned long long required = *to - *from;
    if ((required != 0ULL) &&
        EMBED_CALL(pages_positioned_read, PagesCtx, .one = args->one, .from = *from, .to = *to, .lines = &lines))
    {
        const int by_rows = args->moving && (args->width != 0ULL);
        unsigned long long reserved = 0ULL;
        unsigned long long bytes = 0ULL;
        unsigned long long rows = 0ULL;
        while ((reserved < required) &&
               ((reserved == 0ULL) || ((bytes < CLI_PAGE_REMAINDER_BYTES) && (!by_rows || (rows < required)))))
        {
            const unsigned long long at = args->below ? reserved : (required - 1ULL - reserved);
            bytes += ((args->cut != 0ULL) && (args->cut < lines.length[at])) ? args->cut : lines.length[at];
            rows += by_rows ? EMBED_CALL(pages_rows_get, PagesCtx, .lines_read = &lines, .at = at, .width = args->width)
                            : 1ULL;
            reserved += 1ULL;
        }
        *to = args->below ? (*from + reserved) : *to;
        *from = args->below ? *from : (*to - reserved);
    }
    if (required != 0ULL)
    {
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    }
}

// a moving view of `one`, reported at `last` before, placed in a text of `total` lines and cut at its reach. Where the
// page's lines meet the rows it needs, the code takes its rows now and a report later. Where the report follows it,
// that is as far on its way as it went since `last`. About those rows go EDGE lines and a SPREADth of that step, no
// more than the lines that a step reads on either side. The answer is a step of lines past the page's lines on the side
// that it goes. That is once those rows come within ADJACENT lines of their end, or past it, else nothing
//
// Where they do not meet, as for a view that jumped away, the answer is those rows alone. Where the view went farther
// than its rows, those are only the rows of where it will be. It saves half of SAVED lines on either side of its rows,
// and every line in its answer. For a view that wraps, the answer is the lines that its rows take of those about them.
// A step is as many lines as fill its rows and CLI_PAGE_REMAINDER_BYTES of their bytes reach
EMBED_INLINE CliPagesPositioned pages_move_position(const PagesCtx *args)
{
    const unsigned long long top = EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->view->top,
                                              .other = (args->total != 0ULL) ? (args->total - 1ULL) : 0ULL);
    const unsigned long long down = (args->follows && (top > args->last)) ? (top - args->last) : 0ULL;
    const unsigned long long up = (args->follows && (top < args->last)) ? (args->last - top) : 0ULL;
    unsigned long long ahead;
    if (down != 0ULL)
    {
        ahead = top + down;
    }
    else if (top > up)
    {
        ahead = top - up;
    }
    else
    {
        ahead = 0ULL;
    }
    const int far = (down + up) > args->view->rows;
    const unsigned long long low = (far || (ahead < top)) ? ahead : top;
    const unsigned long long high = (far || (ahead > top)) ? ahead : top;
    const unsigned long long step =
        EMBED_CALL(pages_step, PagesCtx, .one_read = args->one, .total = args->total, .cut = args->view->columns);
    const unsigned long long spread =
        CLI_PAGE_EDGE + EMBED_CALL(pages_min, PagesCtx, .one_u64 = (down + up) / CLI_PAGE_SPREAD, .other = step);
    const unsigned long long first =
        EMBED_CALL(pages_min, PagesCtx, .one_u64 = (low > spread) ? (low - spread) : 0ULL, .other = args->total);
    const unsigned long long end =
        EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->total, .other = high + args->view->rows + spread);
    const int reaches = (args->view->cached_cut == 0ULL) || (args->view->cached_cut >= args->view->columns);
    const int meets = reaches && (args->view->cached_to > args->view->cached_from) &&
                      (args->view->cached_from <= end) && (args->view->cached_to >= first);
    const unsigned long long saved_from = (top > (CLI_PAGE_SAVED / 2ULL)) ? (top - (CLI_PAGE_SAVED / 2ULL)) : 0ULL;
    const unsigned long long saved_to = EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->total,
                                                   .other = top + args->view->rows + (CLI_PAGE_SAVED / 2ULL));
    CliPagesPositioned positioned = {first, first, args->view->columns, saved_from, saved_to};
    const int below =
        (up == 0ULL) && (args->view->cached_to < args->total) && (args->view->cached_to < (end + CLI_PAGE_ADJACENT));
    const int above =
        (up != 0ULL) && (args->view->cached_from > 0ULL) && ((args->view->cached_from + CLI_PAGE_ADJACENT) > first);
    if (!meets)
    {
        positioned.to = end;
        positioned.save_from = first;
        positioned.save_to = end;
        EMBED_CALL(pages_rows_trim, PagesCtx, .one = args->one, .width = args->view->width, .pivot = low,
                   .from_pointer = &positioned.from, .to_pointer = &positioned.to);
    }
    else if (below || (args->view->cached_to < end))
    {
        positioned.from = args->view->cached_to;
        positioned.to =
            EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->total,
                       .other = EMBED_CALL(pages_max, PagesCtx, .one_u64 = end, .other = args->view->cached_to + step));
        positioned.save_to = EMBED_CALL(pages_max, PagesCtx, .one_u64 = saved_to, .other = positioned.to);
        EMBED_CALL(pages_step_trim, PagesCtx, .one = args->one, .below = 1, .moving = 1, .cut = args->view->columns,
                   .width = args->view->width, .from_pointer = &positioned.from, .to_pointer = &positioned.to);
    }
    else if (above || (args->view->cached_from > first))
    {
        positioned.from =
            EMBED_CALL(pages_min, PagesCtx, .one_u64 = first,
                       .other = (args->view->cached_from > step) ? (args->view->cached_from - step) : 0ULL);
        positioned.to = args->view->cached_from;
        positioned.save_from = EMBED_CALL(pages_min, PagesCtx, .one_u64 = saved_from, .other = positioned.from);
        EMBED_CALL(pages_step_trim, PagesCtx, .one = args->one, .below = 0, .moving = 1, .cut = args->view->columns,
                   .width = args->view->width, .from_pointer = &positioned.from, .to_pointer = &positioned.to);
    }
    return positioned;
}

// a view of `one` at rest, a text of `total` lines, placed. Where the page does not hold its rows whole, the answer is
// its rows whole with EDGE about them. Then come the lines it wants below them, then above, a step at a time, and
// nothing where the page holds them all. It wants ADJACENT lines about its rows and the minimap's lines, within half of
// SAVED on either side of its rows. It saves those and every line within half of SAVED. Where it wraps, its rows are
// the lines that they take of those about them
//
// Its rows whole come from their first a step at a time. Each step is as many lines as CLI_PAGE_REMAINDER_BYTES of
// their bytes reach
EMBED_INLINE CliPagesPositioned pages_remainder_position(const PagesCtx *args)
{
    const unsigned long long top = EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->view->top,
                                              .other = (args->total != 0ULL) ? (args->total - 1ULL) : 0ULL);
    const unsigned long long rows_end =
        EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->total, .other = top + args->view->rows);
    const unsigned long long saved_from = (top > (CLI_PAGE_SAVED / 2ULL)) ? (top - (CLI_PAGE_SAVED / 2ULL)) : 0ULL;
    const unsigned long long saved_to =
        EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->total, .other = rows_end + (CLI_PAGE_SAVED / 2ULL));
    const unsigned long long adjacent_from = (top > CLI_PAGE_ADJACENT) ? (top - CLI_PAGE_ADJACENT) : 0ULL;
    const unsigned long long want_from =
        EMBED_CALL(pages_max, PagesCtx,
                   .one_u64 = EMBED_CALL(pages_min, PagesCtx, .one_u64 = adjacent_from, .other = args->view->map_from),
                   .other = saved_from);
    const unsigned long long want_to =
        EMBED_CALL(pages_min, PagesCtx,
                   .one_u64 = EMBED_CALL(pages_max, PagesCtx, .one_u64 = rows_end + CLI_PAGE_ADJACENT,
                                         .other = args->view->map_to),
                   .other = saved_to);
    unsigned long long first = (top > CLI_PAGE_EDGE) ? (top - CLI_PAGE_EDGE) : 0ULL;
    unsigned long long end = EMBED_CALL(pages_min, PagesCtx, .one_u64 = args->total, .other = rows_end + CLI_PAGE_EDGE);
    EMBED_CALL(pages_rows_trim, PagesCtx, .one = args->one, .width = args->view->width, .pivot = top,
               .from_pointer = &first, .to_pointer = &end);
    const unsigned long long step =
        EMBED_CALL(pages_step, PagesCtx, .one_read = args->one, .total = args->total, .cut = 0ULL);
    CliPagesPositioned positioned = {first, first, 0ULL, saved_from, saved_to};
    if ((args->view->cached_cut != 0ULL) || (args->view->cached_from > first) || (args->view->cached_to <= first))
    {
        positioned.to = end;
        EMBED_CALL(pages_step_trim, PagesCtx, .one = args->one, .below = 1, .moving = 0, .cut = 0ULL, .width = 0ULL,
                   .from_pointer = &positioned.from, .to_pointer = &positioned.to);
    }
    else if (args->view->cached_to < end)
    {
        positioned.from = args->view->cached_to;
        positioned.to = end;
        EMBED_CALL(pages_step_trim, PagesCtx, .one = args->one, .below = 1, .moving = 0, .cut = 0ULL, .width = 0ULL,
                   .from_pointer = &positioned.from, .to_pointer = &positioned.to);
    }
    else if (args->view->cached_to < want_to)
    {
        positioned.from = args->view->cached_to;
        positioned.to = EMBED_CALL(pages_min, PagesCtx, .one_u64 = want_to, .other = args->view->cached_to + step);
        EMBED_CALL(pages_step_trim, PagesCtx, .one = args->one, .below = 1, .moving = 0, .cut = 0ULL,
                   .width = args->view->width, .from_pointer = &positioned.from, .to_pointer = &positioned.to);
    }
    else if (args->view->cached_from > want_from)
    {
        positioned.from = ((args->view->cached_from - want_from) > step) ? (args->view->cached_from - step) : want_from;
        positioned.to = args->view->cached_from;
        EMBED_CALL(pages_step_trim, PagesCtx, .one = args->one, .below = 0, .moving = 0, .cut = 0ULL,
                   .width = args->view->width, .from_pointer = &positioned.from, .to_pointer = &positioned.to);
    }
    return positioned;
}

static int cli_pages_on_view_run(const CliPagesViewCfg *args)
{
    CliPagesPositioned *positioned = args->positioned;
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = &err_msg);
    if (one != NULL)
    {
        int done = 0;
        const unsigned long long total =
            EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &one->paged, .done = &done);
        const unsigned long long now = clock_milliseconds();
        const int follows = one->viewed && ((now - one->view_at) <= CLI_PAGE_STILL);
        const int rests = !follows || (args->view->top == one->view_top);
        *positioned =
            rests ? EMBED_CALL(pages_remainder_position, PagesCtx, .one = one, .view = args->view, .total = total)
                  : EMBED_CALL(pages_move_position, PagesCtx, .one = one, .view = args->view, .last = one->view_top,
                               .follows = follows, .total = total);
        one->viewed = 1;
        one->view_top = args->view->top;
        one->view_at = now;
    }
    return one != NULL;
}

// One call of cli_pages_on_view as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesViewCfg *args;
    int result;
} CliPagesJobPagesOnView;

// the job of cli_pages_on_view, run by the thread that holds the claim of the pages
static void cli_pages_on_view_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesOnView *const call = (CliPagesJobPagesOnView *)context;
    call->result = cli_pages_on_view_run(call->args);
}

int cli_pages_on_view(const CliPagesViewCfg *args)
{
    CliPagesJobPagesOnView call = {args, 0};
    cli_pages_run(cli_pages_on_view_job, &call);
    return call.result;
}

static void cli_pages_release_run(const CliPagesCfg *args)
{
    CliPaged *one = s_cli_paged;
    while ((one != NULL) && (!cellul.eq(&(CatenaFinitaCfg){.src = one->key, .other = args->key, .cap = POOL_BYTES})))
    {
        one = one->next;
    }
    if (one != NULL)
    {
        EMBED_CALL(pages_let_go, PagesCtx, .one = one);
    }
}

// One call of cli_pages_release as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesCfg *args;
} CliPagesJobPagesRelease;

// the job of cli_pages_release, run by the thread that holds the claim of the pages
static void cli_pages_release_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliPagesJobPagesRelease *const call = (const CliPagesJobPagesRelease *)context;
    cli_pages_release_run(call->args);
}

void cli_pages_release(const CliPagesCfg *args)
{
    CliPagesJobPagesRelease call = {args};
    cli_pages_run(cli_pages_release_job, &call);
}

// A paged text's edits written over its pieces, and its lines written since the code read the file. Also
// its matches, and the text saved to its file

// the max bytes of the matches that find writes
#define CLI_PAGE_FOUND (1u << 24u)

typedef struct
{
    const char *line;
    unsigned long long length;
    unsigned long long col;
    const Edit *edit;
    CliPaged *one;
    FilePageLines *lines_out;
    const FilePageLines *lines;
    unsigned char *storage;
    VerbaLinea *err_msg;
} PagesEditCtx;

// the byte a col counted in UTF-16 units falls at in `length` bytes of `line`, past its end for a col past it
EMBED_INLINE unsigned long long cli_byte_at(const PagesEditCtx *args)
{
    unsigned long long length = args->length;
    unsigned long long units = 0ULL;
    for (unsigned long long at = 0ULL; at < length;)
    {
        if (units >= args->col)
        {
            return at;
        }
        unsigned int character = 0u;
        at += EMBED_CALL(json_tree_length.lossy_character, JsonTreeLengthCfg,
                         .text_bytes = (const unsigned char *)args->line, .length = length, .at = at,
                         .character = &character);
        units += (character > 0xffffu) ? 2ULL : 1ULL;
    }
    return length;
}

// one edit written over the text: 1, or 0 with why given. The code reads the lines that it reaches into `lines`. It
// keeps the head of the first and the tail of the last about its text, in a cell of their size. Then it puts those
// lines in their place (file_paging_put)
EMBED_INLINE int cli_edit_write(const PagesEditCtx *args)
{
    CliPaged *one = args->one;
    FilePageLines *lines = args->lines_out;
    VerbaLinea *err_msg = args->err_msg;
    const unsigned long long reach = args->edit->to.line + 1ULL;
    if (!EMBED_CALL(cli_pages_lines_err_msg_internal.page_lines_get, CliPagesLinesErrMsgCtx, .one = one,
                    .from = args->edit->from.line, .to_value = reach, .lines = lines, .err_msg = err_msg))
    {
        return 0;
    }
    if (lines->full)
    {
        mmgr_line_put(err_msg, command_line_message("pages-edit.lines-edit-reaches-more"));
        return 0;
    }
    if ((lines->count == 0ULL) || (lines->count != (reach - args->edit->from.line)))
    {
        return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = FILE_PAGE_PAST_TEXT,
                          .one = one, .line = args->edit->to.line, .err_msg = err_msg);
    }
    const char *const first = lines->text + lines->start[0];
    const unsigned long long first_length = lines->length[0];
    const char *const last = lines->text + lines->start[lines->count - 1ULL];
    const unsigned long long last_length = lines->length[lines->count - 1ULL];
    const unsigned long long head =
        EMBED_CALL(cli_byte_at, PagesEditCtx, .line = first, .length = first_length, .col = args->edit->from.col);
    const unsigned long long tail =
        EMBED_CALL(cli_byte_at, PagesEditCtx, .line = last, .length = last_length, .col = args->edit->to.col);
    // the head, the edit's text, the tail, the newline that ends the last line, and the byte a line reserves back for
    // its terminator
    const unsigned long long size = head + args->edit->length + (last_length - tail) + 2ULL;
    if (size > FILE_PAGE_PUT)
    {
        return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = FILE_PAGE_PUT_LARGER,
                          .one = one, .err_msg = err_msg);
    }
    char *const text = g_platform_guard->temporary_buf_alloc(size, g_editor_owner);
    if (text == NULL)
    {
        mmgr_line_put(err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    VerbaLinea written = {text, size, 0ULL};
    mmgr_line_put_n(&written, first, head);
    mmgr_line_put_n(&written, args->edit->text, args->edit->length);
    mmgr_line_put_n(&written, last + tail, last_length - tail);
    mmgr_line_ch(&written, '\n');
    if (!mmgr_line_ok(&written))
    {
        g_platform_guard->buf_release(text, g_editor_owner);
        mmgr_line_put(err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    const FilePageAnswer put = EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &one->paged,
                                          .from = args->edit->from.line, .to = reach, .text = text, .size = written.at);
    one->edits += 1u;
    g_platform_guard->buf_release(text, g_editor_owner);
    return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = put, .one = one,
                      .err_msg = err_msg);
}

// The file of a text copied beside it as its first edit comes. The pieces of the text name lines of that copy, and thus
// a program that changes the file changes none of them. That is the text, its file, the copy and whether the copy is
// whole. Then whether the worker ended its work, and the ticket of its job
typedef struct
{
    CliPaged *one;
    char from[PATH_MAX_LEN];
    char to[PATH_MAX_LEN];
    unsigned long long mark;
    int kept;
    embed_atomic_u32 ran;
    embed_u32 ticket;
} PagesKeeping;

// The copies that go on, one for each text, and the saves that go on. A text waits for no work of another text, until
// each place of the table has one
#define CLI_PAGES_GOING_SHIFT 3u
#define CLI_PAGES_GOING (1u << CLI_PAGES_GOING_SHIFT)
static PagesKeeping s_keeping[CLI_PAGES_GOING];

// The copy made on the worker. A file that changed since the text read it, or in the course of the copy, gives none
static int pages_keeping_ran(void *job)
{
    // Explicit cast reads the job as the copy that the push gave
    PagesKeeping *const keeping = (PagesKeeping *)job;
    unsigned long long mark = 0ULL;
    keeping->kept = EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = keeping->from, .to = keeping->to) &&
                    view_file_mark(keeping->from, &mark) && (mark == keeping->mark);
    EMBED_ATOMIC_STORE(&keeping->ran, 1u);
    return 1;
}

static EmbedTicketRingSlot s_keeping_jobs[CLI_PAGES_GOING];
static JobWorkers s_keeping_worker = JOB_WORKERS_INIT(pages_keeping_ran, s_keeping_jobs, CLI_PAGES_GOING_SHIFT);

// the copy of the text `one`, or a free place for NULL. NULL where none is there
static PagesKeeping *pages_keeping_of(const CliPaged *one)
{
    PagesKeeping *found = NULL;
    for (unsigned int at = 0u; (found == NULL) && (at < CLI_PAGES_GOING); at += 1u)
    {
        found = (s_keeping[at].one == one) ? &s_keeping[at] : NULL;
    }
    return found;
}

static void pages_keeping_ended(const CliPaged *text)
{
    PagesKeeping *const keeping = (text != NULL) ? pages_keeping_of(text) : NULL;
    if (keeping == NULL)
    {
        return;
    }
    CliPaged *const one = keeping->one;
    job_workers_waited(&s_keeping_worker, keeping->ticket);
    keeping->one = NULL;
    if (!keeping->kept || one->before)
    {
        (void)platform_file_removed(keeping->to);
        return;
    }
    VerbaLinea path = mmgr_line_over(one->paged.path, sizeof(one->paged.path));
    mmgr_line_put(&path, keeping->to);
    (void)mmgr_line_finish(&path);
    one->before = 1;
}

// The copy of the file of `one` begun before an edit, or ended where its work is over. The reader of the index reads
// the path of the file, and thus no copy begins before its end. A save that goes on keeps the file itself.
//
// 1, or 0 with the reason written where the file is not the one that the text read. The text then reads the file again
// before it takes an edit
static int pages_keeping_step(CliPaged *one, VerbaLinea *err_msg)
{
    PagesKeeping *keeping = pages_keeping_of(one);
    if ((keeping != NULL) && (EMBED_ATOMIC_LOAD(&keeping->ran) != 0u))
    {
        pages_keeping_ended(one);
    }
    if (!one->shared || one->before || one->kept || pages_saves(one))
    {
        return 1;
    }
    unsigned long long mark = 0ULL;
    if (view_file_mark(one->file, &mark) && (mark != one->mark))
    {
        command_line_message_put(&(MessageCfg){.id = "pages-edit.file-changed",
                                               .out = err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){one->file},
                                               .count = 1u});
        return 0;
    }
    if (!EMBED_ATOMIC_LOAD(&one->paged.index.done) || EMBED_ATOMIC_LOAD(&one->paged.index.read_state) ||
        (job_workers_started(&s_keeping_worker, 1u) == 0u))
    {
        return 1;
    }
    if (pages_keeping_of(NULL) == NULL)
    {
        pages_keeping_ended(s_keeping[0].one);
    }
    keeping = pages_keeping_of(NULL);
    memor.cpy(&(MemoriaCfg){.dst = keeping->from, .src = one->file, .bytes = sizeof(keeping->from)});
    EMBED_CALL(cli_pages_path_internal.page_adjacent, CliPagesPathCtx, .path = one->file, .ending = CLI_PAGE_BEFORE,
               .adjacent = keeping->to);
    keeping->mark = one->mark;
    keeping->kept = 0;
    EMBED_ATOMIC_STORE(&keeping->ran, 0u);
    keeping->one = one;
    one->kept = 1;
    keeping->ticket = job_workers_push(&s_keeping_worker, keeping);
    return 1;
}

static int cli_pages_edit_run(const CliPagesOutErrMsgCfg *args)
{
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = args->err_msg);
    if ((one != NULL) && !pages_keeping_step(one, args->err_msg))
    {
        return 0;
    }
    FilePageLines lines = {.owner = g_editor_owner};
    int written = one != NULL;
    const int done = written;
    for (unsigned int change = 0u; written && (change < args->count_u32); change += 1u)
    {
        unsigned int at = args->edits[change];
        while (written && (at > 0u))
        {
            written = EMBED_CALL(cli_edit_write, PagesEditCtx, .one = one, .edit = &args->changes[change][at - 1u],
                                 .lines_out = &lines, .err_msg = args->err_msg);
            at -= 1u;
        }
    }
    if (written)
    {
        EMBED_CALL(cli_pages_one_internal.page_shape_write, CliPagesOneCtx, .one = one, .out = args->out);
    }
    if (done)
    {
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    }
    return written;
}

// One call of cli_pages_edit as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesOutErrMsgCfg *args;
    int result;
} CliPagesJobPagesEdit;

// the job of cli_pages_edit, run by the thread that holds the claim of the pages
static void cli_pages_edit_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesEdit *const call = (CliPagesJobPagesEdit *)context;
    call->result = cli_pages_edit_run(call->args);
}

int cli_pages_edit(const CliPagesOutErrMsgCfg *args)
{
    CliPagesJobPagesEdit call = {args, 0};
    cli_pages_run(cli_pages_edit_job, &call);
    return call.result;
}

static int cli_pages_change_run(const CliPagesPathCfg *args)
{
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = args->err_msg);
    if (one != NULL)
    {
        const unsigned long long indexed = EMBED_CALL(file_paging_indexed, FilePagingCfg, .paged = &one->paged);
        unsigned long long at = 0ULL;
        unsigned int runs = 0u;
        mmgr_line_ch(args->out, '[');
        for (unsigned int index = 0u; index < one->paged.pieces; index += 1u)
        {
            FilePagePiece piece = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one->paged.piece,
                                                                         .offset = (embed_word)index * sizeof(piece),
                                                                         .dst = &piece,
                                                                         .bytes = sizeof(piece)});
            const unsigned long long count =
                EMBED_CALL(file_paging_piece_lines, FilePagingPieceCfg, .piece = &piece, .indexed = indexed);
            if (piece.written)
            {
                mmgr_line_put(args->out, (runs != 0u) ? ",[" : "[");
                mmgr_line_decimal(args->out, at, 0u);
                mmgr_line_ch(args->out, ',');
                mmgr_line_decimal(args->out, at + count, 0u);
                mmgr_line_ch(args->out, ']');
                runs += 1u;
            }
            at += count;
        }
        mmgr_line_ch(args->out, ']');
    }
    return one != NULL;
}

// One call of cli_pages_change as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesPathCfg *args;
    int result;
} CliPagesJobPagesChange;

// the job of cli_pages_change, run by the thread that holds the claim of the pages
static void cli_pages_change_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesChange *const call = (CliPagesJobPagesChange *)context;
    call->result = cli_pages_change_run(call->args);
}

int cli_pages_change(const CliPagesPathCfg *args)
{
    CliPagesJobPagesChange call = {args, 0};
    cli_pages_run(cli_pages_change_job, &call);
    return call.result;
}

// the bytes of a block's units, a unit for each byte of the lines read at max, rounded up to a whole word. The starts
// and lengths after the units begin on that word
EMBED_INLINE unsigned long long cli_block_unit_bytes(const PagesEditCtx *args)
{
    return ((args->lines->used * sizeof(unsigned short)) + 7ULL) & ~7ULL;
}

// the bytes that a block of UTF-16 lines for find takes over the lines read. That is a unit for each byte at max. A
// character of one to three bytes is one unit, and one of four bytes is two. Also each line's start and length
EMBED_INLINE unsigned long long cli_block_bytes(const PagesEditCtx *args)
{
    const unsigned long long count = (args->lines->count < FILE_PAGE_BLOCK) ? args->lines->count : FILE_PAGE_BLOCK;
    return EMBED_CALL(cli_block_unit_bytes, PagesEditCtx, .lines = args->lines) +
           (2ULL * count * sizeof(unsigned long long));
}

// the lines read made a block of UTF-16 lines for find, in `storage` of cli_block_bytes
EMBED_INLINE Lines cli_block_get(const PagesEditCtx *args)
{
    const FilePageLines *lines = args->lines;
    const unsigned long long count = (lines->count < FILE_PAGE_BLOCK) ? lines->count : FILE_PAGE_BLOCK;
    unsigned long long *const start =
        (unsigned long long *)(void *)(args->storage + EMBED_CALL(cli_block_unit_bytes, PagesEditCtx, .lines = lines));
    Lines block = {
        (unsigned short *)args->storage, lines->used, 0ULL, start, start + count, (unsigned int)count, 0u, 0};
    for (unsigned long long line = 0ULL; line < count; line += 1ULL)
    {
        const char *const text = lines->text + lines->start[line];
        const unsigned long long size = lines->length[line];
        block.start[block.lines] = block.used;
        for (unsigned long long at = 0ULL; at < size;)
        {
            unsigned int character = 0u;
            at += EMBED_CALL(json_tree_length.lossy_character, JsonTreeLengthCfg,
                             .text_bytes = (const unsigned char *)text, .length = size, .at = at,
                             .character = &character);
            const unsigned long long need = (character > 0xffffu) ? 2ULL : 1ULL;
            if ((block.used + need) > block.units_max)
            {
                block.full = 1;
                break;
            }
            // each unit of a character is below 2^16
            block.unit[block.used] =
                (unsigned short)((character > 0xffffu) ? (0xd800u + ((character - 0x10000u) >> 10u)) : character);
            if (need == 2ULL)
            {
                block.unit[block.used + 1ULL] = (unsigned short)(0xdc00u + ((character - 0x10000u) & 0x3ffu));
            }
            block.used += need;
        }
        block.length[block.lines] = block.used - block.start[block.lines];
        block.lines += 1u;
    }
    return block;
}

// The matches found so far: where the code writes them, the first line of the block, and how many
typedef struct
{
    VerbaLinea *out;
    unsigned long long from;
    unsigned long long found;
} CliPageFound;

static void cli_page_match(const Found3Cfg *args)
{
    CliPageFound *const found = (CliPageFound *)args->context;
    mmgr_line_put(found->out, (found->found != 0ULL) ? ",[" : "[");
    mmgr_line_decimal(found->out, found->from + args->line, 0u);
    mmgr_line_ch(found->out, ',');
    mmgr_line_decimal(found->out, args->from, 0u);
    mmgr_line_ch(found->out, ',');
    mmgr_line_decimal(found->out, args->to, 0u);
    mmgr_line_ch(found->out, ']');
    found->found += 1ULL;
}

static int cli_pages_find_run(const CliPagesOutErrMsgNeedleCfg *args)
{
    const DocNeedle *needle = args->needle;
    unsigned long long max = args->max;
    VerbaLinea *err_msg = args->err_msg;
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = err_msg);
    char *const found_text =
        (one != NULL) ? g_platform_guard->temporary_buf_alloc(CLI_PAGE_FOUND, g_editor_owner) : NULL;
    if ((one != NULL) && (found_text == NULL))
    {
        mmgr_line_put(err_msg, command_line_message("pages-edit.not-enough-memory-find"));
    }
    FilePageLines lines = {.owner = g_editor_owner};
    int read = found_text != NULL;
    const int done = read;
    int whole = 0;
    const unsigned long long total =
        read ? EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &one->paged, .done = &whole) : 0ULL;
    VerbaLinea written = {found_text, CLI_PAGE_FOUND, 0ULL};
    CliPageFound found = {&written, 0ULL, 0ULL};
    unsigned long long block_max = FILE_PAGE_BLOCK;
    for (unsigned long long from = 0ULL; read && (from < total) && (found.found < max);)
    {
        unsigned long long to = from;
        read = EMBED_CALL(cli_pages_lines_internal.page_block_read, CliPagesLinesCtx, .one = one, .from = from,
                          .total = total, .block_max = &block_max, .to = &to, .lines = &lines, .err_msg = err_msg);
        // the code reads a block of more than CLI_PAGE_FIND_TEXT bytes again as half as many lines
        if (read && (lines.used > CLI_PAGE_FIND_TEXT) && (block_max > 1ULL))
        {
            block_max /= 2ULL;
            continue;
        }
        // the block's units and lines, a cell sized to the lines read, given back as the code searches the block. The
        // code reads a block whose units the cells cannot meet again as half as many lines
        unsigned char *const storage =
            read ? g_platform_guard->temporary_buf_alloc(EMBED_CALL(cli_block_bytes, PagesEditCtx, .lines = &lines),
                                                         g_editor_owner)
                 : NULL;
        if (read && (storage == NULL))
        {
            if (block_max > 1ULL)
            {
                block_max /= 2ULL;
                continue;
            }
            mmgr_line_put(err_msg, command_line_message("pages-edit.not-enough-memory-find-2"));
            read = 0;
        }
        if (read)
        {
            const Lines block = EMBED_CALL(cli_block_get, PagesEditCtx, .lines = &lines, .storage = storage);
            found.from = from;
            read = EMBED_CALL(document_lines.find_each, DocumentLinesCfg, .lines = &block, .needle = needle,
                              .max = max - found.found, .each = cli_page_match, .context = &found, .err_msg = err_msg);
        }
        g_platform_guard->buf_release(storage, g_editor_owner);
        from = to;
    }
    if (read)
    {
        mmgr_line_ch(args->out, '[');
        mmgr_line_put_n(args->out, found_text, written.at);
        mmgr_line_ch(args->out, ']');
    }
    if (done)
    {
        EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    }
    g_platform_guard->buf_release(found_text, g_editor_owner);
    return read;
}

// One call of cli_pages_find as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesOutErrMsgNeedleCfg *args;
    int result;
} CliPagesJobPagesFind;

// the job of cli_pages_find, run by the thread that holds the claim of the pages
static void cli_pages_find_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesFind *const call = (CliPagesJobPagesFind *)context;
    call->result = cli_pages_find_run(call->args);
}

int cli_pages_find(const CliPagesOutErrMsgNeedleCfg *args)
{
    CliPagesJobPagesFind call = {args, 0};
    cli_pages_run(cli_pages_find_job, &call);
    return call.result;
}

// A save that goes on: its text, and the serial of the text's edits as the save began. Then the copy that the worker
// writes and the file that it writes beside the text's. Then that file open with its index, and the answers of the
// write and the open. Last, whether the worker ended its work, and the ticket of its job
typedef struct
{
    CliPaged *one;
    unsigned int edits;
    FilePaged copy;
    char adjacent[PATH_MAX_LEN];
    FilePaged next;
    FilePageAnswer written;
    FilePageAnswer opened;
    embed_atomic_u32 ran;
    embed_u32 ticket;
    // the call that the worker makes after the write, with its context and the file that the save is to replace
    void (*told)(const ViewWrittenCfg *args);
    void *context;
    char file[PATH_MAX_LEN];
} PagesSaving;

// the saves that go on, one for each text
static PagesSaving s_saving[CLI_PAGES_GOING];

// the save of the text `one`, or a free place for NULL. NULL where none is there
static PagesSaving *pages_saving_of(const CliPaged *one)
{
    PagesSaving *found = NULL;
    for (unsigned int at = 0u; (found == NULL) && (at < CLI_PAGES_GOING); at += 1u)
    {
        found = (s_saving[at].one == one) ? &s_saving[at] : NULL;
    }
    return found;
}

static int pages_saves(const CliPaged *one)
{
    return pages_saving_of(one) != NULL;
}

// The work of a save: the copy written beside the file, and that file opened and indexed. It takes no claim. Where the
// pool closed first, the process ends. The answer is then 0, and the worker ends
static int pages_saving_ran(void *job)
{
    // Explicit cast reads the job as the save that the push gave
    PagesSaving *const saving = (PagesSaving *)job;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    saving->written =
        EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &saving->copy, .path = saving->adjacent);
    if ((saving->written == FILE_PAGE_DONE) && (saving->told != NULL))
    {
        saving->told(&(ViewWrittenCfg){.file = saving->file, .adjacent = saving->adjacent, .context = saving->context});
    }
    if (saving->written == FILE_PAGE_DONE)
    {
        saving->opened = EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &saving->next,
                                    .path = saving->adjacent, .shadow = saving->copy.shadow, .owner = g_editor_owner);
    }
    platform_pool_pass_left(&pass);
    if ((saving->written == FILE_PAGE_DONE) && (saving->opened == FILE_PAGE_DONE))
    {
        EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &saving->next);
    }
    EMBED_ATOMIC_STORE(&saving->ran, 1u);
    return 1;
}

// the worker of the saves, which writes one file at a time, and the places of its ring
static EmbedTicketRingSlot s_saving_jobs[CLI_PAGES_GOING];
static JobWorkers s_saving_worker = JOB_WORKERS_INIT(pages_saving_ran, s_saving_jobs, CLI_PAGES_GOING_SHIFT);

// The new file put in the place of the text's file, `why` told where the system refuses. With no edit since the save
// began, the text takes the new file and its index, and the file before it goes. With an edit, the text goes on in the
// file before, which first takes a name beside. No edit moves from one to the other
static int pages_saving_placed(PagesSaving *saving, VerbaLinea *why)
{
    CliPaged *const one = saving->one;
    const int edited = one->edits != saving->edits;
    char before[PATH_MAX_LEN];
    EMBED_CALL(cli_pages_path_internal.page_adjacent, CliPagesPathCtx, .path = one->file, .ending = CLI_PAGE_BEFORE,
               .adjacent = before);
    // a text that an earlier save left in the file before stays there
    const int moves = edited && !one->before;
    if (moves && !EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = one->file, .to = before))
    {
        (void)platform_file_removed(saving->adjacent);
        return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = FILE_PAGE_UNWRITTEN,
                          .one = one, .path = one->file, .err_msg = why);
    }
    if (!EMBED_CALL(cli_files_path.save, FilesPathCfg, .adjacent_read = saving->adjacent, .path = one->file,
                    .file = one->file, .err_msg = why))
    {
        if (moves)
        {
            (void)EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = before, .to = one->file);
        }
        return 0;
    }
    if (edited)
    {
        VerbaLinea path = mmgr_line_over(one->paged.path, sizeof(one->paged.path));
        mmgr_line_put(&path, before);
        (void)mmgr_line_finish(&path);
        one->before = 1;
        return 1;
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &one->paged);
    one->kept = 0;
    (void)view_file_mark(one->file, &one->mark);
    if (one->before)
    {
        (void)platform_file_removed(before);
        one->before = 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = &one->paged, .src = &saving->next, .bytes = sizeof(one->paged)});
    VerbaLinea path = mmgr_line_over(one->paged.path, sizeof(one->paged.path));
    mmgr_line_put(&path, one->file);
    (void)mmgr_line_finish(&path);
    memor.set(&(MemoriaCfg){.dst = &saving->next, .val = 0, .bytes = sizeof(saving->next)});
    return 1;
}

static void pages_saving_ended(const CliPaged *text)
{
    PagesSaving *const saving = (text != NULL) ? pages_saving_of(text) : NULL;
    if (saving == NULL)
    {
        return;
    }
    CliPaged *const one = saving->one;
    job_workers_waited(&s_saving_worker, saving->ticket);
    VerbaLinea why = {one->save_why, sizeof(one->save_why), 0ULL};
    const FilePageAnswer answer = (saving->written != FILE_PAGE_DONE) ? saving->written : saving->opened;
    const int whole = (answer == FILE_PAGE_DONE) && EMBED_ATOMIC_LOAD(&saving->next.index.done);
    int saved = 0;
    if (whole)
    {
        saved = pages_saving_placed(saving, &why);
    }
    else
    {
        (void)EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx,
                         .answer = (answer != FILE_PAGE_DONE) ? answer : FILE_PAGE_UNREAD, .one = one,
                         .path = saving->adjacent, .err_msg = &why);
        (void)platform_file_removed(saving->adjacent);
    }
    (void)mmgr_line_finish(&why);
    if (saving->next.piece != NULL)
    {
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &saving->next);
    }
    EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &saving->copy);
    one->save = saved ? CLI_PAGES_SAVE_DONE : CLI_PAGES_SAVE_REFUSED;
    saving->one = NULL;
}

// A save of the text `key` begun, after the end of its save that goes on. 1, or 0 with the reason written
static int cli_pages_save_begin_run(const CliPagesPathCfg *args)
{
    VerbaLinea *const err_msg = args->err_msg;
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = err_msg);
    if (one == NULL)
    {
        return 0;
    }
    pages_saving_ended(one);
    pages_keeping_ended(one);
    if (pages_saving_of(NULL) == NULL)
    {
        pages_saving_ended(s_saving[0].one);
    }
    PagesSaving *const saving = pages_saving_of(NULL);
    if (!EMBED_CALL(cli_files_path_err_msg.saving_adjacent, FilesPathErrMsgCfg, .path = one->file, .file = one->file,
                    .adjacent = saving->adjacent, .err_msg = err_msg) ||
        !EMBED_CALL(
            cli_pages_answer_internal.page_answered, CliPagesAnswerCtx,
            .answer = EMBED_CALL(file_paging_copy, FilePagingCopyCfg, .paged_read = &one->paged, .copy = &saving->copy),
            .one = one, .err_msg = err_msg))
    {
        return 0;
    }
    if (job_workers_started(&s_saving_worker, 1u) == 0u)
    {
        EMBED_CALL(file_paging_copy_free, FilePagingCopyCfg, .copy = &saving->copy);
        mmgr_line_put(err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = &saving->next, .val = 0, .bytes = sizeof(saving->next)});
    saving->opened = FILE_PAGE_DONE;
    EMBED_ATOMIC_STORE(&saving->ran, 0u);
    saving->edits = one->edits;
    saving->told = args->written;
    saving->context = args->context;
    memor.cpy(&(MemoriaCfg){.dst = saving->file, .src = one->file, .bytes = sizeof(one->file)});
    saving->one = one;
    one->save = CLI_PAGES_SAVE_GOES_ON;
    saving->ticket = job_workers_push(&s_saving_worker, saving);
    return 1;
}

// the lines that a difference reads at a time
#define CLI_PAGES_DIFFERENCE_LINES 1024ULL

// Two texts compared, the open text at 0 and the file on the disk at 1: each with its lines read last, and its total
typedef struct
{
    FilePaged *paged[2];
    FilePageLines lines[2];
    unsigned long long total[2];
} PagesCompared;

// `count` lines of each text read, the one from `at[0]` and the other from `at[1]`. The count that the two reads have,
// 0 where one fails
static unsigned long long compared_read(PagesCompared *compared, const unsigned long long at[2],
                                        unsigned long long count)
{
    unsigned long long read = count;
    for (unsigned int side = 0u; (read != 0ULL) && (side < 2u); side += 1u)
    {
        unsigned long long block = read;
        unsigned long long to = 0ULL;
        unsigned long long longer = 0ULL;
        const FilePageAnswer answer = EMBED_CALL(
            file_paging_block_read, FilePagingBlockCfg, .paged = compared->paged[side], .from = at[side],
            .total = at[side] + read, .block_max = &block, .to = &to, .line = &longer, .lines = &compared->lines[side]);
        read = (answer != FILE_PAGE_DONE)             ? 0ULL
               : (compared->lines[side].count < read) ? compared->lines[side].count
                                                      : read;
    }
    return read;
}

// whether the line `at` of the two reads has the same bytes
static int compared_same(const PagesCompared *compared, unsigned long long at)
{
    const FilePageLines *const one = &compared->lines[0];
    const FilePageLines *const other = &compared->lines[1];
    return (one->length[at] == other->length[at]) && (memor.cmp(&(MemoriaCfg){.src = one->text + one->start[at],
                                                                              .other = other->text + other->start[at],
                                                                              .bytes = one->length[at]}) == 0);
}

// The lines that the two texts share at their starts, and at their ends after those, into `first` and `suffix`. The
// last line of a text is at no start, as no newline ends it. 1, or 0 where a read fails
static int compared_ends(PagesCompared *compared, unsigned long long *first, unsigned long long *suffix)
{
    const unsigned long long least =
        (compared->total[0] < compared->total[1]) ? compared->total[0] : compared->total[1];
    int same = 1;
    while (same && ((*first + 1ULL) < least))
    {
        const unsigned long long rest = least - 1ULL - *first;
        const unsigned long long count =
            compared_read(compared, (const unsigned long long[2]){*first, *first},
                          (rest < CLI_PAGES_DIFFERENCE_LINES) ? rest : CLI_PAGES_DIFFERENCE_LINES);
        if (count == 0ULL)
        {
            return 0;
        }
        for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
        {
            same = compared_same(compared, at);
            *first += same ? 1ULL : 0ULL;
        }
    }
    unsigned long long span = CLI_PAGES_DIFFERENCE_LINES;
    same = 1;
    while (same && ((*first + *suffix) < least))
    {
        const unsigned long long rest = least - *first - *suffix;
        span = (rest < span) ? rest : span;
        const unsigned long long count = compared_read(
            compared,
            (const unsigned long long[2]){compared->total[0] - *suffix - span, compared->total[1] - *suffix - span},
            span);
        if (count == 0ULL)
        {
            return 0;
        }
        if (count < span)
        {
            // a read cut short has not the lines at the end, and a smaller span has them
            span = count;
            continue;
        }
        for (unsigned long long at = span; same && (at > 0ULL); at -= 1ULL)
        {
            same = compared_same(compared, at - 1ULL);
            *suffix += same ? 1ULL : 0ULL;
        }
    }
    return 1;
}

// The lines of the file from `first` to before `last` into a cell of the difference. 1, or 0 where they do not fit
static int compared_text(PagesCompared *compared, const CliPagesDifferenceCfg *args, unsigned long long last)
{
    CliPagesDifference *const difference = args->difference;
    FilePaged *const file = compared->paged[1];
    const unsigned long long bytes =
        EMBED_CALL(file_paging_reach, FilePagingReadCfg, .paged = file, .from = difference->first, .to = last) +
        (last - difference->first) + 2ULL;
    char *const text = (bytes <= FILE_PAGE_PUT) ? g_platform_guard->temporary_buf_alloc(bytes, args->owner) : NULL;
    if (text == NULL)
    {
        return 0;
    }
    VerbaLinea line = {text, bytes, 0ULL};
    FilePageLines *const lines = &compared->lines[1];
    unsigned long long block = CLI_PAGES_DIFFERENCE_LINES;
    int read = 1;
    for (unsigned long long from = difference->first; read && (from < last);)
    {
        unsigned long long to = from;
        unsigned long long longer = 0ULL;
        read = EMBED_CALL(file_paging_block_read, FilePagingBlockCfg, .paged = file, .from = from, .total = last,
                          .block_max = &block, .to = &to, .line = &longer, .lines = lines) == FILE_PAGE_DONE;
        for (unsigned long long at = 0ULL; read && (at < lines->count); at += 1ULL)
        {
            mmgr_line_put_n(&line, lines->text + lines->start[at], lines->length[at]);
            if (difference->tail || ((from + at + 1ULL) < last))
            {
                mmgr_line_ch(&line, '\n');
            }
        }
        from = to;
    }
    if (!read || !mmgr_line_ok(&line))
    {
        g_platform_guard->buf_release(text, args->owner);
        return 0;
    }
    text[line.at] = '\0';
    difference->text = text;
    difference->length = line.at;
    return 1;
}

static int cli_pages_difference_run(const CliPagesDifferenceCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = &err_msg);
    *args->difference = (CliPagesDifference){0};
    if (one == NULL)
    {
        return 0;
    }
    pages_saving_ended(one);
    pages_keeping_ended(one);
    FilePaged file;
    if (!one->before || (EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &file, .path = args->path,
                                    .shadow = "", .owner = g_editor_owner) != FILE_PAGE_DONE))
    {
        return 0;
    }
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &file);
    PagesCompared compared = {.paged = {&one->paged, &file},
                              .lines = {{.owner = g_editor_owner}, {.owner = g_editor_owner}}};
    int done[2] = {0, 0};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        compared.total[side] =
            EMBED_CALL(file_paging_total, FilePagingCfg, .paged = compared.paged[side], .done = &done[side]);
    }
    unsigned long long suffix = 0ULL;
    int read = done[0] && done[1] && compared_ends(&compared, &args->difference->first, &suffix);
    args->difference->last = compared.total[0] - suffix;
    args->difference->tail = suffix != 0ULL;
    const unsigned long long shared = args->difference->first + suffix;
    if (read && ((shared != compared.total[0]) || (shared != compared.total[1])))
    {
        read = compared_text(&compared, args, compared.total[1] - suffix);
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &compared.lines[0]);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &compared.lines[1]);
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &file);
    return read;
}

// One call of cli_pages_difference as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesDifferenceCfg *args;
    int result;
} CliPagesJobPagesDifference;

// the job of cli_pages_difference, run by the thread that holds the claim of the pages
static void cli_pages_difference_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesDifference *const call = (CliPagesJobPagesDifference *)context;
    call->result = cli_pages_difference_run(call->args);
}

int cli_pages_difference(const CliPagesDifferenceCfg *args)
{
    CliPagesJobPagesDifference call = {args, 0};
    cli_pages_run(cli_pages_difference_job, &call);
    return call.result;
}

// how the save of the text `key` stands, with its end run where its work ended. A read of an end clears it
static CliPagesSave cli_pages_save_state_run(const CliPagesPathCfg *args)
{
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = args->err_msg);
    if (one == NULL)
    {
        return CLI_PAGES_SAVE_NONE;
    }
    const PagesSaving *const saving = pages_saving_of(one);
    if ((saving != NULL) && (EMBED_ATOMIC_LOAD(&saving->ran) != 0u))
    {
        pages_saving_ended(one);
    }
    const CliPagesSave state = one->save;
    if (state == CLI_PAGES_SAVE_REFUSED)
    {
        mmgr_line_put(args->err_msg, one->save_why);
    }
    one->save = (state == CLI_PAGES_SAVE_GOES_ON) ? state : CLI_PAGES_SAVE_NONE;
    return state;
}

static int cli_pages_save_run(const CliPagesPathCfg *args)
{
    if (!cli_pages_save_begin_run(args))
    {
        return 0;
    }
    pages_saving_ended(EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key,
                                  .err_msg = args->err_msg));
    if (cli_pages_save_state_run(args) != CLI_PAGES_SAVE_DONE)
    {
        return 0;
    }
    EMBED_CALL(cli_pages_one_internal.page_shape_write, CliPagesOneCtx, .out = args->out,
               .one = EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key,
                                 .err_msg = args->err_msg));
    return 1;
}

// One call of cli_pages_save as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesPathCfg *args;
    int result;
} CliPagesJobPagesSave;

// the job of cli_pages_save, run by the thread that holds the claim of the pages
static void cli_pages_save_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesSave *const call = (CliPagesJobPagesSave *)context;
    call->result = cli_pages_save_run(call->args);
}

int cli_pages_save(const CliPagesPathCfg *args)
{
    CliPagesJobPagesSave call = {args, 0};
    cli_pages_run(cli_pages_save_job, &call);
    return call.result;
}

// the job of cli_pages_save_begin, run by the thread that holds the claim of the pages
static void cli_pages_save_begin_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesSave *const call = (CliPagesJobPagesSave *)context;
    call->result = cli_pages_save_begin_run(call->args);
}

int cli_pages_save_begin(const CliPagesPathCfg *args)
{
    CliPagesJobPagesSave call = {args, 0};
    cli_pages_run(cli_pages_save_begin_job, &call);
    return call.result;
}

// One call of cli_pages_save_state as a job of the pages: its arguments, and its result as the job ends
typedef struct
{
    const CliPagesPathCfg *args;
    CliPagesSave result;
} CliPagesJobPagesSaveState;

// the job of cli_pages_save_state, run by the thread that holds the claim of the pages
static void cli_pages_save_state_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPagesJobPagesSaveState *const call = (CliPagesJobPagesSaveState *)context;
    call->result = cli_pages_save_state_run(call->args);
}

CliPagesSave cli_pages_save_state(const CliPagesPathCfg *args)
{
    CliPagesJobPagesSaveState call = {args, CLI_PAGES_SAVE_NONE};
    cli_pages_run(cli_pages_save_state_job, &call);
    return call.result;
}

// The paths beside a paged text's file

static void cli_page_adjacent(const CliPagesPathCtx *args)
{
    char parent[PATH_MAX_LEN];
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    VerbaLinea line = {args->adjacent, PATH_MAX_LEN, 0ULL};
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = parent))
    {
        mmgr_line_put(&line, parent);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_ch(&line, '.');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, args->ending);
    mmgr_line_finish(&line);
}
