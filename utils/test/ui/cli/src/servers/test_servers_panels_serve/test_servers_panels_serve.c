// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_panels_serve.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_panels_serve.c
//
// Each case opens a view on a C text and begins the panels on a tree of the case, with no language server. The
// completion lists the file's own words, and the keys move through it, as the window sends them
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/servers/servers.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "check:panels";
static char s_tree[CLI_PATH_MAX_LEN];
static char s_error[256];

// the key `name` sent to the view
static void view_key(const char *name)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_KEY;
    input.name = name;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg);
}

// `text` typed into the view, and passed to the panels as the window passes it
static void typed(const char *text)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_TEXT;
    input.text = text;
    input.length = CLI_UNITY_LENGTH(text);
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg);
    cli_servers_panels_text(&(CliServersPanelsCfg){.text = text, .length = CLI_UNITY_LENGTH(text)});
}

// the key `name` sent first to the panels, then to the view where the panels did not take it: 1 where they took it
static int panels_key(const char *name)
{
    const int taken = cli_servers_panels_key(&(CliServersPanelsCfg){.name = name});
    if (!taken)
    {
        view_key(name);
    }
    return taken;
}

// the texts of the cases' files
static const char s_words[] = "int apple;\nint apricot;\nint apron;\nint banana;\nap";
static const char s_typed[] = "int apple;\nint apricot;\n";

// a text of more words that start with `wa` than the list shows, and `wa` last
static const char *many_text(void)
{
    static char s_many[1024];
    if (s_many[0] == '\0')
    {
        VerbaLinea line = {s_many, sizeof(s_many), 0ULL};
        for (unsigned int at = 0u; at < CLI_COMPLETION_ROWS + 5u; at += 1u)
        {
            mmgr_line_put(&line, "int wa");
            mmgr_line_decimal(&line, at, 2u);
            mmgr_line_put(&line, ";\n");
        }
        mmgr_line_put(&line, "wa");
        (void)mmgr_line_finish(&line);
    }
    return s_many;
}

// The case's tree, made once for the process: each case's file, which the tree's repository tracks, listed and walked.
// A file's branch gives the names the list offers. The symbols keep the first walk of a tree. Thus every file goes in
// before it
static void tree_ready(void)
{
    static int s_ready;
    if (s_ready)
    {
        return;
    }
    s_ready = 1;
    cli_unity_folder("panels_serve", s_tree);
    static const char *const s_names[3] = {"listed.c", "keys.c", "enter.c"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        cli_unity_file(s_tree, s_names[at], s_words);
    }
    cli_unity_file(s_tree, "wheel.c", many_text());
    cli_unity_file(s_tree, "typed.c", s_typed);
    const char *const init[2] = {"init", "-q"};
    const char *const add[2] = {"add", "-A"};
    cli_unity_git(s_tree, init, 2u);
    cli_unity_git(s_tree, add, 2u);
    EMBED_CALL(cli_symbols_context.tree_list, CliSymbolsContextCfg, .root = s_tree);
    EMBED_CALL(cli_symbols_root.tree_walk, CliSymbolsRootCfg, .root = s_tree);
    CliWake pause = CLI_WAKE_INIT;
    const unsigned long long last_ms = cli_clock_milliseconds() + 10000ULL;
    while (cli_tree_unwalked() && (cli_clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    TEST_ASSERT_FALSE_MESSAGE(cli_tree_unwalked(), "the tree is walked");
}

// a view opened on `text` as the file `name` of the tree, the cursor at its end, and the panels begun on the tree
static void viewed(const char *text, const char *name)
{
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = name));
    // the text colored by C's grammar and walked, which joins the names of its branch
    char id[CLI_NAME_MAX_LEN];
    char grammar[CLI_NAME_MAX_LEN];
    VerbaLinea why = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = name, .id_out = id));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = id, .key = grammar, .err_msg = &why));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = s_key, .grammar = grammar));
    cli_document_walk();
    CliViewInput size;
    memor.set(&(MemoriaCfg){.dst = &size, .val = 0, .bytes = sizeof(size)});
    size.type = CLI_VIEW_SIZE;
    size.rows = 20u;
    size.columns = 80u;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &size, .err_msg = &err_msg));
    view_key("Mod+End");
    // the view displayed, as the panels serve the view on display
    for (unsigned int at = 0u; at < cli_view_count(); at += 1u)
    {
        char named[CLI_NAME_MAX_LEN];
        if (cli_view_key(&(CliViewAtCfg){.at = at, .key_out = named}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = named, .other = s_key, .cap = CLI_NAME_MAX_LEN}))
        {
            cli_view_show(&(CliViewAtCfg){.at = at});
        }
    }
    tree_ready();
    cli_servers_panels_begin(&(CliServersPanelsCfg){.root = s_tree});
}

// the completion panel shown, NULL where none is, in a static panel
static const CliCompletionPanel *completion(void)
{
    static CliCompletionPanel s_panel;
    return cli_servers_panels_completion(&(CliServersPanelsCfg){.panel = &s_panel}) ? &s_panel : NULL;
}

// the completion panel, asserted shown
static const CliCompletionPanel *shown(void)
{
    const CliCompletionPanel *const panel = completion();
    TEST_ASSERT_NOT_NULL_MESSAGE(panel, "the completion shows");
    return panel;
}

// the row `row` of the completion shown, its label into s_label
static char s_label[256];

static int row_label(unsigned int row)
{
    CliCompletionRow out;
    if (!cli_servers_panels_completion_row(&(CliServersPanelsCfg){.row = row, .out = &out}))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_label, .src = out.label, .bytes = out.label_length});
    s_label[out.label_length] = '\0';
    return 1;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    cli_servers_panels_end();
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
}

// ---- the completion ----

void test_trigger_suggest_lists_the_files_words_that_start_with_the_word_before_the_cursor(void)
{
    viewed(s_words, "listed.c");
    TEST_ASSERT_NULL(completion());
    cli_servers_panels_completion_show();
    const CliCompletionPanel *const panel = completion();
    TEST_ASSERT_NOT_NULL(panel);
    TEST_ASSERT_EQUAL_UINT(3u, panel->count);
    TEST_ASSERT_EQUAL_STRING("ap", panel->prefix);
    TEST_ASSERT_TRUE(row_label(0u));
    CLI_TEST_ASSERT_CONTAINS("ap", s_label);
    TEST_ASSERT_FALSE(row_label(3u));
    TEST_ASSERT_FALSE(row_label(CLI_COMPLETION_ROWS));
}

void test_the_keys_move_the_choice_around_the_list_and_escape_closes_it(void)
{
    viewed(s_words, "keys.c");
    cli_servers_panels_completion_show();
    TEST_ASSERT_TRUE(panels_key("Down"));
    TEST_ASSERT_EQUAL_UINT(1u, shown()->chosen);
    TEST_ASSERT_TRUE(panels_key("Up"));
    TEST_ASSERT_TRUE(panels_key("Up"));
    TEST_ASSERT_EQUAL_UINT(2u, shown()->chosen);
    TEST_ASSERT_TRUE(panels_key("PageUp"));
    TEST_ASSERT_EQUAL_UINT(0u, shown()->chosen);
    TEST_ASSERT_TRUE(panels_key("PageDown"));
    TEST_ASSERT_EQUAL_UINT(2u, shown()->chosen);
    // the list does not take a key that is not its own
    TEST_ASSERT_FALSE(cli_servers_panels_key(&(CliServersPanelsCfg){.name = "F5"}));
    cli_servers_panels_completion_show();
    TEST_ASSERT_TRUE(panels_key("Escape"));
    TEST_ASSERT_NULL(completion());
    // with no list, Escape is the view's
    TEST_ASSERT_FALSE(cli_servers_panels_key(&(CliServersPanelsCfg){.name = "Escape"}));
}

void test_enter_writes_the_choice_in_place_of_the_word(void)
{
    viewed(s_words, "enter.c");
    cli_servers_panels_completion_show();
    (void)row_label(1u);
    char chosen[256];
    memor.cpy(&(MemoriaCfg){.dst = chosen, .src = s_label, .bytes = sizeof(chosen)});
    (void)panels_key("Down");
    TEST_ASSERT_TRUE(panels_key("Enter"));
    TEST_ASSERT_NULL(completion());
    CliPosition cursor;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = s_key, .cursor = &cursor));
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(chosen), cursor.col);
    // accept by its row, as the pointer does
    view_key("Enter");
    typed("ap");
    cli_servers_panels_completion_show();
    cli_servers_panels_accept(&(CliServersPanelsCfg){.at = 0u});
    TEST_ASSERT_NULL(completion());
}

void test_the_wheel_scrolls_a_list_longer_than_its_rows(void)
{
    viewed(many_text(), "wheel.c");
    cli_servers_panels_completion_show();
    TEST_ASSERT_EQUAL_UINT(CLI_COMPLETION_ROWS + 5u, shown()->count);
    cli_servers_panels_wheel(&(CliServersPanelsCfg){.rows = 3});
    TEST_ASSERT_EQUAL_UINT(3u, shown()->first);
    cli_servers_panels_wheel(&(CliServersPanelsCfg){.rows = 99});
    TEST_ASSERT_EQUAL_UINT(5u, shown()->first);
    cli_servers_panels_wheel(&(CliServersPanelsCfg){.rows = -2});
    TEST_ASSERT_EQUAL_UINT(3u, shown()->first);
    cli_servers_panels_wheel(&(CliServersPanelsCfg){.rows = -99});
    TEST_ASSERT_EQUAL_UINT(0u, shown()->first);
    // the choice moved past the rows shown scrolls the list
    TEST_ASSERT_TRUE(panels_key("PageDown"));
    TEST_ASSERT_TRUE(panels_key("PageDown"));
    TEST_ASSERT_GREATER_THAN_UINT(0u, shown()->first);
}

void test_a_word_typed_asks_for_the_list_at_the_next_frame_and_a_blank_closes_it(void)
{
    viewed(s_typed, "typed.c");
    typed("a");
    (void)cli_unity_frame(s_key);
    typed("p");
    (void)cli_unity_frame(s_key);
    const CliCompletionPanel *const panel = completion();
    TEST_ASSERT_NOT_NULL(panel);
    TEST_ASSERT_EQUAL_STRING("ap", panel->prefix);
    // Backspace keeps the list open on the word left; a blank typed closes it
    TEST_ASSERT_FALSE(panels_key("Backspace"));
    (void)cli_unity_frame(s_key);
    typed(" ");
    TEST_ASSERT_NULL(completion());
    // a key that is not the list's and edits nothing closes it
    typed("ap");
    (void)cli_unity_frame(s_key);
    (void)panels_key("Left");
    TEST_ASSERT_NULL(completion());
}
