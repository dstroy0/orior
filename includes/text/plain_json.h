// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plain_json.h: JSON with comments made plain JSON (plain_json.c)
#ifndef PLAIN_JSON_H
#define PLAIN_JSON_H
#include "embed_dispatch_layout.h"
#include "verba_scribo/verba_linea.h"

// the `size` bytes of `text`, and the line that takes the plain JSON
typedef struct
{
    const char *text;
    unsigned long long size;
    VerbaLinea *plain;
} TextPlainJsonCfg;

// JSON with comments, and with a comma after the last item, as VS Code's files write it, made plain JSON into `plain`.
// The code takes out each comment outside a string, and each comma before a closing bracket
void text_plain_json(const TextPlainJsonCfg *args);
#endif
