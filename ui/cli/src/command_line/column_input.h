// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// column_input.h: an input of a view as the block of Column Selection Mode takes it (column_input.c)
#ifndef CLI_COLUMN_INPUT_H
#define CLI_COLUMN_INPUT_H
#include "../../../../includes/develop/editor/view.h"

// The input `input` taken by the block of the view `key`, a selection across lines while Column Selection Mode is on.
// Text typed goes over the span of each line, with spaces before it on a line shorter than the left of the block.
// Backspace and Delete take the spans, or one unit before or after a block of no width. Copy and Cut take the spans
// into the clipboard.
//
// The edits go in as one step, and the block then stands after the text typed. 1 where the block took the input
int cli_column_input(const char *key, const ViewInput *input);

#endif
