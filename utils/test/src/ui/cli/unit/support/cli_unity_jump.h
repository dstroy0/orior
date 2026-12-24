// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_unity_jump.h: the jump that takes Unity out of a failed test or an ignored test, with no C library
// (cli_unity.c). Clang has no __builtin_setjmp on AArch64. Thus the support code saves and restores the registers that
// the convention of the calls keeps. That is AAPCS64 5.1.1 and 5.1.2 on AArch64, and the System V ABI on x86-64.
// harness_unity.py gives this header to every file of a suite through -include. It defines UNITY_TEST_PROTECT and
// UNITY_TEST_ABORT on these two calls
#ifndef CLI_UNITY_JUMP_H
#define CLI_UNITY_JUMP_H

// the registers of the frame that a test runs in: 22 words hold AArch64's 13 and its 8 of floating point, and x86-64's 8
#define CLI_UNITY_FRAME_WORDS 22

// the frame of the test that runs, of CLI_UNITY_FRAME_WORDS words
unsigned long long *cli_unity_jump_frame(void);

// The registers saved into `frame`: 0. A jump to `frame` comes back here a second time, with the value of the jump
__attribute__((returns_twice)) int cli_unity_setjmp(unsigned long long *frame);

// the registers of `frame` restored, and the call of cli_unity_setjmp that saved them answers `value`, 1 where it is 0
__attribute__((noreturn)) void cli_unity_longjmp(unsigned long long *frame, int value);

#endif
