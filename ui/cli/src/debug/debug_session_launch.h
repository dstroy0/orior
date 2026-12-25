// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session_launch.h: the calls of debug_session.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in debug_session.c.
#ifndef DEBUG_DEBUG_SESSION_LAUNCH_H
#define DEBUG_DEBUG_SESSION_LAUNCH_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/debug/debug.h"
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../tests/cargo_tests.h"
#include "../tests/test_runs.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "debug_internal.h"
#include "debug_start.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

typedef struct
{
    const Json *json;
    unsigned int object;
    const char *name;
    char *out;
    unsigned long long capacity;
    VerbaLinea *err_msg;
    unsigned long long parent;
    char *language;
    CliDebugSession *place;
    const char *root;
    unsigned int start;
    CliDebugPlan *plan;
    Json *to;
} DebugStartCtx;

typedef struct
{
    CliDebugSession *place;
    const char *root;
    const CliDebugPlan *plan;
    VerbaLinea *err_msg;
    const CliDebugSession *position_read;
    const CliDebugAnswer *answer;
    const Json *json;
    unsigned int options;
    CliDebugInfo *info;
    const CliDebugInfo *info_read;
    unsigned long long milliseconds;
} DebugLaunchCtx;

// the spaces that the call trims off a text
static const char s_spaces[] = " \t\n\r\f\v";

typedef struct
{
    const char *text;
    const char *ending;
    unsigned long long length;
    const char *const *names;
    const char *const *withs;
    unsigned int count;
    unsigned long long *size;
    unsigned long long *value;
    Json *to;
    const Json *json;
    unsigned int from;
    int numbered;
    unsigned long long *length_pointer;
    const char *one;
    const char *mark;
    unsigned long long mark_size;
    unsigned long long size_value;
} DebugArgumentsCtx;

typedef struct
{
    Json *manifest;
    const Json *json;
    unsigned int array;
    const char *text;
    const unsigned int *named;
    unsigned int count;
    VerbaLinea *out;
    unsigned int *named_out;
    unsigned int *words;
    const char *ahead;
    unsigned long long size;
    const char *path;
    char *out_capacity;
    char *stem;
    unsigned int named_value;
    unsigned int words_node;
    const char *out_text;
    const char *program;
    Words *words_words_pointer;
    VerbaLinea *err_msg;
    char (*folders)[PATH_MAX_LEN];
} DebugFindCtx;

// a string member `name` of the object `object` of `json`, into `out`, sized for `capacity`. 1, or 0 with the member
// named as absent where it is not a string, or as too long where it passes `capacity`
int debug_session_start_field(const DebugStartCtx *args);

// the attach to a debugger that listens at an address, and to the child that a session's program started
int debug_session_start_reach(const DebugStartCtx *args);

// what the session is, as the adapter's capabilities report what it can do, read into `info`
void debug_session_launch_info(const DebugLaunchCtx *args);

// whether `text` ends with `ending`, case aside
int debug_session_arguments_ends_with(const DebugArgumentsCtx *args);

// how many times `mark`, `mark_size` bytes, occurs in `size` bytes of `text`, each occurrence past the one before
unsigned long long debug_session_arguments_marks_counted(const DebugArgumentsCtx *args);

// whether a string is digits alone, its number into `value`: a number past 64 bits stays a string
int debug_session_arguments_digits(const DebugArgumentsCtx *args);

// a text trimmed of spaces at both ends: its start, its length into `length`
const char *debug_session_arguments_trim(const DebugArgumentsCtx *args);

// whether a pattern names a path, as one with a slash, a star or a dot that is not a module's dotted name does
int debug_session_arguments_names_path(const DebugArgumentsCtx *args);

// whether the array `array` of `json` contains the string `text`
int debug_session_find_contains(const DebugFindCtx *args);

// the names of the toolchains `named`, `count` of them, joined by the word "or" of the locale into `out`
void debug_session_find_names_join(const DebugFindCtx *args);

// the toolchains `named`, `count` of them, with the one of id `ahead` put first, the others in their order
void debug_session_find_ahead_first(const DebugFindCtx *args);

// the last lines of what a build wrote that are not blank, CLI_DEBUG_TAIL of them at max, joined by "\n" into `out`
void debug_session_find_tail(const DebugFindCtx *args);

// the extension that the file `path` names, lowercase, into `out`, sized for NAME_MAX_LEN. It is empty where the
// file has none. Also its name without its extension into `stem`, sized for PATH_MAX_LEN
void debug_session_find_name_parts(const DebugFindCtx *args);

#endif
