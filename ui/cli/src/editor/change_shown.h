// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// change_shown.h: the change of a text that is on display in the change peek. The commands and the presses choose it,
// and the peek draws it (change_shown.c)
#ifndef CHANGE_SHOWN_H
#define CHANGE_SHOWN_H
#include "document_changes.h"

// The change on display: the key of its text, and its place among the changes of the text, CLI_CHANGE_NONE for none.
// Then the millisecond that it came on display
typedef struct
{
    char key[NAME_MAX_LEN];
    unsigned int at;
    unsigned long long shown_ms;
} CliChangeShown;

// the change on display now
const CliChangeShown *cli_change_shown(void);
// The change on display read off the store into `change`, and the count of the changes into `count`. 1, or 0 where none
// is on display. A change that the store no longer has closes
int cli_change_shown_read(CliChange *change, unsigned int *count);
// the change that the line `line` of the text `key` is in, put on display. 1, or 0 where the line is in none
int cli_change_shown_at(const char *key, unsigned long long line);
// The change `by` changes on from the one on display, put on display, with its first marked line into `line_out`. Where
// the text `key` has none on display, the step goes from the line `line`. The ends wrap. 1, or 0 where the text has no
// change
int cli_change_shown_step(const char *key, unsigned long long line, int by, unsigned long long *line_out);
// no change on display
void cli_change_shown_close(void);
// The older lines of the change on display put back into the view `key` as one step, and the change then closes. 1, or
// 0 with why into `err_msg`
int cli_change_shown_revert(const char *key, VerbaLinea *err_msg);

#endif
