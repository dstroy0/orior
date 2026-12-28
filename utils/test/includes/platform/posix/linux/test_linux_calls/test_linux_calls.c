// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_calls.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/platform/posix/linux/linux_calls.c
#include "unity.h"

#if defined(__linux__)
#include "platform/posix/posix_kernel.h"
#endif

void setUp(void)
{
}

void tearDown(void)
{
}

// The program's own file is a regular file, and the kernel takes the advice that the program needs its pages no more.
// The case reads it after the advice, since the advice drops no byte of the file
void test_linux_calls_fadvise_takes_the_advice_on_a_regular_file(void)
{
#if defined(__linux__)
    const int descriptor = kernel_open("/proc/self/exe", KERNEL_O_RDONLY, 0u);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(0, descriptor);
    TEST_ASSERT_EQUAL_INT(0, kernel_fadvise(descriptor, 0, 0, KERNEL_FADV_DONTNEED));
    unsigned char head[4] = {0u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(4, (int)kernel_read(descriptor, head, 4u));
    TEST_ASSERT_EQUAL_UINT8(0x7Fu, head[0]);
    TEST_ASSERT_EQUAL_UINT8('E', head[1]);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(descriptor));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

// A descriptor that names no file, and a pipe, which has no pages of a file, answer an error
void test_linux_calls_fadvise_refuses_a_closed_descriptor_and_a_pipe(void)
{
#if defined(__linux__)
    TEST_ASSERT_NOT_EQUAL(0, kernel_fadvise(-1, 0, 0, KERNEL_FADV_DONTNEED));
    int ends[2] = {-1, -1};
    TEST_ASSERT_EQUAL_INT(0, kernel_pipe2(ends, KERNEL_O_CLOEXEC));
    TEST_ASSERT_NOT_EQUAL(0, kernel_fadvise(ends[0], 0, 0, KERNEL_FADV_DONTNEED));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[1]));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}
