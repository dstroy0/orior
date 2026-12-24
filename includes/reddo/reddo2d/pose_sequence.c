// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_sequence.c: the image that a sequence shows some time after its key, as SequenceTimeline of Spine gives it. The
// index goes on from the index of the key, one for each delay. The mode then gives the image of the index.
//
// The images of a pingpong go there and back. The two at the ends show one time each. Thus its index goes around
// through twice the count of the images less two
#include "pose_internal.h"

// The part of an image that goes on its count of steps, as Spine adds it, and the steps of a sequence at most
#define SEQUENCE_ROUND 0.0001
#define SEQUENCE_STEPS 1000000000.0

unsigned int reddo2d_pose_sequence_index(const Reddo2dSequenceCfg *args)
{
    // the read holds the mode below 7, and the index of a key as a whole number of a few digits
    const unsigned int mode = (unsigned int)args->amounts_read[REDDO2D_SEQUENCE_MODE];
    const unsigned int first = (unsigned int)args->amounts_read[REDDO2D_SEQUENCE_INDEX];
    const double delay = args->amounts_read[REDDO2D_SEQUENCE_DELAY];
    const unsigned int last = args->images - 1u;
    // the small part keeps the image of a time that a division leaves just before it
    const double steps = (mode != REDDO2D_SEQUENCE_HOLD) ? ((args->passed / delay) + SEQUENCE_ROUND) : 0.0;
    // the bound comes first, and the sum with the first image lies inside an unsigned int
    const unsigned int index = first + (unsigned int)((steps < SEQUENCE_STEPS) ? steps : SEQUENCE_STEPS);
    switch (mode)
    {
    case REDDO2D_SEQUENCE_LOOP:
    case REDDO2D_SEQUENCE_LOOP_REVERSE:
        return index % args->images;
    case REDDO2D_SEQUENCE_PINGPONG:
    case REDDO2D_SEQUENCE_PINGPONG_REVERSE:
        // one image has no way back
        return index % ((last == 0u) ? 1u : (2u * last));
    default:
        // a hold has no step, and a sequence that plays once stays at its last index
        return (index < last) ? index : last;
    }
}

unsigned int reddo2d_pose_sequence_image(const Reddo2dSequenceCfg *args)
{
    // the read holds the mode below 7
    const unsigned int mode = (unsigned int)args->amounts_read[REDDO2D_SEQUENCE_MODE];
    const unsigned int last = args->images - 1u;
    const unsigned int index = reddo2d_pose_sequence_index(args);
    const unsigned int around = (last == 0u) ? 1u : (2u * last);
    const unsigned int swung = (index + ((mode == REDDO2D_SEQUENCE_PINGPONG_REVERSE) ? last : 0u)) % around;
    switch (mode)
    {
    case REDDO2D_SEQUENCE_PINGPONG:
    case REDDO2D_SEQUENCE_PINGPONG_REVERSE:
        return (swung > last) ? (around - swung) : swung;
    case REDDO2D_SEQUENCE_ONCE_REVERSE:
    case REDDO2D_SEQUENCE_LOOP_REVERSE:
        return last - index;
    default:
        return index;
    }
}
