// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// review.h: a change reviewed by its structure: the declarations it touches, across its files, and not file by file. A
// change is the tree's against its last commit, or a commit's against its first parent, with who made the commit.
//
// Each declaration that a change adds, takes out or changes is a piece of the review. The piece holds its text as it
// was and as it is. A declaration's text runs from its line to the line before the next declaration, with its blank
// lines at the end left off.
//
// A declaration taken out of a place and put in at another counts as one piece that moved. That holds in the same file
// or another, by its name and its type, with the max of its lines kept. The pieces that call one another are together,
// each caller before what it calls. The call names apart a file whose language it does not read, or whose lines
// outside its declarations changed (review.c, review_compare.c, review_text.c)
#ifndef REVIEW_H
#define REVIEW_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliReviewPathsCfg CliReviewPathsCfg;
typedef struct CliReviewCfg CliReviewCfg;

// the change of the tree `root` against its last commit, or of commit `commit` against its first parent where the
// caller gives it. The call reviews it by its structure and writes it as `{"pieces": [{"path", "name", "type", "how",
// "from", "line", "was", "now", "calls"}], "groups", "other", "by", "subject"}`. 1, or 0 with why given
struct CliReviewPathsCfg
{
    VerbaLinea *out;
    const char *const *paths;
    const char *const *was;
    const char *const *now;
    unsigned int count;
};

struct CliReviewCfg
{
    const char *root;
    const char *commit;
    VerbaLinea *out;
    VerbaLinea *err_msg;
};

#endif
