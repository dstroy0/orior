// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// aseprite.h: the import of a sprite of Aseprite, the files `.aseprite` and `.ase`. The import reads each record of the
// file and tests each number of it before its use. A damaged file is a refusal with the place of its byte, as a
// binary file has no line (aseprite.c)
#ifndef REDDO2D_ASEPRITE_H
#define REDDO2D_ASEPRITE_H
#include "art_pack.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dAsepriteCfg Reddo2dAsepriteCfg;

// The `length` bytes at `bytes` of a file of Aseprite read, with each record tested. Each frame draws as the export of
// a sheet draws it, and goes on a page of an atlas. Each page goes to `page_put` with `context` (art_pack.h). A tilemap
// layer does not draw.
//
// The call takes its cells from `owner` and gives them back before it returns. The place of the byte of a refusal goes
// into `at_out`, 0 where the refusal has none. The answer is REDDO2D_READ, a refusal of `page_put`, or one of these:
// - REDDO2D_MARKUP for bytes that are not a file of Aseprite, and for a color depth that Aseprite does not have.
// - REDDO2D_UNREAD for a frame, a chunk, a count or a text that passes the end of the part that holds it. It is also
//   for an image whose data does not read or has another count of bytes than its size.
// - REDDO2D_NAME_UNKNOWN for a cel or a tag that names a layer, a frame or a cel that is not there.
// - REDDO2D_RANGE for a sprite with a side of 0, and REDDO2D_TOO_LARGE for a frame past a page.
// - REDDO2D_NO_CELL where the pool has no cell for the tables, for the draw or for a page.
unsigned int reddo2d_aseprite_imported(const Reddo2dAsepriteCfg *args);

struct Reddo2dAsepriteCfg
{
    const unsigned char *bytes;
    unsigned int length;
    Reddo2dArtPagePut page_put;
    void *context;
    const CellOwner *owner;
    unsigned int *at_out;
};

typedef struct
{
    unsigned int (*imported)(const Reddo2dAsepriteCfg *args);
} Reddo2dAsepriteNs;
EMBED_TABLE_LAYOUT(Reddo2dAsepriteNs, imported);
EMBED_TABLE_STORAGE Reddo2dAsepriteNs reddo2d_aseprite EMBED_UNUSED = {
    .imported = reddo2d_aseprite_imported,
};

#endif
