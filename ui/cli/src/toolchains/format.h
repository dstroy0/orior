// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// format.h: a text formatted with the formatter that toolchains.json gives its language. That is Black for Python,
// clang-format for C, C++ and CUDA, and rustfmt for Rust. It is Prettier for JavaScript, CSS, HTML, JSON, Markdown and
// YAML.
//
// The call finds the formatter as File, Toolchains finds it. The formatter runs in the file's folder with the PATH that
// orior's runs get. It reads the text on its input and gets the file's path. Thus it follows the project's own
// settings: a pyproject.toml, a .clang-format, a rustfmt.toml or a .prettierrc. What it writes back is the formatted
// text. A formatter that fails gives what it printed (format.c, format_width.c).
#ifndef FORMAT_H
#define FORMAT_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliFormatPathCfg CliFormatPathCfg;
typedef struct CliFormatPathLanguageCfg CliFormatPathLanguageCfg;
typedef struct CliFormatCfg CliFormatCfg;
typedef struct CliFormatLanguageCfg CliFormatLanguageCfg;

// how long a formatter may take before the call stops it, in milliseconds
#define CLI_FORMAT_PATIENCE 30000ULL

// the language that a file opens in, by its extension, as the window chooses it, into `id`, sized for NAME_MAX_LEN.
// One of the reader's plugins goes ahead of one that comes with orior. Of two that come with orior, the first by id
// wins. 1, or 0 where none takes it
int cli_format_language_get(const CliFormatCfg *args);
// the program that formats `language`, into `program`, sized for NAME_MAX_LEN. 1, or 0 where impero has no
// formatter for it, or its program passes that room
int cli_format_program_get(const CliFormatLanguageCfg *args);

// the width that the formatter of `language` wraps lines of the file at `path` to, into `width`. It is the project's
// own setting for it: Black's `line-length` in a pyproject.toml, rustfmt's `max_width`, clang-format's `ColumnLimit`,
// or Prettier's `printWidth`. Else it is the formatter's own, where the project sets none.
//
// The width is 0 for a language that no formatter formats, and for a limit of 0, which clang-format reads as none. It
// is the same for Markdown where Prettier's `proseWrap` is not `always`, since Prettier then leaves its prose's lines
// as they are. 1, or 0 where it gives no width (format_width.c)
int cli_format_width(const CliFormatPathLanguageCfg *args);
// the same, with the name of the formatter that wraps lines to it into `by`, sized for NAME_MAX_LEN. It answers as
// cli_format_width does
int cli_format_margin(const CliFormatPathLanguageCfg *args);

// `length` bytes of `text`, the text of the file at `path` in `language`, formatted, written as a JSON string, or as
// its own bytes where `raw` is 1. `{file}` in a formatter's word is the file's path, and `{edition}` the Rust edition
// of the crate that contains it. 1, or 0 with why given
int cli_format(const CliFormatPathCfg *args);

struct CliFormatPathCfg
{
    const char *path;
    VerbaLinea *out;
    const char *language;
    const char *text;
    unsigned long long length;
    VerbaLinea *err_msg;
    int raw;
};

struct CliFormatPathLanguageCfg
{
    const char *path;
    const char *language;
    unsigned int *width;
    char *by;
};

struct CliFormatCfg
{
    const char *path;
    char *id;
};

struct CliFormatLanguageCfg
{
    const char *language;
    char *program;
};

typedef struct
{
    int (*language_get)(const CliFormatCfg *args);
} CliFormatNs;
EMBED_TABLE_LAYOUT(CliFormatNs, language_get);
EMBED_TABLE_STORAGE CliFormatNs cli_format_table EMBED_UNUSED = {
    .language_get = cli_format_language_get,
};

typedef struct
{
    int (*format)(const CliFormatPathCfg *args);
} CliFormatPathNs;
EMBED_TABLE_LAYOUT(CliFormatPathNs, format);
EMBED_TABLE_STORAGE CliFormatPathNs cli_format_path EMBED_UNUSED = {
    .format = cli_format,
};

typedef struct
{
    int (*program_get)(const CliFormatLanguageCfg *args);
} CliFormatLanguageNs;
EMBED_TABLE_LAYOUT(CliFormatLanguageNs, program_get);
EMBED_TABLE_STORAGE CliFormatLanguageNs cli_format_language EMBED_UNUSED = {
    .program_get = cli_format_program_get,
};

typedef struct
{
    int (*width)(const CliFormatPathLanguageCfg *args);
    int (*margin)(const CliFormatPathLanguageCfg *args);
} CliFormatPathLanguageNs;
EMBED_TABLE_LAYOUT(CliFormatPathLanguageNs, width, margin);
EMBED_TABLE_STORAGE CliFormatPathLanguageNs cli_format_path_language EMBED_UNUSED = {
    .width = cli_format_width,
    .margin = cli_format_margin,
};

#endif
