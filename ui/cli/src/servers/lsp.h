// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lsp.h: a client of a language server, such as clangd, over its input and output. Each message is a Content-Length
// header and a JSON body, as the Language Server Protocol frames them. A request waits for its answer up to a time that
// it gets. What the server sends unprompted goes to the function that the server started with. That is a notification,
// such as the diagnostics of a file, or a request, such as an edit to apply. The client answers a request with what
// that function writes.
//
// The editor counts a line's columns in UTF-16 units, as the protocol does where nothing tells it otherwise. Thus
// positions pass between them as they are. The whole text goes with each change (lsp.c, lsp_wire.c, lsp_start.c,
// lsp_files.c).
#ifndef LSP_H
#define LSP_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../command_line/cli_internal.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "embed_dispatch_layout.h"

typedef struct CliLspErrMsgCfg CliLspErrMsgCfg;
typedef struct CliLspErrMsgLengthCfg CliLspErrMsgLengthCfg;
typedef struct CliLspErrMsgTextCfg CliLspErrMsgTextCfg;
typedef struct CliLspSizeErrMsgCfg CliLspSizeErrMsgCfg;
typedef struct CliLspPathCfg CliLspPathCfg;
typedef struct CliLspBodyCfg CliLspBodyCfg;
typedef struct CliLspWriterCfg CliLspWriterCfg;
typedef struct CliLspWriterLockCfg CliLspWriterLockCfg;
typedef struct CliLspReaderCfg CliLspReaderCfg;
typedef struct CliLspCapacityCfg CliLspCapacityCfg;
typedef struct CliLspLengthCfg CliLspLengthCfg;
typedef struct CliLspReaderSizeCfg CliLspReaderSizeCfg;
typedef struct CliLspContextCfg CliLspContextCfg;
typedef struct CliLspSizeCfg CliLspSizeCfg;
typedef struct CliLspLengthUriCfg CliLspLengthUriCfg;
typedef struct CliLspPathOutCfg CliLspPathOutCfg;
typedef struct CliLspSizePathCfg CliLspSizePathCfg;
typedef struct CliLspCapacityPathCfg CliLspCapacityPathCfg;
typedef struct CliLspCfg CliLspCfg;
typedef struct CliLspSizeTypeCfg CliLspSizeTypeCfg;

// the max requests that wait on answers at once, and the max bytes of what the server writes to its errors that orior
// keeps
#define CLI_LSP_WAITERS 64u
#define CLI_LSP_COMPLAINT 4096u

// the max bytes of orior's answer to a request of the server's
#define CLI_LSP_ANSWERED (1ULL << 20u)

// The max methods that orior takes from one server. Then the max bytes of one method's name with its terminator. The
// reader drops and logs a message of the server's with a method outside its table. A request for that method gets the
// error Method not found
#define CLI_LSP_METHODS 64u
#define CLI_LSP_METHOD_LEN 128u

// A running language server
typedef struct CliLsp CliLsp;

// A request's answer: the message it came in, in a cell of the message's length. The request gives the cell back to the
// owner it counts against. Also the part of it that answers, with a 0 at its end, and that part's size. `timed_out` is
// 1 where the server did not answer in the wait, and 0 otherwise
typedef struct
{
    char *message;
    const char *text;
    unsigned long long size;
    int timed_out;
} CliLspAnswer;

// what the server sends unprompted: the method, and `size` bytes of its params as JSON. The answer to a request goes
// into `answer` as JSON, `null` where the call writes nothing. Nothing goes back for a notification
typedef void (*CliLspRecvFn)(const CliLspRecvCfg *args);

// Where a framed message comes from: a function that reads a piece of at max `capacity` bytes, 0 at the end, and its
// source. Also what the call read and did not take yet
typedef struct
{
    unsigned long long (*read)(const CliSourcePieceCapacityCfg *args);
    void *source;
    char buf[65536];
    unsigned long long start;
    unsigned long long end;
} CliLspReader;

// Where a framed message goes: a function that writes `size` bytes whole, 1, or 0 where it could not, and its sink.
// Then the ring that each message goes out whole on, one at a time, which the writer's owner keeps
typedef struct
{
    int (*write)(const CliSinkBytesSizeCfg *args);
    void *sink;
    CliJobRing *writes;
} CliLspWriter;

// A piece of a message's body: its bytes, written as they are, or as a JSON string's characters where `quoted`. The
// bytes are at `bytes`, or in the movable cell `cell` from `offset` where the caller gives that
typedef struct
{
    const char *bytes;
    unsigned long long size;
    int quoted;
    const CarcerMovableEntry *cell;
    unsigned long long offset;
} CliLspPart;

// a piece of a message written as the literal `text_` is, its size counted from the literal
#define CLI_LSP_RAW(text_) {(text_), sizeof(text_) - 1ULL, 0, NULL, 0ULL}

// `size` bytes of a JSON body, framed and written whole by `writer`, as one job of its ring. 1, or 0 with why
// (lsp_wire.c)
int cli_lsp_send(const CliLspWriterCfg *args);
// the same for a body made of `count` pieces, each text written as a JSON string's characters as it goes. Thus the call
// never copies a file's whole text. It answers as cli_lsp_send does
int cli_lsp_send_parts(const CliLspWriterLockCfg *args);
// one message read from `reader` into `body`, sized for `capacity`, with its size into `size`. The call reads and lets
// go a body larger than the capacity, and reads the next one. 1, or 0 where the reader's source ended, the message gave
// no length, or the body is no JSON
int cli_lsp_read_message(const CliLspReaderCfg *args);
// one message read into a cell of its length with a 0 after it, counted to `owner`, with its size into `size`. The call
// reads and lets go a body that the cells cannot meet or that is no JSON, and reads the next one. The cell, which the
// caller gives back, or NULL where the source ended
char *cli_lsp_message_alloc(const CliLspReaderSizeCfg *args);
// the member `name` of a message's top object, as its start and length in the body. 1, or 0 where it has none
int cli_lsp_member(const CliLspBodyCfg *args);
// a JSON string of `length` bytes read as its characters into `out`, sized for `capacity`: 1, or 0 where it is no
// string or does not fit (lsp_wire.c)
int cli_lsp_string(const CliLspCapacityCfg *args);

// a path, as the protocol names a file, into `uri`, sized for `capacity`: file:///D:/a/b%20c on Windows, file:///a/b
// elsewhere
void cli_lsp_uri_get(const CliLspCapacityPathCfg *args);
// the path that a file: URI of `length` bytes names, into `path`, sized for CLI_PATH_MAX_LEN. 1, or 0 where it names
// none
int cli_lsp_path_get(const CliLspLengthUriCfg *args);
// the one name that a file goes by, however a server writes its URI, into `key`, sized for CLI_PATH_MAX_LEN. It is its
// path with forward slashes, in lower case on Windows, whose paths do not tell files apart by case
void cli_lsp_key_get(const CliLspLengthCfg *args);

// the server `program` started with `args`, `count` of them, at `root`. It reads the tree there with its own `options`,
// `length` bytes of JSON, with the settings `settings`, `setting_count` of them. `recv` takes what it sends unprompted.
// The server, referenced once for its starter, or NULL with why (lsp_start.c).
//
// Where `overseen` names it, the server reports to the overseer under that name. It reports its start, its readiness,
// its stop, and an end it did not ask for. `overseen_role` is its `role` there. `methods`, `method_count` of them, are
// the methods that `recv` takes. The call refuses a table past CLI_LSP_METHODS, or a name past CLI_LSP_METHOD_LEN,
// before the server starts.
//
// The server starts confined in its box (cli_box_made), and each child of it runs in the same box (platform.h). The box
// also holds the folders of `more`, or none where it is NULL
CliLsp *cli_lsp_start(const CliLspErrMsgCfg *args);
// the server referenced once more
void cli_lsp_ref(const CliLspContextCfg *args);
// a reference given back. The last one ends the server
void cli_lsp_unref(const CliLspContextCfg *args);

// what the server reported that it can do, as JSON, as it answered `initialize`. Its size goes into `size`, and its
// text into `out` of `capacity` bytes with its end, "" with no `out` (lsp.c)
const char *cli_lsp_capabilities(const CliLspSizeTypeCfg *args);
// the process that the server runs as
unsigned long long cli_lsp_pid(const CliLspSizeTypeCfg *args);
// whether the server still runs, with no stop and no end of its output
int cli_lsp_alive(const CliLspContextCfg *args);
// the last line that the server wrote to its errors, or nothing, into `out`
void cli_lsp_complaint(const CliLspPathOutCfg *args);
// a request to the server to end. The call ends it where it does not
void cli_lsp_stop(const CliLspContextCfg *args);
// the server's process ended at once, with no request to end; its readers then end as for an end it did not ask for
// (lsp.c)
void cli_lsp_kill(const CliLspContextCfg *args);

// a request of `method` with `length` bytes of JSON params. The call waits up to `wait` milliseconds for its answer,
// and passes it over in `answer`. The caller gives its message back to g_cli_servers_owner, NULL where the request
// failed. 1, or 0 with why (lsp.c)
int cli_lsp_request(const CliLspErrMsgLengthCfg *args);
// a notification sent. It answers as cli_lsp_request does
int cli_lsp_notify(const CliLspErrMsgLengthCfg *args);
// the request that the server sent, and that its receiver handles now, left for a later answer. Its id's JSON goes into
// `id`, sized for `capacity`. 1, or 0 where the received message is no request, or its id does not fit
int cli_lsp_answer_later(const CliLspCfg *args);
typedef struct
{
    CliLsp *lsp;
    const char *id;
    const char *result;
    unsigned long long size;
    VerbaLinea *err_msg;
} CliLspAnsweredCfg;
// the request of the id `id` of the server `lsp`, answered with `size` bytes of JSON `result`. 1, or 0 with why (lsp.c)
int cli_lsp_answered(const CliLspAnsweredCfg *args);
// the params of a request about the place `line`, `col` of `path`, written with `added` members of JSON after the
// place, where the caller gives them (lsp_wire.c)
void cli_lsp_at(const CliLspPathCfg *args);

// the file at `path` opened in the server as `language_id`, with `length` bytes of `text`. 1, or 0 with why
// (lsp_files.c)
int cli_lsp_open(const CliLspErrMsgTextCfg *args);
// the file given its new whole text. It answers as cli_lsp_open does
int cli_lsp_change(const CliLspErrMsgTextCfg *args);
// the file given the text it last got again, as a new version. The server then reads again what the file includes or
// imports. It answers as cli_lsp_open does
int cli_lsp_read_again(const CliLspErrMsgTextCfg *args);
// the file closed. It answers as cli_lsp_open does
int cli_lsp_close(const CliLspErrMsgTextCfg *args);
// the version of `path` that the server last got, 0 where it has none open
unsigned long long cli_lsp_version(const CliLspPathOutCfg *args);
// whether the server has `path` open
int cli_lsp_has(const CliLspPathOutCfg *args);
// the size of the text that the server last got of a file it has open, into `size`. 1, or 0 where it has none
int cli_lsp_text_size(const CliLspSizePathCfg *args);
// that text into `out`. It answers as cli_lsp_text_size does
int cli_lsp_text(const CliLspPathOutCfg *args);
// the URIs of the files that the server has open, each with a 0 at its end, in a cell of their size counted to `owner`.
// Their size goes into `size`. NULL where it has none
char *cli_lsp_open_uris_alloc(const CliLspSizeCfg *args);
// each file that the server has open, with the text it last got, passed to `each`
void cli_lsp_open_each(const CliLspContextCfg *args);

struct CliLspErrMsgCfg
{
    VerbaLinea *err_msg;
    unsigned int count;
    unsigned long long length;
    const char *program;
    const char *const *request;
    const char *root;
    const char *options;
    const PlatformSetting *settings;
    unsigned int setting_count;
    CliLspRecvFn recv;
    void *context;
    const char *overseen;
    unsigned int overseen_role;
    const char *const *methods;
    unsigned int method_count;
    const PlatformBox *more;
};

struct CliLspErrMsgLengthCfg
{
    VerbaLinea *err_msg;
    unsigned long long length;
    CliLsp *lsp;
    const char *method;
    const char *params;
    unsigned long long wait;
    CliLspAnswer *answer;
};

struct CliLspErrMsgTextCfg
{
    VerbaLinea *err_msg;
    const char *text;
    const CarcerMovableEntry *cell;
    unsigned long long at;
    unsigned long long length;
    const char *path;
    CliLsp *lsp;
    const char *language_id;
};

struct CliLspSizeErrMsgCfg
{
    unsigned long long size_value;
    VerbaLinea *err_msg;
    CliLsp *lsp;
    const char *id_read;
    const char *result;
};

struct CliLspPathCfg
{
    const char *path;
    unsigned int line;
    unsigned int col;
    const char *added;
    VerbaLinea *params_verba_linea_pointer;
};

struct CliLspBodyCfg
{
    const char *body;
    unsigned long long size_value;
    const char *name;
    unsigned long long *start;
    unsigned long long *length_pointer;
};

struct CliLspWriterCfg
{
    const CliLspWriter *writer;
    const char *body;
    unsigned long long size_value;
    VerbaLinea *err_msg;
};

struct CliLspWriterLockCfg
{
    const CliLspWriter *writer;
    VerbaLinea *err_msg;
    const CliLspPart *parts;
    unsigned int count;
};

// A read of one message: the reader, where its body goes and the bound on it, its length, and where a refusal's reason
// goes. The ask of a message past its bound, a head past its bound, or a body that is not JSON whole is a refusal
struct CliLspReaderCfg
{
    CliLspReader *reader;
    char *body_out;
    unsigned long long capacity;
    unsigned long long *size;
    VerbaLinea *err_msg;
};

struct CliLspCapacityCfg
{
    unsigned long long capacity;
    const char *text;
    unsigned long long length;
    char *out_capacity;
};

struct CliLspLengthCfg
{
    unsigned long long length;
    const char *uri;
    char *key;
};

// A read of one message into a cell of its length: the reader, its length, the cell's owner, and where a refusal's
// reason goes. A NULL with no reason is the source's end
struct CliLspReaderSizeCfg
{
    CliLspReader *reader;
    unsigned long long *size;
    const CellOwner *owner;
    VerbaLinea *err_msg;
};

struct CliLspContextCfg
{
    void *context;
    CliLsp *lsp;
    void (*each)(const CliEachPathTextLengthCfg *args);
};

struct CliLspSizeCfg
{
    unsigned long long *size;
    const CellOwner *owner;
    CliLsp *lsp;
};

struct CliLspLengthUriCfg
{
    unsigned long long length;
    const char *uri;
    char *path_out;
};

struct CliLspPathOutCfg
{
    const char *path;
    CliLsp *lsp;
    VerbaLinea *out;
};

struct CliLspSizePathCfg
{
    unsigned long long *size;
    const char *path;
    CliLsp *lsp;
};

struct CliLspCapacityPathCfg
{
    unsigned long long capacity;
    const char *path;
    char *uri_out;
};

struct CliLspCfg
{
    unsigned long long capacity;
    char *id;
};

struct CliLspSizeTypeCfg
{
    unsigned long long *size;
    const CliLsp *lsp_read;
    char *out;
    unsigned long long capacity;
};

typedef struct
{
    int (*send)(const CliLspWriterCfg *args);
} CliLspWriterNs;
EMBED_TABLE_LAYOUT(CliLspWriterNs, send);
EMBED_TABLE_STORAGE CliLspWriterNs cli_lsp_writer EMBED_UNUSED = {
    .send = cli_lsp_send,
};

typedef struct
{
    int (*send_parts)(const CliLspWriterLockCfg *args);
} CliLspWriterLockNs;
EMBED_TABLE_LAYOUT(CliLspWriterLockNs, send_parts);
EMBED_TABLE_STORAGE CliLspWriterLockNs cli_lsp_writer_lock EMBED_UNUSED = {
    .send_parts = cli_lsp_send_parts,
};

typedef struct
{
    int (*read_message)(const CliLspReaderCfg *args);
} CliLspReaderNs;
EMBED_TABLE_LAYOUT(CliLspReaderNs, read_message);
EMBED_TABLE_STORAGE CliLspReaderNs cli_lsp_reader EMBED_UNUSED = {
    .read_message = cli_lsp_read_message,
};

typedef struct
{
    char *(*message_alloc)(const CliLspReaderSizeCfg *args);
} CliLspReaderSizeNs;
EMBED_TABLE_LAYOUT(CliLspReaderSizeNs, message_alloc);
EMBED_TABLE_STORAGE CliLspReaderSizeNs cli_lsp_reader_size EMBED_UNUSED = {
    .message_alloc = cli_lsp_message_alloc,
};

typedef struct
{
    int (*member)(const CliLspBodyCfg *args);
} CliLspBodyNs;
EMBED_TABLE_LAYOUT(CliLspBodyNs, member);
EMBED_TABLE_STORAGE CliLspBodyNs cli_lsp_body EMBED_UNUSED = {
    .member = cli_lsp_member,
};

typedef struct
{
    int (*string)(const CliLspCapacityCfg *args);
} CliLspCapacityNs;
EMBED_TABLE_LAYOUT(CliLspCapacityNs, string);
EMBED_TABLE_STORAGE CliLspCapacityNs cli_lsp_capacity EMBED_UNUSED = {
    .string = cli_lsp_string,
};

typedef struct
{
    void (*uri_get)(const CliLspCapacityPathCfg *args);
} CliLspCapacityPathNs;
EMBED_TABLE_LAYOUT(CliLspCapacityPathNs, uri_get);
EMBED_TABLE_STORAGE CliLspCapacityPathNs cli_lsp_capacity_path EMBED_UNUSED = {
    .uri_get = cli_lsp_uri_get,
};

typedef struct
{
    int (*path_get)(const CliLspLengthUriCfg *args);
} CliLspLengthUriNs;
EMBED_TABLE_LAYOUT(CliLspLengthUriNs, path_get);
EMBED_TABLE_STORAGE CliLspLengthUriNs cli_lsp_length_uri EMBED_UNUSED = {
    .path_get = cli_lsp_path_get,
};

typedef struct
{
    void (*key_get)(const CliLspLengthCfg *args);
} CliLspLengthNs;
EMBED_TABLE_LAYOUT(CliLspLengthNs, key_get);
EMBED_TABLE_STORAGE CliLspLengthNs cli_lsp_length EMBED_UNUSED = {
    .key_get = cli_lsp_key_get,
};

typedef struct
{
    CliLsp *(*start)(const CliLspErrMsgCfg *args);
} CliLspErrMsgNs;
EMBED_TABLE_LAYOUT(CliLspErrMsgNs, start);
EMBED_TABLE_STORAGE CliLspErrMsgNs cli_lsp_err_msg EMBED_UNUSED = {
    .start = cli_lsp_start,
};

typedef struct
{
    void (*ref)(const CliLspContextCfg *args);
    void (*unref)(const CliLspContextCfg *args);
    int (*alive)(const CliLspContextCfg *args);
    void (*stop)(const CliLspContextCfg *args);
    void (*kill)(const CliLspContextCfg *args);
    void (*open_each)(const CliLspContextCfg *args);
} CliLspContextNs;
EMBED_TABLE_LAYOUT(CliLspContextNs, ref, unref, alive, stop, kill, open_each);
EMBED_TABLE_STORAGE CliLspContextNs cli_lsp_context EMBED_UNUSED = {
    .ref = cli_lsp_ref,
    .unref = cli_lsp_unref,
    .alive = cli_lsp_alive,
    .stop = cli_lsp_stop,
    .kill = cli_lsp_kill,
    .open_each = cli_lsp_open_each,
};

typedef struct
{
    const char *(*capabilities)(const CliLspSizeTypeCfg *args);
    unsigned long long (*pid)(const CliLspSizeTypeCfg *args);
} CliLspSizeTypeNs;
EMBED_TABLE_LAYOUT(CliLspSizeTypeNs, capabilities, pid);
EMBED_TABLE_STORAGE CliLspSizeTypeNs cli_lsp_size_type EMBED_UNUSED = {
    .capabilities = cli_lsp_capabilities,
    .pid = cli_lsp_pid,
};

typedef struct
{
    void (*complaint)(const CliLspPathOutCfg *args);
    unsigned long long (*version)(const CliLspPathOutCfg *args);
    int (*has)(const CliLspPathOutCfg *args);
    int (*text)(const CliLspPathOutCfg *args);
} CliLspPathOutNs;
EMBED_TABLE_LAYOUT(CliLspPathOutNs, complaint, version, has, text);
EMBED_TABLE_STORAGE CliLspPathOutNs cli_lsp_path_out EMBED_UNUSED = {
    .complaint = cli_lsp_complaint,
    .version = cli_lsp_version,
    .has = cli_lsp_has,
    .text = cli_lsp_text,
};

typedef struct
{
    int (*request)(const CliLspErrMsgLengthCfg *args);
    int (*notify)(const CliLspErrMsgLengthCfg *args);
} CliLspErrMsgLengthNs;
EMBED_TABLE_LAYOUT(CliLspErrMsgLengthNs, request, notify);
EMBED_TABLE_STORAGE CliLspErrMsgLengthNs cli_lsp_err_msg_length EMBED_UNUSED = {
    .request = cli_lsp_request,
    .notify = cli_lsp_notify,
};

typedef struct
{
    int (*answer_later)(const CliLspCfg *args);
} CliLspNs;
EMBED_TABLE_LAYOUT(CliLspNs, answer_later);
EMBED_TABLE_STORAGE CliLspNs cli_lsp EMBED_UNUSED = {
    .answer_later = cli_lsp_answer_later,
};

typedef struct
{
    int (*answered)(const CliLspAnsweredCfg *args);
} CliLspAnsweredNs;
EMBED_TABLE_LAYOUT(CliLspAnsweredNs, answered);
EMBED_TABLE_STORAGE CliLspAnsweredNs cli_lsp_answered_table EMBED_UNUSED = {
    .answered = cli_lsp_answered,
};

typedef struct
{
    void (*at)(const CliLspPathCfg *args);
} CliLspPathNs;
EMBED_TABLE_LAYOUT(CliLspPathNs, at);
EMBED_TABLE_STORAGE CliLspPathNs cli_lsp_path EMBED_UNUSED = {
    .at = cli_lsp_at,
};

typedef struct
{
    int (*open)(const CliLspErrMsgTextCfg *args);
    int (*change)(const CliLspErrMsgTextCfg *args);
    int (*read_again)(const CliLspErrMsgTextCfg *args);
    int (*close)(const CliLspErrMsgTextCfg *args);
} CliLspErrMsgTextNs;
EMBED_TABLE_LAYOUT(CliLspErrMsgTextNs, open, change, read_again, close);
EMBED_TABLE_STORAGE CliLspErrMsgTextNs cli_lsp_err_msg_text EMBED_UNUSED = {
    .open = cli_lsp_open,
    .change = cli_lsp_change,
    .read_again = cli_lsp_read_again,
    .close = cli_lsp_close,
};

typedef struct
{
    int (*text_size)(const CliLspSizePathCfg *args);
} CliLspSizePathNs;
EMBED_TABLE_LAYOUT(CliLspSizePathNs, text_size);
EMBED_TABLE_STORAGE CliLspSizePathNs cli_lsp_size_path EMBED_UNUSED = {
    .text_size = cli_lsp_text_size,
};

typedef struct
{
    char *(*open_uris_alloc)(const CliLspSizeCfg *args);
} CliLspSizeNs;
EMBED_TABLE_LAYOUT(CliLspSizeNs, open_uris_alloc);
EMBED_TABLE_STORAGE CliLspSizeNs cli_lsp_size EMBED_UNUSED = {
    .open_uris_alloc = cli_lsp_open_uris_alloc,
};

#endif
