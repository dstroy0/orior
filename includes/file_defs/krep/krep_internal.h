// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// What the krep_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef KREP_INTERNAL_H
#define KREP_INTERNAL_H

#include "../../platform/platform.h"
#include "../qry/writer/qry_member.h"
#include "krep.h"

#include "crc.h"

#define KREP_CHECK(condition_, evacaddr_, error_, type_)                                                               \
    engine_error_check((condition_), (type_), ENGINE_MODULE_KREP, (unsigned int)__LINE__, (const void *)(evacaddr_),   \
                       (error_))

#define KREP_IO(condition_, evacaddr_, error_)                                                                         \
    engine_io_check((condition_), ENGINE_MODULE_KREP, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

_Static_assert(KREP_HEAD_PARENT_CHANNEL + 1 == KREP_CRYSTAL_HEAD_WORDS, "the crystal's head words end at its parent's");

_Static_assert(sizeof(EngineSignum) == ENGINE_SIGNUM_BYTES, "a signum is its 32 bytes and nothing more");

unsigned long long krep_lanes(const unsigned long long extent[4]);

// The bytes of a read file that the read has not reached. A count from the head bounds a cell only where these hold
// what it counts
unsigned long long krep_remaining(const KrepFileRead *crystal);

int krep_seal_read(KrepFileRead *crystal, const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS], EngineSeal *seal,
                   EngineError *error);

int krep_crystal_head_from(const char *path, KrepFileRead *crystal, EngineStream *stream,
                           unsigned long long head[KREP_CRYSTAL_HEAD_WORDS], EngineError *error);

int krep_side_read(KrepFileRead *crystal, const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS],
                   EngineSideSection *section, EngineError *error);

#endif
