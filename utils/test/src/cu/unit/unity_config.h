// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_config.h: what Unity takes from the platform in a suite of Linux, which has no C library. The report goes out
// through the output line of the platform. The jump out of a failed test comes from suite_jump.h in export. The suites
// of Windows keep the C library, and suite_link.sh gives them no such header.
#ifndef UNITY_CONFIG_H
#define UNITY_CONFIG_H

#include "suite_jump.h"

#define UNITY_EXCLUDE_SETJMP_H
#define UNITY_EXCLUDE_MATH_H
#define UNITY_OUTPUT_CHAR(character_) cli_unity_output_char(character_)
#define UNITY_TEST_PROTECT() (cli_unity_setjmp(cli_unity_jump_frame()) == 0)
#define UNITY_TEST_ABORT() cli_unity_longjmp(cli_unity_jump_frame(), 1)

#endif
