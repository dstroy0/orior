// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_pane.c: the Requests view of the Comms pane as the window reads it.
//
// The answers stored for the request that the displayed view's cursor is in are one tree, in a cell with their size.
// The call reads them again only where the cursor moves into another request. The file's environments are another tree.
// Two compared answers have their lines and their texts in one movable cell.
//
// The rows are in one movable cell, with every text they show. The call counts them with their texts in a line that
// only counts. Then it sets them out once into a cell of this call of that size, and writes them into the movable cell.
// Each text is an offset into the rows' text and a length, read by copy into a row's own bytes. Where the displayed
// answer's body is JSON, the call lays it out in a cell of the layout alone.
//
// The call sets out the rows again only as the answers, the open groups, the displayed answer, the checked boxes or the
// compare change. A send runs on a worker of its own. The worker passes the answers that it read to the view's thread
// through one word and a wake, and the step takes them in.
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_atomic.h"
#include "embed_types.h"
#include "requests_internal.h"

// the bytes that a counting line takes its texts in at once, and the bytes of a request's key. Also the max of a
// laid-out body, and the max bytes of the text that a compare of answers reads. Last, the ms of a day, for an answer's
// time
#define REQUESTS_COUNTING 64u
#define REQUESTS_KEY (CLI_REQUESTS_ADDRESS + CLI_REQUESTS_NAME)
#define REQUESTS_BODY_MAX (1ULL << 20u)
#define REQUESTS_DAY_SECONDS 86400ULL

// the bytes of a size with its unit, as 12.5 KB
#define REQUESTS_SIZE_TEXT 32u

// A row in the layout: its type, tone, group and answer, and its text as its offset into the rows' text, with its
// bytes. Also its sign, and whether it is open, checked, inert, and the displayed answer
typedef struct
{
    unsigned int type;
    unsigned int tone;
    unsigned int group;
    unsigned int answer;
    unsigned long long offset;
    unsigned long long length;
    char sign;
    int open;
    int checked;
    int inert;
    int displayed;
} RequestsLaid;

// the place of the row `at_`'s record in the rows cell
#define REQUESTS_POSITIONED_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(RequestsLaid))

// A line of a comparison: its sign, and its text as an offset into the comparison's texts and its bytes
typedef struct
{
    char sign;
    unsigned long long offset;
    unsigned long long length;
} RequestsCompared;

// The view: the followed file of requests with its path, the view's key and the followed line. Also the key of the
// displayed request with its bytes. Then the answers' tree and its array, and how many answers. Then the environments'
// tree and its names, how many, and the chosen one, 0 for none. Then the displayed answer, a bit for each checked
// answer, and a byte for each open group.
//
// Then the displayed body as the call laid it out, its bytes, and whether the call cut it. These hold while the rows
// are in the layout. Then the compare's movable cell with its bytes: its lines, then its texts from `compared_text_at`.
// With it go how many lines, and the two answers read into a cell of the layout while the layout goes on. Then the
// rows' movable cell, the rows then their text from `text_at`, and how many rows. Last, the last send's refusal with
// its bytes
typedef struct
{
    char path[PATH_MAX_LEN];
    char view_key[PATH_MAX_LEN];
    unsigned long long view_line;
    char request[REQUESTS_KEY];
    unsigned long long request_length;
    int followed;
    Json answers;
    unsigned int answers_node;
    unsigned int answer_count;
    Json envs;
    unsigned int names_node;
    unsigned int env_count;
    unsigned int env_chosen;
    unsigned int displayed;
    unsigned int checked;
    unsigned char open[CLI_REQUESTS_GROUPS];
    const char *body_text;
    unsigned long long body_length;
    int body_cut;
    const CarcerMovableEntry *compared_cell;
    unsigned long long compared_bytes;
    unsigned long long compared_text_at;
    unsigned int compared_count;
    const RequestsCompared *compared;
    const char *compared_text;
    const CarcerMovableEntry *rows_cell;
    unsigned long long text_at;
    unsigned int rows;
    char refusal[ERR_MSG_MAX_LEN];
    unsigned long long refusal_length;
} RequestsPane;

static RequestsPane s_requests = {.open = {0u, 0u, 1u}};

// A send, a job of the jobs' ring of threads.c: its record of the ring, the tree, and the file. Also the key its text
// is open under, the request's line, and the environment chosen, empty where none is. It also holds what it read: the
// answers' JSON with its bytes, or why it failed. The job reads the text through the document
typedef struct
{
    Thread thread;
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    unsigned long long line;
    char env[NAME_MAX_LEN];
    const CarcerMovableEntry *answer;
    unsigned long long answer_length;
    char why[ERR_MSG_MAX_LEN];
    unsigned long long why_length;
} RequestsSend;

// The send, whether it is out until the step takes it, and what wakes the view's thread. The view's thread alone reads
// and writes `s_out`
static RequestsSend s_send;
static int s_out;
static void (*s_woken)(void);

// the places of the ring of the ended sends as a shift
#define REQUESTS_ENDS_SHIFT 2u

// The ended sends: a ticket ring of embedded_types over its places, behind its turnstiles. A send pushes its record
// under the next ticket as its last act, and the step pops them in order. The wake moves at each pop. The step alone
// reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_end_slots[1u << REQUESTS_ENDS_SHIFT];
static EmbedTicketRing s_ends = {.mask = (1u << REQUESTS_ENDS_SHIFT) - 1u, .slots = s_end_slots};
static EmbedTurnstiles s_end_turnstiles;
static embed_atomic_u32 s_end_ticket;
static embed_u32 s_end_taken;
static Wake s_end_wake = WAKE_INIT;

// The send `send` pushed on the ring of the ended sends under the next ticket. The send waits while the place of the
// ticket holds the ticket of one lap before. Then the view's thread wakes
static void requests_end_pushed(RequestsSend *send)
{
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_end_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_end_wake);
        if (ticket_order_room(&s_ends, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_end_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the send as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)send;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, send, &found);
    if (s_woken != EMBED_NULL)
    {
        s_woken();
    }
}

// The next ended send on the ring, which the step pops, and its place released. 1, or 0 where no send ended
static int requests_end_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_ends, s_end_taken, &stamp))
    {
        return 0;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_end_turnstiles, address, &s_ends, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_end_turnstiles, &s_ends, stamp,
                     &found);
    s_end_taken += 1u;
    // the send that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_end_wake);
    return 1;
}

typedef struct
{
    VerbaLinea *line;
    RequestsLaid *row;
    unsigned int *count;
    RequestsLaid positioned;
    const char *text;
    unsigned long long length;
    unsigned int node;
    const char *name;
    unsigned long long value;
    const char *root;
    const char *path;
    const char *key;
    unsigned long long line_at;
    const Json *json;
    Json *tree;
    unsigned long long *length_out;
    unsigned long long *starts;
    VerbaLinea *err_msg;
    unsigned int at;
    CliRequestsPaneCfg *asked;
    RequestsLaid *arranged;
} RequestsPaneCtx;

// the changes a diff passes, put after one another into `hunk`, `count` of them so far
typedef struct
{
    EachHunkCfg *hunk;
    unsigned long long count;
} RequestsHunks;

// a counting line's bytes taken and let go, its flushed count the bytes of every text written to it
static int requests_counted(void *context, const char *bytes, embed_word size)
{
    (void)context;
    (void)bytes;
    (void)size;
    return 1;
}

// the place the next text of `line` starts at: the bytes it passed on and those it has
EMBED_INLINE unsigned long long requests_place(const RequestsPaneCtx *args)
{
    return args->line->flushed + args->line->at;
}

// the row `positioned` put after the rows so far, where the call sets the rows out. The call counts it either way
EMBED_INLINE void requests_positioned_put(const RequestsPaneCtx *args)
{
    if (args->row != EMBED_NULL)
    {
        args->row[*args->count] = args->positioned;
    }
    *args->count += 1u;
}

// the row `positioned` put with `length` bytes of `text` written into `line` as its text
EMBED_INLINE void requests_text_positioned(const RequestsPaneCtx *args)
{
    RequestsLaid positioned = args->positioned;
    positioned.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
    if (args->length != 0ULL)
    {
        (void)mmgr_line_put_n(args->line, args->text, args->length);
    }
    positioned.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - positioned.offset;
    EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
               .positioned = positioned);
}

// the member `name` of the object `node` of the tree `json`
EMBED_INLINE unsigned int requests_member(const RequestsPaneCtx *args)
{
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json, .object = args->node,
                      .name = args->name);
}

// the characters of the member `name` of `node`, EMBED_NULL where it is none or no string, their bytes into
// `length_out`
EMBED_INLINE const char *requests_string(const RequestsPaneCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(requests_member, RequestsPaneCtx, .json = args->json, .node = args->node,
                                      .name = args->name),
                   .length_pointer = &length);
    *args->length_out = length;
    return text;
}

// the number the member `name` of `node` writes, in tenths, its fraction past the first digit rounded: 0 where it is
// none or no number
EMBED_INLINE unsigned long long requests_tenths(const RequestsPaneCtx *args)
{
    const unsigned int number =
        EMBED_CALL(requests_member, RequestsPaneCtx, .json = args->json, .node = args->node, .name = args->name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = number,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    const JsonTreeJsonNode *const one = &args->json->node[number];
    const char *const text = args->json->text + one->text;
    unsigned long long whole = 0ULL;
    unsigned long long at = 0ULL;
    // Explicit cast reads the byte as its code point
    while ((at < one->length) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]}))
    {
        whole = (whole * 10ULL) + (unsigned long long)(text[at] - '0');
        at += 1ULL;
    }
    unsigned long long tenth = 0ULL;
    unsigned long long hundredth = 0ULL;
    if ((at < one->length) && (text[at] == '.'))
    {
        // Explicit cast reads the byte as its code point
        tenth = ((at + 1ULL < one->length) &&
                 ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at + 1ULL]}))
                    ? (unsigned long long)(text[at + 1ULL] - '0')
                    : 0ULL;
        // Explicit cast reads the byte as its code point
        hundredth = ((at + 2ULL < one->length) &&
                     ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at + 2ULL]}))
                        ? (unsigned long long)(text[at + 2ULL] - '0')
                        : 0ULL;
    }
    return (whole * 10ULL) + tenth + ((hundredth >= 5ULL) ? 1ULL : 0ULL);
}

// a time of `value` tenths of a millisecond written as the page writes one: a tenth displayed below ten ms, whole above
EMBED_INLINE void requests_ms_put(const RequestsPaneCtx *args)
{
    if (args->value < 100ULL)
    {
        mmgr_line_decimal(args->line, args->value / 10ULL, 1u);
        mmgr_line_ch(args->line, '.');
        mmgr_line_decimal(args->line, args->value % 10ULL, 1u);
    }
    else
    {
        mmgr_line_decimal(args->line, (args->value + 5ULL) / 10ULL, 1u);
    }
    mmgr_line_put(args->line, " ms");
}

// `value` bytes written as the page writes a size: bytes below a KB, else KB or MB with a tenth
EMBED_INLINE void requests_bytes_put(const RequestsPaneCtx *args)
{
    if (args->value < 1024ULL)
    {
        mmgr_line_decimal(args->line, args->value, 1u);
        mmgr_line_put(args->line, " B");
        return;
    }
    const int mega = args->value >= (1ULL << 20u);
    const unsigned long long unit = mega ? (1ULL << 20u) : 1024ULL;
    const unsigned long long tenths = ((args->value * 10ULL) + (unit / 2ULL)) / unit;
    mmgr_line_decimal(args->line, tenths / 10ULL, 1u);
    mmgr_line_ch(args->line, '.');
    mmgr_line_decimal(args->line, tenths % 10ULL, 1u);
    mmgr_line_put(args->line, mega ? " MB" : " KB");
}

// the answer `at` of the answers, JSON_NONE where there is none
EMBED_INLINE unsigned int requests_answer(const RequestsPaneCtx *args)
{
    return (args->at < s_requests.answer_count)
               ? EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_requests.answers,
                            .array = s_requests.answers_node, .index = args->at)
               : JSON_NONE;
}

// the value of the header `name` among the pairs `node` of the answers' tree, matched without case: EMBED_NULL where
// none is, its bytes into `out`'s place
EMBED_INLINE const char *requests_header(const RequestsPaneCtx *args)
{
    const Json *const json = &s_requests.answers;
    const unsigned long long wanted = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN});
    for (unsigned int at = 0u;; at += 1u)
    {
        const unsigned int pair = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = args->node, .index = at);
        if (pair == JSON_NONE)
        {
            return EMBED_NULL;
        }
        unsigned long long length = 0ULL;
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                               .json_read = json, .array = pair, .index = 0u),
                                            .length_pointer = &length);
        int same = (name != EMBED_NULL) && (length == wanted);
        for (unsigned long long character = 0ULL; same && (character < length); character += 1ULL)
        {
            const char one = name[character];
            const char two = args->name[character];
            // Explicit cast reads the byte as its code point
            const char lower_one = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
            // Explicit cast reads the byte as its code point
            const char lower_two = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)two});
            same = lower_one == lower_two;
        }
        if (same)
        {
            unsigned long long value_length = 0ULL;
            const char *const value =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = pair, .index = 1u),
                           .length_pointer = &value_length);
            *args->length_out = value_length;
            return value;
        }
    }
}

// the pairs of `node`, a header a pair, each positioned as a row of `type` written `name: value`
EMBED_INLINE void requests_pairs_positioned(const RequestsPaneCtx *args)
{
    const Json *const json = &s_requests.answers;
    for (unsigned int at = 0u;; at += 1u)
    {
        const unsigned int pair = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = args->node, .index = at);
        if (pair == JSON_NONE)
        {
            return;
        }
        RequestsLaid positioned = {.type = args->positioned.type, .tone = CLI_REQUESTS_TONE_PLAIN};
        positioned.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const text =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = pair, .index = side),
                           .length_pointer = &length);
            mmgr_line_put(args->line, (side != 0u) ? ": " : "");
            if (text != EMBED_NULL)
            {
                (void)mmgr_line_put_n(args->line, text, length);
            }
        }
        positioned.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - positioned.offset;
        EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
                   .positioned = positioned);
    }
}

// a row each line of `length` bytes of `text`, of the row `positioned`'s type, each written into `line`, its carriage
// return before the newline left out
EMBED_INLINE void requests_lines_positioned(const RequestsPaneCtx *args)
{
    // each line to its newline, found a word at a time, and the last to the text's end
    unsigned long long start = 0ULL;
    while (start <= args->length)
    {
        const unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text,
                                                 .at = start, .size = args->length, .set = "\n");
        unsigned long long length = at - start;
        length -= ((length != 0ULL) && (args->text[at - 1ULL] == '\r')) ? 1ULL : 0ULL;
        EMBED_CALL(requests_text_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count, .positioned = args->positioned, .text = args->text + start, .length = length);
        start = at + 1ULL;
    }
}

// a group row of `positioned`'s group written with the words `name`, and the count `value` in brackets where it is not
// 0
EMBED_INLINE void requests_group_positioned(const RequestsPaneCtx *args)
{
    RequestsLaid positioned = args->positioned;
    positioned.type = CLI_REQUESTS_ROW_GROUP;
    positioned.open = s_requests.open[positioned.group];
    positioned.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
    mmgr_line_put(args->line, args->name);
    if (args->value != 0ULL)
    {
        mmgr_line_put(args->line, " (");
        mmgr_line_decimal(args->line, args->value, 1u);
        mmgr_line_ch(args->line, ')');
    }
    positioned.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - positioned.offset;
    EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
               .positioned = positioned);
}

// the displayed answer set out: its status or why it failed, and its times. Also its headers and the sent text, each a
// group. Last, its body, or the row that tells why the window does not draw it
EMBED_INLINE void requests_answer_positioned(const RequestsPaneCtx *args)
{
    const Json *const json = &s_requests.answers;
    const unsigned int answer = args->node;
    unsigned long long length_of = 0ULL;
    const char *const failed = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = answer,
                                          .name = "failed", .length_out = &length_of);
    const unsigned long long failed_length = length_of;
    RequestsLaid status = {.type = CLI_REQUESTS_ROW_STATUS, .tone = CLI_REQUESTS_TONE_FAILED};
    if (failed != EMBED_NULL)
    {
        EMBED_CALL(requests_text_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count, .positioned = status, .text = failed, .length = failed_length);
    }
    else
    {
        const unsigned long long code =
            EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = answer, .name = "status") / 10ULL;
        status.tone = (code >= 400ULL)   ? CLI_REQUESTS_TONE_FAILED
                      : (code >= 300ULL) ? CLI_REQUESTS_TONE_MOVED
                                         : CLI_REQUESTS_TONE_GOOD;
        status.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
        mmgr_line_decimal(args->line, code, 1u);
        const char *const reason = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = answer,
                                              .name = "reason", .length_out = &length_of);
        mmgr_line_ch(args->line, ' ');
        if (reason != EMBED_NULL)
        {
            (void)mmgr_line_put_n(args->line, reason, length_of);
        }
        mmgr_line_put(args->line, "  ");
        const unsigned int times =
            EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "times");
        EMBED_CALL(requests_ms_put, RequestsPaneCtx, .line = args->line,
                   .value = EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = times, .name = "total"));
        mmgr_line_put(args->line, ", ");
        EMBED_CALL(requests_bytes_put, RequestsPaneCtx, .line = args->line,
                   .value = EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = answer, .name = "size") /
                            10ULL);
        const unsigned int redirects =
            EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "redirects");
        const unsigned int moves = (redirects != JSON_NONE) ? json->node[redirects].count : 0u;
        if (moves != 0u)
        {
            mmgr_line_put(args->line, ", after ");
            mmgr_line_decimal(args->line, moves, 1u);
            mmgr_line_put(args->line, (moves == 1u) ? " redirect" : " redirects");
        }
        status.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - status.offset;
        EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
                   .positioned = status);
        // the times of the parts that took any
        static const char *const s_parts[5] = {"resolve", "connect", "tls", "wait", "read"};
        static const char *const s_words[5] = {"resolve ", "connect ", "TLS ", "wait ", "read "};
        RequestsLaid timed = {.type = CLI_REQUESTS_ROW_TIMES, .tone = CLI_REQUESTS_TONE_QUIET};
        timed.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
        unsigned int written = 0u;
        for (unsigned int part = 0u; part < 5u; part += 1u)
        {
            const unsigned long long tenths =
                EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = times, .name = s_parts[part]);
            if (tenths == 0ULL)
            {
                continue;
            }
            mmgr_line_put(args->line, (written != 0u) ? ", " : "");
            mmgr_line_put(args->line, s_words[part]);
            EMBED_CALL(requests_ms_put, RequestsPaneCtx, .line = args->line, .value = tenths);
            written += 1u;
        }
        timed.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - timed.offset;
        EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
                   .positioned = timed);
        const unsigned int headers =
            EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "headers");
        EMBED_CALL(requests_group_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count, .positioned = (RequestsLaid){.group = CLI_REQUESTS_GROUP_HEADERS},
                   .name = command_line_message("requests-pane.headers"),
                   .value = (headers != JSON_NONE) ? json->node[headers].count : 0u);
        if (s_requests.open[CLI_REQUESTS_GROUP_HEADERS] && (headers != JSON_NONE))
        {
            EMBED_CALL(requests_pairs_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                       .count = args->count, .node = headers,
                       .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_HEADER});
        }
    }
    // the sent text: its request line, its headers, and its body after a blank row
    const unsigned int sent =
        EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "sent");
    EMBED_CALL(requests_group_positioned, RequestsPaneCtx, .line = args->line, .row = args->row, .count = args->count,
               .positioned = (RequestsLaid){.group = CLI_REQUESTS_GROUP_SENT},
               .name = command_line_message("requests-pane.sent"), .value = 0ULL);
    if (s_requests.open[CLI_REQUESTS_GROUP_SENT] && (sent != JSON_NONE))
    {
        RequestsLaid request_line = {.type = CLI_REQUESTS_ROW_SENT};
        request_line.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
        const char *const method = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = sent,
                                              .name = "method", .length_out = &length_of);
        if (method != EMBED_NULL)
        {
            (void)mmgr_line_put_n(args->line, method, length_of);
        }
        mmgr_line_ch(args->line, ' ');
        const char *const url = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = sent, .name = "url",
                                           .length_out = &length_of);
        if (url != EMBED_NULL)
        {
            (void)mmgr_line_put_n(args->line, url, length_of);
        }
        request_line.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - request_line.offset;
        EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
                   .positioned = request_line);
        EMBED_CALL(requests_pairs_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count,
                   .node = EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = sent, .name = "headers"),
                   .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_SENT});
        const char *const body = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = sent,
                                            .name = "body", .length_out = &length_of);
        if ((body != EMBED_NULL) && (length_of != 0u))
        {
            EMBED_CALL(requests_text_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                       .count = args->count, .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_SENT}, .text = "",
                       .length = 0ULL);
            EMBED_CALL(requests_lines_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                       .count = args->count, .text = body, .length = length_of,
                       .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_SENT});
        }
    }
    if (failed != EMBED_NULL)
    {
        return;
    }
    // the body: a row for each line of it as laid out, or the row that tells that it is not text. Also the row that
    // tells that the call cut it
    const int binary =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                   .node = EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "binary"),
                   .type = CFG_JSON_TRUE);
    if (binary)
    {
        RequestsLaid note = {.type = CLI_REQUESTS_ROW_NOTE, .tone = CLI_REQUESTS_TONE_QUIET};
        note.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
        char size[REQUESTS_SIZE_TEXT];
        VerbaLinea size_line = {size, EMBED_SIZEOF(size), 0ULL};
        EMBED_CALL(requests_bytes_put, RequestsPaneCtx, .line = &size_line,
                   .value = EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = answer, .name = "size") /
                            10ULL);
        (void)mmgr_line_finish(&size_line);
        const char *const type = EMBED_CALL(
            requests_header, RequestsPaneCtx,
            .node = EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "headers"),
            .name = "content-type", .length_out = &length_of);
        const int typed = (type != EMBED_NULL) && (length_of != 0u);
        command_line_message_put(
            &(MessageCfg){.id = typed ? "requests-pane.body-binary-typed" : "requests-pane.body-binary",
                          .out = args->line,
                          .names = (const char *const[]){"size", "type"},
                          .values = (const char *const[]){size, typed ? type : ""},
                          .sizes = (const unsigned long long[]){MESSAGE_WHOLE, typed ? length_of : 0ULL},
                          .count = 2u});
        note.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - note.offset;
        EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
                   .positioned = note);
        return;
    }
    if (s_requests.body_text != EMBED_NULL)
    {
        EMBED_CALL(requests_lines_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count, .text = s_requests.body_text, .length = s_requests.body_length,
                   .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_BODY});
    }
    if (s_requests.body_cut)
    {
        RequestsLaid note = {.type = CLI_REQUESTS_ROW_NOTE, .tone = CLI_REQUESTS_TONE_QUIET};
        note.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
        char size[REQUESTS_SIZE_TEXT];
        VerbaLinea size_line = {size, EMBED_SIZEOF(size), 0ULL};
        EMBED_CALL(requests_bytes_put, RequestsPaneCtx, .line = &size_line, .value = s_requests.body_length);
        (void)mmgr_line_finish(&size_line);
        command_line_message_put(&(MessageCfg){.id = "requests-pane.body-truncated",
                                               .out = args->line,
                                               .names = (const char *const[]){"size"},
                                               .values = (const char *const[]){size},
                                               .count = 1u});
        note.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - note.offset;
        EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
                   .positioned = note);
    }
}

// how many answers have their box checked
EMBED_INLINE unsigned int requests_checked_count(const RequestsPaneCtx *args)
{
    (void)args;
    unsigned int count = 0u;
    for (unsigned int bits = s_requests.checked; bits != 0u; bits &= bits - 1u)
    {
        count += 1u;
    }
    return count;
}

// every row of the view positioned, into `row` where it is not EMBED_NULL, its composed texts written into `line`
EMBED_INLINE void requests_rows_written(const RequestsPaneCtx *args)
{
    if (s_requests.refusal_length != 0ULL)
    {
        EMBED_CALL(requests_text_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count,
                   .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_REFUSAL, .tone = CLI_REQUESTS_TONE_FAILED},
                   .text = s_requests.refusal, .length = s_requests.refusal_length);
    }
    const unsigned int answer = EMBED_CALL(requests_answer, RequestsPaneCtx, .at = s_requests.displayed);
    if (answer == JSON_NONE)
    {
        const char *const s_none = command_line_message("requests-pane.no-response");
        EMBED_CALL(requests_text_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count,
                   .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_NOTE, .tone = CLI_REQUESTS_TONE_QUIET},
                   .text = s_none, .length = cellul.len(&(CatenaFinitaCfg){.src = s_none, .cap = POOL_BYTES}));
        return;
    }
    EMBED_CALL(requests_answer_positioned, RequestsPaneCtx, .line = args->line, .row = args->row, .count = args->count,
               .node = answer);
    if (s_requests.answer_count < 2u)
    {
        return;
    }
    EMBED_CALL(requests_group_positioned, RequestsPaneCtx, .line = args->line, .row = args->row, .count = args->count,
               .positioned = (RequestsLaid){.group = CLI_REQUESTS_GROUP_ANSWERS},
               .name = command_line_message("requests-pane.last-answers"), .value = 0ULL);
    if (!s_requests.open[CLI_REQUESTS_GROUP_ANSWERS])
    {
        return;
    }
    const Json *const json = &s_requests.answers;
    for (unsigned int at = 0u; (at < s_requests.answer_count) && (at < CLI_REQUESTS_ANSWERS_MAX); at += 1u)
    {
        const unsigned int one = EMBED_CALL(requests_answer, RequestsPaneCtx, .at = at);
        RequestsLaid positioned = {.type = CLI_REQUESTS_ROW_ANSWER,
                                   .answer = at,
                                   .checked = (s_requests.checked & (1u << at)) != 0u,
                                   .displayed = at == s_requests.displayed};
        positioned.offset = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line);
        // the time of the day the answer came at, in the universal time
        const unsigned long long seconds =
            (EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = one, .name = "at") / 10000ULL) %
            REQUESTS_DAY_SECONDS;
        mmgr_line_decimal(args->line, seconds / 3600ULL, 2u);
        mmgr_line_ch(args->line, ':');
        mmgr_line_decimal(args->line, (seconds / 60ULL) % 60ULL, 2u);
        mmgr_line_ch(args->line, ':');
        mmgr_line_decimal(args->line, seconds % 60ULL, 2u);
        mmgr_line_put(args->line, "  ");
        unsigned long long length_of = 0ULL;
        if (EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = one, .name = "failed",
                       .length_out = &length_of) != EMBED_NULL)
        {
            mmgr_line_put(args->line, "failed");
        }
        else
        {
            mmgr_line_decimal(
                args->line,
                EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = one, .name = "status") / 10ULL, 1u);
        }
        mmgr_line_put(args->line, "  ");
        EMBED_CALL(requests_ms_put, RequestsPaneCtx, .line = args->line,
                   .value = EMBED_CALL(
                       requests_tenths, RequestsPaneCtx, .json = json,
                       .node = EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = one, .name = "times"),
                       .name = "total"));
        mmgr_line_put(args->line, "  ");
        EMBED_CALL(requests_bytes_put, RequestsPaneCtx, .line = args->line,
                   .value =
                       EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = one, .name = "size") / 10ULL);
        positioned.length = EMBED_CALL(requests_place, RequestsPaneCtx, .line = args->line) - positioned.offset;
        EMBED_CALL(requests_positioned_put, RequestsPaneCtx, .row = args->row, .count = args->count,
                   .positioned = positioned);
    }
    static const char s_compare[] = "Compare";
    EMBED_CALL(requests_text_positioned, RequestsPaneCtx, .line = args->line, .row = args->row, .count = args->count,
               .positioned =
                   (RequestsLaid){.type = CLI_REQUESTS_ROW_COMPARE,
                                  .inert = EMBED_CALL(requests_checked_count, RequestsPaneCtx, .at = 0u) != 2u},
               .text = s_compare, .length = EMBED_SIZEOF(s_compare) - 1ULL);
    for (unsigned int at = 0u; (s_requests.compared != EMBED_NULL) && (at < s_requests.compared_count); at += 1u)
    {
        const RequestsCompared *const compared = &s_requests.compared[at];
        EMBED_CALL(requests_text_positioned, RequestsPaneCtx, .line = args->line, .row = args->row,
                   .count = args->count,
                   .positioned = (RequestsLaid){.type = CLI_REQUESTS_ROW_SIGN,
                                                .tone = (compared->sign == '-')   ? CLI_REQUESTS_TONE_FAILED
                                                        : (compared->sign == '+') ? CLI_REQUESTS_TONE_GOOD
                                                                                  : CLI_REQUESTS_TONE_PLAIN,
                                                .sign = compared->sign},
                   .text = s_requests.compared_text + compared->offset, .length = compared->length);
    }
}

// the body of the displayed answer laid out. JSON goes into a cell of this call, two spaces a level, and the call
// returns that cell, EMBED_NULL for none. The call reads any other text in place in the answers' tree. The first
// REQUESTS_BODY_MAX bytes of it show, and the call cuts it past them
EMBED_INLINE char *requests_body_positioned(const RequestsPaneCtx *args)
{
    (void)args;
    s_requests.body_text = EMBED_NULL;
    s_requests.body_length = 0ULL;
    s_requests.body_cut = 0;
    const unsigned int answer = EMBED_CALL(requests_answer, RequestsPaneCtx, .at = s_requests.displayed);
    if (answer == JSON_NONE)
    {
        return EMBED_NULL;
    }
    const Json *const json = &s_requests.answers;
    unsigned long long length_of = 0ULL;
    const char *const body = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = answer, .name = "body",
                                        .length_out = &length_of);
    const unsigned long long length = length_of;
    if (body == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const char *const type = EMBED_CALL(
        requests_header, RequestsPaneCtx,
        .node = EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "headers"),
        .name = "content-type", .length_out = &length_of);
    const unsigned long long type_length = (type != EMBED_NULL) ? length_of : 0ULL;
    int is_json =
        (type != EMBED_NULL) &&
        (cellul.find(&(CatenaFinitaCfg){.src = type, .cap = type_length, .other = "json", .other_cap = 4ULL}) !=
         EMBED_NULL);
    const unsigned long long first = cellul.span(&(CatenaFinitaCfg){.src = body, .cap = length, .other = " \t\r\n"});
    is_json = is_json || ((first < length) && ((body[first] == '{') || (body[first] == '[')));
    s_requests.body_text = body;
    s_requests.body_length = length;
    s_requests.body_cut =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                   .node = EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = answer, .name = "cut"),
                   .type = CFG_JSON_TRUE);
    char *cell = EMBED_NULL;
    if (is_json)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        Json arranged = {0};
        const unsigned int root =
            EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &arranged,
                       .text = body, .size = length, .err_msg = &err_msg, .owner = g_requests_owner);
        if (root != JSON_NONE)
        {
            const unsigned long long capacity = EMBED_CALL(json_tree_node_out.json_pretty_capacity, JsonTreeNodeOutCfg,
                                                           .json_read = &arranged, .node = root, .indent = 2u);
            cell = g_platform_guard->temporary_buf_alloc(capacity + 1ULL, g_requests_owner);
            if (cell != EMBED_NULL)
            {
                VerbaLinea pretty = {cell, capacity + 1ULL, 0ULL};
                EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &arranged, .node = root,
                           .out = &pretty, .indent = 2u);
                s_requests.body_text = cell;
                s_requests.body_length = mmgr_line_ok(&pretty) ? pretty.at : 0ULL;
            }
        }
        g_platform_guard->buf_release(arranged.node, g_requests_owner);
    }
    if (s_requests.body_length > REQUESTS_BODY_MAX)
    {
        s_requests.body_length = REQUESTS_BODY_MAX;
        s_requests.body_cut = 1;
    }
    return cell;
}

// the rows set out again. The call reads the laid-out body and the compare into cells of this call, and counts the rows
// with their texts. It sets them out once into a cell of this call of that size, and writes them into a movable cell
// with their size. It releases the old cell. Where the cells cannot meet them, the rows stay as they were
EMBED_INLINE void requests_rows_positioned(const RequestsPaneCtx *args)
{
    (void)args;
    char *const body = EMBED_CALL(requests_body_positioned, RequestsPaneCtx, .at = 0u);
    const unsigned long long compared_bytes =
        (s_requests.compared_cell != EMBED_NULL) ? s_requests.compared_bytes : 0ULL;
    unsigned char *const compared =
        (compared_bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(compared_bytes, g_requests_owner) : EMBED_NULL;
    if (compared != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_requests.compared_cell, .offset = 0ULL, .dst = compared, .bytes = compared_bytes});
        s_requests.compared = (const RequestsCompared *)(const void *)compared;
        s_requests.compared_text = (const char *)compared + s_requests.compared_text_at;
    }
    char counting_bytes[REQUESTS_COUNTING];
    VerbaLinea counting = {counting_bytes, EMBED_SIZEOF(counting_bytes), 0ULL, requests_counted, EMBED_NULL, 0ULL};
    unsigned int count = 0u;
    EMBED_CALL(requests_rows_written, RequestsPaneCtx, .line = &counting, .count = &count);
    const unsigned long long text_bytes = counting.flushed + counting.at;
    const unsigned long long row_bytes = REQUESTS_POSITIONED_AT(count);
    const unsigned long long bytes = row_bytes + text_bytes + 1ULL;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_requests_owner);
    if (cell != EMBED_NULL)
    {
        RequestsLaid *const row = (RequestsLaid *)(void *)cell;
        char *const text = (char *)(cell + row_bytes);
        VerbaLinea text_line = {text, text_bytes + 1ULL, 0ULL};
        unsigned int positioned = 0u;
        // the call sets out the rows again from what it counted them from. Thus no more of them come than it counted
        EMBED_CALL(requests_rows_written, RequestsPaneCtx, .line = &text_line, .row = row, .count = &positioned);
        (void)mmgr_line_finish(&text_line);
        const CarcerMovableEntry *const rows_cell = g_platform_guard->movable_buf_alloc(bytes, g_requests_owner);
        if (rows_cell != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = rows_cell, .offset = 0ULL, .src = cell, .bytes = bytes});
            if (s_requests.rows_cell != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_release(s_requests.rows_cell, g_requests_owner);
            }
            s_requests.rows_cell = rows_cell;
            s_requests.text_at = row_bytes;
            s_requests.rows = positioned;
        }
    }
    g_platform_guard->buf_release(cell, g_requests_owner);
    g_platform_guard->buf_release(compared, g_requests_owner);
    g_platform_guard->buf_release(body, g_requests_owner);
    s_requests.compared = EMBED_NULL;
    s_requests.compared_text = EMBED_NULL;
    s_requests.body_text = EMBED_NULL;
}

// the comparison let go, none located
EMBED_INLINE void requests_compared_released(const RequestsPaneCtx *args)
{
    (void)args;
    if (s_requests.compared_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_requests.compared_cell, g_requests_owner);
    }
    s_requests.compared_cell = EMBED_NULL;
    s_requests.compared_bytes = 0ULL;
    s_requests.compared_text_at = 0ULL;
    s_requests.compared_count = 0u;
}

// `size` bytes of JSON read into the tree `json`, in a cell of its own, with the old cell released. Its root, or
// JSON_NONE with the tree as it was
EMBED_INLINE unsigned int requests_tree_read(const RequestsPaneCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    Json read = {0};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &read, .text = args->text,
                   .size = args->length, .err_msg = &err_msg, .owner = g_requests_owner);
    if (root == JSON_NONE)
    {
        g_platform_guard->buf_release(read.node, g_requests_owner);
        return JSON_NONE;
    }
    g_platform_guard->buf_release(args->tree->node, g_requests_owner);
    *args->tree = read;
    return root;
}

// the answers' JSON of `length` bytes at `text`, taken in as the displayed answers. The call reads their tree, shows
// the first, and checks none, with no compare. It lays out the body and sets out the rows
EMBED_INLINE void requests_answers_taken(const RequestsPaneCtx *args)
{
    if (args->length == 0ULL)
    {
        // no answers read: the tree let go, none displayed
        g_platform_guard->buf_release(s_requests.answers.node, g_requests_owner);
        s_requests.answers = (Json){0};
        s_requests.answers_node = JSON_NONE;
        s_requests.answer_count = 0u;
        s_requests.request_length = 0ULL;
    }
    const unsigned int root = (args->length != 0ULL)
                                  ? EMBED_CALL(requests_tree_read, RequestsPaneCtx, .tree = &s_requests.answers,
                                               .text = args->text, .length = args->length)
                                  : JSON_NONE;
    if (root != JSON_NONE)
    {
        const Json *const json = &s_requests.answers;
        unsigned long long length_of = 0ULL;
        const char *const key = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = root, .name = "key",
                                           .length_out = &length_of);
        s_requests.request_length = ((key != EMBED_NULL) && (length_of < REQUESTS_KEY)) ? length_of : 0ULL;
        if (s_requests.request_length != 0ULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = s_requests.request, .src = key, .bytes = s_requests.request_length});
        }
        s_requests.answers_node =
            EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = root, .name = "answers");
        s_requests.answer_count =
            (s_requests.answers_node != JSON_NONE) ? json->node[s_requests.answers_node].count : 0u;
    }
    s_requests.displayed = 0u;
    s_requests.checked = 0u;
    EMBED_CALL(requests_compared_released, RequestsPaneCtx, .at = 0u);
    EMBED_CALL(requests_rows_positioned, RequestsPaneCtx, .at = 0u);
}

// what a call writes into a line read whole. The call runs it once into a line that only counts, takes a cell of that
// size, and runs it again into it. Its bytes go into `out`'s place. The cell, or EMBED_NULL where the call failed or
// the cells cannot meet it. `at` names the call: the answers, 0, or the environments, 1. The cell is of this call
EMBED_INLINE char *requests_written(const RequestsPaneCtx *args)
{
    char counting_bytes[REQUESTS_COUNTING];
    VerbaLinea counting = {counting_bytes, EMBED_SIZEOF(counting_bytes), 0ULL, requests_counted, EMBED_NULL, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const CliRequestsTextCfg asked = {.text = args->text,
                                      .size = args->length,
                                      .out = &counting,
                                      .err_msg = &err_msg,
                                      .line = args->line_at,
                                      .root = args->root,
                                      .path = args->path};
    const int counted =
        (args->at == 0u) ? cli_requests_text_table.answers(&asked) : cli_requests_text_table.environments(&asked);
    if (!counted)
    {
        if (args->err_msg != EMBED_NULL)
        {
            (void)mmgr_line_put_n(args->err_msg, why, err_msg.at);
        }
        return EMBED_NULL;
    }
    const unsigned long long bytes = counting.flushed + counting.at;
    char *const cell = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_requests_owner);
    if (cell == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    VerbaLinea written = {cell, bytes + 1ULL, 0ULL};
    CliRequestsTextCfg again = asked;
    again.out = &written;
    err_msg.at = 0ULL;
    const int wrote =
        (args->at == 0u) ? cli_requests_text_table.answers(&again) : cli_requests_text_table.environments(&again);
    if (!wrote || !mmgr_line_ok(&written))
    {
        g_platform_guard->buf_release(cell, g_requests_owner);
        return EMBED_NULL;
    }
    *args->length_out = written.at;
    return cell;
}

// the environments of the file at `path` read into their tree, the one chosen located where the file is the same
EMBED_INLINE void requests_envs_read(const RequestsPaneCtx *args)
{
    unsigned long long length_of = 0ULL;
    char *const written = EMBED_CALL(requests_written, RequestsPaneCtx, .root = args->root, .path = args->path,
                                     .at = 1u, .length_out = &length_of);
    const unsigned int root = (written != EMBED_NULL)
                                  ? EMBED_CALL(requests_tree_read, RequestsPaneCtx, .tree = &s_requests.envs,
                                               .text = written, .length = length_of)
                                  : JSON_NONE;
    g_platform_guard->buf_release(written, g_requests_owner);
    s_requests.names_node = (root != JSON_NONE) ? EMBED_CALL(requests_member, RequestsPaneCtx, .json = &s_requests.envs,
                                                             .node = root, .name = "names")
                                                : JSON_NONE;
    s_requests.env_count =
        (s_requests.names_node != JSON_NONE) ? s_requests.envs.node[s_requests.names_node].count : 0u;
    s_requests.env_chosen = (s_requests.env_chosen <= s_requests.env_count) ? s_requests.env_chosen : 0u;
}

// the name of the environment chosen, EMBED_NULL for none
EMBED_INLINE const char *requests_env_name(const RequestsPaneCtx *args)
{
    (void)args;
    return (s_requests.env_chosen != 0u)
               ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_requests.envs,
                            .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = &s_requests.envs, .array = s_requests.names_node,
                                               .index = s_requests.env_chosen - 1u),
                            .length_pointer = EMBED_NULL)
               : EMBED_NULL;
}

// The send's request sent, its text the text that the document gives. The answer goes first among the request's
// stored answers. Then those answers, read into a cell of the call's own, go into a movable cell that the send owns.
// Else the send keeps why not
static void requests_send_text(const EachTextLengthCfg *args)
{
    RequestsSend *const send = (RequestsSend *)args->context;
    unsigned long long length_of = 0ULL;
    VerbaLinea why = {send->why, EMBED_SIZEOF(send->why), 0ULL};
    // the call stores the answer, and the stored answers give it to the pane. Thus its own text goes nowhere
    char counting_bytes[REQUESTS_COUNTING];
    VerbaLinea counting = {counting_bytes, EMBED_SIZEOF(counting_bytes), 0ULL, requests_counted, EMBED_NULL, 0ULL};
    if (!cli_requests_text_table.sent_at(&(CliRequestsTextCfg){.text = args->text,
                                                               .size = args->length,
                                                               .out = &counting,
                                                               .err_msg = &why,
                                                               .line = send->line,
                                                               .root = send->root,
                                                               .path = send->path,
                                                               .env = (send->env[0] != '\0') ? send->env : EMBED_NULL}))
    {
        send->answer = EMBED_NULL;
        send->answer_length = 0ULL;
        send->why_length = why.at;
        return;
    }
    char *const written =
        EMBED_CALL(requests_written, RequestsPaneCtx, .root = send->root, .path = send->path, .text = args->text,
                   .length = args->length, .line_at = send->line, .at = 0u, .length_out = &length_of, .err_msg = &why);
    send->answer =
        (written != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(length_of + 1ULL, g_requests_owner) : EMBED_NULL;
    if (send->answer != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = send->answer, .offset = 0ULL, .src = written, .bytes = length_of + 1ULL});
    }
    g_platform_guard->buf_release(written, g_requests_owner);
    send->answer_length = (send->answer != EMBED_NULL) ? length_of : 0ULL;
    send->why_length = (send->answer == EMBED_NULL) ? why.at : 0ULL;
}

// A send's job reads the text through the document and stores the answers. It pushes itself on the ring of the ended
// sends as its last act, and the step takes the answers. The send works in cells of the pool, thus it holds a pass of
// the pool. A close of the pool waits for the send, and the limits of requests_http.c bound that wait. Where the pool
// refuses the pass, the send sends nothing and gives why
static void requests_send_run(void *context)
{
    RequestsSend *const send = context;
    send->answer = EMBED_NULL;
    send->answer_length = 0ULL;
    send->why_length = 0ULL;
    PlatformPoolPass pass;
    if (platform_pool_pass_entered(&pass))
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = send->key, .each = requests_send_text,
                         .context = send);
        platform_pool_pass_left(&pass);
    }
    else
    {
        VerbaLinea why = {send->why, EMBED_SIZEOF(send->why), 0ULL};
        mmgr_line_put(&why, command_line_message("requests-pane.pool-refused-send-pass"));
        send->why_length = mmgr_line_finish(&why);
    }
    requests_end_pushed(send);
}

// where `asked` names no view, the call puts in it the displayed view's key, its path and its cursor's line. It also
// puts the tree's root where it has none. The head's Send and Copy as curl ask for the request that the cursor is in
// this way
EMBED_INLINE void requests_view_taken(const RequestsPaneCtx *args)
{
    CliRequestsPaneCfg *const asked = args->asked;
    asked->root = (asked->root != EMBED_NULL) ? asked->root : command_line_root();
    const int displayed = editor_view_displayed();
    if ((asked->key != EMBED_NULL) || (displayed < 0))
    {
        return;
    }
    // the displayed view is among the views. The call copies its key and path into the pane's own buffers, which the
    // ask reads
    static char s_asked_key[NAME_MAX_LEN];
    static char s_asked_path[PATH_MAX_LEN];
    if (!editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = s_asked_key}) ||
        !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = s_asked_path}))
    {
        return;
    }
    asked->key = s_asked_key;
    asked->path = s_asked_path;
    Position cursor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = asked->key, .cursor = &cursor);
    asked->line = cursor.line;
}

void cli_requests_pane_begin(const CliRequestsPaneCfg *args)
{
    s_woken = args->woken;
}

int cli_requests_pane_send(const CliRequestsPaneCfg *args)
{
    CliRequestsPaneCfg asked = *args;
    EMBED_CALL(requests_view_taken, RequestsPaneCtx, .asked = &asked);
    args = &asked;
    if ((args->root == EMBED_NULL) || (args->path == EMBED_NULL) || s_out)
    {
        return 0;
    }
    EditorShape shape;
    if ((args->key == EMBED_NULL) ||
        !EMBED_CALL(document_text.shape, DocumentTextCfg, .key = args->key, .shape = &shape))
    {
        return 0;
    }
    const unsigned long long root_length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = PATH_MAX_LEN});
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    const unsigned long long key_length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = PATH_MAX_LEN});
    if ((root_length >= PATH_MAX_LEN) || (path_length >= PATH_MAX_LEN) || (key_length >= PATH_MAX_LEN))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_send.root, .src = args->root, .bytes = root_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_send.path, .src = args->path, .bytes = path_length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = s_send.key, .src = args->key, .bytes = key_length + 1ULL});
    s_send.line = args->line;
    const char *const env = EMBED_CALL(requests_env_name, RequestsPaneCtx, .at = 0u);
    const unsigned long long env_length =
        (env != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = env, .cap = EMBED_SIZEOF(s_send.env)}) : 0ULL;
    if (env_length >= EMBED_SIZEOF(s_send.env))
    {
        return 0;
    }
    s_send.env[0] = '\0';
    if (env != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_send.env, .src = env, .bytes = env_length + 1ULL});
    }
    s_send.answer = EMBED_NULL;
    s_send.answer_length = 0ULL;
    s_send.why_length = 0ULL;
    s_send.thread = (Thread){requests_send_run, &s_send, PLATFORM_PRIORITY_WORK, {0}, 0u};
    s_out = 1;
    // Where the ring of jobs takes no ticket, the send runs here, and the step takes it as it takes a job's
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &s_send.thread))
    {
        requests_send_run(&s_send);
    }
    EMBED_CALL(requests_rows_positioned, RequestsPaneCtx, .at = 0u);
    return 1;
}

int cli_requests_pane_sending(const CliRequestsPaneCfg *args)
{
    (void)args;
    return s_out;
}

void cli_requests_pane_waited(const CliRequestsPaneCfg *args)
{
    (void)args;
    if (s_out)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_send.thread);
    }
}

int cli_requests_pane_step(const CliRequestsPaneCfg *args)
{
    int changed = 0;
    if (requests_end_taken())
    {
        // the send pushed itself as its last act, and its ticket ends at once after. Its answers and its refusal
        // are the view's now
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_send.thread);
        s_requests.refusal[0] = '\0';
        s_requests.refusal_length = 0ULL;
        if ((s_send.answer == EMBED_NULL) && (s_send.why_length != 0ULL))
        {
            memor.cpy(&(MemoriaCfg){.dst = s_requests.refusal, .src = s_send.why, .bytes = s_send.why_length});
            s_requests.refusal[s_send.why_length] = '\0';
            s_requests.refusal_length = s_send.why_length;
        }
        if (s_send.answer != EMBED_NULL)
        {
            // the answers read out of the send's cell into a cell of this call, then both given back
            char *const answer = g_platform_guard->temporary_buf_alloc(s_send.answer_length + 1ULL, g_requests_owner);
            if (answer != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = s_send.answer, .offset = 0ULL, .dst = answer, .bytes = s_send.answer_length + 1ULL});
                EMBED_CALL(requests_answers_taken, RequestsPaneCtx, .text = answer, .length = s_send.answer_length);
            }
            g_platform_guard->buf_release(answer, g_requests_owner);
            (void)g_platform_guard->movable_buf_release(s_send.answer, g_requests_owner);
        }
        s_send.answer = EMBED_NULL;
        s_out = 0;
        EMBED_CALL(requests_rows_positioned, RequestsPaneCtx, .at = 0u);
        changed = 1;
    }
    if (!args->displayed || (args->root == EMBED_NULL))
    {
        return changed;
    }
    // the displayed view's cursor followed where it moved, its request read again where it is another
    const int displayed = editor_view_displayed();
    if (displayed < 0)
    {
        return changed;
    }
    // the displayed view is among the views. The call copies its key and path out of the views table
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    Position cursor = {0ULL, 0ULL};
    if (!editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = key}) ||
        !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) ||
        !EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor))
    {
        return changed;
    }
    const int same = (cursor.line == s_requests.view_line) &&
                     cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_requests.view_key, .cap = PATH_MAX_LEN});
    if (same)
    {
        return changed;
    }
    const int followed = EMBED_CALL(cli_requests_pane.follow, CliRequestsPaneCfg, .root = args->root, .path = path,
                                    .key = key, .line = cursor.line);
    return changed || followed;
}

// The follow of a request: the ask, the bytes of its path, and what the follow gives
typedef struct
{
    const CliRequestsPaneCfg *ask;
    unsigned long long path_length;
    int result;
} RequestsFollowed;

// The pane follows the request at the ask's line of the text the document gives. It takes the answers where the
// request is a new one, or where the ask forces it
static void requests_follow_read(const EachTextLengthCfg *each)
{
    RequestsFollowed *const followed = (RequestsFollowed *)each->context;
    const CliRequestsPaneCfg *const args = followed->ask;
    const unsigned long long path_length = followed->path_length;
    const char *const text = each->text;
    const unsigned long long size = each->length;
    unsigned long long length_of = 0ULL;
    char request[REQUESTS_KEY];
    VerbaLinea request_line = {request, EMBED_SIZEOF(request), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int keyed = EMBED_CALL(cli_requests_text_table.key_at, CliRequestsTextCfg, .text = text, .size = size,
                                 .line = args->line, .out = &request_line, .err_msg = &err_msg) &&
                      mmgr_line_ok(&request_line);
    const int same_file =
        s_requests.followed &&
        cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = s_requests.path, .cap = PATH_MAX_LEN});
    const int same_request =
        same_file && keyed && (request_line.at == s_requests.request_length) &&
        (memor.cmp(&(MemoriaCfg){.src = request, .other = s_requests.request, .bytes = request_line.at}) == 0);
    if (same_request && !args->force)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_requests.path, .src = args->path, .bytes = path_length + 1ULL});
    s_requests.followed = 1;
    if (!same_file || args->force)
    {
        EMBED_CALL(requests_envs_read, RequestsPaneCtx, .root = args->root, .path = args->path);
    }
    char *const written =
        EMBED_CALL(requests_written, RequestsPaneCtx, .root = args->root, .path = args->path, .text = text,
                   .length = size, .line_at = args->line, .at = 0u, .length_out = &length_of);
    followed->result = 1;
    if (written == EMBED_NULL)
    {
        EMBED_CALL(requests_answers_taken, RequestsPaneCtx, .text = "", .length = 0ULL);
        return;
    }
    EMBED_CALL(requests_answers_taken, RequestsPaneCtx, .text = written, .length = length_of);
    g_platform_guard->buf_release(written, g_requests_owner);
}

int cli_requests_pane_follow(const CliRequestsPaneCfg *args)
{
    const unsigned long long key_length =
        (args->key != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = PATH_MAX_LEN}) : 0ULL;
    const unsigned long long path_length =
        (args->path != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN}) : 0ULL;
    if ((args->root == EMBED_NULL) || (key_length == 0ULL) || (key_length >= PATH_MAX_LEN) ||
        (path_length >= PATH_MAX_LEN))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_requests.view_key, .src = args->key, .bytes = key_length + 1ULL});
    s_requests.view_line = args->line;
    RequestsFollowed followed = {args, path_length, 0};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = requests_follow_read,
                     .context = &followed);
    return followed.result;
}

void cli_requests_pane_env(const CliRequestsPaneCfg *args)
{
    if ((args->at >= CLI_REQUESTS_CHOICE_ENV) && ((args->at - CLI_REQUESTS_CHOICE_ENV) <= s_requests.env_count))
    {
        s_requests.env_chosen = args->at - CLI_REQUESTS_CHOICE_ENV;
    }
}

unsigned int cli_requests_pane_rows(const CliRequestsPaneCfg *args)
{
    (void)args;
    return s_requests.rows;
}

int cli_requests_pane_row(const CliRequestsPaneCfg *args)
{
    if (args->at >= s_requests.rows)
    {
        return 0;
    }
    RequestsLaid positioned;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_requests.rows_cell,
                                                                 .offset = REQUESTS_POSITIONED_AT(args->at),
                                                                 .dst = &positioned,
                                                                 .bytes = EMBED_SIZEOF(RequestsLaid)});
    CliRequestsRow *const row = args->row;
    *row = (CliRequestsRow){.type = positioned.type,
                            .tone = positioned.tone,
                            .group = positioned.group,
                            .answer = positioned.answer,
                            .sign = positioned.sign,
                            .open = positioned.open,
                            .checked = positioned.checked,
                            .inert = positioned.inert,
                            .displayed = positioned.displayed};
    // the row's text copied into its own bytes, cut to them
    const unsigned long long copied =
        (positioned.length < CLI_REQUESTS_ROW_TEXT) ? positioned.length : CLI_REQUESTS_ROW_TEXT - 1ULL;
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_requests.rows_cell,
                                                                     .offset = s_requests.text_at + positioned.offset,
                                                                     .dst = row->text_copied,
                                                                     .bytes = copied});
    }
    row->text_copied[copied] = '\0';
    row->text = row->text_copied;
    row->text_length = copied;
    return 1;
}

void cli_requests_pane_toggle(const CliRequestsPaneCfg *args)
{
    RequestsLaid positioned = {0};
    if (args->at < s_requests.rows)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_requests.rows_cell,
                                                                     .offset = REQUESTS_POSITIONED_AT(args->at),
                                                                     .dst = &positioned,
                                                                     .bytes = EMBED_SIZEOF(RequestsLaid)});
    }
    if ((args->at < s_requests.rows) && (positioned.type == CLI_REQUESTS_ROW_GROUP))
    {
        s_requests.open[positioned.group] ^= 1u;
        EMBED_CALL(requests_rows_positioned, RequestsPaneCtx, .at = 0u);
    }
}

void cli_requests_pane_show(const CliRequestsPaneCfg *args)
{
    RequestsLaid positioned = {0};
    if (args->at < s_requests.rows)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_requests.rows_cell,
                                                                     .offset = REQUESTS_POSITIONED_AT(args->at),
                                                                     .dst = &positioned,
                                                                     .bytes = EMBED_SIZEOF(RequestsLaid)});
    }
    if ((args->at < s_requests.rows) && (positioned.type == CLI_REQUESTS_ROW_ANSWER))
    {
        s_requests.displayed = positioned.answer;
        EMBED_CALL(requests_rows_positioned, RequestsPaneCtx, .at = 0u);
    }
}

void cli_requests_pane_check(const CliRequestsPaneCfg *args)
{
    RequestsLaid positioned = {0};
    if (args->at < s_requests.rows)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_requests.rows_cell,
                                                                     .offset = REQUESTS_POSITIONED_AT(args->at),
                                                                     .dst = &positioned,
                                                                     .bytes = EMBED_SIZEOF(RequestsLaid)});
    }
    if ((args->at < s_requests.rows) && (positioned.type == CLI_REQUESTS_ROW_ANSWER))
    {
        s_requests.checked ^= 1u << positioned.answer;
        EMBED_CALL(requests_compared_released, RequestsPaneCtx, .at = 0u);
        EMBED_CALL(requests_rows_positioned, RequestsPaneCtx, .at = 0u);
    }
}

// the text that a compare of an answer reads, written into `line`. It is why it failed, or its status line, its
// headers, a blank line and its body. Where the body is not text, it is its size. Every carriage return stays out
EMBED_INLINE void requests_answer_text(const RequestsPaneCtx *args)
{
    const Json *const json = &s_requests.answers;
    VerbaLinea *const line = args->line;
    unsigned long long length_of = 0ULL;
    const char *const failed = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = args->node,
                                          .name = "failed", .length_out = &length_of);
    if (failed != EMBED_NULL)
    {
        (void)mmgr_line_put_n(line, failed, length_of);
        return;
    }
    static const char *const s_head[2] = {"version", "reason"};
    const char *const version = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = args->node,
                                           .name = s_head[0], .length_out = &length_of);
    if (version != EMBED_NULL)
    {
        (void)mmgr_line_put_n(line, version, length_of);
    }
    mmgr_line_ch(line, ' ');
    mmgr_line_decimal(
        line, EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json, .node = args->node, .name = "status") / 10ULL,
        1u);
    mmgr_line_ch(line, ' ');
    const char *const reason = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = args->node,
                                          .name = s_head[1], .length_out = &length_of);
    if (reason != EMBED_NULL)
    {
        (void)mmgr_line_put_n(line, reason, length_of);
    }
    const unsigned int headers =
        EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = args->node, .name = "headers");
    for (unsigned int at = 0u; headers != JSON_NONE; at += 1u)
    {
        const unsigned int pair = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = headers, .index = at);
        if (pair == JSON_NONE)
        {
            break;
        }
        mmgr_line_ch(line, '\n');
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const text =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = pair, .index = side),
                           .length_pointer = &length);
            mmgr_line_put(line, (side != 0u) ? ": " : "");
            if (text != EMBED_NULL)
            {
                (void)mmgr_line_put_n(line, text, length);
            }
        }
    }
    mmgr_line_put(line, "\n\n");
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                   .node =
                       EMBED_CALL(requests_member, RequestsPaneCtx, .json = json, .node = args->node, .name = "binary"),
                   .type = CFG_JSON_TRUE))
    {
        command_line_message_put(
            &(MessageCfg){.id = "requests-pane.bytes-not-text",
                          .out = line,
                          .number_names = (const char *const[]){"ull"},
                          .numbers = (const unsigned long long[]){(
                              unsigned long long)(EMBED_CALL(requests_tenths, RequestsPaneCtx, .json = json,
                                                             .node = args->node, .name = "size") /
                                                  10ULL)},
                          .number_count = 1u});
        return;
    }
    const char *const body = EMBED_CALL(requests_string, RequestsPaneCtx, .json = json, .node = args->node,
                                        .name = "body", .length_out = &length_of);
    // the body's bytes written in runs between its carriage returns, which stay out
    unsigned long long run = 0ULL;
    while ((body != EMBED_NULL) && (run < length_of))
    {
        const unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = body,
                                                 .at = run, .size = length_of, .set = "\r");
        mmgr_line_put_n(line, body + run, at - run);
        run = at + 1ULL;
    }
}

// the starts of the lines of `length` bytes at `text`, into `out`'s cell of starts. A newline or the text's end ends
// each line. The call returns how many lines
EMBED_INLINE unsigned int requests_line_starts(const RequestsPaneCtx *args)
{
    unsigned long long *const starts = args->starts;
    // each line starts past a newline, the newlines found a word at a time
    unsigned int lines = 0u;
    starts[lines] = 0ULL;
    lines += 1u;
    for (unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text,
                                            .at = 0ULL, .size = args->length, .set = "\n");
         at < args->length; at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text,
                                            .at = at + 1ULL, .size = args->length, .set = "\n"))
    {
        starts[lines] = at + 1ULL;
        lines += 1u;
    }
    starts[lines] = args->length + 1ULL;
    return lines;
}

// a change the diff passes put after the changes found so far
static void requests_hunk_put(const EachHunkCfg *args)
{
    RequestsHunks *const found = args->context;
    found->hunk[found->count] = *args;
    found->count += 1ULL;
}

int cli_requests_pane_compare(const CliRequestsPaneCfg *args)
{
    (void)args;
    if (EMBED_CALL(requests_checked_count, RequestsPaneCtx, .at = 0u) != 2u)
    {
        return 0;
    }
    // the newer answer is the first checked, the answers located the last first, and the older the second
    unsigned int newer = 0u;
    while ((s_requests.checked & (1u << newer)) == 0u)
    {
        newer += 1u;
    }
    unsigned int older = newer + 1u;
    while ((s_requests.checked & (1u << older)) == 0u)
    {
        older += 1u;
    }
    const unsigned int sides[2] = {EMBED_CALL(requests_answer, RequestsPaneCtx, .at = older),
                                   EMBED_CALL(requests_answer, RequestsPaneCtx, .at = newer)};
    // the two texts counted, then written into one cell for this comparison
    char counting_bytes[REQUESTS_COUNTING];
    unsigned long long bytes[2] = {0ULL, 0ULL};
    unsigned long long newlines_max = 0ULL;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        VerbaLinea counting = {counting_bytes, EMBED_SIZEOF(counting_bytes), 0ULL, requests_counted, EMBED_NULL, 0ULL};
        EMBED_CALL(requests_answer_text, RequestsPaneCtx, .line = &counting, .node = sides[side]);
        bytes[side] = counting.flushed + counting.at;
        newlines_max += bytes[side] + 1ULL;
    }
    const unsigned long long text_bytes = bytes[0] + bytes[1] + 2ULL;
    char *const texts = g_platform_guard->temporary_buf_alloc(text_bytes, g_requests_owner);
    if (texts == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea older_line = {texts, bytes[0] + 1ULL, 0ULL};
    VerbaLinea newer_line = {texts + bytes[0] + 1ULL, bytes[1] + 1ULL, 0ULL};
    EMBED_CALL(requests_answer_text, RequestsPaneCtx, .line = &older_line, .node = sides[0]);
    EMBED_CALL(requests_answer_text, RequestsPaneCtx, .line = &newer_line, .node = sides[1]);
    const char *const side_text[2] = {texts, texts + bytes[0] + 1ULL};
    const unsigned long long side_bytes[2] = {older_line.at, newer_line.at};
    // the lines of each set out as the diff reads them, with the starts of the texts' own lines. Also the changes
    // found, at max a change for each line of either, in one cell for this compare. The units' bytes round up to a
    // whole word, as the changes after them begin on one
    const unsigned long long units_bytes =
        (((bytes[0] + bytes[1] + 2ULL) * EMBED_SIZEOF(unsigned short)) + 7ULL) & ~7ULL;
    const unsigned long long lines_bytes = (newlines_max + 2ULL) * EMBED_SIZEOF(unsigned long long);
    const unsigned long long hunks_bytes = (newlines_max + 2ULL) * EMBED_SIZEOF(EachHunkCfg);
    unsigned char *const work =
        g_platform_guard->temporary_buf_alloc((3ULL * lines_bytes) + units_bytes + hunks_bytes, g_requests_owner);
    if (work == EMBED_NULL)
    {
        g_platform_guard->buf_release(texts, g_requests_owner);
        return 0;
    }
    unsigned long long *const starts = (unsigned long long *)(void *)work;
    unsigned long long *const lengths = (unsigned long long *)(void *)(work + lines_bytes);
    unsigned long long *const own_starts = (unsigned long long *)(void *)(work + (2ULL * lines_bytes));
    unsigned short *const units = (unsigned short *)(void *)(work + (3ULL * lines_bytes));
    EachHunkCfg *const hunks = (EachHunkCfg *)(void *)(work + (3ULL * lines_bytes) + units_bytes);
    // the diff's lines are fewer than an unsigned int counts, as the texts' newlines are
    const unsigned int lines_max = (unsigned int)(newlines_max + 1ULL);
    Lines positioned[2];
    unsigned int line_count[2] = {0u, 0u};
    unsigned long long own_first[2] = {0ULL, 0ULL};
    unsigned long long used_units = 0ULL;
    unsigned long long used_lines = 0ULL;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        positioned[side] = (Lines){units + used_units,
                                   side_bytes[side] + 1ULL,
                                   0ULL,
                                   starts + used_lines,
                                   lengths + used_lines,
                                   lines_max - (unsigned int)used_lines,
                                   0u,
                                   0};
        EMBED_CALL(document_text_size.lines_get, DocumentTextSizeCfg, .text = side_text[side], .size = side_bytes[side],
                   .lines_out = &positioned[side]);
        used_units += side_bytes[side] + 1ULL;
        used_lines += positioned[side].lines;
        // the newer's own starts are after the older's and the older's end
        own_first[side] = (side == 0u) ? 0ULL : (unsigned long long)line_count[0] + 1ULL;
        line_count[side] = EMBED_CALL(requests_line_starts, RequestsPaneCtx, .text = side_text[side],
                                      .length = side_bytes[side], .starts = own_starts + own_first[side]);
    }
    RequestsHunks found = {hunks, 0ULL};
    const int diffed = EMBED_CALL(document_out_then.line_changes, DocumentOutThenCfg, .then = &positioned[0],
                                  .now = &positioned[1], .each = requests_hunk_put, .context = &found);
    // the lines listed: those that both have, once, and those that only the older has, with a minus. Also those that
    // only the newer has, with a plus. Each change's taken-out lines come before its put-in lines
    unsigned int listed = line_count[0];
    for (unsigned long long hunk = 0ULL; diffed && (hunk < found.count); hunk += 1ULL)
    {
        listed += hunks[hunk].now_to - hunks[hunk].now_from;
    }
    // the lines then the texts positioned in a cell of this call, written once into a movable cell of the comparison
    const unsigned long long compared_bytes = (unsigned long long)listed * EMBED_SIZEOF(RequestsCompared);
    unsigned char *const cell =
        diffed ? g_platform_guard->temporary_buf_alloc(compared_bytes + text_bytes, g_requests_owner) : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        g_platform_guard->buf_release(work, g_requests_owner);
        g_platform_guard->buf_release(texts, g_requests_owner);
        return 0;
    }
    RequestsCompared *const compared = (RequestsCompared *)(void *)cell;
    char *const compared_text = (char *)(cell + compared_bytes);
    memor.cpy(&(MemoriaCfg){.dst = compared_text, .src = texts, .bytes = text_bytes});
    const unsigned long long newer_offset = bytes[0] + 1ULL;
    unsigned int put = 0u;
    unsigned int then_at = 0u;
    for (unsigned long long hunk = 0ULL; hunk <= found.count; hunk += 1ULL)
    {
        const int last = hunk == found.count;
        const unsigned int then_from = last ? line_count[0] : hunks[hunk].then_from;
        for (; (then_at < then_from) && (then_at < line_count[0]) && (put < listed); then_at += 1u)
        {
            const unsigned long long start = own_starts[then_at];
            compared[put] = (RequestsCompared){' ', start, own_starts[then_at + 1u] - start - 1ULL};
            put += 1u;
        }
        if (last)
        {
            break;
        }
        for (unsigned int line = hunks[hunk].then_from; (line < hunks[hunk].then_to) && (put < listed); line += 1u)
        {
            const unsigned long long start = own_starts[line];
            compared[put] = (RequestsCompared){'-', start, own_starts[line + 1u] - start - 1ULL};
            put += 1u;
        }
        for (unsigned int line = hunks[hunk].now_from; (line < hunks[hunk].now_to) && (put < listed); line += 1u)
        {
            const unsigned long long *const newer_starts = own_starts + own_first[1];
            compared[put] = (RequestsCompared){'+', newer_offset + newer_starts[line],
                                               newer_starts[line + 1u] - newer_starts[line] - 1ULL};
            put += 1u;
        }
        then_at = hunks[hunk].then_to;
    }
    g_platform_guard->buf_release(work, g_requests_owner);
    g_platform_guard->buf_release(texts, g_requests_owner);
    EMBED_CALL(requests_compared_released, RequestsPaneCtx, .at = 0u);
    s_requests.compared_cell = g_platform_guard->movable_buf_alloc(compared_bytes + text_bytes, g_requests_owner);
    if (s_requests.compared_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_requests.compared_cell, .offset = 0ULL, .src = cell, .bytes = compared_bytes + text_bytes});
        s_requests.compared_bytes = compared_bytes + text_bytes;
        s_requests.compared_text_at = compared_bytes;
        s_requests.compared_count = put;
    }
    g_platform_guard->buf_release(cell, g_requests_owner);
    EMBED_CALL(requests_rows_positioned, RequestsPaneCtx, .at = 0u);
    return s_requests.compared_cell != EMBED_NULL;
}

// The curl line of a request. It holds the ask, the line for an error, the cell for its JSON string, and the line over
// that cell. Also whether the curl line came
typedef struct
{
    const CliRequestsPaneCfg *ask;
    VerbaLinea *err_msg;
    char *quoted;
    VerbaLinea quoted_line;
    int curled;
} RequestsCurled;

// The curl line of the request at the ask's line of the text the document gives, as a JSON string. The read counts
// it, then writes it into a cell of its size
static void requests_curl_read(const EachTextLengthCfg *each)
{
    RequestsCurled *const curl = (RequestsCurled *)each->context;
    const CliRequestsPaneCfg *const args = curl->ask;
    char counting_bytes[REQUESTS_COUNTING];
    VerbaLinea counting = {counting_bytes, EMBED_SIZEOF(counting_bytes), 0ULL, requests_counted, EMBED_NULL, 0ULL};
    CliRequestsTextCfg text_asked = {.text = each->text,
                                     .size = each->length,
                                     .out = &counting,
                                     .err_msg = curl->err_msg,
                                     .line = args->line,
                                     .root = args->root,
                                     .path = args->path,
                                     .env = EMBED_CALL(requests_env_name, RequestsPaneCtx, .at = 0u)};
    const int counted = cli_requests_text_table.curl(&text_asked);
    const unsigned long long bytes = counting.flushed + counting.at;
    curl->quoted = counted ? g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_requests_owner) : EMBED_NULL;
    curl->quoted_line = (VerbaLinea){curl->quoted, (curl->quoted != EMBED_NULL) ? bytes + 1ULL : 0ULL, 0ULL};
    text_asked.out = &curl->quoted_line;
    curl->curled =
        (curl->quoted != EMBED_NULL) && cli_requests_text_table.curl(&text_asked) && mmgr_line_ok(&curl->quoted_line);
}

int cli_requests_pane_curl(const CliRequestsPaneCfg *args)
{
    CliRequestsPaneCfg asked = *args;
    EMBED_CALL(requests_view_taken, RequestsPaneCtx, .asked = &asked);
    args = &asked;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    RequestsCurled curl = {args, &err_msg, EMBED_NULL, {EMBED_NULL, 0ULL, 0ULL}, 0};
    if ((args->root == EMBED_NULL) || (args->path == EMBED_NULL) ||
        !EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = requests_curl_read,
                    .context = &curl))
    {
        mmgr_line_put(args->out, "");
        return 0;
    }
    char *const quoted = curl.quoted;
    const VerbaLinea quoted_line = curl.quoted_line;
    const int curled = curl.curled;
    Json read = {0};
    char json_why[ERR_MSG_MAX_LEN];
    VerbaLinea json_err = {json_why, EMBED_SIZEOF(json_why), 0ULL};
    const unsigned int root =
        curled ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &read,
                            .text = quoted, .size = quoted_line.at, .err_msg = &json_err, .owner = g_requests_owner)
               : JSON_NONE;
    unsigned long long length = 0ULL;
    const char *const characters = (root != JSON_NONE)
                                       ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                    .json_read = &read, .node = root, .length_pointer = &length)
                                       : EMBED_NULL;
    if (characters != EMBED_NULL)
    {
        (void)mmgr_line_put_n(args->out, characters, length);
    }
    else
    {
        (void)mmgr_line_put_n(args->out, why, err_msg.at);
    }
    g_platform_guard->buf_release(read.node, g_requests_owner);
    g_platform_guard->buf_release(quoted, g_requests_owner);
    return characters != EMBED_NULL;
}

int cli_requests_pane_copy(const CliRequestsPaneCfg *args)
{
    CliRequestsPaneCfg asked = *args;
    EMBED_CALL(requests_view_taken, RequestsPaneCtx, .asked = &asked);
    args = &asked;
    char counting_bytes[REQUESTS_COUNTING];
    VerbaLinea counting = {counting_bytes, EMBED_SIZEOF(counting_bytes), 0ULL, requests_counted, EMBED_NULL, 0ULL};
    if (!EMBED_CALL(cli_requests_pane.curl, CliRequestsPaneCfg, .root = args->root, .path = args->path,
                    .key = args->key, .line = args->line, .out = &counting))
    {
        return 0;
    }
    const unsigned long long bytes = counting.flushed + counting.at;
    char *const cell = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_requests_owner);
    VerbaLinea line = {cell, (cell != EMBED_NULL) ? bytes + 1ULL : 0ULL, 0ULL};
    const int curled =
        (cell != EMBED_NULL) && EMBED_CALL(cli_requests_pane.curl, CliRequestsPaneCfg, .root = args->root,
                                           .path = args->path, .key = args->key, .line = args->line, .out = &line);
    const int copied = curled && (mmgr_line_finish(&line) != 0ULL) &&
                       EMBED_CALL(size_text_internal.clipboard_text_write, SizeTextCtx, .size = line.at, .text = cell);
    g_platform_guard->buf_release(cell, g_requests_owner);
    return copied;
}

unsigned int cli_requests_pane_choices(const CliRequestsPaneCfg *args)
{
    (void)args;
    return CLI_REQUESTS_CHOICE_ENV + 1u + s_requests.env_count;
}

int cli_requests_pane_choice(const CliRequestsPaneCfg *args)
{
    if (args->at >= (CLI_REQUESTS_CHOICE_ENV + 1u + s_requests.env_count))
    {
        return 0;
    }
    CliRequestsRow *const row = args->row;
    *row = (CliRequestsRow){0};
    const int sending = s_out;
    if (args->at == CLI_REQUESTS_CHOICE_SEND)
    {
        row->text = command_line_message(sending ? "requests-pane.sending" : "requests-pane.send");
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = POOL_BYTES});
        row->inert = sending;
        return 1;
    }
    if (args->at == CLI_REQUESTS_CHOICE_CURL)
    {
        row->text = command_line_message("requests-pane.copy-as-curl");
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = POOL_BYTES});
        return 1;
    }
    const unsigned int env = args->at - CLI_REQUESTS_CHOICE_ENV;
    row->open = env == s_requests.env_chosen;
    if (env == 0u)
    {
        row->text = command_line_message("requests-pane.no-environment");
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = POOL_BYTES});
        return 1;
    }
    unsigned long long length = 0ULL;
    const char *const name =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_requests.envs,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                      .json_read = &s_requests.envs, .array = s_requests.names_node, .index = env - 1u),
                   .length_pointer = &length);
    row->text = (name != EMBED_NULL) ? name : "";
    row->text_length = (name != EMBED_NULL) ? length : 0ULL;
    return 1;
}
