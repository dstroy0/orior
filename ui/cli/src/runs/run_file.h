// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run_file.h: one file run with the toolchain of its language. That is Python with python, R with Rscript, MATLAB with
// matlab -batch, Octave with octave-cli, and Lean with lean --run. Also TeX with latexmk, a netlist with ngspice or
// LTspice in batch, and VHDL with ghdl. Last, C, C++, CUDA and Rust, compiled to build/run/ and then run. Each
// toolchain's `runs` in toolchains.json gives the line, by language, or by language and extension as c.cu is. Of the
// toolchains whose `runs` name it, the first found runs it.
//
// The line is for a POSIX shell, the one that orior's terminal runs, and runs at the tree's top folder. In it, {file}
// is the file's path quoted, {path} the same unquoted, and {dir} its folder quoted. Also {stem} is its name without its
// extension, and {out} is build/run/<stem> quoted. Last, {program} is the toolchain's program found, and any other
// {name} is the program of that name in the same folder (run_file.c)
#ifndef RUN_FILE_H
#define RUN_FILE_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliRunFileCfg CliRunFileCfg;

// a path as a POSIX shell takes it, with forward slashes, in single quotes, after `out`
void cli_run_file_quote(const CliRunFileCfg *args);
// the line that runs the file at `path`, under the tree at `root`, in `language`, written as `{"line", "tool"}`: 1, or
// 0 with why given
int cli_run_file_line(const CliRunFileCfg *args);

struct CliRunFileCfg
{
    VerbaLinea *out;
    const char *path;
    const char *root;
    const char *language;
    VerbaLinea *err_msg;
};

typedef struct
{
    void (*quote)(const CliRunFileCfg *args);
    int (*line)(const CliRunFileCfg *args);
} CliRunFileNs;
EMBED_TABLE_LAYOUT(CliRunFileNs, quote, line);
EMBED_TABLE_STORAGE CliRunFileNs cli_run_file EMBED_UNUSED = {
    .quote = cli_run_file_quote,
    .line = cli_run_file_line,
};

#endif
