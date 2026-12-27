// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_number.h: the texts of the number fields of the skeleton editor, and the numbers in them. The calls hold no
// state (skeleton_number.c)
#ifndef R2D_SKELETON_NUMBER_H
#define R2D_SKELETON_NUMBER_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

// the bytes of the text of a number field
#define R2D_SKELETON_FIELD_BYTES 24u

// The act of a text with more than one number, as Spine 4.3 has it. Its steps are in a R2dSkeletonMath
#define R2D_SKELETON_NUMBER_MATH 'm'
// The bytes of a text with math at most, and its steps
#define R2D_SKELETON_MATH_BYTES 96u
#define R2D_SKELETON_MATH_STEPS R2D_SKELETON_MATH_BYTES
// the names of a bone that a text can have: boneLength and boneRotation
#define R2D_SKELETON_MATH_LENGTH 1u
#define R2D_SKELETON_MATH_ROTATION 2u

// A step of a text with math. It puts a number on the stack, or it works on the numbers on top of the stack
// (skeleton_number.c)
typedef struct
{
    unsigned int act;
    double number;
} R2dSkeletonMathStep;

// the steps of a text with math in their order, their count, and the bits of the names of a bone in the text
typedef struct
{
    R2dSkeletonMathStep step[R2D_SKELETON_MATH_STEPS];
    unsigned int count;
    unsigned int names;
} R2dSkeletonMath;

typedef struct R2dSkeletonNumberCfg R2dSkeletonNumberCfg;

// The `length` bytes at `text` as an act and a number, into `act_out` and `number_out`. The act is `+`, `*` or `/`
// where the text starts with one, else `=`. A number is a sign, digits, and a point with digits. 1, or 0 for another
// text and for a division by 0. A `=` can follow the act, and `-=` takes the number away.
//
// Where `math_out` is not EMBED_NULL, the text can also have several numbers with `+`, `-`, `*`, `/` and brackets.
// `value` or `v` is the number of the field. `boneLength` and `boneRotation` are those of the bone, where `names` has
// their bits. The functions are `random`, `clamp`, `min`, `max`, `abs`, `round`, `floor` and `ceil`.
//
// The act is then R2D_SKELETON_NUMBER_MATH, and `math_out` has the steps. An act and a `=` at the start work with the
// value of all the rest. An act alone goes on from the value of the field
int r2d_skeleton_number_read(const R2dSkeletonNumberCfg *args);
// The number `number` after the act `act` with the number `operand`. The act `=` puts the operand in its place. For
// R2D_SKELETON_NUMBER_MATH it is the value of the steps `math` with `length_f32` and `rotation` of the bone, and
// `number` itself where that value is not finite
float r2d_skeleton_number_acted(const R2dSkeletonNumberCfg *args);
// the same for the number `held` with the digits of a double
double r2d_skeleton_number_valued(const R2dSkeletonNumberCfg *args);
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
    unsigned int names;
    R2dSkeletonMath *math_out;
    const R2dSkeletonMath *math;
    float length_f32;
    float rotation;
    double held;
};

typedef struct
{
    int (*read)(const R2dSkeletonNumberCfg *args);
    float (*acted)(const R2dSkeletonNumberCfg *args);
    void (*put)(const R2dSkeletonNumberCfg *args);
    int (*whole)(const R2dSkeletonNumberCfg *args);
    int (*counted)(const R2dSkeletonNumberCfg *args);
    double (*valued)(const R2dSkeletonNumberCfg *args);
} R2dSkeletonNumberNs;
EMBED_TABLE_LAYOUT(R2dSkeletonNumberNs, read, acted, put, whole, counted, valued);
EMBED_TABLE_STORAGE R2dSkeletonNumberNs r2d_skeleton_number EMBED_UNUSED = {
    .read = r2d_skeleton_number_read,
    .acted = r2d_skeleton_number_acted,
    .put = r2d_skeleton_number_put,
    .whole = r2d_skeleton_number_whole,
    .counted = r2d_skeleton_number_counted,
    .valued = r2d_skeleton_number_valued,
};

#endif
