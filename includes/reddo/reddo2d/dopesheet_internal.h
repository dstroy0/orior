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
// the number `number` as its digits in the text give it back (dopesheet_write.c)
double dopesheet_number_kept(double number);
// the `time` of the kept time `tick` onto `out`, with the curve of the key `entry` where it is not linear
// (dopesheet_write.c)
void dopesheet_time_put(VerbaLinea *out, long long tick, const Reddo2dDopesheetEntry *entry);
// the words of that `time` after its time, with its line end (dopesheet_write.c)
void dopesheet_time_curve_put(VerbaLinea *out, const Reddo2dDopesheetEntry *entry);
// The handles of the bezier key `entry` kept at their seconds from their keys, where its step is now `step` seconds.
// The handle mode Shape of Spine keeps them so. A handle stays inside the new step. 1 where they changed. It is 0 for a
// key whose step stays and for a key with no next key, whose `step` is 0 (dopesheet_write.c)
int dopesheet_shape_kept(Reddo2dDopesheetEntry *entry, double step);
// The lines of the key `entry` onto `out`, from their place in `text`. The key is at the time `time`, and `next` is the
// next key of its timeline at `next_time`, EMBED_NULL where none is. A key with no curve of its own and no state, in
// the text or now, goes as the text had it. Another key puts its statement with its curve and its states again, and the
// other lines as the text had them (dopesheet_write.c)
void dopesheet_key_put(VerbaLinea *out, const char *text, const Reddo2dDopesheetEntry *entry, double time,
                       const Reddo2dDopesheetEntry *next, double next_time);
// The four numbers of the curve `curve` of the key `entry` in the text into `numbers`: cx1, cy1, cx2 and cy2. The times
// and `next` are those of the put below (dopesheet_curve.c)
void dopesheet_curve_numbers(const Reddo2dDopesheetEntry *entry, unsigned int curve, double time,
                             const Reddo2dDopesheetEntry *next, double next_time, double *numbers);
// The curve of its own of the key `key` of `skeleton` put on `entry`, with the timeline and the values of the key.
// `next` is the next key of its timeline, EMBED_NULL where none is. Each handle goes against its key
// (dopesheet_curve.c)
void dopesheet_curve_taken(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, const Reddo2dKey *next,
                           Reddo2dDopesheetEntry *entry);
// Whether two keys lie on one timeline, as the pose finds one: one timeline of one target. A deform and a sequence
// also have one attachment (dopesheet_write.c)
int dopesheet_same_timeline(const Reddo2dKey *one, const Reddo2dKey *other);
// The time `time` kept at REDDO2D_DOPESHEET_TICKS places after the point, and 0 for a time before 0 (dopesheet_write.c)
long long dopesheet_tick(double time);
// The timeline of the keys of the tool `tool` of a bone for the axis `axis`: 0 for both, 1 for X and 2 for Y. Rotate
// has no axis (dopesheet_key.c). The next two are in that file too
unsigned int dopesheet_bone_timeline(unsigned int tool, unsigned int axis);
// The group of the keys of the tool, the axis and the bone of `args`. It is the place of the first key of that timeline
// in the animation. A timeline with no key yet gets a group past each place of a key
unsigned int dopesheet_bone_group(const Reddo2dDopesheetCfg *args);
// The statement of a key of the tool, the axis and the bone of `args` onto `out`, with its line end. `numbers` has its
// X and its Y. 1, or 0 where `out` is full
int dopesheet_bone_statement(const Reddo2dDopesheetCfg *args, const double *numbers, VerbaLinea *out);
// The statement of a color key of the timeline `timeline` of the `slot` of `args` onto `out`, with its line end.
// `values` has a value for each curve of the key, and each takes the value of its digits. 1, or 0 where `out` is full
// (dopesheet_color.c). The next one is in that file too
int dopesheet_color_statement(const Reddo2dDopesheetCfg *args, unsigned int timeline, float *values, VerbaLinea *out);
// the group of the keys of the color timeline `timeline` of the `slot` of `args`, as `dopesheet_bone_group` gives one
unsigned int dopesheet_color_group(const Reddo2dDopesheetCfg *args, unsigned int timeline);
// The statement of the key `entry` onto `out`, with its curve of its own after its brackets, and its line end. The
// statement is the line `statement`. The key is at the time `time` after the write. `next` is the next key of its
// timeline after the write, at the time `next_time`, and EMBED_NULL where none is (dopesheet_curve.c)
void dopesheet_curve_put(VerbaLinea *out, StatementLine statement, const Reddo2dDopesheetEntry *entry, double time,
                         const Reddo2dDopesheetEntry *next, double next_time);
// Whether the curve of `entry` to the next key is a bezier, of its own or of its time: 1, or 0 (dopesheet_curve.c)
int dopesheet_curve_bezier(const Reddo2dDopesheetEntry *entry);
// The key `entry` given a bezier of its own where it has none. A bezier of its time keeps its shape, and another curve
// takes the handles of a line (dopesheet_curve.c)
void dopesheet_curve_made(Reddo2dDopesheetEntry *entry);
// The bezier of the key `before` split at the share `part` of its step, where the new key `entry` goes. The two keys
// take the two parts, and the curve through them stays that of `before`. Each handle stands against its key, and thus
// the parts follow the values of the new key (dopesheet_curve.c)
void dopesheet_curve_split(Reddo2dDopesheetEntry *before, Reddo2dDopesheetEntry *entry, double part);
// the new key `entry` given the handles of a line to the values of the key `next` (dopesheet_curve.c)
void dopesheet_curve_lined(Reddo2dDopesheetEntry *entry, const Reddo2dDopesheetEntry *next);
// The handles of the automatic key `entry` at the time `time` placed from the keys before and after it, as the write
// gives them. `previous` is the key before it in its timeline at `previous_time`, and `next` the key after it at
// `next_time`. Each is EMBED_NULL where none is. The handle out goes into the curve of the key where it is a bezier.
// The handle in goes into the curve of the key before it where that is a bezier (dopesheet_preset.c)
void dopesheet_automatic_placed(Reddo2dDopesheetEntry *entry, double time, Reddo2dDopesheetEntry *previous,
                                double previous_time, const Reddo2dDopesheetEntry *next, double next_time);
// whether the key `key` of the skeleton lies on the timeline that a new key of a put goes on
typedef int (*DopesheetKeyHit)(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key);
// The statement of a new key of a put onto `out`, with the lines under it. The count of its lines goes into `lines`.
// 1, or 0 where `out` is full
typedef int (*DopesheetStatementPut)(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines);
// The new key of a put on `timeline`, among the `entries_count` keys at `entries` of a take. The keys at the frame
// `frame` that `hit` finds go. The first of them gives its place, its time and its curve to the new key. It gives the
// lines round its statement too, but for its lines of `vertices`. Else the new key goes after the last key, at the time
// of the frame, and linear. `put` writes the statement after the `length` bytes at `text_out`, inside `text_room`
// bytes.
//
// The new length goes into `length_out`, and the count of the keys into `entries_count_out`. The answer is the new
// key, or EMBED_NULL where the keys or the text have no room (dopesheet_key.c)
Reddo2dDopesheetEntry *dopesheet_key_placed(const Reddo2dDopesheetCfg *args, DopesheetKeyHit hit,
                                            DopesheetStatementPut put, unsigned int timeline);

#endif
