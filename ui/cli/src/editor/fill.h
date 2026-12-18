// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fill.h: Fill Paragraph. The call writes the paragraph of documentation at a line again to a margin, with its words in
// as few lines as fit them.
//
// A paragraph is the lines around the line that share its comment's mark and its indent, up to a line of the mark
// alone. That is as `#`, `//`, `///` and `--` write a comment a line. In a Python docstring, it is the lines around it
// up to a blank line or the docstring's quotes. The opening quotes stay on the first line and the closing quotes on the
// last. In plain text, it is the lines around it up to a blank line.
//
// The call writes a block comment of documentation again whole. It fills each paragraph of its text, and lines up each
// run of its tags of one type, `@param` and the rest. The names, then the descriptions, start in one column. A
// description that runs past the margin goes on under its own first word (fill.c, fill_comment.c)
#ifndef FILL_H
#define FILL_H
#include "../../../../includes/text/edits.h"
#include "embed_dispatch_layout.h"

typedef struct CliFillCfg CliFillCfg;

struct CliFillCfg
{
    const char *text;
    unsigned long long size;
    unsigned int line;
    unsigned int width;
    VerbaLinea *written;
    CliTextEdit *edit;
    VerbaLinea *err_msg;
};

#endif
