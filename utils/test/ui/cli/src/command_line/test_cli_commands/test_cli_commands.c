// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/cli_commands.c
//
// Its cases come from the first suite test_commands.
//
// test_commands.c: the checks of the command catalog and of the menus.
//
// Menu words and commands are unique, and a command is one word. The commands of a job menu are not job paths. An item
// requires each <argument> outside brackets. A menu gets a new serial as it opens, and keeps it while it is open.
#include "ui/cli/src/command_line/commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliItem s_items[CLI_ITEMS_MAX];

static char s_words[CLI_MENUS_MAX][CLI_LABEL_MAX_LEN];

// the item with `args` requires `needed` arguments
static void assert_arguments_required(unsigned int needed, const char *args)
{
    CliItem item = {0};
    item.args = args;
    TEST_ASSERT_EQUAL_UINT_MESSAGE(
        needed, EMBED_CALL(cli_commands_item.item_words_need, CliCommandsItemCfg, .item_read = &item), args);
}

void setUp(void)
{
    cli_unity_begun();
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &err_msg));
}

void tearDown(void)
{
}

// the item of the list `list` whose command is `command`, into `item_out`: 1, or 0 where the list has none
static int list_item(unsigned int list, const char *command, CliItem *item_out)
{
    const unsigned int count = cli_menu_rows(&(CliMenusCfg){.list = list, .items = s_items, .capacity = CLI_ITEMS_MAX});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((s_items[at].command != NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = s_items[at].command, .other = command, .cap = CLI_POOL_BYTES}))
        {
            *item_out = s_items[at];
            return 1;
        }
    }
    return 0;
}

void test_no_two_menus_share_a_word(void)
{
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        EMBED_CALL(cli_commands_menu_word.menu_word, CliCommandsMenuWordCfg, .menu = menu, .word_out = s_words[menu]);
        for (unsigned int before = 0u; before < menu; before += 1u)
        {
            TEST_ASSERT_FALSE_MESSAGE(
                cellul.eq(&(CatenaFinitaCfg){.src = s_words[before], .other = s_words[menu], .cap = CLI_POOL_BYTES}),
                s_words[menu]);
        }
    }
}

void test_no_menu_lists_a_command_twice(void)
{
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        const unsigned int items = EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = CLI_ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            for (unsigned int before = 0u; before < at; before += 1u)
            {
                TEST_ASSERT_FALSE_MESSAGE(cellul.eq(&(CatenaFinitaCfg){.src = s_items[before].command,
                                                                       .other = s_items[at].command,
                                                                       .cap = CLI_POOL_BYTES}),
                                          s_items[at].command);
            }
        }
    }
}

void test_every_command_is_one_word(void)
{
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        const unsigned int items = EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = CLI_ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            TEST_ASSERT_NULL_MESSAGE(
                cellul.chr(&(CatenaFinitaCfg){.src = s_items[at].command, .cap = CLI_POOL_BYTES, .byte = ' '}),
                s_items[at].command);
        }
    }
}

void test_no_command_of_a_job_menu_is_a_job_path(void)
{
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        char group[1][CLI_LABEL_MAX_LEN];
        if (EMBED_CALL(cli_commands_menu_groups.menu_groups, CliCommandsMenuGroupsCfg, .menu = menu, .groups = group,
                       .capacity = 1u) == 0u)
        {
            continue;
        }
        const unsigned int items = EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = CLI_ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            TEST_ASSERT_NULL_MESSAGE(
                cellul.chr(&(CatenaFinitaCfg){.src = s_items[at].command, .cap = CLI_POOL_BYTES, .byte = '/'}),
                s_items[at].command);
        }
    }
}

void test_an_item_that_is_on_or_off_reads_the_name_of_its_state_and_every_other_none(void)
{
    unsigned int found = 0u;
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        const unsigned int items = EMBED_CALL(cli_commands_menu_capacity.menu_items, CliCommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = CLI_ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            if (cellul.eq(&(CatenaFinitaCfg){.src = s_items[at].command, .other = "split", .cap = CLI_POOL_BYTES}))
            {
                TEST_ASSERT_EQUAL_STRING("terminal-split", s_items[at].checks);
                found += 1u;
            }
            else if (cellul.eq(
                         &(CatenaFinitaCfg){.src = s_items[at].command, .other = "toggle", .cap = CLI_POOL_BYTES}))
            {
                TEST_ASSERT_EQUAL_STRING("", s_items[at].checks);
                found += 1u;
            }
        }
    }
    TEST_ASSERT_EQUAL_UINT(2u, found);
}

void test_arguments_outside_brackets_are_required(void)
{
    assert_arguments_required(2u, "<file> <line> [condition [hits [message]]]");
}

void test_arguments_inside_brackets_are_optional(void)
{
    assert_arguments_required(0u, "[folder]");
}

void test_a_choice_counts_as_one_argument(void)
{
    assert_arguments_required(2u, "<bar|menu|pane> <percent>");
}

void test_a_required_argument_after_an_optional_group_is_required(void)
{
    assert_arguments_required(1u, "[<from> [<words>]] <place>");
}

void test_the_preferences_list_the_terminals_folder_and_lines_as_settings(void)
{
    unsigned int preferences = cli_menus();
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        preferences = cellul.eq(&(CatenaFinitaCfg){.src = cli_menu_title_text(&(CliMenusCfg){.menu = menu}),
                                                   .other = "Preferences",
                                                   .cap = CLI_POOL_BYTES})
                          ? menu
                          : preferences;
    }
    TEST_ASSERT_LESS_THAN_UINT(cli_menus(), preferences);
    CliItem terminal;
    TEST_ASSERT_TRUE(list_item(cli_menu_list(&(CliMenusCfg){.menu = preferences}), "terminal", &terminal));
    TEST_ASSERT_NOT_EQUAL_UINT(0u, terminal.list);
    CliItem folder;
    TEST_ASSERT_TRUE(list_item(terminal.list, "folder", &folder));
    TEST_ASSERT_TRUE(folder.setting);
    TEST_ASSERT_EQUAL_STRING("[path]", folder.args);
    CliItem lines;
    TEST_ASSERT_TRUE(list_item(terminal.list, "lines", &lines));
    TEST_ASSERT_TRUE(lines.setting);
    TEST_ASSERT_EQUAL_STRING("<count>", lines.args);
}

void test_a_menu_is_found_by_its_word_and_names_its_title_word_and_split(void)
{
    unsigned int menu = 0u;
    char title[CLI_LABEL_MAX_LEN];
    char word[CLI_LABEL_MAX_LEN];
    char split[CLI_LABEL_MAX_LEN];
    TEST_ASSERT_TRUE(cli_menu_by_name(&(CliCommandsWordCfg){.word_text = "help", .menu_pointer = &menu}));
    cli_menu_title(&(CliCommandsMenuTitleCfg){.menu = menu, .title = title});
    TEST_ASSERT_EQUAL_STRING("Help", title);
    cli_menu_word(&(CliCommandsMenuWordCfg){.menu = menu, .word_out = word});
    TEST_ASSERT_EQUAL_STRING("help", word);
    cli_menu_split(&(CliCommandsMenuSplitCfg){.menu = menu, .split = split});
    TEST_ASSERT_TRUE(cli_menu_displayed(&(CliMenusCfg){.menu = menu}));
    TEST_ASSERT_FALSE(cli_menu_by_name(&(CliCommandsWordCfg){.word_text = "nonesuch", .menu_pointer = &menu}));
}

void test_a_menus_items_are_counted_and_read_into_a_cell_sized_for_them(void)
{
    unsigned int menu = 0u;
    TEST_ASSERT_TRUE(cli_menu_by_name(&(CliCommandsWordCfg){.word_text = "help", .menu_pointer = &menu}));
    const unsigned int count = cli_menu_items_count(&(CliMenusCfg){.menu = menu});
    TEST_ASSERT_GREATER_THAN_UINT(2u, count);
    const unsigned int list = cli_menu_list(&(CliMenusCfg){.menu = menu});
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(count, cli_rows_count(&(CliMenusCfg){.list = list}));
    CliItem *const items = cli_items_alloc(&(CliMenusCfg){.count = count});
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_UINT(
        count, cli_menu_items(&(CliCommandsMenuCapacityCfg){.menu = menu, .items = items, .capacity = count}));
    TEST_ASSERT_EQUAL_STRING("keys", items[0].command);
    cli_items_release(&(CliMenusCfg){.items = items, .count = count});
    TEST_ASSERT_NULL(cli_items_alloc(&(CliMenusCfg){.count = 0u}));
}

void test_a_menus_command_a_chains_item_and_a_setting_node_are_found_by_their_words(void)
{
    unsigned int help = 0u;
    unsigned int preferences = 0u;
    CliItem item;
    TEST_ASSERT_TRUE(cli_menu_by_name(&(CliCommandsWordCfg){.word_text = "help", .menu_pointer = &help}));
    TEST_ASSERT_TRUE(cli_menu_command(&(CliCommandsMenuCfg){.menu = help, .word_text = "keys", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("Keyboard Shortcuts", item.label);
    TEST_ASSERT_FALSE(cli_menu_command(&(CliCommandsMenuCfg){.menu = help, .word_text = "nonesuch", .item = &item}));
    TEST_ASSERT_TRUE(
        cli_menu_by_name(&(CliCommandsWordCfg){.word_text = CLI_SETTINGS_MENU, .menu_pointer = &preferences}));
    CliItem terminal;
    TEST_ASSERT_TRUE(
        cli_menu_command(&(CliCommandsMenuCfg){.menu = preferences, .word_text = "terminal", .item = &terminal}));
    TEST_ASSERT_TRUE(
        cli_item_command(&(CliCommandsMenuCfg){.list = terminal.list, .word_text = "lines", .item = &item}));
    TEST_ASSERT_TRUE(item.setting);
    TEST_ASSERT_TRUE(cli_setting_node(&(CliCommandsMenuCfg){.word_text = "terminal.lines", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("lines", item.command);
    TEST_ASSERT_FALSE(cli_setting_node(&(CliCommandsMenuCfg){.word_text = "terminal.nonesuch", .item = &item}));
    TEST_ASSERT_TRUE(
        cli_chain_item(&(CliCommandsMenuCfg){.menu = preferences, .word_text = "terminal.folder", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("[path]", item.args);
}
