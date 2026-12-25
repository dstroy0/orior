// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sheet_key.h: a key of the Dopesheet, as the editor keeps it
#ifndef R2D_SKELETON_SHEET_KEY_H
#define R2D_SKELETON_SHEET_KEY_H
#include "../../../includes/reddo/reddo2d/dopesheet.h"

// A key of the Dopesheet: its frame, its curve to the next key of its timeline, and the line of its statement from 1.
// Then 1 where the selection holds it, else 0, and the parts that it stands after its frame (dopesheet.h). Next,
// the line of the statement of its item, 0 for the draw order (dopesheet_row.h). Then its type, which gives its color
// (skeleton_key_type.h).
//
// `joins` is 1 for a key in the row of a timeline where a line goes to the next key of the row, and else 0
typedef struct
{
    unsigned int frame;
    unsigned int curve;
    unsigned int line;
    unsigned int selected;
    unsigned int part;
    unsigned int item;
    unsigned int type;
    unsigned int joins;
} R2dSkeletonSheetKey;

// the place of the key `key` as a count of frames
EMBED_INLINE float r2d_skeleton_key_frames(const R2dSkeletonSheetKey *key)
{
    // a frame of an animation is a few thousand at most, far inside the places of a float
    return (float)key->frame + ((float)key->part / (float)REDDO2D_DOPESHEET_PARTS);
}

#endif
