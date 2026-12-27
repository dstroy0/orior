// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_panels.c: the panels over the editor and the language server of the shown view, on the window's thread. The
// hover rests on the pointer's cell, the tree first and the server after. The completion ranks the file's words at once
// and the server's items after. The signature waits on a bracket or a comma, the tree's first and the server's over it.
// Where each panel is on the screen is the window's. These carry what each panel shows
//
// This file holds the hover and the rank of the completion's items. servers_panels.c holds the rest of
// the panels.
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/text.h"
#include "../code/references.h"
#include "../editor/document_internal.h"
#include "../remote/remote_symbols.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// how long the pointer rests before the panels ask for a hover, and stays off it before the hover goes. How long the
// signature waits after a bracket or a comma; and how long the view rests before the panels tell its server where
#define CLI_PANELS_HOVER_REST_MS 380ULL
#define CLI_PANELS_HOVER_LINGER_MS 300ULL
#define CLI_PANELS_SIGNATURE_WAIT_MS 120ULL
#define CLI_PANELS_VIEW_REST_MS 250ULL
// While a worker reads the hover the panels ask for, the view thread comes back each CLI_PANELS_HOVER_TAKE_MS to take
// the answer. It stops when it takes the answer, or CLI_PANELS_HOVER_ANSWER_MS after the ask
#define CLI_PANELS_HOVER_TAKE_MS 8ULL
#define CLI_PANELS_HOVER_ANSWER_MS 1000ULL
// how long the worker of the hints waits on the tree's first reading. It then answers with what the walk read
#define CLI_PANELS_HINTS_WAIT_MS 10000ULL
// the max declarations the panels ask the tree for, and the max of them a hover shows. The bytes a word takes. The
// lines above the cursor that a signature reads, and the bytes of the state they start in. The regions around a view's
// first line that the panels tell the server of
#define CLI_PANELS_DECLARATIONS 200u
#define CLI_PANELS_HOVER_DECLARATIONS 6u
#define CLI_PANELS_WORD 256u
#define CLI_PANELS_SIGNATURE_LINES 4000ULL
#define CLI_PANELS_STATE 1024u
#define CLI_PANELS_OPENERS 64u
// what sets the parts of a hover apart
#define CLI_PANELS_HOVER_BETWEEN "\n---\n"

// the max items of the completion's list, and the bytes of its texts. The max bytes the list keeps of an item's label,
// type, detail and insert, each with its end. The max bytes of the hover's Markdown with its end
#define CLI_PANELS_ITEMS_MAX 2048u
#define CLI_PANELS_TEXT_MAX (256u << 10u)
#define CLI_PANELS_LABEL_MAX 256u
#define CLI_PANELS_TYPE_MAX 64u
#define CLI_PANELS_DETAIL_MAX 1024u
#define CLI_PANELS_INSERT_MAX 4096u
#define CLI_PANELS_HOVER_MAX (16u << 10u)
// the max bytes of a declaration's own line as the tree's search writes it, with its end
#define CLI_PANELS_LINE_MAX 1024u

// One completion item: the places in the list's text of its label and of the label in small characters. Then its type,
// what it states of itself and what it inserts. Then the bytes of each but the lowered label, and its score for the
// prefix
typedef struct
{
    unsigned int label;
    unsigned int lowered;
    unsigned int type;
    unsigned int detail;
    unsigned int insert;
    unsigned int label_length;
    unsigned int type_length;
    unsigned int detail_length;
    unsigned int insert_length;
    unsigned int score;
} PanelsItem;

// The head of the completion's list: the items, and the items the prefix answers. The row chosen and the first row
// displayed. The prefix, as typed and in small characters, with its bytes and its place. The bytes of the list's text
// in use
typedef struct
{
    unsigned int items;
    unsigned int count;
    unsigned int chosen;
    unsigned int first;
    char prefix[CLI_PANELS_WORD];
    char lowered[CLI_PANELS_WORD];
    unsigned long long prefix_length;
    unsigned long long line;
    unsigned long long from;
    unsigned long long text_used;
} PanelsListHead;

// The completion's list, in a movable cell the panels take once at its max as they begin. It has its head and the
// items. It has the items the prefix answers, in rank order, and the text of every item's bytes with their ends. The
// panels take two such cells: the list displayed, and the cell for the build of a new list. The two change places as
// the built list opens. Every read and write goes through a cell's token at the offset of what it reaches
typedef struct
{
    PanelsListHead head;
    PanelsItem item[CLI_PANELS_ITEMS_MAX];
    unsigned int ranked[CLI_PANELS_ITEMS_MAX];
    char text[CLI_PANELS_TEXT_MAX];
} PanelsCompletion;

// The panels: the pointer's cell over the editor's text. The time of the hover's ask and the time it goes, 0 for
// neither. The ask the answer is for. The hover's Markdown in the panels' own bytes, whether it shows, and the word's
// place. The list's cell, and whether a list is open in it. Whether the next frame opens a list as it places the
// cursor, and whether a key forced it open.
//
// The signature's store and whether it shows. The time of its ask, the place of the ask, and whether an ask runs. The
// cursor, and whether the text changed since the server last took it. The time the panels tell the server where the
// view rests, whether they told it, and the view's top, rows and lines then. The time of the next read of the changed
// text.
//
// The key of the view last opened in its server, and the key of the view last sent. The tree, and the editor's
// rows
typedef struct
{
    int pointer_in_text;
    unsigned long long pointer_row;
    unsigned long long pointer_column;
    unsigned long long hover_due_ms;
    unsigned long long hover_hide_ms;
    // when the view thread next takes the hover's answer, 0 where no answer comes, and the time of the hover's ask
    unsigned long long hover_take_ms;
    unsigned long long hover_asked_ms;
    unsigned long long hover_ask;
    char hover_text[CLI_PANELS_HOVER_MAX];
    int hover_displayed;
    unsigned long long hover_length;
    unsigned long long hover_line;
    unsigned long long hover_from;
    unsigned long long hover_to;
    const CarcerMovableEntry *completion;
    const CarcerMovableEntry *completion_built;
    int completion_open;
    int completion_wanted;
    int completion_forced;
    SignatureStore signature;
    int signature_displayed;
    unsigned long long signature_due_ms;
    Position signature_position;
    int signature_asking;
    Position cursor;
    int changed;
    unsigned long long view_due_ms;
    int view_sent;
    unsigned long long view_top;
    unsigned int view_rows;
    unsigned long long view_lines;
    char open_key[NAME_MAX_LEN];
    char sent_key[NAME_MAX_LEN];
    const char *root;
    unsigned int rows;
    // The hints that the window asks for, as HINTS_TYPES and HINTS_PARAMETERS set them. The time of the ask
    // once the view rests, 0 for none, and the number of the ask. Then the text's serial, the view's key and the lines
    // of the last ask. Last, whether the hints shown changed since the last step
    unsigned int hints_wanted;
    unsigned long long hints_due_ms;
    unsigned long long hints_ask;
    unsigned long long hints_serial;
    char hints_key[NAME_MAX_LEN];
    unsigned long long hints_first;
    unsigned long long hints_last;
    int hints_changed;
} Panels;

// A hover ask: the ask it answers, the word and the tree, and the word's place. The asker's line for the Markdown,
// EMBED_NULL where the asker wants none, and the bytes the call writes. Whether the tree's walk still ran as the ask
// found no declaration. The view's key and its file's tree path, whose language the answer keeps to. The first
// declaration the ask finds, where Go to Definition goes: its file, its line and the word's column on that line.
// Whether the ask found one
typedef struct
{
    unsigned long long ask;
    const char *word_text;
    const char *root;
    unsigned long long line;
    unsigned long long from;
    unsigned long long to;
    VerbaLinea *out;
    unsigned long long length;
    int reading;
    const char *key;
    char path[PATH_MAX_LEN];
    char defined[PATH_MAX_LEN];
    unsigned long long defined_line;
    unsigned long long defined_col;
    int defined_found;
} PanelsHoverAsk;
// A signature ask: the view's key and the file's tree path, the cursor's place, and whether the ask wrote a signature
// into the panels' store
typedef struct
{
    const char *key;
    const char *path;
    Position cursor;
    int found;
} PanelsSignatureAsk;
typedef struct PanelsServeJob PanelsServeJob;
typedef struct
{
    const char *key;
    const char *text;
    unsigned long long length;
    const char *lowered;
    const char *prefix;
    const char *prefix_lowered;
    const PanelsItem *item;
    const CarcerMovableEntry *list;
    const char *type;
    const char *detail;
    const char *insert;
    unsigned long long insert_length;
    VerbaLinea *out;
    ServerItems *server;
    unsigned long long line;
    unsigned long long from;
    int on_server;
    unsigned int at;
    const SignaturePanel *own;
    const SignaturePanel *panel;
    PanelsHoverAsk *hover_ask;
    unsigned long long size;
    const char *word;
    const char *path;
    PanelsListHead *head;
    unsigned long long max;
    unsigned int *length_out;
    const PanelsServeJob *job;
} PanelsCtx;

// The calls that one of the servers_panels files makes into another. The file that defines each one describes it
static void panels_hover_ring_positioned(void);
static const char *panels_viewed_key(const PanelsCtx *args);
static int panels_word_byte(const PanelsCtx *args);
static void panels_hover_hide(const PanelsCtx *args);
static void panels_completion_close(const PanelsCtx *args);
static void panels_signature_hide(const PanelsCtx *args);
static void panels_hover_answers_taken(const PanelsCtx *args);
static void panels_hover_ask(const PanelsCtx *args);
static void panels_completion_rank(const PanelsCtx *args);
static void panels_completion_scrolled(const PanelsCtx *args);
static void panels_snippet_write(const PanelsCtx *args);
static int panels_item_put(const PanelsCtx *args);
static void panels_hints_follow(const PanelsCtx *args);
static void panels_hints_ask(const PanelsCtx *args);
static void panels_hints_answers_taken(const PanelsCtx *args);
static int panels_hints_step(const PanelsCtx *args);
static void panels_hints_ended(void);

// The state that more than one of the servers_panels files reads. The file that defines each one describes it
static Panels s_cli_servers_panels;

// A hover ask on its way to a worker: the ask it answers, the word, and the view's key. Then the file's tree path and
// the word's place in the text.
typedef struct
{
    unsigned long long ask;
    char word[CLI_PANELS_WORD];
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long line;
    unsigned long long from;
    unsigned long long to;
} PanelsHoverJob;

// A hover answer for the view thread: the ask it answers, the word's place, and the bytes of Markdown after this head.
// Then whether the tree's walk still ran as the ask found no declaration.
typedef struct
{
    unsigned long long ask;
    unsigned long long line;
    unsigned long long from;
    unsigned long long to;
    unsigned long long length;
    int reading;
} PanelsHoverLanded;

// The hover answers on their way from the workers to the view thread: a ticket ring of movable cells, each an answer.
// The workers take tickets and push, and the view thread pops in order. The ring's turnstiles, and its entries in the
// hover's part of the rings block. On the view thread only: the next ticket to pop. The view thread pops each ticket in
// turn, and thus a worker pushes each ticket that it takes. A worker that finds no free entry sleeps on the wake until
// the view thread lets an entry go
static EmbedTurnstiles s_hover_turnstiles;
static EmbedTicketRing s_hover_ring;
static embed_atomic_u32 s_hover_ticket;
static Wake s_hover_wake = WAKE_INIT;
static embed_u32 s_hover_taken;
static int s_hover_ring_positioned;

// On the view thread: the hover answers' ring put over its part of the rings block, once. That comes before the first
// take or the first ask, with no answer on it.
static void panels_hover_ring_positioned(void)
{
    if (s_hover_ring_positioned)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = &s_hover_turnstiles, .val = 0, .bytes = EMBED_SIZEOF(s_hover_turnstiles)});
    EmbedTicketRingSlot *const slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_HOVER_ANSWERS);
    memor.set(&(MemoriaCfg){.dst = slots, .val = 0, .bytes = PANELS_HOVER_RING_BYTES});
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &s_hover_ring, slots, PANELS_HOVER_RING_SHIFT);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_hover_ticket, .value = 0u);
    s_hover_taken = 0u;
    s_hover_ring_positioned = 1;
}

// the max lines above the pointer's a parameter or a local is sought in, and the lines read at once
#define CLI_PANELS_LOCAL_LINES 512ULL
#define CLI_PANELS_LOCAL_CHUNK 64ULL

// the column, in UTF-16 units, where `word` first stands in `size` bytes of `text`, 0 where it does not
EMBED_INLINE unsigned long long panels_word_col(const PanelsCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->word, .cap = CLI_PANELS_WORD});
    // A declaration has a name with bytes: a definition refuses an empty name, and a word has a byte at the least.
    // Thus the length is never 0
    for (unsigned long long at = 0ULL;
         (length != 0ULL) && (at + length <= args->size); // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
         at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = args->word, .bytes = (embed_word)length}) == 0)
        {
            return EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->text, .size = at);
        }
    }
    return 0ULL;
}

// the first declaration found kept as the one Go to Definition goes to: its file, its line and the word's column on
// the line `text`, `size` bytes
EMBED_INLINE void panels_defined(const PanelsCtx *args)
{
    if (args->hover_ask->defined_found)
    {
        return;
    }
    VerbaLinea defined = {args->hover_ask->defined, EMBED_SIZEOF(args->hover_ask->defined), 0ULL};
    mmgr_line_put(&defined, args->path);
    args->hover_ask->defined_found = mmgr_line_finish(&defined) != 0ULL;
    args->hover_ask->defined_line = args->line;
    args->hover_ask->defined_col = EMBED_CALL(panels_word_col, PanelsCtx, .text = args->text, .size = args->size,
                                              .word = args->hover_ask->word_text);
}

// the key of the view displayed, else EMBED_NULL
static const char *panels_viewed_key(const PanelsCtx *args)
{
    (void)args;
    const int displayed = editor_view_displayed();
    // a view's place is not negative past the test; the call copies the key into the panels' own buffer
    static char s_viewed_key[NAME_MAX_LEN];
    return ((displayed >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = s_viewed_key}))
               ? s_viewed_key
               : EMBED_NULL;
}

// a byte a word holds
static int panels_word_byte(const PanelsCtx *args)
{
    const unsigned char value = (unsigned char)args->text[0];
    // Explicit cast reads the byte as its code point
    return ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)value}) ||
           (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)value})) || (value == '_') ||
           (value == '$') || (value >= 0x80u);
}

// the hover gone, and its timer to go with it
static void panels_hover_hide(const PanelsCtx *args)
{
    (void)args;
    s_cli_servers_panels.hover_displayed = 0;
    s_cli_servers_panels.hover_length = 0ULL;
    s_cli_servers_panels.hover_hide_ms = 0ULL;
    s_cli_servers_panels.hover_take_ms = 0ULL;
}

// the list closed, and nothing forced open; its cell is for the next
static void panels_completion_close(const PanelsCtx *args)
{
    (void)args;
    s_cli_servers_panels.completion_forced = 0;
    s_cli_servers_panels.completion_open = 0;
}

// the signature gone, a wait for one with it
static void panels_signature_hide(const PanelsCtx *args)
{
    (void)args;
    s_cli_servers_panels.signature_displayed = 0;
    s_cli_servers_panels.signature_due_ms = 0ULL;
}

void servers_panels_hide(void)
{
    EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
    EMBED_CALL(panels_signature_hide, PanelsCtx, .at = 0u);
    s_cli_servers_panels.hover_due_ms = 0ULL;
    s_cli_servers_panels.hover_ask += 1ULL;
    s_cli_servers_panels.completion_wanted = 0;
}

// whether the pointer is on the hover's word, a unit either side
EMBED_INLINE int panels_pointer_on_word(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    // The pointer is in the text only where a view was shown as it moved, and the view thread alone changes the view.
    // Thus a pointer in the text finds a key
    return s_cli_servers_panels.pointer_in_text && s_cli_servers_panels.hover_displayed &&
           (key != EMBED_NULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
           EMBED_CALL(view_row.position_at, ViewRowCfg, .key = key, .row = s_cli_servers_panels.pointer_row,
                      .column = s_cli_servers_panels.pointer_column, .line = &line, .col = &col) &&
           (line == s_cli_servers_panels.hover_line) && ((col + 1ULL) >= s_cli_servers_panels.hover_from) &&
           (col <= s_cli_servers_panels.hover_to);
}

void servers_panels_pointer(const ServersPanelsPointerCfg *args)
{
    const unsigned long long now_ms = clock_milliseconds();
    const int in_text = args->in_text && (EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u) != EMBED_NULL);
    const int moved = !s_cli_servers_panels.pointer_in_text || (args->row != s_cli_servers_panels.pointer_row) ||
                      (args->column != s_cli_servers_panels.pointer_column);
    if (in_text)
    {
        if (moved)
        {
            s_cli_servers_panels.hover_due_ms = now_ms + CLI_PANELS_HOVER_REST_MS;
        }
        else
        {
            s_cli_servers_panels.hover_due_ms = s_cli_servers_panels.hover_due_ms;
        }
    }
    else
    {
        s_cli_servers_panels.hover_due_ms = 0ULL;
    }
    s_cli_servers_panels.hover_ask += (moved || !in_text) ? 1ULL : 0ULL;
    s_cli_servers_panels.pointer_in_text = in_text;
    s_cli_servers_panels.pointer_row = in_text ? args->row : s_cli_servers_panels.pointer_row;
    s_cli_servers_panels.pointer_column = in_text ? args->column : s_cli_servers_panels.pointer_column;
    if (!s_cli_servers_panels.hover_displayed)
    {
        return;
    }
    if (args->on_hover || EMBED_CALL(panels_pointer_on_word, PanelsCtx, .at = 0u))
    {
        s_cli_servers_panels.hover_hide_ms = 0ULL;
    }
    else if (s_cli_servers_panels.hover_hide_ms == 0ULL)
    {
        s_cli_servers_panels.hover_hide_ms = now_ms + CLI_PANELS_HOVER_LINGER_MS;
    }
}

// a declaration of the hover's word written: its own line `text` as code, then its `type` and place, `path` and `line`
EMBED_INLINE void panels_declaration_write(const PanelsCtx *args)
{
    if (args->text[0] != '\0')
    {
        mmgr_line_put(args->out, "```\n");
        mmgr_line_put(args->out, args->text);
        mmgr_line_put(args->out, "\n```\n\n");
    }
    mmgr_line_put(args->out, args->type);
    mmgr_line_put(args->out, " `");
    mmgr_line_put(args->out, args->path);
    mmgr_line_ch(args->out, ':');
    mmgr_line_decimal(args->out, args->line + 1ULL, 1u);
    mmgr_line_ch(args->out, '`');
}

// The hover's word as a parameter or a local of the function the pointer is in, off the runs the walk saved. The call
// reads the lines above the pointer's upward, to the line the grammar marks identifier.declaration.function. It reads
// that line's own parameters too. The topmost run named identifier.parameter or identifier.local with the word as its
// text is the declaration. The walk gives every later use of a declared name the same name.
//
// The call writes the declaration's line as the tree writes its lines, with its type and place. 1, or 0 where it finds
// none
EMBED_INLINE int panels_hover_local_run(const PanelsCtx *args)
{
    PanelsHoverAsk *const ask = args->hover_ask;
    if (EMBED_CALL(document_names.count, DocumentNamesCfg, .key = ask->key) == 0u)
    {
        return 0;
    }
    const unsigned int parameter =
        EMBED_CALL(document_names.place, DocumentNamesCfg, .key = ask->key, .text = "identifier.parameter");
    const unsigned int local =
        EMBED_CALL(document_names.place, DocumentNamesCfg, .key = ask->key, .text = "identifier.local");
    const unsigned int head =
        EMBED_CALL(document_names.place, DocumentNamesCfg, .key = ask->key, .text = "identifier.declaration.function");
    const unsigned long long low = (ask->line > CLI_PANELS_LOCAL_LINES) ? (ask->line - CLI_PANELS_LOCAL_LINES) : 0ULL;
    unsigned long long end = ask->line + 1ULL;
    unsigned long long found_line = 0ULL;
    const char *type = EMBED_NULL;
    int ended = 0;
    while (!ended && (end > low))
    {
        const unsigned long long first = ((end - low) > CLI_PANELS_LOCAL_CHUNK) ? (end - CLI_PANELS_LOCAL_CHUNK) : low;
        unsigned long long number[CLI_PANELS_LOCAL_CHUNK];
        const unsigned long long count = end - first;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            number[at] = first + at;
        }
        if (!EMBED_CALL(document_runs.runs_walk, DocumentRunsCfg, .key = ask->key, .number = number, .count = count,
                        .mirrored = 0))
        {
            break;
        }
        for (unsigned long long at = count; (at > 0ULL) && !ended; at -= 1ULL)
        {
            const unsigned long long line = first + at - 1ULL;
            const unsigned int runs = EMBED_CALL(document_line_run_table.count, DocumentLineRunCfg, .key = ask->key,
                                                 .line = line, .mirrored = 0);
            unsigned long long units_count = 0ULL;
            (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = ask->key, .line = line,
                             .count = &units_count);
            for (unsigned int run = 0u; run < runs; run += 1u)
            {
                unsigned int name = 0u;
                unsigned int bounds[2] = {0u, 0u};
                (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = ask->key, .line = line,
                                 .mirrored = 0, .run = run, .column = &bounds[0], .name = &name);
                ended = ended || ((name == head) && (line < ask->line));
                const int is_parameter = name == parameter;
                if (!is_parameter && (name != local))
                {
                    continue;
                }
                if ((run + 1u) < runs)
                {
                    (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = ask->key, .line = line,
                                     .mirrored = 0, .run = run + 1u, .column = &bounds[1]);
                }
                const unsigned long long from = bounds[0];
                const unsigned long long to = ((run + 1u) < runs) ? bounds[1] : units_count;
                // a run longer than the word's bytes is not the word, as each unit is a byte of it at the least
                if ((to > units_count) || (from >= to) || ((to - from) >= CLI_PANELS_WORD))
                {
                    continue;
                }
                // the run's units read into this call's own array, from the run's first unit on
                unsigned short units[CLI_PANELS_WORD];
                unsigned long long whole = 0ULL;
                (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = ask->key, .line = line,
                                 .count = &whole, .dst = units, .capacity = to - from, .from = from);
                char text[CLI_PANELS_WORD];
                VerbaLinea out = {text, EMBED_SIZEOF(text), 0ULL};
                EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &out, .units = units,
                           .count = to - from);
                if ((mmgr_line_finish(&out) != 0ULL) &&
                    cellul.eq(&(CatenaFinitaCfg){.src = text, .other = ask->word_text, .cap = EMBED_SIZEOF(text)}))
                {
                    type = is_parameter ? "parameter" : "local";
                    found_line = line;
                }
            }
        }
        end = first;
    }
    if (type == EMBED_NULL)
    {
        return 0;
    }
    char line_text[CLI_PANELS_LINE_MAX];
    VerbaLinea read = {line_text, EMBED_SIZEOF(line_text), 0ULL};
    if (!EMBED_CALL(document_key.lines_read, DocumentKeyCfg, .key = ask->key, .first = found_line, .last = found_line,
                    .state = EMBED_NULL, .capacity = 0ULL, .out = &read))
    {
        return 0;
    }
    const unsigned long long size = read.at;
    const unsigned long long start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = line_text,
                                                .at = 0ULL, .size = size, .set = " \t");
    EMBED_CALL(panels_defined, PanelsCtx, .hover_ask = ask, .path = ask->path, .line = found_line, .text = line_text,
               .size = size);
    // the Markdown written into the asker's line, where it gives one; a line it does not hold goes back to as it was
    VerbaLinea *const out = ask->out;
    const embed_word begun = (out != EMBED_NULL) ? out->at : 0u;
    if (out != EMBED_NULL)
    {
        mmgr_line_put(out, "```\n");
        mmgr_line_put_n(out, line_text + start, size - start);
        mmgr_line_put(out, "\n```\n\n");
        EMBED_CALL(panels_declaration_write, PanelsCtx, .text = "", .type = type, .path = ask->path, .line = found_line,
                   .out = out);
    }
    // A hover's line holds CLI_PANELS_HOVER_MAX bytes, and a declaration's line and place fit in far fewer. Thus the
    // Markdown always fits
    if ((out != EMBED_NULL) && !mmgr_line_ok(out)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {                                              // GCOVR_EXCL_START
        out->at = begun;
        return 0;
    } // GCOVR_EXCL_STOP
    ask->length = (out != EMBED_NULL) ? (out->at - begun) : 0ULL;
    return 1;
}

// A hover's read of the tree's declarations: the ask, the hovered file's language, and whether the tree knows it. Then
// the line the Markdown goes after, and how many parts it wrote
typedef struct
{
    PanelsHoverAsk *ask;
    char wanted[NAME_MAX_LEN];
    int known;
    VerbaLinea *out;
    unsigned int parts;
} PanelsHoverFound;

// one declaration the tree finds, where its name is the word and its file opens in the hovered file's language. The
// call keeps its line as the definition and writes it into the asker's line as Markdown
static void panels_hover_found(const EachFoundCfg *args)
{
    PanelsHoverFound *const found = (PanelsHoverFound *)args->context;
    PanelsHoverAsk *const ask = found->ask;
    if (found->parts >= CLI_PANELS_HOVER_DECLARATIONS)
    {
        return;
    }
    char id[NAME_MAX_LEN];
    const int same =
        !found->known ||
        (EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->path, .id_out = id) &&
         cellul.eq(&(CatenaFinitaCfg){.src = id, .other = found->wanted, .cap = EMBED_SIZEOF(id)}));
    if (!same || (args->name_length >= CLI_PANELS_WORD) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = ask->word_text, .cap = CLI_PANELS_WORD}))
    {
        return;
    }
    // the declaration's own line cut to the hover's max
    char text[CLI_PANELS_LINE_MAX];
    const unsigned long long text_length =
        (args->text_length < (EMBED_SIZEOF(text) - 1ULL)) ? args->text_length : (EMBED_SIZEOF(text) - 1ULL);
    memor.cpy(&(MemoriaCfg){.dst = text, .src = args->text, .bytes = text_length});
    text[text_length] = '\0';
    EMBED_CALL(panels_defined, PanelsCtx, .hover_ask = ask, .path = args->path, .line = args->line, .text = text,
               .size = text_length);
    if (found->out != EMBED_NULL)
    {
        mmgr_line_put(found->out, (found->parts > 0u) ? CLI_PANELS_HOVER_BETWEEN : "");
        EMBED_CALL(panels_declaration_write, PanelsCtx, .text = text, .type = args->type, .path = args->path,
                   .line = args->line, .out = found->out);
    }
    found->parts += 1u;
}

// the tree's declarations of the word as Markdown in a cell sized to them. Only files that open in the hovered file's
// language plugin give declarations
static void panels_hover_tree_run(void *context)
{
    PanelsHoverAsk *const ask = (PanelsHoverAsk *)context;
    if (EMBED_CALL(panels_hover_local_run, PanelsCtx, .hover_ask = ask))
    {
        return;
    }
    // In the remote mode the far imp walks its own tree, and the declarations come from it
    const int remote = command_line_remote();
    if (!remote)
    {
        EMBED_CALL(symbols_root.tree_walk, SymbolsRootCfg, .root = ask->root);
    }
    PanelsHoverFound found = {ask, {0}, 0, ask->out, 0u};
    found.known = EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = ask->path,
                             .id_out = found.wanted);
    // the Markdown written into the asker's line, where it gives one
    VerbaLinea *const out = ask->out;
    const embed_word begun = (out != EMBED_NULL) ? out->at : 0u;
    const SymbolsQueryMaxCfg query = {
        .query = ask->word_text, .max = CLI_PANELS_DECLARATIONS, .each = panels_hover_found, .context = &found};
    ask->reading = remote
                       ? cli_remote_symbols_declarations(&query)
                       : EMBED_CALL(symbols_query_max.tree_declarations_each, SymbolsQueryMaxCfg, .query = query.query,
                                    .max = query.max, .each = query.each, .context = query.context);
    const unsigned int parts = found.parts;
    if (out == EMBED_NULL)
    {
        return;
    }
    // CLI_PANELS_HOVER_DECLARATIONS declarations, each a line of CLI_PANELS_LINE_MAX bytes at most with its place, fit
    // in a hover's CLI_PANELS_HOVER_MAX bytes. Thus only a hover of no part goes back
    if ((parts == 0u) || !mmgr_line_ok(out)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        out->at = begun;
    }
    ask->length = out->at - begun;
}

// A worker reads the hover's declarations from the tree. The answer goes into a movable cell of its own. The worker
// pushes the cell's entry on the answers' ring under a ticket of its own. A cell without a free ring entry waits for
// one. The view thread takes it as it next steps.
static void panels_hover_job(const ServersJobCfg *args)
{
    if (args->size < EMBED_SIZEOF(PanelsHoverJob))
    {
        return;
    }
    // the call reads the job's bytes where the jobs ring hands them, for as long as it runs
    const PanelsHoverJob *const job = (const PanelsHoverJob *)args->job;
    // the Markdown goes into this call's own array, no larger than the hover the view thread shows
    char text[CLI_PANELS_HOVER_MAX];
    VerbaLinea written = mmgr_line_over(text, EMBED_SIZEOF(text));
    PanelsHoverAsk asked = {
        job->ask, job->word, s_cli_servers_panels.root, job->line, job->from, job->to, &written, 0ULL, 0, job->key, ""};
    VerbaLinea path = {asked.path, EMBED_SIZEOF(asked.path), 0ULL};
    mmgr_line_put(&path, job->path);
    (void)mmgr_line_finish(&path);
    panels_hover_tree_run(&asked);
    const PanelsHoverLanded head = {job->ask, job->line, job->from, job->to, asked.length, asked.reading};
    const CarcerMovableEntry *const landed =
        g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(head) + asked.length, g_servers_owner);
    if (landed != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = landed, .src = &head, .bytes = EMBED_SIZEOF(head)});
        if (asked.length != 0ULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = landed, .offset = EMBED_SIZEOF(head), .src = text, .bytes = asked.length});
        }
    }
    if (landed == EMBED_NULL)
    {
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_hover_ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the cell's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)landed;
    // the entry of the ticket a lap back comes free first. That keeps every live ticket within one lap of the ring, as
    // the ring's proofs need. The view thread's release wakes the wait
    for (;;)
    {
        const unsigned int woken = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_hover_wake);
        if (ticket_order_room(&s_hover_ring, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_hover_wake, .seen = woken);
    }
    embed_word seen = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_hover_turnstiles, address,
                     &s_hover_ring, stamp, &seen);
    // Explicit cast carries the entry, read only, as the ring's job
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_hover_turnstiles, address,
                     &s_hover_ring, stamp, (void *)(embed_word)landed, &seen);
}

// On the view thread: the call pops every answer on the ring in the order of its ticket. An answer to the ask that
// still runs is the hover. The call copies its Markdown into the hover's own bytes and cuts it to them. The call drops
// an answer to an ask the pointer left. For a word the tree's walk did not reach yet, it asks again after the rest.
//
// It does that while the pointer stays on the word. Each cell goes back, and its ring entry comes free.
static void panels_hover_answers_taken(const PanelsCtx *args)
{
    (void)args;
    panels_hover_ring_positioned();
    // Explicit cast carries the ring's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_hover_ring;
    embed_word stamp = 0u;
    while (ticket_order_pushed(&s_hover_ring, s_hover_taken, &stamp))
    {
        void *job = EMBED_NULL;
        embed_u64 seen = 0u;
        // the entry carries its push, and the view thread alone pops. Thus the pop of a pushed entry takes it
        if (/* GCOVR_EXCL_BR_WITHOUT_HIT: 1/2 */ !EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg,
                                                             &s_hover_turnstiles, address, &s_hover_ring, stamp, &job,
                                                             &seen))
        {
            break; // GCOVR_EXCL_LINE
        }
        const CarcerMovableEntry *const landed = job;
        PanelsHoverLanded head;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = landed, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        if (head.ask == s_cli_servers_panels.hover_ask)
        {
            // the hide also stops the takes: the answer asked for is here
            EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
            // a worker's answer is the Markdown of its own array of CLI_PANELS_HOVER_MAX bytes, which it never fills
            const unsigned long long retained =
                /* GCOVR_EXCL_BR_WITHOUT_HIT: 1/2 */ (head.length < CLI_PANELS_HOVER_MAX) ? head.length
                                                                                          : CLI_PANELS_HOVER_MAX - 1ULL;
            if (retained != 0ULL)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = landed,
                                                                             .offset = EMBED_SIZEOF(head),
                                                                             .dst = s_cli_servers_panels.hover_text,
                                                                             .bytes = retained});
                s_cli_servers_panels.hover_text[retained] = '\0';
                s_cli_servers_panels.hover_length = retained;
                s_cli_servers_panels.hover_displayed = 1;
            }
            s_cli_servers_panels.hover_line = head.line;
            s_cli_servers_panels.hover_from = head.from;
            s_cli_servers_panels.hover_to = head.to;
            if ((retained == 0ULL) && head.reading)
            {
                s_cli_servers_panels.hover_due_ms = clock_milliseconds() + CLI_PANELS_HOVER_REST_MS;
            }
        }
        (void)g_platform_guard->movable_buf_release(landed, g_servers_owner);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_hover_turnstiles,
                         &s_hover_ring, stamp, &seen);
        s_hover_taken += 1u;
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_hover_wake);
    }
}

int cli_references_definition(const CliReferencesPlaceCfg *args)
{
    if ((args->root == EMBED_NULL) || (args->name == EMBED_NULL) || (args->name[0] == '\0'))
    {
        return 0;
    }
    PanelsHoverAsk asked = {0ULL, args->name, args->root, args->line, 0ULL, 0ULL, EMBED_NULL, 0ULL, 0, args->key, ""};
    VerbaLinea path = {asked.path, EMBED_SIZEOF(asked.path), 0ULL};
    mmgr_line_put(&path, args->path);
    (void)mmgr_line_finish(&path);
    panels_hover_tree_run(&asked);
    // The view thread does not wait for the tree's first reading. Where that reading ended after the search, the call
    // searches again
    if (!asked.defined_found && asked.reading)
    {
        if (tree_unwalked())
        {
            return -1;
        }
        asked.reading = 0;
        panels_hover_tree_run(&asked);
    }
    if (!asked.defined_found)
    {
        return 0;
    }
    VerbaLinea out = {args->path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&out, asked.defined);
    (void)mmgr_line_finish(&out);
    *args->line_out = asked.defined_line;
    *args->col_out = asked.defined_col;
    return 1;
}

// The hover asked for at the column `from` of the line `line` of the view under `key`. A place with no word lets the
// hover displayed go. The tree's read of the word goes to a worker, and the view thread goes on
EMBED_INLINE void panels_hover_ask_at(const PanelsCtx *args)
{
    const char *const key = args->key;
    const unsigned long long line = args->line;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char word_text[CLI_PANELS_WORD];
    if ((s_cli_servers_panels.root == EMBED_NULL) ||
        !EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = key, .line_value = line, .col_value = args->from,
                    .from = &from, .to = &to, .word_text = word_text, .capacity = EMBED_SIZEOF(word_text)))
    {
        EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
        return;
    }
    PanelsHoverJob job = {s_cli_servers_panels.hover_ask, "", "", "", line, from, to};
    VerbaLinea word = {job.word, EMBED_SIZEOF(job.word), 0ULL};
    mmgr_line_put(&word, word_text);
    (void)mmgr_line_finish(&word);
    VerbaLinea viewed = {job.key, EMBED_SIZEOF(job.key), 0ULL};
    mmgr_line_put(&viewed, key);
    (void)mmgr_line_finish(&viewed);
    if (!EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = job.path))
    {
        job.path[0] = '\0';
    }
    // The view thread comes back on its own deadline to take the answer. The worker pushes it on the ring and wakes
    // nothing
    const unsigned long long now_ms = clock_milliseconds();
    if (EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = panels_hover_job, .job = &job,
                   .size = EMBED_SIZEOF(job)))
    {
        s_cli_servers_panels.hover_asked_ms = now_ms;
        s_cli_servers_panels.hover_take_ms = now_ms + CLI_PANELS_HOVER_TAKE_MS;
    }
}

// The hover asked for at the pointer's cell. A pointer at rest on the word displayed does not ask again. A place with
// no word lets the hover displayed go, unless the pointer is on it
static void panels_hover_ask(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if ((key == EMBED_NULL) || (s_cli_servers_panels.root == EMBED_NULL) ||
        EMBED_CALL(panels_pointer_on_word, PanelsCtx, .at = 0u))
    {
        return;
    }
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    if (!EMBED_CALL(view_row.position_at, ViewRowCfg, .key = key, .row = s_cli_servers_panels.pointer_row,
                    .column = s_cli_servers_panels.pointer_column, .line = &line, .col = &col))
    {
        EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
        return;
    }
    EMBED_CALL(panels_hover_ask_at, PanelsCtx, .key = key, .line = line, .from = col);
}

void servers_panels_caret_hover(void)
{
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    Position cursor;
    if ((key != EMBED_NULL) && EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor))
    {
        EMBED_CALL(panels_hover_ask_at, PanelsCtx, .key = key, .line = cursor.line, .from = cursor.col);
    }
}

// the item's score for the prefix. 5 where its label starts with it, and 4 where it starts with it in any case. 3 where
// it has it inside in any case. 2 where it has its characters in order in any case. 1 for no prefix, 0 for no answer.
// The caller reads the item's label into `text` and its lowered label into `lowered`
EMBED_INLINE unsigned int panels_item_score(const PanelsCtx *args)
{
    const PanelsItem *const item = args->item;
    const char *const label = args->text;
    const char *const lowered = args->lowered;
    const unsigned long long want = args->length;
    if (want == 0ULL)
    {
        return 1u;
    }
    if (want > item->label_length)
    {
        return 0u;
    }
    if (memor.cmp(&(MemoriaCfg){.src = label, .other = args->prefix, .bytes = want}) == 0)
    {
        return 5u;
    }
    if (memor.cmp(&(MemoriaCfg){.src = lowered, .other = args->prefix_lowered, .bytes = want}) == 0)
    {
        return 4u;
    }
    char first[2] = {args->prefix_lowered[0], '\0'};
    const unsigned long long last = item->label_length - want + 1ULL;
    for (unsigned long long start = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = lowered,
                                               .at = 0ULL, .size = last, .set = first);
         start < last; start = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = lowered,
                                          .at = start + 1ULL, .size = last, .set = first))
    {
        if (memor.cmp(&(MemoriaCfg){.src = lowered + start, .other = args->prefix_lowered, .bytes = want}) == 0)
        {
            return 3u;
        }
    }
    unsigned long long at = 0ULL;
    for (unsigned long long character = 0ULL; character < want; character += 1ULL)
    {
        first[0] = args->prefix_lowered[character];
        at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = lowered, .at = at,
                        .size = item->label_length, .set = first);
        if (at >= item->label_length)
        {
            return 0u;
        }
        at += 1ULL;
    }
    return 2u;
}

// the list's cell with the items in rank, which the order reads as it compares two
static const CarcerMovableEntry *s_ranking;

// two items in rank order: the higher score first, then the shorter label, then the labels' bytes. The order reads each
// item out of the cell at its place
static int panels_item_order(const void *one, const void *other)
{
    PanelsItem first;
    PanelsItem second;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_ranking,
                            .offset = EMBED_OFFSETOF(PanelsCompletion, item) +
                                      ((unsigned long long)*(const unsigned int *)one * EMBED_SIZEOF(first)),
                            .dst = &first,
                            .bytes = EMBED_SIZEOF(first)});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_ranking,
                            .offset = EMBED_OFFSETOF(PanelsCompletion, item) +
                                      ((unsigned long long)*(const unsigned int *)other * EMBED_SIZEOF(second)),
                            .dst = &second,
                            .bytes = EMBED_SIZEOF(second)});
    if (first.score != second.score)
    {
        return (first.score > second.score) ? -1 : 1;
    }
    if (first.label_length != second.label_length)
    {
        return (first.label_length < second.label_length) ? -1 : 1;
    }
    const embed_iword order = g_platform_guard->movable_buf_compare(
        &(CarcerMovableCfg){.cell = s_ranking,
                            .other_cell = s_ranking,
                            .offset = EMBED_OFFSETOF(PanelsCompletion, text) + first.label,
                            .other_offset = EMBED_OFFSETOF(PanelsCompletion, text) + second.label,
                            .bytes = first.label_length});
    if (order == 0)
    {
        return 0;
    }
    return (order < 0) ? -1 : 1;
}

// The items the prefix answers ranked in the list's cell `list`. The row chosen stays on its item where the list still
// displays that item. The call reads each item, its label and its lowered label out of the cell, and writes its score
// back. It sorts the ranked places in its own array and writes them back whole
static void panels_completion_rank(const PanelsCtx *args)
{
    const CarcerMovableEntry *const list = args->list;
    PanelsListHead head;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = list, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    unsigned int ranked[CLI_PANELS_ITEMS_MAX];
    unsigned int saved = head.items;
    if (head.count > 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, ranked) +
                                          ((unsigned long long)head.chosen * EMBED_SIZEOF(saved)),
                                .dst = &saved,
                                .bytes = EMBED_SIZEOF(saved)});
    }
    head.count = 0u;
    for (unsigned int at = 0u; at < head.items; at += 1u)
    {
        const unsigned long long item_at =
            EMBED_OFFSETOF(PanelsCompletion, item) + ((unsigned long long)at * EMBED_SIZEOF(PanelsItem));
        PanelsItem item;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list, .offset = item_at, .dst = &item, .bytes = EMBED_SIZEOF(item)});
        char label[CLI_PANELS_LABEL_MAX];
        char lowered[CLI_PANELS_LABEL_MAX];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + item.label,
                                .dst = label,
                                .bytes = item.label_length});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + item.lowered,
                                .dst = lowered,
                                .bytes = item.label_length});
        item.score = EMBED_CALL(panels_item_score, PanelsCtx, .item = &item, .text = label, .lowered = lowered,
                                .length = head.prefix_length, .prefix = head.prefix, .prefix_lowered = head.lowered);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = list,
                                .offset = item_at + EMBED_OFFSETOF(PanelsItem, score),
                                .src = &item.score,
                                .bytes = EMBED_SIZEOF(item.score)});
        if (item.score > 0u)
        {
            ranked[head.count] = at;
            head.count += 1u;
        }
    }
    s_ranking = list;
    EMBED_CALL(sort_records, SortRecordsCfg, .base = ranked, .count = head.count, .size = EMBED_SIZEOF(ranked[0]),
               .order = panels_item_order);
    s_ranking = EMBED_NULL;
    head.chosen = 0u;
    for (unsigned int at = 0u; at < head.count; at += 1u)
    {
        if (ranked[at] == saved)
        {
            head.chosen = at;
        }
    }
    if (head.count != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = list,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, ranked),
                                .src = ranked,
                                .bytes = head.count * EMBED_SIZEOF(ranked[0])});
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = list, .src = &head, .bytes = EMBED_SIZEOF(head)});
}

// the first row displayed moved as far as it must to show the row chosen
static void panels_completion_scrolled(const PanelsCtx *args)
{
    if (args->head->chosen < args->head->first)
    {
        args->head->first = args->head->chosen;
    }
    else if (args->head->chosen >= (args->head->first + COMPLETION_ROWS))
    {
        args->head->first = args->head->chosen - COMPLETION_ROWS + 1u;
    }
    const unsigned int max = (args->head->count > COMPLETION_ROWS) ? (args->head->count - COMPLETION_ROWS) : 0u;
    args->head->first = (args->head->first > max) ? max : args->head->first;
}

// the placeholder of a tab stop, from `from` in `length` bytes of `text`, written to `out` up to the brace that closes
// the stop. Each stop inside it becomes its own placeholder, and an escaped byte goes as itself. The call gives the
// place past that brace, or the text's end
EMBED_INLINE unsigned long long panels_placeholder_write(const PanelsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    VerbaLinea *const out = args->out;
    unsigned long long each = args->from;
    unsigned long long depth = 1ULL;
    while ((each < length) && (depth > 0ULL))
    {
        const unsigned long long inner = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                    .at = each, .size = length, .set = "\\$}");
        mmgr_line_put_n(out, text + each, inner - each);
        each = inner;
        if (each >= length)
        {
            return each;
        }
        if ((text[each] == '\\') && ((each + 1ULL) < length))
        {
            mmgr_line_ch(out, text[each + 1ULL]);
            each += 2ULL;
        }
        else if ((text[each] == '$') && ((each + 1ULL) < length) && (text[each + 1ULL] == '{'))
        {
            depth += 1ULL;
            each = EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = text, .at = each + 2ULL,
                              .size = length, .classes = TEXT_DIGITS, .set = "");
            each += ((each < length) && (text[each] == ':')) ? 1ULL : 0ULL;
        }
        else if (text[each] == '}')
        {
            depth -= 1ULL;
            each += 1ULL;
        }
        else
        {
            mmgr_line_ch(out, text[each]);
            each += 1ULL;
        }
    }
    return each;
}

// the tab stop whose `$` is just before `from` in `length` bytes of `text`, written to `out` as the text it inserts.
// `$n` and `${n}` give nothing, `${n:text}` gives its placeholder, and `${n|a,b|}` gives its first choice. The call
// gives the place past it
EMBED_INLINE unsigned long long panels_stop_write(const PanelsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    unsigned long long each = args->from;
    if ((each < length) && (text[each] != '{'))
    {
        return EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = text, .at = each,
                          .size = length, .classes = TEXT_DIGITS, .set = "");
    }
    each += (each < length) ? 1ULL : 0ULL;
    each = EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = text, .at = each, .size = length,
                      .classes = TEXT_DIGITS, .set = "");
    if ((each < length) && (text[each] == ':'))
    {
        return EMBED_CALL(panels_placeholder_write, PanelsCtx, .text = text, .length = length, .out = args->out,
                          .from = each + 1ULL);
    }
    if ((each < length) && (text[each] == '|'))
    {
        each += 1ULL;
        const unsigned long long stop = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                   .at = each, .size = length, .set = ",|");
        mmgr_line_put_n(args->out, text + each, stop - each);
        each = stop;
    }
    each = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = each, .size = length,
                      .set = "}");
    return each + ((each < length) ? 1ULL : 0ULL);
}

// `length` bytes of a snippet `text` written as the text it inserts. A tab stop with a placeholder, `${n:text}`, gives
// its placeholder, and so do the stops inside it. A stop with choices, `${n|a,b|}`, gives its first choice. A bare
// stop,
// `$n` or `${n}`, gives nothing, and an escaped byte gives itself
static void panels_snippet_write(const PanelsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    VerbaLinea *const out = args->out;
    unsigned long long each = 0ULL;
    while (each < length)
    {
        const unsigned long long plain = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                    .at = each, .size = length, .set = "\\$");
        mmgr_line_put_n(out, text + each, plain - each);
        each = plain;
        if ((each < length) && (text[each] == '\\'))
        {
            const unsigned long long escaped = (each + 1ULL < length) ? (each + 1ULL) : each;
            mmgr_line_ch(out, text[escaped]);
            each = escaped + 1ULL;
        }
        else if (each < length)
        {
            each = EMBED_CALL(panels_stop_write, PanelsCtx, .text = text, .length = length, .out = out,
                              .from = each + 1ULL);
        }
    }
}

// `length` bytes of `text` copied into the list's text after its bytes in use, cut to `max` with their end. The call
// gives the copy's place in the text, and its bytes into `length_out`. CLI_PANELS_TEXT_MAX where the text has no room
static unsigned int panels_text_put(const PanelsCtx *args)
{
    PanelsListHead *const head = args->head;
    const unsigned long long retained = (args->length < args->max) ? args->length : args->max - 1ULL;
    if (head->text_used + retained + 1ULL > CLI_PANELS_TEXT_MAX)
    {
        *args->length_out = 0u;
        return CLI_PANELS_TEXT_MAX;
    }
    // the text in use is below CLI_PANELS_TEXT_MAX, inside an unsigned int, as is a text cut to its max
    const unsigned int at = (unsigned int)head->text_used;
    const char end = '\0';
    if (retained != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->list,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + at,
                                .src = args->text,
                                .bytes = retained});
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->list,
                            .offset = EMBED_OFFSETOF(PanelsCompletion, text) + at + retained,
                            .src = &end,
                            .bytes = 1u});
    head->text_used += retained + 1ULL;
    *args->length_out = (unsigned int)retained;
    return at;
}

// an item put after the list's items. Its label of `length` bytes at `text`, its type, its detail and its insert of
// `insert_length` bytes go into the list's text. The call lowers the label once. 1, or 0 where the items or the text
// are full, and then the text stays as it was
static int panels_item_put(const PanelsCtx *args)
{
    const CarcerMovableEntry *const list = args->list;
    PanelsListHead *const head = args->head;
    const unsigned long long used = head->text_used;
    if (head->items == CLI_PANELS_ITEMS_MAX)
    {
        return 0;
    }
    // the label lowered in this call's own array before it goes into the cell
    const unsigned long long lowered_length =
        (args->length < CLI_PANELS_LABEL_MAX) ? args->length : (CLI_PANELS_LABEL_MAX - 1ULL);
    char lowered[CLI_PANELS_LABEL_MAX];
    if (lowered_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = lowered, .src = args->text, .bytes = lowered_length});
    }
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .size = lowered_length, .text_out = lowered);
    PanelsItem item = {0};
    unsigned int lowered_put = 0u;
    item.label = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->text,
                            .length = args->length, .max = CLI_PANELS_LABEL_MAX, .length_out = &item.label_length);
    item.lowered = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = lowered,
                              .length = lowered_length, .max = CLI_PANELS_LABEL_MAX, .length_out = &lowered_put);
    item.type = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->type,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = POOL_BYTES}),
                           .max = CLI_PANELS_TYPE_MAX, .length_out = &item.type_length);
    item.detail = EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->detail,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = args->detail, .cap = POOL_BYTES}),
                             .max = CLI_PANELS_DETAIL_MAX, .length_out = &item.detail_length);
    item.insert =
        EMBED_CALL(panels_text_put, PanelsCtx, .list = list, .head = head, .text = args->insert,
                   .length = args->insert_length, .max = CLI_PANELS_INSERT_MAX, .length_out = &item.insert_length);
    if ((item.label == CLI_PANELS_TEXT_MAX) || (item.lowered == CLI_PANELS_TEXT_MAX) ||
        (item.type == CLI_PANELS_TEXT_MAX) || (item.detail == CLI_PANELS_TEXT_MAX) ||
        (item.insert == CLI_PANELS_TEXT_MAX))
    {
        head->text_used = used;
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = list,
        .offset = EMBED_OFFSETOF(PanelsCompletion, item) + ((unsigned long long)head->items * EMBED_SIZEOF(item)),
        .src = &item,
        .bytes = EMBED_SIZEOF(item)});
    head->items += 1u;
    return 1;
}

void servers_panels_hover_noted(VerbaLinea *out, unsigned long long now_ms)
{
    mmgr_line_put(out, ", in text ");
    mmgr_line_decimal_signed(out, s_cli_servers_panels.pointer_in_text);
    mmgr_line_put(out, " at ");
    mmgr_line_decimal(out, s_cli_servers_panels.pointer_row, 1u);
    mmgr_line_ch(out, ' ');
    mmgr_line_decimal(out, s_cli_servers_panels.pointer_column, 1u);
    mmgr_line_put(out, ", asks ");
    mmgr_line_decimal(out, s_cli_servers_panels.hover_ask, 1u);
    mmgr_line_put(out, ", due ");
    mmgr_line_decimal_signed(out, (s_cli_servers_panels.hover_due_ms == 0ULL)
                                      ? -1
                                      : (int)((long long)s_cli_servers_panels.hover_due_ms - (long long)now_ms));
    mmgr_line_put(out, " ms, asked ");
    mmgr_line_decimal_signed(out, (s_cli_servers_panels.hover_asked_ms == 0ULL)
                                      ? -1
                                      : (int)((long long)now_ms - (long long)s_cli_servers_panels.hover_asked_ms));
    mmgr_line_put(out, " ms ago, take ");
    mmgr_line_decimal_signed(out, (s_cli_servers_panels.hover_take_ms == 0ULL)
                                      ? -1
                                      : (int)((long long)s_cli_servers_panels.hover_take_ms - (long long)now_ms));
    mmgr_line_put(out, " ms, the servers' jobs idle ");
    mmgr_line_decimal_signed(out, servers_jobs_idle());
    // the place of the last answer that landed for the ask, and whether it shows
    mmgr_line_put(out, ", the panels' hover ");
    mmgr_line_decimal_signed(out, s_cli_servers_panels.hover_displayed);
    mmgr_line_put(out, " at line ");
    mmgr_line_decimal(out, s_cli_servers_panels.hover_line, 1u);
    mmgr_line_put(out, " from ");
    mmgr_line_decimal(out, s_cli_servers_panels.hover_from, 1u);
    mmgr_line_put(out, " to ");
    mmgr_line_decimal(out, s_cli_servers_panels.hover_to, 1u);
}

// The hints over the editor's text, on the lines about the view displayed. The panels ask for
// them once the view rests, and a worker reads them. The file's server gives the types and the names of the
// parameters. The tree gives the names of the parameters where the server gives none at a place.
//
// The ask covers the view's rows, and as many rows above them and below them. A view that rests inside those lines on
// the same text asks again for nothing. A worker puts its answer in the landed hints, on a job ring of their own, and
// wakes the view thread. The view thread takes the answer to its last ask at its next step

// A hints ask on its way to a worker: the ask it answers and the hints asked for. Then the view's key, the file's tree
// path and its whole path as its server knows it, each empty for none. Last, the first and the last line
typedef struct
{
    unsigned long long ask;
    unsigned int wanted;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    char full[PATH_MAX_LEN];
    unsigned int first;
    unsigned int last;
} PanelsHintsJob;

// The hints that a worker finds: the ask, the hints and their count. Then whether the tree gives them now, which
// gives a name with no colon after it
typedef struct
{
    const PanelsHintsJob *job;
    Hint *hint;
    unsigned int count;
    int tree;
} PanelsHintsFound;

// What the helpers of this file read: the hints found, and the first and the last line of an ask
typedef struct
{
    PanelsHintsFound *found;
    unsigned long long *range;
} PanelsHintsCtx;

// the hints shown, on the view thread only
static HintsShown s_hints_shown;

// The hints that a worker found last: the ask they answer, 0 for none, their count and the hints. Only a job of
// s_hints_jobs reads and writes them
typedef struct
{
    unsigned long long ask;
    unsigned int count;
    Hint hint[HINTS_MAX];
} PanelsHintsLanded;
static PanelsHintsLanded s_hints_landed;

// The jobs of the landed hints, on a claim and job ring of their own
static JobRing s_hints_jobs = JOB_RING_INIT(s_hints_jobs);

// One land or one take as a job. A land gives the ask, the hints and their count. A take gives the ask and the hints
// shown, and gets whether it took the landed hints into them
typedef struct
{
    unsigned long long ask;
    unsigned int count;
    const Hint *hint;
    HintsShown *shown;
    int taken;
} PanelsHintsHandoff;

// A worker's hints put in the landed hints. The job drops an answer to an ask before the ask of the hints landed
static void panels_hints_land_job(void *context)
{
    const PanelsHintsHandoff *const land = context;
    if (land->ask < s_hints_landed.ask)
    {
        return;
    }
    s_hints_landed.ask = land->ask;
    s_hints_landed.count = land->count;
    if (land->count != 0u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_hints_landed.hint,
                                .src = land->hint,
                                .bytes = (unsigned long long)land->count * EMBED_SIZEOF(Hint)});
    }
}

// The landed hints taken into the hints shown where they answer the ask of the take. Then the store holds no answer
static void panels_hints_take_job(void *context)
{
    PanelsHintsHandoff *const take = context;
    take->taken = (s_hints_landed.ask != 0ULL) && (s_hints_landed.ask == take->ask);
    if (!take->taken)
    {
        return;
    }
    take->shown->count = s_hints_landed.count;
    if (s_hints_landed.count != 0u)
    {
        memor.cpy(&(MemoriaCfg){.dst = take->shown->hint,
                                .src = s_hints_landed.hint,
                                .bytes = (unsigned long long)s_hints_landed.count * EMBED_SIZEOF(Hint)});
    }
    s_hints_landed.ask = 0ULL;
}

// One hint found, kept where the ask wants its type and its line is among the lines asked for. A text past the bound
// of a hint's text is not kept. The tree's name of a parameter gets a colon and a space after it
static void panels_hint_put(const HintedCfg *args)
{
    PanelsHintsFound *const found = (PanelsHintsFound *)args->context;
    const PanelsHintsJob *const job = found->job;
    const unsigned int type = found->tree ? HINT_PARAMETER : args->type;
    const unsigned int asked = (type == HINT_PARAMETER) ? HINTS_PARAMETERS : HINTS_TYPES;
    if (((job->wanted & asked) == 0u) || (found->count >= HINTS_MAX) || (args->line < job->first) ||
        (args->line > job->last))
    {
        return;
    }
    Hint *const hint = &found->hint[found->count];
    memor.set(&(MemoriaCfg){.dst = hint, .val = 0, .bytes = EMBED_SIZEOF(*hint)});
    VerbaLinea text = {hint->text, EMBED_SIZEOF(hint->text), 0ULL};
    mmgr_line_put_n(&text, args->name, args->length);
    if (found->tree)
    {
        mmgr_line_ch(&text, ':');
    }
    const unsigned long long length = mmgr_line_finish(&text);
    if (length == 0ULL)
    {
        return;
    }
    const int after = found->tree || args->after;
    hint->line = args->line;
    hint->col = args->col;
    hint->type = type;
    hint->before = args->before;
    // the text's length is below HINT_TEXT, and so are its units
    hint->length = (unsigned int)length;
    hint->cells = (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = hint->text, .size = length) +
                  (args->before ? 1u : 0u) + (after ? 1u : 0u);
    found->count += 1u;
}

// the tree's names of the parameters, read off the view's text that the document gives
static void panels_hints_tree_text(const EachTextLengthCfg *args)
{
    PanelsHintsFound *const found = (PanelsHintsFound *)args->context;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    found->tree = 1;
    (void)EMBED_CALL(symbols_path_text_size_context.hints, SymbolsPathTextSizeContextCfg, .path = found->job->path,
                     .text = args->text, .size = args->length, .context = found, .err_msg = &ignored,
                     .from = found->job->first, .to = found->job->last, .each_hinted = panels_hint_put);
    found->tree = 0;
}

// the order of two hints: by line, and then by column
static int panels_hint_order(const void *left, const void *right)
{
    // Explicit cast reads each element of the sort as a hint
    const Hint *const one = (const Hint *)left;
    // Explicit cast reads each element of the sort as a hint
    const Hint *const other = (const Hint *)right;
    if (one->line != other->line)
    {
        return (one->line < other->line) ? -1 : 1;
    }
    return (one->col < other->col) ? -1 : ((one->col > other->col) ? 1 : 0);
}

// The hints found put in the order of their places. The sort keeps the server's hints before the tree's at one
// place, as the worker finds the server's first. A hint at the place and of the type of the hint before it goes.
// Returns the count kept
EMBED_INLINE unsigned int panels_hints_ordered(const PanelsHintsCtx *args)
{
    PanelsHintsFound *const found = args->found;
    if ((found->count < 2u) || !memor.sort(&(MemoriaCfg){.dst = found->hint,
                                                         .scratch = found->hint + HINTS_MAX,
                                                         .bytes = EMBED_SIZEOF(Hint),
                                                         .count = found->count,
                                                         .order = panels_hint_order}))
    {
        return found->count;
    }
    unsigned int kept = 1u;
    for (unsigned int at = 1u; at < found->count; at += 1u)
    {
        const Hint *const before = &found->hint[kept - 1u];
        const Hint *const hint = &found->hint[at];
        if ((hint->line == before->line) && (hint->col == before->col) && (hint->type == before->type))
        {
            continue;
        }
        if (kept != at)
        {
            found->hint[kept] = *hint;
        }
        kept += 1u;
    }
    return kept;
}

// A worker reads the hints that an ask wants. The server's come first, and then the tree's. A job of s_hints_jobs puts
// the answer in the landed hints. Then the worker wakes the view thread, which takes the answer as it next steps
static void panels_hints_job(const ServersJobCfg *args)
{
    if (args->size < EMBED_SIZEOF(PanelsHintsJob))
    {
        return;
    }
    // the call reads the job's bytes where the jobs ring hands them, for as long as it runs
    const PanelsHintsJob *const job = (const PanelsHintsJob *)args->job;
    // the hints found, and the scratch of their sort after them, in a cell of this call
    Hint *const hint = g_platform_guard->temporary_buf_alloc(2ULL * HINTS_MAX * EMBED_SIZEOF(Hint), g_servers_owner);
    if (hint == EMBED_NULL)
    {
        return;
    }
    PanelsHintsFound found = {job, hint, 0u, 0};
    if (job->full[0] != '\0')
    {
        (void)servers_hints(&(ServersHintsCfg){
            .path = job->full, .from = job->first, .to = job->last, .each_hinted = panels_hint_put, .context = &found});
    }
    if (((job->wanted & HINTS_PARAMETERS) != 0u) && (job->path[0] != '\0') && !command_line_remote() &&
        (s_cli_servers_panels.root != EMBED_NULL))
    {
        // The walk reads the tree's declarations before the hints search them, as for the hover. The worker waits on
        // the tree's first reading, no longer than CLI_PANELS_HINTS_WAIT_MS
        EMBED_CALL(symbols_root.tree_walk, SymbolsRootCfg, .root = s_cli_servers_panels.root);
        (void)tree_unwalked_within(CLI_PANELS_HINTS_WAIT_MS);
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = job->key, .each = panels_hints_tree_text,
                         .context = &found);
    }
    found.count = EMBED_CALL(panels_hints_ordered, PanelsHintsCtx, .found = &found);
    PanelsHintsHandoff land = {job->ask, found.count, hint, EMBED_NULL, 0};
    job_ring_run(&s_hints_jobs, panels_hints_land_job, &land);
    g_platform_guard->buf_release(hint, g_servers_owner);
    // the view thread wakes and takes the answer at its next step
    cli_document_colored_wake();
}

// On the view thread: the landed hints become the hints shown where they answer the last ask
static void panels_hints_answers_taken(const PanelsCtx *args)
{
    (void)args;
    const unsigned int shown_before = s_hints_shown.count;
    PanelsHintsHandoff take = {s_cli_servers_panels.hints_ask, 0u, EMBED_NULL, &s_hints_shown, 0};
    job_ring_run(&s_hints_jobs, panels_hints_take_job, &take);
    if (take.taken)
    {
        s_cli_servers_panels.hints_changed = (shown_before != 0u) || (s_hints_shown.count != 0u);
        memor.cpy(&(MemoriaCfg){
            .dst = s_hints_shown.key, .src = s_cli_servers_panels.hints_key, .bytes = EMBED_SIZEOF(s_hints_shown.key)});
    }
}

// The first and the last line that an ask for the view's hints covers. These are the view's rows, and as many rows
// above them and below them, inside the text
EMBED_INLINE void panels_hints_lines(const PanelsHintsCtx *args)
{
    const unsigned long long top = s_cli_servers_panels.view_top;
    const unsigned long long rows = (s_cli_servers_panels.rows != 0u) ? s_cli_servers_panels.rows : 1ULL;
    const unsigned long long lines = s_cli_servers_panels.view_lines;
    unsigned long long *const range = args->range;
    range[0] = (top > rows) ? (top - rows) : 0ULL;
    range[1] = top + (2ULL * rows);
    range[1] = ((lines != 0ULL) && (range[1] >= lines)) ? (lines - 1ULL) : range[1];
}

// A frame of the view displayed. The hints shown can be for another text, or the view's rows can pass the lines of
// the last ask. Then the panels ask again once the view rests
static void panels_hints_follow(const PanelsCtx *args)
{
    if (s_cli_servers_panels.hints_wanted == 0u)
    {
        return;
    }
    DocumentMarks marks;
    (void)document_marks(args->key, &marks);
    const unsigned long long rows = (s_cli_servers_panels.rows != 0u) ? s_cli_servers_panels.rows : 1ULL;
    const unsigned long long top = s_cli_servers_panels.view_top;
    const unsigned long long lines = s_cli_servers_panels.view_lines;
    const unsigned long long bottom = ((lines != 0ULL) && (top + rows > lines)) ? (lines - 1ULL) : (top + rows - 1ULL);
    const int covered = (marks.serial == s_cli_servers_panels.hints_serial) &&
                        (top >= s_cli_servers_panels.hints_first) && (bottom <= s_cli_servers_panels.hints_last) &&
                        cellul.eq(&(CatenaFinitaCfg){.src = args->key,
                                                     .other = s_cli_servers_panels.hints_key,
                                                     .cap = EMBED_SIZEOF(s_cli_servers_panels.hints_key)});
    if (!covered)
    {
        s_cli_servers_panels.hints_due_ms = clock_milliseconds() + CLI_PANELS_VIEW_REST_MS;
    }
}

// The hints asked for on the lines about the view displayed. The ask goes to a worker, and the view thread goes on.
// The worker wakes it as the answer lands
static void panels_hints_ask(const PanelsCtx *args)
{
    (void)args;
    s_cli_servers_panels.hints_due_ms = 0ULL;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if ((key == EMBED_NULL) || (s_cli_servers_panels.hints_wanted == 0u))
    {
        return;
    }
    PanelsHintsJob job;
    memor.set(&(MemoriaCfg){.dst = &job, .val = 0, .bytes = EMBED_SIZEOF(job)});
    job.wanted = s_cli_servers_panels.hints_wanted;
    VerbaLinea keyed = {job.key, EMBED_SIZEOF(job.key), 0ULL};
    mmgr_line_put(&keyed, key);
    if (mmgr_line_finish(&keyed) == 0ULL)
    {
        return;
    }
    if (!EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = job.path))
    {
        job.path[0] = '\0';
    }
    if (!EMBED_CALL(view_full_type.serve, ViewFullTypeCfg, .key = key, .full_out = job.full))
    {
        job.full[0] = '\0';
    }
    unsigned long long range[2] = {0ULL, 0ULL};
    EMBED_CALL(panels_hints_lines, PanelsHintsCtx, .range = range);
    // a line of a text a view shows is below 2^32
    job.first = (unsigned int)range[0];
    job.last = (unsigned int)range[1];
    DocumentMarks marks;
    (void)document_marks(key, &marks);
    s_cli_servers_panels.hints_ask += 1ULL;
    job.ask = s_cli_servers_panels.hints_ask;
    s_cli_servers_panels.hints_serial = marks.serial;
    s_cli_servers_panels.hints_first = range[0];
    s_cli_servers_panels.hints_last = range[1];
    memor.cpy(&(MemoriaCfg){.dst = s_cli_servers_panels.hints_key, .src = job.key, .bytes = EMBED_SIZEOF(job.key)});
    if (!EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = panels_hints_job, .job = &job,
                    .size = EMBED_SIZEOF(job)))
    {
        // the jobs ring is full, and the next frame asks again
        s_cli_servers_panels.hints_key[0] = '\0';
    }
}

// The view thread takes the hints' answers that landed. The hints asked for come at their deadline. 1 where the
// hints shown changed
static int panels_hints_step(const PanelsCtx *args)
{
    (void)args;
    const unsigned long long now_ms = clock_milliseconds();
    EMBED_CALL(panels_hints_answers_taken, PanelsCtx, .at = 0u);
    if ((s_cli_servers_panels.hints_due_ms != 0ULL) && (now_ms >= s_cli_servers_panels.hints_due_ms))
    {
        EMBED_CALL(panels_hints_ask, PanelsCtx, .at = 0u);
    }
    const int changed = s_cli_servers_panels.hints_changed;
    s_cli_servers_panels.hints_changed = 0;
    return changed;
}

void servers_panels_hints_want(const ServersPanelsCfg *args)
{
    if (args->hints == s_cli_servers_panels.hints_wanted)
    {
        return;
    }
    // the hints shown go, an answer still to come drops, and the next step asks for the hints wanted
    s_cli_servers_panels.hints_wanted = args->hints;
    s_cli_servers_panels.hints_ask += 1ULL;
    s_cli_servers_panels.hints_key[0] = '\0';
    s_cli_servers_panels.hints_changed = (s_hints_shown.count != 0u) || s_cli_servers_panels.hints_changed;
    s_hints_shown.count = 0u;
    s_cli_servers_panels.hints_due_ms = (args->hints != 0u) ? clock_milliseconds() : 0ULL;
}

// The hints as the panels end: the view thread takes no answer still to come, and no hint shows
static void panels_hints_ended(void)
{
    s_cli_servers_panels.hints_ask += 1ULL;
    s_cli_servers_panels.hints_key[0] = '\0';
    s_cli_servers_panels.hints_due_ms = 0ULL;
    s_hints_shown.count = 0u;
}

const HintsShown *servers_panels_hints(void)
{
    return &s_hints_shown;
}

// The words that the completion lists and the keys that it takes. Also the signature
// that the panels read, and the views that the panels send to their language servers.

// The entries of the table of items in a list, a power of two above twice the items at max. Each entry is an item's
// place plus one, 0 for an empty entry
// the labels of the run of the newest words
#define PANELS_SEEN_RUN 256u

// a label of the list: the hash of its bytes, and its item
typedef struct
{
    unsigned int hash;
    unsigned int item;
} PanelsLabel;

// The words put into a completion list: the list's cell and its head in the caller's record. Then whether the cell has
// room for one more. Then the labels of the items: an order of them sorted by their hash, `ordered` of them. Also a run
// of the newest, `run_count` of them, and the room that a sort writes as it merges
typedef struct
{
    const CarcerMovableEntry *list;
    PanelsListHead *head;
    int room;
    PanelsLabel order[CLI_PANELS_ITEMS_MAX];
    unsigned int ordered;
    PanelsLabel run[PANELS_SEEN_RUN];
    unsigned int run_count;
    PanelsLabel sort_room[CLI_PANELS_ITEMS_MAX];
} PanelsWordsPut;

// the FNV-1a hash of `length` bytes of `label`
static unsigned int panels_label_hash(const char *label, unsigned long long length)
{
    unsigned int hash = 2166136261u;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)label[at]) * 16777619u;
    }
    return hash;
}

// the order of two labels, by their hash: below 0, 0 or above 0
static int panels_label_order(const void *left, const void *right)
{
    const PanelsLabel *const one = (const PanelsLabel *)left;
    const PanelsLabel *const other = (const PanelsLabel *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// 1 where the item `item` of the list's cell has the label of `length` bytes of `label`
static int panels_label_is(const PanelsWordsPut *put, unsigned int item, const char *label, unsigned long long length)
{
    PanelsItem given;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = put->list,
        .offset = EMBED_OFFSETOF(PanelsCompletion, item) + ((unsigned long long)item * EMBED_SIZEOF(given)),
        .dst = &given,
        .bytes = EMBED_SIZEOF(given)});
    return (given.label_length == length) && (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                                                  .cell = put->list,
                                                  .offset = EMBED_OFFSETOF(PanelsCompletion, text) + given.label,
                                                  .src = label,
                                                  .bytes = length}) == 0);
}

// 1 where the list holds an item of the label of `length` bytes of `label`. The call looks in the run first, then in
// the order from the first label of the hash, which a binary search finds
static int panels_seen(const PanelsWordsPut *put, const char *label, unsigned long long length)
{
    const unsigned int hash = panels_label_hash(label, length);
    for (unsigned int each = 0u; each < put->run_count; each += 1u)
    {
        if ((put->run[each].hash == hash) && panels_label_is(put, put->run[each].item, label, length))
        {
            return 1;
        }
    }
    unsigned int low = 0u;
    unsigned int high = put->ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (put->order[middle].hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low; (each < put->ordered) && (put->order[each].hash == hash); each += 1u)
    {
        if (panels_label_is(put, put->order[each].item, label, length))
        {
            return 1;
        }
    }
    return 0;
}

// the label of the item `item` noted into the run. Where the run is full, the call sorts it once and merges it into the
// order, from its end first
static void panels_seen_noted(PanelsWordsPut *put, const char *label, unsigned long long length, unsigned int item)
{
    if (put->run_count == PANELS_SEEN_RUN)
    {
        (void)memor.sort(&(MemoriaCfg){.dst = put->run,
                                       .scratch = put->sort_room,
                                       .count = put->run_count,
                                       .bytes = EMBED_SIZEOF(PanelsLabel),
                                       .order = panels_label_order});
        unsigned int from_order = put->ordered;
        unsigned int from_run = put->run_count;
        unsigned int to = put->ordered + put->run_count;
        while (from_run != 0u)
        {
            const int order_first =
                (from_order != 0u) && (put->order[from_order - 1u].hash > put->run[from_run - 1u].hash);
            to -= 1u;
            if (order_first)
            {
                from_order -= 1u;
                put->order[to] = put->order[from_order];
            }
            else
            {
                from_run -= 1u;
                put->order[to] = put->run[from_run];
            }
        }
        put->ordered += put->run_count;
        put->run_count = 0u;
    }
    put->run[put->run_count] = (PanelsLabel){panels_label_hash(label, length), item};
    put->run_count += 1u;
}

// one word of the file put after the list's items, where the cell has room and the server gave no item of that label
static void panels_word_put(const EachTextLengthCfg *args)
{
    PanelsWordsPut *const put = (PanelsWordsPut *)args->context;
    const char *const label = args->text;
    const unsigned long long label_length = args->length;
    const unsigned long long retained =
        (label_length < CLI_PANELS_LABEL_MAX) ? label_length : (CLI_PANELS_LABEL_MAX - 1ULL);
    // the word typed itself adds nothing to the list
    const int typed = (retained == put->head->prefix_length) &&
                      (memor.cmp(&(MemoriaCfg){.src = label, .other = put->head->prefix, .bytes = retained}) == 0);
    if (!put->room || (retained == 0ULL) || typed)
    {
        return;
    }
    // a word in the list already, from the server, the tree or the edited line, goes in once
    if (panels_seen(put, label, retained))
    {
        return;
    }
    put->room = EMBED_CALL(panels_item_put, PanelsCtx, .list = put->list, .head = put->head, .text = label,
                           .length = label_length, .type = "word", .detail = "", .insert = label,
                           .insert_length = label_length);
    if (put->room)
    {
        panels_seen_noted(put, label, retained, put->head->items - 1u);
    }
}

// The items that the list holds, put in the order of labels, every one before the first word, and the order sorted
// once. The call reads each label out of the list's cell into this call's own array
static void panels_seen_fill(PanelsWordsPut *put)
{
    for (unsigned int at = 0u; at < put->head->items; at += 1u)
    {
        PanelsItem given;
        char label[CLI_PANELS_LABEL_MAX];
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = put->list,
            .offset = EMBED_OFFSETOF(PanelsCompletion, item) + ((unsigned long long)at * EMBED_SIZEOF(given)),
            .dst = &given,
            .bytes = EMBED_SIZEOF(given)});
        const unsigned long long length =
            (given.label_length < CLI_PANELS_LABEL_MAX) ? given.label_length : (CLI_PANELS_LABEL_MAX - 1ULL);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = put->list,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + given.label,
                                .dst = label,
                                .bytes = length});
        put->order[put->ordered] = (PanelsLabel){panels_label_hash(label, length), at};
        put->ordered += 1u;
    }
    (void)memor.sort(&(MemoriaCfg){.dst = put->order,
                                   .scratch = put->sort_room,
                                   .count = put->ordered,
                                   .bytes = EMBED_SIZEOF(PanelsLabel),
                                   .order = panels_label_order});
}

// The list put in the list's cell `list` from the server's items and the words of the view `key`. A word the server
// gave goes in once. The call lowers each label once, flattens each snippet once, and copies every text into the cell.
// The items end where the items or the text are full. The call keeps the head in its own record and writes it into the
// cell last
EMBED_INLINE void panels_completion_positioned(const PanelsCtx *args)
{
    const CarcerMovableEntry *const list = args->list;
    PanelsListHead head_record;
    PanelsListHead *const head = &head_record;
    const unsigned int from_server = (args->server != EMBED_NULL) ? args->server->count : 0u;
    memor.set(&(MemoriaCfg){.dst = head, .val = 0, .bytes = EMBED_SIZEOF(*head)});
    head->line = args->line;
    head->from = args->from;
    head->prefix_length = (args->length < (CLI_PANELS_WORD - 1ULL)) ? args->length : (CLI_PANELS_WORD - 1ULL);
    if (head->prefix_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = head->prefix, .src = args->prefix, .bytes = head->prefix_length});
        memor.cpy(&(MemoriaCfg){.dst = head->lowered, .src = args->prefix, .bytes = head->prefix_length});
    }
    head->prefix[head->prefix_length] = '\0';
    head->lowered[head->prefix_length] = '\0';
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .size = head->prefix_length, .text_out = head->lowered);
    int room = 1;
    for (unsigned int at = 0u; room && (at < from_server); at += 1u)
    {
        const ServerItem *const one = &args->server->item[at];
        const unsigned long long label_length = cellul.len(&(CatenaFinitaCfg){.src = one->label, .cap = POOL_BYTES});
        if (label_length == 0ULL)
        {
            continue;
        }
        const unsigned long long insert_length = cellul.len(&(CatenaFinitaCfg){.src = one->insert, .cap = POOL_BYTES});
        const char *const insert = (insert_length != 0ULL) ? one->insert : one->label;
        const unsigned long long inserted = (insert_length != 0ULL) ? insert_length : label_length;
        // a snippet flattened to what it inserts, in a buffer of the insert's max; one past it inserts its label
        char flat_text[CLI_PANELS_INSERT_MAX];
        VerbaLinea flat = {flat_text, EMBED_SIZEOF(flat_text), 0ULL};
        if (one->snippet)
        {
            EMBED_CALL(panels_snippet_write, PanelsCtx, .text = insert, .length = inserted, .out = &flat);
        }
        const int flattened = one->snippet && mmgr_line_ok(&flat);
        room = EMBED_CALL(panels_item_put, PanelsCtx, .list = list, .head = head, .text = one->label,
                          .length = label_length, .type = one->type, .detail = one->detail,
                          .insert = flattened ? flat_text : (one->snippet ? one->label : insert),
                          .insert_length = flattened ? flat.at : (one->snippet ? label_length : inserted));
    }
    // The file's own words: first the names of the file's branch in the tree, as its walk or its save joined them. Then
    // the words of the line under edit. No read of the text goes past that line
    PanelsWordsPut put;
    put.list = list;
    put.head = head;
    put.room = room;
    put.ordered = 0u;
    put.run_count = 0u;
    panels_seen_fill(&put);
    char path[PATH_MAX_LEN];
    if ((args->key != EMBED_NULL) &&
        EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = args->key, .path_out = path) && (path[0] != '\0'))
    {
        // in the remote mode the names come from the far imp's tree
        const SymbolsPathEachCfg names = {.path = path, .each = panels_word_put, .context = &put};
        (void)(command_line_remote() ? cli_remote_symbols_names(&names)
                                     : EMBED_CALL(symbols_path_each.names_each, SymbolsPathEachCfg, .path = names.path,
                                                  .each = names.each, .context = names.context));
    }
    if (args->key != EMBED_NULL)
    {
        view_words_each(&(ViewWordsCfg){.key = args->key, .each = panels_word_put, .context = &put});
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = list, .src = head, .bytes = EMBED_SIZEOF(*head)});
}

// The built list's cell made the cell displayed, in place of the last, the row chosen saved on its item. The list
// closes where nothing answers. It closes where the one answer is the typed word and no key forced the list. It also
// closes where the prefix is empty and no list was open or forced open. Else the two cells change places, and the built
// list is the open list
EMBED_INLINE void panels_completion_are(const PanelsCtx *args)
{
    (void)args;
    const CarcerMovableEntry *const built = s_cli_servers_panels.completion_built;
    // the list that was: its first row and its row chosen's label, read out of its cell
    PanelsListHead previous = {0};
    const int was = s_cli_servers_panels.completion_open && (s_cli_servers_panels.completion != EMBED_NULL);
    if (was)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                                                     .offset = 0ULL,
                                                                     .dst = &previous,
                                                                     .bytes = EMBED_SIZEOF(previous)});
    }
    char was_label[CLI_PANELS_LABEL_MAX] = "";
    unsigned int was_label_length = 0u;
    if (was && (previous.count > 0u))
    {
        PanelsItem chosen;
        {
            unsigned int ranked_at = 0u;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                    .offset = EMBED_OFFSETOF(PanelsCompletion, ranked) +
                                              ((unsigned long long)previous.chosen * EMBED_SIZEOF(ranked_at)),
                                    .dst = &ranked_at,
                                    .bytes = EMBED_SIZEOF(ranked_at)});
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                    .offset = EMBED_OFFSETOF(PanelsCompletion, item) +
                                              ((unsigned long long)ranked_at * EMBED_SIZEOF(PanelsItem)),
                                    .dst = &chosen,
                                    .bytes = EMBED_SIZEOF(PanelsItem)});
        }
        was_label_length = chosen.label_length;
        if (chosen.label_length != 0u)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                    .offset = EMBED_OFFSETOF(PanelsCompletion, text) + chosen.label,
                                    .dst = was_label,
                                    .bytes = chosen.label_length});
        }
        was_label[chosen.label_length] = '\0';
    }
    EMBED_CALL(panels_completion_rank, PanelsCtx, .list = built);
    PanelsListHead head;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = built, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    if (was && (previous.count > 0u))
    {
        for (unsigned int at = 0u; at < head.count; at += 1u)
        {
            unsigned int ranked_at = 0u;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = built,
                .offset = EMBED_OFFSETOF(PanelsCompletion, ranked) + ((unsigned long long)at * EMBED_SIZEOF(ranked_at)),
                .dst = &ranked_at,
                .bytes = EMBED_SIZEOF(ranked_at)});
            PanelsItem item;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = built,
                .offset = EMBED_OFFSETOF(PanelsCompletion, item) + ((unsigned long long)ranked_at * EMBED_SIZEOF(item)),
                .dst = &item,
                .bytes = EMBED_SIZEOF(item)});
            if ((item.label_length == was_label_length) &&
                (g_platform_guard->movable_buf_compare(
                     &(CarcerMovableCfg){.cell = built,
                                         .offset = EMBED_OFFSETOF(PanelsCompletion, text) + item.label,
                                         .src = was_label,
                                         .bytes = item.label_length}) == 0))
            {
                head.chosen = at;
                break;
            }
        }
        head.first = previous.first;
    }
    int alone = 0;
    if (head.count == 1u)
    {
        unsigned int ranked_at = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = built,
                                                                     .offset = EMBED_OFFSETOF(PanelsCompletion, ranked),
                                                                     .dst = &ranked_at,
                                                                     .bytes = EMBED_SIZEOF(ranked_at)});
        PanelsItem only;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = built,
            .offset = EMBED_OFFSETOF(PanelsCompletion, item) + ((unsigned long long)ranked_at * EMBED_SIZEOF(only)),
            .dst = &only,
            .bytes = EMBED_SIZEOF(only)});
        alone = (only.label_length == head.prefix_length) &&
                (g_platform_guard->movable_buf_compare(
                     &(CarcerMovableCfg){.cell = built,
                                         .offset = EMBED_OFFSETOF(PanelsCompletion, text) + only.label,
                                         .src = head.prefix,
                                         .bytes = head.prefix_length}) == 0);
    }
    const int empty = (head.prefix_length == 0ULL) && !s_cli_servers_panels.completion_forced && !was;
    if ((head.count == 0u) || (alone && !s_cli_servers_panels.completion_forced) || empty)
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    EMBED_CALL(panels_completion_scrolled, PanelsCtx, .head = &head);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = built, .src = &head, .bytes = EMBED_SIZEOF(head)});
    s_cli_servers_panels.completion_built = s_cli_servers_panels.completion;
    s_cli_servers_panels.completion = built;
    s_cli_servers_panels.completion_open = 1;
}

// the completions asked for the word before the cursor: the file's words, positioned in the built list's cell
EMBED_INLINE void panels_completion_ask(const PanelsCtx *args)
{
    (void)args;
    s_cli_servers_panels.completion_wanted = 0;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    unsigned long long from = 0ULL;
    char prefix[CLI_PANELS_WORD];
    Position cursor;
    if ((key == EMBED_NULL) ||
        !EMBED_CALL(editor_view_from.prefix, ViewFromCfg, .key = key, .from = &from, .prefix = prefix,
                    .capacity = EMBED_SIZEOF(prefix)) ||
        !EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor))
    {
        return;
    }
    s_cli_servers_panels.cursor = cursor;
    if ((s_cli_servers_panels.completion == EMBED_NULL) || (s_cli_servers_panels.completion_built == EMBED_NULL))
    {
        return;
    }
    EMBED_CALL(panels_completion_positioned, PanelsCtx, .list = s_cli_servers_panels.completion_built,
               .server = EMBED_NULL, .key = key, .line = cursor.line, .from = from, .prefix = prefix,
               .length = cellul.len(&(CatenaFinitaCfg){.src = prefix, .cap = EMBED_SIZEOF(prefix)}));
    EMBED_CALL(panels_completion_are, PanelsCtx, .at = 0u);
}

// The list, where it is open, follows the frame's cursor. Where the word before the cursor changed, the call filters
// the list again in its own cell by that word. The list closes where the cursor left the line. It also closes where
// that word no longer starts at the prefix's start
EMBED_INLINE void panels_completion_follow(const PanelsCtx *args)
{
    PanelsListHead head = {0};
    const int opened = s_cli_servers_panels.completion_open && (s_cli_servers_panels.completion != EMBED_NULL);
    if (!opened)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    unsigned long long from = 0ULL;
    char prefix[CLI_PANELS_WORD];
    if ((s_cli_servers_panels.cursor.line != head.line) ||
        !EMBED_CALL(editor_view_from.prefix, ViewFromCfg, .key = args->key, .from = &from, .prefix = prefix,
                    .capacity = EMBED_SIZEOF(prefix)) ||
        (from != head.from))
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = prefix, .cap = EMBED_SIZEOF(prefix)});
    if ((length == 0ULL) && !s_cli_servers_panels.completion_forced)
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    if ((length == head.prefix_length) &&
        (memor.cmp(&(MemoriaCfg){.src = prefix, .other = head.prefix, .bytes = length}) == 0))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = head.prefix, .src = prefix, .bytes = length + 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = head.lowered, .src = prefix, .bytes = length + 1ULL});
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .size = length, .text_out = head.lowered);
    head.prefix_length = length;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion, .src = &head, .bytes = EMBED_SIZEOF(head)});
    EMBED_CALL(panels_completion_rank, PanelsCtx, .list = s_cli_servers_panels.completion);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    if (head.count == 0u)
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    EMBED_CALL(panels_completion_scrolled, PanelsCtx, .head = &head);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion, .src = &head, .bytes = EMBED_SIZEOF(head)});
    s_cli_servers_panels.completion_open = 1;
}

// the row `at` of the list accepted: its insert copied out of the cell and written over the prefix before the cursor,
// the list closed
EMBED_INLINE void panels_completion_accept(const PanelsCtx *args)
{
    PanelsListHead head = {0};
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    const int opened = s_cli_servers_panels.completion_open && (s_cli_servers_panels.completion != EMBED_NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    }
    if (!opened || (key == EMBED_NULL) || (args->at >= head.count))
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return;
    }
    PanelsItem item;
    {
        unsigned int ranked_at = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, ranked) +
                                          ((unsigned long long)args->at * EMBED_SIZEOF(ranked_at)),
                                .dst = &ranked_at,
                                .bytes = EMBED_SIZEOF(ranked_at)});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, item) +
                                          ((unsigned long long)ranked_at * EMBED_SIZEOF(PanelsItem)),
                                .dst = &item,
                                .bytes = EMBED_SIZEOF(PanelsItem)});
    }
    char insert[CLI_PANELS_INSERT_MAX];
    if (item.insert_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + item.insert,
                                .dst = insert,
                                .bytes = item.insert_length});
    }
    insert[item.insert_length] = '\0';
    const unsigned long long back =
        ((s_cli_servers_panels.cursor.line == head.line) && (s_cli_servers_panels.cursor.col >= head.from))
            ? (s_cli_servers_panels.cursor.col - head.from)
            : head.prefix_length;
    const ViewInput accepted = {.type = VIEW_COMPLETE, .text = insert, .length = item.insert_length, .column = back};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &accepted, .err_msg = &err_msg);
    s_cli_servers_panels.changed = 1;
    EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
}

void servers_panels_accept(const ServersPanelsCfg *args)
{
    EMBED_CALL(panels_completion_accept, PanelsCtx, .at = args->at);
}

void servers_panels_wheel(const ServersPanelsCfg *args)
{
    PanelsListHead head = {0};
    const int opened = s_cli_servers_panels.completion_open && (s_cli_servers_panels.completion != EMBED_NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    }
    if (!opened || (head.count <= COMPLETION_ROWS))
    {
        return;
    }
    const unsigned int max = head.count - COMPLETION_ROWS;
    if (args->rows < 0)
    {
        // the args->rows turned up, a count far inside what an unsigned int represents
        const unsigned int up = (unsigned int)(-args->rows);
        head.first = (head.first > up) ? (head.first - up) : 0u;
    }
    else
    {
        // the args->rows turned are not negative
        head.first += (unsigned int)args->rows;
        head.first = (head.first > max) ? max : head.first;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_servers_panels.completion, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(PanelsListHead)});
}

// a key's effect on the open list, 1 where the key was the list's
EMBED_INLINE int panels_completion_key(const PanelsCtx *args)
{
    PanelsListHead head = {0};
    const int opened = s_cli_servers_panels.completion_open && (s_cli_servers_panels.completion != EMBED_NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    }
    if (!opened || (head.count == 0u))
    {
        return 0;
    }
    const char *const name = args->text;
    const unsigned int count = head.count;
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Up", .cap = 64ULL}))
    {
        head.chosen = (head.chosen + count - 1u) % count;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Down", .cap = 64ULL}))
    {
        head.chosen = (head.chosen + 1u) % count;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "PageUp", .cap = 64ULL}))
    {
        head.chosen = (head.chosen > COMPLETION_ROWS) ? (head.chosen - COMPLETION_ROWS) : 0u;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "PageDown", .cap = 64ULL}))
    {
        head.chosen = ((head.chosen + COMPLETION_ROWS) < count) ? (head.chosen + COMPLETION_ROWS) : (count - 1u);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Enter", .cap = 64ULL}) ||
             cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Tab", .cap = 64ULL}))
    {
        EMBED_CALL(panels_completion_accept, PanelsCtx, .at = head.chosen);
        return 1;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Escape", .cap = 64ULL}))
    {
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        return 1;
    }
    else
    {
        return 0;
    }
    EMBED_CALL(panels_completion_scrolled, PanelsCtx, .head = &head);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_servers_panels.completion, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(PanelsListHead)});
    return 1;
}

int servers_panels_key(const ServersPanelsCfg *args)
{
    if (EMBED_CALL(panels_completion_key, PanelsCtx, .text = args->name))
    {
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 64ULL}) &&
        (s_cli_servers_panels.signature_displayed || s_cli_servers_panels.hover_displayed))
    {
        servers_panels_hide();
        return 1;
    }
    EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    // a key that takes characters out saves the list open on the prefix left; any other key closes it
    if (s_cli_servers_panels.completion_open)
    {
        const int edits = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 64ULL}) ||
                          cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Delete", .cap = 64ULL});
        s_cli_servers_panels.completion_wanted = edits;
        if (!edits)
        {
            EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
        }
    }
    return 0;
}

void servers_panels_text(const ServersPanelsCfg *args)
{
    s_cli_servers_panels.changed = 1;
    EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    if ((args->length > 0ULL) && EMBED_CALL(panels_word_byte, PanelsCtx, .text = args->text + args->length - 1ULL))
    {
        s_cli_servers_panels.completion_wanted = 1;
    }
    else
    {
        s_cli_servers_panels.completion_wanted = 0;
        EMBED_CALL(panels_completion_close, PanelsCtx, .at = 0u);
    }
    if (EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text, .at = 0ULL,
                   .size = args->length, .set = "(,") < args->length)
    {
        s_cli_servers_panels.signature_due_ms = clock_milliseconds() + CLI_PANELS_SIGNATURE_WAIT_MS;
    }
}

static void panels_signature_tree_run(void *context);
static void panels_signature_tree_done(void *context);

// A signature's lines as the document gives them: the ask they answer, the state the first line enters in, and the
// cursor's line among them
typedef struct
{
    PanelsSignatureAsk *ask;
    char state[CLI_PANELS_STATE];
    unsigned long long line;
} PanelsSignatureLines;

// the tree's signature of the call read off the lines the document gives
static void panels_signature_lines_read(const EachTextLengthCfg *args)
{
    PanelsSignatureLines *const lines = (PanelsSignatureLines *)args->context;
    PanelsSignatureAsk *const ask = lines->ask;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    // in the remote mode the far imp reads the signature off the same lines, from its own tree
    const SymbolsPathTextSizeOutCfg read = {.path = ask->path,
                                            .text = args->text,
                                            .size = args->length,
                                            .state = (lines->state[0] != '\0') ? lines->state : "root",
                                            .line = (unsigned int)lines->line,
                                            .col = (unsigned int)ask->cursor.col,
                                            .err_msg = &ignored,
                                            .store = &s_cli_servers_panels.signature};
    ask->found = command_line_remote()
                     ? cli_remote_symbols_signature(&read)
                     : EMBED_CALL(symbols_path_text_size_out.signature_read, SymbolsPathTextSizeOutCfg,
                                  .path = read.path, .text = read.text, .size = read.size, .state = read.state,
                                  .line = read.line, .col = read.col, .err_msg = read.err_msg, .store = read.store);
}

// the signature asked for the call the cursor is in, the tree's first, the cursor's place recorded as the one asked
// about
EMBED_INLINE void panels_signature_ask(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    char path[PATH_MAX_LEN];
    Position cursor;
    if ((key == EMBED_NULL) || s_cli_servers_panels.signature_asking ||
        !EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = path) ||
        !EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = key, .cursor = &cursor))
    {
        return;
    }
    PanelsSignatureAsk ask = {key, path, cursor, 0};
    s_cli_servers_panels.signature_position = cursor;
    s_cli_servers_panels.signature_asking = 1;
    panels_signature_tree_run(&ask);
    panels_signature_tree_done(&ask);
}

void servers_panels_signature_show(void)
{
    EMBED_CALL(panels_signature_ask, PanelsCtx, .at = 0u);
}

void servers_panels_completion_show(void)
{
    s_cli_servers_panels.completion_forced = 1;
    EMBED_CALL(panels_completion_ask, PanelsCtx, .at = 0u);
}

// the text's lines from CLI_PANELS_SIGNATURE_LINES above the cursor's to the cursor's. For a paged text, the lines the
// page read. The read starts in the first line's state, and gives the tree's signature of the call
static void panels_signature_tree_run(void *context)
{
    PanelsSignatureAsk *const ask = (PanelsSignatureAsk *)context;
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    (void)EMBED_CALL(document_key_low.bounds, DocumentKeyLowCfg, .key = ask->key, .low = &low, .high = &high);
    const unsigned long long line = ask->cursor.line;
    const unsigned long long reach =
        (line > (CLI_PANELS_SIGNATURE_LINES - 1ULL)) ? (line - (CLI_PANELS_SIGNATURE_LINES - 1ULL)) : 0ULL;
    const unsigned long long start = (reach > low) ? reach : low;
    const unsigned long long top = (start < line) ? start : line;
    PanelsSignatureLines lines = {ask, {0}, line - top};
    (void)EMBED_CALL(document_key.lines_each, DocumentKeyCfg, .key = ask->key, .first = top, .last = line,
                     .state = lines.state, .capacity = EMBED_SIZEOF(lines.state), .each = panels_signature_lines_read,
                     .context = &lines);
}

// the tree's answer is, where the ask wrote one into the store
static void panels_signature_tree_done(void *context)
{
    PanelsSignatureAsk *const ask = (PanelsSignatureAsk *)context;
    EMBED_CALL(panels_signature_hide, PanelsCtx, .at = 0u);
    s_cli_servers_panels.signature_displayed = ask->found;
    ask->found = 0;
    s_cli_servers_panels.signature_asking = 0;
}

// What a serve job does: open the file in its server with its text, send its changed text, or send where its view rests
#define PANELS_SERVE_OPEN 0u
#define PANELS_SERVE_CHANGE 1u
#define PANELS_SERVE_VIEW 2u

// A serve job: what it does; the file's whole path and its language; the view's key, whose text the job reads. The
// view's first and last lines and the lines that open the regions around its first line, outermost first; and the
// problems' sink
struct PanelsServeJob
{
    unsigned int does;
    char full[PATH_MAX_LEN];
    char language[NAME_MAX_LEN];
    char key[NAME_MAX_LEN];
    unsigned int first;
    unsigned int last;
    unsigned int openers;
    unsigned int opener[CLI_PANELS_OPENERS];
    ServersSink sink;
};

// the view's text the document gives sent to the job's server: opened in it, or sent as its changed text
static void panels_serve_text(const EachTextLengthCfg *args)
{
    const PanelsServeJob *const job = (const PanelsServeJob *)args->context;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    if (job->does == PANELS_SERVE_OPEN)
    {
        int served = 0;
        (void)EMBED_CALL(servers_root.open, ServersRootCfg, .root = s_cli_servers_panels.root, .path = job->full,
                         .language = job->language, .text = args->text, .size = args->length, .sink = &job->sink,
                         .served = &served, .err_msg = &ignored);
        return;
    }
    (void)EMBED_CALL(servers_root.change, ServersRootCfg, .path = job->full, .text = args->text, .size = args->length,
                     .err_msg = &ignored);
}

// One serve job on a thread of the servers, lined up by the view thread, which goes on at once. For an open or a
// change, the document reads the view's text on this thread and gives it to panels_serve_text. The server's open and
// change cut a slice, and the slice cut walks the file and its includes
static void panels_serve_job(const ServersJobCfg *args)
{
    const PanelsServeJob *const job = (const PanelsServeJob *)args->job;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    if (job->does == PANELS_SERVE_VIEW)
    {
        char output_text[16];
        VerbaLinea output = {output_text, EMBED_SIZEOF(output_text), 0ULL};
        (void)EMBED_CALL(servers_path_out_err_msg.view, ServersPathOutErrMsgCfg, .path = job->full, .first = job->first,
                         .last = job->last, .opener = job->opener, .openers = job->openers, .out = &output,
                         .err_msg = &ignored);
        return;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = job->key, .each = panels_serve_text,
                     .context = (void *)(embed_word)job);
}

// the serve job `job` passed to a thread of the servers: 1, or 0 where the jobs ring is full
static int panels_serve_later(const PanelsCtx *args)
{
    return EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = panels_serve_job, .job = args->job,
                      .size = EMBED_SIZEOF(*args->job));
}

// the view under `key` opened in its language's server. The open goes in line for a thread of the servers with the
// view's text. The call marks the view served, and sends its view at the next step. That needs a view on a file of the
// tree, in a language the plugins know
static void panels_open_send(const PanelsCtx *args)
{
    char path[PATH_MAX_LEN];
    if ((s_cli_servers_panels.root == EMBED_NULL) ||
        !EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = args->key, .path_out = path) || (path[0] == '\0'))
    {
        return;
    }
    PanelsServeJob job = {.does = PANELS_SERVE_OPEN};
    const int known =
        EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = job.language);
    if (!known)
    {
        return;
    }
    VerbaLinea keyed = {job.key, EMBED_SIZEOF(job.key), 0ULL};
    mmgr_line_put(&keyed, args->key);
    if (mmgr_line_finish(&keyed) == 0ULL)
    {
        return;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_cli_servers_panels.root, .relative = path,
               .joined = job.full);
    job.sink = servers_problems_sink(&(ServersProblemsCfg){.root = s_cli_servers_panels.root});
    const int lined = EMBED_CALL(panels_serve_later, PanelsCtx, .job = &job);
    if (lined && EMBED_CALL(view_full.served_set, ViewFullCfg, .key = args->key, .full = job.full))
    {
        s_cli_servers_panels.view_sent = 0;
        s_cli_servers_panels.view_due_ms = clock_milliseconds();
    }
}

// The view under `key`, about to close, lets go of its server. The server closes where its file has no view it serves.
// A view opened again under the same key opens in its server again
static void panels_closing(const char *key)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_cli_servers_panels.open_key, .cap = NAME_MAX_LEN}))
    {
        s_cli_servers_panels.open_key[0] = '\0';
    }
    // the view sent is this one no more. The panels send a view opened again under its key anew
    if (cellul.eq(&(CatenaFinitaCfg){
            .src = key, .other = s_cli_servers_panels.sent_key, .cap = EMBED_SIZEOF(s_cli_servers_panels.sent_key)}))
    {
        s_cli_servers_panels.sent_key[0] = '\0';
        s_cli_servers_panels.view_sent = 0;
    }
    char full[PATH_MAX_LEN];
    if (!EMBED_CALL(view_full_type.serve, ViewFullTypeCfg, .key = key, .full_out = full))
    {
        return;
    }
    // the view lets go of its server first. Then a view of the same file that the server still serves saves the
    // server's copy
    (void)EMBED_CALL(view_full.served_set, ViewFullCfg, .key = key, .full = "");
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(view_full.serving, ViewFullCfg, .full = full))
    {
        (void)EMBED_CALL(servers_path_out_err_msg_from_to.close, ServersPathOutErrMsgFromToCfg, .path = full,
                         .err_msg = &ignored);
    }
}

// the view's text sent to the server on a thread of the servers. That needs a view the server serves, with a text that
// changed since the server last took it
static void panels_sync_post(const PanelsCtx *args)
{
    (void)args;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    PanelsServeJob job = {.does = PANELS_SERVE_CHANGE};
    if ((key == EMBED_NULL) || !EMBED_CALL(view_full_type.serve, ViewFullTypeCfg, .key = key, .full_out = job.full))
    {
        return;
    }
    if (!EMBED_CALL(view_table.changed_clear, ViewCfg, .key = key))
    {
        return;
    }
    s_cli_servers_panels.changed = 0;
    VerbaLinea keyed = {job.key, EMBED_SIZEOF(job.key), 0ULL};
    mmgr_line_put(&keyed, key);
    if (mmgr_line_finish(&keyed) != 0ULL)
    {
        (void)EMBED_CALL(panels_serve_later, PanelsCtx, .job = &job);
    }
}

// the place where the view of the tab displayed rests, sent to the server on a thread of the servers. A view the server
// does not serve yet opens in its server first
EMBED_INLINE void panels_view_send(const PanelsCtx *args)
{
    (void)args;
    s_cli_servers_panels.view_due_ms = 0ULL;
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if (key == EMBED_NULL)
    {
        return;
    }
    PanelsServeJob job = {.does = PANELS_SERVE_VIEW};
    if (!EMBED_CALL(view_full_type.serve, ViewFullTypeCfg, .key = key, .full_out = job.full))
    {
        // a view opens in its server once, the first time it rests
        if (!cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_cli_servers_panels.open_key, .cap = NAME_MAX_LEN}))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = s_cli_servers_panels.open_key,
                .src = key,
                .bytes = (embed_word)cellul.len(&(CatenaFinitaCfg){.src = key, .cap = NAME_MAX_LEN - 1u}) + 1u});
            EMBED_CALL(panels_open_send, PanelsCtx, .key = key);
        }
        return;
    }
    const unsigned long long first = s_cli_servers_panels.view_top;
    const unsigned int rows = s_cli_servers_panels.rows;
    unsigned long long last = first + ((rows > 0u) ? (rows - 1u) : 0u);
    last = ((s_cli_servers_panels.view_lines > 0ULL) && (last >= s_cli_servers_panels.view_lines))
               ? (s_cli_servers_panels.view_lines - 1ULL)
               : last;
    // a line of a text a view shows is below 2^32
    job.first = (unsigned int)first;
    job.last = (unsigned int)last;
    job.openers = EMBED_CALL(document_key_line.openers, DocumentKeyLineCfg, .key = key, .line = job.first,
                             .opener = job.opener, .max_u32 = CLI_PANELS_OPENERS);
    if (EMBED_CALL(panels_serve_later, PanelsCtx, .job = &job))
    {
        s_cli_servers_panels.view_sent = 1;
        s_cli_servers_panels.view_rows = rows;
        VerbaLinea sent = {s_cli_servers_panels.sent_key, EMBED_SIZEOF(s_cli_servers_panels.sent_key), 0ULL};
        mmgr_line_put(&sent, key);
        (void)mmgr_line_finish(&sent);
    }
}

// a frame of a view put in place. For the view displayed, the panels follow its cursor, its top line, its lines and
// its rows. Where the cursor or the view moved, the panels ask the server again
static void panels_drawn(const ViewDrawn *args)
{
    const char *const key = EMBED_CALL(panels_viewed_key, PanelsCtx, .at = 0u);
    if ((key == EMBED_NULL) || !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->key, .cap = NAME_MAX_LEN}))
    {
        return;
    }
    s_cli_servers_panels.rows = args->rows;
    s_cli_servers_panels.cursor = args->cursor;
    // the server has where this view rests: the view sent is this one, at this top and these rows
    const int rested =
        s_cli_servers_panels.view_sent && (s_cli_servers_panels.view_top == args->top) &&
        (s_cli_servers_panels.view_rows == args->rows) &&
        cellul.eq(&(CatenaFinitaCfg){
            .src = s_cli_servers_panels.sent_key, .other = key, .cap = EMBED_SIZEOF(s_cli_servers_panels.sent_key)});
    s_cli_servers_panels.view_top = args->top;
    s_cli_servers_panels.view_lines = args->lines;
    if (!rested)
    {
        s_cli_servers_panels.view_sent = 0;
        s_cli_servers_panels.view_due_ms = clock_milliseconds() + CLI_PANELS_VIEW_REST_MS;
    }
    EMBED_CALL(panels_completion_follow, PanelsCtx, .key = key);
    EMBED_CALL(panels_hints_follow, PanelsCtx, .key = key);
    EMBED_CALL(panels_sync_post, PanelsCtx, .at = 0u);
    if (s_cli_servers_panels.completion_wanted)
    {
        EMBED_CALL(panels_completion_ask, PanelsCtx, .at = 0u);
    }
    const int moved = (args->cursor.line != s_cli_servers_panels.signature_position.line) ||
                      (args->cursor.col != s_cli_servers_panels.signature_position.col);
    if (s_cli_servers_panels.signature_displayed && !s_cli_servers_panels.signature_asking && moved)
    {
        EMBED_CALL(panels_signature_ask, PanelsCtx, .at = 0u);
    }
}

unsigned long long servers_panels_due_ms(void)
{
    const unsigned long long dues[] = {s_cli_servers_panels.hover_due_ms,  s_cli_servers_panels.hover_take_ms,
                                       s_cli_servers_panels.hover_hide_ms, s_cli_servers_panels.signature_due_ms,
                                       s_cli_servers_panels.view_due_ms,   s_cli_servers_panels.hints_due_ms};
    unsigned long long earliest = 0ULL;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(dues) / EMBED_SIZEOF(dues[0])); at += 1u)
    {
        earliest = ((dues[at] != 0ULL) && ((earliest == 0ULL) || (dues[at] < earliest))) ? dues[at] : earliest;
    }
    return earliest;
}

// What the panels show, as the step compares it before and after: the hover and its place, the list open, and the
// signature. A step that changes none of it owes no frame.
typedef struct
{
    int hover_displayed;
    unsigned long long hover_length;
    unsigned long long hover_line;
    unsigned long long hover_from;
    unsigned long long hover_to;
    int completion_open;
    int signature_displayed;
} PanelsShown;

// what the panels show now
EMBED_INLINE PanelsShown panels_shown(const PanelsCtx *args)
{
    (void)args;
    return (PanelsShown){s_cli_servers_panels.hover_displayed,    s_cli_servers_panels.hover_length,
                         s_cli_servers_panels.hover_line,         s_cli_servers_panels.hover_from,
                         s_cli_servers_panels.hover_to,           s_cli_servers_panels.completion_open,
                         s_cli_servers_panels.signature_displayed};
}

int servers_panels_step(void)
{
    const unsigned long long now_ms = clock_milliseconds();
    const PanelsShown before = EMBED_CALL(panels_shown, PanelsCtx, .at = 0u);
    int asked = 0;
    EMBED_CALL(panels_hover_answers_taken, PanelsCtx, .at = 0u);
    // The view thread takes an answer still to come at the next deadline, until CLI_PANELS_HOVER_ANSWER_MS after the
    // ask
    if ((s_cli_servers_panels.hover_take_ms != 0ULL) && (now_ms >= s_cli_servers_panels.hover_take_ms))
    {
        s_cli_servers_panels.hover_take_ms =
            ((now_ms - s_cli_servers_panels.hover_asked_ms) < CLI_PANELS_HOVER_ANSWER_MS)
                ? now_ms + CLI_PANELS_HOVER_TAKE_MS
                : 0ULL;
    }
    if ((s_cli_servers_panels.hover_hide_ms != 0ULL) && (now_ms >= s_cli_servers_panels.hover_hide_ms))
    {
        EMBED_CALL(panels_hover_hide, PanelsCtx, .at = 0u);
    }
    if ((s_cli_servers_panels.hover_due_ms != 0ULL) && (now_ms >= s_cli_servers_panels.hover_due_ms))
    {
        s_cli_servers_panels.hover_due_ms = 0ULL;
        s_cli_servers_panels.hover_ask += 1ULL;
        EMBED_CALL(panels_hover_ask, PanelsCtx, .at = 0u);
    }
    if ((s_cli_servers_panels.signature_due_ms != 0ULL) && (now_ms >= s_cli_servers_panels.signature_due_ms))
    {
        s_cli_servers_panels.signature_due_ms = 0ULL;
        EMBED_CALL(panels_signature_ask, PanelsCtx, .at = 0u);
        // a signature asked for anew can change what it shows while it stays displayed
        asked = s_cli_servers_panels.signature_displayed;
    }
    if ((s_cli_servers_panels.view_due_ms != 0ULL) && (now_ms >= s_cli_servers_panels.view_due_ms))
    {
        EMBED_CALL(panels_view_send, PanelsCtx, .at = 0u);
    }
    // hints that came or went change the editor's rows
    asked = EMBED_CALL(panels_hints_step, PanelsCtx, .at = 0u) || asked;
    const PanelsShown after = EMBED_CALL(panels_shown, PanelsCtx, .at = 0u);
    // The step compares member by member. The padding of PanelsShown holds no set value, and a compare of its bytes can
    // differ where no member changed
    return asked || (before.hover_displayed != after.hover_displayed) || (before.hover_length != after.hover_length) ||
           (before.hover_line != after.hover_line) || (before.hover_from != after.hover_from) ||
           (before.hover_to != after.hover_to) || (before.completion_open != after.completion_open) ||
           (before.signature_displayed != after.signature_displayed);
}

// the views' moments the panels take: each frame put in place, and each view about to close. A view opens in its
// server as it first rests, not as it opens
static const ViewWatcher s_panels_watcher = {panels_drawn, EMBED_NULL, panels_closing};

void servers_panels_begin(const ServersPanelsCfg *args)
{
    s_cli_servers_panels.root = args->root;
    panels_hover_ring_positioned();
    // the two list cells, the one displayed and the one built, each taken once at its max
    if (s_cli_servers_panels.completion == EMBED_NULL)
    {
        s_cli_servers_panels.completion =
            g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(PanelsCompletion), g_servers_owner);
    }
    if (s_cli_servers_panels.completion_built == EMBED_NULL)
    {
        s_cli_servers_panels.completion_built =
            g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(PanelsCompletion), g_servers_owner);
    }
    view_watch(&(ViewAtCfg){.watcher = &s_panels_watcher});
}

void servers_panels_end(void)
{
    view_watch(&(ViewAtCfg){.watcher = EMBED_NULL});
    servers_panels_hide();
    // every answer pushed and not taken goes back with the panels
    EMBED_CALL(panels_hover_answers_taken, PanelsCtx, .at = 0u);
    panels_hints_ended();
    (void)g_platform_guard->movable_buf_release(s_cli_servers_panels.completion, g_servers_owner);
    s_cli_servers_panels.completion = EMBED_NULL;
    (void)g_platform_guard->movable_buf_release(s_cli_servers_panels.completion_built, g_servers_owner);
    s_cli_servers_panels.completion_built = EMBED_NULL;
    s_cli_servers_panels.root = EMBED_NULL;
}

int servers_panels_hover(const ServersPanelsCfg *args)
{
    if (!s_cli_servers_panels.hover_displayed)
    {
        return 0;
    }
    *args->hover_out =
        (HoverPanel){s_cli_servers_panels.hover_text, s_cli_servers_panels.hover_length,
                     s_cli_servers_panels.hover_line, s_cli_servers_panels.hover_from, s_cli_servers_panels.hover_to};
    return 1;
}

int servers_panels_completion(const ServersPanelsCfg *args)
{
    // the prefix copied into the panels' own bytes, which the caller reads before the next read
    static char s_prefix[CLI_PANELS_WORD];
    PanelsListHead head = {0};
    const int opened = s_cli_servers_panels.completion_open && (s_cli_servers_panels.completion != EMBED_NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    }
    if (!opened || (head.count == 0u))
    {
        return 0;
    }
    const unsigned int rows =
        ((head.count - head.first) < COMPLETION_ROWS) ? (head.count - head.first) : COMPLETION_ROWS;
    memor.cpy(&(MemoriaCfg){.dst = s_prefix, .src = head.prefix, .bytes = head.prefix_length + 1ULL});
    *args->panel = (CompletionPanel){head.line, head.from, s_prefix, head.count, head.first, rows, head.chosen};
    return 1;
}

int servers_panels_completion_row(const ServersPanelsCfg *args)
{
    // the texts of the row `args->row` copied out of the cell into the rows' own bytes, one set for each row displayed.
    // The caller reads them before the list changes
    static char s_label[COMPLETION_ROWS][CLI_PANELS_LABEL_MAX];
    static char s_type[COMPLETION_ROWS][CLI_PANELS_TYPE_MAX];
    static char s_detail[COMPLETION_ROWS][CLI_PANELS_DETAIL_MAX];
    PanelsListHead head = {0};
    const int opened = s_cli_servers_panels.completion_open && (s_cli_servers_panels.completion != EMBED_NULL);
    if (opened)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_servers_panels.completion, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    }
    if ((args->row >= COMPLETION_ROWS) || !opened || ((head.first + args->row) >= head.count))
    {
        return 0;
    }
    PanelsItem item;
    {
        unsigned int ranked_at = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, ranked) +
                                          ((unsigned long long)(head.first + args->row) * EMBED_SIZEOF(ranked_at)),
                                .dst = &ranked_at,
                                .bytes = EMBED_SIZEOF(ranked_at)});
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, item) +
                                          ((unsigned long long)ranked_at * EMBED_SIZEOF(PanelsItem)),
                                .dst = &item,
                                .bytes = EMBED_SIZEOF(PanelsItem)});
    }
    if (item.label_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + item.label,
                                .dst = s_label[args->row],
                                .bytes = item.label_length});
    }
    s_label[args->row][item.label_length] = '\0';
    if (item.type_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + item.type,
                                .dst = s_type[args->row],
                                .bytes = item.type_length});
    }
    s_type[args->row][item.type_length] = '\0';
    if (item.detail_length != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_servers_panels.completion,
                                .offset = EMBED_OFFSETOF(PanelsCompletion, text) + item.detail,
                                .dst = s_detail[args->row],
                                .bytes = item.detail_length});
    }
    s_detail[args->row][item.detail_length] = '\0';
    // the prefix marks a label it starts, case aside; a prefix is far inside what an unsigned int represents
    *args->out =
        (CompletionRow){s_label[args->row],
                        item.label_length,
                        s_type[args->row],
                        s_detail[args->row],
                        item.detail_length,
                        ((head.prefix_length > 0ULL) && (item.score >= 4u)) ? (unsigned int)head.prefix_length : 0u};
    return 1;
}

const SignaturePanel *servers_panels_signature(void)
{
    return s_cli_servers_panels.signature_displayed ? &s_cli_servers_panels.signature.panel : EMBED_NULL;
}
