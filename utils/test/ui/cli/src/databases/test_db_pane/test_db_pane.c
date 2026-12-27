// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_db_pane.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/databases/db_pane.c
//
// Its cases come from the first suite test_db_pane.
//
// test_db_pane.c: the Database pane over a tree of the suite with a SQLite connection. With no connection chosen,
// the pane shows the connections as one sentence. The chosen connection stays closed until Connect opens it. Then the
// top level of its schema gives the rows.
//
// A press on a node reads its level once, and a second press closes it. Commit and Roll Back act only while a
// transaction is open. A DELETE of every row asks first with its count, and runs only on Run It. A refused connection
// shows its failure.
//
// The menu of a node and the menu of the pane are the commands of the catalog. The form adds a connection to
// databases.json and removes it. Show First Rows gives its rows to the grid.
//
// The cases need the Python of the tree, which runs SQLite. A machine with no Python skips them
#include "ui/cli/src/databases/db_grid.h"
#include "ui/cli/src/databases/db_internal.h"
#include "ui/cli/src/databases/db_pane.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[PATH_MAX_LEN];

static int s_tree_positioned;

// the connection `name` of SQLite at `file`, the rest empty, saved in the suite's tree
static void lite_saved(const char *name, const char *file)
{
    CliDbConnection connection;
    memor.set(&(MemoriaCfg){.dst = &connection, .val = 0, .bytes = EMBED_SIZEOF(connection)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.name, .src = name, .cap = NAME_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.type, .src = "sqlite", .cap = 16ULL});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.file, .src = file, .cap = PATH_MAX_LEN});
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_connection.save, CliDbConnectionCfg, .root = s_root, .connection = &connection,
                                .was = EMBED_NULL, .err_msg = &err_msg));
}

// the tree positioned once for the process, the case ignored with no Python
static void tree_ready(void)
{
    char python[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        TEST_IGNORE_MESSAGE("no Python on this machine: SQLite is not opened");
    }
    if (!s_tree_positioned)
    {
        s_tree_positioned = 1;
        cli_unity_folder("db_pane_tree", s_root);
        lite_saved("lite", "app.db");
        lite_saved("broken", "no/such/folder/app.db");
        EMBED_CALL(cli_db_pane.begin, CliDbPaneCfg, .woken = EMBED_NULL);
        EMBED_CALL(cli_db_pane.read, CliDbPaneCfg, .root = s_root);
    }
}

// the run and the readings waited for on their tickets, and the steps taken until none is out. 1 where a step adopted
// one
static int run_ended(void)
{
    int adopted = 0;
    while (EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u) ||
           EMBED_CALL(cli_db_pane.reading, CliDbPaneCfg, .at = 0u))
    {
        EMBED_CALL(cli_db_grid.waited, CliDbGridCfg, .at = 0ULL);
        (void)EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = 0ULL);
        EMBED_CALL(cli_db_pane.waited, CliDbPaneCfg, .root = s_root);
        adopted = EMBED_CALL(cli_db_pane.step, CliDbPaneCfg, .root = s_root, .now_ms = clock_milliseconds()) || adopted;
    }
    return adopted;
}

// `statement` run on the chosen connection and its run waited for
static void ran(const char *statement)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .root = s_root, .statement = statement,
                                .size = CLI_UNITY_LENGTH(statement), .answered = 0));
    TEST_ASSERT_TRUE(run_ended());
}

// the row `at` read into the one row retained here, whose texts are in its own bytes: the row
static CliDbPaneRow s_row;

static const CliDbPaneRow *row_at(unsigned int at)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.row, CliDbPaneCfg, .at = at, .row = &s_row));
    return &s_row;
}

// the row whose text is `text`, CLI_DB_PANE_NONE where none is
static unsigned int row_of(const char *text)
{
    const unsigned int rows = EMBED_CALL(cli_db_pane.rows, CliDbPaneCfg, .at = 0u);
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        const CliDbPaneRow *const row = row_at(at);
        if ((row->text != EMBED_NULL) && (row->text_length == CLI_UNITY_LENGTH(text)) &&
            (memor.cmp(&(MemoriaCfg){.src = row->text, .other = text, .bytes = row->text_length}) == 0))
        {
            return at;
        }
    }
    return CLI_DB_PANE_NONE;
}

// whether the head's tool `which` can act
static int tool_enabled(unsigned int which)
{
    int enabled = 0;
    unsigned long long length = 0ULL;
    (void)EMBED_CALL(cli_db_pane_head.head_tool, CliDbPaneHeadCfg, .which = which, .enabled_out = &enabled,
                     .length_out = &length);
    return enabled;
}

// the head's tool `which`'s label
static const char *tool_label(unsigned int which, unsigned long long *length)
{
    int enabled = 0;
    return EMBED_CALL(cli_db_pane_head.head_tool, CliDbPaneHeadCfg, .which = which, .enabled_out = &enabled,
                      .length_out = length);
}

// the chosen connection set to `name` through db-choose
static void chosen(const char *name)
{
    const char *const words[1] = {name};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = "db-choose", .words = words,
                                .count = 1u, .root = s_root));
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_connections_read_with_none_chosen_are_as_one_sentence(void)
{
    tree_ready();
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(cli_db_pane.rows, CliDbPaneCfg, .at = 0u));
    const CliDbPaneRow *const row = row_at(0u);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_NOTE, row->type);
    CLI_TEST_ASSERT_TEXT("No connection", row->text, row->text_length);
    TEST_ASSERT_TRUE(tool_enabled(CLI_DB_PANE_PICK));
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_CONNECT));
}

void test_the_chosen_connection_is_not_connected_until_connect_opens_its_schema(void)
{
    tree_ready();
    chosen("lite");
    unsigned long long length = 0ULL;
    const char *const title = EMBED_CALL(cli_db_pane.title, CliDbPaneCfg, .length_out = &length);
    CLI_TEST_ASSERT_TEXT("lite (sqlite)", title, length);
    const CliDbPaneRow *row = row_at(0u);
    CLI_TEST_ASSERT_TEXT("lite is not connected: Connect reads its schema.", row->text, row->text_length);
    const char *label = tool_label(CLI_DB_PANE_CONNECT, &length);
    CLI_TEST_ASSERT_TEXT("Connect", label, length);
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
    // a thread opens the connection, and the pane stays as it is until the step takes the end
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.reading, CliDbPaneCfg, .at = 0u));
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_CONNECT));
    row = row_at(0u);
    CLI_TEST_ASSERT_TEXT("lite is not connected: Connect reads its schema.", row->text, row->text_length);
    TEST_ASSERT_TRUE(run_ended());
    label = tool_label(CLI_DB_PANE_CONNECT, &length);
    CLI_TEST_ASSERT_TEXT("Disconnect", label, length);
    row = row_at(0u);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_NODE, row->type);
    CLI_TEST_ASSERT_TEXT("main", row->text, row->text_length);
    TEST_ASSERT_TRUE(row->opens);
    TEST_ASSERT_FALSE(row->open);
    CLI_TEST_ASSERT_CONTAINS("\xE2\x97\x8F", EMBED_CALL(cli_db_pane.title, CliDbPaneCfg, .length_out = &length));
}

void test_a_node_pressed_reads_its_level_once_and_a_second_press_closes_it(void)
{
    tree_ready();
    ran("CREATE TABLE t (n INTEGER PRIMARY KEY, name TEXT)");
    ran("INSERT INTO t (n, name) VALUES (1, 'one'), (2, 'two'), (3, NULL)");
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_READ, .root = s_root);
    (void)run_ended();
    const unsigned int main_row = row_of("main");
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, main_row);
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_STOP_READING));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = main_row, .root = s_root));
    // the node opens at once, and its rows come as the step takes the level
    TEST_ASSERT_TRUE(tool_enabled(CLI_DB_PANE_STOP_READING));
    TEST_ASSERT_TRUE(row_at(main_row)->open);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_NONE, row_of("t"));
    TEST_ASSERT_TRUE(run_ended());
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_STOP_READING));
    const unsigned int table_row = row_of("t");
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, table_row);
    TEST_ASSERT_EQUAL_UINT(1u, row_at(table_row)->depth);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = table_row, .root = s_root));
    TEST_ASSERT_TRUE(run_ended());
    const unsigned int column_row = row_of("name");
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, column_row);
    const CliDbPaneRow *const column = row_at(column_row);
    CLI_TEST_ASSERT_CONTAINS("TEXT", column->detail);
    TEST_ASSERT_FALSE(column->opens);
    const unsigned int open_rows = EMBED_CALL(cli_db_pane.rows, CliDbPaneCfg, .at = 0u);
    // the store keeps the level. A second open reads it from the store and takes no cell. The bytes in use of the
    // owner go back to the count after the first open
    const unsigned long long open_use = mmgr_owner_in_use(g_db_pane_owner);
    (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = table_row, .root = s_root);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_NONE, row_of("name"));
    (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = table_row, .root = s_root);
    TEST_ASSERT_EQUAL_UINT(open_rows, EMBED_CALL(cli_db_pane.rows, CliDbPaneCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT64(open_use, mmgr_owner_in_use(g_db_pane_owner));
}

void test_commit_and_roll_back_act_only_while_a_transaction_is_open(void)
{
    tree_ready();
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_COMMIT));
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_ROLLBACK));
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_STOP));
    ran("BEGIN");
    TEST_ASSERT_TRUE(tool_enabled(CLI_DB_PANE_COMMIT));
    TEST_ASSERT_TRUE(tool_enabled(CLI_DB_PANE_ROLLBACK));
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_ROLLBACK, .root = s_root);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u));
    TEST_ASSERT_TRUE(tool_enabled(CLI_DB_PANE_STOP));
    TEST_ASSERT_TRUE(run_ended());
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_COMMIT));
}

void test_a_delete_of_every_row_asks_first_and_runs_only_on_run_it(void)
{
    tree_ready();
    ran("DELETE FROM t");
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_PROMPT, row_at(0u)->type);
    const CliDbPaneRow *sentence = row_at(0u);
    CLI_TEST_ASSERT_TEXT("This DELETE affects every row on lite: 3 rows.", sentence->prompt.text,
                         sentence->prompt.length);
    const CliDbPaneRow *const statement = row_at(1u);
    CLI_TEST_ASSERT_TEXT("DELETE FROM t", statement->prompt.text, statement->prompt.length);
    const CliDbPaneRow *const buttons = row_at(2u);
    TEST_ASSERT_EQUAL_UINT(CLI_PROMPT_ROW_BUTTONS, buttons->prompt.type);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = 2u, .choice = 1u, .root = s_root));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_NODE, row_at(0u)->type);
    ran("DELETE FROM t");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = 2u, .choice = 0u, .root = s_root));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u));
    TEST_ASSERT_TRUE(run_ended());
    ran("SELECT count(*) FROM t");
    CliDbGridCell cell;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_grid.cell, CliDbGridCfg, .at = 0ULL, .column_at = 0u, .cell = &cell));
    CLI_TEST_ASSERT_TEXT("0", cell.text, cell.length);
    ran("INSERT INTO t (n, name) VALUES (1, 'one'), (2, 'two'), (3, NULL)");
}

void test_a_refused_connection_is_as_its_failure(void)
{
    tree_ready();
    chosen("broken");
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
    TEST_ASSERT_TRUE(run_ended());
    const CliDbPaneRow *const row = row_at(0u);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_NOTE, row->type);
    TEST_ASSERT_TRUE(row->failed);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, row->text_length);
    chosen("lite");
}

void test_a_nodes_menu_and_the_panes_own_are_the_catalogs_commands(void)
{
    tree_ready();
    const unsigned int table_row = row_of("t");
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, table_row);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane_tree.menu, CliDbPaneTreeCfg, .at = table_row));
    CommandLineItem row;
    TEST_ASSERT_EQUAL_UINT(4u, menus_own_count());
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 0u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("db-copy-name", row.command);
    TEST_ASSERT_EQUAL_STRING("t", row.args);
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 1u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("db-first-rows", row.command);
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 2u, .item = &row}));
    TEST_ASSERT_TRUE(row.line);
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 3u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("db-read-again", row.command);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane_tree.menu, CliDbPaneTreeCfg, .at = CLI_DB_PANE_NONE));
    TEST_ASSERT_EQUAL_UINT(2u, menus_own_count());
    TEST_ASSERT_TRUE(menus_own_read(&(MenusCfg){.at = 0u, .item = &row}));
    TEST_ASSERT_EQUAL_STRING("db-choose", row.command);
    TEST_ASSERT_EQUAL_STRING("lite", row.args);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg);
    CommandLineItem item;
    TEST_ASSERT_TRUE(menus_named(&(MenusCfg){.name = "db-choose", .item = &item}));
    TEST_ASSERT_TRUE(menus_named(&(MenusCfg){.name = "db-first-rows", .item = &item}));
}

void test_show_its_first_rows_passes_the_tables_rows_to_the_grid(void)
{
    tree_ready();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane_tree.menu, CliDbPaneTreeCfg, .at = row_of("t")));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = "db-first-rows", .count = 0u, .root = s_root));
    TEST_ASSERT_TRUE(run_ended());
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_db_grid.columns, CliDbGridCfg, .at = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, EMBED_CALL(cli_db_grid.rows, CliDbGridCfg, .at = 0ULL));
}

void test_the_form_adds_a_connection_and_removes_it(void)
{
    tree_ready();
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_NEW, .root = s_root);
    const CliDbPaneRow *row = row_at(0u);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_FIELD, row->type);
    TEST_ASSERT_TRUE(row->focused);
    EMBED_CALL(cli_db_pane_input.type, CliDbPaneInputCfg, .text = "second", .size = 6ULL);
    // the type stepped from PostgreSQL to SQLite, and the file typed into its field
    (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = 1u, .root = s_root);
    (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = 1u, .root = s_root);
    row = row_at(1u);
    CLI_TEST_ASSERT_TEXT("SQLite", row->detail, row->detail_length);
    row = row_at(2u);
    CLI_TEST_ASSERT_TEXT("File", row->text, row->text_length);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = 2u, .root = s_root));
    EMBED_CALL(cli_db_pane_input.type, CliDbPaneInputCfg, .text = "two.db", .size = 6ULL);
    const unsigned int rows = EMBED_CALL(cli_db_pane.rows, CliDbPaneCfg, .at = 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_BUTTONS, row_at(rows - 1u)->type);
    (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = rows - 1u, .choice = 0u, .root = s_root);
    unsigned long long length = 0ULL;
    // the title read before the assertion, which reads the length first
    const char *const title = EMBED_CALL(cli_db_pane.title, CliDbPaneCfg, .length_out = &length);
    CLI_TEST_ASSERT_TEXT("second (sqlite)", title, length);
    CliDbConnection found;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_root_name.by_name, CliDbRootNameCfg, .root = s_root, .name = "second",
                                .connection_out = &found, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("two.db", found.file);
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_EDIT, .root = s_root);
    const unsigned int edit_rows = EMBED_CALL(cli_db_pane.rows, CliDbPaneCfg, .at = 0u);
    const CliDbPaneRow *const buttons = row_at(edit_rows - 1u);
    TEST_ASSERT_EQUAL_UINT(2u, buttons->prompt.choices);
    CLI_TEST_ASSERT_TEXT("Remove", buttons->prompt.choice[1], buttons->prompt.choice_length[1]);
    (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = edit_rows - 1u, .choice = 1u, .root = s_root);
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_root_name.by_name, CliDbRootNameCfg, .root = s_root, .name = "second",
                                 .connection_out = &found, .err_msg = &err_msg));
    const char *const none = EMBED_CALL(cli_db_pane.title, CliDbPaneCfg, .length_out = &length);
    CLI_TEST_ASSERT_TEXT("No connection", none, length);
}

void test_disconnect_closes_the_connection_and_lets_its_result_go(void)
{
    tree_ready();
    chosen("lite");
    unsigned long long length = 0ULL;
    const char *label = tool_label(CLI_DB_PANE_CONNECT, &length);
    CLI_TEST_ASSERT_TEXT("Disconnect", label, length);
    ran("SELECT 1");
    TEST_ASSERT_NOT_NULL(EMBED_CALL(cli_db_grid.open, CliDbGridCfg, .at = 0ULL));
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
    TEST_ASSERT_NULL(EMBED_CALL(cli_db_grid.open, CliDbGridCfg, .at = 0ULL));
    label = tool_label(CLI_DB_PANE_CONNECT, &length);
    CLI_TEST_ASSERT_TEXT("Connect", label, length);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_NOTE, row_at(0u)->type);
}

// how many connections open and close one after the other in a case, more than the places for them
#define PANE_ROUNDS 6u

void test_a_statement_waits_for_the_connection_that_it_opens(void)
{
    tree_ready();
    chosen("lite");
    static const char s_statement[] = "SELECT count(*) FROM t";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .root = s_root, .statement = s_statement,
                                .size = EMBED_SIZEOF(s_statement) - 1u, .answered = 0));
    // the statement waits. The pane refuses a second one, and Stop can act
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .root = s_root, .statement = s_statement,
                                 .size = EMBED_SIZEOF(s_statement) - 1u, .answered = 0));
    TEST_ASSERT_TRUE(tool_enabled(CLI_DB_PANE_STOP));
    TEST_ASSERT_TRUE(run_ended());
    CliDbGridCell cell;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_grid.cell, CliDbGridCfg, .at = 0ULL, .column_at = 0u, .cell = &cell));
    CLI_TEST_ASSERT_TEXT("3", cell.text, cell.length);
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, row_of("main"));
}

void test_a_statement_let_go_before_its_connection_opens_does_not_run(void)
{
    tree_ready();
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
    static const char s_statement[] = "DELETE FROM t WHERE n = 1";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .root = s_root, .statement = s_statement,
                                .size = EMBED_SIZEOF(s_statement) - 1u, .answered = 1));
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_STOP, .root = s_root);
    TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_STOP));
    TEST_ASSERT_TRUE(run_ended());
    ran("SELECT count(*) FROM t");
    CliDbGridCell cell;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_grid.cell, CliDbGridCfg, .at = 0ULL, .column_at = 0u, .cell = &cell));
    CLI_TEST_ASSERT_TEXT("3", cell.text, cell.length);
}

void test_a_disconnect_in_the_read_of_a_level_gives_each_place_back(void)
{
    tree_ready();
    for (unsigned int round = 0u; round < PANE_ROUNDS; round += 1u)
    {
        const unsigned int main_row = row_of("main");
        TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, main_row);
        (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = main_row, .root = s_root);
        EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
        TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_NOTE, row_at(0u)->type);
        // the connection opens again at once, beside the reading of the closed one
        EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
        TEST_ASSERT_TRUE(run_ended());
        TEST_ASSERT_FALSE(row_at(row_of("main"))->open);
    }
}

void test_a_choice_of_another_connection_keeps_the_one_that_opens(void)
{
    tree_ready();
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
    chosen("broken");
    TEST_ASSERT_TRUE(run_ended());
    const CliDbPaneRow *const row = row_at(0u);
    TEST_ASSERT_EQUAL_UINT(CLI_DB_PANE_ROW_NOTE, row->type);
    TEST_ASSERT_FALSE(row->failed);
    chosen("lite");
    TEST_ASSERT_TRUE(run_ended());
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, row_of("main"));
}

// a result of 500 rows in the grid, and a page of it that a thread reads
static void page_out(void)
{
    ran("WITH RECURSIVE k(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM k WHERE i < 500) SELECT i FROM k");
    EMBED_CALL(cli_db_grid.reach, CliDbGridCfg, .first = 230ULL, .last = 250ULL);
    (void)EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = 1ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_grid.paging, CliDbGridCfg, .open = cli_db_grid_open(&(CliDbGridCfg){0})));
}

void test_a_statement_waits_for_the_page_that_reads_from_its_connection(void)
{
    tree_ready();
    page_out();
    ran("SELECT count(*) FROM t");
    CliDbGridCell cell;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_grid.cell, CliDbGridCfg, .at = 0ULL, .column_at = 0u, .cell = &cell));
    CLI_TEST_ASSERT_TEXT("3", cell.text, cell.length);
    // Stop lets a statement that waits for a page go
    page_out();
    static const char s_statement[] = "DELETE FROM t WHERE n = 1";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .root = s_root, .statement = s_statement,
                                .size = EMBED_SIZEOF(s_statement) - 1u, .answered = 1));
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_STOP, .root = s_root);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u));
    EMBED_CALL(cli_db_grid.waited, CliDbGridCfg, .at = 0ULL);
    (void)EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = 2ULL);
    ran("SELECT count(*) FROM t");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_grid.cell, CliDbGridCfg, .at = 0ULL, .column_at = 0u, .cell = &cell));
    CLI_TEST_ASSERT_TEXT("3", cell.text, cell.length);
}

void test_a_disconnect_in_the_read_of_a_page_gives_each_place_back(void)
{
    tree_ready();
    for (unsigned int round = 0u; round < PANE_ROUNDS; round += 1u)
    {
        page_out();
        // a read of the list in the read of the page keeps the state of the transaction
        EMBED_CALL(cli_db_pane.read, CliDbPaneCfg, .root = s_root);
        // the last round ends the page and the read of a level, each on the connection that closes
        const unsigned int main_row = row_of("main");
        (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = main_row, .root = s_root);
        EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
        EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_CONNECT, .root = s_root);
        TEST_ASSERT_TRUE(run_ended());
        EMBED_CALL(cli_db_grid.waited, CliDbGridCfg, .at = 0ULL);
        (void)EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = 3ULL);
        unsigned long long length = 0ULL;
        const char *const label = tool_label(CLI_DB_PANE_CONNECT, &length);
        CLI_TEST_ASSERT_TEXT("Disconnect", label, length);
    }
}

// a statement of SQLite that runs for minutes, begun and at work
static void slow_out(void)
{
    static const char s_slow[] =
        "WITH RECURSIVE k(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM k WHERE i < 4000000000) SELECT count(*) FROM k";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .root = s_root, .statement = s_slow,
                                .size = EMBED_SIZEOF(s_slow) - 1u, .answered = 0));
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 300u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u));
}

void test_a_stop_goes_on_a_thread_and_the_connection_answers_after_it(void)
{
    tree_ready();
    for (unsigned int round = 0u; round < PANE_ROUNDS; round += 1u)
    {
        slow_out();
        EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_STOP, .root = s_root);
        // the stop is out until a step takes its end. A second Stop is the same stop
        TEST_ASSERT_TRUE(EMBED_CALL(cli_db_pane.reading, CliDbPaneCfg, .at = 0u));
        EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_STOP, .root = s_root);
        TEST_ASSERT_TRUE(run_ended());
        TEST_ASSERT_FALSE(tool_enabled(CLI_DB_PANE_STOP));
        ran("SELECT count(*) FROM t");
        CliDbGridCell cell;
        TEST_ASSERT_TRUE(EMBED_CALL(cli_db_grid.cell, CliDbGridCfg, .at = 0ULL, .column_at = 0u, .cell = &cell));
        CLI_TEST_ASSERT_TEXT("3", cell.text, cell.length);
    }
}

// the tables of the long level: their names together take many times the stage of a text that grows
#define PANE_TABLES 120u

void test_a_long_level_reads_whole(void)
{
    tree_ready();
    for (unsigned int at = 0u; at < PANE_TABLES; at += 1u)
    {
        char statement[128];
        VerbaLinea line = {statement, EMBED_SIZEOF(statement), 0ULL};
        mmgr_line_put(&line, "CREATE TABLE table_of_the_long_level_");
        mmgr_line_decimal(&line, at, 3u);
        mmgr_line_put(&line, " (n INTEGER)");
        (void)mmgr_line_finish(&line);
        ran(statement);
    }
    EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = CLI_DB_PANE_READ, .root = s_root);
    (void)run_ended();
    (void)EMBED_CALL(cli_db_pane_tree.press, CliDbPaneTreeCfg, .at = row_of("main"), .root = s_root);
    TEST_ASSERT_TRUE(run_ended());
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, row_of("table_of_the_long_level_000"));
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_DB_PANE_NONE, row_of("table_of_the_long_level_119"));
}
