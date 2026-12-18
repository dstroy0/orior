// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_internal.h: what the servers' sources share. That is a server's spec as toolchains.json writes it, and the
// running servers, those that failed, and how often each ended. Also the texts and parses of the files that the editor
// has open. Then the tree's check, its queue and what it receives. Then each file's diagnostics as its server last gave
// them, the checkers' findings, and what a build tool and a family give. Last, the shapes of the servers' answers
#ifndef SERVERS_INTERNAL_H
#define SERVERS_INTERNAL_H
#include "../code/symbols.h"
#include "../callback_cfg/callback_cfg.h"
#include "../pool/pool.h"
#include "../container/container.h"
#include "../plugins/plugins.h"
#include "../json_tree/json_tree.h"
#include "../text/keyed.h"
#include "../text/text.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "lsp.h"
#include "servers.h"
#include "../command_line/command_line_base.h"

typedef struct ServersPathCtx ServersPathCtx;
typedef struct ServersPathErrMsgCtx ServersPathErrMsgCtx;
typedef struct ServersPathSizeCtx ServersPathSizeCtx;
typedef struct ServersPathSizeTypeCtx ServersPathSizeTypeCtx;
typedef struct ServersPathSizeRootCtx ServersPathSizeRootCtx;
typedef struct ServersPathSizeRootErrMsgCtx ServersPathSizeRootErrMsgCtx;
typedef struct ServersLengthCtx ServersLengthCtx;
typedef struct ServersErrMsgCtx ServersErrMsgCtx;
typedef struct ServersPathSizeRootSinkCtx ServersPathSizeRootSinkCtx;
typedef struct ServersPathErrMsgOutCtx ServersPathErrMsgOutCtx;
typedef struct ServersSizeCtx ServersSizeCtx;
typedef struct ServersTextCtx ServersTextCtx;
typedef struct ServersErrMsgJsonCtx ServersErrMsgJsonCtx;
typedef struct ServersLanguageCtx ServersLanguageCtx;
typedef struct ServersJsonCtx ServersJsonCtx;
typedef struct ServersOnCtx ServersOnCtx;
typedef struct ServersServersFilesCtx ServersServersFilesCtx;
typedef struct ServersFilesCountCtx ServersFilesCountCtx;
typedef struct ServersPathSinkCtx ServersPathSinkCtx;
typedef struct ServersQueueCtx ServersQueueCtx;
typedef struct ServersCountCtx ServersCountCtx;
typedef struct ServersSinkCtx ServersSinkCtx;
typedef struct ServersErrMsgServerCtx ServersErrMsgServerCtx;
typedef struct ServersJsonTreeCtx ServersJsonTreeCtx;
typedef struct ServersPathLanguageCtx ServersPathLanguageCtx;
typedef struct ServersRootCtx ServersRootCtx;
typedef struct ServersSizeLengthCtx ServersSizeLengthCtx;
typedef struct ServersJsonNodeCtx ServersJsonNodeCtx;
typedef struct ServersJsonFromCtx ServersJsonFromCtx;
typedef struct ServersJsonServerCtx ServersJsonServerCtx;
typedef struct ServersPathSizeLanguageCtx ServersPathSizeLanguageCtx;
typedef struct ServersPathJsonCtx ServersPathJsonCtx;
typedef struct ServersJsonTreeOutCtx ServersJsonTreeOutCtx;
typedef struct ServersServerCtx ServersServerCtx;
typedef struct ServersQueueFilesCtx ServersQueueFilesCtx;
typedef struct ServersSinkKeyCtx ServersSinkKeyCtx;
typedef struct ServersSizeKeyCtx ServersSizeKeyCtx;
typedef struct ServersJsonOneCtx ServersJsonOneCtx;
typedef struct ServersRunCtx ServersRunCtx;
typedef struct ServersRunSizeCtx ServersRunSizeCtx;
typedef struct ServersJsonOutCtx ServersJsonOutCtx;
typedef struct ServersSizeCommandCtx ServersSizeCommandCtx;
typedef struct ServersPathIdCtx ServersPathIdCtx;
typedef struct ServersRootOutCtx ServersRootOutCtx;
typedef struct ServersReadStateCtx ServersReadStateCtx;
typedef struct ServersKeyCtx ServersKeyCtx;
typedef struct ServersJsonOutHelpCtx ServersJsonOutHelpCtx;
typedef struct ServersPathLineCtx ServersPathLineCtx;
typedef struct ServersPathLineFromCtx ServersPathLineFromCtx;
typedef struct ServersJsonNodeOtherwiseCtx ServersJsonNodeOtherwiseCtx;
typedef struct ServersReadStateAnswerCtx ServersReadStateAnswerCtx;
typedef struct ServersServerCommandCtx ServersServerCommandCtx;
typedef struct ServersUriCtx ServersUriCtx;
typedef struct ServersQueueAtCtx ServersQueueAtCtx;
typedef struct ServersPathLspCtx ServersPathLspCtx;
typedef struct ServersRootSizeCtx ServersRootSizeCtx;
typedef struct ServersPathKeyCtx ServersPathKeyCtx;
typedef struct ServersPathUriCtx ServersPathUriCtx;
typedef struct ServersKeyCheckerCtx ServersKeyCheckerCtx;
typedef struct ServersCtx ServersCtx;
typedef struct ServersRootTypeCtx ServersRootTypeCtx;

// the max servers running, toolchains that failed and that ended, words a server starts with, languages and
// extensions' names of one, and checkers named
#define SERVERS_MAX 16u
#define SERVERS_FAILED 64u
#define SERVERS_ARGS 32u
#define SERVERS_LANGUAGES 64u
#define SERVERS_CHECKERS 64u

// the times and counts of the servers:
//
// - SERVERS_REQUEST_TIMEOUT_MS and SERVERS_SEARCHING: how long the call waits on a request, and on a search of
//   the whole tree, in milliseconds
// - SERVERS_CHECKING: how many files the check has open at once
// - SERVERS_PATIENCE and SERVERS_QUIET: how long it waits for the diagnostics of a file, and for any after them
// - SERVERS_RESTARTS and SERVERS_RESTARTS_WITHIN: how often a server that ended starts again, at max that many
//   times within that many milliseconds
// - SERVERS_LARGEST: the max bytes of a file that the check reads
#define SERVERS_REQUEST_TIMEOUT_MS 5000ULL
#define SERVERS_SEARCHING 60000ULL
#define SERVERS_CHECKING 6u
#define SERVERS_PATIENCE 30000ULL
#define SERVERS_QUIET 250ULL
#define SERVERS_RESTARTS 3u
#define SERVERS_RESTARTS_WITHIN 60000ULL
#define SERVERS_LARGEST (2ULL << 20u)

// the name that stores the findings of the files that impero reads itself, beside those of the checkers
#define SERVERS_OWN "orior"

// the max bytes of a text written from the answer of one server or the findings of one file (SERVERS_ANSWER). Then
// the max bytes of what a check of the whole tree finds (SERVERS_FINDINGS), and the max nodes that a tree holds
// (SERVERS_NODES)
#define SERVERS_ANSWER (8ULL << 20u)
#define SERVERS_FINDINGS (32ULL << 20u)
#define SERVERS_NODES (1u << 18u)

// the max bytes of the params of a request about a file: its path as a URI, a place and a new name
#define SERVERS_PARAMS (PATH_MAX_LEN * 4u)

// A read of the answer of a server. `json` is the tree that it reads to, taken for the text that it reads. It goes back
// as the next read starts
typedef struct
{
    Json json;
} ServersReadState;

// the tree of a reading made empty, with no nodes and no text, before the read starts (servers_shapes.c)
void servers_read_state_begin(const ServersReadStateAnswerCtx *args);

// The server of a toolchain:
//
// - `tool` and `name`: its toolchain and its name
// - `program` and `arg`: its program, and the words that it starts with
// - `language`: the languages that it serves
// - `id_extension` and `id_name`: the name in the protocol of the language of each extension
// - `setup`: the line that installs it
// - `projects`: the file that marks a project
// - `checks`: the notification that makes it check its projects
// - `blocked_args` and `trusted`: the options that it starts with, as JSON, empty for none. The first is for a tree
//   whose own code is off, the second for one whose code runs
// - `slices`: whether the editor gives it an open file as the slice of the tree for the lines in view. That is in place
//   of the whole text of the file
// - `box_read`, `box_write` and `box_run`: the folders that its box reads, writes and runs beside its own. They come
//   from the `box` of the server in toolchains.json, where each list is a map by system, as `places` is
// - `box_whole`: 0 where a list names more than BOX_MORE. The server then does not start
// - `build_setting`: the setting of its environment that gets the folder of its builds, build/<tool> in the tree
typedef struct
{
    char tool[NAME_MAX_LEN];
    char name[NAME_MAX_LEN];
    char program[NAME_MAX_LEN];
    char arg[SERVERS_ARGS][256];
    unsigned int args;
    char language[SERVERS_LANGUAGES][NAME_MAX_LEN];
    unsigned int languages;
    char id_extension[SERVERS_LANGUAGES][32];
    char id_name[SERVERS_LANGUAGES][NAME_MAX_LEN];
    unsigned int ids;
    char setup[1024];
    char projects[NAME_MAX_LEN];
    char checks[NAME_MAX_LEN];
    char blocked_args[8192];
    char trusted[8192];
    int slices;
    char box_read[BOX_MORE][PATH_MAX_LEN];
    unsigned int box_reads;
    char box_write[BOX_MORE][PATH_MAX_LEN];
    unsigned int box_writes;
    char box_run[BOX_MORE][PATH_MAX_LEN];
    unsigned int box_runs;
    int box_whole;
    char build_setting[NAME_MAX_LEN];
} ServerSpec;

// the asks whose times a server that gets the slices of the tree keeps (SERVERS_REQUESTS). Then the quiet before
// its release, in milliseconds: the least, what each ask of the last minute adds, the max, and the minute
#define SERVERS_REQUESTS 128u
#define SERVERS_QUIET_MIN 2000ULL
#define SERVERS_QUIET_EACH 500ULL
#define SERVERS_QUIET_MAX 60000ULL
#define SERVERS_REQUESTS_WITHIN 60000ULL

// A server that runs:
//
// - `used`: whether its place is in use
// - `starting`: whether a launch holds the place, with no server in it yet
// - `lsp` and `spec`: the server, and its spec
//
// For a server that gets the slices of the tree:
//
// - `waits`: the asks that wait on it
// - `requested` and `pending_requests`: the times of its last asks in a ring, and how many asks it got
// - `quiet_from`: when it last got an ask or gave an answer
typedef struct
{
    int used;
    int starting;
    Lsp *lsp;
    ServerSpec spec;
    unsigned int waits;
    unsigned long long requested[SERVERS_REQUESTS];
    unsigned long long pending_requests;
    unsigned long long quiet_from;
} ServerRunning;

// The servers:
//
// - `root`: the tree that they serve
// - `running`: those that run
// - `failed_tool` and `failed_msg`: the toolchains that failed, and why
// - `restart_tool` and `restarts`: how often each ended
// - `checker`: the checkers named
// - `checked_root`: the tree that they check
// - `sink` and `has_sink`: where what they report goes
typedef struct
{
    char root[PATH_MAX_LEN];
    ServerRunning running[SERVERS_MAX];
    char failed_tool[SERVERS_FAILED][NAME_MAX_LEN];
    char failed_msg[SERVERS_FAILED][1024];
    unsigned int failed;
    char restart_tool[SERVERS_FAILED][NAME_MAX_LEN];
    Restarts restarts[SERVERS_FAILED];
    unsigned int restarted;
    char checker[SERVERS_CHECKERS][NAME_MAX_LEN];
    unsigned int checkers;
    char checked_root[PATH_MAX_LEN];
    ServersSink sink;
    int has_sink;
} ServersState;

extern ServersState g_servers;
// `run` with `context` run as one job of the servers' table. Every read and write of `running`, `failed`,
// `restarted`, `restarts` and `root` of g_servers runs in such a job, and no job of it waits on a launch
// (servers_start.c)
void servers_table_run(void (*run)(void *context), void *context);
// every running server taken out of its place into `taken`, sized for SERVERS_MAX, with the failures and the
// restarts forgotten: their count. The call runs in a job of the servers' table (servers_running.c)
unsigned int servers_running_taken(Lsp **taken);

// The tree that the servers serve, the tree that they check, and where their reports go, as a call copies them
typedef struct
{
    char root[PATH_MAX_LEN];
    char checked_root[PATH_MAX_LEN];
    ServersSink sink;
    int has_sink;
} ServersTree;

// the tree that the servers serve and check, and where their reports go, copied into `tree` in a job of the
// servers' table. Then the tree checked and the sink written in such a job, as a file opens (servers_start.c)
void servers_tree_read(ServersTree *tree);
void servers_tree_checked(const char *checked_root, const ServersSink *sink);
// the checkers that the reader's setting `checkers` names read into the servers' table, each by its toolchain's id
// (servers_checkers.c)
void servers_checkers_named(void);
// `run` with `context` run as one job of the stores ring, which every read and write of the servers' shared stores
// runs in. The stores are the diagnostics published, the checkers' findings and the names that builds give. Also the
// names supplied, the editor's texts and the parses. No sink call and no send runs in one. Then a put, a remove and a
// clear of one of them, each one job (servers_emit.c)
void servers_stores_run(void (*run)(void *context), void *context);
int servers_store_put(const KeyedKeyAdjacentCfg *args);
void servers_store_removed(const KeyedKeyAdjacentCfg *args);
void servers_store_cleared(const KeyedNameCfg *args);

// One file that waits for the check of the tree, apart from its path. `server` is the server that it goes to,
// referenced for it. `id` is the name of its language in the protocol
typedef struct
{
    Lsp *server;
    char id[NAME_MAX_LEN];
} ServersWaiting;

// A file that waits for the check of the tree, the head of one movable cell:
//
// - `server`: its server, referenced for it
// - `generation`: the generation of the check that it went into the queue in
// - `file`: its place among the files of the tree, or SERVERS_NO_FILE
// - `size`: the bytes of its path
//
// The path with its 0, then the name of its language with its 0, follow the head in the cell
typedef struct
{
    Lsp *server;
    unsigned long long generation;
    unsigned int file;
    unsigned int size;
} ServersQueued;
#define SERVERS_NO_FILE 0xffffffffu

// the max files of the tree that the check lists. Then the entries of its two ticket rings, as powers of two: the files
// that wait, and the files that a change puts first
#define SERVERS_FILES_MAX (1u << 16u)
#define SERVERS_CHECK_RING_SHIFT 16u
#define SERVERS_CHECK_FIRST_SHIFT 6u
// the bytes that the entries of the two rings take, those of the ring that waits first. They are the part of the check
// in the rings block
#define SERVERS_CHECK_RING_BYTES                                                                                   \
    (((1ULL << SERVERS_CHECK_RING_SHIFT) + (1ULL << SERVERS_CHECK_FIRST_SHIFT)) * sizeof(EmbedTicketRingSlot))
// the hover answers on their way to the thread of the view at once, a power of two. Then the bytes that the entries of
// their ring take: the part of the hover answers in the rings block
#define PANELS_HOVER_RING_SHIFT 2u
#define PANELS_HOVER_RING_SLOTS (1u << PANELS_HOVER_RING_SHIFT)
#define PANELS_HOVER_RING_BYTES ((unsigned long long)PANELS_HOVER_RING_SLOTS * sizeof(EmbedTicketRingSlot))
// the entries of the jobs ring as a power of two, also the max jobs in flight. Then the bytes that they take: the
// part of the jobs in the rings block
#define SERVERS_JOBS_RING_SHIFT 8u
#define SERVERS_JOBS_RING_BYTES ((1ULL << SERVERS_JOBS_RING_SHIFT) * sizeof(EmbedTicketRingSlot))

// A ring of files that wait for the check: the ticket ring and its turnstiles. Then the next ticket that a thread which
// queues takes (`ticket`), and the next that a checker takes (`taken`). A checker takes a ticket and waits for its
// push, thus the checkers pop in ticket order
typedef struct
{
    EmbedTurnstiles turnstiles;
    EmbedTicketRing ring;
    embed_atomic_u32 ticket;
    embed_atomic_u32 taken;
} ServersCheckRing;

// The check of the tree:
//
// - `on`, `root`, `sink` and `has_sink`: whether it is on, its tree, and where what it reports goes
// - `files_cell`: the files of the tree in one movable cell, sized from them. The cell holds `file_at_max` starts of
//   eight bytes, then a byte for each file, 1 while it waits, then the texts of the paths, each with its 0.
// - `files_max` and `files_used`: the bytes of those texts, and the bytes written
// - `file_count`: the count of the files recorded
// - `waiting` and `first`: the two rings of files that wait, the files of the tree and the files that a change puts
//   first. Their entries are the part of the check in the rings block.
// - `generation`: moves on as the check lets go, thus a checker drops the files that went into the queue before
// - `total` and `done`: how many files it got, and how many it finished
// - `started` and `positioned`: whether its threads started, and whether its rings have their places
typedef struct
{
    int on;
    char root[PATH_MAX_LEN];
    ServersSink sink;
    int has_sink;
    const CarcerMovableEntry *files_cell;
    unsigned long long files_max;
    unsigned long long files_used;
    unsigned int file_at_max;
    unsigned int file_count;
    ServersCheckRing waiting;
    ServersCheckRing first;
    embed_atomic_u64 generation;
    embed_atomic_u64 total;
    embed_atomic_u64 done;
    int started;
    int positioned;
} ServersQueue;

// the places in the files cell of the check:
//
// - SERVERS_FILE_AT: the start of the file `at_`
// - SERVERS_QUEUED_AT: the byte of the file `at_` that tells whether it waits
// - SERVERS_FILES_TEXT_AT: the text at `offset_` of the bytes of the paths
#define SERVERS_FILE_AT(at_) ((unsigned long long)(at_) * sizeof(unsigned long long))
#define SERVERS_QUEUED_AT(queue_, at_) (SERVERS_FILE_AT((queue_)->file_at_max) + (unsigned long long)(at_))
#define SERVERS_FILES_TEXT_AT(queue_, offset_) (SERVERS_QUEUED_AT((queue_), (queue_)->file_at_max) + (offset_))

// the cell of the check for the files of the tree. Where it is too small, the call gives it back and takes it again at
// their size. The rings get their places once. The return is 1, or 0 where the cells cannot meet it. This call and each
// call below, down to servers_check_files_append, are in servers_check_room.c
int servers_check_work_state_init(const ServersQueueFilesCtx *args);
// the byte that tells whether a file waits, written 0 for every file
void servers_check_queued_cleared(const ServersQueueFilesCtx *args);
// a file pushed on the ring that its `front` names, under a ticket of its own. The return is 1, or 0 where the ring is
// full or refuses its cell
int servers_check_queue_append(const ServersQueueCtx *args);
// the queue that a call reads
typedef struct
{
    const ServersQueue *queue;
} ServersQueueCfg;
// the files that wait: pushed, and not yet taken
unsigned int servers_check_waiting(const ServersQueueCfg *args);
// the files of the tree recorded: those of `files`, and those recorded before
void servers_check_files_append(const ServersQueueFilesCtx *args);

// the texts of the files that the editor has open, by their keys with their paths (servers_files.c)
extern Keyed g_servers_texts;
// the parses as last read, by their keys with the hashes of their texts
extern Keyed g_servers_parses;

// the diagnostics of each file as its server last gave them (servers_emit.c). Each is a JSON
// array by its key with its URI
extern Keyed g_servers_published;
// the findings of the checkers, by the key of the file. Each is a JSON object of the
// array of each checker by its id, its ids in order, with the URI
extern Keyed g_servers_checked;
// the names that a build tool gives the file, by its key, one to a line
extern Keyed g_servers_input;
// what the family of each Python class sets, `class attribute` one to a line, by the key of the file
extern Keyed g_servers_supplied;

// the max bytes of a job of the servers: the text of a file and the report on it
#define SERVERS_JOB_CAPACITY (SERVERS_LARGEST + (64ULL << 10u))

// A job of the servers that runs on one of their threads, from `size` bytes of it: its own copy of what the caller
// gave
typedef void (*ServersJob)(const ServersJobCfg *args);
// `size` bytes of a job, copied into a persistent cell of their size. The call pushes them on the ticket ring of the
// jobs, under a ticket of the caller. The call waits where the ring holds a lap of jobs in flight. The return is 1, or
// 0 where the call could not take the cell (servers_jobs.c)
int servers_later(const ServersRunCtx *args);
// the cell of a job, which the caller positions, pushed under a ticket. The thread that runs it pops it and gives it
// back. The return is 1, or 0 where `cell` is NULL
int servers_later_dispatch(const ServersRunSizeCtx *args);

// the spec of the server that serves `language`. The return is 1, or 0 where none does (servers_start.c)
int servers_spec_for(const ServersLanguageCtx *args);
// the server of `language` for the tree at `root`, started where it does not run, and referenced for the caller. The
// return is NULL with the reason where none could start, or where none serves it, which the call reports as nothing
Lsp *servers_server(const ServersLanguageCtx *args);
// the server that has `path` open, referenced for the caller. The return is NULL where none does
Lsp *servers_owner_get(const ServersPathLspCtx *args);
// whether `server` gets the slices of the tree in place of files, as its spec says
int servers_slicing(const ServersCtx *args);
// the server that gets a slice of the file at `path`, referenced for the caller (servers_slices.c). Where it gets the
// slices of the tree and the watcher let it go, it starts again. The file opens in it with its stored slice and the
// text of the editor. The return is NULL where none has the file open and none starts
Lsp *servers_owner_start(const ServersPathLspCtx *args);
// the server to ask a request about the file at `path`, referenced for the caller. The return is NULL where none has it
// open, or where its server gets it as slices. The call asks such a server for no more than the problems it publishes
Lsp *servers_owner_answering(const ServersPathLspCtx *args);
// an ask of `server` begun. Between it and its end, a server that gets the slices of the tree waits (servers_slices.c).
//
// A watcher lets those servers go once nothing waits on them, no slice owes its diagnostics, and the check of the tree
// does not run. Each must also be quiet for as long as its asks of the last minute earn it. The watcher runs on a
// thread of its own, which the first ask starts
void servers_request_begin(const ServersCtx *args);
// the ask ended
void servers_request_end(const ServersCtx *args);
// an ask of `server` noted that waits on nothing
void servers_request_note(const ServersCtx *args);
// the language that a file opened as, stored where its server gets it as a slice. Thus it opens again in the server
// that starts after it
void servers_language_note(const ServersPathLanguageCtx *args);
// that language let go as the file closes
void servers_language_forgotten(const ServersPathLspCtx *args);
// the name in the protocol of the language of `path`, by its extension (servers_start.c)
void servers_id_get(const ServersPathLanguageCtx *args);

// the server of `spec`, started for the tree at `root` with the options and the environment that it takes, and
// referenced once for the servers that run. The return is the server, or NULL with the reason (servers_launch.c)
Lsp *servers_launch(const ServersRootCtx *args);
// what a server sends with no request, with its context where it goes (servers_recv.c). That is the diagnostics of a
// file, an edit to make, the settings that it requests, and the hints and tokens to request again
void servers_recv(const LspRecvCfg *args);
// The methods that servers_recv takes, SERVERS_METHODS of them. They are the five that it acts on and the two
// of the capability window.workDoneProgress. The last two are the notifications of the window that the protocol grants
// each server
#define SERVERS_METHODS 9u
extern const char *const g_servers_methods[SERVERS_METHODS];
// a server stopped on a thread of its own, with its reference given back, or here where no thread is free
// (servers_running.c)
void servers_stop_later(const ServersPathLspCtx *args);

// `size` bytes of JSON, read into the tree of `read_state`, taken to their size. The call gives back the tree that it
// had. The return is its root, or JSON_NONE where it is no JSON or the cells cannot meet it (servers_shapes.c)
unsigned int servers_read(const ServersReadStateCtx *args);
// the answer of a server, read in the same way, with its message given back
unsigned int servers_answer_read(const ServersReadStateAnswerCtx *args);
// `method` sent to `server` with the params that the line `params` holds, with its answer passed over in `answer`. The
// return is 1, or 0 with the reason. The call refuses a line that did not fit its params, and reaches no server
int servers_request(const ServersErrMsgCtx *args);
// the same, with the params of a request about the place `line`, `col` of `path`, and `added` after the place where it
// gets them
int servers_request_at(const ServersPathCtx *args);
// a number as a whole number, or `otherwise` where the node is none or no number (servers_shapes.c)
unsigned long long servers_json_integer(const ServersJsonNodeOtherwiseCtx *args);
// the place `{"line", "character"}`
TextPosition servers_position(const ServersJsonNodeOtherwiseCtx *args);
// a path written as a JSON string as it is in `tree` (servers_shapes.c)
void servers_path_write(const ServersPathErrMsgCtx *args);
// a workspace edit, in either of the shapes that the protocol allows, as the edits of each file,
// `[{"path", "edits"}]`. The first edit of each file in the file comes first. A file made, moved or removed is not
// among them (servers_edits.c)
void servers_workspace_edit_get(const ServersJsonTreeOutCtx *args);
// every file named `name` in the tree at `root`, outside the folders that a build writes, and at max six folders down.
// The call sorts them, and writes them as a JSON array into `out` (servers_launch.c)
void servers_projects_in(const ServersRootOutCtx *args);
// the contents of a hover as Markdown, from any of the shapes that the protocol allows, with its characters as they are
void servers_markdown_get(const ServersJsonOutCtx *args);
// a completion item of the server, put among `items`
void servers_item_get(const ServersJsonOneCtx *args);
// the signature of a call, written as a panel into `store` (servers_offers.c). The return is 1, or 0 where the server
// gave none with a label
int servers_signature_get(const ServersJsonOutHelpCtx *args);
// whether the span `from`, `to` shares a place with `range`. A span with no width that touches the other counts
int servers_overlaps(const ServersJsonFromCtx *args);
// a diagnostic of the server, written as one of orior: `{"from", "to", "severity", "message", "markdown", "source",
// "code", "href"}`
void servers_diagnostic_get(const ServersJsonCtx *args);

// whether the capabilities of the server name `name` as on: not absent, null or false (servers_hints.c)
int servers_capable(const ServersServerCtx *args);
// whether the member `inner` of the capability `name` is true
int servers_capable_true(const ServersServerCtx *args);
// whether the server runs the command `command` itself, as its executeCommandProvider lists it
int servers_capable_command(const ServersServerCommandCtx *args);
// the spans of the text of `path` in the editor that hold `from` to `to` and are more than it, the least first. They
// come from the tree, off the branch under `key` where the store has one and `key` is not NULL. Else they come off the
// text that the servers got. The call writes them as `[[from, to]]`, or `[]` where neither holds a text of it or its
// grammar names none. The return is 1, or 0 with the reason
int servers_selection(const ServersPathErrMsgOutCtx *args);

// the hash of `size` bytes of `text`, FNV-1a over its bytes. It tells whether what the call read of a text is still
// what it reads (servers_parse.c)
unsigned long long servers_hash_get(const ServersReadStateCtx *args);

// a file that the editor has open, `size` bytes of `text`, given to `server` as the slice of the tree for its view
// (servers_slice.c). That is the lines 0 to 63 until the page passes one. The file opens as `id` where `id` is not
// NULL, else as its next version. The call stores the map of the slice by its key. It is in the tree at `root`, or in
// the tree that it first went in where `root` is NULL. The return is 1, or 0 with the reason
int servers_slice_send(const ServersPathSizeRootCtx *args);
// whether the server of the file at `path` gets it as a slice
int servers_slice(const ServersPathLspCtx *args);
// whether any slice that a server got owes its diagnostics: its version is above the last that its server published of
// it
int servers_slices_pending(void);
// the slice of a file, let go as it closes
void servers_slice_close(const ServersPathLspCtx *args);
// the line of the slice of the file at `path` that came from its own line `line`, into `into`. The return is 1, or 0
// where none did. A file that the server got whole has its own line
int servers_slice_in(const ServersPathLineCtx *args);
// a line of the slice, moved to the file and line that it came from, with the path of the file into `from`, sized for
// PATH_MAX_LEN. The return is 1 for the own line of the file, 2 for the line of another file, and 0 for none. A
// bracket that the slice closes is none. A file that the server got whole has its own
int servers_slice_out(const ServersPathLineFromCtx *args);
// the object `one` of `json`, about the file at `path`, written with the lines of its range moved to those of the
// slice. The return is 1, or 0 with nothing written where the slice holds none of them
int servers_slice_ranged_in(const ServersPathJsonCtx *args);
// the diagnostics `all`, `size` bytes, that the server published with `params`, `params_size` bytes, about the sliced
// file at `path`. The call moves them to the own lines of the file, and leaves out those on the lines of another file.
// The return is their JSON in a cell counted to `owner` that the caller gives back, with its size into `mapped_size`.
// It is NULL where they are of a version before the stored slice, or the cells cannot meet them
char *servers_slice_diagnostics(const ServersPathSizeCtx *args);
// the diagnostics that the server of the file at `path` last published. The call copies out the JSON array as the
// store keeps it, as a job of the stores. The return is a cell counted to `owner` that the caller gives back, with its
// size into `mapped_size`. It is NULL where the server published none (servers_emit.c)
char *servers_published_alloc(const ServersPathSizeCtx *args);
// The slice of a window of a file that the check gives its server in slices (servers_slice.c)
typedef struct ServersCut ServersCut;
// what the call passes each window with: its slice, and its first and last lines
typedef struct
{
    void *context;
    const ServersCut *cut;
    unsigned int first;
    unsigned int last;
} ServersWindowCfg;

// what each window goes to. The return is 1 to cut the next, 0 to stop
typedef int (*ServersWindow)(const ServersWindowCfg *args);
// the file at `path` in the tree at `root`, `size` bytes of `text`, cut in one walk into the slices of its windows, a
// view tall each. The call passes each to `window` as the walk reaches it. The return is 1, or 0 with the reason where
// the cells cannot meet them
int servers_slices_cut(const ServersPathSizeRootErrMsgCtx *args);
// the slice of a window `cut`, stored by the key of the file with its map, and given to `server`. The file opens as
// `id` where `id` is not NULL, else as its next version. The return is 1, or 0 with the reason
int servers_cut_send(const ServersErrMsgServerCtx *args);

// The text of a file in the editor goes into a temporary cell of the servers with a 0 after it, and its size into
// `size`. The return is the cell, or NULL where the editor has no text or the pool cannot meet the cell. The call that
// asks gives the cell back (servers_files.c)
char *servers_text_alloc(const ServersPathSizeTypeCtx *args);
// the key of a file, into a line of PATH_MAX_LEN (servers_emit.c)
void servers_key_get(const ServersPathKeyCtx *args);
// the URI of a file, into a line of PATH_MAX_LEN
void servers_uri_get(const ServersPathUriCtx *args);
// the diagnostics of a file, passed on whole (servers_emit.c). First come those of its server, less some of its
// reports. Those are the reports of an attribute that the family of a class sets, and of a name that a build tool gives
// the file. Then come those of each checker
void servers_emit_file(const ServersSinkKeyCtx *args);
// the findings of a checker, stored, `[[path, [diagnostic]]]` (servers_findings.c). The call passes on the diagnostics
// of each file whose findings changed. Where `always`, it passes on every file that they name, changed or the same, as
// a file that the editor opens gets its findings
void servers_findings_store(const ServersSizeCtx *args);
// a path as it is in `tree`, its slashes forward, or whole where it is outside it or `tree` is NULL
void servers_tree_path(const ServersPathErrMsgCtx *args);

// the diagnostics of each file whose server reports that a class has no such attribute, passed on whole again
// (servers_emit.c). The call does this as what the family of a class sets moves
void servers_emit_reporting_attributes(const ServersSinkKeyCtx *args);

// a file of `language` that the editor opens, passed to each plugin server that serves the language. The return is 1
// where one took it (servers_plugins.c)
int servers_plugins_open(const ServersPathSizeLanguageCtx *args);
// the new text of the file, sent to each that has it open
void servers_plugins_change(const ServersPathSizeLanguageCtx *args);
// the close of the file, sent to each that has it open
void servers_plugins_close(const ServersPathLspCtx *args);
// the server of plugin `id`, referenced. The return is NULL with the reason where none runs (servers_plugins.c)
Lsp *servers_plugin_get(const ServersErrMsgServerCtx *args);
// the next plugin server from the place `at` that has `path` open, referenced, with the id of its plugin into `id`,
// sized for NAME_MAX_LEN, and `at` moved past it. The return is NULL where no server remains
Lsp *servers_plugin_owner_get(const ServersPathIdCtx *args);
// the program that the server of a plugin starts as, found by its toolchain where `server` in `json` names one, into
// `program` (servers_plugins_program.c). The folder that the call found it in goes into `folder`. Each holds
// PATH_MAX_LEN bytes. The return is 1, or 0 with the reason
int servers_plugin_program(const ServersErrMsgJsonCtx *args);
// the `length` bytes of `text`, written into `written` with `folder` for each `{folder}` in them, and escaped for a
// JSON string where `escaped`
void servers_plugin_folder_append(const ServersTextCtx *args);
// the arguments of `server`, put into `words` in the same way
void servers_plugin_args(const ServersJsonServerCtx *args);
// one file, checked with each checker named for its language, on a thread of its own (servers_checkers.c)
void servers_run_checkers(const ServersPathSizeRootSinkCtx *args);
// a file that impero reads itself, checked as its text is
void servers_check_own(const ServersPathSizeRootSinkCtx *args);
// every file of the tree that impero reads itself, checked as the disk stores it
void servers_check_tree_own(const ServersServersFilesCtx *args);
// each checker that reads a whole tree, run over the tree as a job of the servers
void servers_check_tree_with_checkers(const ServersServersFilesCtx *args);
// whether impero reads the file at `path` itself, as a build file or as JSON by its schema (servers_own.c)
int servers_own_reads(const ServersPathSizeRootSinkCtx *args);
// a run of the checker `id` over the file of `key`, counted. The return is its number. A later run of the same checker
// over the same file replaces it (servers_checkers.c)
unsigned long long servers_run_count(const ServersKeyCtx *args);
// whether the run `run` is still the last
int servers_run_last(const ServersKeyCtx *args);
// whether the check of the tree is on (servers_check.c)
int servers_check_on(void);

// the queue of the check of the tree, taken to a file that the editor closes. The check takes the file, and the queue
// references the server. The return is 1 where the check is on and took it, 0 where the caller closes it
// (servers_check.c)
int servers_check_allocs(const ServersPathLspCtx *args);
// whether the check takes a file, and the editor does not (servers_check_one.c)
int servers_check_open(const ServersUriCtx *args);
// a file taken for the check, or let go
void servers_check_open_set(const ServersUriCtx *args);
// every file that the check took, let go of it (servers_check_one.c)
void servers_check_open_clear(void);
// each file that `server` has open and the check does not take, given to it again, thus it reads it against what
// changed under it
void servers_reread_open(const ServersServerCommandCtx *args);
// the files of the tree that the check got, by their paths in the tree, each ended by a 0 (servers_check.c). They go in
// a cell of their size counted to g_servers_owner, with their size into `size`. The return is the cell, or NULL
// where the check is off or on another tree, or the call cannot take the cell
char *servers_check_tree_files(const ServersRootSizeCtx *args);
// the files that a change on the disk named, recorded among the files of the tree, with those no longer there let go.
// Where the word of the check goes into `emit`. The return is 1, or 0 where the check is off or on another tree
int servers_check_files_change(const ServersFilesCountCtx *args);
// the files `paths`, `count` of them, each with its server, referenced for it, and its language, queued once each,
// behind those that wait. Where none waits, the call tells the check that it finished. The return is `count`
unsigned int servers_check_queue(const ServersCountCtx *args);
// the files that the editor opens and the check took, let go of the check
void servers_let_go_clear(const ServersKeyCheckerCtx *args);
// the queue of the check made empty, and the files that it took let go, as another tree opens
void servers_check_let_go(void);
// the files of `files`, `count` of them, queued for the check of the tree, or their servers made to check their
// projects. The return is how many wait
unsigned int servers_check_files(const ServersServersFilesCtx *args);
// the file at `path`, passed by the checker thread `checker` to its server as the disk stores it (servers_check_one.c).
// Where the server gets the slices of the tree, the call passes a window of its slices at a time. The call queries the
// server for its diagnostics. Where the server refuses the query, the call waits on it to give them. Then it lets the
// file go, where the check still takes it. The call leaves a file that the editor has open to the editor
void servers_check_one(const ServersPathSinkCtx *args);
// the wait of the check on a file, by its key, which the first diagnostics of its server wake
void servers_wake(const ServersKeyCheckerCtx *args);
// the diagnostics `all`, `size` bytes, moved to the lines of the file of `key`. The checker that gathers its
// diagnostics a window of its slices at a time takes them, in place of those of last time. Its wait wakes. The return
// is 1, or 0 where no checker gathers them, and those who got them pass them on
int servers_gather(const ServersSizeKeyCtx *args);
// the collection of the diagnostics of the file of `key`, ended as the editor takes it
void servers_gathering_end(const ServersKeyCheckerCtx *args);
// whether the check lets go of a file whose diagnostics come empty, as it closes it. The return is 1 where the call
// does not pass them on
int servers_letting_go(const ServersKeyCheckerCtx *args);
// the check of the servers set on or off, with where it reports how far it went (servers_check.c)
void servers_check_set(const ServersSinkCtx *args);
// how far the check went, read back with how many files wait
void servers_check_count(const ServersOnCtx *args);
// whether something woke that checker since
int servers_was_wake(const ServersKeyCheckerCtx *args);
// the file of `key`, let go as the check lets go of one
void servers_let_go_get(const ServersKeyCheckerCtx *args);
// whether a line that includes, imports or uses another names `size` bytes of `stem` as a word (servers_changed.c)
int servers_line_names(const ServersSizeLengthCtx *args);
// the attribute and the class that a report of a server names, where a class has no such attribute (servers_emit.c).
// Pyright writes it as `Cannot access attribute "name" for class "Class*"`. Each comes with its size. The return is 1,
// or 0 where the report is none
int servers_attribute_get(const ServersLengthCtx *args);

struct ServersPathCtx
{
    const char *path;
    VerbaLinea *err_msg;
    LspAnswer *answer;
    Lsp *server;
    const char *method;
    unsigned long long wait;
    unsigned int line;
    unsigned int col;
    const char *added;
};

struct ServersPathErrMsgCtx
{
    const char *path;
    VerbaLinea *err_msg;
    unsigned int line;
    unsigned int col;
    const char *tree;
    VerbaLinea *out;
    const char *name;
};

struct ServersPathSizeTypeCtx
{
    const char *path;
    unsigned long long *size_pointer;
};

struct ServersPathSizeCtx
{
    const char *path;
    unsigned long long size;
    const char *params_text;
    unsigned long long params_size;
    const char *all;
    unsigned long long *mapped_size;
    const CellOwner *owner;
};

struct ServersPathSizeRootCtx
{
    const char *path;
    unsigned long long size;
    const char *root;
    VerbaLinea *err_msg;
    const char *text;
    Lsp *server;
    const char *id;
};

struct ServersPathSizeRootErrMsgCtx
{
    const char *path;
    unsigned long long size;
    const char *root;
    VerbaLinea *err_msg;
    const char *text;
    ServersWindow window;
    void *context;
};

struct ServersLengthCtx
{
    unsigned long long length;
    const char *message;
    const char **name_pointer;
    unsigned long long *name_size;
    const char **class_name;
    unsigned long long *class_size;
};

struct ServersErrMsgCtx
{
    VerbaLinea *err_msg;
    LspAnswer *answer;
    Lsp *server;
    const char *method;
    const VerbaLinea *params;
    unsigned long long wait;
};

struct ServersPathSizeRootSinkCtx
{
    const char *path;
    unsigned long long size;
    const char *root;
    const ServersSink *sink;
    const char *text;
    int disk;
};

struct ServersPathErrMsgOutCtx
{
    const char *path;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    TextPosition from;
    TextPosition to;
    const char *key;
};

struct ServersSizeCtx
{
    unsigned long long size;
    const ServersSink *sink;
    const char *id;
    const char *found;
    int always;
};

struct ServersTextCtx
{
    const char *text;
    VerbaLinea *written;
    unsigned long long length;
    const char *folder;
    int escaped;
};

struct ServersErrMsgJsonCtx
{
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int server_u32;
    char *program;
    char *folder_out;
};

struct ServersLanguageCtx
{
    const char *language;
    ServerSpec *spec;
    const char *root;
    const ServersSink *sink;
    VerbaLinea *err_msg;
};

struct ServersJsonCtx
{
    const Json *json;
    VerbaLinea *out;
    unsigned int one;
    const char *plugin;
    ServerDiagnostic *diagnostic;
};

struct ServersOnCtx
{
    int *on_pointer;
    unsigned int *waiting_u32s;
    unsigned long long *done_pointer;
    unsigned long long *total_pointer;
};

struct ServersServersFilesCtx
{
    const char *const *files;
    unsigned int count;
    const char *root;
    const ServersSink *sink;
};

struct ServersFilesCountCtx
{
    const char *const *files;
    unsigned int count;
    const char *root;
    ServersSink *sink_out;
};

struct ServersPathSinkCtx
{
    const char *path;
    const ServersSink *sink;
    unsigned int checker;
    const ServersWaiting *one_servers_waiting_pointer;
};

struct ServersQueueCtx
{
    ServersQueue *queue;
    const char *path;
    const ServersWaiting *waiting;
    unsigned int file;
    int front;
};

struct ServersCountCtx
{
    unsigned int count;
    const ServersWaiting *waiting;
    const ServersSink *sink;
    const char *const *paths;
};

struct ServersSinkCtx
{
    const ServersSink *sink;
    int on;
    unsigned long long done;
    unsigned long long total;
};

struct ServersErrMsgServerCtx
{
    VerbaLinea *err_msg;
    Lsp *server;
    const char *id;
    const ServersCut *cut;
};

struct ServersJsonTreeCtx
{
    const Json *json;
    const char *tree;
    VerbaLinea *out;
    unsigned int location;
};

struct ServersPathLanguageCtx
{
    const char *path;
    const char *language;
    const ServerSpec *spec_read;
    char *id_out;
};

struct ServersRootCtx
{
    const char *root;
    const ServersSink *sink;
    VerbaLinea *err_msg;
    const ServerSpec *spec_read;
};

struct ServersSizeLengthCtx
{
    unsigned long long size;
    unsigned long long length;
    const char *line_text;
    const char *stem;
};

struct ServersJsonNodeCtx
{
    const Json *json;
    unsigned int node;
    VerbaLinea *out;
    const char *name;
};

struct ServersJsonFromCtx
{
    const Json *json;
    TextPosition from;
    TextPosition to;
    unsigned int range;
};

struct ServersJsonServerCtx
{
    const Json *json;
    unsigned int server_u32;
    const char *folder;
    Words *words;
};

struct ServersPathSizeLanguageCtx
{
    const char *path;
    unsigned long long size;
    const char *language;
    const char *text;
};

struct ServersPathJsonCtx
{
    const char *path;
    const Json *json;
    VerbaLinea *out;
    unsigned int one;
};

struct ServersJsonTreeOutCtx
{
    const Json *json;
    const char *tree;
    VerbaLinea *out;
    unsigned int edit;
};

struct ServersServerCtx
{
    Lsp *server;
    const char *name;
    const char *inner;
};

struct ServersQueueFilesCtx
{
    ServersQueue *queue;
    const char *const *files;
    unsigned int count;
};

struct ServersSinkKeyCtx
{
    const ServersSink *sink;
    const char *key;
    const char *uri;
};

struct ServersSizeKeyCtx
{
    unsigned long long size;
    const char *key;
    const char *all;
};

struct ServersJsonOneCtx
{
    const Json *json;
    unsigned int one;
    Completions *items;
};

struct ServersRunCtx
{
    ServersJob run;
    const void *job;
    unsigned long long size;
};

struct ServersRunSizeCtx
{
    ServersJob run;
    unsigned long long size;
    const CarcerMovableEntry *cell;
};

struct ServersJsonOutCtx
{
    const Json *json;
    VerbaLinea *out;
    unsigned int contents;
};

struct ServersSizeCommandCtx
{
    unsigned long long size;
    const char *command;
    const char *id;
};

struct ServersPathIdCtx
{
    const char *path;
    char *id_out;
    unsigned int *at_pointer;
};

struct ServersRootOutCtx
{
    const char *root;
    VerbaLinea *out;
    const char *name;
};

struct ServersReadStateCtx
{
    ServersReadState *read_state;
    unsigned long long size;
    const char *text;
};

struct ServersKeyCtx
{
    const char *key;
    const char *id;
    unsigned long long run_u64;
};

struct ServersJsonOutHelpCtx
{
    const Json *json;
    unsigned int help;
    const CellOwner *owner;
    SignatureStore *store;
};

struct ServersPathLineCtx
{
    const char *path;
    unsigned int line;
    unsigned int *into;
};

struct ServersPathLineFromCtx
{
    const char *path;
    unsigned int *line_pointer;
    char *from_capacity;
};

struct ServersJsonNodeOtherwiseCtx
{
    const Json *json;
    unsigned int node;
    unsigned long long otherwise;
};

struct ServersReadStateAnswerCtx
{
    ServersReadState *read_state;
    LspAnswer *answer;
};

struct ServersServerCommandCtx
{
    Lsp *server;
    const char *command;
};

struct ServersUriCtx
{
    const char *uri;
    int open;
};

struct ServersPathLspCtx
{
    const char *path;
    Lsp *lsp;
};

struct ServersRootSizeCtx
{
    const char *root;
    unsigned long long *size_pointer;
};

struct ServersPathKeyCtx
{
    const char *path;
    char *key_out;
};

struct ServersPathUriCtx
{
    const char *path;
    char *uri_out;
};

struct ServersKeyCheckerCtx
{
    const char *key;
    unsigned int checker;
};

struct ServersCtx
{
    const Lsp *server_read;
};

struct ServersRootTypeCtx
{
    char *root_out;
};

typedef struct
{
    void (*read_state_begin)(const ServersReadStateAnswerCtx *args);
    unsigned int (*answer_read)(const ServersReadStateAnswerCtx *args);
} ServersReadStateAnswerNs;
EMBED_TABLE_LAYOUT(ServersReadStateAnswerNs, read_state_begin, answer_read);
EMBED_TABLE_STORAGE ServersReadStateAnswerNs servers_read_state_answer_internal EMBED_UNUSED = {
    .read_state_begin = servers_read_state_begin,
    .answer_read = servers_answer_read,
};

typedef struct
{
    int (*check_work_state_init)(const ServersQueueFilesCtx *args);
    void (*check_files_append)(const ServersQueueFilesCtx *args);
    void (*check_queued_cleared)(const ServersQueueFilesCtx *args);
} ServersQueueFilesNs;
EMBED_TABLE_LAYOUT(ServersQueueFilesNs, check_work_state_init, check_files_append, check_queued_cleared);
EMBED_TABLE_STORAGE ServersQueueFilesNs servers_queue_files_internal EMBED_UNUSED = {
    .check_work_state_init = servers_check_work_state_init,
    .check_files_append = servers_check_files_append,
    .check_queued_cleared = servers_check_queued_cleared,
};

typedef struct
{
    int (*check_queue_append)(const ServersQueueCtx *args);
} ServersQueueNs;
EMBED_TABLE_LAYOUT(ServersQueueNs, check_queue_append);
EMBED_TABLE_STORAGE ServersQueueNs servers_queue_internal EMBED_UNUSED = {
    .check_queue_append = servers_check_queue_append,
};

typedef struct
{
    int (*later)(const ServersRunCtx *args);
} ServersRunNs;
EMBED_TABLE_LAYOUT(ServersRunNs, later);
EMBED_TABLE_STORAGE ServersRunNs servers_run_internal EMBED_UNUSED = {
    .later = servers_later,
};

typedef struct
{
    int (*later_dispatch)(const ServersRunSizeCtx *args);
} ServersRunSizeNs;
EMBED_TABLE_LAYOUT(ServersRunSizeNs, later_dispatch);
EMBED_TABLE_STORAGE ServersRunSizeNs servers_run_size_internal EMBED_UNUSED = {
    .later_dispatch = servers_later_dispatch,
};

typedef struct
{
    int (*spec_for)(const ServersLanguageCtx *args);
    Lsp *(*server)(const ServersLanguageCtx *args);
} ServersLanguageNs;
EMBED_TABLE_LAYOUT(ServersLanguageNs, spec_for, server);
EMBED_TABLE_STORAGE ServersLanguageNs servers_language_internal EMBED_UNUSED = {
    .spec_for = servers_spec_for,
    .server = servers_server,
};

typedef struct
{
    Lsp *(*owner_get)(const ServersPathLspCtx *args);
    Lsp *(*owner_start)(const ServersPathLspCtx *args);
    Lsp *(*owner_answering)(const ServersPathLspCtx *args);
    void (*language_forgotten)(const ServersPathLspCtx *args);
    void (*stop_later)(const ServersPathLspCtx *args);
    int (*slice)(const ServersPathLspCtx *args);
    void (*slice_close)(const ServersPathLspCtx *args);
    void (*plugins_close)(const ServersPathLspCtx *args);
    int (*check_allocs)(const ServersPathLspCtx *args);
} ServersPathLspNs;
EMBED_TABLE_LAYOUT(ServersPathLspNs, owner_get, owner_start, owner_answering, language_forgotten, stop_later, slice,
                   slice_close, plugins_close, check_allocs);
EMBED_TABLE_STORAGE ServersPathLspNs servers_path_lsp_internal EMBED_UNUSED = {
    .owner_get = servers_owner_get,
    .owner_start = servers_owner_start,
    .owner_answering = servers_owner_answering,
    .language_forgotten = servers_language_forgotten,
    .stop_later = servers_stop_later,
    .slice = servers_slice,
    .slice_close = servers_slice_close,
    .plugins_close = servers_plugins_close,
    .check_allocs = servers_check_allocs,
};

typedef struct
{
    int (*slicing)(const ServersCtx *args);
    void (*request_begin)(const ServersCtx *args);
    void (*request_end)(const ServersCtx *args);
    void (*request_note)(const ServersCtx *args);
} ServersNsTable;
EMBED_TABLE_LAYOUT(ServersNsTable, slicing, request_begin, request_end, request_note);
EMBED_TABLE_STORAGE ServersNsTable servers_internal EMBED_UNUSED = {
    .slicing = servers_slicing,
    .request_begin = servers_request_begin,
    .request_end = servers_request_end,
    .request_note = servers_request_note,
};

typedef struct
{
    void (*language_note)(const ServersPathLanguageCtx *args);
    void (*id_get)(const ServersPathLanguageCtx *args);
} ServersPathLanguageNs;
EMBED_TABLE_LAYOUT(ServersPathLanguageNs, language_note, id_get);
EMBED_TABLE_STORAGE ServersPathLanguageNs servers_path_language_internal EMBED_UNUSED = {
    .language_note = servers_language_note,
    .id_get = servers_id_get,
};

typedef struct
{
    Lsp *(*launch)(const ServersRootCtx *args);
} ServersRootNsTable;
EMBED_TABLE_LAYOUT(ServersRootNsTable, launch);
EMBED_TABLE_STORAGE ServersRootNsTable servers_root_internal EMBED_UNUSED = {
    .launch = servers_launch,
};

typedef struct
{
    void (*recv)(const LspRecvCfg *args);
} LspRecvNs;
EMBED_TABLE_LAYOUT(LspRecvNs, recv);
EMBED_TABLE_STORAGE LspRecvNs lsp_recv EMBED_UNUSED = {
    .recv = servers_recv,
};

typedef struct
{
    unsigned int (*read)(const ServersReadStateCtx *args);
    unsigned long long (*hash_get)(const ServersReadStateCtx *args);
} ServersReadStateNs;
EMBED_TABLE_LAYOUT(ServersReadStateNs, read, hash_get);
EMBED_TABLE_STORAGE ServersReadStateNs servers_read_state_internal EMBED_UNUSED = {
    .read = servers_read,
    .hash_get = servers_hash_get,
};

typedef struct
{
    int (*request)(const ServersErrMsgCtx *args);
} ServersErrMsgNsTable;
EMBED_TABLE_LAYOUT(ServersErrMsgNsTable, request);
EMBED_TABLE_STORAGE ServersErrMsgNsTable servers_err_msg_internal EMBED_UNUSED = {
    .request = servers_request,
};

typedef struct
{
    int (*request_at)(const ServersPathCtx *args);
} ServersPathNsTable;
EMBED_TABLE_LAYOUT(ServersPathNsTable, request_at);
EMBED_TABLE_STORAGE ServersPathNsTable servers_path_internal EMBED_UNUSED = {
    .request_at = servers_request_at,
};

typedef struct
{
    unsigned long long (*integer)(const ServersJsonNodeOtherwiseCtx *args);
    TextPosition (*place)(const ServersJsonNodeOtherwiseCtx *args);
} ServersJsonNodeOtherwiseNs;
EMBED_TABLE_LAYOUT(ServersJsonNodeOtherwiseNs, integer, place);
EMBED_TABLE_STORAGE ServersJsonNodeOtherwiseNs servers_json_node_otherwise_internal EMBED_UNUSED = {
    .integer = servers_json_integer,
    .place = servers_position,
};

typedef struct
{
    void (*path_write)(const ServersPathErrMsgCtx *args);
    void (*tree_path)(const ServersPathErrMsgCtx *args);
} ServersPathErrMsgNs;
EMBED_TABLE_LAYOUT(ServersPathErrMsgNs, path_write, tree_path);
EMBED_TABLE_STORAGE ServersPathErrMsgNs servers_path_err_msg_internal EMBED_UNUSED = {
    .path_write = servers_path_write,
    .tree_path = servers_tree_path,
};

typedef struct
{
    void (*workspace_edit_get)(const ServersJsonTreeOutCtx *args);
} ServersJsonTreeOutNs;
EMBED_TABLE_LAYOUT(ServersJsonTreeOutNs, workspace_edit_get);
EMBED_TABLE_STORAGE ServersJsonTreeOutNs servers_json_tree_out_internal EMBED_UNUSED = {
    .workspace_edit_get = servers_workspace_edit_get,
};

typedef struct
{
    void (*projects_in)(const ServersRootOutCtx *args);
} ServersRootOutNs;
EMBED_TABLE_LAYOUT(ServersRootOutNs, projects_in);
EMBED_TABLE_STORAGE ServersRootOutNs servers_root_out_internal EMBED_UNUSED = {
    .projects_in = servers_projects_in,
};

typedef struct
{
    void (*markdown_get)(const ServersJsonOutCtx *args);
} ServersJsonOutNs;
EMBED_TABLE_LAYOUT(ServersJsonOutNs, markdown_get);
EMBED_TABLE_STORAGE ServersJsonOutNs servers_json_out_internal EMBED_UNUSED = {
    .markdown_get = servers_markdown_get,
};

typedef struct
{
    void (*item_get)(const ServersJsonOneCtx *args);
} ServersJsonOneNs;
EMBED_TABLE_LAYOUT(ServersJsonOneNs, item_get);
EMBED_TABLE_STORAGE ServersJsonOneNs servers_json_one_internal EMBED_UNUSED = {
    .item_get = servers_item_get,
};

typedef struct
{
    int (*signature_get)(const ServersJsonOutHelpCtx *args);
} ServersJsonOutHelpNs;
EMBED_TABLE_LAYOUT(ServersJsonOutHelpNs, signature_get);
EMBED_TABLE_STORAGE ServersJsonOutHelpNs servers_json_out_help_internal EMBED_UNUSED = {
    .signature_get = servers_signature_get,
};

typedef struct
{
    void (*diagnostic_get)(const ServersJsonCtx *args);
} ServersJsonNs;
EMBED_TABLE_LAYOUT(ServersJsonNs, diagnostic_get);
EMBED_TABLE_STORAGE ServersJsonNs servers_json_internal EMBED_UNUSED = {
    .diagnostic_get = servers_diagnostic_get,
};

typedef struct
{
    int (*overlaps)(const ServersJsonFromCtx *args);
} ServersJsonFromNs;
EMBED_TABLE_LAYOUT(ServersJsonFromNs, overlaps);
EMBED_TABLE_STORAGE ServersJsonFromNs servers_json_from_internal EMBED_UNUSED = {
    .overlaps = servers_overlaps,
};

typedef struct
{
    int (*capable)(const ServersServerCtx *args);
    int (*capable_true)(const ServersServerCtx *args);
} ServersServerNs;
EMBED_TABLE_LAYOUT(ServersServerNs, capable, capable_true);
EMBED_TABLE_STORAGE ServersServerNs servers_server_internal EMBED_UNUSED = {
    .capable = servers_capable,
    .capable_true = servers_capable_true,
};

typedef struct
{
    int (*capable_command)(const ServersServerCommandCtx *args);
    void (*reread_open)(const ServersServerCommandCtx *args);
} ServersServerCommandNs;
EMBED_TABLE_LAYOUT(ServersServerCommandNs, capable_command, reread_open);
EMBED_TABLE_STORAGE ServersServerCommandNs servers_server_command_internal EMBED_UNUSED = {
    .capable_command = servers_capable_command,
    .reread_open = servers_reread_open,
};

typedef struct
{
    int (*selection)(const ServersPathErrMsgOutCtx *args);
} ServersPathErrMsgOutNs;
EMBED_TABLE_LAYOUT(ServersPathErrMsgOutNs, selection);
EMBED_TABLE_STORAGE ServersPathErrMsgOutNs servers_path_err_msg_out_internal EMBED_UNUSED = {
    .selection = servers_selection,
};

typedef struct
{
    int (*slice_send)(const ServersPathSizeRootCtx *args);
} ServersPathSizeRootNs;
EMBED_TABLE_LAYOUT(ServersPathSizeRootNs, slice_send);
EMBED_TABLE_STORAGE ServersPathSizeRootNs servers_path_size_root_internal EMBED_UNUSED = {
    .slice_send = servers_slice_send,
};

typedef struct
{
    int (*slice_in)(const ServersPathLineCtx *args);
} ServersPathLineNs;
EMBED_TABLE_LAYOUT(ServersPathLineNs, slice_in);
EMBED_TABLE_STORAGE ServersPathLineNs servers_path_line_internal EMBED_UNUSED = {
    .slice_in = servers_slice_in,
};

typedef struct
{
    int (*slice_out)(const ServersPathLineFromCtx *args);
} ServersPathLineFromNs;
EMBED_TABLE_LAYOUT(ServersPathLineFromNs, slice_out);
EMBED_TABLE_STORAGE ServersPathLineFromNs servers_path_line_from_internal EMBED_UNUSED = {
    .slice_out = servers_slice_out,
};

typedef struct
{
    int (*slice_ranged_in)(const ServersPathJsonCtx *args);
} ServersPathJsonNs;
EMBED_TABLE_LAYOUT(ServersPathJsonNs, slice_ranged_in);
EMBED_TABLE_STORAGE ServersPathJsonNs servers_path_json_internal EMBED_UNUSED = {
    .slice_ranged_in = servers_slice_ranged_in,
};

typedef struct
{
    char *(*slice_diagnostics)(const ServersPathSizeCtx *args);
    char *(*published_alloc)(const ServersPathSizeCtx *args);
} ServersPathSizeNsTable;
EMBED_TABLE_LAYOUT(ServersPathSizeNsTable, slice_diagnostics, published_alloc);
EMBED_TABLE_STORAGE ServersPathSizeNsTable servers_path_size_internal EMBED_UNUSED = {
    .slice_diagnostics = servers_slice_diagnostics,
    .published_alloc = servers_published_alloc,
};

typedef struct
{
    int (*slices_cut)(const ServersPathSizeRootErrMsgCtx *args);
} ServersPathSizeRootErrMsgNs;
EMBED_TABLE_LAYOUT(ServersPathSizeRootErrMsgNs, slices_cut);
EMBED_TABLE_STORAGE ServersPathSizeRootErrMsgNs servers_path_size_root_err_msg_internal EMBED_UNUSED = {
    .slices_cut = servers_slices_cut,
};

typedef struct
{
    int (*cut_send)(const ServersErrMsgServerCtx *args);
    Lsp *(*plugin_get)(const ServersErrMsgServerCtx *args);
} ServersErrMsgServerNs;
EMBED_TABLE_LAYOUT(ServersErrMsgServerNs, cut_send, plugin_get);
EMBED_TABLE_STORAGE ServersErrMsgServerNs servers_err_msg_server_internal EMBED_UNUSED = {
    .cut_send = servers_cut_send,
    .plugin_get = servers_plugin_get,
};

typedef struct
{
    char *(*text_alloc)(const ServersPathSizeTypeCtx *args);
} ServersPathSizeTypeInternalNs;
EMBED_TABLE_LAYOUT(ServersPathSizeTypeInternalNs, text_alloc);
EMBED_TABLE_STORAGE ServersPathSizeTypeInternalNs servers_path_size_type_internal EMBED_UNUSED = {
    .text_alloc = servers_text_alloc,
};

typedef struct
{
    void (*key_get)(const ServersPathKeyCtx *args);
} ServersPathKeyNs;
EMBED_TABLE_LAYOUT(ServersPathKeyNs, key_get);
EMBED_TABLE_STORAGE ServersPathKeyNs servers_path_key_internal EMBED_UNUSED = {
    .key_get = servers_key_get,
};

typedef struct
{
    void (*uri_get)(const ServersPathUriCtx *args);
} ServersPathUriNs;
EMBED_TABLE_LAYOUT(ServersPathUriNs, uri_get);
EMBED_TABLE_STORAGE ServersPathUriNs servers_path_uri_internal EMBED_UNUSED = {
    .uri_get = servers_uri_get,
};

typedef struct
{
    void (*emit_file)(const ServersSinkKeyCtx *args);
    void (*emit_reporting_attributes)(const ServersSinkKeyCtx *args);
} ServersSinkKeyNs;
EMBED_TABLE_LAYOUT(ServersSinkKeyNs, emit_file, emit_reporting_attributes);
EMBED_TABLE_STORAGE ServersSinkKeyNs servers_sink_key_internal EMBED_UNUSED = {
    .emit_file = servers_emit_file,
    .emit_reporting_attributes = servers_emit_reporting_attributes,
};

typedef struct
{
    void (*findings_store)(const ServersSizeCtx *args);
} ServersSizeNs;
EMBED_TABLE_LAYOUT(ServersSizeNs, findings_store);
EMBED_TABLE_STORAGE ServersSizeNs servers_size_internal EMBED_UNUSED = {
    .findings_store = servers_findings_store,
};

typedef struct
{
    void (*run_checkers)(const ServersPathSizeRootSinkCtx *args);
    void (*check_own)(const ServersPathSizeRootSinkCtx *args);
    int (*own_reads)(const ServersPathSizeRootSinkCtx *args);
} ServersPathSizeRootSinkNs;
EMBED_TABLE_LAYOUT(ServersPathSizeRootSinkNs, run_checkers, check_own, own_reads);
EMBED_TABLE_STORAGE ServersPathSizeRootSinkNs servers_path_size_root_sink_internal EMBED_UNUSED = {
    .run_checkers = servers_run_checkers,
    .check_own = servers_check_own,
    .own_reads = servers_own_reads,
};

typedef struct
{
    int (*plugins_open)(const ServersPathSizeLanguageCtx *args);
    void (*plugins_change)(const ServersPathSizeLanguageCtx *args);
} ServersPathSizeLanguageNs;
EMBED_TABLE_LAYOUT(ServersPathSizeLanguageNs, plugins_open, plugins_change);
EMBED_TABLE_STORAGE ServersPathSizeLanguageNs servers_path_size_language_internal EMBED_UNUSED = {
    .plugins_open = servers_plugins_open,
    .plugins_change = servers_plugins_change,
};

typedef struct
{
    Lsp *(*plugin_owner_get)(const ServersPathIdCtx *args);
} ServersPathIdNs;
EMBED_TABLE_LAYOUT(ServersPathIdNs, plugin_owner_get);
EMBED_TABLE_STORAGE ServersPathIdNs servers_path_id_internal EMBED_UNUSED = {
    .plugin_owner_get = servers_plugin_owner_get,
};

typedef struct
{
    int (*plugin_program)(const ServersErrMsgJsonCtx *args);
} ServersErrMsgJsonNs;
EMBED_TABLE_LAYOUT(ServersErrMsgJsonNs, plugin_program);
EMBED_TABLE_STORAGE ServersErrMsgJsonNs servers_err_msg_json_internal EMBED_UNUSED = {
    .plugin_program = servers_plugin_program,
};

typedef struct
{
    void (*plugin_folder_append)(const ServersTextCtx *args);
} ServersTextNs;
EMBED_TABLE_LAYOUT(ServersTextNs, plugin_folder_append);
EMBED_TABLE_STORAGE ServersTextNs servers_text_internal EMBED_UNUSED = {
    .plugin_folder_append = servers_plugin_folder_append,
};

typedef struct
{
    void (*plugin_args)(const ServersJsonServerCtx *args);
} ServersJsonServerNs;
EMBED_TABLE_LAYOUT(ServersJsonServerNs, plugin_args);
EMBED_TABLE_STORAGE ServersJsonServerNs servers_json_server_internal EMBED_UNUSED = {
    .plugin_args = servers_plugin_args,
};

typedef struct
{
    void (*check_tree_own)(const ServersServersFilesCtx *args);
    void (*check_tree_with_checkers)(const ServersServersFilesCtx *args);
    unsigned int (*check_files)(const ServersServersFilesCtx *args);
} ServersFilesNs;
EMBED_TABLE_LAYOUT(ServersFilesNs, check_tree_own, check_tree_with_checkers, check_files);
EMBED_TABLE_STORAGE ServersFilesNs servers_files_internal EMBED_UNUSED = {
    .check_tree_own = servers_check_tree_own,
    .check_tree_with_checkers = servers_check_tree_with_checkers,
    .check_files = servers_check_files,
};

typedef struct
{
    unsigned long long (*run_count)(const ServersKeyCtx *args);
    int (*run_last)(const ServersKeyCtx *args);
} ServersKeyNs;
EMBED_TABLE_LAYOUT(ServersKeyNs, run_count, run_last);
EMBED_TABLE_STORAGE ServersKeyNs servers_key_internal EMBED_UNUSED = {
    .run_count = servers_run_count,
    .run_last = servers_run_last,
};

typedef struct
{
    int (*check_open)(const ServersUriCtx *args);
    void (*check_open_set)(const ServersUriCtx *args);
} ServersUriNs;
EMBED_TABLE_LAYOUT(ServersUriNs, check_open, check_open_set);
EMBED_TABLE_STORAGE ServersUriNs servers_uri_internal EMBED_UNUSED = {
    .check_open = servers_check_open,
    .check_open_set = servers_check_open_set,
};

typedef struct
{
    char *(*check_tree_files)(const ServersRootSizeCtx *args);
} ServersRootSizeNs;
EMBED_TABLE_LAYOUT(ServersRootSizeNs, check_tree_files);
EMBED_TABLE_STORAGE ServersRootSizeNs servers_root_size_internal EMBED_UNUSED = {
    .check_tree_files = servers_check_tree_files,
};

typedef struct
{
    int (*check_files_change)(const ServersFilesCountCtx *args);
} ServersFilesCountNs;
EMBED_TABLE_LAYOUT(ServersFilesCountNs, check_files_change);
EMBED_TABLE_STORAGE ServersFilesCountNs servers_files_count_internal EMBED_UNUSED = {
    .check_files_change = servers_check_files_change,
};

typedef struct
{
    unsigned int (*check_queue)(const ServersCountCtx *args);
} ServersCountNs;
EMBED_TABLE_LAYOUT(ServersCountNs, check_queue);
EMBED_TABLE_STORAGE ServersCountNs servers_count_internal EMBED_UNUSED = {
    .check_queue = servers_check_queue,
};

typedef struct
{
    void (*let_go_clear)(const ServersKeyCheckerCtx *args);
    void (*wake)(const ServersKeyCheckerCtx *args);
    void (*gathering_end)(const ServersKeyCheckerCtx *args);
    int (*letting_go)(const ServersKeyCheckerCtx *args);
    int (*was_wake)(const ServersKeyCheckerCtx *args);
    void (*let_go_get)(const ServersKeyCheckerCtx *args);
} ServersKeyCheckerNs;
EMBED_TABLE_LAYOUT(ServersKeyCheckerNs, let_go_clear, wake, gathering_end, letting_go, was_wake, let_go_get);
EMBED_TABLE_STORAGE ServersKeyCheckerNs servers_key_checker_internal EMBED_UNUSED = {
    .let_go_clear = servers_let_go_clear,
    .wake = servers_wake,
    .gathering_end = servers_gathering_end,
    .letting_go = servers_letting_go,
    .was_wake = servers_was_wake,
    .let_go_get = servers_let_go_get,
};

typedef struct
{
    void (*check_one)(const ServersPathSinkCtx *args);
} ServersPathSinkNs;
EMBED_TABLE_LAYOUT(ServersPathSinkNs, check_one);
EMBED_TABLE_STORAGE ServersPathSinkNs servers_path_sink_internal EMBED_UNUSED = {
    .check_one = servers_check_one,
};

typedef struct
{
    int (*gather)(const ServersSizeKeyCtx *args);
} ServersSizeKeyNs;
EMBED_TABLE_LAYOUT(ServersSizeKeyNs, gather);
EMBED_TABLE_STORAGE ServersSizeKeyNs servers_size_key_internal EMBED_UNUSED = {
    .gather = servers_gather,
};

typedef struct
{
    void (*check_set)(const ServersSinkCtx *args);
} ServersSinkNs;
EMBED_TABLE_LAYOUT(ServersSinkNs, check_set);
EMBED_TABLE_STORAGE ServersSinkNs servers_sink_internal EMBED_UNUSED = {
    .check_set = servers_check_set,
};

typedef struct
{
    void (*check_count)(const ServersOnCtx *args);
} ServersOnNs;
EMBED_TABLE_LAYOUT(ServersOnNs, check_count);
EMBED_TABLE_STORAGE ServersOnNs servers_on_internal EMBED_UNUSED = {
    .check_count = servers_check_count,
};

typedef struct
{
    int (*line_names)(const ServersSizeLengthCtx *args);
} ServersSizeLengthNs;
EMBED_TABLE_LAYOUT(ServersSizeLengthNs, line_names);
EMBED_TABLE_STORAGE ServersSizeLengthNs servers_size_length_internal EMBED_UNUSED = {
    .line_names = servers_line_names,
};

typedef struct
{
    int (*attribute_get)(const ServersLengthCtx *args);
} ServersLengthNs;
EMBED_TABLE_LAYOUT(ServersLengthNs, attribute_get);
EMBED_TABLE_STORAGE ServersLengthNs servers_length_internal EMBED_UNUSED = {
    .attribute_get = servers_attribute_get,
};

#endif
