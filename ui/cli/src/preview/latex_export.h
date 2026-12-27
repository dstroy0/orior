// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_export.h: the command export-as-pdf. The terminal, the menus, the keys and the door all run it here. The PDF of
// a LaTeX file goes beside the file, with .pdf in place of its ending. The preview draws the same layout
// (latex_export.c)
#ifndef CLI_LATEX_EXPORT_H
#define CLI_LATEX_EXPORT_H
#include "embed_dispatch_layout.h"
#include "verba_scribo/verba_linea.h"

typedef struct CliLatexExportCfg CliLatexExportCfg;

// The LaTeX file `file` written as a PDF beside it, and the path of the PDF into `pdf_out`, sized for PATH_MAX_LEN. A
// `file` that is not whole is under `root`, or under the current folder where `root` is EMBED_NULL. An EMBED_NULL
// `file` takes the file of the view on display.
//
// A file that is open as a view gives its text as the view holds it. Any other file gives its text from the disk.
// 1, or 0 with why given
int cli_latex_export_file(const CliLatexExportCfg *args);
// The command `name` with its `count` `words` run for the tree at `root`, its first word the file. A notice gives the
// path of the PDF or why there is none, and `ran_out` takes 1 or 0 by it. 1 where `name` is the command
int cli_latex_export_command(const CliLatexExportCfg *args);
struct CliLatexExportCfg
{
    const char *root;
    const char *file;
    char *pdf_out;
    VerbaLinea *err_msg;
    const char *name;
    const char *const *words;
    unsigned int count;
    int *ran_out;
};

typedef struct
{
    int (*file)(const CliLatexExportCfg *args);
    int (*command)(const CliLatexExportCfg *args);
} CliLatexExportNs;
EMBED_TABLE_LAYOUT(CliLatexExportNs, file, command);
EMBED_TABLE_STORAGE CliLatexExportNs cli_latex_export EMBED_UNUSED = {
    .file = cli_latex_export_file,
    .command = cli_latex_export_command,
};

#endif
