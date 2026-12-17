// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_commands_menus.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/commands_menus.c
//
// Its cases come from the first suite test_commands.
//
// test_commands.c: the checks of the command catalog and of the menus.
//
// Menu words and commands are unique, and a command is one word. The commands of a job menu are not job paths. An item
// requires each <argument> outside brackets. A menu gets a new serial as it opens, and keeps it while it is open.
#include "ui/cli/src/command_line/commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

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

// the place on the bar of the menu titled `name`
static unsigned int title_at(const char *name)
{
    unsigned int at = 0u;
    while ((at < cli_menu_titles()) &&
           !cellul.eq(&(CatenaFinitaCfg){
               .src = cli_menu_title_text(&(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = at})}),
               .other = name,
               .cap = CLI_LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    TEST_ASSERT_LESS_THAN_UINT_MESSAGE(cli_menu_titles(), at, name);
    return at;
}

// the rows a fill named `tool-windows` gets: two, which the test reads back; the name the fill came with kept
static char s_filled[32];

static void tool_windows_filled(const char *name)
{
    memor.cpy(&(MemoriaCfg){.dst = s_filled, .src = name, .bytes = CLI_UNITY_LENGTH(name) + 1ULL});
    cli_menus_own_row(&(CliMenusCfg){
        .item = &(CliItem){
            .label = "First", .command = "pane-open", .keys = "", .args = "run", .needs = "", .checks = ""}});
    cli_menus_own_row(&(CliMenusCfg){
        .item = &(CliItem){
            .label = "Second", .command = "pane-open", .keys = "", .args = "git", .needs = "", .checks = ""}});
}

void test_a_menu_opened_anew_takes_a_new_serial_and_retains_it_while_it_is_open(void)
{
    cli_menus_bar(&(CliMenusCfg){.displayed = cli_menu_titles(), .folded = 0});
    cli_menus_title_press(&(CliMenusCfg){.at = title_at("View")});
    TEST_ASSERT_EQUAL_UINT(1u, cli_menus_levels());
    const unsigned int serial = cli_menus_level_serial(&(CliMenusCfg){.level = 0});
    // the second row of the View menu is a line, which no pointer marks. The pointer marks its third row
    cli_menus_row_move(&(CliMenusCfg){.level = 0u, .at = 1u});
    TEST_ASSERT_NOT_EQUAL_MESSAGE(1, cli_menus_level_pointed(&(CliMenusCfg){.level = 0}), "a line is never marked");
    cli_menus_row_move(&(CliMenusCfg){.level = 0u, .at = 2u});
    TEST_ASSERT_EQUAL_INT(2, cli_menus_level_pointed(&(CliMenusCfg){.level = 0}));
    TEST_ASSERT_EQUAL_UINT_MESSAGE(serial, cli_menus_level_serial(&(CliMenusCfg){.level = 0}),
                                   "a row marked leaves the menu the one opened");
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    TEST_ASSERT_EQUAL_UINT(0u, cli_menus_levels());
    cli_menus_title_press(&(CliMenusCfg){.at = title_at("View")});
    TEST_ASSERT_NOT_EQUAL_MESSAGE(serial, cli_menus_level_serial(&(CliMenusCfg){.level = 0}),
                                  "the menu closed and opened again is opened anew");
    cli_menus_close(&(CliMenusCfg){.level = 0u});
}

void test_a_title_opened_marks_its_first_row_and_a_row_pressed_is_chosen_with_every_menu_closed(void)
{
    CliItem chosen;
    cli_menus_bar(&(CliMenusCfg){.displayed = cli_menu_titles(), .folded = 0});
    cli_menus_title_open(&(CliMenusCfg){.at = title_at("Help"), .marked = 1});
    TEST_ASSERT_EQUAL_UINT(1u, cli_menus_levels());
    TEST_ASSERT_EQUAL_INT(0, cli_menus_level_pointed(&(CliMenusCfg){.level = 0}));
    TEST_ASSERT_TRUE(cli_menus_row_press(&(CliMenusCfg){.level = 0u, .at = 0u, .chosen = &chosen}));
    TEST_ASSERT_EQUAL_STRING("keys", chosen.command);
    TEST_ASSERT_EQUAL_UINT(0u, cli_menus_levels());
    // the pointer moved onto another title while a menu is open opens that title's
    cli_menus_title_press(&(CliMenusCfg){.at = title_at("View")});
    cli_menus_title_move(&(CliMenusCfg){.at = title_at("Help")});
    TEST_ASSERT_EQUAL_INT((int)title_at("Help"), cli_menus_open_title());
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    TEST_ASSERT_FALSE(cli_menus_rest());
}

void test_a_row_with_items_opens_them_beside_it(void)
{
    // the first title on the bar whose menu has a row with items under it, that menu opened
    CliItem row;
    int with_items = -1;
    cli_menus_bar(&(CliMenusCfg){.displayed = cli_menu_titles(), .folded = 0});
    for (unsigned int title = 0u; (with_items < 0) && (title < cli_menu_titles()); title += 1u)
    {
        cli_menus_title_open(&(CliMenusCfg){.at = title, .marked = 0});
        for (unsigned int at = 0u;
             (with_items < 0) && cli_menus_row(&(CliMenusCfg){.level = 0u, .at = at, .item = &row}); at += 1u)
        {
            // a row's place is far inside what an int represents
            with_items = (row.list != 0u) ? (int)at : -1;
        }
        if (with_items < 0)
        {
            cli_menus_close(&(CliMenusCfg){.level = 0u});
        }
    }
    TEST_ASSERT_TRUE(with_items >= 0);
    TEST_ASSERT_EQUAL_UINT(1u, cli_menus_levels());
    cli_menus_row_open(&(CliMenusCfg){.level = 0u, .at = (unsigned int)with_items, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(2u, cli_menus_levels());
    TEST_ASSERT_EQUAL_INT(with_items, cli_menus_level_opened(&(CliMenusCfg){.level = 0}));
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    TEST_ASSERT_EQUAL_UINT(0u, cli_menus_levels());
}

void test_a_list_with_a_fill_row_shows_the_rows_the_window_fills_after_its_own(void)
{
    unsigned int view = cli_menu_titles();
    for (unsigned int at = 0u; at < cli_menu_titles(); at += 1u)
    {
        const char *const title =
            cli_menu_title_text(&(CliMenusCfg){.menu = cli_menu_title_menu(&(CliMenusCfg){.at = at})});
        view = cellul.eq(&(CatenaFinitaCfg){.src = title, .other = "View", .cap = 16ULL}) ? at : view;
    }
    TEST_ASSERT_TRUE(view < cli_menu_titles());
    cli_menus_title_open(&(CliMenusCfg){.at = view, .marked = 0});
    int tools = -1;
    CliItem row;
    for (unsigned int at = 0u; (tools < 0) && cli_menus_row(&(CliMenusCfg){.level = 0u, .at = at, .item = &row});
         at += 1u)
    {
        // a row's place is far inside what an int represents
        tools = cellul.eq(&(CatenaFinitaCfg){.src = row.label, .other = "Tool Windows", .cap = 32ULL}) ? (int)at : -1;
    }
    TEST_ASSERT_TRUE(tools >= 0);
    cli_menus_answers(&(CliMenusOpenCfg){.fill = tool_windows_filled});
    cli_menus_row_open(&(CliMenusCfg){.level = 0u, .at = (unsigned int)tools, .marked = 1});
    cli_menus_answers(&(CliMenusOpenCfg){.fill = NULL});
    TEST_ASSERT_EQUAL_STRING("tool-windows", s_filled);
    TEST_ASSERT_EQUAL_UINT(2u, cli_menus_level_rows(&(CliMenusCfg){.level = 1}));
    TEST_ASSERT_TRUE(cli_menus_row(&(CliMenusCfg){.level = 1u, .at = 1u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("Second", row.label);
    TEST_ASSERT_EQUAL_STRING("git", row.args);
    TEST_ASSERT_FALSE(cli_menus_row(&(CliMenusCfg){.level = 1u, .at = 2u, .item = &row}));
    cli_menus_close(&(CliMenusCfg){.level = 0u});
}

void test_keys_are_named_with_modifiers_in_any_order_and_an_item_is_found_by_its_keys(void)
{
    CliItem item;
    TEST_ASSERT_TRUE(cli_menus_keys_name(&(CliMenusCfg){.keys = "Ctrl+Shift+P", .name = "Shift+Mod+P"}));
    TEST_ASSERT_FALSE(cli_menus_keys_name(&(CliMenusCfg){.keys = "Ctrl+P", .name = "P"}));
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "Ctrl+O", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("open-file", item.command);
    TEST_ASSERT_FALSE(cli_menus_keyed(&(CliMenusCfg){.name = "Ctrl+Shift+Alt+F12", .item = &item}));
}

void test_a_chord_names_its_strokes_one_by_one_and_its_first_stroke_starts_it(void)
{
    CliItem item;
    TEST_ASSERT_TRUE(cli_menus_keys_name(&(CliMenusCfg){.keys = "Ctrl+K V", .name = "Mod+K V"}));
    TEST_ASSERT_TRUE(cli_menus_keys_name(&(CliMenusCfg){.keys = "Ctrl+K Ctrl+0", .name = "Mod+K Mod+0"}));
    TEST_ASSERT_FALSE(cli_menus_keys_name(&(CliMenusCfg){.keys = "Ctrl+K Ctrl+0", .name = "Mod+K 0"}));
    TEST_ASSERT_FALSE(cli_menus_keys_name(&(CliMenusCfg){.keys = "Ctrl+K V", .name = "Mod+K"}));
    TEST_ASSERT_FALSE(cli_menus_keys_name(&(CliMenusCfg){.keys = "Ctrl+K", .name = "Mod+K V"}));
    TEST_ASSERT_TRUE(cli_menus_chord_first(&(CliMenusCfg){.name = "Mod+K"}));
    TEST_ASSERT_FALSE(cli_menus_chord_first(&(CliMenusCfg){.name = "Mod+K V"}));
    TEST_ASSERT_FALSE(cli_menus_chord_first(&(CliMenusCfg){.name = "Mod+Shift+Alt+F12"}));
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "Mod+K V", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("open-preview-to-the-side", item.command);
    TEST_ASSERT_TRUE(cli_menus_chord_first(&(CliMenusCfg){.name = "Shift"}));
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "Shift Shift", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("quick-open", item.command);
    TEST_ASSERT_FALSE(cli_menus_keyed(&(CliMenusCfg){.name = "Shift End", .item = &item}));
}

void test_a_rows_second_keys_find_it_as_its_keys_do_until_the_reader_sets_keys_of_their_own(void)
{
    CliItem item;
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "Shift+Mod+Z", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("redo", item.command);
    TEST_ASSERT_EQUAL_STRING("Ctrl+Shift+Z", item.also);
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "Shift+F6", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("rename", item.command);
    cli_commands_keys_own(&(CliMenusCfg){.command = "rename", .keys = "Ctrl+Alt+R"});
    TEST_ASSERT_FALSE(cli_menus_keyed(&(CliMenusCfg){.name = "Shift+F6", .item = &item}));
    TEST_ASSERT_TRUE(cli_menus_named(&(CliMenusCfg){.name = "rename", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("", item.also);
    cli_commands_keys_own(&(CliMenusCfg){.command = "rename", .keys = "F2"});
}

// whether a diff view or a merge view is over the editor, as the check sets it
static int s_compares;

// the window's answer to whether an item is off, of the need of a compare alone: off where no compare is open
static int compare_disabled(const CliItem *item)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = item->needs, .other = "compares", .cap = 16ULL}) && !s_compares;
}

void test_a_rows_second_keys_find_it_only_where_what_they_need_on_top_is_there(void)
{
    CliItem item;
    cli_menus_answers(&(CliMenusOpenCfg){.disabled = compare_disabled});
    s_compares = 0;
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "F7", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("step-into", item.command);
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "Alt+F5", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("next-change", item.command);
    s_compares = 1;
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "F7", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("next-change", item.command);
    TEST_ASSERT_EQUAL_STRING("compares", item.also_needs);
    cli_menus_answers(&(CliMenusOpenCfg){.disabled = NULL});
}

void test_the_readers_own_keys_stand_over_the_lists_in_every_read_of_the_item(void)
{
    CliItem item;
    TEST_ASSERT_TRUE(cli_menus_named(&(CliMenusCfg){.name = "keys", .item = &item}));
    static char s_listed_keys[CLI_LABEL_MAX_LEN];
    VerbaLinea listed = {s_listed_keys, sizeof(s_listed_keys), 0ULL};
    mmgr_line_put(&listed, (item.keys != NULL) ? item.keys : "");
    (void)mmgr_line_finish(&listed);
    cli_commands_keys_own(&(CliMenusCfg){.command = "keys", .keys = "Ctrl+Alt+K"});
    TEST_ASSERT_TRUE(cli_menus_named(&(CliMenusCfg){.name = "keys", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("Ctrl+Alt+K", item.keys);
    TEST_ASSERT_TRUE(cli_menus_keyed(&(CliMenusCfg){.name = "Ctrl+Alt+K", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("keys", item.command);
    cli_commands_keys_own(&(CliMenusCfg){.command = "keys", .keys = s_listed_keys});
}

void test_a_parts_own_rows_take_a_popup_and_a_row_relabeled(void)
{
    CliItem row;
    cli_menus_own_begin();
    TEST_ASSERT_TRUE(cli_menus_popup(&(CliMenusCfg){.word = "files", .item_args = ""}));
    TEST_ASSERT_GREATER_THAN_UINT(0u, cli_menus_own_count());
    TEST_ASSERT_FALSE(cli_menus_popup(&(CliMenusCfg){.word = "nonesuch", .item_args = ""}));
    TEST_ASSERT_TRUE(cli_menus_own_read(&(CliMenusCfg){.at = 0u, .item = &row}));
    cli_menus_own_relabel(&(CliMenusCfg){.at = 0u, .label = "Renamed"});
    TEST_ASSERT_TRUE(cli_menus_own_read(&(CliMenusCfg){.at = 0u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("Renamed", row.label);
}
