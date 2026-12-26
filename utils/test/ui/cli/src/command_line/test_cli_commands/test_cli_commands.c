// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/command_line/command_line_commands.c
//
// Its cases come from the first suite test_commands.
//
// test_commands.c: the checks of the command catalog and of the menus.
//
// Menu words and commands are unique, and a command is one word. The commands of a job menu are not job paths. An item
// requires each <argument> outside brackets. A menu gets a new serial as it opens, and keeps it while it is open.
#include "includes/program/command_line/commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CommandLineItem s_items[ITEMS_MAX];

static char s_words[MENUS_MAX][LABEL_MAX_LEN];

// the item with `args` requires `needed` arguments
static void assert_arguments_required(unsigned int needed, const char *args)
{
    CommandLineItem item = {0};
    item.args = args;
    TEST_ASSERT_EQUAL_UINT_MESSAGE(
        needed, EMBED_CALL(commands_item.item_words_need, CommandsItemCfg, .item_read = &item), args);
}

void setUp(void)
{
    cli_unity_begun();
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
}

void tearDown(void)
{
}

// the item of the list `list` whose command is `command`, into `item_out`: 1, or 0 where the list has none
static int list_item(unsigned int list, const char *command, CommandLineItem *item_out)
{
    const unsigned int count =
        command_line_menu_rows(&(MenusCfg){.list = list, .items = s_items, .capacity = ITEMS_MAX});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((s_items[at].command != NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = s_items[at].command, .other = command, .cap = POOL_BYTES}))
        {
            *item_out = s_items[at];
            return 1;
        }
    }
    return 0;
}

void test_no_two_menus_share_a_word(void)
{
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = s_words[menu]);
        for (unsigned int before = 0u; before < menu; before += 1u)
        {
            TEST_ASSERT_FALSE_MESSAGE(
                cellul.eq(&(CatenaFinitaCfg){.src = s_words[before], .other = s_words[menu], .cap = POOL_BYTES}),
                s_words[menu]);
        }
    }
}

void test_no_menu_lists_a_command_twice(void)
{
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        const unsigned int items = EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            for (unsigned int before = 0u; before < at; before += 1u)
            {
                TEST_ASSERT_FALSE_MESSAGE(cellul.eq(&(CatenaFinitaCfg){.src = s_items[before].command,
                                                                       .other = s_items[at].command,
                                                                       .cap = POOL_BYTES}),
                                          s_items[at].command);
            }
        }
    }
}

void test_every_command_is_one_word(void)
{
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        const unsigned int items = EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            TEST_ASSERT_NULL_MESSAGE(
                cellul.chr(&(CatenaFinitaCfg){.src = s_items[at].command, .cap = POOL_BYTES, .byte = ' '}),
                s_items[at].command);
        }
    }
}

void test_no_command_of_a_job_menu_is_a_job_path(void)
{
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        char group[1][LABEL_MAX_LEN];
        if (EMBED_CALL(commands_menu_groups.menu_groups, CommandsMenuGroupsCfg, .menu = menu, .groups = group,
                       .capacity = 1u) == 0u)
        {
            continue;
        }
        const unsigned int items = EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            TEST_ASSERT_NULL_MESSAGE(
                cellul.chr(&(CatenaFinitaCfg){.src = s_items[at].command, .cap = POOL_BYTES, .byte = '/'}),
                s_items[at].command);
        }
    }
}

void test_an_item_that_is_on_or_off_reads_the_name_of_its_state_and_every_other_none(void)
{
    unsigned int found = 0u;
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        const unsigned int items = EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg,
                                              .menu = menu, .items = s_items, .capacity = ITEMS_MAX);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            if (cellul.eq(&(CatenaFinitaCfg){.src = s_items[at].command, .other = "split", .cap = POOL_BYTES}))
            {
                TEST_ASSERT_EQUAL_STRING("terminal-split", s_items[at].checks);
                found += 1u;
            }
            else if (cellul.eq(
                         &(CatenaFinitaCfg){.src = s_items[at].command, .other = "toggle", .cap = POOL_BYTES}))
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

void test_parts_joined_in_one_word_count_as_one_argument(void)
{
    assert_arguments_required(2u, "<number> <line>:<col>[-<line>:<col>]");
    assert_arguments_required(1u, "<x y|press|release>");
    assert_arguments_required(2u, "<line>:<col> <file>");
}

void test_a_required_argument_after_an_optional_group_is_required(void)
{
    assert_arguments_required(1u, "[<from> [<words>]] <place>");
}

void test_the_preferences_list_the_terminals_folder_and_lines_as_settings(void)
{
    unsigned int preferences = command_line_menus();
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        preferences = cellul.eq(&(CatenaFinitaCfg){.src = menu_title_text(&(MenusCfg){.menu = menu}),
                                                   .other = "Preferences",
                                                   .cap = POOL_BYTES})
                          ? menu
                          : preferences;
    }
    TEST_ASSERT_LESS_THAN_UINT(command_line_menus(), preferences);
    CommandLineItem terminal;
    TEST_ASSERT_TRUE(list_item(command_line_menu_list(&(MenusCfg){.menu = preferences}), "terminal", &terminal));
    TEST_ASSERT_NOT_EQUAL_UINT(0u, terminal.list);
    CommandLineItem folder;
    TEST_ASSERT_TRUE(list_item(terminal.list, "folder", &folder));
    TEST_ASSERT_TRUE(folder.setting);
    TEST_ASSERT_EQUAL_STRING("[path]", folder.args);
    CommandLineItem lines;
    TEST_ASSERT_TRUE(list_item(terminal.list, "lines", &lines));
    TEST_ASSERT_TRUE(lines.setting);
    TEST_ASSERT_EQUAL_STRING("<count>", lines.args);
}

void test_a_menu_is_found_by_its_word_and_names_its_title_word_and_split(void)
{
    unsigned int menu = 0u;
    char title[LABEL_MAX_LEN];
    char word[LABEL_MAX_LEN];
    char split[LABEL_MAX_LEN];
    TEST_ASSERT_TRUE(command_line_menu_by_name(&(CommandsWordCfg){.word_text = "help", .menu_pointer = &menu}));
    command_line_menu_title(&(CommandsMenuTitleCfg){.menu = menu, .title = title});
    TEST_ASSERT_EQUAL_STRING("Help", title);
    command_line_menu_word(&(CommandsMenuWordCfg){.menu = menu, .word_out = word});
    TEST_ASSERT_EQUAL_STRING("help", word);
    command_line_menu_split(&(CommandsMenuSplitCfg){.menu = menu, .split = split});
    TEST_ASSERT_TRUE(menu_displayed(&(MenusCfg){.menu = menu}));
    TEST_ASSERT_FALSE(command_line_menu_by_name(&(CommandsWordCfg){.word_text = "nonesuch", .menu_pointer = &menu}));
}

void test_a_menus_items_are_counted_and_read_into_a_cell_sized_for_them(void)
{
    unsigned int menu = 0u;
    TEST_ASSERT_TRUE(command_line_menu_by_name(&(CommandsWordCfg){.word_text = "help", .menu_pointer = &menu}));
    const unsigned int count = menu_items_count(&(MenusCfg){.menu = menu});
    TEST_ASSERT_GREATER_THAN_UINT(2u, count);
    const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu});
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(count, command_line_rows_count(&(MenusCfg){.list = list}));
    CommandLineItem *const items = command_line_items_alloc(&(MenusCfg){.count = count});
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_UINT(
        count, command_line_menu_items(&(CommandsMenuCapacityCfg){.menu = menu, .items = items, .capacity = count}));
    TEST_ASSERT_EQUAL_STRING("keys", items[0].command);
    items_release(&(MenusCfg){.items = items, .count = count});
    TEST_ASSERT_NULL(command_line_items_alloc(&(MenusCfg){.count = 0u}));
}

void test_a_menus_command_a_chains_item_and_a_setting_node_are_found_by_their_words(void)
{
    unsigned int help = 0u;
    unsigned int preferences = 0u;
    CommandLineItem item;
    TEST_ASSERT_TRUE(command_line_menu_by_name(&(CommandsWordCfg){.word_text = "help", .menu_pointer = &help}));
    TEST_ASSERT_TRUE(command_line_menu_command(&(CommandsMenuCfg){.menu = help, .word_text = "keys", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("Keyboard Shortcuts", item.label);
    TEST_ASSERT_FALSE(
        command_line_menu_command(&(CommandsMenuCfg){.menu = help, .word_text = "nonesuch", .item = &item}));
    TEST_ASSERT_TRUE(
        command_line_menu_by_name(&(CommandsWordCfg){.word_text = SETTINGS_MENU, .menu_pointer = &preferences}));
    CommandLineItem terminal;
    TEST_ASSERT_TRUE(
        command_line_menu_command(&(CommandsMenuCfg){.menu = preferences, .word_text = "terminal", .item = &terminal}));
    TEST_ASSERT_TRUE(
        command_line_item_command(&(CommandsMenuCfg){.list = terminal.list, .word_text = "lines", .item = &item}));
    TEST_ASSERT_TRUE(item.setting);
    TEST_ASSERT_TRUE(setting_node(&(CommandsMenuCfg){.word_text = "terminal.lines", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("lines", item.command);
    TEST_ASSERT_FALSE(setting_node(&(CommandsMenuCfg){.word_text = "terminal.nonesuch", .item = &item}));
    TEST_ASSERT_TRUE(
        chain_item(&(CommandsMenuCfg){.menu = preferences, .word_text = "terminal.folder", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("[path]", item.args);
}
