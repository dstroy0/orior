// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_number.h: the texts of the number fields of the skeleton editor, and the numbers in them. The calls hold no
// state (skeleton_number.c)
#ifndef R2D_SKELETON_NUMBER_H
#define R2D_SKELETON_NUMBER_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

// the bytes of the text of a number field
#define R2D_SKELETON_FIELD_BYTES 24u

typedef struct R2dSkeletonNumberCfg R2dSkeletonNumberCfg;

// The `length` bytes at `text` as an act and a number, into `act_out` and `number_out`. The act is `+`, `*` or `/`
// where the text starts with one, else `=`. A number is a sign, digits, and a point with digits. 1, or 0 for another
// text and for a division by 0
int r2d_skeleton_number_read(const R2dSkeletonNumberCfg *args);
// the number `number` after the act `act` with the number `operand`. The act `=` puts the operand in its place
float r2d_skeleton_number_acted(const R2dSkeletonNumberCfg *args);
// The number `number` rounded to one part of `places`, as text into `text_out` of R2D_SKELETON_FIELD_BYTES bytes
void r2d_skeleton_number_put(const R2dSkeletonNumberCfg *args);
// The `length` digits at `text`, with a sign before them or none, as a whole number into `whole_out`. 1, or 0 for
// another text and for more than 18 digits. A float does not hold each integer, and thus this read takes no float
int r2d_skeleton_number_whole(const R2dSkeletonNumberCfg *args);
// the `length` digits at `text`, nine at most, as a number into `count_out`. 1, or 0 for another text
int r2d_skeleton_number_counted(const R2dSkeletonNumberCfg *args);

struct R2dSkeletonNumberCfg
{
    const char *text;
    unsigned long long length;
    char act;
    float number;
    float operand;
    double places;
    char *text_out;
    char *act_out;
    float *number_out;
    double *whole_out;
    unsigned int *count_out;
};

typedef struct
{
    int (*read)(const R2dSkeletonNumberCfg *args);
    float (*acted)(const R2dSkeletonNumberCfg *args);
    void (*put)(const R2dSkeletonNumberCfg *args);
    int (*whole)(const R2dSkeletonNumberCfg *args);
    int (*counted)(const R2dSkeletonNumberCfg *args);
} R2dSkeletonNumberNs;
EMBED_TABLE_LAYOUT(R2dSkeletonNumberNs, read, acted, put, whole, counted);
EMBED_TABLE_STORAGE R2dSkeletonNumberNs r2d_skeleton_number EMBED_UNUSED = {
    .read = r2d_skeleton_number_read,
    .acted = r2d_skeleton_number_acted,
    .put = r2d_skeleton_number_put,
    .whole = r2d_skeleton_number_whole,
    .counted = r2d_skeleton_number_counted,
};

#endif
