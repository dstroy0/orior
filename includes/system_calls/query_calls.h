// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_calls.h: the calls that the platforms give the query (query_calls.c, windows_query.c, posix_query.c), the
// records that they take, and the tables that reach them. Also the query's bounds, its programs by role, and the
// loops' words that the platform builds with. The platform and the query take them from here
#ifndef QUERY_CALLS_H
#define QUERY_CALLS_H
#include "../bounds/bounds.h"
#include "../callback_cfg/callback_cfg.h"
#include "../file_defs/qry/qry_read.h"
#include "../file_defs/qry/writer/qry_member.h"
#include "../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

EMBED_BEGIN_DECLS

// the longest path the query names, and the longest line it prints, as the command line's (bounds.h)
#define QUERY_PATH_MAX_LEN CLI_PATH_MAX_LEN

#define QUERY_LINE_MAX_LEN CLI_ERR_MSG_MAX_LEN

// A program by what it is for
typedef enum
{
    // the C compiler that builds the tree's C programs: cc or gcc, or clang
    QUERY_ROLE_C,
    // the C++ compiler that compiles the code generator's .cu files as C++
    QUERY_ROLE_CXX,
    // nvcc, the vendor's compiler, and nvdisasm and cuobjdump beside it
    QUERY_ROLE_NVCC,
    QUERY_ROLE_NVDISASM,
    QUERY_ROLE_CUOBJDUMP,
    // cl, the host compiler nvcc calls on Windows
    QUERY_ROLE_CL,
    // the tree's Python
    QUERY_ROLE_PYTHON,
    // nvidia-smi, which reports whether the part is free
    QUERY_ROLE_NVIDIA_SMI,
    // docker, which runs the harness's images; curl, which fetches the vendor's archives; tar, which unpacks them
    QUERY_ROLE_DOCKER,
    QUERY_ROLE_CURL,
    QUERY_ROLE_TAR,
    QUERY_ROLE_COUNT
} QueryRole;

typedef struct
{
    void *context;
    QueryRole role;
    char *path;
    size_t capacity;
    VerbaLinea *err_msg;
} QueryEachRolePathCapacityErrMsgCfg;

// Where the code finds the query's programs. The program of a role goes into `path`, sized for `capacity`: 1, or 0
// with why written into `err_msg`. That why says in words what to do where the code did not find the program. Also
// the PATH that every program the query starts runs with
typedef struct
{
    int (*program)(const QueryEachRolePathCapacityErrMsgCfg *args);
    const char *(*run_path)(void *context);
    void *context;
} QueryPrograms;

// what a line printed goes to: `length` bytes of `text`, one line without its end
typedef struct
{
    void (*print)(const CliEachLineSizeCfg *args);
    void *context;
} QuerySink;

// Which of a run's files stay as the run leaves them: every one, none, or each confirmed
typedef enum
{
    QUERY_LEAVE_ALL,
    QUERY_LEAVE_NONE,
    QUERY_LEAVE_PROMPT
} QueryLeave;

// the answer for one file: this one left or not, or every one from here on
typedef enum
{
    QUERY_ANSWER_YES,
    QUERY_ANSWER_NO,
    QUERY_ANSWER_ALL,
    QUERY_ANSWER_NONE
} QueryAnswer;

// whoever answers for a file: whether the file at `path` stays as the run leaves it, its difference displayed
typedef struct
{
    QueryAnswer (*prompt)(const CliEachPathCfg *args);
    void *context;
} QueryPrompter;

typedef struct QueryCountNameCtx QueryCountNameCtx;
typedef struct QueryNameCapacityCtx QueryNameCapacityCtx;
typedef struct QueryFolderContextCtx QueryFolderContextCtx;
typedef struct QueryPathTreeCtx QueryPathTreeCtx;
typedef struct QueryCountFolderCtx QueryCountFolderCtx;
typedef struct QueryNameBytesCtx QueryNameBytesCtx;
typedef struct QueryWordsNameCtx QueryWordsNameCtx;
typedef struct QueryContextErrMsgCtx QueryContextErrMsgCtx;
typedef struct QueryContextErrMsgRunCtx QueryContextErrMsgRunCtx;
typedef struct QueryErrMsgRootCtx QueryErrMsgRootCtx;
typedef struct QueryPathBytesSizeCtx QueryPathBytesSizeCtx;
typedef struct QueryCapacityPathNameCtx QueryCapacityPathNameCtx;
typedef struct QueryCapacityQryPathCtx QueryCapacityQryPathCtx;
typedef struct QueryStartedCtx QueryStartedCtx;
typedef struct QueryCountErrMsgCtx QueryCountErrMsgCtx;
typedef struct QueryFolderNumberCtx QueryFolderNumberCtx;
typedef struct QueryFromWriterCtx QueryFromWriterCtx;
typedef struct QueryContextUnderCtx QueryContextUnderCtx;
typedef struct QueryCapacityRootCtx QueryCapacityRootCtx;
typedef struct QueryNameValueCtx QueryNameValueCtx;
typedef struct QueryFolderEachCtx QueryFolderEachCtx;
typedef struct QueryFolderCapacityCtx QueryFolderCapacityCtx;
typedef struct QueryCapacityPathCtx QueryCapacityPathCtx;
typedef struct QueryProcessPieceCtx QueryProcessPieceCtx;
typedef struct QueryErrorsCtx QueryErrorsCtx;
typedef struct QueryWriterCtx QueryWriterCtx;
typedef struct QueryNameCtx QueryNameCtx;
typedef struct QueryNameOutCtx QueryNameOutCtx;
typedef struct QueryFromCtx QueryFromCtx;
typedef struct QueryPathSecondsCtx QueryPathSecondsCtx;
typedef struct QueryPathSecondsTypeCtx QueryPathSecondsTypeCtx;
typedef struct QueryPathsCtx QueryPathsCtx;
typedef struct QueryTextCtx QueryTextCtx;
typedef struct QueryFolderMaxCtx QueryFolderMaxCtx;
typedef struct QueryFolderRunsCtx QueryFolderRunsCtx;
typedef struct QueryCapacityLineCtx QueryCapacityLineCtx;
typedef struct QueryErrMsgWriterCtx QueryErrMsgWriterCtx;
typedef struct QueryMillisecondsCtx QueryMillisecondsCtx;
typedef struct QueryProcessCtx QueryProcessCtx;

#define QUERY_SETTINGS_MAX 8u

#define QUERY_WORDS_MAX 64u

// A list of paths, each in a row of QUERY_PATH_MAX_LEN, in a cell of `capacity` taken at its max with
// query_paths_alloc and released through buf_release
typedef struct
{
    char (*path)[QUERY_PATH_MAX_LEN];
    unsigned int count;
    unsigned int capacity;
} QueryPaths;

// The writer of one run: its program, its .qry, and the top of the tree that every current file is under. Also the PATH
// that every program of the run runs with, and 1 in `member` while this process is a member of the run
typedef struct
{
    char binary[QUERY_PATH_MAX_LEN];
    char qry[QUERY_PATH_MAX_LEN];
    char top[QUERY_PATH_MAX_LEN];
    const char *path;
    int member;
} QueryWriter;

// One run, started by this process or joined: its folder, its writer, and the writer's process where this process
// started it. Also the files that it read and may leave
typedef struct
{
    char folder[QUERY_PATH_MAX_LEN];
    QueryWriter writer;
    unsigned long long process;
    int joined;
    QueryPaths read;
    QueryPaths left;
} QueryRun;

// One setting of a context, a record of the run appended before a program starts: its name and its blob
typedef struct
{
    const char *name;
    const void *blob;
    unsigned long long size;
} QuerySetting;

// What every loop runs under: the tree, where the code finds its programs, where its lines go, and how the code decides
// the run's leaves. Also the settings that its programs read from the run. Also the run that a loop of many steps
// opened, the course's, which every step joins. An empty `open` means that each loop opens its own
typedef struct
{
    const char *root;
    const QueryPrograms *programs;
    QuerySink sink;
    QueryLeave leave;
    QueryPrompter prompter;
    QuerySetting setting[QUERY_SETTINGS_MAX];
    unsigned int settings;
    char open[QUERY_PATH_MAX_LEN];
} QueryContext;

#define QUERY_OUTPUT_OWN 2

#define QUERY_OUTPUT_PIPED_ALONE 3

// a process started with `words`, the program first and NULL after the last, in `folder`. Its standard input is
// nothing, and its output and errors go where `output` says (query_calls.c)
int query_process_start(const QueryStartedCtx *args);
// a piece of its output, read, 0 at its end (query_calls.c)
unsigned long long query_process_read(const QueryProcessPieceCtx *args);
// the process waited on. Returns its exit code, or -1 where a signal ended it (query_calls.c)
long long query_process_wait(const QueryProcessCtx *args);
// the max bytes of one environment variable's value as UTF-8 with its zero. Windows stores 32767 characters of UTF-16
// in one, each at max three bytes of UTF-8. A POSIX system's is no longer than that in practice
#define QUERY_ENVIRONMENT_MAX_LEN ((32767u * 3u) + 1u)

// an environment variable of this process, set, which every process that it starts after inherits (query_calls.c)
int query_environment_set(const QueryNameCtx *args);
// an environment variable of this process, read into `value`, sized for `capacity`: 1, or 0 where it has no value or
// does not fit (query_calls.c)
int query_environment_read(const QueryNameValueCtx *args);
// the variable `name`, written after what `out` holds, with nothing written where it has no value: 1, or 0 where it has
// no value or does not fit (query_calls.c)
int query_environment_write(const QueryNameOutCtx *args);
// each entry of `folder` passed to `each` by its name, with 1 where it is a folder. Returns 0 where the code could not
// read the folder (query_calls.c)
int query_folder_each(const QueryFolderEachCtx *args);
// `folder` made with every folder above it; the file or the folder at `path` removed whole, a read-only file among them
int query_folder_init(const QueryFolderContextCtx *args);
int query_remove(const QueryPathSecondsCtx *args);
// the file at `from` copied whole to `to`; moved to `to`, any file there replaced
int query_file_copy(const QueryFromCtx *args);
int query_file_rename(const QueryFromCtx *args);
// `size` bytes at `bytes` written whole as the file at `path`, for a program outside the run that reads it from the
// disk: a compiler's source
int query_file_write(const QueryPathBytesSizeCtx *args);
// 1 where `path` is a file (windows_query.c, posix_query.c)
int query_is_file(const QueryPathSecondsCtx *args);
// 1 where `path` is a folder (query_calls.c)
int query_is_folder(const QueryPathSecondsCtx *args);
// the moment that the file at `path` last changed, in seconds since 1970 (windows_query.c, posix_query.c)
int query_modify(const QueryPathSecondsCtx *args);
// the moment now, read off the system clock as universal time (query_calls.c)
unsigned long long query_now(void);
// the moment that the file at `path` last changed, set to `seconds` since 1970: 1, or 0 where the code could not set it
// (windows_query.c, posix_query.c)
int query_modified_set(const QueryPathSecondsTypeCtx *args);
// this thread paused `milliseconds`
void query_pause(const QueryMillisecondsCtx *args);
// `path` as a full path, without the `\\?\` prefix Windows gives a canonical one, into `full`, sized for `capacity`
int query_path_full(const QueryCapacityPathCtx *args);
// 1 where the standard input is a terminal, and 0 where this thread has a sink (windows_query.c, posix_query.c)
int query_terminal_is(void);
// A line read from the standard input into `line`, sized for `capacity`, as much of it as fits and a 0 after, as
// snprintf writes. Returns the line's whole length, `capacity` or more where the code cut it, or QRY_MEMBER_UNREAD at
// the input's end. A thread with a sink reads no input, and gets QRY_MEMBER_UNREAD (windows_query.c, posix_query.c)
unsigned long long query_terminal_line_read(const QueryCapacityLineCtx *args);
// The `length` bytes of `text` written to the standard output, or to its errors. Where this thread has a sink, the
// bytes go to the sink in place of them (windows_query.c, posix_query.c)
void query_terminal_write(const QueryErrorsCtx *args);
// The sink of this thread's writes to the terminal set to `sink`, or taken away where `sink` is NULL. The output goes
// into `sink`, and the errors go into `errors_sink`, or into `sink` where that is NULL. A line that ends goes to the
// flush of its line (query_calls.c)
void query_terminal_sink(const QueryErrorsCtx *args);
// 1 where this thread has a sink and the bytes of `text` went into it, else 0 (query_calls.c)
int query_terminal_sunk(const QueryErrorsCtx *args);
// 1 where this thread has a sink, else 0 (query_calls.c)
int query_terminal_sinks(void);

// the writer's words (writer.c, writer_records.c)
int query_writer_start(const QueryWriterCtx *args);
int query_writer_init(const QueryWriterCtx *args);
int query_writer_runs(const QueryWriterCtx *args);
int query_writer_join(const QueryErrMsgWriterCtx *args);
int query_writer_is_member(const QueryCountNameCtx *args);
void query_writer_part(const QueryErrMsgWriterCtx *args);
int query_writer_stop(const QueryErrMsgWriterCtx *args);
int query_writer_append(const QueryNameBytesCtx *args);
int query_writer_latest(const QueryCountNameCtx *args);
int query_writer_file(const QueryPathBytesSizeCtx *args);
int query_writer_leave(const QueryPathBytesSizeCtx *args);
// The file at `path` let go by the run (qry_member_let_go), so that it is the disk's file again. `bytes` and `size` go
// unread. 1, or 0 with why in `err_msg` (writer.c)
int query_writer_let_go(const QueryPathBytesSizeCtx *args);
int query_writer_records_import(const QueryCountNameCtx *args);
int query_writer_records_import_list(const QueryFromWriterCtx *args);
int query_writer_read(const QueryCountNameCtx *args);
// every record of `name` joined, as query_writer_read joins them, in a cell of their size with a 0 after, with their
// size into `size`. Returns the cell, or NULL where none was there or the code could not take the cell
// (writer_records.c)
char *query_writer_read_alloc(const QueryCountNameCtx *args);
int query_writer_current(const QueryCountNameCtx *args);
int query_writer_tee(const QueryWordsNameCtx *args);

// The runs of a folder, newest first: each run's number and path, `count` of them, each in a cell of their count
typedef struct
{
    unsigned long long *number;
    char (*path)[QUERY_PATH_MAX_LEN];
    unsigned int count;
} QueryRuns;

// the runs of a folder and a run's lifecycle (query_run.c, run_folder.c). The first calls count the runs of `folder`,
// and take them into `runs`: 1, or 0 where the cells cannot meet them
unsigned int query_runs_each(const QueryFolderNumberCtx *args);
unsigned int query_runs_count(const QueryFolderMaxCtx *args);
int query_runs_alloc(const QueryFolderRunsCtx *args);
void query_next_name(const QueryFolderCapacityCtx *args);
void query_by_name(const QueryCapacityPathNameCtx *args);
int query_open(const QueryCapacityQryPathCtx *args);
int query_crystal(const QueryCapacityRootCtx *args);
unsigned int query_retain_max(void);
void query_runs_prune(const QueryFolderMaxCtx *args);
int query_run_start(const QueryFolderContextCtx *args);
int query_run_joining(const QueryErrMsgRootCtx *args);
int query_run_files_add(const QueryCountFolderCtx *args);
int query_run_read(const QueryCountErrMsgCtx *args);
void query_run_leave(const QueryCountErrMsgCtx *args);
int query_run_end(const QueryContextErrMsgRunCtx *args);
int query_run_stop(const QueryContextErrMsgRunCtx *args);

struct QueryCountNameCtx
{
    unsigned int count;
    const char *name;
    const char *path;
    const char *from;
    const QueryWriter *writer;
    VerbaLinea *err_msg;
    const unsigned char **bytes_u8s;
    unsigned long long *size_pointer;
    const char *const *names;
    VerbaLinea *joined;
};

struct QueryFolderContextCtx
{
    const char *folder;
    QueryContext *context;
    VerbaLinea *err_msg;
    const char *root;
    QueryRun *run;
    const QueryPrograms *programs;
};

struct QueryCountFolderCtx
{
    unsigned int count;
    const char *folder;
    VerbaLinea *err_msg;
    const char *crystal;
    QueryRun *run;
    const char *const *files;
};

struct QueryNameBytesCtx
{
    const char *name;
    const void *bytes;
    unsigned long long size;
    const QueryWriter *writer;
    VerbaLinea *err_msg;
    unsigned int priority;
};

struct QueryWordsNameCtx
{
    const char *const *words;
    const char *name;
    QueryContext *context;
    const QueryWriter *writer;
    VerbaLinea *err_msg;
    long long *code;
};

struct QueryContextErrMsgRunCtx
{
    QueryContext *context;
    VerbaLinea *err_msg;
    QueryRun *run;
    QueryLeave leave;
    QueryPrompter prompter;
};

struct QueryErrMsgRootCtx
{
    VerbaLinea *err_msg;
    const char *root;
    QueryRun *run;
    const QueryPrograms *programs;
    const char *qry;
};

struct QueryPathBytesSizeCtx
{
    const char *path;
    const void *bytes;
    unsigned long long size;
    const QueryWriter *writer;
    VerbaLinea *err_msg;
};

struct QueryCapacityPathNameCtx
{
    size_t capacity;
    const char *path;
    char *name_out;
    const char *top;
};

struct QueryCapacityQryPathCtx
{
    size_t capacity;
    const char *qry_path;
    const char *crystal;
    char *named;
};

struct QueryStartedCtx
{
    PlatformProgram *started;
    const char *const *words;
    const char *folder;
    int output;
};

struct QueryCountErrMsgCtx
{
    unsigned int count;
    VerbaLinea *err_msg;
    QueryRun *run;
    const char *const *paths_characters;
};

struct QueryFolderNumberCtx
{
    const char *folder;
    unsigned long long *number;
    char (*path_callback)[QUERY_PATH_MAX_LEN];
    unsigned int capacity_u32;
};

struct QueryFromWriterCtx
{
    const char *from;
    const QueryWriter *writer;
    VerbaLinea *err_msg;
    const char *list_entries;
};

struct QueryCapacityRootCtx
{
    size_t capacity;
    const char *root;
    char *program;
};

struct QueryNameValueCtx
{
    const char *name;
    char *value_out;
    size_t capacity;
};

struct QueryFolderEachCtx
{
    const char *folder;
    void (*each)(const CliEachNameIsFolderCfg *args);
    void *context_bytess;
};

struct QueryFolderCapacityCtx
{
    const char *folder;
    size_t capacity;
    char *name_out;
};

struct QueryCapacityPathCtx
{
    size_t capacity;
    const char *path;
    char *full;
};

struct QueryProcessPieceCtx
{
    const PlatformProgram *process;
    char *piece;
    unsigned long long capacity_u64;
};

struct QueryErrorsCtx
{
    int errors;
    const char *text;
    unsigned long long length;
    VerbaLinea *sink;
    VerbaLinea *errors_sink;
};

struct QueryWriterCtx
{
    const QueryWriter *writer;
    unsigned long long *process_u64s;
    VerbaLinea *err_msg;
};

struct QueryNameCtx
{
    const char *name;
    const char *value;
};

struct QueryNameOutCtx
{
    const char *name;
    VerbaLinea *out;
};

struct QueryFromCtx
{
    const char *from;
    const char *to;
};

struct QueryPathSecondsCtx
{
    const char *path;
    unsigned long long *seconds;
};

struct QueryPathSecondsTypeCtx
{
    const char *path;
    unsigned long long seconds_value;
};

struct QueryFolderMaxCtx
{
    const char *folder;
    unsigned int max;
};

struct QueryFolderRunsCtx
{
    const char *folder;
    QueryRuns *runs;
};

struct QueryCapacityLineCtx
{
    size_t capacity;
    char *line;
};

struct QueryErrMsgWriterCtx
{
    VerbaLinea *err_msg;
    QueryWriter *writer_out;
};

struct QueryMillisecondsCtx
{
    unsigned int milliseconds;
};

struct QueryProcessCtx
{
    PlatformProgram *process_out;
};

typedef struct
{
    int (*process_start)(const QueryStartedCtx *args);
} QueryStartedNs;
EMBED_TABLE_LAYOUT(QueryStartedNs, process_start);
EMBED_TABLE_STORAGE QueryStartedNs query_started_internal EMBED_UNUSED = {
    .process_start = query_process_start,
};

typedef struct
{
    unsigned long long (*process_read)(const QueryProcessPieceCtx *args);
} QueryProcessPieceNs;
EMBED_TABLE_LAYOUT(QueryProcessPieceNs, process_read);
EMBED_TABLE_STORAGE QueryProcessPieceNs query_process_piece_internal EMBED_UNUSED = {
    .process_read = query_process_read,
};

typedef struct
{
    long long (*process_wait)(const QueryProcessCtx *args);
} QueryProcessNs;
EMBED_TABLE_LAYOUT(QueryProcessNs, process_wait);
EMBED_TABLE_STORAGE QueryProcessNs query_process_internal EMBED_UNUSED = {
    .process_wait = query_process_wait,
};

typedef struct
{
    void (*terminal_write)(const QueryErrorsCtx *args);
    void (*terminal_sink)(const QueryErrorsCtx *args);
} QueryErrorsNs;
EMBED_TABLE_LAYOUT(QueryErrorsNs, terminal_write, terminal_sink);
EMBED_TABLE_STORAGE QueryErrorsNs query_errors_internal EMBED_UNUSED = {
    .terminal_write = query_terminal_write,
    .terminal_sink = query_terminal_sink,
};

typedef struct
{
    int (*environment_read)(const QueryNameValueCtx *args);
} QueryNameValueNs;
EMBED_TABLE_LAYOUT(QueryNameValueNs, environment_read);
EMBED_TABLE_STORAGE QueryNameValueNs query_name_value_internal EMBED_UNUSED = {
    .environment_read = query_environment_read,
};

typedef struct
{
    int (*folder_each)(const QueryFolderEachCtx *args);
} QueryFolderEachNs;
EMBED_TABLE_LAYOUT(QueryFolderEachNs, folder_each);
EMBED_TABLE_STORAGE QueryFolderEachNs query_folder_each_internal EMBED_UNUSED = {
    .folder_each = query_folder_each,
};

typedef struct
{
    int (*folder_init)(const QueryFolderContextCtx *args);
    int (*run_start)(const QueryFolderContextCtx *args);
} QueryFolderContextNs;
EMBED_TABLE_LAYOUT(QueryFolderContextNs, folder_init, run_start);
EMBED_TABLE_STORAGE QueryFolderContextNs query_folder_context_internal EMBED_UNUSED = {
    .folder_init = query_folder_init,
    .run_start = query_run_start,
};

typedef struct
{
    int (*remove)(const QueryPathSecondsCtx *args);
    int (*is_file)(const QueryPathSecondsCtx *args);
    int (*is_folder)(const QueryPathSecondsCtx *args);
    int (*modify)(const QueryPathSecondsCtx *args);
} QueryPathSecondsNs;
EMBED_TABLE_LAYOUT(QueryPathSecondsNs, remove, is_file, is_folder, modify);
EMBED_TABLE_STORAGE QueryPathSecondsNs query_path_seconds_internal EMBED_UNUSED = {
    .remove = query_remove,
    .is_file = query_is_file,
    .is_folder = query_is_folder,
    .modify = query_modify,
};

typedef struct
{
    int (*file_copy)(const QueryFromCtx *args);
    int (*file_rename)(const QueryFromCtx *args);
} QueryFromNs;
EMBED_TABLE_LAYOUT(QueryFromNs, file_copy, file_rename);
EMBED_TABLE_STORAGE QueryFromNs query_from_internal EMBED_UNUSED = {
    .file_copy = query_file_copy,
    .file_rename = query_file_rename,
};

typedef struct
{
    int (*file_write)(const QueryPathBytesSizeCtx *args);
    int (*writer_file)(const QueryPathBytesSizeCtx *args);
    int (*writer_leave)(const QueryPathBytesSizeCtx *args);
    int (*writer_let_go)(const QueryPathBytesSizeCtx *args);
} QueryPathBytesSizeNs;
EMBED_TABLE_LAYOUT(QueryPathBytesSizeNs, file_write, writer_file, writer_leave, writer_let_go);
EMBED_TABLE_STORAGE QueryPathBytesSizeNs query_path_bytes_size_internal EMBED_UNUSED = {
    .file_write = query_file_write,
    .writer_file = query_writer_file,
    .writer_leave = query_writer_leave,
    .writer_let_go = query_writer_let_go,
};

typedef struct
{
    void (*pause)(const QueryMillisecondsCtx *args);
} QueryMillisecondsNs;
EMBED_TABLE_LAYOUT(QueryMillisecondsNs, pause);
EMBED_TABLE_STORAGE QueryMillisecondsNs query_milliseconds_internal EMBED_UNUSED = {
    .pause = query_pause,
};

typedef struct QueryLoopsWordsWordsTransportCfg QueryLoopsWordsWordsTransportCfg;
typedef struct QueryLoopsFolderCfg QueryLoopsFolderCfg;
typedef struct QueryLoopsContextFolderCfg QueryLoopsContextFolderCfg;
typedef struct QueryLoopsContextErrMsgPartCfg QueryLoopsContextErrMsgPartCfg;
typedef struct QueryLoopsErrMsgContextWordsCfg QueryLoopsErrMsgContextWordsCfg;
typedef struct QueryLoopsContextErrMsgNameRunCfg QueryLoopsContextErrMsgNameRunCfg;
typedef struct QueryLoopsErrMsgWordsCountInputCfg QueryLoopsErrMsgWordsCountInputCfg;
typedef struct QueryLoopsContextErrMsgNameCfg QueryLoopsContextErrMsgNameCfg;
typedef struct QueryLoopsRootTypesCfg QueryLoopsRootTypesCfg;
typedef struct QueryLoopsContextErrMsgCfg QueryLoopsContextErrMsgCfg;
typedef struct QueryLoopsErrMsgWordsCfg QueryLoopsErrMsgWordsCfg;
typedef struct QueryLoopsContextErrMsgRulesetsCfg QueryLoopsContextErrMsgRulesetsCfg;
typedef struct QueryLoopsContextRunCfg QueryLoopsContextRunCfg;
typedef struct QueryLoopsErrMsgContextCfg QueryLoopsErrMsgContextCfg;
typedef struct QueryLoopsErrMsgWordsCountCfg QueryLoopsErrMsgWordsCountCfg;
typedef struct QueryLoopsErrMsgWordsCountModeCfg QueryLoopsErrMsgWordsCountModeCfg;
typedef struct QueryLoopsRootCfg QueryLoopsRootCfg;
typedef struct QueryLoopsErrMsgCfg QueryLoopsErrMsgCfg;
typedef struct QueryLoopsCuCfg QueryLoopsCuCfg;
typedef struct QueryLoopsContextCfg QueryLoopsContextCfg;
typedef struct QueryLoopsWordsWordsCfg QueryLoopsWordsWordsCfg;
typedef struct QueryLoopsWordsWordsTextCfg QueryLoopsWordsWordsTextCfg;
typedef struct QueryLoopsCfg QueryLoopsCfg;

// A list of words for a program: the words, NULL after the last
typedef struct
{
    const char *word_text[QUERY_WORDS_MAX + 1u];
    unsigned int count;
} QueryWords;

// `word` added to `words`; a copy of `text` added to `words`, stored in the ring of composed texts
void query_words_add(const QueryLoopsWordsWordsCfg *args);
void query_words_text(const QueryLoopsWordsWordsTextCfg *args);

// What each system adds to a build of nvcc's (platform/windows.c, platform/posix.c). First the host compiler that
// nvcc takes, as `-ccbin` and the folder cl is in, where `programs` finds cl on Windows. `msvc` adds the flags that
// cl compiles C11 with.
//
// Then the engine's objects that a link of the engine takes, from the list in the folder `engine`. They go into
// `objects`, at max QUERY_WORDS_MAX, and their text into a cell that `text` holds. The result is their count. Then the
// link of the engine in `engine` added to `words`, its `count` objects first where it has them
typedef struct
{
    QueryWords *words;
    const QueryPrograms *programs;
    int msvc;
    const char *engine;
    const char **objects;
    char **text;
    unsigned int count;
} QueryNvccCtx;
void query_nvcc_host(const QueryNvccCtx *args);
unsigned int query_engine_objects(const QueryNvccCtx *args);
void query_engine_link(const QueryNvccCtx *args);

struct QueryLoopsWordsWordsCfg
{
    QueryWords *words_words_pointer;
    const char *word_text;
};

struct QueryLoopsWordsWordsTextCfg
{
    QueryWords *words_words_pointer;
    const char *text;
};

typedef struct
{
    void (*words_add)(const QueryLoopsWordsWordsCfg *args);
} QueryLoopsWordsWordsNs;
EMBED_TABLE_LAYOUT(QueryLoopsWordsWordsNs, words_add);
EMBED_TABLE_STORAGE QueryLoopsWordsWordsNs query_loops_words_words EMBED_UNUSED = {
    .words_add = query_words_add,
};

typedef struct
{
    void (*words_text)(const QueryLoopsWordsWordsTextCfg *args);
} QueryLoopsWordsWordsTextNs;
EMBED_TABLE_LAYOUT(QueryLoopsWordsWordsTextNs, words_text);
EMBED_TABLE_STORAGE QueryLoopsWordsWordsTextNs query_loops_words_words_text EMBED_UNUSED = {
    .words_text = query_words_text,
};

// the max groups of patterns that a tool's C or C++ sources come in, and the max sources that one tool compiles
#define QUERY_TOOL_GROUPS 4u

// One program of the tree: its name, and its C sources, compiled with the C compiler and `c_flags`, in groups of
// patterns. Also the sources compiled as C++ with `-x c++` and `cxx_flags`, the code generator's .cu files. Then the
// sources compiled as C++ by their extension, .cpp, and 1 where the link takes the file definitions as C sources. Then
// the base-name prefixes of sources that the patterns skip, and the include folders, from the top of the tree.
//
// Then the words that the linker gets after the objects, with the C++ compiler as the linker where any C++ source is
// there. Then the folders whose .h files make the binary stale when newer, beyond the sources' own folders.
//
// Last, the .cu files of a program that reaches the device through platform_device.h, or NULL. nvcc compiles each in
// two passes, as exact_types_device_program does. The host pass gives an object that the link takes. The device link
// takes the device pass of these files, of MMgr's line and of the cellblock. It writes <stem>.sm_<arch>.cubin beside
// the binary. Every list ends at NULL
typedef struct
{
    const char *name;
    const char *const *c[QUERY_TOOL_GROUPS];
    const char *const *cxx[QUERY_TOOL_GROUPS];
    const char *const *cxx_tool;
    int file_defs;
    const char *const *skip;
    const char *const *includes;
    const char *const *c_flags;
    const char *const *cxx_flags;
    const char *const *link;
    const char *const *headers;
    const char *const *device;
} QueryTool;

extern const char *const g_query_file_defs[];
extern const char *const g_query_file_defs_headers[];
// MMgr's sources, which every tool links. Its include folders and settings are in query_internal.h
extern const char *const g_query_mmgr[];
// the words every program's link ends with, after the tool's own
extern const char *const g_query_mmgr_link[];
// the link words of a static program with threads, from the platform's unit. The tool's own words hold them
extern const char *const g_query_threads_link[];
// every tool, the last one's name NULL
extern const QueryTool g_query_tools[];

EMBED_END_DECLS

struct QueryNameCapacityCtx
{
    const char *name;
    size_t capacity;
    VerbaLinea *err_msg;
    const char *root;
    const QueryPrograms *programs;
    char *binary;
    const char *out_text;
};

struct QueryPathTreeCtx
{
    const char *path;
    const unsigned char *tree;
    unsigned long long tree_size;
    const unsigned char *stored;
    unsigned long long stored_size;
    VerbaLinea *displayed;
};

struct QueryContextErrMsgCtx
{
    QueryContext *context;
    VerbaLinea *err_msg;
    QueryLeave leave;
    QueryPrompter prompter;
    const QueryRun *run_read;
};

struct QueryContextUnderCtx
{
    const QueryContext *context_read;
    const char *under;
    char *path_out;
};

struct QueryPathsCtx
{
    QueryPaths *paths;
    unsigned int count;
};

struct QueryTextCtx
{
    const char *text;
    QueryContext *context;
};

// The part's files in the tree and the vendor's tables
typedef struct
{
    char machine[QUERY_PATH_MAX_LEN];
    char costs[QUERY_PATH_MAX_LEN];
    char record[QUERY_PATH_MAX_LEN];
    char faulted[QUERY_PATH_MAX_LEN];
    char layout[QUERY_PATH_MAX_LEN];
    char mnemonics[QUERY_PATH_MAX_LEN];
    char fields[QUERY_PATH_MAX_LEN];
} QueryFiles;

// the max bytes of a name the table contains whole
#define QUERY_NAME_MAX_LEN 64u

// The vendor's reading of the stick, each file where the stick's folder stores it
typedef struct
{
    char out[QUERY_PATH_MAX_LEN];
    char cu[QUERY_PATH_MAX_LEN];
    char cu_new[QUERY_PATH_MAX_LEN];
    char tsv[QUERY_PATH_MAX_LEN];
    char cubin[QUERY_PATH_MAX_LEN];
    char sass[QUERY_PATH_MAX_LEN];
} QueryStickPaths;

struct QueryLoopsWordsWordsTransportCfg
{
    QueryWords *words_words_pointer;
    const char *transport;
    const char *cross;
    const char *nvdisasm;
    const char *machine;
    const char *layout;
    const char *faulted;
    int lessons;
};

struct QueryLoopsFolderCfg
{
    const char *folder;
    const char *name;
    const char *own;
    const QueryWriter *writer;
    const char *crystal;
    char *found;
    size_t capacity;
};

struct QueryLoopsContextFolderCfg
{
    QueryContext *context;
    const char *folder;
    VerbaLinea *err_msg;
    const QueryRun *run;
    const char *pattern;
    const char *prefix;
    const char *architecture;
};

struct QueryLoopsContextErrMsgPartCfg
{
    QueryContext *context;
    VerbaLinea *err_msg;
    const char *part;
    const char *to;
    int dry;
    const char *seed;
    const char *trace;
};

struct QueryLoopsErrMsgContextWordsCfg
{
    VerbaLinea *err_msg;
    const QueryContext *context_read;
    const char *const *words;
    unsigned int count;
    const char **names_characters;
    unsigned int *named_u32s;
    int *dry_pointer;
};

struct QueryLoopsContextErrMsgNameRunCfg
{
    QueryContext *context;
    VerbaLinea *err_msg;
    const char *name;
    const QueryRun *run;
    const char *const *words;
    long long *code;
};

struct QueryLoopsErrMsgWordsCountInputCfg
{
    VerbaLinea *err_msg;
    const char **words_read;
    unsigned int *count_pointer;
    int *supplied;
    QueryLeave *leave;
};

struct QueryLoopsContextErrMsgNameCfg
{
    QueryContext *context;
    VerbaLinea *err_msg;
    const char *name;
    const char *const *words;
    unsigned int count;
};

struct QueryLoopsRootTypesCfg
{
    const char *root;
    const char *const *types;
    unsigned int type_count;
    char (*names)[QUERY_NAME_MAX_LEN];
    const char **named;
};

struct QueryLoopsContextErrMsgCfg
{
    QueryContext *context;
    VerbaLinea *err_msg;
    const QueryRun *run;
    const char *base;
};

struct QueryLoopsErrMsgWordsCfg
{
    VerbaLinea *err_msg;
    const char *const *words;
    unsigned int count;
    const char **base_pointer;
};

struct QueryLoopsContextErrMsgRulesetsCfg
{
    QueryContext *context;
    VerbaLinea *err_msg;
    const char *const *rulesets;
    unsigned int count;
};

struct QueryLoopsContextRunCfg
{
    QueryContext *context;
    QueryRun *run_out;
    const char *folder;
    VerbaLinea *err_msg;
};

struct QueryLoopsErrMsgContextCfg
{
    VerbaLinea *err_msg;
    const QueryContext *context_read;
    const char *name;
    char *binary;
};

struct QueryLoopsErrMsgWordsCountCfg
{
    VerbaLinea *err_msg;
    const char *const *words;
    unsigned int count;
    unsigned int *first;
};

struct QueryLoopsErrMsgWordsCountModeCfg
{
    VerbaLinea *err_msg;
    const char *const *words;
    unsigned int count;
    const char **mode;
};

struct QueryLoopsRootCfg
{
    const char *root;
    const char *part;
    QueryFiles *files;
};

struct QueryLoopsErrMsgCfg
{
    VerbaLinea *err_msg;
    const QueryContext *context_read;
    char *path;
};

struct QueryLoopsCuCfg
{
    const char *cu;
    const char *fresh;
    const char *cubin;
};

struct QueryLoopsContextCfg
{
    const QueryContext *context_read;
    QueryStickPaths *paths;
};

struct QueryLoopsCfg
{
    VerbaLinea *line;
};

#endif
