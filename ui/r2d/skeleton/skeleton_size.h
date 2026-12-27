// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_size.h: the settings of the skeleton editor that are numbers, as Spine names them. Each has its range and
// the value that it starts with. Preferences sets them, and the views take them (skeleton_size.c)
#ifndef R2D_SKELETON_SIZE_H
#define R2D_SKELETON_SIZE_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

// The settings, the first two in unscaled pixels. The first is the height of a row of the Dopesheet and of the Graph.
// The second is the way that a depth of the tree steps in. The third is the size of the bones in the viewport, in
// percent.
//
// The fourth is the size of the checkers of the viewport. The fifth is Smoothing, a step of raster_smooth.h. The sixth
// is Automatic backup, the minutes between two backups (r2d_backup.h), 0 for off. The seventh is Default timeline FPS,
// the frames a second of a new skeleton. The eighth is Editor frame rate, the frames a second that r2d draws at most,
// 0 for each refresh of the display.
//
// The last five are choices. Toolbar position is the place of the main toolbar in its row, left, center or right.
// Toolbar text labels are automatic, shown or hidden. Default curve is the curve of a new key: linear, stepped, bezier,
// or the one that the curve buttons of the Graph gave last.
//
// Sync mode is the view that the other one follows while Sync is on. Only pinned skins, 0 or 1, is the part of Show all
// skin attachments that leaves the other skins out. Then the count of the settings
#define R2D_SKELETON_SIZE_ROW 0u
#define R2D_SKELETON_SIZE_INDENT 1u
#define R2D_SKELETON_SIZE_BONE 2u
#define R2D_SKELETON_SIZE_CHECKERS 3u
#define R2D_SKELETON_SIZE_SMOOTHING 4u
#define R2D_SKELETON_SIZE_BACKUP 5u
#define R2D_SKELETON_SIZE_FPS 6u
#define R2D_SKELETON_SIZE_RATE 7u
#define R2D_SKELETON_SIZE_TOOLBAR 8u
#define R2D_SKELETON_SIZE_LABELS 9u
#define R2D_SKELETON_SIZE_CURVE 10u
#define R2D_SKELETON_SIZE_SYNC 11u
#define R2D_SKELETON_SIZE_PINNED 12u
#define R2D_SKELETON_SIZES 13u

// the words of Sync mode: the Dopesheet follows the curves of the Graph, or the Graph the keys of the Dopesheet
#define R2D_SKELETON_SYNC_GRAPH 0u
#define R2D_SKELETON_SYNC_SHEET 1u

// the word of Default curve after those of REDDO2D_CURVE_*: the curve that a button gave last
#define R2D_SKELETON_CURVE_LAST 3u

// the words of the text labels of the main toolbar: hidden where the toolbar does not fit with them, shown, or hidden
#define R2D_SKELETON_LABELS_AUTOMATIC 0u
#define R2D_SKELETON_LABELS_SHOWN 1u
#define R2D_SKELETON_LABELS_HIDDEN 2u

// the least and the greatest value of a setting, and the value that it starts with
typedef struct
{
    unsigned int least;
    unsigned int most;
    unsigned int first;
} R2dSkeletonSizeRange;

typedef struct
{
    unsigned int at;
    unsigned int value;
} R2dSkeletonSizeCfg;

// the value of the setting `at` now, 0 past the last setting
unsigned int r2d_skeleton_size_value(const R2dSkeletonSizeCfg *args);
// the setting `at` set to `value`, or to the end of its range that `value` is past
void r2d_skeleton_size_put(const R2dSkeletonSizeCfg *args);
// the range of the setting `at`, all 0 past the last setting
R2dSkeletonSizeRange r2d_skeleton_size_range(const R2dSkeletonSizeCfg *args);

typedef struct
{
    unsigned int (*value)(const R2dSkeletonSizeCfg *args);
    void (*put)(const R2dSkeletonSizeCfg *args);
    R2dSkeletonSizeRange (*range)(const R2dSkeletonSizeCfg *args);
} R2dSkeletonSizeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSizeNs, value, put, range);
EMBED_TABLE_STORAGE R2dSkeletonSizeNs r2d_skeleton_size EMBED_UNUSED = {
    .value = r2d_skeleton_size_value,
    .put = r2d_skeleton_size_put,
    .range = r2d_skeleton_size_range,
};

#endif
