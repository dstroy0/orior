// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compression_floors.h: the device's half of the coder's large floors. The coder (includes/codecs/kcr) takes the
// job and the slots as arguments. Thus a program with a device names them here, and the coder links without them
#ifndef COMPRESSION_FLOORS_H
#define COMPRESSION_FLOORS_H

#include "../../../../../includes/codecs/kcr/compression.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // the job of the device in compression_floors.cu, which a program with a device links
    long compression_floors_job(const struct KcrFloorsJobRequest *request);

    // the slots of the device in compression_floors.cu, which a program with a device links
    extern const CompressionFloorsSlots g_compression_floors_slots;

#ifdef __cplusplus
}
#endif

#endif
