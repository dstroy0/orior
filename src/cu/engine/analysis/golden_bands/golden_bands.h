// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef GOLDEN_BANDS_H
#define GOLDEN_BANDS_H

#include "../../engine_config.h"

#define DAMP_BANDS ENGINE_GOLDEN_RUNGS

unsigned int band_of(unsigned long long value);

unsigned long long band_floor(unsigned int band);

unsigned long long band_or_count(unsigned int by_band, unsigned long long count);

#endif
