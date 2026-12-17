// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings.h: the one aligned block that every ring of the process puts its bytes in. A ring's record is its module's,
// settled by the linker. Its bytes are a part of this block, each part on a CLI_RINGS_ALIGN boundary, with the size
// that the module's own counts give. Nothing of a ring comes from the shared cells. Thus no ring punches a hole in the
// persistent tier (rings.c)
#ifndef CLI_RINGS_H
#define CLI_RINGS_H
#include "../../../../includes/rings/rings_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CliRingsPartCfg CliRingsPartCfg;

// the bytes of part `part`, where they lie in the block
unsigned char *cli_rings_part(const CliRingsPartCfg *args);
// how many bytes the part has
unsigned long long cli_rings_bytes(const CliRingsPartCfg *args);
// every ring record that holds its places by pointer, set over its part as the pool begins, before any thread takes a
// ticket
void cli_rings_positioned(void);

struct CliRingsPartCfg
{
    unsigned int part;
};

typedef struct
{
    unsigned char *(*part)(const CliRingsPartCfg *args);
    unsigned long long (*bytes)(const CliRingsPartCfg *args);
    void (*positioned)(void);
} CliRingsNs;
EMBED_TABLE_LAYOUT(CliRingsNs, part, bytes, positioned);
EMBED_TABLE_STORAGE CliRingsNs cli_rings EMBED_UNUSED = {
    .part = cli_rings_part,
    .bytes = cli_rings_bytes,
    .positioned = cli_rings_positioned,
};

#endif
