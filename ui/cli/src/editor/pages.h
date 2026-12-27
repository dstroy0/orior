// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pages.h: paged texts. These are files too large for the page to store. The code stores each here as the file on the
// disk and the lines written over it. The page stores only the lines near its view.
//
// The code reads a file opened paged for an index behind the page. That is the byte that each 1024th line starts at,
// and how many lines there are. The count grows as the read goes, and is whole once it ends. The code reads a line from
// the disk from the nearest line that the index records before it. It splits the lines as the page splits a file that
// it reads. That is at each "\n", with a "\r" before it taken off, and a file that ends in "\n" has an empty line last.
//
// The text is a list of pieces, each a run of the file's lines or of lines written here. An edit that the page makes
// takes the lines it reaches out of their pieces, and puts its own in their place. The code reads the file on the disk,
// and never writes it until a save. A save writes every piece in turn to a file beside the file, moves it over the
// file, and reads the file again. The lines written since the read of the file are the changes that the gutter marks
// (cli_pages.c)
#ifndef PAGES_H
#define PAGES_H
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "embed_dispatch_layout.h"

// how the save of a paged text stands: none, one that goes on, one at its end, or a refusal
typedef enum
{
    CLI_PAGES_SAVE_NONE = 0,
    CLI_PAGES_SAVE_GOES_ON,
    CLI_PAGES_SAVE_DONE,
    CLI_PAGES_SAVE_REFUSED
} CliPagesSave;

typedef struct CliPagesOutCfg CliPagesOutCfg;
typedef struct CliPagesOutErrMsgCfg CliPagesOutErrMsgCfg;
typedef struct CliPagesFromCfg CliPagesFromCfg;
typedef struct CliPagesOutErrMsgNeedleCfg CliPagesOutErrMsgNeedleCfg;
typedef struct CliPagesPathCfg CliPagesPathCfg;
typedef struct CliPagesCfg CliPagesCfg;
typedef struct CliPagesViewCfg CliPagesViewCfg;

// the file at `path`, opened as the paged text `key`, with its index read on a thread of its own. The code writes its
// shape as `{"lines", "indexed", "size"}`. 1, or 0 with why given (cli_pages.c)
//
// `shared` is 1 for a file that other programs change. The first edit of its text keeps a copy of the file beside it.
// The call that edits refuses a file that changed since its read
int cli_pages_open(const CliPagesPathCfg *args);
// the shape of the text under `key` (cli_pages.c)
int cli_pages_shape(const CliPagesPathCfg *args);
// the text let go (cli_pages.c)
void cli_pages_release(const CliPagesCfg *args);

// A view of a paged text as the page reports it, each frame that it moves and once when it rests. That is the line at
// its top, the rows it shows, and the characters across that it reaches. Also the lines that the minimap is beside,
// from `map_from` to before `map_to`. Also the lines that the page holds, from `cached_from` to before `cached_to`, cut
// after `cached_cut` characters, 0 where whole. Also the characters that a row holds where it wraps its lines, each
// line as many rows as those characters fill, 0 where it does not
typedef struct
{
    unsigned long long top;
    unsigned long long rows;
    unsigned long long columns;
    unsigned long long map_from;
    unsigned long long map_to;
    unsigned long long cached_from;
    unsigned long long cached_to;
    unsigned long long cached_cut;
    unsigned long long width;
} CliPagesView;

// The lines that the code gives a view: from `from` to before `to`, none where they are the same, and cut after `cut`
// characters, 0 where whole. Also the lines that the page saves, from `save_from` to before `save_to`. The page lets go
// those that it holds outside them
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    unsigned long long cut;
    unsigned long long save_from;
    unsigned long long save_to;
} CliPagesPositioned;

// the view `view` of the paged text under `key`, placed into `positioned`, and saved as the last reported. A view rests
// where its report is the same as the last, or comes more than CLI_PAGE_STILL milliseconds after the last. For a view
// at rest, the code places its rows whole where the page does not hold them whole. Then it places the lines that the
// view saves whole, CLI_PAGE_ADJACENT about its rows and the minimap's, a step of CLI_PAGE_REMAINDER_BYTES at a time
//
// Any other view moves. The code places its rows where it will be a report later, at the step that it moved since the
// last report. Where that step is no more than its rows, it also places them where it is, with CLI_PAGE_EDGE about
// them, cut at its reach. Nothing goes where the page holds those already
//
// A step of lines toward the ends of the page's lines is no more than CLI_PAGE_REMAINDER_BYTES of their bytes reach,
// one at the least. For a view that wraps its lines, the code places the lines that its rows take of those about them.
// Each line is as many rows as its characters fill at the view's width. A step as it moves is no more than fill the
// rows placed. Returns 1, or 0 where the key holds no text (cli_pages.c)
int cli_pages_on_view(const CliPagesViewCfg *args);
// how many lines the paged text under `key` holds as far as its index read, into `lines`, and whether the index is
// whole, into `whole`. Returns 1, or 0 where the key holds no text (cli_pages.c)
int cli_pages_count(const CliPagesCfg *args);
// the paged text under `key` waited on until its index ends, and its lines then put into `lines`. The index ends whole,
// or ends where the close of the pool refused its read. Returns 1, or 0 where the key holds no text (cli_pages.c)
int cli_pages_whole(const CliPagesCfg *args);
// the lines of the text from `from` to before `to` as far as the index read, as the walk of its colors reads them. The
// code writes each as UTF-8, ended by a NUL, into a cell taken for `owner`, and puts its start into `line`. The cell
// has capacity for `to` - `from` of them, and how many it read goes into `count`. Returns the cell, which
// buf_release gives back, or EMBED_NULL where the key holds no text or the code could not read them (cli_pages.c)
char *cli_pages_lines_alloc(const CliPagesFromCfg *args);

// the page's changes written, each as its document writes it, `edits[at]` edits of `changes[at]`, `count` changes.
// Their edits go against the text as it was before any of them, written from the last to the first. The text's shape
// comes after. 1, or 0 with the reason written (cli_pages.c)
int cli_pages_edit(const CliPagesOutErrMsgCfg *args);
// the lines written since the read of the file, each run written as `[from, to]`. 1, or 0 with the reason written
// (cli_pages.c)
int cli_pages_change(const CliPagesPathCfg *args);
// the text's matches for `needle`, each `[line, from col, to col]`, read 16384 lines at a time until the code finds
// `max`. 1, or 0 with the reason written (cli_pages.c)
int cli_pages_find(const CliPagesOutErrMsgNeedleCfg *args);
// the text saved to its file through a file beside it, and the file read again. Its index is whole before the save
// answers, and the code writes its shape. 1, or 0 with the reason written (cli_pages.c)
int cli_pages_save(const CliPagesPathCfg *args);
// The save of the text begun, and its work left to a worker. The save is of the text as it is now, and an edit after it
// stays an edit. A save of the text that goes on ends first. A `written` that the caller gives runs on the worker, with
// the file and the new file beside it, before the new one takes its place. 1, or 0 with the reason written
// (cli_pages.c)
int cli_pages_save_begin(const CliPagesPathCfg *args);
// How the save of the text stands. The first call after its work ends puts the new file in its place.
// The call gives an end or a refusal once, and it writes the reason of a refusal (cli_pages.c)
CliPagesSave cli_pages_save_state(const CliPagesPathCfg *args);

// The lines that differ between the text and the file at `path`, as one run. The text has the lines from `first` to
// before `last`, and the file has `text` there, `length` bytes, in a cell of `owner`. Each line of `text` ends with a
// newline where `tail` is 1, and else its last line is the last of the file
typedef struct
{
    unsigned long long first;
    unsigned long long last;
    char *text;
    unsigned long long length;
    int tail;
} CliPagesDifference;
typedef struct
{
    const char *key;
    const char *path;
    CliPagesDifference *difference;
    const CellOwner *owner;
} CliPagesDifferenceCfg;
// The difference read into `difference`, with an EMBED_NULL `text` where the two are the same. An edit of the text
// keeps the file as it was beside it, and thus the text stays as it was while the file changes. 1, or 0 where no such
// file is there yet, a read fails, or the run is past the bytes of one put (cli_pages.c)
int cli_pages_difference(const CliPagesDifferenceCfg *args);

struct CliPagesOutCfg
{
    const char *key;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    unsigned long long from;
    unsigned long long to;
    unsigned long long *cut;
    VerbaLinea *lengths;
};

struct CliPagesOutErrMsgCfg
{
    const char *key;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const Edit *const *changes;
    const unsigned int *edits;
    unsigned int count_u32;
};

struct CliPagesFromCfg
{
    const char *key;
    unsigned long long from;
    unsigned long long to;
    const char **line;
    unsigned long long *count;
    const CellOwner *owner;
};

struct CliPagesOutErrMsgNeedleCfg
{
    const char *key;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const DocNeedle *needle;
    unsigned long long max;
};

struct CliPagesPathCfg
{
    const char *key;
    const char *path;
    int shared;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    void (*written)(const ViewWrittenCfg *args);
    void *context;
};

struct CliPagesCfg
{
    const char *key;
    unsigned long long *lines;
    int *whole;
};

struct CliPagesViewCfg
{
    const char *key;
    const CliPagesView *view;
    CliPagesPositioned *positioned;
};

typedef struct
{
    int (*open)(const CliPagesPathCfg *args);
    int (*shape)(const CliPagesPathCfg *args);
    int (*change)(const CliPagesPathCfg *args);
    int (*save)(const CliPagesPathCfg *args);
    int (*save_begin)(const CliPagesPathCfg *args);
    CliPagesSave (*save_state)(const CliPagesPathCfg *args);
} CliPagesPathNs;
EMBED_TABLE_LAYOUT(CliPagesPathNs, open, shape, change, save, save_begin, save_state);
EMBED_TABLE_STORAGE CliPagesPathNs cli_pages_path EMBED_UNUSED = {
    .open = cli_pages_open,
    .shape = cli_pages_shape,
    .change = cli_pages_change,
    .save = cli_pages_save,
    .save_begin = cli_pages_save_begin,
    .save_state = cli_pages_save_state,
};

typedef struct
{
    void (*release)(const CliPagesCfg *args);
    int (*count)(const CliPagesCfg *args);
    int (*whole)(const CliPagesCfg *args);
} CliPagesNs;
EMBED_TABLE_LAYOUT(CliPagesNs, release, count, whole);
EMBED_TABLE_STORAGE CliPagesNs cli_pages EMBED_UNUSED = {
    .release = cli_pages_release,
    .count = cli_pages_count,
    .whole = cli_pages_whole,
};

typedef struct
{
    int (*view)(const CliPagesViewCfg *args);
} CliPagesViewNs;
EMBED_TABLE_LAYOUT(CliPagesViewNs, view);
EMBED_TABLE_STORAGE CliPagesViewNs cli_pages_view EMBED_UNUSED = {
    .view = cli_pages_on_view,
};

typedef struct
{
    char *(*lines_alloc)(const CliPagesFromCfg *args);
} CliPagesFromNs;
EMBED_TABLE_LAYOUT(CliPagesFromNs, lines_alloc);
EMBED_TABLE_STORAGE CliPagesFromNs cli_pages_from EMBED_UNUSED = {
    .lines_alloc = cli_pages_lines_alloc,
};

typedef struct
{
    int (*edit)(const CliPagesOutErrMsgCfg *args);
} CliPagesOutErrMsgNs;
EMBED_TABLE_LAYOUT(CliPagesOutErrMsgNs, edit);
EMBED_TABLE_STORAGE CliPagesOutErrMsgNs cli_pages_out_err_msg EMBED_UNUSED = {
    .edit = cli_pages_edit,
};

typedef struct
{
    int (*find)(const CliPagesOutErrMsgNeedleCfg *args);
} CliPagesOutErrMsgNeedleNs;
EMBED_TABLE_LAYOUT(CliPagesOutErrMsgNeedleNs, find);
EMBED_TABLE_STORAGE CliPagesOutErrMsgNeedleNs cli_pages_out_err_msg_needle EMBED_UNUSED = {
    .find = cli_pages_find,
};

#endif
