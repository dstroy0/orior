// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests.h: Requests, a file of HTTP requests, `.http` or `.rest`, as JetBrains' HTTP Client writes them. The code
// sends each from this process and stores its answers.
//
// A file holds requests one after another. Each starts at a line of `###`, whose rest names it, or at the top of the
// file. A request is its request line, the method and the address, GET where it names no method. The address can run on
// in indented lines. The lines of its headers come under it. After a blank line comes its body, or `< path` for a body
// that the code reads from a file beside it.
//
// A line of `#` or `//` before the body is a comment. The line `# @name x` names the request, and `# @no-redirect`
// stops its redirects. A line `@name = value` outside a request's body sets a variable of the file. The code passes
// over a line of `> ` after a body, a handler of JetBrains' that runs a script: a request here runs nothing.
//
// The text `{{name}}` stands for the value of a variable: of the file, or of the environment chosen. The code reads the
// environment from http-client.env.json and the reader's own http-client.private.env.json. Each is the nearest beside
// the file, or in a folder above it in the tree. The private values go over the shared ones, and `$shared` gives values
// to every environment. Else the text is one of `{{$uuid}}`, `{{$timestamp}}`, `{{$isoTimestamp}}` and
// `{{$randomInt}}`. The private file is the reader's alone: impero adds its name to the tree's .gitignore when it makes
// it.
//
// A request goes out over HTTP/1.1 from this process, through the system's TLS for https (tls.h). The code reads its
// answer whole: it undoes chunked, gzip and deflate, and follows a redirect up to ten times. It stores each request's
// last answers in orior's own folder, the last first, each with what the code sent, for the reader to compare. A curl
// line becomes a request, and a request a curl line. The code writes what a call gives as JSON, as the window reads it.
// The sources are these (requests_parse.c, requests_white.c, requests_written.c, requests_values.c, requests_fill.c,
// requests_ready.c, requests_url.c, requests_head.c, requests_http.c, requests_send.c, requests_answer.c,
// requests_history.c, requests_words.c, requests_curl.c, requests_curl_line.c, requests_pane.c)
#ifndef REQUESTS_H
#define REQUESTS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliRequestsTextCfg CliRequestsTextCfg;
typedef struct CliRequestsAddressCfg CliRequestsAddressCfg;
typedef struct CliRequestsCfg CliRequestsCfg;
typedef struct CliRequestsSendCfg CliRequestsSendCfg;

// the environment files a tree names
#define CLI_REQUESTS_PUBLIC "http-client.env.json"
#define CLI_REQUESTS_PRIVATE "http-client.private.env.json"

// the requests of `size` bytes of `text`, a file of requests, and the variables that it sets, written into `out`. 1, or
// 0 with why given (requests_written.c)
int cli_requests_on_parse(const CliRequestsTextCfg *args);
// the key that the answers of a request go under, into `out`. That is the request whose part holds line `line`, or the
// last before it. The key is its name, else its method and address as the file has them. 1, or 0 with why given
// (requests_written.c)
int cli_requests_key_at(const CliRequestsTextCfg *args);

// the environment files of the file at `path`, written into `out`. That is the names of their environments, and the
// tree's paths of the shared file and the private one. 1, or 0 with why given (requests_values.c)
int cli_requests_environments(const CliRequestsTextCfg *args);
// the reader's private environment file, made beside the file at `path` where none is there, with its name added to the
// tree's .gitignore. Its path in the tree goes into `out` as a JSON string. 1, or 0 with why given (requests_values.c)
int cli_requests_private_init(const CliRequestsTextCfg *args);

// the answer that the request at line `line` of the file at `path` gets in environment `env`, none where it is
// EMBED_NULL. The text of the file is `size` bytes of `text`. The answer goes first among the request's last answers,
// and into `out`. 1, or 0 with why given (requests_send.c)
int cli_requests_sent_at(const CliRequestsTextCfg *args);
// the answers stored for the request named `key` of the file at `path`, the last first, written into `out` with the key
// (requests_history.c)
int cli_requests_answers(const CliRequestsTextCfg *args);

// the request of `method` to `url` sent, with its `headers` and the `body_size` bytes of `body`. It follows redirects,
// and the system checks the peer's certificate. Its answer goes into `out` as the window reads one. 1, or 0 with why
// given where nothing answered or the request is larger than impero supports (requests_send.c)
int cli_requests_sent(const CliRequestsSendCfg *args);

// the curl line that sends the request at line `line`, for bash and the shells that read quotes as it does. It goes
// into `out` as a JSON string. 1, or 0 with why given (requests_curl_line.c)
int cli_requests_curl(const CliRequestsTextCfg *args);
// the request that a curl line sends, written as a request of a file. It goes into `out` as a JSON string. 1, or 0 with
// why given (requests_curl.c)
int cli_requests_from_curl(const CliRequestsCfg *args);

struct CliRequestsTextCfg
{
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    unsigned long long line;
    const char *root;
    const char *path;
    const char *env;
};

struct CliRequestsAddressCfg
{
    VerbaLinea *err_msg;
    const char *address;
    unsigned int *status;
    VerbaLinea *reason;
    int *cut;
    VerbaLinea *body;
};

struct CliRequestsCfg
{
    unsigned long long size;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *line_text;
};

struct CliRequestsSendCfg
{
    const char *method;
    const char *url;
    const char *const *header_name;
    const char *const *header_value;
    unsigned int headers;
    const char *body;
    unsigned long long body_size;
    VerbaLinea *out;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*parse)(const CliRequestsTextCfg *args);
    int (*key_at)(const CliRequestsTextCfg *args);
    int (*environments)(const CliRequestsTextCfg *args);
    int (*private_init)(const CliRequestsTextCfg *args);
    int (*sent_at)(const CliRequestsTextCfg *args);
    int (*answers)(const CliRequestsTextCfg *args);
    int (*curl)(const CliRequestsTextCfg *args);
} CliRequestsTextNs;
EMBED_TABLE_LAYOUT(CliRequestsTextNs, parse, key_at, environments, private_init, sent_at, answers, curl);
EMBED_TABLE_STORAGE CliRequestsTextNs cli_requests_text_table EMBED_UNUSED = {
    .parse = cli_requests_on_parse,
    .key_at = cli_requests_key_at,
    .environments = cli_requests_environments,
    .private_init = cli_requests_private_init,
    .sent_at = cli_requests_sent_at,
    .answers = cli_requests_answers,
    .curl = cli_requests_curl,
};

typedef struct
{
    int (*sent)(const CliRequestsSendCfg *args);
} CliRequestsSendNs;
EMBED_TABLE_LAYOUT(CliRequestsSendNs, sent);
EMBED_TABLE_STORAGE CliRequestsSendNs cli_requests_send_table EMBED_UNUSED = {
    .sent = cli_requests_sent,
};

// The Requests view of the Comms pane as the window reads it (requests_pane.c). For the file of requests displayed, it
// holds the answers stored for the request that its cursor is in. The code reads them again where the cursor moves into
// another request. Over the rows are the head's choices: Send, which reads `Sending` and does nothing while a send
// runs, and Copy as curl. Then come No environment and each environment of the file, with the chosen one lit. The rows
// are these:
//
// - where the code refused the last send, its refusal
// - the displayed answer's status, colored good, moved or failed by its class, with its total time, its size and its
//   redirects, or why it failed
// - its times
// - a group row Headers, which opens to a row for each header
// - a group row Sent, which opens to what the code sent
// - its body, a row for each line, laid out where it is JSON. A row says so where the code cut the body or it is not
//   text
// - with two answers or more, a group row Last answers, with a row for each answer. Each answer's box is lit where the
//   reader checked it, and the displayed one has a mark. A Compare row does nothing unless the reader checked two.
//   After it come the two compared, a row for each line with a sign. The sign is a space for a line that both have. It
//   is a minus for one that only the older has, and a plus for one that only the newer has
//
// With no answer, one row says so. The code copies every text into the row's own bytes with its length, cut to
// CLI_REQUESTS_ROW_TEXT
#define CLI_REQUESTS_ROW_REFUSAL 0u
#define CLI_REQUESTS_ROW_STATUS 1u
#define CLI_REQUESTS_ROW_TIMES 2u
#define CLI_REQUESTS_ROW_GROUP 3u
#define CLI_REQUESTS_ROW_HEADER 4u
#define CLI_REQUESTS_ROW_SENT 5u
#define CLI_REQUESTS_ROW_BODY 6u
#define CLI_REQUESTS_ROW_NOTE 7u
#define CLI_REQUESTS_ROW_ANSWER 8u
#define CLI_REQUESTS_ROW_COMPARE 9u
#define CLI_REQUESTS_ROW_SIGN 10u
// a group row's group: the headers, what the code sent, and the last answers
#define CLI_REQUESTS_GROUP_HEADERS 0u
#define CLI_REQUESTS_GROUP_SENT 1u
#define CLI_REQUESTS_GROUP_ANSWERS 2u
#define CLI_REQUESTS_GROUPS 3u
// a row's tone: the text's own, an answer of 2xx, of 3xx, one failed or of 4xx and above, and quieter
#define CLI_REQUESTS_TONE_PLAIN 0u
#define CLI_REQUESTS_TONE_GOOD 1u
#define CLI_REQUESTS_TONE_MOVED 2u
#define CLI_REQUESTS_TONE_FAILED 3u
#define CLI_REQUESTS_TONE_QUIET 4u
// the head's choices: Send, Copy as curl, then the environments, No environment first
#define CLI_REQUESTS_CHOICE_SEND 0u
#define CLI_REQUESTS_CHOICE_CURL 1u
#define CLI_REQUESTS_CHOICE_ENV 2u
// the max answers the view lists and checks, a bit of a word each; and the max bytes of a row's text with its end
#define CLI_REQUESTS_ANSWERS_MAX 32u
#define CLI_REQUESTS_ROW_TEXT 2048u
typedef struct
{
    unsigned int type;
    unsigned int tone;
    unsigned int group;
    unsigned int answer;
    const char *text;
    unsigned long long text_length;
    char sign;
    int open;
    int checked;
    int inert;
    int displayed;
    char text_copied[CLI_REQUESTS_ROW_TEXT];
} CliRequestsRow;

typedef struct CliRequestsPaneCfg CliRequestsPaneCfg;
// the pane begun, with `woken` to wake the view's thread when an answer comes in (requests_pane.c)
void cli_requests_pane_begin(const CliRequestsPaneCfg *args);
// the request that the cursor of the view `key` at `path` is in at `line`, sent on a worker of its own. Where `key` is
// EMBED_NULL, that is the displayed view's request. The tree is at `root`, the command line's where `root` is
// EMBED_NULL. The worker reads the stored answers again. Returns 1 where the send started, or 0 where a send runs or
// nothing is to send (requests_pane.c)
int cli_requests_pane_send(const CliRequestsPaneCfg *args);
// whether a send runs, and the wait until a send that runs ends its job (requests_pane.c)
int cli_requests_pane_sending(const CliRequestsPaneCfg *args);
void cli_requests_pane_waited(const CliRequestsPaneCfg *args);
// the answer of a send, taken in where one came in. While `displayed`, the answers follow the request that the
// displayed view's cursor is in. Returns 1 where the rows changed (requests_pane.c)
int cli_requests_pane_step(const CliRequestsPaneCfg *args);
// the answers stored for the request that the line `line` of the view `key` at `path` is in, with the file's
// environments. The code reads them where that request is another than the one displayed, or where `force`. Returns 1
// where the rows changed (requests_pane.c)
int cli_requests_pane_follow(const CliRequestsPaneCfg *args);
// the environment chosen, `at` among the head's choices (requests_pane.c)
void cli_requests_pane_env(const CliRequestsPaneCfg *args);
// how many rows there are (requests_pane.c)
unsigned int cli_requests_pane_rows(const CliRequestsPaneCfg *args);
// the row `at` into `row`: 1, or 0 past the last (requests_pane.c)
int cli_requests_pane_row(const CliRequestsPaneCfg *args);
// the group of the row `at`, opened or closed (requests_pane.c)
void cli_requests_pane_toggle(const CliRequestsPaneCfg *args);
// the answer of the row `at`, displayed (requests_pane.c)
void cli_requests_pane_show(const CliRequestsPaneCfg *args);
// the box of the row `at`, checked, or cleared where the reader checked it (requests_pane.c)
void cli_requests_pane_check(const CliRequestsPaneCfg *args);
// the two checked answers compared: 1 where the code compared them (requests_pane.c)
int cli_requests_pane_compare(const CliRequestsPaneCfg *args);
// the curl line of the request at `line` of the view `key` at `path`, in the environment chosen, written into `out`.
// Where `key` is EMBED_NULL, that is the displayed view's request, as for a send. 1, or 0 with why written
// (requests_pane.c)
int cli_requests_pane_curl(const CliRequestsPaneCfg *args);
// the same curl line put on the system's clipboard: 1 where it went (requests_pane.c)
int cli_requests_pane_copy(const CliRequestsPaneCfg *args);
// how many choices the head has (requests_pane.c)
unsigned int cli_requests_pane_choices(const CliRequestsPaneCfg *args);
// the choice `at` into `row`, with its text. It is lit where it is the environment chosen, and inert where it can do
// nothing. Returns 1, or 0 past the last (requests_pane.c)
int cli_requests_pane_choice(const CliRequestsPaneCfg *args);
struct CliRequestsPaneCfg
{
    void (*woken)(void);
    const char *root;
    const char *path;
    const char *key;
    unsigned long long line;
    unsigned int at;
    CliRequestsRow *row;
    int displayed;
    int force;
    unsigned long long now_ms;
    VerbaLinea *out;
};

typedef struct
{
    void (*begin)(const CliRequestsPaneCfg *args);
    int (*send)(const CliRequestsPaneCfg *args);
    int (*sending)(const CliRequestsPaneCfg *args);
    void (*waited)(const CliRequestsPaneCfg *args);
    int (*step)(const CliRequestsPaneCfg *args);
    int (*follow)(const CliRequestsPaneCfg *args);
    void (*env)(const CliRequestsPaneCfg *args);
    unsigned int (*rows)(const CliRequestsPaneCfg *args);
    int (*row)(const CliRequestsPaneCfg *args);
    void (*toggle)(const CliRequestsPaneCfg *args);
    void (*show)(const CliRequestsPaneCfg *args);
    void (*check)(const CliRequestsPaneCfg *args);
    int (*compare)(const CliRequestsPaneCfg *args);
    int (*curl)(const CliRequestsPaneCfg *args);
    int (*copy)(const CliRequestsPaneCfg *args);
    unsigned int (*choices)(const CliRequestsPaneCfg *args);
    int (*choice)(const CliRequestsPaneCfg *args);
} CliRequestsPaneNs;
EMBED_TABLE_LAYOUT(CliRequestsPaneNs, begin, send, sending, waited, step, follow, env, rows, row, toggle, show, check,
                   compare, curl, copy, choices, choice);
EMBED_TABLE_STORAGE CliRequestsPaneNs cli_requests_pane EMBED_UNUSED = {
    .begin = cli_requests_pane_begin,
    .send = cli_requests_pane_send,
    .sending = cli_requests_pane_sending,
    .waited = cli_requests_pane_waited,
    .step = cli_requests_pane_step,
    .follow = cli_requests_pane_follow,
    .env = cli_requests_pane_env,
    .rows = cli_requests_pane_rows,
    .row = cli_requests_pane_row,
    .toggle = cli_requests_pane_toggle,
    .show = cli_requests_pane_show,
    .check = cli_requests_pane_check,
    .compare = cli_requests_pane_compare,
    .curl = cli_requests_pane_curl,
    .copy = cli_requests_pane_copy,
    .choices = cli_requests_pane_choices,
    .choice = cli_requests_pane_choice,
};

typedef struct
{
    int (*from_curl)(const CliRequestsCfg *args);
} CliRequestsNs;
EMBED_TABLE_LAYOUT(CliRequestsNs, from_curl);
EMBED_TABLE_STORAGE CliRequestsNs cli_requests_table EMBED_UNUSED = {
    .from_curl = cli_requests_from_curl,
};

#endif
