// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_entries.h: the calls of debug_pane.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in debug_pane.c.
#ifndef DEBUG_DEBUG_PANE_ENTRIES_H
#define DEBUG_DEBUG_PANE_ENTRIES_H
#include "../../../../includes/develop/debug/debug_pane.h"
#include "../../../../includes/develop/debug/debug_pane_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "debug_internal.h"
#include "debug_pane_answers.h"
#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

struct DebugDebugPaneCtx
{
    DebugPaneStore *store;
    const char *text;
    unsigned long long length;
    unsigned int type;
    int failed;
    const char *root;
    unsigned int at;
    DebugPaneEntry *entry_out;
    const DebugPaneEntry *entry;
    unsigned long long offset;
    char *text_out;
    unsigned long long capacity;
};

// what a step needs to act: the session stopped, running, stopped and stepping back, a start remembered, or followed
#define BAR_PAUSED 0u

#define BAR_RUNNING 1u

#define BAR_BACK 2u

#define BAR_LAST 3u

#define BAR_SESSION 4u

// A step: its command as the catalog lists it, and what it needs to act. Also the request it sends, EMBED_NULL for
// Restart and Stop. The step's label and keys are its catalog row's
typedef struct
{
    const char *command;
    unsigned int need;
    const char *how;
} BarStep;

static const BarStep s_steps[DEBUG_STEPS] = {
    {"continue", BAR_PAUSED, "continue"},
    {"pause", BAR_RUNNING, "pause"},
    {"step-over", BAR_PAUSED, "next"},
    {"step-into", BAR_PAUSED, "stepIn"},
    {"step-out", BAR_PAUSED, "stepOut"},
    {"step-back", BAR_BACK, "stepBack"},
    {"reverse-continue", BAR_BACK, "reverseContinue"},
    {"restart-debug", BAR_LAST, EMBED_NULL},
    {"stop-debug", BAR_SESSION, EMBED_NULL},
};

// `length` bytes of `text` put at the end of the store's text cell with an end after them. The code takes the cell anew
// at twice the live bytes where they outgrow it. Their offset, DEBUG_PANE_NONE where the cells cannot meet them
// (debug_pane.c)
unsigned long long debug_pane_text_put(const DebugDebugPaneCtx *args);

// an entry put after the store's last, all zero. The code takes the cell anew at twice its count where the entries
// outgrow it. Its place, DEBUG_PANE_NO_ENTRY where the cells cannot meet it
unsigned int debug_pane_entry_put(const DebugDebugPaneCtx *args);

// `length` bytes of the store's text at `offset` copied into `text_out` of `capacity` bytes with an end, cut to the
// capacity
void debug_pane_text_read(const DebugDebugPaneCtx *args);

// the store's cells released, with the store empty
void debug_pane_store_empty(const DebugDebugPaneCtx *args);

// a path that the adapter wrote, as the JSON string that the pane reads it as. It goes from the tree's top where it is
// under the tree that `context` carries, else as it came (debug_pane.c)
void debug_pane_path_written(const DebugPathWrittenCfg *args);

#endif
