// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// typed.h: the typed bytes of a box of the window: the Search pane's, the Git pane's, the prompt's and the database
// form's. They go in one movable cell, taken once at the box's max as the first byte comes. A copy reads them into the
// caller's buffer, and the cell goes back as the box closes (typed.c)
#ifndef TYPED_H
#define TYPED_H
#include "../../../../includes/pool/pool.h"
#include "embed_dispatch_layout.h"

typedef struct CliTypedCfg CliTypedCfg;

// The typed bytes: the cell that they are in with their end, NULL while the reader typed none, and how many
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long length;
} CliTyped;

// `size` bytes of `text` put after the typed bytes, up to `max` bytes with their end. The call leaves out a control
// character and what follows it. It takes the cell once at `max` as the first byte comes. The cells are `owner`'s
void cli_typed_put(const CliTypedCfg *args);
// the last character erased: its lead byte and the continuation bytes after it
void cli_typed_erase(const CliTypedCfg *args);
// the cell given back, and the bytes none
void cli_typed_release(const CliTypedCfg *args);
// the bytes of `typed_read`, or of `typed` where that is NULL, copied with their end into `dst`, `capacity` at max. How
// many the call copied
unsigned long long cli_typed_copy(const CliTypedCfg *args);

struct CliTypedCfg
{
    CliTyped *typed;
    const CliTyped *typed_read;
    const char *text;
    unsigned long long size;
    unsigned long long max;
    const CellOwner *owner;
    char *dst;
    unsigned long long capacity;
};

typedef struct
{
    void (*put)(const CliTypedCfg *args);
    void (*erase)(const CliTypedCfg *args);
    void (*release)(const CliTypedCfg *args);
    unsigned long long (*copy)(const CliTypedCfg *args);
} CliTypedNs;
EMBED_TABLE_LAYOUT(CliTypedNs, put, erase, release, copy);
EMBED_TABLE_STORAGE CliTypedNs cli_typed EMBED_UNUSED = {
    .put = cli_typed_put,
    .erase = cli_typed_erase,
    .release = cli_typed_release,
    .copy = cli_typed_copy,
};

#endif
