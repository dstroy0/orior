// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_internal.h: what the kcr_*.c sources share. The tower and the plane round alike, and both paths code a value
// and read its neighbors through the same calls
#ifndef KCR_INTERNAL_H
#define KCR_INTERNAL_H

#include "kcr_codec.h"
#include "kcr_core.h"
// the floor of a shift, toward minus infinity, as the tower rounds on the host and the device alike
#include "../../../../../includes/codecs/tower/tower_lifting.h"

// One value in its contexts: encoded from `*value`, or decoded into it
void kcr_value_code(KcrRange *range, KcrModel *model, const KcrContexts *contexts, int *value);

#endif
