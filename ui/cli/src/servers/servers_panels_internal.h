// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_panels_internal.h: what the files of the panels share. It holds the panels' defines and types, their
// state that two files read, and the calls that one file makes into another (servers_panels.c)
#ifndef CLI_SERVERS_PANELS_INTERNAL_H
#define CLI_SERVERS_PANELS_INTERNAL_H
#include "../text/sort.h"
#include "embed_types.h"
#include "../../../../includes/servers/servers.h"

#include "../code/references.h"
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/command_line/rings.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/plugins/plugins.h"
#include "../remote/remote_symbols.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "../../../../includes/servers/servers_internal.h"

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
// how long Go to Definition and the hints wait on the tree's first reading. Then each answers with what the walk read
#define CLI_PANELS_DEFINITION_WAIT_MS 10000ULL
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
    CliSignatureStore signature;
    int signature_displayed;
    unsigned long long signature_due_ms;
    CliPosition signature_position;
    int signature_asking;
    CliPosition cursor;
    int changed;
    unsigned long long view_due_ms;
    int view_sent;
    unsigned long long view_top;
    unsigned int view_rows;
    unsigned long long view_lines;
    char open_key[CLI_NAME_MAX_LEN];
    char sent_key[CLI_NAME_MAX_LEN];
    const char *root;
    unsigned int rows;
    // The hints that the window asks for, as CLI_HINTS_TYPES and CLI_HINTS_PARAMETERS set them. The time of the ask
    // once the view rests, 0 for none, and the number of the ask. Then the text's serial, the view's key and the lines
    // of the last ask. Last, whether the hints shown changed since the last step
    unsigned int hints_wanted;
    unsigned long long hints_due_ms;
    unsigned long long hints_ask;
    unsigned long long hints_serial;
    char hints_key[CLI_NAME_MAX_LEN];
    unsigned long long hints_first;
    unsigned long long hints_last;
    int hints_changed;
} Panels;

// A hover ask: the ask it answers, the word and the tree, and the word's place. The asker's line for the Markdown, NULL
// where the asker wants none, and the bytes the call writes. Whether the tree's walk still ran as the ask found no
// declaration. The view's key and its file's tree path, whose language the answer keeps to. The first declaration the
// ask finds, where Go to Definition goes: its file, its line and the word's column on that line. Whether the ask found
// one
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
    char path[CLI_PATH_MAX_LEN];
    char defined[CLI_PATH_MAX_LEN];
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
    CliPosition cursor;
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
    CliServerItems *server;
    unsigned long long line;
    unsigned long long from;
    int on_server;
    unsigned int at;
    const CliSignaturePanel *own;
    const CliSignaturePanel *panel;
    PanelsHoverAsk *hover_ask;
    unsigned long long size;
    const char *word;
    const char *path;
    PanelsListHead *head;
    unsigned long long max;
    unsigned int *length_out;
    const PanelsServeJob *job;
} PanelsCtx;

// The state that more than one of the servers_panels files reads. The file that defines each one describes it
extern Panels g_cli_servers_panels;

// The calls that one of the servers_panels files makes into another. The file that defines each one describes it
void panels_hover_ring_positioned(void);
const char *panels_viewed_key(const PanelsCtx *args);
int panels_word_byte(const PanelsCtx *args);
void panels_hover_hide(const PanelsCtx *args);
void panels_completion_close(const PanelsCtx *args);
void panels_signature_hide(const PanelsCtx *args);
void panels_hover_answers_taken(const PanelsCtx *args);
void panels_hover_ask(const PanelsCtx *args);
void panels_completion_rank(const PanelsCtx *args);
void panels_completion_scrolled(const PanelsCtx *args);
void panels_snippet_write(const PanelsCtx *args);
int panels_item_put(const PanelsCtx *args);
void panels_hints_follow(const PanelsCtx *args);
void panels_hints_ask(const PanelsCtx *args);
void panels_hints_answers_taken(const PanelsCtx *args);
int panels_hints_step(const PanelsCtx *args);
void panels_hints_ended(void);

#endif
