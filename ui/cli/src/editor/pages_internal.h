// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pages_internal.h: what the pages sources share. That is the paged texts, each a file open through file_paging with
// the key and the view of the page. Only a job of the pages reads and writes the texts
#ifndef PAGES_INTERNAL_H
#define PAGES_INTERNAL_H
#include "../../../../includes/file_paging/file_paging.h"
#include "../../../../includes/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "pages.h"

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
    char key[CLI_NAME_MAX_LEN];
    FilePaged paged;
    CliThread reader;
    int viewed;
    unsigned long long view_top;
    unsigned long long view_at;
} CliPaged;

// the first of the paged texts stored, which only a job of the pages reads and writes (cli_pages.c)
extern CliPaged *g_cli_paged;
// the wake of the indexes (cli_pages.c)
extern CliWake g_cli_index_wake;
// `run` with `context` run as one job of the pages (cli_pages.c)
void cli_pages_run(void (*run)(void *context), void *context);

// the paged text stored under `key`, or NULL with why given. The callers of this and of the calls below run in a
// job of the pages (cli_pages.c)
CliPaged *cli_paged_get(const CliPagesErrMsgCtx *args);
// the answer of a call of file_paging over `one`: 1 where it is FILE_PAGE_DONE, else 0 with why given. A line longer
// than a read names `line`, and a write that failed names `path` (cli_pages.c)
int cli_page_answered(const CliPagesAnswerCtx *args);
// the text's lines from `from` to before `to`, as far as it holds them, into `lines`. 1, or 0 with why given
// (cli_pages.c)
int cli_page_lines_get(const CliPagesLinesErrMsgCtx *args);
// the lines of `one` from `from`, up to `*block_max` of them and none past `total`, read whole into `lines`
// (file_paging_block_read). 1, or 0 with why given (cli_pages.c)
int cli_page_block_read(const CliPagesLinesCtx *args);
// the text's shape, written (cli_pages.c)
void cli_page_shape_write(const CliPagesOneCtx *args);
// the file at `path`, opened as the text `key`. Its index reads behind where `behind` asks for it, and is whole before
// the call answers where not. 1, or 0 with why given (cli_pages.c)
int cli_page_open_read_state(const CliPagesErrMsgCtx *args);

// the path beside `path` named a dot, its file's name and `ending` (pages_shadow.c)
void cli_page_adjacent(const CliPagesPathCtx *args);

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

#endif
