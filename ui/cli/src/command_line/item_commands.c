// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// item_commands.c: the commands that run by their row of the menus. The row says that a command runs at a terminal or
// in the console, or that it needs the editor
#include "item_commands.h"

#include "command_job.h"

#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"

static char s_key[LABEL_MAX_LEN];
static int s_keyed;
static int s_terminal;

// the command of the command line begun in a tab of its own. 1, or 0 with a notice that says why not
static int item_started(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_command_job.start, CliCommandJobCfg, .name = args->name, .item = args->item,
                    .words = args->words, .count = args->count, .root = args->root, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
        return 0;
    }
    s_terminal = 1;
    return 1;
}

// Whether `name` is a command of the editor. The row of the menus says that it needs the editor, and the view says that
// it runs the name
static int item_edits(const char *name)
{
    CommandLineItem item;
    return menus_named(&(MenusCfg){.name = name, .item = &item}) && (item.needs != EMBED_NULL) &&
           cellul.eq(&(CatenaFinitaCfg){.src = item.needs, .other = "editor", .cap = LABEL_MAX_LEN}) &&
           view_command_known(&(ViewAtCfg){.key = name});
}

const char *cli_item_commands_key_taken(void)
{
    const int keyed = s_keyed;
    s_keyed = 0;
    return keyed ? s_key : EMBED_NULL;
}

int cli_item_commands_terminal_taken(void)
{
    const int terminal = s_terminal;
    s_terminal = 0;
    return terminal;
}

int cli_item_commands_command(const CliViewCommandsCfg *args)
{
    if (EMBED_CALL(cli_command_job.is, CliCommandJobCfg, .name = args->name, .item = args->item))
    {
        *args->ran_out = item_started(args);
        return 1;
    }
    if (!item_edits(args->name))
    {
        return 0;
    }
    // a command that the view knows is far inside the bytes of a label
    VerbaLinea line = {s_key, EMBED_SIZEOF(s_key), 0ULL};
    mmgr_line_put(&line, args->name);
    s_keyed = mmgr_line_finish(&line) != 0ULL;
    *args->ran_out = s_keyed;
    return 1;
}
