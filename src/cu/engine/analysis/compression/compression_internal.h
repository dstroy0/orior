// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the crystal's code shares inside compression: its check, which names compression's module in an error
#ifndef COMPRESSION_INTERNAL_H
#define COMPRESSION_INTERNAL_H

#include "compression.h"

#include "../../../../../includes/platform/platform.h"

#define COMPRESSION_CHECK(condition_, evacaddr_, error_, type_)                                                        \
    engine_error_check((condition_), (type_), ENGINE_MODULE_COMPRESSION, (unsigned int)__LINE__,                       \
                       (const void *)(evacaddr_), (error_))

#endif
