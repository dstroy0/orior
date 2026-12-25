// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_cubin_write_calls.h: the part of cubin_write.h that the platform and the shared headers under includes/
// use. The engine includes it too
#ifndef TRANSPILER_CUBIN_WRITE_CALLS_H
#define TRANSPILER_CUBIN_WRITE_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

    // the container that a system accepted, read from the container rows of its layout at `path`. Its bytes go into
    // `pattern`, which has room for `room`. The kernel where it enters goes into `kernel`, which has room for
    // `kernel_room`. The return is the bytes read. It is 0, with the reason printed, where the file has no such rows, a
    // row is not hex, or the bytes do not fit
    unsigned long long cubin_pattern_read(const char *path, unsigned char *pattern, unsigned long long room,
                                          char *kernel, unsigned int kernel_room);

    // where every exit of `kernel` lies in its code, in bytes, as the cubin itself records them in the own info section
    // of the kernel. They go into `exits`, which has room for `room` of them, and the return is the count found. It is
    // 0 where the pattern holds no such kernel, or its info carries no exit. The call reads the own record of the
    // cubin, and names no instruction to find one
    unsigned int cubin_exits_read(const unsigned char *pattern, unsigned long long pattern_size, const char *kernel,
                                  unsigned int *exits, unsigned int room);

    // how many registers a thread of `kernel` uses in `pattern`, which is `pattern_size` bytes. Its code section
    // carries the count in the top byte of its info. It is 0 where the pattern holds no such kernel, or a table, a
    // section or a name lies past its end
    unsigned int cubin_registers_read(const unsigned char *pattern, unsigned long long pattern_size,
                                      const char *kernel);

    // every code section of `cubin`, which is `size` bytes, each a section named .text.<function>. The offset of each
    // goes through `offsets` and its length through `sizes`, which have room for `room`. The return is the count found.
    // It is 0 where there is none or more than `room`, or where a header, a name or a section lies past the cubin end
    unsigned int cubin_code_sections(const unsigned char *cubin, unsigned long long size, unsigned long long *offsets,
                                     unsigned long long *sizes, unsigned int room);

#ifdef __cplusplus
}
#endif

#endif
