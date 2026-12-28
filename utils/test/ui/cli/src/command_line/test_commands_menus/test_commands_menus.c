// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_commands_menus.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/program/command_line/commands.c
//
// Its cases come from the first suite test_commands.
//
// test_commands.c: the checks of the command catalog and of the menus.
//
// Menu words and commands are unique, and a command is one word. The commands of a job menu are not job paths. An item
// requires each <argument> outside brackets. A menu gets a new serial as it opens, and keeps it while it is open.
#include "program/command_line/commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
}

void tearDown(void)
{
}

// the place on the bar of the menu titled `name`
static unsigned int title_at(const char *name)
{
    unsigned int at = 0u;
    while ((at < menu_titles()) && !cellul.eq(&(CatenaFinitaCfg){.src = menu_title_text(&(MenusCfg){
                                                                     .menu = menu_title_menu(&(MenusCfg){.at = at})}),
                                                                 .other = name,
                                                                 .cap = LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    TEST_ASSERT_LESS_THAN_UINT_MESSAGE(menu_titles(), at, name);
    return at;
}

// the rows a fill named `tool-windows` gets: two, which the test reads back; the name the fill came with kept
static char s_filled[32];

static void tool_windows_filled(const char *name)
{
    memor.cpy(&(MemoriaCfg){.dst = s_filled, .src = name, .bytes = CLI_UNITY_LENGTH(name) + 1ULL});
    menus_own_row(&(MenusCfg){
        .item = &(CommandLineItem){
            .label = "First", .command = "pane-open", .keys = "", .args = "run", .needs = "", .checks = ""}});
    menus_own_row(&(MenusCfg){
        .item = &(CommandLineItem){
            .label = "Second", .command = "pane-open", .keys = "", .args = "git", .needs = "", .checks = ""}});
}

void test_a_menu_opened_anew_takes_a_new_serial_and_retains_it_while_it_is_open(void)
{
    menus_bar(&(MenusCfg){.displayed = menu_titles(), .folded = 0});
    menus_title_press(&(MenusCfg){.at = title_at("View")});
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    const unsigned int serial = menus_level_serial(&(MenusCfg){.level = 0});
    // the second row of the View menu is a line, which no pointer marks. The pointer marks its third row
    menus_row_move(&(MenusCfg){.level = 0u, .at = 1u});
    TEST_ASSERT_NOT_EQUAL_MESSAGE(1, menus_level_pointed(&(MenusCfg){.level = 0}), "a line is never marked");
    menus_row_move(&(MenusCfg){.level = 0u, .at = 2u});
    TEST_ASSERT_EQUAL_INT(2, menus_level_pointed(&(MenusCfg){.level = 0}));
    TEST_ASSERT_EQUAL_UINT_MESSAGE(serial, menus_level_serial(&(MenusCfg){.level = 0}),
                                   "a row marked leaves the menu the one opened");
    menus_close(&(MenusCfg){.level = 0u});
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
    menus_title_press(&(MenusCfg){.at = title_at("View")});
    TEST_ASSERT_NOT_EQUAL_MESSAGE(serial, menus_level_serial(&(MenusCfg){.level = 0}),
                                  "the menu closed and opened again is opened anew");
    menus_close(&(MenusCfg){.level = 0u});
}

void test_a_title_opened_marks_its_first_row_and_a_row_pressed_is_chosen_with_every_menu_closed(void)
{
    CommandLineItem chosen;
    menus_bar(&(MenusCfg){.displayed = menu_titles(), .folded = 0});
    menus_title_open(&(MenusCfg){.at = title_at("Help"), .marked = 1});
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    TEST_ASSERT_EQUAL_INT(0, menus_level_pointed(&(MenusCfg){.level = 0}));
    TEST_ASSERT_TRUE(menus_row_press(&(MenusCfg){.level = 0u, .at = 0u, .chosen = &chosen}));
    TEST_ASSERT_EQUAL_STRING("keys", chosen.command);
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
    // the pointer moved onto another title while a menu is open opens that title's
    menus_title_press(&(MenusCfg){.at = title_at("View")});
    menus_title_move(&(MenusCfg){.at = title_at("Help")});
    TEST_ASSERT_EQUAL_INT((int)title_at("Help"), menus_open_title());
    menus_close(&(MenusCfg){.level = 0u});
    TEST_ASSERT_FALSE(menus_rest());
}

void test_a_row_with_items_opens_them_beside_it(void)
{
    // the first title on the bar whose menu has a row with items under it, that menu opened
    CommandLineItem row;
    int with_items = -1;
    menus_bar(&(MenusCfg){.displayed = menu_titles(), .folded = 0});
    for (unsigned int title = 0u; (with_items < 0) && (title < menu_titles()); title += 1u)
    {
        menus_title_open(&(MenusCfg){.at = title, .marked = 0});
        for (unsigned int at = 0u; (with_items < 0) && menus_row(&(MenusCfg){.level = 0u, .at = at, .item = &row});
             at += 1u)
        {
            // a row's place is far inside what an int represents
            with_items = (row.list != 0u) ? (int)at : -1;
        }
        if (with_items < 0)
        {
            menus_close(&(MenusCfg){.level = 0u});
        }
    }
    TEST_ASSERT_TRUE(with_items >= 0);
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    menus_row_open(&(MenusCfg){.level = 0u, .at = (unsigned int)with_items, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(2u, menus_levels());
    TEST_ASSERT_EQUAL_INT(with_items, menus_level_opened(&(MenusCfg){.level = 0}));
    menus_close(&(MenusCfg){.level = 0u});
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
}

void test_a_list_with_a_fill_row_shows_the_rows_the_window_fills_after_its_own(void)
{
    unsigned int view = menu_titles();
    for (unsigned int at = 0u; at < menu_titles(); at += 1u)
    {
        const char *const title = menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = at})});
        view = cellul.eq(&(CatenaFinitaCfg){.src = title, .other = "View", .cap = 16ULL}) ? at : view;
    }
    TEST_ASSERT_TRUE(view < menu_titles());
    menus_title_open(&(MenusCfg){.at = view, .marked = 0});
    int tools = -1;
    CommandLineItem row;
    for (unsigned int at = 0u; (tools < 0) && menus_row(&(MenusCfg){.level = 0u, .at = at, .item = &row}); at += 1u)
    {
        // a row's place is far inside what an int represents
        tools = cellul.eq(&(CatenaFinitaCfg){.src = row.label, .other = "Tool Windows", .cap = 32ULL}) ? (int)at : -1;
    }
    TEST_ASSERT_TRUE(tools >= 0);
    menus_answers(&(MenusOpenCfg){.fill = tool_windows_filled});
    menus_row_open(&(MenusCfg){.level = 0u, .at = (unsigned int)tools, .marked = 1});
    menus_answers(&(MenusOpenCfg){.fill = EMBED_NULL});
    TEST_ASSERT_EQUAL_STRING("tool-windows", s_filled);
    TEST_ASSERT_EQUAL_UINT(2u, menus_level_rows(&(MenusCfg){.level = 1}));
    TEST_ASSERT_TRUE(menus_row(&(MenusCfg){.level = 1u, .at = 1u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("Second", row.label);
    TEST_ASSERT_EQUAL_STRING("git", row.args);
    TEST_ASSERT_FALSE(menus_row(&(MenusCfg){.level = 1u, .at = 2u, .item = &row}));
    menus_close(&(MenusCfg){.level = 0u});
}

void test_keys_are_named_with_modifiers_in_any_order_and_an_item_is_found_by_its_keys(void)
{
    CommandLineItem item;
    TEST_ASSERT_TRUE(menus_keys_name(&(MenusCfg){.keys = "Ctrl+Shift+P", .name = "Shift+Mod+P"}));
    TEST_ASSERT_FALSE(menus_keys_name(&(MenusCfg){.keys = "Ctrl+P", .name = "P"}));
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "Ctrl+O", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("open-file", item.command);
    TEST_ASSERT_FALSE(menus_keyed(&(MenusCfg){.name = "Ctrl+Shift+Alt+F12", .item = &item}));
}

void test_a_chord_names_its_strokes_one_by_one_and_its_first_stroke_starts_it(void)
{
    CommandLineItem item;
    TEST_ASSERT_TRUE(menus_keys_name(&(MenusCfg){.keys = "Ctrl+K V", .name = "Mod+K V"}));
    TEST_ASSERT_TRUE(menus_keys_name(&(MenusCfg){.keys = "Ctrl+K Ctrl+0", .name = "Mod+K Mod+0"}));
    TEST_ASSERT_FALSE(menus_keys_name(&(MenusCfg){.keys = "Ctrl+K Ctrl+0", .name = "Mod+K 0"}));
    TEST_ASSERT_FALSE(menus_keys_name(&(MenusCfg){.keys = "Ctrl+K V", .name = "Mod+K"}));
    TEST_ASSERT_FALSE(menus_keys_name(&(MenusCfg){.keys = "Ctrl+K", .name = "Mod+K V"}));
    TEST_ASSERT_TRUE(menus_chord_first(&(MenusCfg){.name = "Mod+K"}));
    TEST_ASSERT_FALSE(menus_chord_first(&(MenusCfg){.name = "Mod+K V"}));
    TEST_ASSERT_FALSE(menus_chord_first(&(MenusCfg){.name = "Mod+Shift+Alt+F12"}));
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "Mod+K V", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("open-preview-to-the-side", item.command);
    TEST_ASSERT_TRUE(menus_chord_first(&(MenusCfg){.name = "Shift"}));
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "Shift Shift", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("quick-open", item.command);
    TEST_ASSERT_FALSE(menus_keyed(&(MenusCfg){.name = "Shift End", .item = &item}));
}

void test_a_rows_second_keys_find_it_as_its_keys_do_until_the_reader_sets_keys_of_their_own(void)
{
    CommandLineItem item;
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "Shift+Mod+Z", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("redo", item.command);
    TEST_ASSERT_EQUAL_STRING("Ctrl+Shift+Z", item.also);
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "Shift+F6", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("rename", item.command);
    commands_keys_own(&(MenusCfg){.command = "rename", .keys = "Ctrl+Alt+R"});
    TEST_ASSERT_FALSE(menus_keyed(&(MenusCfg){.name = "Shift+F6", .item = &item}));
    TEST_ASSERT_TRUE(menus_named(&(MenusCfg){.name = "rename", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("", item.also);
    commands_keys_own(&(MenusCfg){.command = "rename", .keys = "F2"});
}

// whether a diff view or a merge view is over the editor, as the check sets it
static int s_compares;

// the window's answer to whether an item is off, of the need of a compare alone: off where no compare is open
static int compare_disabled(const CommandLineItem *item)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = item->needs, .other = "compares", .cap = 16ULL}) && !s_compares;
}

void test_a_rows_second_keys_find_it_only_where_what_they_need_on_top_is_there(void)
{
    CommandLineItem item;
    menus_answers(&(MenusOpenCfg){.disabled = compare_disabled});
    s_compares = 0;
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "F7", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("step-into", item.command);
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "Alt+F5", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("next-change", item.command);
    s_compares = 1;
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "F7", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("next-change", item.command);
    TEST_ASSERT_EQUAL_STRING("compares", item.also_needs);
    menus_answers(&(MenusOpenCfg){.disabled = EMBED_NULL});
}

void test_the_readers_own_keys_stand_over_the_lists_in_every_read_of_the_item(void)
{
    CommandLineItem item;
    TEST_ASSERT_TRUE(menus_named(&(MenusCfg){.name = "keys", .item = &item}));
    static char s_listed_keys[LABEL_MAX_LEN];
    VerbaLinea listed = {s_listed_keys, EMBED_SIZEOF(s_listed_keys), 0ULL};
    mmgr_line_put(&listed, (item.keys != EMBED_NULL) ? item.keys : "");
    (void)mmgr_line_finish(&listed);
    commands_keys_own(&(MenusCfg){.command = "keys", .keys = "Ctrl+Alt+K"});
    TEST_ASSERT_TRUE(menus_named(&(MenusCfg){.name = "keys", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("Ctrl+Alt+K", item.keys);
    TEST_ASSERT_TRUE(menus_keyed(&(MenusCfg){.name = "Ctrl+Alt+K", .item = &item}));
    TEST_ASSERT_EQUAL_STRING("keys", item.command);
    commands_keys_own(&(MenusCfg){.command = "keys", .keys = s_listed_keys});
}

void test_a_parts_own_rows_take_a_popup_and_a_row_relabeled(void)
{
    CommandLineItem row;
    menus_own_begin();
    TEST_ASSERT_TRUE(menus_popup(&(MenusCfg){.word = "files", .item_args = ""}));
    TEST_ASSERT_GREATER_THAN_UINT(0u, menus_own_count());
    TEST_ASSERT_FALSE(menus_popup(&(MenusCfg){.word = "nonesuch", .item_args = ""}));
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 0u, .item = &row}));
    menus_own_relabel(&(MenusCfg){.at = 0u, .label = "Renamed"});
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 0u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("Renamed", row.label);
}
