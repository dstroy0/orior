// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_pages.c: a file opened paged. The code reads its index behind the page, and its lines from the disk and from the
// lines written over it. That is for the page and for the walk of its colors
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "pages_internal.h"

CliPaged *g_cli_paged = NULL;
CliWake g_cli_index_wake = CLI_WAKE_INIT;

// The jobs of the pages, on a claim and job ring of their own
static CliJobRing s_pages_jobs = CLI_JOB_RING_INIT(s_pages_jobs);

void cli_pages_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_pages_jobs, run, context);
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
    CliPaged **link = &g_cli_paged;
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
    unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &g_cli_index_wake);
    while (EMBED_ATOMIC_LOAD(&index->read_state))
    {
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &g_cli_index_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &g_cli_index_wake);
    }
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &args->one->paged);
    args->one->reserved = 0;
}

CliPaged *cli_paged_get(const CliPagesErrMsgCtx *args)
{
    for (CliPaged *one = g_cli_paged; one != NULL; one = one->next)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = one->key, .other = args->key, .cap = CLI_POOL_BYTES}))
        {
            return one;
        }
    }
    cli_message_put(&(CliMessageCfg){.id = "pages.no-paged-text-stored",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"key"},
                                     .values = (const char *const[]){args->key},
                                     .count = 1u});
    return NULL;
}

int cli_page_answered(const CliPagesAnswerCtx *args)
{
    const CliPaged *const one = args->one;
    switch (args->answer)
    {
    case FILE_PAGE_DONE:
        return 1;
    case FILE_PAGE_UNINDEXED:
        mmgr_line_put(args->err_msg, cli_message("pages.index-did-not-read"));
        break;
    case FILE_PAGE_NO_ROOM:
        mmgr_line_put(args->err_msg, cli_message("pages-lines.not-enough-memory-lines"));
        break;
    case FILE_PAGE_SHADOW_UNREAD:
    case FILE_PAGE_SHADOW_UNWRITTEN:
        cli_message_put(&(CliMessageCfg){.id = (args->answer == FILE_PAGE_SHADOW_UNREAD) ? "pages.cannot-read-3"
                                                                                         : "pages-edit.cannot-write",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"shadow"},
                                         .values = (const char *const[]){one->paged.shadow},
                                         .count = 1u});
        break;
    case FILE_PAGE_LINE_LONGER:
    case FILE_PAGE_PAST_TEXT:
        cli_message_put(&(CliMessageCfg){
            .id = (args->answer == FILE_PAGE_LINE_LONGER) ? "pages-lines.line-longer-than-reading"
                                                          : "pages-edit.edit-reaches-past-text",
            .out = args->err_msg,
            .number_names = (const char *const[]){(args->answer == FILE_PAGE_LINE_LONGER) ? "ull" : "line"},
            .numbers = &args->line,
            .number_count = 1u});
        break;
    case FILE_PAGE_PUT_LARGER:
        cli_message_put(&(CliMessageCfg){.id = "pages-edit.lines-written-over-more",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"key"},
                                         .values = (const char *const[]){one->key},
                                         .count = 1u});
        break;
    case FILE_PAGE_INDEX_OPEN:
        mmgr_line_put(args->err_msg, cli_message("pages-edit.file-still-being-read"));
        break;
    case FILE_PAGE_UNWRITTEN:
        cli_message_put(&(CliMessageCfg){.id = "archive-write.cannot-write",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"adjacent"},
                                         .values = (const char *const[]){args->path},
                                         .count = 1u});
        break;
    case FILE_PAGE_UNREAD:
    default:
        mmgr_line_put(args->err_msg, cli_message("pages.cannot-read-2"));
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
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &g_cli_index_wake);
}

void cli_page_shape_write(const CliPagesOneCtx *args)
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

int cli_page_open_read_state(const CliPagesErrMsgCtx *args)
{
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = args->path, .size_pointer = &size))
    {
        cli_message_put(&(CliMessageCfg){.id = "pages.cannot-read",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){args->path},
                                         .count = 1u});
        return 0;
    }
    // the code lets go a text stored under the key already first, and stops its index and removes its shadow
    CliPaged *one = g_cli_paged;
    while ((one != NULL) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = one->key, .other = args->key, .cap = CLI_POOL_BYTES})))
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
        mmgr_line_put(args->err_msg, cli_message("pages.not-enough-memory-paged"));
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = one, .val = 0, .bytes = sizeof(*one)});
    char shadow[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_pages_path_internal.page_adjacent, CliPagesPathCtx, .path = args->path, .ending = CLI_PAGE_SHADOW,
               .adjacent = shadow);
    const FilePageAnswer opened = EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &one->paged,
                                             .path = args->path, .shadow = shadow, .owner = g_cli_editor_owner);
    if (opened == FILE_PAGE_NO_ROOM)
    {
        mmgr_line_put(args->err_msg, cli_message("pages.not-enough-memory-paged"));
        return 0;
    }
    if (opened != FILE_PAGE_DONE)
    {
        cli_message_put(&(CliMessageCfg){.id = "pages.cannot-read",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){args->path},
                                         .count = 1u});
        return 0;
    }
    one->reserved = 1;
    // a view's key holds its file's path, and the record keeps it in a name's room, as the view keeps its own
    VerbaLinea keyed = {one->key, sizeof(one->key), 0ULL};
    mmgr_line_put(&keyed, args->key);
    (void)mmgr_line_finish(&keyed);
    one->next = g_cli_paged;
    g_cli_paged = one;
    one->reader = (CliThread){cli_index_read, &one->paged};
    if (!args->behind || !EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &one->reader))
    {
        cli_index_read(&one->paged);
    }
    EMBED_CALL(cli_pages_one_internal.page_shape_write, CliPagesOneCtx, .one = one, .out = args->out);
    return 1;
}

static int cli_pages_open_run(const CliPagesPathCfg *args)
{
    const int opened = EMBED_CALL(cli_pages_err_msg_internal.page_open_read_state, CliPagesErrMsgCtx, .key = args->key,
                                  .path = args->path, .behind = 1, .out = args->out, .err_msg = args->err_msg);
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

int cli_page_lines_get(const CliPagesLinesErrMsgCtx *args)
{
    const FilePageAnswer answer = EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &args->one->paged,
                                             .from = args->from, .to = args->to_value, .lines = args->lines);
    return EMBED_CALL(cli_pages_answer_internal.page_answered, CliPagesAnswerCtx, .answer = answer, .one = args->one,
                      .err_msg = args->err_msg);
}

int cli_page_block_read(const CliPagesLinesCtx *args)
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
    char why[CLI_NAME_MAX_LEN];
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
    char why[CLI_NAME_MAX_LEN];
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
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &g_cli_index_wake);
        CliPagesJobPagesWhole look = {args->key, args->lines, 0, 0};
        cli_pages_run(cli_pages_whole_job, &look);
        if (!look.found || look.ended)
        {
            return look.found;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &g_cli_index_wake, .seen = seen);
    }
}

static char *cli_pages_lines_alloc_run(const CliPagesFromCfg *args)
{
    unsigned long long *count = args->count;
    *count = 0ULL;
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned long long required = (args->to > args->from) ? (args->to - args->from) : 1ULL;
    FilePageLines lines = {.owner = g_cli_editor_owner};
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
        EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = &lossy,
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
    char why[CLI_NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned long long required = to - from;
    *lines = (FilePageLines){.owner = g_cli_editor_owner};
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
    char why[CLI_NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliPaged *const one =
        EMBED_CALL(cli_pages_err_msg_internal.paged_get, CliPagesErrMsgCtx, .key = args->key, .err_msg = &err_msg);
    if (one != NULL)
    {
        int done = 0;
        const unsigned long long total =
            EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &one->paged, .done = &done);
        const unsigned long long now = cli_clock_milliseconds();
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
    CliPaged *one = g_cli_paged;
    while ((one != NULL) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = one->key, .other = args->key, .cap = CLI_POOL_BYTES})))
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
