// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_definitions.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/definitions.c
//
// A file's rows start with its type's forms. In a file of the bridge's folder, the bridge of the key under the cursor
// comes after them. The rows read the tree's own oracle tables and bridge
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/bridge.h"
#include "ui/cli/src/editor/definitions.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/view.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "check:definitions";

static const char s_map_text[] = "klm cu\nkey word_copy word_copy\n";

static char s_root[CLI_PATH_MAX_LEN];

// the view under the key opened anew on `text` as the file `path`, its cursor on `line` at `column`
static void opened(const char *text, const char *path, unsigned long long line, unsigned long long column)
{
    CliShape shape;
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = path));
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_SIZE;
    input.name = "";
    input.rows = 20u;
    input.columns = 80u;
    char error[256];
    VerbaLinea err_msg = {error, sizeof(error), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg));
    input.type = CLI_VIEW_POSITION;
    input.row = line;
    input.column = column;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg));
}

// the rows read for the view, as the file `path`
static int read_for(const char *path, int again)
{
    return EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = s_root, .key = s_key, .path = path,
                      .again = again);
}

// the first row of `kind` whose text is `text`, NULL text for any, into `row`: its place, or the row count for none
static unsigned int row_found(unsigned int kind, const char *text, CliDefinitionsRow *row)
{
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = at, .row = row));
        if ((row->kind == kind) &&
            ((text == NULL) ||
             cellul.eq(&(CatenaFinitaCfg){.src = row->text, .other = text, .cap = CLI_DEFINITIONS_TEXT})))
        {
            return at;
        }
    }
    return count;
}

void setUp(void)
{
    cli_unity_begun();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = s_root));
}

void tearDown(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
    (void)EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = s_root, .key = NULL, .path = NULL);
}

void test_a_files_rows_start_with_its_types_name_and_its_forms(void)
{
    opened("klm cu\n", "x/cu.klm", 0ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for("x/cu.klm", 0));
    CliDefinitionsRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = 0u, .row = &row));
    TEST_ASSERT_EQUAL_UINT(CLI_DEFINITIONS_HEAD, row.kind);
    TEST_ASSERT_EQUAL_STRING("klm", row.text);
    TEST_ASSERT_EQUAL_STRING("includes/file_defs/klm/klm.oracle.tsv", row.path);
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    const unsigned int form = row_found(CLI_DEFINITIONS_FORM, "key <name> <form>", &row);
    TEST_ASSERT_LESS_THAN_UINT(count, form);
    TEST_ASSERT_TRUE(row.aside[0] != '\0');
    TEST_ASSERT_EQUAL_STRING("includes/file_defs/klm/klm.oracle.tsv", row.path);
    TEST_ASSERT_TRUE(row.line > 0ULL);
}

void test_a_file_outside_the_bridges_folder_has_no_bridge(void)
{
    opened(s_map_text, "x/cu.klm", 1ULL, 6ULL);
    TEST_ASSERT_TRUE(read_for("x/cu.klm", 0));
    CliDefinitionsRow row;
    TEST_ASSERT_EQUAL_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                           row_found(CLI_DEFINITIONS_KEY, NULL, &row));
}

void test_a_bridge_file_shows_the_bridge_of_the_key_under_the_cursor(void)
{
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 1ULL, 6ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_EQUAL_STRING("word_copy", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    CliDefinitionsRow row;
    const unsigned int head = row_found(CLI_DEFINITIONS_HEAD, CLI_BRIDGE_DIR "/Lstar.klq", &row);
    TEST_ASSERT_LESS_THAN_UINT(count, head);
    const unsigned int key = row_found(CLI_DEFINITIONS_KEY, "word_copy", &row);
    TEST_ASSERT_LESS_THAN_UINT(count, key);
    TEST_ASSERT_TRUE(head < key);
    TEST_ASSERT_EQUAL_STRING(CLI_BRIDGE_DIR "/Lstar.klq", row.path);
    const unsigned int pair = row_found(CLI_DEFINITIONS_PAIR, NULL, &row);
    TEST_ASSERT_TRUE(key < pair);
    TEST_ASSERT_LESS_THAN_UINT(count, pair);
    TEST_ASSERT_EQUAL_UINT(1u, row.depth);
    TEST_ASSERT_EQUAL_STRING_LEN("word_copy ~ ", row.text, 12u);
    const unsigned int maps = row_found(CLI_DEFINITIONS_HEAD, "maps", &row);
    const unsigned int map = row_found(CLI_DEFINITIONS_MAP, "cu", &row);
    TEST_ASSERT_TRUE((pair < maps) && (maps < map) && (map < count));
    TEST_ASSERT_EQUAL_STRING("word_copy", row.aside);
    TEST_ASSERT_EQUAL_STRING(CLI_BRIDGE_DIR "/cu.klm", row.path);
    const unsigned int rulesets = row_found(CLI_DEFINITIONS_HEAD, "rulesets", &row);
    const unsigned int ruleset = row_found(CLI_DEFINITIONS_RULESET, "cu.krs", &row);
    TEST_ASSERT_TRUE((map < rulesets) && (rulesets < ruleset) && (ruleset < count));
    TEST_ASSERT_EQUAL_STRING(CLI_BRIDGE_DIR "/cu.krs", row.path);
}

void test_a_word_that_is_no_key_shows_the_type_alone(void)
{
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 1ULL, 1ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_EQUAL_STRING("key", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    CliDefinitionsRow row;
    TEST_ASSERT_EQUAL_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                           row_found(CLI_DEFINITIONS_KEY, NULL, &row));
    TEST_ASSERT_LESS_THAN_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                               row_found(CLI_DEFINITIONS_HEAD, "klm", &row));
}

void test_the_rows_stay_for_the_same_word_unless_read_again(void)
{
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 1ULL, 6ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_FALSE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 1));
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 1ULL, 1ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
}

void test_a_file_with_no_type_table_has_no_rows(void)
{
    opened("int main;\n", "x/main.c", 0ULL, 0ULL);
    (void)read_for("x/main.c", 0);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u));
}

void test_no_view_gives_no_rows(void)
{
    opened("klm cu\n", "x/cu.klm", 0ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for("x/cu.klm", 0));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = s_root, .key = NULL, .path = NULL));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u));
    CliDefinitionsRow row;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = 0u, .row = &row));
}
