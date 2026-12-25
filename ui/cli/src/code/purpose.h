// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// purpose.h: what a file is for, before the reader opens it: what its first comment states, and which files of the tree
// use it.
//
// The first comment is the first one before the file's code, read with the comment marks of the file's language as
// its plugin names them. The call passes a first line of `#!`, and a comment that states a copyright or a license. A
// Python module's docstring counts as a comment, and a Markdown file's first paragraph under its headings stands for
// one. The call joins its lines into sentences, and gives the first few of them.
//
// A file uses another where it names the other's file name. An import of a script, an include of a header, a link or a
// stylesheet does that. It also uses it where a line that imports, uses, includes or inputs names the other's name
// without its extension as a word. Python's imports, Rust's modules and TeX's inputs do that. The call reads the tree's
// text files, each up to 512 KiB (purpose.c, purpose_comment.c)
#ifndef PURPOSE_H
#define PURPOSE_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliPurposeCfg CliPurposeCfg;
typedef struct CliPurposePathTextCfg CliPurposePathTextCfg;
typedef struct CliPurposeTextCfg CliPurposeTextCfg;

// the max bytes of a file that the call reads for its comment, and of each file that it reads for its uses. Also the
// max characters of a given comment, and the max users named
#define CLI_PURPOSE_HEAD (64u * 1024u)
#define CLI_PURPOSE_READ (512u * 1024u)
#define CLI_PURPOSE_TEXT_MAX_LEN 600u
#define CLI_PURPOSE_USERS 20u

// what the first comment of `size` bytes of `text`, the text of the file at `path`, states, past a license's comment.
// It goes into `out` (purpose_comment.c)
void cli_purpose_first_comment(const CliPurposePathTextCfg *args);

// whether `size` bytes of `text` use the file named `name`, whose name without its extension is `stem` (purpose.c)
int cli_purpose_uses(const CliPurposeTextCfg *args);

struct CliPurposeCfg
{
    const char *path;
    VerbaLinea *out;
    const char *root;
    VerbaLinea *err_msg;
};

struct CliPurposePathTextCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
};

struct CliPurposeTextCfg
{
    const char *text;
    unsigned long long size;
    const char *name;
    const char *stem;
};

typedef struct
{
    void (*first_comment)(const CliPurposePathTextCfg *args);
} CliPurposePathTextNs;
EMBED_TABLE_LAYOUT(CliPurposePathTextNs, first_comment);
EMBED_TABLE_STORAGE CliPurposePathTextNs cli_purpose_path_text EMBED_UNUSED = {
    .first_comment = cli_purpose_first_comment,
};

typedef struct
{
    int (*uses)(const CliPurposeTextCfg *args);
} CliPurposeTextNs;
EMBED_TABLE_LAYOUT(CliPurposeTextNs, uses);
EMBED_TABLE_STORAGE CliPurposeTextNs cli_purpose_text EMBED_UNUSED = {
    .uses = cli_purpose_uses,
};

#endif
