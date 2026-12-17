// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef STACK_H
#define STACK_H

#include "../../../src/cu/engine/engine_config.h"
#include "../../platform/platform.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define STACK_VOXELS_AT 20LL

#ifdef _WIN32
#define STACK_SEEK _fseeki64
#else
#define STACK_SEEK fseeko
#endif

    PlatformFile *stack_open(const char *path, unsigned int header[4]);

    int stack_upload(const char *path, unsigned long long extent[4], unsigned short **device_lanes);

    int stack_read_uncached(const char *path, unsigned long long lanes, unsigned short *volume);

    long long stack_file_read(const EngineFileRange *range);

    long long stack_file_size(const char *path);

#ifdef __cplusplus
}
#endif

#endif
