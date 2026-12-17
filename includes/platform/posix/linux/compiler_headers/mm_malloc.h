// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mm_malloc.h: the header of the allocator of the intrinsics of x86, in place of the header of the compiler. The
// header of the compiler includes the C library, which no program of the platform links. No program calls _mm_malloc
// or _mm_free, and this header declares neither. A build on Linux puts its folder before the headers of the compiler
#ifndef PLATFORM_MM_MALLOC_H
#define PLATFORM_MM_MALLOC_H
#endif
