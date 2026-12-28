// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// head.h: the lines of a SASS ruleset's head the part answered for, read from its .ksc (Open 6.3)
#ifndef KRS_HEAD_H
#define KRS_HEAD_H

#include "file_defs/qry/writer/qry_member.h"

#include "embed_types.h"

// The head lines that the .ksc of the part at `ksc_path` answers for, written at `*at` into `out`, which has room for
// `cap`. The call moves `*at` past them, or to `cap` where they did not fit (verba_scribo.h). The line
// `toolchain cubin_write` goes in where the file holds `run answers <n> container returned`. The writer of the vendor
// makes that container, loads it and returns from it. The line `header container` goes in where the file holds
// `run answers <n> opening least`, the least opening that a kernel runs with. The call writes the facts that the file
// does not answer into `missing`, `room` bytes, apart by ", ", and empty where it answers both.
//
// The return is the count written
unsigned int krs_head_written(char *out, embed_word cap, embed_word *at, const char *ksc_path, char *missing,
                              embed_word room);

#endif
