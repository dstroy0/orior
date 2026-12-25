// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// recording_replay_read.h: the calls of recording_replay.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in recording_replay.c.
#ifndef DEBUG_RECORDING_REPLAY_READ_H
#define DEBUG_RECORDING_REPLAY_READ_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../tests/test_runs.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

typedef struct CliRecordingJsonCtx CliRecordingJsonCtx;

typedef struct CliRecordingPathCtx CliRecordingPathCtx;

// A step of the recorded run: where its line record starts in the run's text, its frame, its line, and the depth of
// its frame
typedef struct
{
    unsigned long long record;
    unsigned int frame;
    unsigned int line;
    unsigned int depth;
} CliRecordedStep;

// A frame that the recorded run saw: its function's name in the names, its file, the frame that called it, and its
// thread. Also where its steps start in the steps by frame, and how many it has
typedef struct
{
    unsigned int name;
    unsigned int file;
    unsigned int parent;
    unsigned int thread;
    unsigned int first;
    unsigned int count;
    unsigned int last;
    int seen;
} CliRecordedFrame;

// An exception raised: the step that raised it, and its type and message in the names
typedef struct
{
    unsigned int step;
    unsigned int type;
    unsigned int message;
} CliRecordedRaise;

// A recorded run, read from the recorder's lines in its file: its steps, its frames by number, and its steps by frame.
// Also its files, threads and raises, the names they take, and the lines that the code read them from. Also the
// program's exit code, and whether the recorder stopped short of the run's end
//
// The steps, frames, steps by frame, files, threads, raises, names and the text are parts of one movable cell, `cell`,
// that the replay owns. Each part is at its place from the cell's start. The code sizes each by a count of the file's
// lines by type before it reads them. It gives the cell back with the recorded run. Each part's `max` is what the count
// found. The text's lines end with zero bytes, and each is one text at the place that its step names
typedef struct
{
    char path[PATH_MAX_LEN];
    const CarcerMovableEntry *cell;
    unsigned long long text_at;
    unsigned long long size;
    unsigned long long steps_at;
    unsigned int step_count;
    unsigned int step_max;
    unsigned long long frames_at;
    unsigned int frame_max;
    unsigned long long by_frame_at;
    unsigned long long files_at;
    unsigned int file_count;
    unsigned int file_max;
    unsigned long long thread_ids_at;
    unsigned long long thread_names_at;
    unsigned int thread_count;
    unsigned int thread_max;
    unsigned long long raised_at;
    unsigned int raised_count;
    unsigned int raised_max;
    unsigned long long names_at;
    unsigned int used;
    unsigned long long names_max;
    int has_code;
    long long code;
    int cut;
} CliRecording;

// A value a frame's name contains as a step was about to run, the name and the value in a capacity of their own
typedef struct
{
    char name[256];
    char value[2048];
    int has;
} CliRecordedValue;

struct CliRecordingJsonCtx
{
    const Json *json;
    unsigned int id;
    unsigned long long *value;
};

struct CliRecordingPathCtx
{
    const char *path;
    char *key;
};

// The counts that a recorded run's lines give by their types, read off the text before the code reads the lines whole.
// That is the steps, and the frames by the largest number that a call or a line names. Also the files by the largest
// number that a file record names, the threads and the raises
typedef struct
{
    unsigned int steps;
    unsigned int frames;
    unsigned int files;
    unsigned int threads;
    unsigned int raises;
} ReadCounts;

// the max bytes of one line of the recorded run that the code reads
#define CLI_RECORDING_LINE_TEXT (1ULL << 20u)

// The tables of a recorded run during its read, in a cell of the read's own, with the text of the lines in another.
// That is each table's start, and where each stands from the cell's start, which the run's cell keeps. The code writes
// the tables and the text into the run's movable cell when the read ends
typedef struct
{
    unsigned char *cell;
    unsigned long long bytes;
    CliRecordedStep *steps;
    unsigned int *by_frame;
    CliRecordedFrame *frames;
    unsigned int *files;
    unsigned long long *thread_ids;
    unsigned int *thread_names;
    CliRecordedRaise *raised;
    char *names;
    char *text;
    unsigned long long size;
} ReadWork;

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long at;
    ReadCounts *counts;
    unsigned char **at_u8s;
    unsigned long long *part_at;
    unsigned long long bytes;
    CliRecording *recording;
    Json *json;
    unsigned int record;
    unsigned int at_u32;
    int slashed;
    const char *word_text;
    unsigned int thread;
    unsigned int serial;
    int *found;
    void *dst;
    unsigned long long offset;
    ReadWork *work;
} RecordingReadCtx;

// The values stored as the call reads the steps of a frame: a cell of `capacity` of them for `owner`, and how many
// there are
typedef struct
{
    CliRecordedValue *values;
    unsigned int capacity;
    unsigned int count;
    const CellOwner *owner;
} CliRecordedValues;

// The search of one name's history: the name, whether the step at hand changed it and the value it took
typedef struct
{
    const char *name;
    int found;
    char value[2048];
    int has;
} CliRecordedNeedle;

typedef struct
{
    const Json *json;
    unsigned int arguments;
    const char *name;
    unsigned long long *length;
    VerbaLinea *body;
    VerbaLinea *err_msg;
    Dap *dap;
    const char *command;
} RecordingAnswerCtx;

// a path as the replay compares it, into `key` (recording_replay.c)
void cli_replay_key(const CliRecordingPathCtx *args);

// whether node `id` of `json` is a whole number from 0 below 2^63, with it into `value` (recording_replay.c)
int cli_replay_integer(const CliRecordingJsonCtx *args);

// the work cell taken for the counts of its `size` bytes of `text`, with its parts set into it. The frames and files
// are zero, and the names are one empty name. The code keeps each part's place on the recorded run. Returns 1, or 0
// with no tables in the read
int replay_read_work_alloc(const RecordingReadCtx *args);

// the `size` bytes of `text`, one line of the recorded run, read into `json`, a tree sized to it. Returns its array, or
// JSON_NONE where the line is none or passes the max that a line holds
unsigned int replay_record_read(const RecordingReadCtx *args);

// the whole number at place `at` of a record, 0 where it contains none
unsigned long long replay_read_number(const RecordingReadCtx *args);

// whether the text at place `at` of a record is `word`
int replay_read_type(const RecordingReadCtx *args);

// the read's cells given back
void replay_read_work_released(const RecordingReadCtx *args);

// the tables and the text, written into one movable cell of the recorded run's, with the text after the tables. Returns
// 1, or 0 where the code cannot take the cell
int replay_read_stored(const RecordingReadCtx *args);

// a change applied to the values stored: the name's value taken out, and its new one put after the rest where it has
// one
void replay_read_value_append(const EachNameValueCfg *args);

void replay_read_on_find(const EachNameValueCfg *args);

// a string member of the arguments, its text and length, "" where it is none
const char *replay_answer_text(const RecordingAnswerCtx *args);

#endif
