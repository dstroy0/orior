// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// replay.h: the record of a play, and its play again. A record is a text of lines. Its head is `replay <game>`. Then
// each input of a step comes before the step, and the digest of the world after it:
//
//     <step> key <name> pressed
//     <step> key <name> released
//     <step> pad <pad> button|axis|joined|left <control> <value>
//     <step> blur
//     <step> digest <64 hex digits>
//
// A record grows while the game runs, on the movable tier, and goes to its file as the game ends. A play again reads
// its file once. It counts the lines, then reads them into one cell of records at that count. Then it gives the inputs
// of each step in their order, and finds the first step whose digest differs (replay.c)
#ifndef REDDO2D_REPLAY_H
#define REDDO2D_REPLAY_H
#include "../../window/input_event.h"
#include "world.h"

typedef struct Reddo2dReplayCfg Reddo2dReplayCfg;

// the bytes of a record at most, and the kinds of a line of it: an input, and the digest of a step
#define REDDO2D_REPLAY_BYTES (256ULL << 20u)
#define REDDO2D_REPLAY_INPUT 0u
#define REDDO2D_REPLAY_DIGEST 1u

// A line of a record. It holds its step and its kind. An input holds the type of its input, its pad, its control, its
// value and its name. A digest holds the digest of the world after its step
typedef struct
{
    unsigned long long step;
    unsigned int kind;
    unsigned int type;
    unsigned int pad;
    unsigned int control;
    int value;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned char digest[REDDO2D_DIGEST_BYTES];
} Reddo2dReplayLine;

// A replay. A record holds its text. A play again holds its lines with their count, and the line of its next step. It
// also holds its last step and the count of its digests
typedef struct
{
    PlatformText text;
    Reddo2dReplayLine *lines;
    unsigned int count;
    unsigned int at;
    unsigned long long last;
    unsigned int digests;
} Reddo2dReplay;

// The call that takes each input of a step with `context`
typedef void (*Reddo2dReplayInputPut)(void *context, const Input *input);

// The record `replay` begun for the game `game_read`, its text from `owner` on the movable tier
void reddo2d_replay_begun(const Reddo2dReplayCfg *args);
// The input `input` put into the record before the step `step`. A key goes where it is no repeat, and a pad goes. An
// input of another type does not go
void reddo2d_replay_input_put(const Reddo2dReplayCfg *args);
// The digest `digest` of the world after the step `step` put into the record
void reddo2d_replay_digest_put(const Reddo2dReplayCfg *args);
// The record written to the file `path`, and its text given back. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or
// REDDO2D_UNWRITTEN
unsigned int reddo2d_replay_written(const Reddo2dReplayCfg *args);
// The record at `path` read into `replay` for the game `game_read`. Its lines go in a cell from `owner` on the
// persistent tier, as the play again keeps them while the game runs. The answer is REDDO2D_READ, or a refusal at the
// line in `line_out`:
// - REDDO2D_UNREAD for a file that does not read, and REDDO2D_TOO_LARGE for a file past REDDO2D_REPLAY_BYTES.
// - REDDO2D_NO_HEAD for a record of another game, and REDDO2D_UNKNOWN for a line of no form of the record.
// - REDDO2D_NUMBER for a number or a digest that does not read, and REDDO2D_TEXT_LONG for a name past its bound.
// - REDDO2D_RANGE for a step before the step of the line before it, and REDDO2D_NO_CELL.
unsigned int reddo2d_replay_read(const Reddo2dReplayCfg *args);
// Each input of the play again before the step `step` given to `input_put` with `context`. The answer is their count
unsigned int reddo2d_replay_given(const Reddo2dReplayCfg *args);
// Whether the digest `digest` after the step `step` is the digest of the record: 1, or 0 where it differs. A step with
// no digest in the record is 1
unsigned int reddo2d_replay_checked(const Reddo2dReplayCfg *args);
// The lines of the play again given back to `owner`
void reddo2d_replay_ended(const Reddo2dReplayCfg *args);

struct Reddo2dReplayCfg
{
    Reddo2dReplay *replay;
    const Reddo2dGame *game_read;
    const CellOwner *owner;
    unsigned long long step;
    const Input *input;
    const unsigned char *digest;
    const char *path;
    unsigned int *line_out;
    Reddo2dReplayInputPut input_put;
    void *context;
};

typedef struct
{
    void (*begun)(const Reddo2dReplayCfg *args);
    void (*input_put)(const Reddo2dReplayCfg *args);
    void (*digest_put)(const Reddo2dReplayCfg *args);
    unsigned int (*written)(const Reddo2dReplayCfg *args);
    unsigned int (*read)(const Reddo2dReplayCfg *args);
    unsigned int (*given)(const Reddo2dReplayCfg *args);
    unsigned int (*checked)(const Reddo2dReplayCfg *args);
    void (*ended)(const Reddo2dReplayCfg *args);
} Reddo2dReplayNs;
EMBED_TABLE_LAYOUT(Reddo2dReplayNs, begun, input_put, digest_put, written, read, given, checked, ended);
EMBED_TABLE_STORAGE Reddo2dReplayNs reddo2d_replay EMBED_UNUSED = {
    .begun = reddo2d_replay_begun,
    .input_put = reddo2d_replay_input_put,
    .digest_put = reddo2d_replay_digest_put,
    .written = reddo2d_replay_written,
    .read = reddo2d_replay_read,
    .given = reddo2d_replay_given,
    .checked = reddo2d_replay_checked,
    .ended = reddo2d_replay_ended,
};

#endif
