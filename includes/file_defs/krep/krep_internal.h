// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the krep_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef KREP_INTERNAL_H
#define KREP_INTERNAL_H

#include "../../platform/platform.h"
#include "krep.h"
#include "krep_store.h"

#include "../../codecs/crc/crc.h"
#include "../../codecs/tower/tower_level.h"
#include "endian/endian.h"

#define KREP_CHECK(condition_, evacaddr_, error_, type_)                                                               \
    engine_error_check((condition_), (type_), ENGINE_MODULE_KREP, (unsigned int)__LINE__, (const void *)(evacaddr_),   \
                       (error_))

#define KREP_IO(condition_, evacaddr_, error_)                                                                         \
    engine_io_check((condition_), ENGINE_MODULE_KREP, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

_Static_assert(KREP_HEAD_RANK_BITS + 1 == KREP_CRYSTAL_HEAD_WORDS, "the crystal's head words end at its rank bits");

// the mask of a head holds a bit for each word in one length of at most 3 bytes
_Static_assert(KREP_CRYSTAL_HEAD_WORDS <= 21u, "a head's mask fits 21 bits");

_Static_assert(sizeof(EngineSignum) == ENGINE_SIGNUM_BYTES, "a signum is its 32 bytes and nothing more");

unsigned long long krep_lanes(const unsigned long long extent[4]);

// The bytes of a read file that the read has not reached. A count from the head bounds a cell only where these hold
// what it counts
unsigned long long krep_remaining(const KrepFileRead *crystal);

int krep_seal_read(KrepFileRead *crystal, const unsigned long long head[KREP_CRYSTAL_HEAD_WORDS], unsigned int roots,
                   EngineSeal *seal,
                   EngineError *error);

// the roots that a crystal holds: all four in a crystal file, where `base` is NULL, else KREP_CRYSTAL_SHARD_ROOTS
unsigned int krep_crystal_roots(const unsigned long long *base);

// The crystal's head from the read's place into `stream` and `head`. `base` is NULL for a crystal file, which opens
// with the k-file's head, and the shard's base for a crystal of a shard (kcr.h)
int krep_crystal_head_from(const void *subject, KrepFileRead *crystal, const unsigned long long *base,
                           EngineStream *stream, unsigned long long head[KREP_CRYSTAL_HEAD_WORDS], EngineError *error);

#endif
