// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// arto_sieve.h: `arto -N`, the sieve of the set N* over one source, as a report. It writes no file
#ifndef ARTO_SIEVE_H
#define ARTO_SIEVE_H

// The sieve over the source at `source`, read as the compress reads it with `member`, `axes` and `channel`. It prints
// the bytes of the crystal and each offer of a reader, and whether the sieve kept it. Last it restores the kept terms
// and compares each sample with the source. `goal` is -P's goal. Under ENTRY_GOAL_SIZE the sieve offers each reader
// that reads a term, and under the encode and the decode only the readers that pay alone. 1, or 0 where the read, a
// code or the rebuild fails.
//
// An image whose lanes pass `lanes_most` goes as the grid that the compress cuts. The sieve then runs over each tile as
// a field of its own. Only one tile is in memory at a time. The sieve ends with the sums over the tiles
int arto_sieve(const char *source, const char *member, const char *axes, unsigned int channel, unsigned int goal,
               unsigned long long lanes_most);

#endif
