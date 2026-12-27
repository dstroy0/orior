// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kernel_blob.h: the kernel that the vendor's writer reads out of the container that the system accepted. It is the
// blob of a record of the run (kernel_blob.oracle.tsv). That is its head, then the encoding of each place as the
// container stores it, sixteen bytes a place
#ifndef KERNEL_BLOB_H
#define KERNEL_BLOB_H

#include "embed_types.h"

// the record's name the vendor's writer appends the kernel under
#define KERNEL_BLOB_NAME "kernel_blob"

// the probe place where the part's .ksc names none or names a place past the kernel
#define KERNEL_BLOB_PLACE_NONE 0xffffffffu

// the tuple place of the destination of a frame.load form, and of the register that a frame.store form stores
// (frame_relation.h). Then the register that the wide arrangement of the kernel loads the first word into. That is the
// low register of the pair
#define KERNEL_BLOB_LOAD_DESTINATION 2u

#define KERNEL_BLOB_STORE_REGISTER 1u

#define KERNEL_BLOB_WIDE_REGISTER 6u

// the kernel's head: its places, the registers a thread of it uses, the place the least opening begins at, and the
// probe place
typedef struct
{
    unsigned int places;
    unsigned int registers;
    unsigned int from;
    unsigned int place;
} KernelBlobHead;

EMBED_STATIC_ASSERT(EMBED_SIZEOF(KernelBlobHead) == 16u,
                    "KernelBlobHead must be the 16 bytes a kernel's blob opens with");

#endif
