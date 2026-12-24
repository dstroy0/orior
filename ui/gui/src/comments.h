// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comments.h: the Review tool's side pane table, the tree's review comments as the CLI keeps them
// (code/review_comments.h). A row goes for each file that has comments, with its name, its folder and its count of open
// comments. Under it goes a row for each of its comments, the open ones first, each in the order of its line. A
// comment's row has its body's first line, and its line's number at the right. A resolved comment's row is quieter.
//
// A press on a comment's row opens its file at the line where the comment sits. A press on a file's row opens the file.
// A comment's menu is the Review popup of the catalog, each row run with the comment's id. With no comments, the
// head says how to leave one (comments.c)
#ifndef GUI_WINDOW_COMMENTS_H
#define GUI_WINDOW_COMMENTS_H
#include "pane.h"

// the sizes in unscaled pixels: the head's row. Then the text sizes of the head, of a line's number and of a comment's
// body
#define GUI_COMMENTS_HEAD 20
#define GUI_COMMENTS_HEAD_SIZE 12u
#define GUI_COMMENTS_PLACE_SIZE 11u
#define GUI_COMMENTS_TEXT_SIZE 12u

// The Review tool's pane table
const GuiPaneTable *gui_comments_pane_table(void);

#endif
