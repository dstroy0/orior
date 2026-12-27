// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// split_commands.c: the split of the editor. The views know which of them is on display and which is beside it. This
// module adds how the two halves lie, and which half has the view on display
#include "split_commands.h"

#include "place_commands.h"
#include "tab_commands.h"
#include "view_opens.h"

#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/window/frame.h"

static CliSplit s_split;
// the views of the two halves as the last step found them, -1 for none, and whether a command changed the split since
static int s_displayed = -1;
static int s_beside = -1;
static int s_changed;
static int s_shown;

static int split_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

static void split_set(int mode, int second)
{
    s_changed = s_changed || (mode != s_split.mode) || (second != s_split.second);
    s_split = (CliSplit){mode, second};
}

void cli_split_commands_begin(void)
{
    s_split = (CliSplit){FRAME_SPLIT_OFF, 0};
    s_displayed = -1;
    s_beside = -1;
    s_changed = 0;
    s_shown = 0;
}

const CliSplit *cli_split_commands(void)
{
    return &s_split;
}

int cli_split_commands_shown_taken(void)
{
    const int shown = s_shown;
    s_shown = 0;
    return shown;
}

int cli_split_commands_step(void)
{
    const int displayed = editor_view_displayed();
    const int beside = view_beside();
    const int moved = (displayed != s_displayed) || (beside != s_beside);
    if (moved)
    {
        const int traded = (beside >= 0) && (displayed != beside) && (displayed == s_beside) && (beside == s_displayed);
        const int open = (s_split.mode != FRAME_SPLIT_OFF) ? s_split.mode : FRAME_SPLIT_RIGHT;
        s_displayed = displayed;
        s_beside = beside;
        split_set((beside >= 0) ? open : FRAME_SPLIT_OFF, (beside >= 0) && (traded ? !s_split.second : s_split.second));
    }
    const int changed = moved || s_changed;
    s_changed = 0;
    return changed;
}

void cli_split_commands_move(void)
{
    const int beside = view_beside();
    if (beside < 0)
    {
        return;
    }
    if (beside != editor_view_displayed())
    {
        view_beside_swap();
        return;
    }
    split_set(s_split.mode, !s_split.second);
}

// The split open to the right or down. The view beside is the tab that the word names, where that tab is not on
// display. Else it is the view on display before, or the view on display where there is none
static int split_open(const CliViewCommandsCfg *args)
{
    const int down = split_is(args->name, "split-down") || split_is(args->name, "tab-split-down");
    const int tab = split_is(args->name, "tab-split-right") || split_is(args->name, "tab-split-down");
    const int displayed = editor_view_displayed();
    const int last = editor_view_last();
    const unsigned int at = (tab && (args->count != 0u)) ? cli_tab_commands_at(args->words[0]) : editor_view_count();
    // the count of views is far inside what an int counts
    const int beside =
        ((at < editor_view_count()) && ((int)at != displayed)) ? (int)at : ((last >= 0) ? last : displayed);
    if (beside < 0)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("editor.no-file"), .failed = 1});
        return 0;
    }
    if (view_beside() < 0)
    {
        view_beside_show(&(ViewAtCfg){.at = (unsigned int)beside});
    }
    split_set(down ? FRAME_SPLIT_DOWN : FRAME_SPLIT_RIGHT, s_split.second);
    return 1;
}

// The file `path` of the tree on display. 1, or 0 with a notice where it does not open. A far file waits for its text,
// and the window opens it as the text comes
static int split_file(const char *path)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_place_commands_left();
    const int opened =
        view_file_open(command_line_root(), path, CLI_VIEW_OPENS_ROWS, CLI_VIEW_OPENS_COLUMNS, EMBED_NULL, &err_msg);
    if (opened == VIEW_FILE_WAITS)
    {
        return cli_view_opens_file(path);
    }
    if (opened < 0)
    {
        const int known = mmgr_line_finish(&err_msg) != 0ULL;
        notice_post(
            &(NoticesCfg){.text = known ? why : command_line_message("window-notice.cannot-open-file"), .failed = 1});
        return 0;
    }
    cli_place_commands_came();
    s_shown = 1;
    return 1;
}

// The file of the word on display in the other half, with the keys, and the view on display before beside it. With no
// word the view on display before that one goes there. A file of the other half trades places as it shows, and the step
// then turns the halves
static int split_side(const CliViewCommandsCfg *args)
{
    const int before = view_beside();
    const int displayed = editor_view_displayed();
    const int last = editor_view_last();
    if ((args->count != 0u) && !split_file(args->words[0]))
    {
        return 0;
    }
    if ((args->count == 0u) && (last >= 0))
    {
        view_show(&(ViewAtCfg){.at = (unsigned int)last});
    }
    const int opened = editor_view_displayed();
    if ((displayed >= 0) && (opened >= 0) && (opened != displayed) && (opened != before))
    {
        const int open = s_split.mode != FRAME_SPLIT_OFF;
        view_beside_show(&(ViewAtCfg){.at = (unsigned int)displayed});
        split_set(open ? s_split.mode : FRAME_SPLIT_RIGHT, open ? !s_split.second : 1);
    }
    return 1;
}

static int split_turned(const CliViewCommandsCfg *args)
{
    (void)args;
    cli_split_commands_move();
    return 1;
}

static int split_shut(const CliViewCommandsCfg *args)
{
    (void)args;
    view_beside_close();
    return 1;
}

int cli_split_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"join-all-editor-groups", split_shut},
        {"move-editor-into-next-group", split_turned},
        {"open-to-the-side", split_side},
        {"split-down", split_open},
        {"split-right", split_open},
        {"tab-split-down", split_open},
        {"tab-split-right", split_open},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (split_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
