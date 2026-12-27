// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet.h: the Dopesheet of an animation as Spine shows it, made from a skeleton that the read gives (skeleton.h).
//
// The first row is the overview of the animation, with each of its keys. A row follows for each bone with keys, in the
// order of the bones. The keys of a `slot`, of its attachments and of a constraint go under a bone too
// (dopesheet_row.h). The rows of the events come next, and that of the draw order is the last.
//
// The row of a collapsed bone shows each key under it. An expanded bone has a row of each of its timelines after it,
// with the keys of that timeline. Its own row then shows only the keys that several of these rows have at one place.
//
// A key stands at its frame: its time at the fps of the skeleton, rounded. It keeps the place of its record in the
// table of keys, its curve to the next key of its timeline, and its line.
//
// The edits of the keys rewrite the body of the animation (dopesheet_write.c). A key of the pose on show goes into the
// body at its frame, as a statement of its tool (dopesheet_key.c). A key of the Graph takes a new value of one of its
// curves in its statement (dopesheet_value.c). It also takes a new handle of its bezier, or a new curve
// (dopesheet_curve.c). A key of a clipboard goes into the body at a new time (dopesheet_paste.c).
//
// Offset moves keys inside the loop of the animation (dopesheet_offset.c). Adjust adds the change of a drag to the
// selected keys of a bone (dopesheet_key.c)
#ifndef REDDO2D_DOPESHEET_H
#define REDDO2D_DOPESHEET_H
#include "edit.h"
#include "skeleton.h"
#include "verba_scribo/verba_linea.h"

// the kinds of a row of the Dopesheet: the overview, a record, and a timeline of a record
#define REDDO2D_DOPESHEET_OVERVIEW 0u
#define REDDO2D_DOPESHEET_RECORD 1u
#define REDDO2D_DOPESHEET_TIMELINE 2u

// The writes of the selected keys of an animation: each moved, each copied with the copy moved, or each deleted.
// Last, each scaled in time from a pivot, as the edge of the box of the Graph scales them
#define REDDO2D_DOPESHEET_MOVED 0u
#define REDDO2D_DOPESHEET_COPIED 1u
#define REDDO2D_DOPESHEET_DELETED 2u
#define REDDO2D_DOPESHEET_SCALED 3u

// the places after the point that a time of a write keeps
#define REDDO2D_DOPESHEET_TICKS 10000.0
// The parts of a frame. A place on the timeline is a whole count of parts, and the frame 15.01 is the place 1501
#define REDDO2D_DOPESHEET_PARTS 100u

// The presets of the handles of the Graph, as Spine names them, and their count. Automatic and Separate set their
// state, and the others move the handles
#define REDDO2D_DOPESHEET_AUTOMATIC 0u
#define REDDO2D_DOPESHEET_SEPARATE 1u
#define REDDO2D_DOPESHEET_FLAT 2u
#define REDDO2D_DOPESHEET_BOUNCE 3u
#define REDDO2D_DOPESHEET_EASE_OUT 4u
#define REDDO2D_DOPESHEET_EASE_IN 5u
#define REDDO2D_DOPESHEET_PRESETS 6u

// The place of the record of the keys that all the physics constraints with a global value share, after each other
// record
#define REDDO2D_DOPESHEET_EVERY REDDO2D_SKELETON_GLOBAL(0xffffffu)
// the place of the record of the draw order, past those of the events
#define REDDO2D_DOPESHEET_DRAW_ORDER REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT + 1u, 0u)
// The place of the record of a folder of the draw order, after that of the draw order. `key_` is the place of its first
// key in the table of keys
#define REDDO2D_DOPESHEET_FOLDER(key_) (REDDO2D_DOPESHEET_DRAW_ORDER + 1u + (key_))

typedef struct Reddo2dDopesheetCfg Reddo2dDopesheetCfg;

// The body of an animation in its text, between its statement and its `end`. It holds the place of its first byte in
// the text and its bytes. Then the bytes and the lines of its head, the lines before its first `time`. Last come the
// count of its lines, and the line of its first line from 1
typedef struct
{
    unsigned int from;
    unsigned int bytes;
    unsigned int head;
    unsigned int head_lines;
    unsigned int lines;
    unsigned int line;
} Reddo2dDopesheetBody;

// A key of the body of an animation, as a write takes it. It holds its time, its curve, and the handles of a bezier
// curve. Then come the place of its lines from the first byte of the body, their bytes, and their count. A key holds
// the lines from its statement up to the next key or `time`. The lines that a `time` leads to come before its
// statement, and `lead` counts them.
//
// Then come the line of its statement from 1, and 1 where the selection holds it. Then comes the line of its
// statement after a write, from the first line of the body.
//
// The curve of its own ends the record. `group` is the same for each key of one timeline, and `timeline` is that
// timeline. `owned` is 1 where the statement gives a curve of its own, and `own` is that curve. Then come the count of
// its curves and the value of each at the key (skeleton.h).
//
// The entry keeps each handle of a bezier of its own against its key, and thus the handle follows a move. A cx is a
// part of the step to the next key. A cy is an offset from the value at its end of the step. Then come the time and
// the rise of each value of the step at the take. A key with no next key after a write keeps them.
//
// The states of the handles end the record, `automatic` and `separate` (skeleton.h). `said` is 1 where the statement
// in the text gives a curve of its own or a state. The write puts the statement of such a key again. Thus a curve
// or a state that the key no longer has leaves the text.
//
// `placed` is 1 for a new key that a put of its values gave. Between two keys with a bezier or a stepped curve, the
// edit gives it that curve, and the curve keeps its shape (dopesheet_edit.c)
typedef struct
{
    double time;
    unsigned int curve;
    float bezier[4];
    unsigned int from;
    unsigned int bytes;
    unsigned int lines;
    unsigned int lead;
    unsigned int statement;
    unsigned int selected;
    unsigned int line;
    unsigned int group;
    unsigned int timeline;
    unsigned int owned;
    unsigned int own;
    unsigned int curves;
    float values[REDDO2D_CURVES];
    float handles[REDDO2D_CURVES][4];
    double span;
    float rise[REDDO2D_CURVES];
    unsigned int automatic;
    unsigned int separate;
    unsigned int said;
    unsigned int placed;
} Reddo2dDopesheetEntry;

// A key of a row: its frame, the place of its record in the table of keys, its curve, and the line of its statement.
// Last, the parts that the key stands after its frame, 0 for a key on a frame
typedef struct
{
    unsigned int frame;
    unsigned int key;
    unsigned int curve;
    unsigned int line;
    unsigned int part;
} Reddo2dDopesheetKey;

// A row: its kind, and the place of its record in the form of the table of names, REDDO2D_NONE for the overview. Then
// its timeline, REDDO2D_NONE but for a row of a timeline. Then the place of its first key and the count of its keys.
// Then come its line, and 1 for an expanded record or else 0. The line is that of the record, of the animation for the
// overview, and of the first key for a timeline.
//
// The target of a timeline is its item: a bone, a `slot` or a constraint. Last is the place of the attachment of a
// deform row or a sequence row, REDDO2D_NONE for each other row
typedef struct
{
    unsigned int kind;
    unsigned int target;
    unsigned int timeline;
    unsigned int first;
    unsigned int keys;
    unsigned int line;
    unsigned int expanded;
    unsigned int attachment;
} Reddo2dDopesheetRow;

// The rows of the Dopesheet of the animation `animation` of `skeleton_read` into `rows_out`, at most `rows_room`, and
// their keys into `keys_out`, at most `keys_room`. Each record whose place is in the `expansions` places at
// `expanded`, in their order, expands. The counts go to `rows_count_out` and `keys_count_out`. The sort takes a cell
// from `owner`, and gives it back.
//
// Where `key_kept` is not EMBED_NULL, a key shows only where it gives 1 for the key. It gets `kept_context` first. The
// overview then shows the keys that show, and a record with no key that shows has no row.
//
// The answer is REDDO2D_READ, REDDO2D_NO_CELL, or REDDO2D_TABLE_FULL where the rows or the keys pass their room. A
// full table holds the rows and the keys that fit
//
// The keys of the draw order have one row, a record at REDDO2D_DOPESHEET_DRAW_ORDER with the name Draw Order. It has
// the line of its first key, and it does not expand. So does the row of each folder of the draw order, at
// REDDO2D_DOPESHEET_FOLDER, with the path of the folder after the name.
//
// `ranks_read` has a number for each of the REDDO2D_BONES bones, each number once, and the bones go in the order of
// their numbers. EMBED_NULL gives the order of the bones
unsigned int reddo2d_dopesheet_made(const Reddo2dDopesheetCfg *args);

// The body of the animation `animation` of `skeleton_read` found in the `length` bytes of its `text`, into
// `body_out`. Each key of the body goes into `entries_out`, at most `entries_room`, in the order of the text, and
// their count into `entries_count_out`. A `time` leads no key where no key follows it, and the write leaves it out.
//
// The sort of the lines takes a cell from `owner`, and gives it back. The answer is REDDO2D_READ, or REDDO2D_NO_CELL.
// It is REDDO2D_TABLE_FULL where the keys pass their room
unsigned int reddo2d_dopesheet_taken(const Reddo2dDopesheetCfg *args);
// The `entries_count` keys at `entries` written onto `out` as the body of their animation, in the order of their
// times. The head of `body` comes first, from the bytes of the body at `text`. A `time` leads each time with keys,
// with the curve of its first key. The write `write` takes the selected keys `shift` seconds on, no earlier than 0.
//
// A scale takes each selected key to `pivot` plus `factor` times its seconds from `pivot`, no earlier than 0. A
// factor below 0 puts the keys in the other order.
//
// The handles of a bezier follow the handle mode of Spine where a move or a scale changes the step of a key. With
// `shape` 0, the mode Value, each handle keeps its part of the step, and thus it scales across with the step. With
// `shape` 1, the mode Shape, each handle keeps its seconds from its key, inside the new step. Such a key takes a
// bezier of its own.
//
// Each key gets the line of its statement in the new body, and a deleted key gets REDDO2D_NONE. The count of the
// lines of the new body goes into `lines_out`.
//
// The answer is 1, or 0 where `out` has no room or the sort has no cell
int reddo2d_dopesheet_written(const Reddo2dDopesheetCfg *args);
// the tool of edit.h whose key the bone timeline `timeline` holds, REDDO2D_NONE for a timeline of no tool
unsigned int reddo2d_dopesheet_tool(const Reddo2dDopesheetCfg *args);
// The key of the tool `tool` of the bone `bone` of `skeleton_read`, at the frame `frame` of the animation
// `animation`. It has the local values of `values_read`, and it goes among the `entries_count` keys at `entries` of a
// take of that animation. The `length` bytes at `text_out` are the bytes of the body of the take. The statement of
// the key goes after them, inside `text_room` bytes, and the new length goes into `length_out`.
//
// The keys of the timelines of the tool on the bone at the frame go. The first of them gives its place, its time and
// its curve to the new key. Else the new key goes after the last key, at the time of the frame, and linear. The count
// of the keys goes into `entries_count_out`. The answer is 1, or 0 where the keys or the text have no room.
//
// With `axis` at 1 the key holds X alone, and with `axis` at 2 it holds Y alone. Only a key of that axis then goes.
// `part` puts the key that many parts after the frame, for this key and for each other key of a take
int reddo2d_dopesheet_keyed(const Reddo2dDopesheetCfg *args);
// Separate of Spine for the keys of the tool `tool` of the bone `bone` of `skeleton_read` in the animation `animation`.
// The keys are among the `entries_count` keys at `entries` of a take of that animation. With `separate` at 1, a key of
// X and a key of Y take the place of each key of both. With 0, one key of both stands at each time of a key of X or of
// Y.
//
// The new statements go after the `length` bytes at `text_out`, inside `text_room` bytes. The new length goes into
// `length_out`, and it stays where no key changes. The count of the keys goes into `entries_count_out`. The join takes
// a cell from `owner`, and gives it back. The answer is 1, or 0 where the keys, the text or the cell have no room
// (dopesheet_separate.c)
int reddo2d_dopesheet_separated(const Reddo2dDopesheetCfg *args);
// The deform key of the attachment `attachment` of the `slot` `slot` of `skeleton_read`, at the frame `frame` of the
// animation `animation`. The attachment is a mesh, a linked mesh, a path, a `boundingbox` or a clip. `numbers_read`
// holds its new numbers in its own order, or in that of the parent of a linked mesh. The key goes among the
// `entries_count` keys at `entries` of a take of that animation, as a key of a bone goes. Its offsets are the new
// numbers less those of the setup pose, from the first offset that is not 0 to the last. The answer is 1, or 0 where
// the keys or the text have no room (dopesheet_deform.c)
int reddo2d_dopesheet_deformed(const Reddo2dDopesheetCfg *args);
// The attachment key of the `slot` `slot` of `skeleton_read`, at the frame `frame` of the animation `animation`. The
// `slot` shows the attachment `attachment` from that key on, or none for REDDO2D_NONE. The key goes among the keys of a
// take as a deform key goes. The answer is 1, or 0 where the keys or the text have no room (dopesheet_attachment.c)
int reddo2d_dopesheet_attached(const Reddo2dDopesheetCfg *args);
// The `inherit` key of the bone `bone` of `skeleton_read`, at the frame `frame` of the animation `animation`. The bone
// inherits by the code `inherit` of REDDO2D_INHERIT_* from that key on. The key goes among the keys of a take as an
// attachment key goes. The answer is 1, or 0 where the keys or the text have no room (dopesheet_inherit.c)
int reddo2d_dopesheet_inherited(const Reddo2dDopesheetCfg *args);
// The color key of the `slot` `slot` of `skeleton_read`, at the frame `frame` of the animation `animation`. The
// timeline `timeline` is one of REDDO2D_TIMELINE_RGBA to REDDO2D_TIMELINE_RGB2, and it says which channels the key
// holds. `numbers_read` has seven channels from 0 to 1: red, green, blue, alpha, then the dark red, green and blue. The
// key goes among the keys of a take as an attachment key goes. A key that holds the alpha with the color takes the
// place of each color key of the `slot` at the frame. The answer is 1, or 0 where the keys or the text have no room
// (dopesheet_color.c)
int reddo2d_dopesheet_colored(const Reddo2dDopesheetCfg *args);
// Separate of Spine for the color keys of the `slot` `slot`, as `separated` does it for the keys of a bone. With
// `separate` at 1, the color and the alpha take keys of their own. With 0, one key holds both of them
// (dopesheet_separate.c)
int reddo2d_dopesheet_faded(const Reddo2dDopesheetCfg *args);
// Tint Black of Spine for the `slot` `slot` of `skeleton_read`, on where `tint` is 1. The `length` bytes at `text` are
// the text of the skeleton. The `slot` statement takes a black `dark`, or loses its `dark`. Each color key of the
// `slot` takes the dark color too, or loses it.
//
// The changed lines go onto `out` as one run with the lines between them.
// The first line of the run goes into `lines_out`, and the line after its last one follows it there. The answer is 1,
// or 0 where `out` has no room (dopesheet_tint.c)
int reddo2d_dopesheet_tinted(const Reddo2dDopesheetCfg *args);
// The draw order `order_read` keyed at the frame `frame`, among the `entries_count` keys at `entries` of a take, as a
// key of a bone goes. `order_read` has the `slot` at each place, the back first. One key takes a statement for each
// `slot` that moves. The answer is 1, or 0 where the order does not hold each `slot` once or a room is full
// (dopesheet_order.c)
int reddo2d_dopesheet_ordered(const Reddo2dDopesheetCfg *args);
// The order of the slots of one folder keyed at the frame `frame`, as `ordered` keys the whole draw order. `order_read`
// has the `slots` slots of the folder, the back first, and the key moves no other `slot`. The answer is 1, or 0 where a
// `slot` is there twice or a room is full (dopesheet_order.c)
int reddo2d_dopesheet_foldered(const Reddo2dDopesheetCfg *args);
// A key of the event `event` of `skeleton_read`, at the frame `frame` of the animation `animation`. `amounts_read` has
// the values of the key at the places REDDO2D_EVENT_INT to REDDO2D_EVENT_BALANCE, and `string_read` its string,
// `string_length` bytes. The key holds each of them, the volume and the balance only for an event with an audio path.
// It goes among the keys of a take as an attachment key goes.
//
// The answer is 1. It is 0 where there is no such event, the string has a quote or a line break, or a room is full
// (dopesheet_event.c)
int reddo2d_dopesheet_evented(const Reddo2dDopesheetCfg *args);
// The curve `value` of the key `entry` of the `entries_count` keys at `entries` of a take set to `number`, in the unit
// of the curve. The `length` bytes at `text_out` are the bytes of the take. The lines of the key go after them, with
// the new value in its statement, inside `text_room` bytes. The new length goes into `length_out`.
//
// A turn keeps its unit, and a channel of a color its two hex digits. An alpha and a channel take the end of 0 to 1
// that a number passes. The answer is 1, or 0 where the key has no such curve or the text has no room
int reddo2d_dopesheet_valued(const Reddo2dDopesheetCfg *args);
// The handle `handle` of the curve `value` of the key `entry` of a take set to the time `seconds` and the value
// `number`. The handle 0 is the handle out of the key, cx1 and cy1, and the handle 1 is the handle into the next key,
// cx2 and cy2. The time stays inside the step. The key takes a bezier of its own, and its other curves keep the shapes
// that its time gave them. The next write puts the curve into its statement.
//
// `partner` is the key of the other handle of the same key, EMBED_NULL where none is. For the handle 0 it is the key
// before, and for the handle 1 the next key. The key of the handle loses Automatic. Where that key is not separate, the
// other handle turns into one line with this handle, as Spine links them. It keeps its place in its step, and its key
// takes a bezier of its own where its curve is a bezier.
//
// The answer is 1, or 0 for no such curve or a deform
int reddo2d_dopesheet_handled(const Reddo2dDopesheetCfg *args);
// The curve `curve` given to the key `entry` of a take, REDDO2D_CURVE_LINEAR, _STEPPED or _BEZIER. A bezier takes the
// handles of a line, a third and two thirds into the step, and a bezier again resets them so. A key with no curve of
// its own takes none for the curve of its time. The next write puts the curve into its statement.
//
// The answer is 1, or 0 for a key with no curve or no such curve
int reddo2d_dopesheet_curved(const Reddo2dDopesheetCfg *args);
// The preset `preset`, REDDO2D_DOPESHEET_*, on each selected key of the `entries_count` keys at `entries` of a take,
// as Spine's preset buttons give it. Each selected key with a curve takes a bezier of its own. Each value of the key
// takes the preset. The handle into a key is in the curve of the key before it, where that curve is a bezier.
//
// Automatic and Separate turn their state on for each selected key, or off where each of them has it. Flat sets the
// two handles of the key level. Bounce points them along the steps to the keys before and after, and separates them.
// Ease out sets the handle out of the key level, and Ease in the handle into the next key. Each but Separate ends
// Automatic, and the next write places the handles of an automatic key (dopesheet_write.c).
//
// The sort of the keys takes a cell from `owner`, and gives it back. The answer is 1, or 0 for no such preset or no
// cell
int reddo2d_dopesheet_shaped(const Reddo2dDopesheetCfg *args);
// The key `pasted` of a clipboard put among the `entries_count` keys at `entries` of a take, at the time `seconds`.
// Its lines are in `text`. The `length` bytes at `text_out` are the bytes of the take. Its statement and the lines
// under it go after them, inside `text_room` bytes, and the new length goes into `length_out`.
//
// The words of a statement up to its bracket name its timeline. A key of that timeline at that time goes. The new key
// takes the group of its timeline, or a group past each group of the take from `entry`, its place in the clipboard.
// The selection holds it. Where the first key that stays at the time has another curve, the new key keeps its curve as
// a curve of its own.
//
// Where `record` is not EMBED_NULL, the key goes onto the record of that whole name. Its statement then takes that name
// in place of its own record. A deform key or a sequence key goes onto the attachment `attachment` of `skeleton_read`,
// and onto its own with EMBED_NULL there or REDDO2D_NONE.
//
// The count of the keys goes into `entries_count_out`. The answer is 1, or 0 where the keys or the text have no room.
// It is REDDO2D_DOPESHEET_LEFT where the record cannot take the key, and nothing changes then. An attachment needs a
// vertex for each offset of a deform key, and a sequence for a sequence key. A bone keeps X and Y of a transform either
// apart or as one
#define REDDO2D_DOPESHEET_LEFT 2
int reddo2d_dopesheet_pasted(const Reddo2dDopesheetCfg *args);
// The key `pasted` of a clipboard as a new key of the animation `animation` of `skeleton_read`, for an edit of
// dopesheet_edit.h. Its lines are in `text`. The key goes onto the node `node`, a place of a bone, a `slot` or an
// attachment, and onto its own record with REDDO2D_NONE. Its statement and the lines under it go after the bytes of
// `text_to`, with the name of that record. The key goes into `entries_out`, at its time in the clipboard.
//
// The answer is 1, or 0 where the text has no room. It is REDDO2D_DOPESHEET_LEFT where the record cannot take the key,
// as for `pasted`, or where the skeleton does not have it
int reddo2d_dopesheet_onto(const Reddo2dDopesheetCfg *args);
// The node of `skeleton_read` that has the key `pasted` of a clipboard. A deform key and a sequence key give their
// attachment, and each other key gives its record. The lines of the key are in `text`. REDDO2D_NONE where the skeleton
// has none (dopesheet_paste.c)
unsigned int reddo2d_dopesheet_paste_source(const Reddo2dDopesheetCfg *args);
// Offset of Spine: the selected keys of the `entries_count` keys at `entries` of a take moved `shift` seconds. The
// time of each key goes into its record, and a write with no shift puts them into the body. The `length` bytes at
// `text_out` are the bytes of the take, and new lines go after them inside `text_room` bytes.
//
// The loop goes from `loop_from` to `loop_to` seconds, the loop range. Where `loop_to` is not past `loop_from`, it goes
// from 0 to the time of the last key of the take. A timeline loops where it has a key at each end of the loop, with
// the same values. A selected key of such a timeline inside the loop moves inside it, and comes back in at the other
// end where it passes one. The key at the end stays, and each key outside the loop stays.
//
// Where its key at the start moves away, a copy of that key goes at the start. That copy and the key at the end take
// the value of the loop at its end. A selected key of another timeline moves no earlier than 0, as a move gives it.
//
// The count of the keys goes into `entries_count_out`, and the new length into `length_out`. The sort takes a cell
// from `owner`, and gives it back. The answer is 1, or 0 where the keys, the text or the cell have no room
int reddo2d_dopesheet_offset(const Reddo2dDopesheetCfg *args);
// Adjust of Spine. The bone `bone` changes from the local values `values_before` to `values_read`. Each selected key
// of the timeline of the tool `tool` on that bone takes that change. The keys are the `entries_count` keys at `entries`
// of a take of the animation `animation` of `skeleton_read`. The change is in the values of a key, as the key buttons
// give them. A write with no shift then puts the keys into the body.
//
// The `length` bytes at `text_out` are the bytes of the take, and new lines go after them inside `text_room` bytes.
// The new length goes into `length_out`. The answer is 1 where a key took the change. It is 0 where no key did, or
// where the text has no room
int reddo2d_dopesheet_adjusted(const Reddo2dDopesheetCfg *args);
// The lines of the keys that stand just before the named keys of the animation `animation` of `skeleton_read`, each on
// the timeline of its named key. `key_kept` gives 1 for a named key, and it gets `kept_context` first. The first key
// of a timeline has no key before it. A named key of the draw order gives each key of the time before.
//
// With `unchanged` at 1, a key goes into the answer only where the pose does not change from it to its named key. The
// keys of the draw order then give none.
//
// The lines go into `lines_out`, at most `keys_room`, in the order of the table of keys. The answer is their count
// (dopesheet_previous.c)
unsigned int reddo2d_dopesheet_previous(const Reddo2dDopesheetCfg *args);

struct Reddo2dDopesheetCfg
{
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dSkeleton *skeleton;
    unsigned int animation;
    const unsigned int *ranks_read;
    const unsigned int *expanded;
    unsigned int expansions;
    Reddo2dDopesheetRow *rows_out;
    unsigned int rows_room;
    Reddo2dDopesheetKey *keys_out;
    unsigned int keys_room;
    unsigned int *rows_count_out;
    unsigned int *keys_count_out;
    const CellOwner *owner;
    const char *text;
    unsigned int length;
    Reddo2dDopesheetBody *body_out;
    const Reddo2dDopesheetBody *body;
    Reddo2dDopesheetEntry *entries_out;
    unsigned int entries_room;
    unsigned int *entries_count_out;
    Reddo2dDopesheetEntry *entries;
    unsigned int entries_count;
    unsigned int write;
    double shift;
    double pivot;
    double factor;
    unsigned int shape;
    VerbaLinea *out;
    unsigned int *lines_out;
    unsigned int timeline;
    unsigned int bone;
    unsigned int tool;
    unsigned int axis;
    unsigned int separate;
    unsigned int tint;
    unsigned int frame;
    unsigned int part;
    const Reddo2dPoseValues *values_read;
    char *text_out;
    PlatformText *text_to;
    unsigned int text_room;
    unsigned int *length_out;
    unsigned int entry;
    unsigned int value;
    double number;
    unsigned int handle;
    double seconds;
    double fps;
    unsigned int curve;
    unsigned int preset;
    Reddo2dDopesheetEntry *partner;
    const Reddo2dDopesheetEntry *pasted;
    int (*key_kept)(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key);
    const void *kept_context;
    unsigned int unchanged;
    // two keys in the order of their times (dopesheet_clean.c)
    const Reddo2dKey *from_read;
    const Reddo2dKey *to_read;
    const char *record;
    unsigned int node;
    double loop_from;
    double loop_to;
    const Reddo2dPoseValues *values_before;
    unsigned int slot;
    unsigned int attachment;
    unsigned int inherit;
    const float *numbers_read;
    const unsigned int *order_read;
    unsigned int slots;
    unsigned int event;
    unsigned int constraint;
    const double *amounts_read;
    const char *string_read;
    unsigned int string_length;
    const unsigned long long *animations_read;
    unsigned char *unused_out;
    unsigned int *places_out;
};

typedef struct
{
    unsigned int (*made)(const Reddo2dDopesheetCfg *args);

    unsigned int (*taken)(const Reddo2dDopesheetCfg *args);
    int (*written)(const Reddo2dDopesheetCfg *args);
    unsigned int (*tool)(const Reddo2dDopesheetCfg *args);
    int (*keyed)(const Reddo2dDopesheetCfg *args);
    int (*valued)(const Reddo2dDopesheetCfg *args);
    int (*handled)(const Reddo2dDopesheetCfg *args);
    int (*curved)(const Reddo2dDopesheetCfg *args);
    int (*shaped)(const Reddo2dDopesheetCfg *args);
    int (*pasted)(const Reddo2dDopesheetCfg *args);
    int (*onto)(const Reddo2dDopesheetCfg *args);
    int (*offset)(const Reddo2dDopesheetCfg *args);
    int (*adjusted)(const Reddo2dDopesheetCfg *args);
    int (*deformed)(const Reddo2dDopesheetCfg *args);
    int (*attached)(const Reddo2dDopesheetCfg *args);
    int (*inherited)(const Reddo2dDopesheetCfg *args);
    int (*separated)(const Reddo2dDopesheetCfg *args);
    int (*colored)(const Reddo2dDopesheetCfg *args);
    int (*faded)(const Reddo2dDopesheetCfg *args);
    int (*tinted)(const Reddo2dDopesheetCfg *args);
    int (*ordered)(const Reddo2dDopesheetCfg *args);
    int (*foldered)(const Reddo2dDopesheetCfg *args);
    int (*evented)(const Reddo2dDopesheetCfg *args);
    unsigned int (*previous)(const Reddo2dDopesheetCfg *args);
} Reddo2dDopesheetNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetNs, made, taken, written, tool, keyed, valued, handled, curved, shaped, pasted, onto,
                   offset, adjusted, deformed, attached, inherited, separated, colored, faded, tinted, ordered,
                   foldered, evented, previous);
EMBED_TABLE_STORAGE Reddo2dDopesheetNs reddo2d_dopesheet EMBED_UNUSED = {
    .made = reddo2d_dopesheet_made,

    .taken = reddo2d_dopesheet_taken,
    .written = reddo2d_dopesheet_written,
    .tool = reddo2d_dopesheet_tool,
    .keyed = reddo2d_dopesheet_keyed,
    .valued = reddo2d_dopesheet_valued,
    .handled = reddo2d_dopesheet_handled,
    .curved = reddo2d_dopesheet_curved,
    .shaped = reddo2d_dopesheet_shaped,
    .pasted = reddo2d_dopesheet_pasted,
    .onto = reddo2d_dopesheet_onto,
    .offset = reddo2d_dopesheet_offset,
    .adjusted = reddo2d_dopesheet_adjusted,
    .deformed = reddo2d_dopesheet_deformed,
    .attached = reddo2d_dopesheet_attached,
    .inherited = reddo2d_dopesheet_inherited,
    .separated = reddo2d_dopesheet_separated,
    .colored = reddo2d_dopesheet_colored,
    .faded = reddo2d_dopesheet_faded,
    .tinted = reddo2d_dopesheet_tinted,
    .ordered = reddo2d_dopesheet_ordered,
    .foldered = reddo2d_dopesheet_foldered,
    .evented = reddo2d_dopesheet_evented,
    .previous = reddo2d_dopesheet_previous,
};

// A key of the constraint `constraint` on the timeline `timeline`, put among the `entries_count` keys at `entries` of a
// take at the frame `frame`. The values at `amounts_read` go into it in the order of its statement, a truth as 1 or 0.
// The rest goes as for a key of an event.
//
// The answer is 1. It is 0 where there is no such constraint, its kind has no such timeline, or a room is full
// (dopesheet_constraint.c)
int reddo2d_dopesheet_constrained(const Reddo2dDopesheetCfg *args);

typedef struct
{
    int (*keyed)(const Reddo2dDopesheetCfg *args);
} Reddo2dDopesheetConstraintNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetConstraintNs, keyed);
EMBED_TABLE_STORAGE Reddo2dDopesheetConstraintNs reddo2d_dopesheet_constraint EMBED_UNUSED = {
    .keyed = reddo2d_dopesheet_constrained,
};

// The keys that Clean Up of Spine deletes, which change no pose. Those are keys of the animations of `skeleton_read`
// with a bit in `animations_read`, which has REDDO2D_ANIMATIONS bits. Each key of the skeleton has a byte of
// `unused_out`, 1 for one that goes. The answer is the count of them (dopesheet_clean.c)
unsigned int reddo2d_dopesheet_unused(const Reddo2dDopesheetCfg *args);
// Clean Up of each animation in the tables of `skeleton`, with no text. The keys that change no pose go out, and each
// other record keeps its line. An animation whose `start` is past its last key loses its `start`. 1, or 0 where the
// pool of `owner` has no cell (dopesheet_clean.c)
int reddo2d_dopesheet_cleaned(const Reddo2dDopesheetCfg *args);
// 1 where the pose changes from the key `from_read` of `skeleton_read` to the key `to_read`, the next one of its
// timeline. 0 where the two keys have one value, or where the timeline has no curve and thus no transition
int reddo2d_dopesheet_joined(const Reddo2dDopesheetCfg *args);

typedef struct
{
    unsigned int (*unused)(const Reddo2dDopesheetCfg *args);
    int (*cleaned)(const Reddo2dDopesheetCfg *args);
    int (*joined)(const Reddo2dDopesheetCfg *args);
} Reddo2dDopesheetCleanNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetCleanNs, unused, cleaned, joined);
EMBED_TABLE_STORAGE Reddo2dDopesheetCleanNs reddo2d_dopesheet_clean EMBED_UNUSED = {
    .unused = reddo2d_dopesheet_unused,
    .cleaned = reddo2d_dopesheet_cleaned,
    .joined = reddo2d_dopesheet_joined,
};

// Timeline FPS of Spine: the text of `skeleton_read`, the `length` bytes at `text`, put onto `out` with the fps `fps`.
// Each key stays on its frame, and so its time changes. `lines_out` takes the lines of the text as `tinted` gives them.
// The answer is 1, or 0 where an fps is not over 0, the text has no `skeleton` statement or `out` has no room
// (dopesheet_rate.c)
int reddo2d_dopesheet_rated(const Reddo2dDopesheetCfg *args);

// The place on the timeline of the time `seconds` at `fps`, in parts of a frame, and 0 for a time before 0. A text can
// round a time to a thousandth. Thus a time of three places close to a frame has the place of that frame
unsigned int reddo2d_dopesheet_placed(const Reddo2dDopesheetCfg *args);

typedef struct
{
    int (*rated)(const Reddo2dDopesheetCfg *args);
    unsigned int (*placed)(const Reddo2dDopesheetCfg *args);
} Reddo2dDopesheetRateNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetRateNs, rated, placed);
EMBED_TABLE_STORAGE Reddo2dDopesheetRateNs reddo2d_dopesheet_rate EMBED_UNUSED = {
    .rated = reddo2d_dopesheet_rated,
    .placed = reddo2d_dopesheet_placed,
};

// A sequence key of the attachment `attachment`, put among the keys of a take as the key of a constraint is.
// `amounts_read` has its mode, its index and the seconds of each image, at the places REDDO2D_SEQUENCE_*. The key
// leaves seconds of 0 out.
//
// The answer is 1. It is 0 where the attachment has no sequence, a mode that plays has no seconds, or a room is full
// (dopesheet_sequence.c)
int reddo2d_dopesheet_sequenced(const Reddo2dDopesheetCfg *args);

typedef struct
{
    int (*keyed)(const Reddo2dDopesheetCfg *args);
} Reddo2dDopesheetSequenceNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetSequenceNs, keyed);
EMBED_TABLE_STORAGE Reddo2dDopesheetSequenceNs reddo2d_dopesheet_sequence EMBED_UNUSED = {
    .keyed = reddo2d_dopesheet_sequenced,
};

#endif
