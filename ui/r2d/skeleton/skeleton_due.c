// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_due.c: the queue of the transitions that a call makes due
#include "skeleton_due.h"

int skeleton_due_put(SkeletonDue *queue, unsigned int due)
{
    if (queue->count >= SKELETON_DUE_ROOM)
    {
        return 0;
    }
    queue->due[queue->count] = due;
    queue->count += 1u;
    return 1;
}
