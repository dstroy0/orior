// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_command.c: the calls of cli_comms_command.h, with the steps that only they take
#include "cli_comms_command.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/network/comms/comms.h"
#include "../../../../includes/network/comms/comms_internal.h"
#include "../../../../includes/network/comms/interface_internal.h"
#include "../../../../includes/network/comms/interface_serve.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/program/machine/net.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../requests/requests.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

// what a command chooses: the view it shows, or none
#define COMMAND_NO_VIEW 0xffffffffu

// A command of the Comms pane: its name, and the view of the pane it shows, COMMAND_NO_VIEW for none
typedef struct
{
    const char *name;
    unsigned int view;
} CommsCommand;

// The shown view: its key and its path, each a copy out of the views table in a buffer of the record's own. EMBED_NULL
// where no view shows. Also its cursor's line
typedef struct
{
    const char *key;
    const char *path;
    unsigned long long line;
    char key_text[NAME_MAX_LEN];
    char path_text[PATH_MAX_LEN];
} CommsShown;

static const CommsCommand s_commands[] = {
    {"send-request", COMMS_VIEW_REQUESTS},
    {"copy-as-curl", COMMAND_NO_VIEW},
    {"private-environment", COMMAND_NO_VIEW},
    {"network", COMMS_VIEW_NETWORK},
    {"network-off", COMMAND_NO_VIEW},
    {"report-issue", COMMS_VIEW_REPORT},
    {"remote-rejoin", COMMAND_NO_VIEW},
    {"remote-copy-address", COMMAND_NO_VIEW},
    {"input", COMMAND_NO_VIEW},
    {"comms-channels", COMMS_VIEW_CHANNELS},
    {"comms-requests", COMMS_VIEW_REQUESTS},
    {"comms-refresh", COMMAND_NO_VIEW},
    {"switch-environment", COMMAND_NO_VIEW},
};

typedef struct
{
    const char *path;
    VerbaLinea *out;
    CommsShown *displayed_out;
} CommsCommandCtx;

EMBED_INLINE void command_environment(const CommsCommandCfg *args);
EMBED_INLINE void command_input(const CommsCommandCfg *args);
EMBED_INLINE int command_displayed(const CommsCommandCtx *args);
EMBED_INLINE int command_private(const CommsCommandCtx *args);

// The environment of the Requests view that the word `<number>` names, 0 for none and 1 for the first. A word that is
// not a number, or a number past the last environment, chooses nothing
EMBED_INLINE void command_environment(const CommsCommandCfg *args)
{
    if (args->count == 0u)
    {
        return;
    }
    const char *const word = args->words[0];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    if ((size == 0ULL) || (end != size) || (number > (unsigned long long)(0xffffffffu - CLI_REQUESTS_CHOICE_ENV)))
    {
        return;
    }
    // the number is less than an unsigned int counts past the first environment's choice, and the pane refuses a
    // number past its last environment
    EMBED_CALL(cli_requests_pane.env, CliRequestsPaneCfg, .at = CLI_REQUESTS_CHOICE_ENV + (unsigned int)number);
}

// The input of the fonts that sends the macros of text entry. Its word turns on the input of that name, or `off` turns
// it off. A notice says the input that is on. With no word, the notice also names the inputs of the loaded fonts
EMBED_INLINE void command_input(const CommsCommandCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if ((args->count != 0u) &&
        !EMBED_CALL(plugins_font.input_choose, PluginsFontCfg, .name = args->words[0], .err_msg = &err_msg))
    {
        if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        return;
    }
    char on[FONT_PROGRAM_NAME];
    char names[ERR_MSG_MAX_LEN];
    VerbaLinea listed = {names, EMBED_SIZEOF(names), 0ULL};
    EMBED_CALL(plugins_font.inputs, PluginsFontCfg, .err_msg = &listed, .name_out = on);
    (void)mmgr_line_finish(&listed);
    command_line_message_put(&(MessageCfg){.id = (args->count != 0u) ? "plugins-font.input-on" : "plugins-font.inputs",
                                           .out = &err_msg,
                                           .names = (const char *const[]){"name", "names"},
                                           .values = (const char *const[]){on, names},
                                           .count = 2u});
    if (mmgr_line_finish(&err_msg) != 0ULL)
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 0});
    }
}

// the shown view's key, its path and its cursor's line into `displayed_out`. 1, or 0 where no view shows
EMBED_INLINE int command_displayed(const CommsCommandCtx *args)
{
    CommsShown *const displayed_out = args->displayed_out;
    const int displayed = editor_view_displayed();
    if (displayed < 0)
    {
        return 0;
    }
    // the view displayed is among the views: its key and path copied into the displayed record's own buffers
    const int named =
        editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_out->key_text}) &&
        view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_out->path_text});
    displayed_out->key = named ? displayed_out->key_text : EMBED_NULL;
    displayed_out->path = named ? displayed_out->path_text : EMBED_NULL;
    Position cursor = {0ULL, 0ULL};
    const int placed = (displayed_out->key != EMBED_NULL) && EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg,
                                                                        .key = displayed_out->key, .cursor = &cursor);
    displayed_out->line = cursor.line;
    return placed && (displayed_out->path != EMBED_NULL);
}

// the reader's private environment file beside the file at `path`, written into `out` as its path in the tree. The call
// makes it where none is. 1, or 0 where it could not
EMBED_INLINE int command_private(const CommsCommandCtx *args)
{
    char written[PATH_MAX_LEN + 8u];
    VerbaLinea quoted = {written, EMBED_SIZEOF(written), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_requests_text_table.private_init, CliRequestsTextCfg, .root = command_line_root(),
                    .path = args->path, .out = &quoted, .err_msg = &err_msg) ||
        !mmgr_line_ok(&quoted))
    {
        return 0;
    }
    // the call writes the path as a JSON string, with its characters read through a tree of this call alone
    Json read = {0};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &read, .text = written,
                   .size = quoted.at, .err_msg = &err_msg, .owner = g_comms_owner);
    unsigned long long length = 0ULL;
    const char *const characters = (root != JSON_NONE)
                                       ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                    .json_read = &read, .node = root, .length_pointer = &length)
                                       : EMBED_NULL;
    if (characters != EMBED_NULL)
    {
        (void)mmgr_line_put_n(args->out, characters, length);
    }
    g_platform_guard->buf_release(read.node, g_comms_owner);
    return characters != EMBED_NULL;
}

int cli_comms_step(const CliCommsStepCfg *args)
{
    const int listed = EMBED_CALL(comms_pane.step, CommsPaneCfg, .displayed = args->displayed, .force = args->force,
                                  .now_ms = args->now_ms);
    const int requests = EMBED_CALL(comms_pane.view, CommsPaneCfg, .at = 0u) == COMMS_VIEW_REQUESTS;
    const int stepped = EMBED_CALL(cli_requests_pane.step, CliRequestsPaneCfg, .root = args->root,
                                   .now_ms = args->now_ms, .displayed = args->displayed && requests);
    return listed || stepped;
}

int comms_command_run(const CommsCommandCfg *args)
{
    unsigned int found = EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]);
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        found =
            cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_commands[at].name, .cap = 32ULL}) ? at : found;
    }
    if (found == EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]))
    {
        return 0;
    }
    const CommsCommand *const command = &s_commands[found];
    const char *const root = command_line_root();
    // a view chosen, or the layer listed again, reads the layer at once
    if (command->view != COMMAND_NO_VIEW)
    {
        EMBED_CALL(comms_pane.choose, CommsPaneCfg, .view = command->view);
        (void)cli_comms_step(&(CliCommsStepCfg){.root = root, .displayed = 1, .force = 1});
        *args->displayed_out = 1;
    }
    CommsShown displayed = {EMBED_NULL, EMBED_NULL, 0ULL};
    const int on_view = EMBED_CALL(command_displayed, CommsCommandCtx, .displayed_out = &displayed);
    switch (found)
    {
    case 0u:
        if (on_view)
        {
            (void)EMBED_CALL(cli_requests_pane.send, CliRequestsPaneCfg, .root = root, .path = displayed.path,
                             .key = displayed.key, .line = displayed.line);
        }
        return 1;
    case 1u:
        if (on_view)
        {
            (void)EMBED_CALL(cli_requests_pane.curl, CliRequestsPaneCfg, .root = root, .path = displayed.path,
                             .key = displayed.key, .line = displayed.line, .out = args->clipboard);
        }
        return 1;
    case 2u:
        if (on_view)
        {
            (void)EMBED_CALL(command_private, CommsCommandCtx, .path = displayed.path, .out = args->open_out);
        }
        return 1;
    case 4u: {
        // on or off by its word, else turned from what it is
        const char *const first_word = (args->count != 0u) ? args->words[0] : "";
        const int on = cellul.eq(&(CatenaFinitaCfg){.src = first_word, .other = "on", .cap = 8ULL});
        const int off = cellul.eq(&(CatenaFinitaCfg){.src = first_word, .other = "off", .cap = 8ULL});
        EMBED_CALL(machine_net.disable, NetCfg, .off = on || (!off && !net_is_disable()));
        return 1;
    }
    case 8u:
        EMBED_CALL(command_input, CommsCommandCfg, .words = args->words, .count = args->count);
        return 1;
    case 11u:
        (void)cli_comms_step(&(CliCommsStepCfg){.root = root, .displayed = 1, .force = 1});
        *args->displayed_out = 1;
        return 1;
    case 12u:
        EMBED_CALL(command_environment, CommsCommandCfg, .words = args->words, .count = args->count);
        return 1;
    default:
        return 1;
    }
}
