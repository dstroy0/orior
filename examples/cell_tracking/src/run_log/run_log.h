// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef RUN_LOG_H
#define RUN_LOG_H

#include "../../../../includes/platform/platform.h"
#include "track.h"

// the path of the log in place of the default one, EMBED_NULL for the default
void log_path_set(const char *path);

// the rules of the run written as one line, which the log keeps: the line
const char *log_rules_set(const TreeRules *rules);

PlatformFile *log_open(void);

void log_when(char *when, embed_word capacity);

const char *log_rules(void);

#endif
