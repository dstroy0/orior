// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_definitions.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/definitions.c
//
// A file's rows start with its type's forms. In a file of the bridge's folder, a .klq or a .klm, the bridge of the key
// on the cursor's line comes after them. While the search has text, the rows are the keys that hold it. The rows read
// the tree's own oracle tables and bridge
#include "base/pool/pool.h"
#include "includes/develop/editor/view.h"
#include "text/document/document.h"
#include "ui/cli/src/editor/bridge.h"
#include "ui/cli/src/editor/definitions.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "check:definitions";

static const char s_map_text[] = "klm cu\nkey word_copy word_copy\n";

static const char s_type_text[] = "klm cu\nkey lane_body lane_body\ntype lane_body nop\n";

static const char s_klq_text[] = "klq Lstar\nkey word_copy\npair word_copy thread_idx_x\nopen 0\n";

static const char s_rules_text[] = "krs cu\nform word_copy to from = {to} = {from};\n";

static char s_root[PATH_MAX_LEN];

// the view under the key opened anew on `text` as the file `path`, its cursor on `line` at `column`
static void opened(const char *text, const char *path, unsigned long long line, unsigned long long column)
{
    EditorShape shape;
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key, .path = path));
    ViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = EMBED_SIZEOF(input)});
    input.type = VIEW_SIZE;
    input.name = "";
    input.rows = 20u;
    input.columns = 80u;
    char error[256];
    VerbaLinea err_msg = {error, EMBED_SIZEOF(error), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg));
    input.type = VIEW_POSITION;
    input.row = line;
    input.column = column;
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_key, .input = &input, .err_msg = &err_msg));
}

// the rows read for the view, as the file `path`
static int read_for(const char *path, int again)
{
    return EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = s_root, .key = s_key, .path = path,
                      .again = again);
}

// the first row of `kind` whose text is `text`, EMBED_NULL text for any, into `row`: its place, or the row count for
// none
static unsigned int row_found(unsigned int kind, const char *text, CliDefinitionsRow *row)
{
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = at, .row = row));
        if ((row->kind == kind) &&
            ((text == EMBED_NULL) ||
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
    TEST_ASSERT_TRUE(EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = s_root));
}

void tearDown(void)
{
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
    EMBED_CALL(cli_definitions.clear, CliDefinitionsCfg, .at = 0u);
    (void)EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = s_root, .key = EMBED_NULL, .path = EMBED_NULL);
}

void test_a_files_rows_start_with_its_types_name_and_its_forms(void)
{
    opened("klm cu\n", "x/cu.klm", 0ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for("x/cu.klm", 0));
    CliDefinitionsRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = 0u, .row = &row));
    TEST_ASSERT_EQUAL_UINT(CLI_DEFINITIONS_HEAD, row.kind);
    TEST_ASSERT_EQUAL_STRING("klm", row.text);
    TEST_ASSERT_EQUAL_STRING("deps/base/includes/file_defs/klm/klm.oracle.tsv", row.path);
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    const unsigned int form = row_found(CLI_DEFINITIONS_FORM, "key <name> <form>", &row);
    TEST_ASSERT_LESS_THAN_UINT(count, form);
    TEST_ASSERT_TRUE(row.aside[0] != '\0');
    TEST_ASSERT_EQUAL_STRING("deps/base/includes/file_defs/klm/klm.oracle.tsv", row.path);
    TEST_ASSERT_TRUE(row.line > 0ULL);
}

void test_a_ruleset_outside_the_bridges_folder_has_no_bridge(void)
{
    opened(s_rules_text, "x/cu.krs", 1ULL, 6ULL);
    (void)read_for("x/cu.krs", 0);
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    CliDefinitionsRow row;
    TEST_ASSERT_EQUAL_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                           row_found(CLI_DEFINITIONS_KEY, EMBED_NULL, &row));
}

void test_a_map_outside_the_bridges_folder_shows_the_bridge_of_its_key(void)
{
    opened(s_map_text, "x/cu.klm", 1ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for("x/cu.klm", 0));
    TEST_ASSERT_EQUAL_STRING("word_copy", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    CliDefinitionsRow row;
    TEST_ASSERT_LESS_THAN_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                               row_found(CLI_DEFINITIONS_KEY, "word_copy", &row));
}

void test_a_klq_line_gives_the_key_of_the_key_line_above_it(void)
{
    opened(s_klq_text, CLI_BRIDGE_DIR "/Lstar.klq", 3ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/Lstar.klq", 0));
    TEST_ASSERT_EQUAL_STRING("word_copy", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    opened(s_klq_text, CLI_BRIDGE_DIR "/Lstar.klq", 2ULL, 0ULL);
    TEST_ASSERT_FALSE(read_for(CLI_BRIDGE_DIR "/Lstar.klq", 0));
    TEST_ASSERT_EQUAL_STRING("word_copy", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    opened(s_klq_text, CLI_BRIDGE_DIR "/Lstar.klq", 0ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/Lstar.klq", 0));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
}

void test_a_type_line_of_a_map_gives_its_names_key_and_its_notes(void)
{
    opened(s_type_text, CLI_BRIDGE_DIR "/cu.klm", 2ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_EQUAL_STRING("lane_body", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    CliDefinitionsRow row;
    const unsigned int key = row_found(CLI_DEFINITIONS_KEY, "lane_body", &row);
    TEST_ASSERT_LESS_THAN_UINT(count, key);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = key + 1u, .row = &row));
    TEST_ASSERT_EQUAL_UINT(CLI_DEFINITIONS_NOTE, row.kind);
    TEST_ASSERT_EQUAL_STRING("no pairs", row.text);
    const unsigned int map = row_found(CLI_DEFINITIONS_MAP, "cu", &row);
    TEST_ASSERT_LESS_THAN_UINT(count, map);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = map + 1u, .row = &row));
    TEST_ASSERT_EQUAL_UINT(CLI_DEFINITIONS_NOTE, row.kind);
    TEST_ASSERT_EQUAL_UINT(2u, row.depth);
}

void test_an_entry_of_a_ruleset_gives_its_second_word(void)
{
    opened(s_rules_text, CLI_BRIDGE_DIR "/cu.krs", 1ULL, 30ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.krs", 0));
    TEST_ASSERT_EQUAL_STRING("word_copy", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    CliDefinitionsRow row;
    TEST_ASSERT_LESS_THAN_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                               row_found(CLI_DEFINITIONS_KEY, "word_copy", &row));
}

void test_the_search_lists_the_keys_that_hold_its_text_with_their_tally(void)
{
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 1ULL, 0ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    EMBED_CALL(cli_definitions.type, CliDefinitionsCfg, .text = "WORD_CO", .length = 7ULL);
    char query[CLI_DEFINITIONS_QUERY];
    TEST_ASSERT_EQUAL_UINT64(7ULL, EMBED_CALL(cli_definitions.query, CliDefinitionsCfg, .text_out = query));
    TEST_ASSERT_EQUAL_STRING("WORD_CO", query);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    const unsigned int count = EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u);
    CliDefinitionsRow row;
    TEST_ASSERT_EQUAL_UINT(0u, row_found(CLI_DEFINITIONS_HEAD, CLI_BRIDGE_DIR "/Lstar.klq", &row));
    const unsigned int listed = row_found(CLI_DEFINITIONS_LISTED, "word_copy", &row);
    TEST_ASSERT_LESS_THAN_UINT(count, listed);
    TEST_ASSERT_EQUAL_STRING("1 pairs, 1 open, 0 closed", row.aside);
    TEST_ASSERT_EQUAL_STRING(CLI_BRIDGE_DIR "/Lstar.klq", row.path);
    TEST_ASSERT_EQUAL_UINT(count, row_found(CLI_DEFINITIONS_FORM, EMBED_NULL, &row));
    EMBED_CALL(cli_definitions.erase, CliDefinitionsCfg, .at = 0u);
    TEST_ASSERT_EQUAL_UINT64(6ULL, EMBED_CALL(cli_definitions.query, CliDefinitionsCfg, .text_out = query));
    EMBED_CALL(cli_definitions.clear, CliDefinitionsCfg, .at = 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(cli_definitions.query, CliDefinitionsCfg, .text_out = query));
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_LESS_THAN_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                               row_found(CLI_DEFINITIONS_KEY, "word_copy", &row));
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
    const unsigned int pair = row_found(CLI_DEFINITIONS_PAIR, EMBED_NULL, &row);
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

void test_a_line_that_names_no_key_shows_the_type_alone(void)
{
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 0ULL, 1ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_definitions.word, CliDefinitionsCfg, .at = 0u));
    CliDefinitionsRow row;
    TEST_ASSERT_EQUAL_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                           row_found(CLI_DEFINITIONS_KEY, EMBED_NULL, &row));
    TEST_ASSERT_LESS_THAN_UINT(EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u),
                               row_found(CLI_DEFINITIONS_HEAD, "klm", &row));
}

void test_the_rows_stay_for_the_same_key_unless_read_again(void)
{
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 1ULL, 6ULL);
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_FALSE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    TEST_ASSERT_TRUE(read_for(CLI_BRIDGE_DIR "/cu.klm", 1));
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 1ULL, 1ULL);
    TEST_ASSERT_FALSE(read_for(CLI_BRIDGE_DIR "/cu.klm", 0));
    opened(s_map_text, CLI_BRIDGE_DIR "/cu.klm", 0ULL, 1ULL);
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
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_definitions.read, CliDefinitionsCfg, .root = s_root, .key = EMBED_NULL, .path = EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_definitions.rows, CliDefinitionsCfg, .at = 0u));
    CliDefinitionsRow row;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_definitions.row, CliDefinitionsCfg, .at = 0u, .row = &row));
}
