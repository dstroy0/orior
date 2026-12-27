// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kernel_head.h: the head of the kernel blob, the encoding of a place of a kernel, and a path beside the machine file.
// No call here keeps state (kernel_head.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_KERNEL_HEAD_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_KERNEL_HEAD_H
#include "khw_learn_internal.h"

// The head of the kernel blob at `kernel`, `size` bytes, into `head`. The return is 1. It is 0 where the blob is short
// of its places. It is 0 also where the head gives no place, more than KHW_PLACES of them, no register, or an opening
// past them
int khw_kernel_head_read(const unsigned char *kernel, unsigned long long size, KernelBlobHead *head);
// The probe place that `head` names, among the places from the opening on. Where the head names none there, it is the
// count of those places
unsigned int khw_kernel_head_probe(const KernelBlobHead *head);
// the encoding of the place `place` of the kernel at `text`, into `low` and `high`
void khw_place_read(const unsigned char *text, unsigned int place, unsigned long long *low, unsigned long long *high);
// The path of the machine file `machine_path` with `extension` in place of its `.khw`, into `path` of `room` bytes. A
// path with no `.khw` at its end takes `extension` after it
void khw_path_beside(const char *machine_path, const char *extension, char *path, embed_word room);

#endif
