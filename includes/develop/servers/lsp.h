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
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/job_ring/job_ring.h"
#include "../../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct LspErrMsgCfg LspErrMsgCfg;
typedef struct LspErrMsgLengthCfg LspErrMsgLengthCfg;
typedef struct LspErrMsgTextCfg LspErrMsgTextCfg;
typedef struct LspSizeErrMsgCfg LspSizeErrMsgCfg;
typedef struct LspPathCfg LspPathCfg;
typedef struct LspBodyCfg LspBodyCfg;
typedef struct LspWriterCfg LspWriterCfg;
typedef struct LspWriterLockCfg LspWriterLockCfg;
typedef struct LspReaderCfg LspReaderCfg;
typedef struct LspCapacityCfg LspCapacityCfg;
typedef struct LspLengthCfg LspLengthCfg;
typedef struct LspReaderSizeCfg LspReaderSizeCfg;
typedef struct LspContextCfg LspContextCfg;
typedef struct LspSizeCfg LspSizeCfg;
typedef struct LspLengthUriCfg LspLengthUriCfg;
typedef struct LspPathOutCfg LspPathOutCfg;
typedef struct LspSizePathCfg LspSizePathCfg;
typedef struct LspCapacityPathCfg LspCapacityPathCfg;
typedef struct LspCfg LspCfg;
typedef struct LspSizeTypeCfg LspSizeTypeCfg;

// the max requests that wait on answers at once, and the max bytes of what the server writes to its errors that orior
// keeps
#define LSP_WAITERS 64u
#define LSP_COMPLAINT 4096u

// the max bytes of orior's answer to a request of the server's
#define LSP_ANSWERED (1ULL << 20u)

// The max methods that orior takes from one server. Then the max bytes of one method's name with its terminator. The
// reader drops and logs a message of the server's with a method outside its table. A request for that method gets the
// error Method not found
#define LSP_METHODS 64u
#define LSP_METHOD_LEN 128u

// A running language server
typedef struct Lsp Lsp;

// A request's answer: the message it came in, in a cell of the message's length. The request gives the cell back to the
// owner it counts against. Also the part of it that answers, with a 0 at its end, and that part's size. `timed_out` is
// 1 where the server did not answer in the wait, and 0 otherwise
typedef struct
{
    char *message;
    const char *text;
    unsigned long long size;
    int timed_out;
} LspAnswer;

// what the server sends unprompted: the method, and `size` bytes of its params as JSON. The answer to a request goes
// into `answer` as JSON, `null` where the call writes nothing. Nothing goes back for a notification
typedef void (*LspRecvFn)(const LspRecvCfg *args);

// Where a framed message comes from: a function that reads a piece of at max `capacity` bytes, 0 at the end, and its
// source. Also what the call read and did not take yet
typedef struct
{
    unsigned long long (*read)(const SourcePieceCapacityCfg *args);
    void *source;
    char buf[65536];
    unsigned long long start;
    unsigned long long end;
} LspReader;

// Where a framed message goes: a function that writes `size` bytes whole, 1, or 0 where it could not, and its sink.
// Then the ring that each message goes out whole on, one at a time, which the writer's owner keeps
typedef struct
{
    int (*write)(const SinkBytesSizeCfg *args);
    void *sink;
    JobRing *writes;
} LspWriter;

// A piece of a message's body: its bytes, written as they are, or as a JSON string's characters where `quoted`. The
// bytes are at `bytes`, or in the movable cell `cell` from `offset` where the caller gives that
typedef struct
{
    const char *bytes;
    unsigned long long size;
    int quoted;
    const CarcerMovableEntry *cell;
    unsigned long long offset;
} LspPart;

// a piece of a message written as the literal `text_` is, its size counted from the literal
#define LSP_RAW(text_) {(text_), EMBED_SIZEOF(text_) - 1ULL, 0, EMBED_NULL, 0ULL}

// `size` bytes of a JSON body, framed and written whole by `writer`, as one job of its ring. 1, or 0 with why
// (lsp_wire.c)
int lsp_send(const LspWriterCfg *args);
// the same for a body made of `count` pieces, each text written as a JSON string's characters as it goes. Thus the call
// never copies a file's whole text. It answers as lsp_send does
int lsp_send_parts(const LspWriterLockCfg *args);
// one message read from `reader` into `body`, sized for `capacity`, with its size into `size`. The call reads and lets
// go a body larger than the capacity, and reads the next one. 1, or 0 where the reader's source ended, the message gave
// no length, or the body is no JSON
int lsp_read_message(const LspReaderCfg *args);
// one message read into a cell of its length with a 0 after it, counted to `owner`, with its size into `size`. The call
// reads and lets go a body that the cells cannot meet or that is no JSON, and reads the next one. The cell, which the
// caller gives back, or EMBED_NULL where the source ended
char *lsp_message_alloc(const LspReaderSizeCfg *args);
// the member `name` of a message's top object, as its start and length in the body. 1, or 0 where it has none
int lsp_member(const LspBodyCfg *args);
// a JSON string of `length` bytes read as its characters into `out`, sized for `capacity`: 1, or 0 where it is no
// string or does not fit (lsp_wire.c)
int lsp_string(const LspCapacityCfg *args);

// a path, as the protocol names a file, into `uri`, sized for `capacity`: file:///D:/a/b%20c on Windows, file:///a/b
// elsewhere
void lsp_uri_get(const LspCapacityPathCfg *args);
// the path that a file: URI of `length` bytes names, into `path`, sized for PATH_MAX_LEN. 1, or 0 where it names
// none
int lsp_path_get(const LspLengthUriCfg *args);
// the one name that a file goes by, however a server writes its URI, into `key`, sized for PATH_MAX_LEN. It is its
// path with forward slashes, in lower case on Windows, whose paths do not tell files apart by case
void lsp_key_get(const LspLengthCfg *args);

// the server `program` started with `args`, `count` of them, at `root`. It reads the tree there with its own `options`,
// `length` bytes of JSON, with the settings `settings`, `setting_count` of them. `recv` takes what it sends unprompted.
// The server, referenced once for its starter, or EMBED_NULL with why (lsp_start.c).
//
// Where `overseen` names it, the server reports to the overseer under that name. It reports its start, its readiness,
// its stop, and an end it did not ask for. `overseen_role` is its `role` there. `methods`, `method_count` of them, are
// the methods that `recv` takes. The call refuses a table past LSP_METHODS, or a name past LSP_METHOD_LEN,
// before the server starts.
//
// The server starts confined in its box (box_made), and each child of it runs in the same box (platform.h). The box
// also holds the folders of `more`, or none where it is EMBED_NULL
Lsp *lsp_start(const LspErrMsgCfg *args);
// the server referenced once more
void lsp_ref(const LspContextCfg *args);
// whether a caller has the server beside the place that it runs in: 1 where its references are more than one
int lsp_shared(const LspContextCfg *args);
// a reference given back. The last one ends the server
void lsp_unref(const LspContextCfg *args);

// what the server reported that it can do, as JSON, as it answered `initialize`. Its size goes into `size`, and its
// text into `out` of `capacity` bytes with its end, "" with no `out` (lsp.c)
const char *lsp_capabilities(const LspSizeTypeCfg *args);
// the process that the server runs as
unsigned long long lsp_pid(const LspSizeTypeCfg *args);
// whether the server still runs, with no stop and no end of its output
int lsp_alive(const LspContextCfg *args);
// the last line that the server wrote to its errors, or nothing, into `out`
void lsp_complaint(const LspPathOutCfg *args);
// a request to the server to end. The call ends it where it does not
void lsp_stop(const LspContextCfg *args);
// the server's process ended at once, with no request to end; its readers then end as for an end it did not ask for
// (lsp.c)
void lsp_kill(const LspContextCfg *args);

// a request of `method` with `length` bytes of JSON params. The call waits up to `wait` milliseconds for its answer,
// and passes it over in `answer`. The caller gives its message back to g_servers_owner, EMBED_NULL where the request
// failed. 1, or 0 with why (lsp.c)
int lsp_request(const LspErrMsgLengthCfg *args);
// a notification sent. It answers as lsp_request does
int lsp_notify(const LspErrMsgLengthCfg *args);
// the request that the server sent, and that its receiver handles now, left for a later answer. Its id's JSON goes into
// `id`, sized for `capacity`. 1, or 0 where the received message is no request, or its id does not fit
int lsp_answer_later(const LspCfg *args);
typedef struct
{
    Lsp *lsp;
    const char *id;
    const char *result;
    unsigned long long size;
    VerbaLinea *err_msg;
} LspAnsweredCfg;
// the request of the id `id` of the server `lsp`, answered with `size` bytes of JSON `result`. 1, or 0 with why (lsp.c)
int lsp_answered(const LspAnsweredCfg *args);
// the params of a request about the place `line`, `col` of `path`, written with `added` members of JSON after the
// place, where the caller gives them (lsp_wire.c)
void lsp_at(const LspPathCfg *args);

// the file at `path` opened in the server as `language_id`, with `length` bytes of `text`. 1, or 0 with why
// (lsp_files.c)
int lsp_open(const LspErrMsgTextCfg *args);
// the file given its new whole text. It answers as lsp_open does
int lsp_change(const LspErrMsgTextCfg *args);
// the file given the text it last got again, as a new version. The server then reads again what the file includes or
// imports. It answers as lsp_open does
int lsp_read_again(const LspErrMsgTextCfg *args);
// the file closed. It answers as lsp_open does
int lsp_close(const LspErrMsgTextCfg *args);
// the version of `path` that the server last got, 0 where it has none open
unsigned long long lsp_version(const LspPathOutCfg *args);
// whether the server has `path` open
int lsp_has(const LspPathOutCfg *args);
// the size of the text that the server last got of a file it has open, into `size`. 1, or 0 where it has none
int lsp_text_size(const LspSizePathCfg *args);
// that text into `out`. It answers as lsp_text_size does
int lsp_text(const LspPathOutCfg *args);
// the URIs of the files that the server has open, each with a 0 at its end, in a cell of their size counted to `owner`.
// Their size goes into `size`. EMBED_NULL where it has none
char *lsp_open_uris_alloc(const LspSizeCfg *args);
// each file that the server has open, with the text it last got, passed to `each`
void lsp_open_each(const LspContextCfg *args);

struct LspErrMsgCfg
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
    LspRecvFn recv;
    void *context;
    const char *overseen;
    unsigned int overseen_role;
    const char *const *methods;
    unsigned int method_count;
    const PlatformBox *more;
};

struct LspErrMsgLengthCfg
{
    VerbaLinea *err_msg;
    unsigned long long length;
    Lsp *lsp;
    const char *method;
    const char *params;
    unsigned long long wait;
    LspAnswer *answer;
};

struct LspErrMsgTextCfg
{
    VerbaLinea *err_msg;
    const char *text;
    const CarcerMovableEntry *cell;
    unsigned long long at;
    unsigned long long length;
    const char *path;
    Lsp *lsp;
    const char *language_id;
};

struct LspSizeErrMsgCfg
{
    unsigned long long size_value;
    VerbaLinea *err_msg;
    Lsp *lsp;
    const char *id_read;
    const char *result;
};

struct LspPathCfg
{
    const char *path;
    unsigned int line;
    unsigned int col;
    const char *added;
    VerbaLinea *params_verba_linea_pointer;
};

struct LspBodyCfg
{
    const char *body;
    unsigned long long size_value;
    const char *name;
    unsigned long long *start;
    unsigned long long *length_pointer;
};

struct LspWriterCfg
{
    const LspWriter *writer;
    const char *body;
    unsigned long long size_value;
    VerbaLinea *err_msg;
};

struct LspWriterLockCfg
{
    const LspWriter *writer;
    VerbaLinea *err_msg;
    const LspPart *parts;
    unsigned int count;
};

// A read of one message: the reader, where its body goes and the bound on it, its length, and where a refusal's reason
// goes. The ask of a message past its bound, a head past its bound, or a body that is not JSON whole is a refusal
struct LspReaderCfg
{
    LspReader *reader;
    char *body_out;
    unsigned long long capacity;
    unsigned long long *size;
    VerbaLinea *err_msg;
};

struct LspCapacityCfg
{
    unsigned long long capacity;
    const char *text;
    unsigned long long length;
    char *out_capacity;
};

struct LspLengthCfg
{
    unsigned long long length;
    const char *uri;
    char *key;
};

// A read of one message into a cell of its length: the reader, its length, the cell's owner, and where a refusal's
// reason goes. An EMBED_NULL with no reason is the source's end
struct LspReaderSizeCfg
{
    LspReader *reader;
    unsigned long long *size;
    const CellOwner *owner;
    VerbaLinea *err_msg;
};

struct LspContextCfg
{
    void *context;
    Lsp *lsp;
    void (*each)(const EachPathTextLengthCfg *args);
};

struct LspSizeCfg
{
    unsigned long long *size;
    const CellOwner *owner;
    Lsp *lsp;
};

struct LspLengthUriCfg
{
    unsigned long long length;
    const char *uri;
    char *path_out;
};

struct LspPathOutCfg
{
    const char *path;
    Lsp *lsp;
    VerbaLinea *out;
};

struct LspSizePathCfg
{
    unsigned long long *size;
    const char *path;
    Lsp *lsp;
};

struct LspCapacityPathCfg
{
    unsigned long long capacity;
    const char *path;
    char *uri_out;
};

struct LspCfg
{
    unsigned long long capacity;
    char *id;
};

struct LspSizeTypeCfg
{
    unsigned long long *size;
    const Lsp *lsp_read;
    char *out;
    unsigned long long capacity;
};

typedef struct
{
    int (*send)(const LspWriterCfg *args);
} LspWriterNs;
EMBED_TABLE_LAYOUT(LspWriterNs, send);
EMBED_TABLE_STORAGE LspWriterNs lsp_writer EMBED_UNUSED = {
    .send = lsp_send,
};

typedef struct
{
    int (*send_parts)(const LspWriterLockCfg *args);
} LspWriterLockNs;
EMBED_TABLE_LAYOUT(LspWriterLockNs, send_parts);
EMBED_TABLE_STORAGE LspWriterLockNs lsp_writer_lock EMBED_UNUSED = {
    .send_parts = lsp_send_parts,
};

typedef struct
{
    int (*read_message)(const LspReaderCfg *args);
} LspReaderNs;
EMBED_TABLE_LAYOUT(LspReaderNs, read_message);
EMBED_TABLE_STORAGE LspReaderNs lsp_reader EMBED_UNUSED = {
    .read_message = lsp_read_message,
};

typedef struct
{
    char *(*message_alloc)(const LspReaderSizeCfg *args);
} LspReaderSizeNs;
EMBED_TABLE_LAYOUT(LspReaderSizeNs, message_alloc);
EMBED_TABLE_STORAGE LspReaderSizeNs lsp_reader_size EMBED_UNUSED = {
    .message_alloc = lsp_message_alloc,
};

typedef struct
{
    int (*member)(const LspBodyCfg *args);
} LspBodyNs;
EMBED_TABLE_LAYOUT(LspBodyNs, member);
EMBED_TABLE_STORAGE LspBodyNs lsp_body EMBED_UNUSED = {
    .member = lsp_member,
};

typedef struct
{
    int (*string)(const LspCapacityCfg *args);
} LspCapacityNs;
EMBED_TABLE_LAYOUT(LspCapacityNs, string);
EMBED_TABLE_STORAGE LspCapacityNs lsp_capacity EMBED_UNUSED = {
    .string = lsp_string,
};

typedef struct
{
    void (*uri_get)(const LspCapacityPathCfg *args);
} LspCapacityPathNs;
EMBED_TABLE_LAYOUT(LspCapacityPathNs, uri_get);
EMBED_TABLE_STORAGE LspCapacityPathNs lsp_capacity_path EMBED_UNUSED = {
    .uri_get = lsp_uri_get,
};

typedef struct
{
    int (*path_get)(const LspLengthUriCfg *args);
} LspLengthUriNs;
EMBED_TABLE_LAYOUT(LspLengthUriNs, path_get);
EMBED_TABLE_STORAGE LspLengthUriNs lsp_length_uri EMBED_UNUSED = {
    .path_get = lsp_path_get,
};

typedef struct
{
    void (*key_get)(const LspLengthCfg *args);
} LspLengthNs;
EMBED_TABLE_LAYOUT(LspLengthNs, key_get);
EMBED_TABLE_STORAGE LspLengthNs lsp_length EMBED_UNUSED = {
    .key_get = lsp_key_get,
};

typedef struct
{
    Lsp *(*start)(const LspErrMsgCfg *args);
} LspErrMsgNs;
EMBED_TABLE_LAYOUT(LspErrMsgNs, start);
EMBED_TABLE_STORAGE LspErrMsgNs lsp_err_msg EMBED_UNUSED = {
    .start = lsp_start,
};

typedef struct
{
    void (*ref)(const LspContextCfg *args);
    void (*unref)(const LspContextCfg *args);
    int (*alive)(const LspContextCfg *args);
    void (*stop)(const LspContextCfg *args);
    void (*kill)(const LspContextCfg *args);
    void (*open_each)(const LspContextCfg *args);
    int (*shared)(const LspContextCfg *args);
} LspContextNs;
EMBED_TABLE_LAYOUT(LspContextNs, ref, unref, alive, stop, kill, open_each, shared);
EMBED_TABLE_STORAGE LspContextNs lsp_context EMBED_UNUSED = {
    .ref = lsp_ref,
    .unref = lsp_unref,
    .alive = lsp_alive,
    .stop = lsp_stop,
    .kill = lsp_kill,
    .open_each = lsp_open_each,
    .shared = lsp_shared,
};

typedef struct
{
    const char *(*capabilities)(const LspSizeTypeCfg *args);
    unsigned long long (*pid)(const LspSizeTypeCfg *args);
} LspSizeTypeNs;
EMBED_TABLE_LAYOUT(LspSizeTypeNs, capabilities, pid);
EMBED_TABLE_STORAGE LspSizeTypeNs lsp_size_type EMBED_UNUSED = {
    .capabilities = lsp_capabilities,
    .pid = lsp_pid,
};

typedef struct
{
    void (*complaint)(const LspPathOutCfg *args);
    unsigned long long (*version)(const LspPathOutCfg *args);
    int (*has)(const LspPathOutCfg *args);
    int (*text)(const LspPathOutCfg *args);
} LspPathOutNs;
EMBED_TABLE_LAYOUT(LspPathOutNs, complaint, version, has, text);
EMBED_TABLE_STORAGE LspPathOutNs lsp_path_out EMBED_UNUSED = {
    .complaint = lsp_complaint,
    .version = lsp_version,
    .has = lsp_has,
    .text = lsp_text,
};

typedef struct
{
    int (*request)(const LspErrMsgLengthCfg *args);
    int (*notify)(const LspErrMsgLengthCfg *args);
} LspErrMsgLengthNs;
EMBED_TABLE_LAYOUT(LspErrMsgLengthNs, request, notify);
EMBED_TABLE_STORAGE LspErrMsgLengthNs lsp_err_msg_length EMBED_UNUSED = {
    .request = lsp_request,
    .notify = lsp_notify,
};

typedef struct
{
    int (*answer_later)(const LspCfg *args);
} LspNs;
EMBED_TABLE_LAYOUT(LspNs, answer_later);
EMBED_TABLE_STORAGE LspNs servers_lsp EMBED_UNUSED = {
    .answer_later = lsp_answer_later,
};

typedef struct
{
    int (*answered)(const LspAnsweredCfg *args);
} LspAnsweredNs;
EMBED_TABLE_LAYOUT(LspAnsweredNs, answered);
EMBED_TABLE_STORAGE LspAnsweredNs lsp_answered_table EMBED_UNUSED = {
    .answered = lsp_answered,
};

typedef struct
{
    void (*at)(const LspPathCfg *args);
} LspPathNs;
EMBED_TABLE_LAYOUT(LspPathNs, at);
EMBED_TABLE_STORAGE LspPathNs lsp_path EMBED_UNUSED = {
    .at = lsp_at,
};

typedef struct
{
    int (*open)(const LspErrMsgTextCfg *args);
    int (*change)(const LspErrMsgTextCfg *args);
    int (*read_again)(const LspErrMsgTextCfg *args);
    int (*close)(const LspErrMsgTextCfg *args);
} LspErrMsgTextNs;
EMBED_TABLE_LAYOUT(LspErrMsgTextNs, open, change, read_again, close);
EMBED_TABLE_STORAGE LspErrMsgTextNs lsp_err_msg_text EMBED_UNUSED = {
    .open = lsp_open,
    .change = lsp_change,
    .read_again = lsp_read_again,
    .close = lsp_close,
};

typedef struct
{
    int (*text_size)(const LspSizePathCfg *args);
} LspSizePathNs;
EMBED_TABLE_LAYOUT(LspSizePathNs, text_size);
EMBED_TABLE_STORAGE LspSizePathNs lsp_size_path EMBED_UNUSED = {
    .text_size = lsp_text_size,
};

typedef struct
{
    char *(*open_uris_alloc)(const LspSizeCfg *args);
} LspSizeNs;
EMBED_TABLE_LAYOUT(LspSizeNs, open_uris_alloc);
EMBED_TABLE_STORAGE LspSizeNs lsp_size EMBED_UNUSED = {
    .open_uris_alloc = lsp_open_uris_alloc,
};

#endif
