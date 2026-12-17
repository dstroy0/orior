// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_safe_internal.h: what the modules of the gate share. They are its includes, the stall and wait shifts, and the
// bounds of the sections and the register fields. Also the gated and admitted encodings, and the functions one module
// reads from another (cubin_safe.h).
#ifndef CUBIN_SAFE_INTERNAL_H
#define CUBIN_SAFE_INTERNAL_H

#include "../cubin_safe.h"

#include "../cubin_write.h"
#include "../sass_assemble.h"

// the four bits of the stall and the six of the wait, counted from the high word's first bit
#define CUBIN_STALL_SHIFT (SASS_STALL_FIRST - 64u)

#define CUBIN_WAIT_SHIFT (SASS_WAIT_FIRST - 64u)

// the max code sections that the check reads for one image: a kernel and the functions that it calls
#define CUBIN_SAFE_SECTIONS 64u

// where a register sits in an instruction, read whole however much of it a run covered. It is the first bit of each of
// the four fixed eight-bit register fields (sass_assemble.h), and the width of one. Then RZ, the zero register that
// every kernel allots, whatever count it allots
#define CUBIN_REGISTER_FIELDS 4u

#define CUBIN_REGISTER_WIDTH 8u

#define CUBIN_REGISTER_ZERO 255u

// the verdict of the vendor, the gated list that the cross writes. It is the longest line read, the room for the
// faults that a pass adds, and the bits kept of the high word. The own bits of the scheduler stay out, because whatever
// reaches the part sets them.
//
// The list holds as many encodings as the file names. Its size follows its input, with no ceiling of its own. A
// ceiling short of the file would block nothing of the rest, and let it reach the part. A process launches nothing
// after a fault. Thus a pass adds one fault to the list. A fault past the room unloads the verdict and blocks every
// code
#define CUBIN_SAFE_GATED_LINE 1024u

#define CUBIN_SAFE_GATED_ADDED 8u

#define CUBIN_SAFE_SCHED_MASK_HIGH 0x000001ffffffffffULL

// the vendor's instruction set rule 13 reads, read by cubin_safe_tables_read (constant.c)
const struct TablesSetTag *cubin_safe_tables(void);

// 1 where the instruction set of the vendor reads the encoding `low` and `high` as a class. Its name must be that of an
// operation that transfers control or waits, EXIT apart. That holds whatever name the form of the machine file gives it
// (rules 2 and 3, class.c)
int cubin_class_control_or_wait(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high);

// 1 where the instruction set of the vendor reads the encoding `low` and `high` as a class that names it illegal. That
// is by one of its conditions on the registers, out of range or misaligned for its width. It is the own pipe of the
// vendor, read before the part, apart from what the part answers (rule 14, class.c)
int cubin_class_illegal(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high);

#endif
