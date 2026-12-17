// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef GROW_H
#define GROW_H

#include "../../engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define GROW_ERROR (-1L)

    long grow_leaves(const EngineBody *bodies, unsigned int count, EngineLeaves *leaves, EngineError *error);

    void grow_group_voxels(const EngineGroupRequest *request);

#ifdef __cplusplus
}
#endif

#endif
