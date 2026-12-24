// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef SCHEDULE_H
#define SCHEDULE_H

// The stages of the `count` samples at `names` of the set `set`, written as JSON to the file `path`. The result is 1,
// or 0 with the reason printed
int schedule_program(const char *path, const char *set, char *const *names, unsigned int count);

#endif
