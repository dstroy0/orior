// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_serve.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/view_serve.c
//
// Its cases come from the first suites test_view and test_view_edits.
//
// test_view.c: a view opened on a stored text holds the cursor and the selection. The keys move the cursor by
// characters, words, lines, the line's ends and pages, and Shift makes the selection longer. Text typed replaces the
// selection. Backspace, Delete, Enter and Tab edit.
//
// Undo and redo step the text back and forth, and a run of typed text is one step. The pointer puts the cursor and
// drags a selection, and a double click selects the word. The view follows the cursor, and the frame carries the rows
// in view, the cursor, the anchor and the lines' runs. Each case opens its own view
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/editor/view_edits.h"
#include "ui/cli/src/editor/view_tidy.h"
#include "ui/cli/src/machine/state.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/text/edits.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "check:view";

static const char s_key2[] = "check:words";

static const char s_text[] = "int main\n{\n    return 0;\n}\n";

static const char s_words_text[] = "alpha beta\nalp gamma\n";

static char s_error[256];

static CliViewInput view_key(const char *name)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_KEY;
    input.name = name;
    return input;
}

static CliViewInput view_text(const char *text)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_TEXT;
    input.text = text;
    input.length = CLI_UNITY_LENGTH(text);
    return input;
}

static CliViewInput view_size(unsigned int rows)
{
    CliViewInput input = view_key("");
    input.type = CLI_VIEW_SIZE;
    input.rows = rows;
    input.columns = 80u;
    return input;
}

// the input sent to the view `key`, asserted accepted
static void input_sent_to(const char *key, const CliViewInput *input)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const int accepted =
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = input, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(accepted, s_error);
}

// the input sent to the view, asserted accepted
static void input_sent(const CliViewInput *input)
{
    input_sent_to(s_key, input);
}

// a key sent to the view, asserted accepted
static void key(const CliNameCfg *args)
{
    const CliViewInput input = view_key(args->name);
    input_sent(&input);
}

// text typed into the view, asserted accepted
static void typed(const char *text)
{
    const CliViewInput input = view_text(text);
    input_sent(&input);
}

// a view opened anew on `text` as the file `path`, its language the plugin's by the extension, sized twenty rows
static void fresh_named(const char *text, const char *path)
{
    CliShape shape;
    const CliViewInput size = view_size(20u);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = path));
    input_sent(&size);
}

// a view opened anew on `text`, as a file of the C plugin's language
static void fresh(const char *text)
{
    fresh_named(text, "check/view.c");
}

// a new view on `text`, `rows` rows high. The C plugin's grammar colors it as it colors the branch of a file, and its
// regions become folding ranges
static void colored_view(const char *text, unsigned int rows)
{
    char id[CLI_NAME_MAX_LEN];
    char grammar[CLI_NAME_MAX_LEN];
    const CliViewInput size = view_size(rows);
    VerbaLinea why = {s_error, sizeof(s_error), 0ULL};
    fresh_named(text, "check/view.c");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg,
                                .path = "check/view.c", .id_out = id));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = id, .key = grammar, .err_msg = &why));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = s_key, .grammar = grammar));
    cli_document_walk();
    input_sent(&size);
}

// the C text's view, sized three rows
static void main_view(void)
{
    colored_view(s_text, 3u);
}

// a second text stored and viewed, its cursor pressed to after `alp` on the second line
static void words_view(void)
{
    const CliViewInput sized = {CLI_VIEW_SIZE, NULL, NULL, 0ULL, 0u, 0ULL, 0ULL, 0u, 0, 0ULL, 10u, 40u, 0};
    const CliViewInput pressed = {
        CLI_VIEW_POINTER, NULL, NULL, 0ULL, CLI_VIEW_POINTER_DOWN, 1ULL, 3ULL, 1u, 0, 0ULL, 0u, 0u, 0};
    const CliViewInput released = {
        CLI_VIEW_POINTER, NULL, NULL, 0ULL, CLI_VIEW_POINTER_UP, 1ULL, 3ULL, 1u, 0, 0ULL, 0u, 0u, 0};
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key2, .text = s_words_text,
                                .size = sizeof(s_words_text) - 1u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key2, .path = "check/words.txt"));
    input_sent_to(s_key2, &sized);
    input_sent_to(s_key2, &pressed);
    input_sent_to(s_key2, &released);
}

static void view_set_up(void)
{
    cli_unity_begun();
}

static void view_tear_down(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
}

// whether the view's text reads modified against its save point
static int modified_now(void)
{
    return EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = s_key);
}

// the words a call passes, each put after the others with a space, and their count
static char s_view_words[1024];

static VerbaLinea s_view_words_line;

static unsigned int s_view_words_count;

static void view_word_noted(const CliEachTextLengthCfg *args)
{
    mmgr_line_put_n(&s_view_words_line, args->text, args->length);
    mmgr_line_ch(&s_view_words_line, ' ');
    s_view_words_count += 1u;
}

void test_a_view_opens_at_its_save_point_and_an_edit_moves_it_away(void)
{
    fresh(s_text);
    TEST_ASSERT_FALSE_MESSAGE(modified_now(), "a view opens at its save point");
    typed("x");
    TEST_ASSERT_TRUE(modified_now());
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    TEST_ASSERT_FALSE_MESSAGE(modified_now(), "undo back to the save point");
    EMBED_CALL(key, CliNameCfg, .name = "redo");
    TEST_ASSERT_TRUE(modified_now());
}

void test_a_save_point_put_marks_the_view_where_it_is(void)
{
    fresh(s_text);
    typed("a");
    EMBED_CALL(cli_view_table.saved, CliViewCfg, .key = s_key);
    TEST_ASSERT_FALSE(modified_now());
    typed("b");
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "a character joined to the saved step moves it past the save point");
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "undo takes the whole step back, before the save point");
    EMBED_CALL(key, CliNameCfg, .name = "redo");
    TEST_ASSERT_TRUE(modified_now());
}

void test_a_save_point_on_steps_let_go_is_lost_until_put_again(void)
{
    fresh(s_text);
    EMBED_CALL(key, CliNameCfg, .name = "End");
    typed("a");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    EMBED_CALL(cli_view_table.saved, CliViewCfg, .key = s_key);
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    typed("c");
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "the step saved at was let go");
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    TEST_ASSERT_TRUE(modified_now());
    EMBED_CALL(cli_view_table.saved, CliViewCfg, .key = s_key);
    TEST_ASSERT_FALSE(modified_now());
    EMBED_CALL(cli_view_table.unsaved, CliViewCfg, .key = s_key);
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "a save point lost reads modified where the view is");
}

void test_a_view_served_records_the_servers_path_found_until_it_closes(void)
{
    char full[CLI_PATH_MAX_LEN];
    words_view();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = s_key2, .full_out = full));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_view_full.served_set, CliViewFullCfg, .key = s_key2, .full = "/tree/check/words.txt"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = s_key2, .full_out = full));
    TEST_ASSERT_EQUAL_STRING("/tree/check/words.txt", full);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_full.serving, CliViewFullCfg, .full = "/tree/check/words.txt"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_full.serving, CliViewFullCfg, .full = "/tree/check/other.txt"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = s_key2, .path_out = full));
    TEST_ASSERT_EQUAL_STRING("check/words.txt", full);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_full.serving, CliViewFullCfg, .full = "/tree/check/words.txt"));
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
}

void test_a_views_change_is_reported_once_and_its_words_and_map_come_off_the_walk(void)
{
    main_view();
    // the names within the word lines of the cursor, the one the cursor is in left out
    s_view_words_count = 0u;
    s_view_words_line = (VerbaLinea){s_view_words, sizeof(s_view_words), 0ULL};
    cli_view_words_each(&(CliViewWordsCfg){.key = s_key, .each = view_word_noted, .context = NULL});
    (void)mmgr_line_finish(&s_view_words_line);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, s_view_words_count);
    CLI_TEST_ASSERT_CONTAINS("main", s_view_words);
    (void)EMBED_CALL(cli_view_table.changed_clear, CliViewCfg, .key = s_key);
    typed("x");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.changed_clear, CliViewCfg, .key = s_key));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_table.changed_clear, CliViewCfg, .key = s_key));
    unsigned long long capacity = 0ULL;
    const CarcerMovableEntry *const map =
        EMBED_CALL(cli_document_map.map_alloc, CliDocumentMapCfg, .key = s_key, .first = 0ULL, .last = 4ULL, .tab = 4u,
                   .owner = g_cli_text_owner, .map = NULL, .capacity = &capacity);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, capacity);
    TEST_ASSERT_NOT_NULL(map);
    CliDocumentMapHead head = {0ULL, 0u, 0u};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = map, .dst = &head, .bytes = sizeof(head)});
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4u, head.count);
    TEST_ASSERT_GREATER_THAN_UINT(0u, head.bars);
    (void)g_platform_guard->movable_buf_release(map, g_cli_text_owner);
}

// ---- the cases of the first suite test_view_edits ----

static const char view_edits_s_key[] = "view_edits_check";

static const char view_edits_s_text[] = "alpha\nbeta\ngamma\n";

static char s_why[CLI_ERR_MSG_MAX_LEN];

static void view_edits_set_up(void)
{
    cli_unity_begun();
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = view_edits_s_key,
                                .text = view_edits_s_text, .size = sizeof(view_edits_s_text) - 1u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = view_edits_s_key, .path = "check/edits.txt"));
}

static void view_edits_tear_down(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = view_edits_s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = view_edits_s_key);
}

void test_a_key_with_no_view_is_refused(void)
{
    const CliEdit edit = {{0ULL, 0ULL}, {0ULL, 0ULL}, "x", 1ULL};
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = "no_such_view", .edit = &edit,
                                 .count = 1u, .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_view[] = {
    "test_a_save_point_on_steps_let_go_is_lost_until_put_again",
    "test_a_save_point_put_marks_the_view_where_it_is",
    "test_a_view_opens_at_its_save_point_and_an_edit_moves_it_away",
    "test_a_view_served_records_the_servers_path_found_until_it_closes",
    "test_a_views_change_is_reported_once_and_its_words_and_map_come_off_the_walk",
    NULL};
static const char *const s_fixture_view_edits[] = {"test_a_key_with_no_view_is_refused", NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_view))
    {
        view_set_up();
    }
    if (fixture_holds(s_fixture_view_edits))
    {
        view_edits_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_view))
    {
        view_tear_down();
    }
    if (fixture_holds(s_fixture_view_edits))
    {
        view_edits_tear_down();
    }
}
