// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export.h: the export of a skeleton, as Export of Spine gives it. The data export writes the JSON or the binary of
// Spine (spine_write.h). With Pack, it also writes an atlas of the images that the attachments use, and its pages.
//
// The export changes nothing in the text of the skeleton. It makes the data in the pool first, and only then writes a
// file. Thus a refusal of the skeleton leaves no file (export.c, export_pack.c)
#ifndef REDDO2D_EXPORT_H
#define REDDO2D_EXPORT_H
#include "sheet.h"

typedef struct Reddo2dExportCfg Reddo2dExportCfg;

// the forms of the data export: the JSON of Spine, and its binary
#define REDDO2D_EXPORT_JSON 0u
#define REDDO2D_EXPORT_BINARY 1u

// The skeleton of the `length` bytes at `text` exported into the folder `out`, which is there. The file is
// `<skeleton>.json` for REDDO2D_EXPORT_JSON, and `<skeleton>.skel` for REDDO2D_EXPORT_BINARY. The art comes from the
// folder `folder`. Where `clean` is 1, Clean Up goes over the animations of the export first (dopesheet.h).
//
// A region with no `width` or no `height` takes that of its image, as Spine needs both. A group of the art has the size
// of its covered pixels. Where `pack` is 1, the images of the attachments go on the pages `<skeleton>.png`,
// `<skeleton>2.png` and so on, with `<skeleton>.atlas` beside them. The colors of a page carry their alpha.
//
// Spine has no inline shapes. With `pack` at 1, a region of them goes out as a region of an image, with one pixel for
// each unit. The name of the image is the skin, the `slot` and the name of the attachment. With no Pack, such a region
// is a refusal at its line.
//
// The cells come from `owner` on the temporary tier and the movable tier, and go back before the call returns. The
// answer is REDDO2D_READ, or a refusal of the read, of the art or of the writer of Spine. It is REDDO2D_UNWRITTEN for a
// file that does not write. Its line goes into `line_out` and its step into `step_out`. The caller gives the refusal
// its text through `sheet` (reddo2d_sheet.refusal_put)
unsigned int reddo2d_export_data(const Reddo2dExportCfg *args);

struct Reddo2dExportCfg
{
    const char *text;
    unsigned int length;
    const char *folder;
    const char *out;
    unsigned int form;
    unsigned int clean;
    unsigned int pack;
    Reddo2dSheet *sheet;
    const CellOwner *owner;
    unsigned int *line_out;
    unsigned int *step_out;
};

typedef struct
{
    unsigned int (*data)(const Reddo2dExportCfg *args);
} Reddo2dExportNs;
EMBED_TABLE_LAYOUT(Reddo2dExportNs, data);
EMBED_TABLE_STORAGE Reddo2dExportNs reddo2d_export EMBED_UNUSED = {
    .data = reddo2d_export_data,
};

#endif
