// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comms_command.c: the catalog's Comms commands run by name. Each runs on the request that the shown view's cursor is
// in, where it takes one. Thus the window reaches all of them through one entry
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/machine/net.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../requests/requests.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/comms/comms_internal.h"

// what a command chooses: the view it shows, or none
#define COMMAND_NO_VIEW 0xffffffffu

// A command of the Comms pane: its name, and the view of the pane it shows, COMMAND_NO_VIEW for none
typedef struct
{
    const char *name;
    unsigned int view;
} CommsCommand;

// The shown view: its key and its path, each a copy out of the views table in a buffer of the record's own. NULL where
// no view shows. Also its cursor's line
typedef struct
{
    const char *key;
    const char *path;
    unsigned long long line;
    char key_text[CLI_NAME_MAX_LEN];
    char path_text[CLI_PATH_MAX_LEN];
} CommsShown;

static const CommsCommand s_commands[] = {
    {"send-request", CLI_COMMS_VIEW_REQUESTS},
    {"copy-as-curl", COMMAND_NO_VIEW},
    {"private-environment", COMMAND_NO_VIEW},
    {"network", CLI_COMMS_VIEW_NETWORK},
    {"network-off", COMMAND_NO_VIEW},
    {"report-issue", CLI_COMMS_VIEW_REPORT},
    {"remote-rejoin", COMMAND_NO_VIEW},
    {"remote-copy-address", COMMAND_NO_VIEW},
    {"input", COMMAND_NO_VIEW},
    {"comms-channels", CLI_COMMS_VIEW_CHANNELS},
    {"comms-requests", CLI_COMMS_VIEW_REQUESTS},
    {"comms-refresh", COMMAND_NO_VIEW},
    {"switch-environment", COMMAND_NO_VIEW},
};

// The environment of the Requests view that the word `<number>` names, 0 for none and 1 for the first. A word that is
// not a number, or a number past the last environment, chooses nothing
EMBED_INLINE void command_environment(const CliCommsCommandCfg *args)
{
    if (args->count == 0u)
    {
        return;
    }
    const char *const word = args->words[0];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = CLI_NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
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
EMBED_INLINE void command_input(const CliCommsCommandCfg *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if ((args->count != 0u) &&
        !EMBED_CALL(cli_plugins_font.input_choose, CliPluginsFontCfg, .name = args->words[0], .err_msg = &err_msg))
    {
        if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        return;
    }
    char on[FONT_PROGRAM_NAME];
    char names[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea listed = {names, sizeof(names), 0ULL};
    EMBED_CALL(cli_plugins_font.inputs, CliPluginsFontCfg, .err_msg = &listed, .name_out = on);
    (void)mmgr_line_finish(&listed);
    cli_message_put(&(CliMessageCfg){.id = (args->count != 0u) ? "plugins-font.input-on" : "plugins-font.inputs",
                                     .out = &err_msg,
                                     .names = (const char *const[]){"name", "names"},
                                     .values = (const char *const[]){on, names},
                                     .count = 2u});
    if (mmgr_line_finish(&err_msg) != 0ULL)
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 0});
    }
}

typedef struct
{
    const char *path;
    VerbaLinea *out;
    CommsShown *displayed_out;
} CommsCommandCtx;

// the shown view's key, its path and its cursor's line into `displayed_out`. 1, or 0 where no view shows
EMBED_INLINE int command_displayed(const CommsCommandCtx *args)
{
    CommsShown *const displayed_out = args->displayed_out;
    const int displayed = cli_view_displayed();
    if (displayed < 0)
    {
        return 0;
    }
    // the view displayed is among the views: its key and path copied into the displayed record's own buffers
    const int named =
        cli_view_key(&(CliViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_out->key_text}) &&
        cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_out->path_text});
    displayed_out->key = named ? displayed_out->key_text : NULL;
    displayed_out->path = named ? displayed_out->path_text : NULL;
    CliPosition cursor = {0ULL, 0ULL};
    const int placed = (displayed_out->key != NULL) && EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg,
                                                                  .key = displayed_out->key, .cursor = &cursor);
    displayed_out->line = cursor.line;
    return placed && (displayed_out->path != NULL);
}

// the reader's private environment file beside the file at `path`, written into `out` as its path in the tree. The call
// makes it where none is. 1, or 0 where it could not
EMBED_INLINE int command_private(const CommsCommandCtx *args)
{
    char written[CLI_PATH_MAX_LEN + 8u];
    VerbaLinea quoted = {written, sizeof(written), 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_requests_text_table.private_init, CliRequestsTextCfg, .root = cli_command_line_root(),
                    .path = args->path, .out = &quoted, .err_msg = &err_msg) ||
        !mmgr_line_ok(&quoted))
    {
        return 0;
    }
    // the call writes the path as a JSON string, with its characters read through a tree of this call alone
    CliJson read = {0};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &read,
                   .text = written, .size = quoted.at, .err_msg = &err_msg, .owner = g_cli_comms_owner);
    unsigned long long length = 0ULL;
    const char *const characters = (root != CLI_JSON_NONE)
                                       ? EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                    .json_read = &read, .node = root, .length_pointer = &length)
                                       : NULL;
    if (characters != NULL)
    {
        (void)mmgr_line_put_n(args->out, characters, length);
    }
    g_platform_guard->buf_release(read.node, g_cli_comms_owner);
    return characters != NULL;
}

int cli_comms_command_run(const CliCommsCommandCfg *args)
{
    unsigned int found = sizeof(s_commands) / sizeof(s_commands[0]);
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
    {
        found =
            cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_commands[at].name, .cap = 32ULL}) ? at : found;
    }
    if (found == sizeof(s_commands) / sizeof(s_commands[0]))
    {
        return 0;
    }
    const CommsCommand *const command = &s_commands[found];
    const char *const root = cli_command_line_root();
    // a view chosen, or the layer listed again, reads the layer at once
    if (command->view != COMMAND_NO_VIEW)
    {
        EMBED_CALL(cli_comms_pane.choose, CliCommsPaneCfg, .view = command->view);
        (void)EMBED_CALL(cli_comms_pane.step, CliCommsPaneCfg, .root = root, .displayed = 1, .force = 1);
        *args->displayed_out = 1;
    }
    CommsShown displayed = {NULL, NULL, 0ULL};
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
        EMBED_CALL(cli_net.disable, CliNetCfg, .off = on || (!off && !cli_net_is_disable()));
        return 1;
    }
    case 8u:
        EMBED_CALL(command_input, CliCommsCommandCfg, .words = args->words, .count = args->count);
        return 1;
    case 11u:
        (void)EMBED_CALL(cli_comms_pane.step, CliCommsPaneCfg, .root = root, .displayed = 1, .force = 1);
        *args->displayed_out = 1;
        return 1;
    case 12u:
        EMBED_CALL(command_environment, CliCommsCommandCfg, .words = args->words, .count = args->count);
        return 1;
    default:
        return 1;
    }
}
