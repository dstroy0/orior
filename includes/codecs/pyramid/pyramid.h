// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pyramid.h: a level of an image pyramid made from the level above it on y and x, by one of a fixed set of rules. Each
// rule is exact integer arithmetic, rounded half up. A crystal of a level can then hold the level less the rule's
// level. Its reader makes the rule's level again from the level above it, bit for bit on every machine.
//
// The rules are those that pyramid writers use. The linear rule is bilinear at the centers of the level's pixels. It
// keeps the edge pixels. The area rule weighs each pixel of the level above by the overlap of its span with the level's
// pixel. The mean rule is the 2 x 2 mean of the level above, cut to the level's size. The ledger of the compression
// workbook records each one against an OME-Zarr store
#ifndef PYRAMID_H
#define PYRAMID_H

#ifdef __cplusplus
extern "C"
{
#endif

    // The rules, as a crystal's basis word names them (kcr.h). 0 names no rule. The values are part of the format
    typedef enum
    {
        PYRAMID_RULE_NONE = 0,
        PYRAMID_RULE_LINEAR = 1,
        PYRAMID_RULE_AREA = 2,
        PYRAMID_RULE_MEAN = 3,
        PYRAMID_RULE_LAST = 3
    } PyramidRule;

    // One level made from the level above. Each holds `planes` planes, each plane in rows with x the fastest. The
    // level is at most the size of the level above on each axis
    typedef struct
    {
        const unsigned short *above; // [BORROWS] planes x above_rows x above_columns values.
        unsigned long long planes;
        unsigned long long above_rows;
        unsigned long long above_columns;
        unsigned long long rows;
        unsigned long long columns;
        unsigned int rule;   // a PyramidRule other than PYRAMID_RULE_NONE.
        unsigned short *out; // planes x rows x columns values.
    } PyramidLevel;

    // 1 where the rule takes the sizes, and the out holds its level. 0 where a size is 0 or the rule is not one of the
    // set. It is 0 also where the level is larger than the level above on an axis, or a pixel's weights pass 2^47.
    // The mean rule also needs the level above to be at least twice the level on each axis
    int pyramid_level_made(const PyramidLevel *level);

#ifdef __cplusplus
}
#endif

#endif
