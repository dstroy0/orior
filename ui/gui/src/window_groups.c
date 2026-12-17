// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_groups.c: the groups of the tabs. A tab goes into a group by name and comes out of it. A group folds, takes
// another name, lets its tabs go, or closes them. The tabs of a group stay next to each other in the row. Thus a tab
// that joins a group moves after its last tab, and a tab that leaves a group moves after it first
#include "../../../includes/messages/messages.h"
#include "window_internal.h"

// whether the tab `at` is in the group `name`
EMBED_INLINE int window_group_holds(const GuiWindowCtx *args)
{
    char group[CLI_VIEW_GROUP];
    return cli_view_group_at(&(CliViewAtCfg){.at = args->at, .group_out = group}) && (group[0] != '\0') &&
           cellul.eq(&(CatenaFinitaCfg){.src = group, .other = args->name, .cap = CLI_VIEW_GROUP});
}

// the first tab of the group `name`, or the count of the tabs where no tab is in it
EMBED_INLINE unsigned int window_group_first(const GuiWindowCtx *args)
{
    const unsigned int count = cli_view_count();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = args->name))
        {
            return at;
        }
    }
    return count;
}

// the last tab of the group `name`, or the count of the tabs where no tab is in it
EMBED_INLINE unsigned int window_group_last(const GuiWindowCtx *args)
{
    const unsigned int count = cli_view_count();
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at - 1u, .name = args->name))
        {
            return at - 1u;
        }
    }
    return count;
}

// The tab `at` moved after the last tab of its group, where it is in a group. Thus the group's other tabs stay next to
// each other when the tab leaves. Gives the tab's place after the move
EMBED_INLINE unsigned int window_group_leave(const GuiWindowCtx *args)
{
    char group[CLI_VIEW_GROUP];
    if (!cli_view_group_at(&(CliViewAtCfg){.at = args->at, .group_out = group}) || (group[0] == '\0'))
    {
        return args->at;
    }
    const unsigned int last = EMBED_CALL(window_group_last, GuiWindowCtx, .name = group);
    if ((last > args->at) && (last < cli_view_count()))
    {
        cli_view_move(&(CliViewAtCfg){.at = args->at, .to = last});
        return last;
    }
    return args->at;
}

// each tab of the group `name` folded where `on`, else unfolded
EMBED_INLINE void window_group_fold(const GuiWindowCtx *args)
{
    const unsigned int count = cli_view_count();
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = args->name))
        {
            cli_view_group_set(&(CliViewAtCfg){.at = at, .group = args->name, .on = args->on});
        }
    }
}

// The tab `at` put in the group `name`, after the group's last tab where the group has tabs. The group unfolds. Thus
// the tab that joins it shows
EMBED_INLINE void window_group_join(const GuiWindowCtx *args)
{
    if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = args->at, .name = args->name))
    {
        return;
    }
    unsigned int at = EMBED_CALL(window_group_leave, GuiWindowCtx, .at = args->at);
    const unsigned int last = EMBED_CALL(window_group_last, GuiWindowCtx, .name = args->name);
    if (last < cli_view_count())
    {
        const unsigned int to = (at < last) ? last : (last + 1u);
        cli_view_move(&(CliViewAtCfg){.at = at, .to = to});
        at = to;
    }
    cli_view_group_set(&(CliViewAtCfg){.at = at, .group = args->name, .on = 0});
    EMBED_CALL(window_group_fold, GuiWindowCtx, .name = args->name, .on = 0);
}

// 1 where the name `name` fits a group's bound, else 0 with a notice that tells why
EMBED_INLINE int window_group_fits(const GuiWindowCtx *args)
{
    if (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_VIEW_GROUP}) < CLI_VIEW_GROUP)
    {
        return 1;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "files.path-too-long",
                                     .out = &err_msg,
                                     .names = (const char *const[]){"path"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : args->name, .failed = 1});
    return 0;
}

// The group `name` with the name `value`. Where a group has that name already, it takes the tabs of `name` after its
// own. Else each tab keeps its fold
EMBED_INLINE void window_group_rename(const GuiWindowCtx *args)
{
    const unsigned int count = cli_view_count();
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->value, .cap = CLI_VIEW_GROUP}))
    {
        return;
    }
    if (EMBED_CALL(window_group_last, GuiWindowCtx, .name = args->value) < count)
    {
        // Each join takes one tab out of `name`. Thus the loop ends
        unsigned int at = EMBED_CALL(window_group_first, GuiWindowCtx, .name = args->name);
        while (at < count)
        {
            EMBED_CALL(window_group_join, GuiWindowCtx, .at = at, .name = args->value);
            at = EMBED_CALL(window_group_first, GuiWindowCtx, .name = args->name);
        }
        return;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = args->name))
        {
            cli_view_group_set(
                &(CliViewAtCfg){.at = at, .group = args->value, .on = cli_view_folded(&(CliViewAtCfg){.at = at})});
        }
    }
}

int window_group_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const int joins = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-group");
    const int leaves = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-ungroup");
    const int folds = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-fold");
    const int renames = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-rename");
    const int lets_go = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-ungroup");
    const int closes = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "group-close");
    if (!joins && !leaves && !folds && !renames && !lets_go && !closes)
    {
        return 0;
    }
    // the file or the group comes first, and a join and a rename take a group's name after it
    if (args->count == 0u)
    {
        (void)EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        return 1;
    }
    if ((joins || renames) && (args->count == 1u))
    {
        (void)EMBED_CALL(window_words_rest_ask, GuiWindowCtx, .window = window, .name = name, .words = args->words);
        return 1;
    }
    if ((joins || renames) && !EMBED_CALL(window_group_fits, GuiWindowCtx, .name = args->words[1]))
    {
        return 1;
    }
    const char *const first = args->words[0];
    const unsigned int count = cli_view_count();
    if (joins || leaves)
    {
        const unsigned int at = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = first);
        if ((at < count) && joins)
        {
            EMBED_CALL(window_group_join, GuiWindowCtx, .at = at, .name = args->words[1]);
        }
        else if (at < count)
        {
            cli_view_group_set(
                &(CliViewAtCfg){.at = EMBED_CALL(window_group_leave, GuiWindowCtx, .at = at), .group = "", .on = 0});
        }
    }
    else if (folds)
    {
        // `on` or `off` sets the fold, and no word turns it over
        const unsigned int at = EMBED_CALL(window_group_first, GuiWindowCtx, .name = first);
        const char *const word = (args->count > 1u) ? args->words[1] : "";
        const int on = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "on");
        const int off = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "off");
        EMBED_CALL(window_group_fold, GuiWindowCtx, .name = first,
                   .on = on || (!off && (at < count) && !cli_view_folded(&(CliViewAtCfg){.at = at})));
    }
    else if (renames)
    {
        EMBED_CALL(window_group_rename, GuiWindowCtx, .name = first, .value = args->words[1]);
    }
    else if (lets_go)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at, .name = first))
            {
                cli_view_group_set(&(CliViewAtCfg){.at = at, .group = "", .on = 0});
            }
        }
    }
    else
    {
        // each tab of the group closed once, the last first. A changed one waits on a second close
        for (unsigned int at = count; at > 0u; at -= 1u)
        {
            if (EMBED_CALL(window_group_holds, GuiWindowCtx, .at = at - 1u, .name = first))
            {
                EMBED_CALL(window_tab_close, GuiWindowCtx, .window = window, .at = at - 1u);
            }
        }
    }
    cli_view_session_save(&(CliViewAtCfg){.root = cli_command_line_root()});
    window->pending = 1;
    return 1;
}

void window_group_press(const GuiWindowCtx *args)
{
    char group[CLI_VIEW_GROUP];
    if (cli_view_group_at(&(CliViewAtCfg){.at = args->at, .group_out = group}) && (group[0] != '\0'))
    {
        const char *const words[1] = {group};
        (void)EMBED_CALL(window_group_run, GuiWindowCtx, .window = args->window, .name = "group-fold", .words = words,
                         .count = 1u);
    }
}

int window_group_menu(const GuiWindowCtx *args)
{
    static const char *const s_items[] = {"group-fold", "group-rename", "group-ungroup", "group-close"};
    // the rows run with the group's name, copied into the window thread's own buffer, which is while the menu is
    static char s_menu_group[CLI_VIEW_GROUP];
    if (!cli_view_group_at(&(CliViewAtCfg){.at = args->at, .group_out = s_menu_group}) || (s_menu_group[0] == '\0'))
    {
        return 0;
    }
    cli_menus_own_begin();
    for (unsigned int each = 0u; each < sizeof(s_items) / sizeof(s_items[0]); each += 1u)
    {
        (void)cli_menus_own_named(&(CliMenusCfg){.command = s_items[each], .item_args = s_menu_group});
    }
    return 1;
}
