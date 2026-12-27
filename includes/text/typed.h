// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// typed.h: the typed bytes of a box of the window: the Search pane's, the Git pane's, the prompt's and the database
// form's. They go in one movable cell, taken once at the box's max as the first byte comes. A copy reads them into the
// caller's buffer, and the cell goes back as the box closes (typed.c)
#ifndef TYPED_H
#define TYPED_H
#include "../base/pool/pool.h"
#include "embed_dispatch_layout.h"

typedef struct TypedCfg TypedCfg;

// The typed bytes: the cell that they are in with their end, EMBED_NULL while the reader typed none, and how many
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long length;
} Typed;

// `size` bytes of `text` put after the typed bytes, up to `max` bytes with their end. The call leaves out a control
// character and what follows it. It takes the cell once at `max` as the first byte comes. The cells are `owner`'s
void typed_put(const TypedCfg *args);
// the last character erased: its lead byte and the continuation bytes after it
void typed_erase(const TypedCfg *args);
// the cell given back, and the bytes none
void typed_release(const TypedCfg *args);
// the bytes of `typed_read`, or of `typed` where that is EMBED_NULL, copied with their end into `dst`, `capacity` at
// max. How many the call copied
unsigned long long typed_copy(const TypedCfg *args);

struct TypedCfg
{
    Typed *typed;
    const Typed *typed_read;
    const char *text;
    unsigned long long size;
    unsigned long long max;
    const CellOwner *owner;
    char *dst;
    unsigned long long capacity;
};

typedef struct
{
    void (*put)(const TypedCfg *args);
    void (*erase)(const TypedCfg *args);
    void (*release)(const TypedCfg *args);
    unsigned long long (*copy)(const TypedCfg *args);
} TypedNs;
EMBED_TABLE_LAYOUT(TypedNs, put, erase, release, copy);
EMBED_TABLE_STORAGE TypedNs text_typed EMBED_UNUSED = {
    .put = typed_put,
    .erase = typed_erase,
    .release = typed_release,
    .copy = typed_copy,
};

#endif
