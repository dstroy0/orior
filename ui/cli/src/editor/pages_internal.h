// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// pages_internal.h: what the pages sources share. That is the paged texts, each with its index, its pieces and the
// lines written over it. Also the lines that a read of them gives. Only a job of the pages reads and writes the texts
#ifndef PAGES_INTERNAL_H
#define PAGES_INTERNAL_H
#include "../command_line/pool.h"
#include "embed_dispatch_layout.h"
#include "pages.h"

typedef struct CliPagesLinesCtx CliPagesLinesCtx;
typedef struct CliPagesLinesErrMsgCtx CliPagesLinesErrMsgCtx;
typedef struct CliPagesErrMsgCtx CliPagesErrMsgCtx;
typedef struct CliPagesLinesLinesFirstCtx CliPagesLinesLinesFirstCtx;
typedef struct CliPagesPathCtx CliPagesPathCtx;
typedef struct CliPagesLinesBytesCtx CliPagesLinesBytesCtx;
typedef struct CliPagesLinesLinesMoreCtx CliPagesLinesLinesMoreCtx;
typedef struct CliPagesPieceCtx CliPagesPieceCtx;
typedef struct CliPagesCtx CliPagesCtx;
typedef struct CliPagesOneCtx CliPagesOneCtx;

// how many lines apart the index records the byte that a line starts at, and how many bytes apart at max. Thus a read
// of a file of long lines starts near the lines that it reads. Also the max starts that it records, and how many lines
// find and a save read at a time. Also the max pieces of a text, and the max lines and bytes that one read gives. Also
// the max bytes of text that find searches at a time, with its units and its search each in cells of several times that
#define CLI_PAGE_STEP 1024ULL
#define CLI_PAGE_SPAN (64ULL * 1024ULL)
#define CLI_PAGE_STARTS (1u << 18u)
#define CLI_PAGE_BLOCK 16384ULL
#define CLI_PAGE_PIECES 16384u
#define CLI_PAGE_READ_LINES (1u << 15u)
#define CLI_PAGE_READ_TEXT (1u << 24u)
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

// The index of a file's lines as far as the code read it. That is the byte that a line starts at, recorded
// CLI_PAGE_STEP lines or CLI_PAGE_SPAN bytes after the one recorded before, whichever comes first. Also the line that
// each is, in order. Each is a movable cell of `starts_max`, sized to the file, at most CLI_PAGE_STARTS. Also
// how many lines there are, whether it is whole, whether its read goes on or must stop, and the file that it reads
typedef struct
{
    const CarcerMovableEntry *start;
    const CarcerMovableEntry *line;
    unsigned long long starts_max;
    embed_atomic_u64 starts;
    embed_atomic_u64 lines;
    embed_atomic_u32 done;
    embed_atomic_u32 read_state;
    embed_atomic_u32 cancel;
    char path[CLI_PATH_MAX_LEN];
    CliThread reader;
} CliPageIndex;

// A run of lines. Of the file, it is from a line to before another, with `open` for up to the file's end, however many
// lines the index finds. Else it is `lines` lines written in the shadow, from its byte `from` to before its byte `to`,
// each ended by "\n"
typedef struct
{
    int written;
    unsigned long long from;
    unsigned long long to;
    int open;
    unsigned long long lines;
} CliPagePiece;

// the max paged texts open at once
#define CLI_PAGED_MAX 64u

// A paged text, a cell of its own, taken when it opens. The code gives it back once the caller lets it go and its index
// stopped. The code stores as many as the cells meet. That is the next stored, its key, its file and the shadow beside
// it, where the code puts the lines written over it. Also the shadow's bytes, the file's size and the end of line that
// its first line ends with, and its index. Also its pieces in a movable cell sized to them, no more than
// CLI_PAGE_PIECES.
//
// Also the view that the page reported last: whether it reported one, the line at its top and the millisecond of the
// report
typedef struct CliPaged
{
    int reserved;
    struct CliPaged *next;
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char shadow[CLI_PATH_MAX_LEN];
    unsigned long long shadow_used;
    unsigned long long size;
    const char *eol;
    CliPageIndex index;
    const CarcerMovableEntry *piece;
    unsigned int pieces;
    int viewed;
    unsigned long long view_top;
    unsigned long long view_at;
} CliPaged;

// Lines that a read of a text gives, each with where it starts in the text and its bytes. One cell holds the starts,
// the lengths and the text, sized to the lines requested and the bytes they take. That is up to CLI_PAGE_READ_LINES
// lines and CLI_PAGE_READ_TEXT bytes, past which the read is full
typedef struct
{
    unsigned char *cell;
    unsigned long long *start;
    unsigned long long *length;
    unsigned long long lines_max;
    unsigned long long count;
    char *text;
    unsigned long long text_max;
    unsigned long long used;
    int full;
} CliPageLines;

// the lines stored in a cell of `lines_first` lines and `text_first` bytes. 1, or 0 with why given (pages_lines.c)
int cli_page_lines_reserve(const CliPagesLinesLinesFirstCtx *args);
// the lines emptied, with their cell kept (pages_lines.c)
void cli_page_lines_clear(const CliPagesLinesLinesFirstCtx *args);
// whether `lines_more` lines and `text_more` bytes fit: 1, or 0 with the lines full (pages_lines.c)
int cli_page_lines_capacity(const CliPagesLinesLinesMoreCtx *args);
// a line of `size` bytes put after the lines, with the lines full where it does not fit (pages_lines.c)
void cli_page_lines_append(const CliPagesLinesBytesCtx *args);
// the cell given back (pages_lines.c)
void cli_page_lines_free(const CliPagesLinesLinesFirstCtx *args);
// the lines of `one` from `from`, up to `*block_max` of them and none past `total`, read whole into `lines`. The code
// halves `*block_max` while a read of that many is full, and reads the line after the last into `to`. 1, or 0 with why
// given, and a single line that a read cannot hold is among the reasons (pages_lines.c)
int cli_page_block_read(const CliPagesLinesCtx *args);

// the first of the paged texts stored, which only a job of the pages reads and writes (cli_pages.c)
extern CliPaged *g_cli_paged;
// the wake of the indexes (cli_pages.c)
extern CliWake g_cli_index_wake;
// `run` with `context` run as one job of the pages (cli_pages.c)
void cli_pages_run(void (*run)(void *context), void *context);

// the paged text stored under `key`, or NULL with why given. The callers of this and of the calls below run in a
// job of the pages (cli_pages.c)
CliPaged *cli_paged_get(const CliPagesErrMsgCtx *args);
// how many lines the index read (cli_pages.c)
unsigned long long cli_page_index(const CliPagesOneCtx *args);
// how many lines a piece holds, as far as the index read (cli_pages.c)
unsigned long long cli_page_length(const CliPagesCtx *args);
// the text's lines from `from` to before `to`, as far as it holds them, into `lines`. 1, or 0 with why given
// (cli_pages.c)
int cli_page_lines_get(const CliPagesLinesErrMsgCtx *args);
// the text's shape, written (cli_pages.c)
void cli_page_shape_write(const CliPagesOneCtx *args);
// the file at `path`, opened as the text `key`. Its index reads behind where `behind` asks for it, and is whole before
// the call answers where not. 1, or 0 with why given (cli_pages.c)
int cli_page_open_read_state(const CliPagesErrMsgCtx *args);

// the path beside `path` named a dot, its file's name and `ending` (pages_shadow.c)
void cli_page_adjacent(const CliPagesPathCtx *args);
// the byte of the shadow that line `line` of a written piece of `one` starts at, and its end past its last line
// (pages_shadow.c)
unsigned long long cli_page_write_at(const CliPagesPieceCtx *args);

struct CliPagesLinesCtx
{
    CliPageLines *lines;
    VerbaLinea *err_msg;
    CliPaged *one;
    unsigned long long from;
    unsigned long long total;
    unsigned long long *block_max;
    unsigned long long *to;
};

struct CliPagesLinesErrMsgCtx
{
    CliPageLines *lines;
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

struct CliPagesLinesLinesFirstCtx
{
    CliPageLines *lines;
    unsigned long long lines_first;
    unsigned long long text_first;
    VerbaLinea *err_msg;
};

struct CliPagesPathCtx
{
    const char *path;
    const char *ending;
    char *adjacent;
};

struct CliPagesLinesBytesCtx
{
    CliPageLines *lines;
    const char *bytes;
    unsigned long long size;
};

struct CliPagesLinesLinesMoreCtx
{
    CliPageLines *lines;
    unsigned long long lines_more;
    unsigned long long text_more;
};

struct CliPagesPieceCtx
{
    const CliPagePiece *piece;
    const CliPaged *one_read;
    unsigned long long line;
};

struct CliPagesCtx
{
    const CliPagePiece *piece;
    unsigned long long indexed;
};

struct CliPagesOneCtx
{
    CliPaged *one;
    VerbaLinea *out;
};

typedef struct
{
    int (*page_lines_reserve)(const CliPagesLinesLinesFirstCtx *args);
    void (*page_lines_clear)(const CliPagesLinesLinesFirstCtx *args);
    void (*page_lines_free)(const CliPagesLinesLinesFirstCtx *args);
} CliPagesLinesLinesFirstNs;
EMBED_TABLE_LAYOUT(CliPagesLinesLinesFirstNs, page_lines_reserve, page_lines_clear, page_lines_free);
EMBED_TABLE_STORAGE CliPagesLinesLinesFirstNs cli_pages_lines_lines_first_internal EMBED_UNUSED = {
    .page_lines_reserve = cli_page_lines_reserve,
    .page_lines_clear = cli_page_lines_clear,
    .page_lines_free = cli_page_lines_free,
};

typedef struct
{
    int (*page_lines_capacity)(const CliPagesLinesLinesMoreCtx *args);
} CliPagesLinesLinesMoreNs;
EMBED_TABLE_LAYOUT(CliPagesLinesLinesMoreNs, page_lines_capacity);
EMBED_TABLE_STORAGE CliPagesLinesLinesMoreNs cli_pages_lines_lines_more_internal EMBED_UNUSED = {
    .page_lines_capacity = cli_page_lines_capacity,
};

typedef struct
{
    void (*page_lines_append)(const CliPagesLinesBytesCtx *args);
} CliPagesLinesBytesNs;
EMBED_TABLE_LAYOUT(CliPagesLinesBytesNs, page_lines_append);
EMBED_TABLE_STORAGE CliPagesLinesBytesNs cli_pages_lines_bytes_internal EMBED_UNUSED = {
    .page_lines_append = cli_page_lines_append,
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
    unsigned long long (*page_index)(const CliPagesOneCtx *args);
    void (*page_shape_write)(const CliPagesOneCtx *args);
} CliPagesOneNs;
EMBED_TABLE_LAYOUT(CliPagesOneNs, page_index, page_shape_write);
EMBED_TABLE_STORAGE CliPagesOneNs cli_pages_one_internal EMBED_UNUSED = {
    .page_index = cli_page_index,
    .page_shape_write = cli_page_shape_write,
};

typedef struct
{
    unsigned long long (*page_length)(const CliPagesCtx *args);
} CliPagesNsTable;
EMBED_TABLE_LAYOUT(CliPagesNsTable, page_length);
EMBED_TABLE_STORAGE CliPagesNsTable cli_pages_internal EMBED_UNUSED = {
    .page_length = cli_page_length,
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
    void (*page_adjacent)(const CliPagesPathCtx *args);
} CliPagesPathNsTable;
EMBED_TABLE_LAYOUT(CliPagesPathNsTable, page_adjacent);
EMBED_TABLE_STORAGE CliPagesPathNsTable cli_pages_path_internal EMBED_UNUSED = {
    .page_adjacent = cli_page_adjacent,
};

typedef struct
{
    unsigned long long (*page_write_at)(const CliPagesPieceCtx *args);
} CliPagesPieceNs;
EMBED_TABLE_LAYOUT(CliPagesPieceNs, page_write_at);
EMBED_TABLE_STORAGE CliPagesPieceNs cli_pages_piece_internal EMBED_UNUSED = {
    .page_write_at = cli_page_write_at,
};

#endif
