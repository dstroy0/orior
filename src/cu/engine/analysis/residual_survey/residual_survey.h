// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef RESIDUAL_SURVEY_H
#define RESIDUAL_SURVEY_H

#include "embed_types.h"
#include <stddef.h>

// The survey of this run turned on. Until this call, survey_residual reads nothing
void survey_on(void);

void survey_residual(const unsigned int *residual, embed_word voxels);

void survey_report(void);

#endif
