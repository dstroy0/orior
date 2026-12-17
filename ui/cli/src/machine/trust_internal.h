// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// trust_internal.h: what trust.c and trust_code.c share
#ifndef TRUST_INTERNAL_H
#define TRUST_INTERNAL_H

#include "trust.h"

// the code found in every tree let go. The call looks for it again as the stored answers change
void cli_trust_forget(void);

#endif
