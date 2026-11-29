// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_internal.h: what the LaTeX sources share: the work state that a make reads into under its lock. Also the names
// that the engine writes, read as the tree's files. Last, what a make leaves, read: its log's errors, its pages, and
// its SyncTeX boxes
#ifndef LATEX_INTERNAL_H
#define LATEX_INTERNAL_H
#include "../text/json_tree.h"
#include "../toolchains/toolchains.h"
#include "embed_dispatch_layout.h"
#include "latex.h"

typedef struct CliLatexTextCtx CliLatexTextCtx;
typedef struct CliLatexNamesRootCtx CliLatexNamesRootCtx;
typedef struct CliLatexNamesCtx CliLatexNamesCtx;
typedef struct CliLatexTextLengthCtx CliLatexTextLengthCtx;
typedef struct CliLatexNamesLogCtx CliLatexNamesLogCtx;
typedef struct CliLatexLengthCtx CliLatexLengthCtx;
typedef struct CliLatexTextLengthAtCtx CliLatexTextLengthAtCtx;
typedef struct CliLatexTextLengthValueCtx CliLatexTextLengthValueCtx;
typedef struct CliLatexSizeCtx CliLatexSizeCtx;
typedef struct CliLatexTextLengthValueI64sCtx CliLatexTextLengthValueI64sCtx;
typedef struct CliLatexFileCtx CliLatexFileCtx;
typedef struct CliLatexCtx CliLatexCtx;

// the max bytes of the drawn SVG and of the unzipped SyncTeX file, and the max boxes open at once. Also the max lines
// marked in them, the max files that a SyncTeX file names, and the bytes that their names take
#define CLI_LATEX_SVG (1u << 22u)
#define CLI_LATEX_SYNC (1u << 22u)
#define CLI_LATEX_OPEN 4096u
#define CLI_LATEX_MARKS (1u << 16u)
#define CLI_LATEX_INPUTS 8192u
#define CLI_LATEX_INPUT_TEXT (1u << 20u)

// A box open in a SyncTeX file: its point, and its width, height and depth in the file's own units. Also the first of
// the marks in the work state that are its
typedef struct
{
    long long x;
    long long y;
    long long size[3];
    unsigned int marks;
} CliTexOpen;

// A line marked in an open box: its file's tag, the point across where its part of the box starts, and the line
typedef struct
{
    unsigned int tag;
    long long x;
    unsigned long long line;
} CliTexMark;

// A file that a SyncTeX file names by its tag: whether it is a file of the tree. Also where its path starts in the work
// state
typedef struct
{
    unsigned int tag;
    int named;
    unsigned int at;
} CliTexInput;

// The file of the tree that a name that the engine writes is for. That is the text made for `path`, by its name or its
// full path in the make's folder. Also a file under the tree by its path there, and none for any other
typedef struct
{
    char job[CLI_PATH_MAX_LEN];
    char made[CLI_PATH_MAX_LEN];
    char root[CLI_PATH_MAX_LEN];
    const char *path;
} CliTexNames;

// whether a byte is whitespace, as ASCII has it (latex_text.c)
int cli_tex_white(const CliLatexCtx *args);
// the next line of `length` bytes of `text` from `at`, split at each "\n", with a "\r" before it taken off. 1 with its
// start and size and `at` moved past it, or 0 where none remains
int cli_tex_line(const CliLatexTextCtx *args);
// the digits from `at` of `length` bytes: their count
unsigned long long cli_tex_digits(const CliLatexTextLengthAtCtx *args);
// a whole text read as Rust reads an f64. 1, or 0 where it reads as none
int cli_tex_double(const CliLatexTextLengthValueCtx *args);
// a whole text read as a count no greater than `max`. 1, or 0 where it reads as none
int cli_tex_count(const CliLatexTextLengthCtx *args);
// a whole text read as a signed 64-bit number, a sign before it as Rust takes one. 1, or 0 where it reads as none
int cli_tex_sign(const CliLatexTextLengthValueI64sCtx *args);

// the names that a make in `dir` of the job `job` reads, for the file `path` of the tree `root`
void cli_tex_names_init(const CliLatexNamesRootCtx *args);
// the file of the tree that `length` bytes of a name are for, into `file`, sized for CLI_PATH_MAX_LEN. 1, or 0 where
// they are for none
int cli_tex_names_get(const CliLatexLengthCtx *args);

// the name that the call makes a file under, into `job`, sized for CLI_PATH_MAX_LEN. That is its own where it is a
// plain one, of ASCII characters, digits, - and _, and `preview` for any other. A plain name keeps \jobname and the
// bibliography made beside it (latex.c)
void cli_latex_job_get(const CliLatexFileCtx *args);

struct CliLatexTextCtx
{
    const char *text;
    unsigned long long length;
    unsigned long long *at;
    unsigned long long *start;
    unsigned long long *size_pointer;
};

struct CliLatexNamesRootCtx
{
    CliTexNames *names_out;
    const char *root;
    const char *dir;
    const char *job;
    const char *path;
};

struct CliLatexNamesCtx
{
    const CliTexNames *names;
    unsigned long long size;
    VerbaLinea *out;
    const char *sync;
};

struct CliLatexTextLengthCtx
{
    const char *text;
    unsigned long long length;
    unsigned long long max;
    unsigned long long *value_u64s;
};

struct CliLatexNamesLogCtx
{
    const CliTexNames *names;
    const char *log;
    unsigned long long size;
    VerbaLinea *out;
};

struct CliLatexLengthCtx
{
    unsigned long long length;
    const CliTexNames *names;
    const char *name;
    char *file;
};

struct CliLatexTextLengthAtCtx
{
    const char *text;
    unsigned long long length;
    unsigned long long at_value;
};

struct CliLatexTextLengthValueCtx
{
    const char *text;
    unsigned long long length;
    double *value;
};

struct CliLatexSizeCtx
{
    unsigned long long size;
    VerbaLinea *out;
    const char *svg;
};

struct CliLatexTextLengthValueI64sCtx
{
    const char *text;
    unsigned long long length;
    long long *value_i64s;
};

struct CliLatexFileCtx
{
    const char *file_read;
    char *job_out;
};

struct CliLatexCtx
{
    char character;
};

typedef struct
{
    int (*tex_white)(const CliLatexCtx *args);
} CliLatexNsTable;
EMBED_TABLE_LAYOUT(CliLatexNsTable, tex_white);
EMBED_TABLE_STORAGE CliLatexNsTable cli_latex_internal EMBED_UNUSED = {
    .tex_white = cli_tex_white,
};

typedef struct
{
    int (*tex_line)(const CliLatexTextCtx *args);
} CliLatexTextNs;
EMBED_TABLE_LAYOUT(CliLatexTextNs, tex_line);
EMBED_TABLE_STORAGE CliLatexTextNs cli_latex_text_internal EMBED_UNUSED = {
    .tex_line = cli_tex_line,
};

typedef struct
{
    unsigned long long (*tex_digits)(const CliLatexTextLengthAtCtx *args);
} CliLatexTextLengthAtNs;
EMBED_TABLE_LAYOUT(CliLatexTextLengthAtNs, tex_digits);
EMBED_TABLE_STORAGE CliLatexTextLengthAtNs cli_latex_text_length_at_internal EMBED_UNUSED = {
    .tex_digits = cli_tex_digits,
};

typedef struct
{
    int (*tex_double)(const CliLatexTextLengthValueCtx *args);
} CliLatexTextLengthValueNs;
EMBED_TABLE_LAYOUT(CliLatexTextLengthValueNs, tex_double);
EMBED_TABLE_STORAGE CliLatexTextLengthValueNs cli_latex_text_length_value_internal EMBED_UNUSED = {
    .tex_double = cli_tex_double,
};

typedef struct
{
    int (*tex_count)(const CliLatexTextLengthCtx *args);
} CliLatexTextLengthNs;
EMBED_TABLE_LAYOUT(CliLatexTextLengthNs, tex_count);
EMBED_TABLE_STORAGE CliLatexTextLengthNs cli_latex_text_length_internal EMBED_UNUSED = {
    .tex_count = cli_tex_count,
};

typedef struct
{
    int (*tex_sign)(const CliLatexTextLengthValueI64sCtx *args);
} CliLatexTextLengthValueI64sNs;
EMBED_TABLE_LAYOUT(CliLatexTextLengthValueI64sNs, tex_sign);
EMBED_TABLE_STORAGE CliLatexTextLengthValueI64sNs cli_latex_text_length_value_i_64s_internal EMBED_UNUSED = {
    .tex_sign = cli_tex_sign,
};

typedef struct
{
    void (*tex_names_init)(const CliLatexNamesRootCtx *args);
} CliLatexNamesRootNs;
EMBED_TABLE_LAYOUT(CliLatexNamesRootNs, tex_names_init);
EMBED_TABLE_STORAGE CliLatexNamesRootNs cli_latex_names_root_internal EMBED_UNUSED = {
    .tex_names_init = cli_tex_names_init,
};

typedef struct
{
    int (*tex_names_get)(const CliLatexLengthCtx *args);
} CliLatexLengthNs;
EMBED_TABLE_LAYOUT(CliLatexLengthNs, tex_names_get);
EMBED_TABLE_STORAGE CliLatexLengthNs cli_latex_length_internal EMBED_UNUSED = {
    .tex_names_get = cli_tex_names_get,
};

typedef struct
{
    void (*job_get)(const CliLatexFileCtx *args);
} CliLatexFileNs;
EMBED_TABLE_LAYOUT(CliLatexFileNs, job_get);
EMBED_TABLE_STORAGE CliLatexFileNs cli_latex_file_internal EMBED_UNUSED = {
    .job_get = cli_latex_job_get,
};

#endif
