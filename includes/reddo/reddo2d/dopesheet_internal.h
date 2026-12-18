// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_internal.h: what the sources of the writes of the Dopesheet share. That is the put of a number of a write,
// and the curve of its own of a key. The take keeps that curve against its key, and the write puts it back
// (dopesheet_curve.c)
#ifndef REDDO2D_DOPESHEET_INTERNAL_H
#define REDDO2D_DOPESHEET_INTERNAL_H
#include "dopesheet.h"
#include "statement.h"

// the number `number` onto `out` at REDDO2D_DOPESHEET_TICKS places after the point, with no sign of a rounded 0
// (dopesheet_write.c)
void dopesheet_number_put(VerbaLinea *out, double number);
// The curve of its own of the key `key` of `skeleton` put on `entry`, with the timeline and the values of the key.
// `next` is the next key of its timeline, NULL where none is. Each handle goes against its key (dopesheet_curve.c)
void dopesheet_curve_taken(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, const Reddo2dKey *next,
                           Reddo2dDopesheetEntry *entry);
// The statement of the key `entry` onto `out`, with its curve of its own after its brackets, and its line end. The
// statement is the line `statement`. The key is at the time `time` after the write. `next` is the next key of its
// timeline after the write, at the time `next_time`, and NULL where none is (dopesheet_curve.c)
void dopesheet_curve_put(VerbaLinea *out, StatementLine statement, const Reddo2dDopesheetEntry *entry, double time,
                         const Reddo2dDopesheetEntry *next, double next_time);

#endif
