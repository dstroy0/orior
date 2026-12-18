// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_internal.h: what the Debug pane's sources share. That is the stores that its rows are in, the session that
// it follows, and the events that the sink stores for the view's thread. Also the helpers that fill the stores
// (debug_pane.c, debug_pane_rows.c, debug_pane_bar.c)
#ifndef DEBUG_PANE_INTERNAL_H
#define DEBUG_PANE_INTERNAL_H
#include "../text/typed.h"
#include "debug_pane.h"
#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

// the segments of the console's ring, a power of two over the lines it retains
#define DEBUG_CONSOLE_RING 8192u
EMBED_STATIC_ASSERT(MMGR_RING_POW2(DEBUG_CONSOLE_RING) && (DEBUG_CONSOLE_RING >= DEBUG_CONSOLE_LINES),
                    "the console ring's segments are a power of two over the lines retained");

typedef struct DebugDebugPaneCtx DebugDebugPaneCtx;

// no offset into a text cell: a text that the code could not store
#define DEBUG_PANE_NONE 0xffffffffffffffffULL

// One entry of a store: its type, its depth, its console line's type, and its line counted from 0. Also whether it
// opens, is open, failed and, for a console line, has its line end. Then four texts as offsets into the store's text
// cell with their bytes, the row's three and its key in the open set. Last, the adapter's reference of its frame or its
// children, and the session of a stored event
typedef struct
{
    unsigned int type;
    unsigned int depth;
    unsigned int line_type;
    unsigned int line;
    unsigned char opens;
    unsigned char open;
    unsigned char failed;
    unsigned char ended;
    unsigned long long text;
    unsigned long long text_length;
    unsigned long long second;
    unsigned long long second_length;
    unsigned long long third;
    unsigned long long third_length;
    unsigned long long key;
    unsigned long long key_length;
    long long reference;
} DebugPaneEntry;
// the bytes the console ring's entries take, the console's part of the rings block
#define DEBUG_CONSOLE_RING_BYTES ((unsigned long long)DEBUG_CONSOLE_RING * sizeof(DebugPaneEntry))

// A store: its entries in a movable cell, read and written one at a time, how many, and how many the cell carries. Or,
// for the console, its entries in one fixed cell that MMgr's ring lies over, its count the ring's segments in flight.
// Also its texts in a movable cell, each with its end after it, the used bytes and the bytes that the cell carries
typedef struct
{
    const CarcerMovableEntry *entry;
    DebugPaneEntry *ring_entry;
    unsigned int count;
    unsigned int capacity;
    mmgr_ring ring;
    const CarcerMovableEntry *text;
    unsigned long long used;
    unsigned long long size;
} DebugPaneStore;

// the place of the entry `at` in a store's entries cell, and no entry: an entry that the code could not put
#define DEBUG_PANE_ENTRY_AT(at_) ((unsigned long long)(at_) * sizeof(DebugPaneEntry))
#define DEBUG_PANE_NO_ENTRY 0xffffffffu

// The pane: the stores of the frames, the variables, the console's lines as a ring, and the watches' expressions. Also
// the open set's keys sorted by their bytes, with a key kept where its row's open state is the reverse of its first
// one. Then the field's text in Variables and in Console. Also
// the shown view, and the followed session and whether there is one. Its name, tool and language go as offsets into its
// own movable text cell. Then whether it steps back, whether it stopped, its thread and whether the code knows one, and
// the chosen frame.
//
// Also the status line in its own bytes with its end, and whether it reports a failure. Then the start that Restart
// begins again, empty where none is. Then the bar's flags, set as the state changes, where the wake goes, and the
// requests' table
typedef struct
{
    DebugPaneStore frames;
    DebugPaneStore variables;
    DebugPaneStore console;
    DebugPaneStore watches;
    DebugPaneStore flipped;
    Typed watch_typed;
    Typed console_typed;
    unsigned int view;
    unsigned long long session;
    int has_session;
    const CarcerMovableEntry *session_texts;
    unsigned long long name_length;
    unsigned long long tool_at;
    unsigned long long tool_length;
    unsigned long long language_at;
    unsigned long long language_length;
    int step_back;
    int paused;
    long long thread;
    int has_thread;
    unsigned int frame_at;
    char status[ERR_MSG_MAX_LEN];
    unsigned long long status_length;
    int status_failed;
    char start[ERR_MSG_MAX_LEN];
    unsigned char enabled[DEBUG_STEPS];
    unsigned char displayed[DEBUG_STEPS];
    void (*woken)(void);
    const DebugPaneRequestsNs *requests;
} DebugPaneState;

extern DebugPaneState g_debug_pane;

// `length` bytes of `text` put at the end of the store's text cell with an end after them. The code takes the cell anew
// at twice the live bytes where they outgrow it. Their offset, DEBUG_PANE_NONE where the cells cannot meet them
// (debug_pane.c)
unsigned long long debug_pane_text_put(const DebugDebugPaneCtx *args);
// an entry put after the store's last, all zero. The code takes the cell anew at twice its count where the entries
// outgrow it. Its place, DEBUG_PANE_NO_ENTRY where the cells cannot meet it
unsigned int debug_pane_entry_put(const DebugDebugPaneCtx *args);
// `length` bytes of the store's text at `offset` copied into `text_out` of `capacity` bytes with an end, cut to the
// capacity
void debug_pane_text_read(const DebugDebugPaneCtx *args);
// the store's cells released, with the store empty
void debug_pane_store_empty(const DebugDebugPaneCtx *args);
// the status line set to `length` bytes of `text`, a failure's where `failed`, in a cell sized to it (debug_pane.c)
void debug_pane_status_set(const DebugDebugPaneCtx *args);
// the status line set to the sentence of the followed session that runs, with its name and its tool
void debug_pane_running_said(const DebugDebugPaneCtx *args);
// the bar's flags set from the followed session: whether each step can act, and whether the bar shows it
// (debug_pane_bar.c)
void debug_pane_bar_settle(const DebugDebugPaneCtx *args);
// `length` bytes of `text` written to the console as `type`. A piece runs on into the last line of its type where that
// has no line end, and each line end ends a line. The oldest line goes once the console holds more than
// DEBUG_CONSOLE_LINES (debug_pane_rows.c)
void debug_pane_line_write(const DebugDebugPaneCtx *args);
// the chosen frame's variables read again into the store of Variables, each watch evaluated in it, for the tree at
// `root`
void debug_pane_variables_read(const DebugDebugPaneCtx *args);
// the frames of the stopped thread read into the store of Frames
void debug_pane_frames_read(const DebugDebugPaneCtx *args);
// the followed session let go, with `text` the status line, and every view's rows of it empty
void debug_pane_ended(const DebugDebugPaneCtx *args);
// a path that the adapter wrote, as the JSON string that the pane reads it as. It goes from the tree's top where it is
// under the tree that `context` carries, else as it came (debug_pane_rows.c)
void debug_pane_path_written(const DebugPathWrittenCfg *args);
struct DebugDebugPaneCtx
{
    DebugPaneStore *store;
    const char *text;
    unsigned long long length;
    unsigned int type;
    int failed;
    const char *root;
    unsigned int at;
    DebugPaneEntry *entry_out;
    const DebugPaneEntry *entry;
    unsigned long long offset;
    char *text_out;
    unsigned long long capacity;
};

typedef struct
{
    unsigned long long (*text_put)(const DebugDebugPaneCtx *args);
    unsigned int (*entry_put)(const DebugDebugPaneCtx *args);
    void (*text_read)(const DebugDebugPaneCtx *args);
    void (*store_empty)(const DebugDebugPaneCtx *args);
    void (*status_set)(const DebugDebugPaneCtx *args);
    void (*running_said)(const DebugDebugPaneCtx *args);
    void (*bar_settle)(const DebugDebugPaneCtx *args);
    void (*line_write)(const DebugDebugPaneCtx *args);
    void (*variables_read)(const DebugDebugPaneCtx *args);
    void (*frames_read)(const DebugDebugPaneCtx *args);
    void (*ended)(const DebugDebugPaneCtx *args);
} DebugPaneNs;
EMBED_TABLE_LAYOUT(DebugPaneNs, text_put, entry_put, text_read, store_empty, status_set, running_said, bar_settle,
                   line_write, variables_read, frames_read, ended);
EMBED_TABLE_STORAGE DebugPaneNs debug_pane_internal EMBED_UNUSED = {
    .text_put = debug_pane_text_put,
    .entry_put = debug_pane_entry_put,
    .text_read = debug_pane_text_read,
    .store_empty = debug_pane_store_empty,
    .status_set = debug_pane_status_set,
    .running_said = debug_pane_running_said,
    .bar_settle = debug_pane_bar_settle,
    .line_write = debug_pane_line_write,
    .variables_read = debug_pane_variables_read,
    .frames_read = debug_pane_frames_read,
    .ended = debug_pane_ended,
};

#endif
