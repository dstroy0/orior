// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_frames.h: the frames of an export of PNG files with Pack, which go into a texture atlas in place of files. A
// physics constraint makes each pose from the one before it, and the packer draws each image more than once. Thus each
// frame draws once, and its pixels stay in the pool as a deflate stream until the pack (export_frames.c)
#ifndef REDDO2D_EXPORT_FRAMES_H
#define REDDO2D_EXPORT_FRAMES_H
#include "../../platform/platform.h"
#include "atlas_pack.h"

typedef struct ExportFramesCfg ExportFramesCfg;

// The frames: the image of each for the atlas, the place and the bytes of its stream, their count and their room. Then
// come the text of the streams, and the owner of the cells
typedef struct
{
    Reddo2dAtlasImage *images;
    unsigned long long (*streams)[2];
    unsigned int count;
    unsigned int room;
    PlatformText text;
    const CellOwner *owner;
} ExportFrames;

// `frames` begun with room for `count` frames. The answer is REDDO2D_READ or REDDO2D_NO_CELL
unsigned int export_frames_begun(const ExportFramesCfg *args);
// The frame `raster`, whose colors carry their alpha, put after the others with the name `name`. Where `indexed` is 1,
// the number after the last `_` of the name is its index. `out` of `bytes` bytes is the room for the stream. The answer
// is REDDO2D_READ, REDDO2D_TEXT_LONG, REDDO2D_TABLE_FULL, REDDO2D_TOO_LARGE or REDDO2D_NO_CELL
unsigned int export_frames_put(const ExportFramesCfg *args);
// The frames packed by the settings `packer_read` into the atlas `name` in the folder `folder`, with the answer of the
// pack (atlas_pack.h)
unsigned int export_frames_packed(const ExportFramesCfg *args);
// the cells of `frames` given back
void export_frames_ended(const ExportFramesCfg *args);

struct ExportFramesCfg
{
    ExportFrames *frames;
    unsigned int count;
    const Raster *raster;
    const char *name;
    unsigned int indexed;
    unsigned char *out;
    unsigned long long bytes;
    const Reddo2dPackSettings *packer_read;
    const char *folder;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*begun)(const ExportFramesCfg *args);
    unsigned int (*put)(const ExportFramesCfg *args);
    unsigned int (*packed)(const ExportFramesCfg *args);
    void (*ended)(const ExportFramesCfg *args);
} ExportFramesNs;
EMBED_TABLE_LAYOUT(ExportFramesNs, begun, put, packed, ended);
EMBED_TABLE_STORAGE ExportFramesNs reddo2d_export_frames EMBED_UNUSED = {
    .begun = export_frames_begun,
    .put = export_frames_put,
    .packed = export_frames_packed,
    .ended = export_frames_ended,
};

#endif
