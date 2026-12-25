// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings.h: the one aligned block that every ring of the process puts its bytes in. A ring's record is its module's,
// settled by the linker. Its bytes are a part of this block, each part on a RINGS_ALIGN boundary, with the size
// that the module's own counts give. Nothing of a ring comes from the shared cells. Thus no ring punches a hole in the
// persistent tier (rings.c)
#ifndef RINGS_H
#define RINGS_H
#include "../../base/rings/rings_calls.h"
#include "embed_dispatch_layout.h"

typedef struct RingsPartCfg RingsPartCfg;

// the bytes of part `part`, where they lie in the block
unsigned char *rings_part(const RingsPartCfg *args);
// how many bytes the part has
unsigned long long rings_bytes(const RingsPartCfg *args);
// every ring record that holds its places by pointer, set over its part as the pool begins, before any thread takes a
// ticket
void rings_positioned(void);

struct RingsPartCfg
{
    unsigned int part;
};

typedef struct
{
    unsigned char *(*part)(const RingsPartCfg *args);
    unsigned long long (*bytes)(const RingsPartCfg *args);
    void (*positioned)(void);
} RingsNs;
EMBED_TABLE_LAYOUT(RingsNs, part, bytes, positioned);
EMBED_TABLE_STORAGE RingsNs command_line_rings EMBED_UNUSED = {
    .part = rings_part,
    .bytes = rings_bytes,
    .positioned = rings_positioned,
};

#endif
