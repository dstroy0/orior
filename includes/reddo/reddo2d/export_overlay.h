// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_overlay.h: what an export draws over the images of a pose. `Bones` draws each bone as the viewport does, in
// its color. `Others` draws the lines of each path, `boundingbox` and clip in the color of the attachment. Both are in
// the units of the skeleton, and grow with the scale of the export (export_overlay.c)
#ifndef REDDO2D_EXPORT_OVERLAY_H
#define REDDO2D_EXPORT_OVERLAY_H
#include "../../graphics/raster/raster.h"
#include "bake.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "pose.h"

typedef struct Reddo2dExportOverlayCfg Reddo2dExportOverlayCfg;

// 1 where `outline_read` is one of `Others`: a path, a `boundingbox` or a clip on show
int reddo2d_export_overlay_other(const Reddo2dExportOverlayCfg *args);
// The corners of the bone `bone` of `pose_read` in the world into `corners_out`, x and y of each. They are the origin,
// a side, the tip and the other side. A bone with no length has the four corners of its mark. The answer is 1, or 0 for
// a bone that does not show
int reddo2d_export_overlay_corners(const Reddo2dExportOverlayCfg *args);
// The bones of `pose_read` where `bones` is 1, and the `outlines` outlines at `outlines_read` where `others` is 1. They
// go over the premultiplied pixels of `raster` through the scale and the place of `view_read`. The cells come from
// `owner` on the temporary tier and go back before the call returns. The answer is REDDO2D_READ, or a refusal of the
// paint
unsigned int reddo2d_export_overlay_drawn(const Reddo2dExportOverlayCfg *args);

struct Reddo2dExportOverlayCfg
{
    const Reddo2dPose *pose_read;
    unsigned int bone;
    float *corners_out;
    const Reddo2dBakeOutline *outline_read;
    unsigned int bones;
    unsigned int others;
    const Reddo2dBakeOutline *outlines_read;
    unsigned int outlines;
    const float *places_read;
    const Reddo2dBakeView *view_read;
    Raster *raster;
    const CellOwner *owner;
};

typedef struct
{
    int (*other)(const Reddo2dExportOverlayCfg *args);
    int (*corners)(const Reddo2dExportOverlayCfg *args);
    unsigned int (*drawn)(const Reddo2dExportOverlayCfg *args);
} Reddo2dExportOverlayNs;
EMBED_TABLE_LAYOUT(Reddo2dExportOverlayNs, other, corners, drawn);
EMBED_TABLE_STORAGE Reddo2dExportOverlayNs reddo2d_export_overlay EMBED_UNUSED = {
    .other = reddo2d_export_overlay_other,
    .corners = reddo2d_export_overlay_corners,
    .drawn = reddo2d_export_overlay_drawn,
};

#endif
