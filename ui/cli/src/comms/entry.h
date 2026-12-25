// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry.h: the macros of text entry on the comms layer (entry.c). An input method sends what to show and what to
// commit as messages on the channels under input/. A font's key grants it those channels alone (plugins_font.c).
//
// The part `text entry` listens on every channel under input/. It keeps the text in composition, the candidate list
// and the candidate selected. The window shows the composition underlined at the cursor, and the list at the cursor's
// cell. A commit goes into the view on display as text typed there. Each body is a JSON object:
//
// | channel | body | what it does |
// |---|---|---|
// | `input/compose` | `{"text": "..."}` | the text in composition, not committed |
// | `input/candidates` | `{"items": ["...", ...]}` | the candidate list, the first selected |
// | `input/select` | `{"selected": n}` | the candidate `n` selected, from 0 |
// | `input/commit` | `{"text": "..."}` | the text committed in the place of the composition |
// | `input/cancel` | `{}` | the composition and the list let go |
//
// A commit and a cancel empty the composition and the list. A body that is no such object, a text past its bound, a
// list past its bound and a selection past the list are refusals. A refusal changes nothing, and the part keeps its
// count and its reason. The sender and the window share one thread. Thus a message changes the state between two draws
#ifndef ENTRY_H
#define ENTRY_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliEntryCfg CliEntryCfg;

// the grant of every channel under input/, the grant that a font's key sends on and the part listens on
#define CLI_ENTRY_GRANT                                                                                                \
    "input/"                                                                                                           \
    "*"

// The bytes of the composition with its end. Then the candidates of a list at most, and the bytes of one with its
// end. Then the tokens of a body's JSON at most
#define CLI_ENTRY_TEXT 256u
#define CLI_ENTRY_CANDIDATES 10u
#define CLI_ENTRY_CANDIDATE 64u
#define CLI_ENTRY_TOKENS 64u

// The reasons of a refusal. The first is none. Then a body that is no object of its channel, and a text or a list past
// its bound. Last, a selection past the list, and a commit with no view on display
#define CLI_ENTRY_TAKEN 0u
#define CLI_ENTRY_NOT_BODY 1u
#define CLI_ENTRY_LONG 2u
#define CLI_ENTRY_PAST_LIST 3u
#define CLI_ENTRY_NO_VIEW 4u

// The state of text entry: the composition, `length` bytes. Then the candidates, `candidates` of them, each with its
// bytes, and the one selected. Then the count of commits that went into a view. Last, the count of refusals and the
// reason of the last. `serial` moves at each change
typedef struct
{
    char compose[CLI_ENTRY_TEXT];
    unsigned long long length;
    char candidate[CLI_ENTRY_CANDIDATES][CLI_ENTRY_CANDIDATE];
    unsigned long long candidate_length[CLI_ENTRY_CANDIDATES];
    unsigned int candidates;
    unsigned int selected;
    unsigned long long commits;
    unsigned long long refused;
    unsigned int reason;
    unsigned long long serial;
} CliEntry;

// The part `text entry` registered, and it listens on every channel under input/: 1, or 0 with why given. A second
// open gives 1 and changes nothing. Then the part taken away, with the state emptied. Last, the state as it is
int cli_entry_open(const CliEntryCfg *args);
void cli_entry_close(void);
const CliEntry *cli_entry_state(void);

struct CliEntryCfg
{
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*open)(const CliEntryCfg *args);
} CliEntryNs;
EMBED_TABLE_LAYOUT(CliEntryNs, open);
EMBED_TABLE_STORAGE CliEntryNs cli_entry EMBED_UNUSED = {
    .open = cli_entry_open,
};
#endif
