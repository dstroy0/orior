// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_internal.h: what the kcr_*.c sources share. The tower and the plane round alike, and both paths code a value
// and read its neighbors through the same calls
#ifndef KCR_INTERNAL_H
#define KCR_INTERNAL_H

#include "kcr_codec.h"

// floor(value / 2^shift) for either sign, as tower_floor_shift computes it. Thus the host rounds as the device does
long long kcr_floor_shift(long long value, unsigned int shift);

unsigned int kcr_bit_length(unsigned long long value);

unsigned long long kcr_magnitude(int value);

// A sum of magnitudes on a half-octave scale: two buckets an octave
unsigned int kcr_bucket(unsigned long long sum);

// 0 for zero, 1 for a positive value, 2 for a negative value
unsigned int kcr_sign_of(int value);

// The bit lengths of two neighbors, each capped, as one context of the third model
unsigned int kcr_lengths_context(int west, int north);

// One value in its contexts: encoded from `*value`, or decoded into it
void kcr_value_code(KcrRange *range, KcrModel *model, const KcrContexts *contexts, int *value);

#endif
