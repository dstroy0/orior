// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file arm.c
 * @brief Presents the portable C11 operations as an arm, which a driver can store in one table.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The functions are the ones in exact_integer_*.c, and this file does not implement them again. This file is a
 *       table of pointers to them. The reference arm and the reference implementation can never
 *       become two different things that way.
 */

#include "arm.h"

/** @brief The arm as a driver sees it. Static storage. A return of its address is safe. */
static const OriorExactArm PORTABLE_ARM = {
    "portable",
    orior_exact_equal,
    orior_exact_compare,
    orior_exact_agreement,
};

const OriorExactArm *orior_exact_portable_arm(void)
{
    return &PORTABLE_ARM;
}
