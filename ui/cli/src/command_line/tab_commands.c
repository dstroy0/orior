// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tab_commands.c: the commands of the tabs, of their groups and of the marked files, each a row of one table with its
// function. The tabs of a group stay next to each other in the row. Thus a tab that joins a group moves after its last
// tab, and a tab that leaves a group moves after it first
#include "tab_commands.h"

#include "view_opens.h"

#include "../editor/marks.h"
#include "../notebooks/notebook_cells.h"

#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"

// what the commands ask of the window
static unsigned int s_wish;

static int tab_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

unsigned int cli_tab_commands_at(const char *key)
{
    const unsigned int count = editor_view_count();
    char read[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((editor_view_key(&(ViewAtCfg){.at = at, .key_out = read}) &&
             cellul.eq(&(CatenaFinitaCfg){.src = read, .other = key, .cap = NAME_MAX_LEN})) ||
            (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) &&
             cellul.eq(&(CatenaFinitaCfg){.src = path, .other = key, .cap = PATH_MAX_LEN})))
        {
            return at;
        }
    }
    return count;
}

int cli_tab_commands_changed(const char *key)
{
    return EMBED_CALL(view_table.modified, ViewCfg, .key = key) ||
           EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = key);
}

void cli_tab_commands_close(unsigned int at)
{
    char key[NAME_MAX_LEN];
    if (!editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}))
    {
        return;
    }
    if (cli_tab_commands_changed(key) && !view_closing(&(ViewAtCfg){.at = at}))
    {
        view_closing_set(&(ViewAtCfg){.at = at, .closing = 1});
        return;
    }
    if (EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = key))
    {
        EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = key);
    }
    view_file_close(&(ViewAtCfg){.at = at});
    s_wish |= CLI_TAB_WISH_SHOWN;
}

// the tab that the first word of the command names into `at_out`. 1, or 0 where no tab has the file
static int tab_named(const CliViewCommandsCfg *args, unsigned int *at_out)
{
    *at_out = cli_tab_commands_at((args->count != 0u) ? args->words[0] : "");
    return *at_out < editor_view_count();
}

// the question for the words of the command, where its file has no tab
static int tab_asked(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
}

// the tab on display closed, or the tab named
static int tab_close(const CliViewCommandsCfg *args)
{
    if (tab_is(args->name, "tab-close"))
    {
        unsigned int named = 0u;
        if (!tab_named(args, &named))
        {
            return tab_asked(args);
        }
        cli_tab_commands_close(named);
        return 1;
    }
    // the view on display is among the views where it is not negative
    const int displayed = editor_view_displayed();
    if (displayed >= 0)
    {
        cli_tab_commands_close((unsigned int)displayed);
    }
    return 1;
}

// each tab closed once, the last first, but the one named where the command keeps it
static int tab_close_all(const CliViewCommandsCfg *args)
{
    const int others = tab_is(args->name, "tab-close-others");
    unsigned int kept = editor_view_count();
    if (others && !tab_named(args, &kept))
    {
        return tab_asked(args);
    }
    // a close moves only the tabs after the one closed, and thus the place of the one kept stays
    for (unsigned int at = editor_view_count(); at > 0u; at -= 1u)
    {
        if ((at - 1u) != kept)
        {
            cli_tab_commands_close(at - 1u);
        }
    }
    return 1;
}

// the view that was on display before the one now shown again
static int tab_previous(const CliViewCommandsCfg *args)
{
    (void)args;
    const int last = editor_view_last();
    if (last >= 0)
    {
        view_show(&(ViewAtCfg){.at = (unsigned int)last});
        s_wish |= CLI_TAB_WISH_SHOWN;
    }
    return 1;
}

// whether the tab `at` is in the group `name`
static int group_holds(unsigned int at, const char *name)
{
    char group[VIEW_GROUP];
    return view_group_at(&(ViewAtCfg){.at = at, .group_out = group}) && (group[0] != '\0') &&
           cellul.eq(&(CatenaFinitaCfg){.src = group, .other = name, .cap = VIEW_GROUP});
}

// the first tab of the group `name`, or the count of the tabs where no tab is in it
static unsigned int group_first(const char *name)
{
    const unsigned int count = editor_view_count();
    unsigned int at = 0u;
    while ((at < count) && !group_holds(at, name))
    {
        at += 1u;
    }
    return at;
}

// the last tab of the group `name`, or the count of the tabs where no tab is in it
static unsigned int group_last(const char *name)
{
    const unsigned int count = editor_view_count();
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        if (group_holds(at - 1u, name))
        {
            return at - 1u;
        }
    }
    return count;
}

// The tab `at` moved after the last tab of its group, where it is in a group. Thus the other tabs of the group stay
// next to each other as the tab leaves. The result is the place of the tab after the move
static unsigned int group_leave(unsigned int at)
{
    char group[VIEW_GROUP];
    if (!view_group_at(&(ViewAtCfg){.at = at, .group_out = group}) || (group[0] == '\0'))
    {
        return at;
    }
    const unsigned int last = group_last(group);
    if ((last > at) && (last < editor_view_count()))
    {
        editor_view_move(&(ViewAtCfg){.at = at, .to = last});
        return last;
    }
    return at;
}

// each tab of the group `name` folded where `on` is 1, or unfolded
static void group_fold(const char *name, int on)
{
    const unsigned int count = editor_view_count();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (group_holds(at, name))
        {
            view_group_set(&(ViewAtCfg){.at = at, .group = name, .on = on});
        }
    }
}

// the tab `at` put in the group `name` after its last tab, out of the group that it is in. The group unfolds
static void group_join(unsigned int tab, const char *name)
{
    if (group_holds(tab, name))
    {
        return;
    }
    unsigned int at = group_leave(tab);
    const unsigned int last = group_last(name);
    if (last < editor_view_count())
    {
        const unsigned int to = (at < last) ? last : (last + 1u);
        editor_view_move(&(ViewAtCfg){.at = at, .to = to});
        at = to;
    }
    view_group_set(&(ViewAtCfg){.at = at, .group = name, .on = 0});
    group_fold(name, 0);
}

// whether the name `name` fits a group. A notice says so where it does not
static int group_fits(const char *name)
{
    if (cellul.len(&(CatenaFinitaCfg){.src = name, .cap = VIEW_GROUP}) < VIEW_GROUP)
    {
        return 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "files.path-too-long",
                                           .out = &err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){name},
                                           .count = 1u});
    notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : name, .failed = 1});
    return 0;
}

// the group `name` with the name `to`, or each of its tabs in the group `to` where there is one
static void group_renamed(const char *name, const char *to)
{
    const unsigned int count = editor_view_count();
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = to, .cap = VIEW_GROUP}))
    {
        return;
    }
    if (group_last(to) < count)
    {
        // Each join takes one tab out of `name`. Thus the loop ends
        for (unsigned int at = group_first(name); at < count; at = group_first(name))
        {
            group_join(at, to);
        }
        return;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (group_holds(at, name))
        {
            view_group_set(&(ViewAtCfg){.at = at, .group = to, .on = view_folded(&(ViewAtCfg){.at = at})});
        }
    }
}

static int tab_group(const CliViewCommandsCfg *args)
{
    unsigned int at = 0u;
    if (!tab_named(args, &at))
    {
        return tab_asked(args);
    }
    if (!group_fits(args->words[1]))
    {
        return 0;
    }
    group_join(at, args->words[1]);
    return 1;
}

static int tab_ungroup(const CliViewCommandsCfg *args)
{
    unsigned int at = 0u;
    if (!tab_named(args, &at))
    {
        return tab_asked(args);
    }
    view_group_set(&(ViewAtCfg){.at = group_leave(at), .group = "", .on = 0});
    return 1;
}

// the group folded or unfolded by its word `on` or `off`, or turned to the other state with no word
static int tab_group_fold(const CliViewCommandsCfg *args)
{
    const unsigned int at = group_first(args->words[0]);
    const int folded = (at < editor_view_count()) && view_folded(&(ViewAtCfg){.at = at});
    group_fold(args->words[0], EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words + 1,
                                          .count = args->count - 1u, .on = folded));
    return 1;
}

static int tab_group_rename(const CliViewCommandsCfg *args)
{
    if (!group_fits(args->words[1]))
    {
        return 0;
    }
    group_renamed(args->words[0], args->words[1]);
    return 1;
}

static int tab_group_ungroup(const CliViewCommandsCfg *args)
{
    const unsigned int count = editor_view_count();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (group_holds(at, args->words[0]))
        {
            view_group_set(&(ViewAtCfg){.at = at, .group = "", .on = 0});
        }
    }
    return 1;
}

// each tab of the group closed once, the last first. A changed one waits for a second close
static int tab_group_close(const CliViewCommandsCfg *args)
{
    for (unsigned int at = editor_view_count(); at > 0u; at -= 1u)
    {
        if (group_holds(at - 1u, args->words[0]))
        {
            cli_tab_commands_close(at - 1u);
        }
    }
    return 1;
}

// the file named, or the file on display, marked, or no longer marked where it was
static int tab_mark(const CliViewCommandsCfg *args)
{
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int displayed = editor_view_displayed();
    const int named = args->count != 0u;
    // the view on display is among the views where it is not negative
    if (!named && ((displayed < 0) || !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path})))
    {
        return 1;
    }
    if (EMBED_CALL(cli_marks.toggle, CliMarksCfg, .path = named ? args->words[0] : path, .err_msg = &err_msg) < 0)
    {
        const int said = mmgr_line_finish(&err_msg) != 0ULL;
        notice_post(
            &(NoticesCfg){.text = said ? why : command_line_message("window-notice.cannot-mark-file"), .failed = 1});
    }
    return 1;
}

// the marked file named moved up among the marks, or no longer marked
static int tab_mark_moved(const CliViewCommandsCfg *args)
{
    if (args->count != 0u)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        (void)(tab_is(args->name, "mark-up")
                   ? EMBED_CALL(cli_marks.up, CliMarksCfg, .path = args->words[0], .err_msg = &err_msg)
                   : EMBED_CALL(cli_marks.let_go, CliMarksCfg, .path = args->words[0], .err_msg = &err_msg));
    }
    return 1;
}

// the marked files as the rows of a menu, each with its place from 1 and its path
static int tab_marks(const CliViewCommandsCfg *args)
{
    (void)args;
    if (cli_marks_count() == 0u)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("marks.none"), .failed = 0});
        return 1;
    }
    char path[PATH_MAX_LEN];
    menus_own_begin();
    for (unsigned int at = 0u; EMBED_CALL(cli_marks.at, CliMarksCfg, .at = at, .path_out = path); at += 1u)
    {
        char label[PATH_MAX_LEN + 8u];
        VerbaLinea line = {label, EMBED_SIZEOF(label), 0ULL};
        mmgr_line_decimal(&line, at + 1u, 1u);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, path);
        (void)mmgr_line_finish(&line);
        menus_own_row(&(MenusCfg){.item = &(CommandLineItem){label, "file-open", "", path, "", "", 0, 0, 0, 0, 0u}});
    }
    s_wish |= CLI_TAB_WISH_MENU;
    return 1;
}

// The marked file at the place that the digit of the name gives, 1 to 9, left for the view to open. 1, or 0 where the
// name has no such digit
static int tab_mark_opened(const char *name)
{
    if (!cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "mark-", .cap = LABEL_MAX_LEN}) || (name[5] < '1') ||
        (name[5] > '9') || (name[6] != '\0'))
    {
        return 0;
    }
    char path[PATH_MAX_LEN];
    // the place of the digit is 0 to 8, far inside what an unsigned int counts
    if (EMBED_CALL(cli_marks.at, CliMarksCfg, .at = (unsigned int)(name[5] - '1'), .path_out = path))
    {
        (void)cli_view_opens_file(path);
    }
    return 1;
}

unsigned int cli_tab_commands_wish_taken(void)
{
    const unsigned int wish = s_wish;
    s_wish = 0u;
    return wish;
}

int cli_tab_commands_command(const CliViewCommandsCfg *args)
{
    // `least` is the count of the words that the command needs. The session of the tree saves after one of a group
    static const struct
    {
        const char *name;
        unsigned int least;
        int group;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"close-all", 0u, 0, tab_close_all},
        {"close-editor", 0u, 0, tab_close},
        {"group-close", 1u, 1, tab_group_close},
        {"group-fold", 1u, 1, tab_group_fold},
        {"group-rename", 2u, 1, tab_group_rename},
        {"group-ungroup", 1u, 1, tab_group_ungroup},
        {"mark-file", 0u, 0, tab_mark},
        {"mark-let-go", 0u, 0, tab_mark_moved},
        {"mark-up", 0u, 0, tab_mark_moved},
        {"marked-files", 0u, 0, tab_marks},
        {"previous-used-editor", 0u, 0, tab_previous},
        {"tab-close", 0u, 0, tab_close},
        {"tab-close-others", 0u, 0, tab_close_all},
        {"tab-group", 2u, 1, tab_group},
        {"tab-mark", 0u, 0, tab_mark},
        {"tab-ungroup", 1u, 1, tab_ungroup},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (!tab_is(args->name, s_commands[at].name))
        {
            continue;
        }
        // the question keeps the word that the command has
        if (args->count < s_commands[at].least)
        {
            *args->ran_out = EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name,
                                        .given = (args->count != 0u) ? args->words[0] : EMBED_NULL);
            return 1;
        }
        *args->ran_out = s_commands[at].run(args);
        if (s_commands[at].group)
        {
            view_session_save(&(ViewAtCfg){.root = args->root});
        }
        return 1;
    }
    if (!tab_mark_opened(args->name))
    {
        return 0;
    }
    *args->ran_out = 1;
    return 1;
}
