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
// Whether the curve of `entry` to the next key is a bezier, of its own or of its time: 1, or 0 (dopesheet_curve.c)
int dopesheet_curve_bezier(const Reddo2dDopesheetEntry *entry);
// The key `entry` given a bezier of its own where it has none. A bezier of its time keeps its shape, and another curve
// takes the handles of a line (dopesheet_curve.c)
void dopesheet_curve_made(Reddo2dDopesheetEntry *entry);
// The handles of the automatic key `entry` at the time `time` placed from the keys before and after it, as the write
// gives them. `previous` is the key before it in its timeline at `previous_time`, and `next` the key after it at
// `next_time`. Each is NULL where none is. The handle out goes into the curve of the key where it is a bezier. The
// handle in goes into the curve of the key before it where that is a bezier (dopesheet_preset.c)
void dopesheet_automatic_placed(Reddo2dDopesheetEntry *entry, double time, Reddo2dDopesheetEntry *previous,
                                double previous_time, const Reddo2dDopesheetEntry *next, double next_time);

#endif
