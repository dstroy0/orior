// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef RUN_LOG_H
#define RUN_LOG_H

#include "../../../../includes/platform/platform.h"
#include "track.h"

extern const char *g_log_path;

extern char g_rules_line[256];

void rules_line(const TreeRules *rules, char *line, size_t capacity);

PlatformFile *log_open(void);

void log_when(char *when, size_t capacity);

const char *log_rules(void);

#endif
