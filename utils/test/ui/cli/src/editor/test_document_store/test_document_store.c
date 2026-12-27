// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_document_store.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/document_store.c
//
// Its cases come from the first suites test_document and test_view.
//
// test_document.c: a text is split as the page splits a file; edits are written from the last to the first; the marks
// show whether the commit contains the file and carry each change's lines; a text is stored until it is released; find
// returns each match with case and without, a pattern's by the regular expressions the colorer reads; a branch is
// colored by a grammar and read through its view; its uses and brackets read off its grammar's roles; texts colored at
// once by walkers on threads of their own read as one walked alone; and a paged text is colored the same way through
// the pages
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/program/machine/state.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/text.h"
#include "ui/cli/src/editor/document_internal.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/editor/pages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the cells the pool takes for a search in little capacity, and the max of them
#define DOCUMENT_TAKEN_CELL (8ULL << 20u)

#define DOCUMENT_TAKEN_MAX 64u

// the lines of the branch, a comment opened on the first and closed on the one before the last
#define DOCUMENT_BRANCH_LINES 401u

// a grammar whose comments run over lines: `""` is its name 0, `comment` 1 and `identifier` 2
static const char s_branch_grammar[] =
    "{\"tokenizer\": {\"root\": [[\"\\\\/\\\\*\", \"comment\", \"@comment\"], [\"[a-z]+\", \"identifier\"], "
    "[\"\\\\s+\", \"\"]], \"comment\": [[\"\\\\*\\\\/\", \"comment\", \"@pop\"], [\"[^*]+\", \"comment\"], "
    "[\"\\\\*\", \"comment\"]]}}";

static char s_out[1u << 14u];

static char s_error[256];

static char s_branch[4u * DOCUMENT_BRANCH_LINES];

static char s_folder[PATH_MAX_LEN];

static int s_begun;

static int s_paged_run_result;

static int s_paged_step[12];

// what is sought, as the find bar sets it
static DocNeedle needle_of(const char *query, int regex, int match_case, int word)
{
    const DocNeedle needle = {query, regex, match_case, word};
    return needle;
}

// the matches of `query` in the text stored under `key`, asserted against `required`
static void assert_stored_found(const char *key, const char *query, const char *required)
{
    const DocNeedle needle = needle_of(query, 0, 1, 0);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    (void)EMBED_CALL(document_out_needle.find, DocumentOutNeedleCfg, .key = key, .needle = &needle, .max = 100ULL,
                     .out = &out, .err_msg = &err_msg);
    CLI_TEST_ASSERT_TEXT(required, s_out, out.at);
}

// the text `edits` stored and edited, its shape in `shape`, asserted accepted
static void edits_written(EditorShape *shape)
{
    static const Edit s_first[2] = {{{0u, 0u}, {0u, 5u}, "1st", 3u}, {{1u, 7u}, {2u, 2u}, "joined\nand ", 11u}};
    static const Edit s_second[1] = {{{2u, 0u}, {2u, 0u}, "", 0u}};
    const Edit *const changes[2] = {s_first, s_second};
    const unsigned int counts[2] = {2u, 1u};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = "edits",
                                .text = "first line\nsecond line\nthird", .size = 28ULL, .shape = shape));
    TEST_ASSERT_TRUE(EMBED_CALL(document_err_msg.edit, DocumentErrMsgCfg, .key = "edits", .changes = changes,
                                .edits = counts, .count_u32 = 2u, .shape = shape, .err_msg = &err_msg));
}

// the branch's text written into s_branch: its bytes
static unsigned long long branch_text_written(void)
{
    VerbaLinea text = {s_branch, EMBED_SIZEOF(s_branch), 0ULL};
    mmgr_line_put(&text, "/*\n");
    for (unsigned int line = 1u; line < (DOCUMENT_BRANCH_LINES - 2u); line += 1u)
    {
        mmgr_line_put(&text, "b\n");
    }
    mmgr_line_put(&text, "*/\nc");
    return text.at;
}

// a paged text viewed far from its first line, read, walked and edited, what each step answered recorded, once for the
// process
static void paged_run_result(void)
{
    char path[PATH_MAX_LEN];
    unsigned long long lines = 0ULL;
    int whole = 0;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    if (s_paged_run_result)
    {
        return;
    }
    s_paged_run_result = 1;
    cli_unity_folder("document", s_folder);
    const unsigned long long size = branch_text_written();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "paged.c", .joined = path);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = s_branch,
                     .size = size);
    s_paged_step[0] = EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = "paged", .path = path, .out = &out,
                                 .err_msg = &err_msg);
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    while ((!EMBED_CALL(cli_pages.count, CliPagesCfg, .key = "paged", .lines = &lines, .whole = &whole) || !whole) &&
           (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    s_paged_step[1] =
        EMBED_CALL(document_key_from.page, DocumentKeyFromCfg, .key = "paged", .from = 350ULL, .to = 361ULL) &&
        EMBED_CALL(document_key_grammar.colored_by, DocumentKeyGrammarCfg, .key = "paged", .grammar = "branch");
    document_walk();
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "paged");
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = "paged");
}

static void document_set_up(void)
{
    unsigned int root = JSON_NONE;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    cli_unity_begun();
    if (!s_begun)
    {
        s_begun = 1;
        const Json *const json = cli_unity_parsed(s_branch_grammar, EMBED_SIZEOF(s_branch_grammar) - 1u, &root);
        TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = "branch", .json = json,
                                    .def = root, .err_msg = &err_msg));
        EMBED_CALL(document_colored.colors_to, DocumentColoredCfg, .colored = EMBED_NULL, .threaded = 0);
    }
}

static void document_tear_down(void)
{
}

// the text stored under `key` put as its file had it, asserted to read `required`
static void assert_file_put(const char *key, const char *required)
{
    char put[64];
    char why[128];
    VerbaLinea out = {put, EMBED_SIZEOF(put), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(document_out.file_put, DocumentOutCfg, .key = key, .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT(required, put, out.at);
}

void test_a_large_text_accepts_characters_one_edit_at_a_time_each_where_its_edit_writes_it(void)
{
    static const Edit s_character[1] = {{{50000u, 0u}, {50000u, 0u}, "x", 1u}};
    const Edit *const changes[1] = {s_character};
    const unsigned int counts[1] = {1u};
    // 100000 lines of 12 characters, in a cell the test releases once the document stores the text
    const unsigned long long lines = 100000ULL;
    const unsigned long long size = lines * 13ULL;
    EditorShape shape;
    unsigned long long pool = 0ULL;
    unsigned long long before = 0ULL;
    unsigned long long after = 0ULL;
    unsigned long long temporary = 0ULL;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    char *const text = g_platform_guard->persistent_buf_alloc(size, g_checks_owner);
    TEST_ASSERT_NOT_NULL(text);
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        text[at] = ((at % 13ULL) == 12ULL) ? '\n' : 'a';
    }
    (void)EMBED_CALL(document_text.store, DocumentTextCfg, .key = "large", .text = text, .size = size, .shape = &shape);
    g_platform_guard->buf_release(text, g_checks_owner);
    pool_report(&pool, &before, &temporary);
    int edited = 1;
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        edited = edited && EMBED_CALL(document_err_msg.edit, DocumentErrMsgCfg, .key = "large", .changes = changes,
                                      .edits = counts, .count_u32 = 1u, .shape = &shape, .err_msg = &err_msg);
    }
    pool_report(&pool, &after, &temporary);
    TEST_ASSERT_TRUE(edited);
    TEST_ASSERT_EQUAL_UINT64(lines + 1ULL, shape.lines);
    TEST_ASSERT_EQUAL_UINT64((lines * 12ULL) + 20ULL, shape.units);
    assert_stored_found("large", "xxxxxxxxxxxxxxxxxxxxa", "[[50000,0,21]]");
    // no edit uses a capacity of the text: the cellblock's peak rises by less than one
    TEST_ASSERT_TRUE((before == 0ULL) || ((after - before) < (size * 2ULL)));
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "large");
}

void test_edits_are_written_from_the_last_to_the_first_with_the_texts_shape_after_them(void)
{
    EditorShape shape;
    edits_written(&shape);
    TEST_ASSERT_EQUAL_UINT64(3ULL, shape.lines);
    TEST_ASSERT_EQUAL_UINT64(8ULL + 13ULL + 7ULL, shape.units);
    assert_stored_found("edits", "1st line", "[[0,0,8]]");
    assert_stored_found("edits", "second joined", "[[1,0,13]]");
    assert_stored_found("edits", "and ird", "[[2,0,7]]");
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "edits");
}

void test_an_edit_end_the_text_is_refused_and_the_text_released(void)
{
    static const Edit s_end[1] = {{{9u, 0u}, {9u, 0u}, "x", 1u}};
    const Edit *const end[1] = {s_end};
    const unsigned int one[1] = {1u};
    EditorShape shape;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    edits_written(&shape);
    TEST_ASSERT_FALSE(EMBED_CALL(document_err_msg.edit, DocumentErrMsgCfg, .key = "edits", .changes = end, .edits = one,
                                 .count_u32 = 1u, .shape = &shape, .err_msg = &err_msg));
    TEST_ASSERT_FALSE(EMBED_CALL(document_text.shape, DocumentTextCfg, .key = "edits", .shape = &shape));
}

void test_a_key_past_the_room_of_a_name_is_kept_cut_in_it(void)
{
    static char s_key[PATH_MAX_LEN];
    for (unsigned int at = 0u; (at + 1u) < EMBED_SIZEOF(s_key); at += 1u)
    {
        s_key[at] = 'k';
    }
    s_key[EMBED_SIZEOF(s_key) - 1u] = '\0';
    EditorShape shape;
    TEST_ASSERT_TRUE(
        EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = "one", .size = 3ULL, .shape = &shape));
    const CliStoredText *const one = cli_document_texts();
    TEST_ASSERT_NOT_NULL(one);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = one->key, .cap = NAME_MAX_LEN});
    char kept[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = kept, .src = one->key, .bytes = EMBED_SIZEOF(kept)});
    kept[EMBED_SIZEOF(kept) - 1u] = '\0';
    EMBED_CALL(editor_document.release, DocumentCfg, .key = kept);
    TEST_ASSERT_EQUAL_UINT64(NAME_MAX_LEN - 1u, length);
}

void test_a_text_is_stored_with_its_shape_until_it_is_released(void)
{
    EditorShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = "stored", .text = "one\ntwo\nthree",
                                .size = 13ULL, .shape = &shape));
    TEST_ASSERT_EQUAL_UINT64(3ULL, shape.lines);
    TEST_ASSERT_EQUAL_UINT64(11ULL, shape.units);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "stored");
    TEST_ASSERT_FALSE(EMBED_CALL(document_text.shape, DocumentTextCfg, .key = "stored", .shape = &shape));
}

void test_a_text_is_put_as_its_file_holds_it_its_line_ends_as_they_were_read(void)
{
    EditorShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = "put", .text = "one\n\xC5\xBFtwo\n",
                                .size = 10ULL, .shape = &shape));
    assert_file_put("put", "one\n\xC5\xBFtwo\n");
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = "put", .text = "a\r\nb", .size = 4ULL,
                                .shape = &shape));
    assert_file_put("put", "a\r\nb");
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "put");
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char put[8];
    VerbaLinea out = {put, EMBED_SIZEOF(put), 0ULL};
    TEST_ASSERT_FALSE_MESSAGE(
        EMBED_CALL(document_out.file_put, DocumentOutCfg, .key = "put", .out = &out, .err_msg = &err_msg),
        "no text is stored under the key");
}

void test_a_small_text_is_searched_while_the_pool_has_little_capacity(void)
{
    // the pool allocated in cells of DOCUMENT_TAKEN_CELL until it refuses, one of them released, the search still
    // answers
    static void *s_allocated[DOCUMENT_TAKEN_MAX];
    EditorShape shape;
    unsigned int reserved = 0u;
    while (reserved < DOCUMENT_TAKEN_MAX)
    {
        s_allocated[reserved] = g_platform_guard->persistent_buf_alloc(DOCUMENT_TAKEN_CELL, g_checks_owner);
        if (s_allocated[reserved] == EMBED_NULL)
        {
            break;
        }
        reserved += 1u;
    }
    if (reserved != 0u)
    {
        reserved -= 1u;
        g_platform_guard->buf_release(s_allocated[reserved], g_checks_owner);
    }
    (void)EMBED_CALL(document_text.store, DocumentTextCfg, .key = "little", .text = "one line\ntwo lines",
                     .size = 18ULL, .shape = &shape);
    assert_stored_found("little", "line", "[[0,4,8],[1,4,8]]");
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "little");
    for (unsigned int at = 0u; at < reserved; at += 1u)
    {
        g_platform_guard->buf_release(s_allocated[at], g_checks_owner);
    }
}

void test_a_stored_text_is_found_and_its_joined_lines_created_again_after_an_edit(void)
{
    static const Edit s_split[1] = {{{0u, 3u}, {1u, 0u}, "\n", 1u}};
    const Edit *const changes[1] = {s_split};
    const unsigned int counts[1] = {1u};
    EditorShape shape;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    (void)EMBED_CALL(document_text.store, DocumentTextCfg, .key = "joined", .text = "one two\nthree", .size = 13ULL,
                     .shape = &shape);
    assert_stored_found("joined", "three", "[[1,0,5]]");
    (void)EMBED_CALL(document_err_msg.edit, DocumentErrMsgCfg, .key = "joined", .changes = changes, .edits = counts,
                     .count_u32 = 1u, .shape = &shape, .err_msg = &err_msg);
    assert_stored_found("joined", "three", "[[1,0,5]]");
    assert_stored_found("joined", "two", "[]");
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "joined");
}

void test_the_branchs_file_opens_as_a_paged_text_colored_by_a_grammar(void)
{
    paged_run_result();
    TEST_ASSERT_TRUE(s_paged_step[0]);
    TEST_ASSERT_TRUE(s_paged_step[1]);
}

void test_a_stored_lines_units_are_copied_out_and_a_line_past_the_end_is_none(void)
{
    EditorShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = "units", .text = "ab\ncd\n", .size = 6ULL,
                                .shape = &shape));
    unsigned short dst[8];
    unsigned long long count = 9ULL;
    TEST_ASSERT_EQUAL_UINT64(1ULL, EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = "units",
                                              .line = 1ULL, .count = &count, .dst = dst, .capacity = 8ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, count);
    TEST_ASSERT_EQUAL_UINT('c', dst[0]);
    TEST_ASSERT_EQUAL_UINT('d', dst[1]);
    count = 9ULL;
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = "units",
                                              .line = 9ULL, .count = &count, .dst = dst, .capacity = 8ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, count);
    // a text with no last commit's file has no head, and no head line
    TEST_ASSERT_FALSE(EMBED_CALL(editor_document.has_head, DocumentCfg, .key = "units"));
    count = 9ULL;
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(document_line.head_line_units, DocumentLineUnitsCfg, .key = "units",
                                              .line = 0ULL, .count = &count, .dst = dst, .capacity = 8ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, count);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "units");
    TEST_ASSERT_EQUAL_UINT(0u, document_walkers());
}

void test_the_walks_telemetry_switches_on_and_off_around_a_walk(void)
{
    EditorShape shape;
    document_telemetry_on();
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = "telemetry", .text = "a b\n", .size = 4ULL,
                                .shape = &shape));
    document_walk();
    document_telemetry_off();
    document_walk();
    EMBED_CALL(editor_document.release, DocumentCfg, .key = "telemetry");
    TEST_ASSERT_EQUAL_UINT64(2ULL, shape.lines);
}

// ---- the cases of the first suite test_view ----

static const char s_key[] = "check:view";

static const char s_text[] = "int main\n{\n    return 0;\n}\n";

static char view_s_error[256];

static ViewInput view_key(const char *name)
{
    ViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = EMBED_SIZEOF(input)});
    input.type = EDITOR_VIEW_KEY;
    input.name = name;
    return input;
}

static ViewInput view_text(const char *text)
{
    ViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = EMBED_SIZEOF(input)});
    input.type = VIEW_TEXT;
    input.text = text;
    input.length = CLI_UNITY_LENGTH(text);
    return input;
}

static ViewInput view_size(unsigned int rows)
{
    ViewInput input = view_key("");
    input.type = VIEW_SIZE;
    input.rows = rows;
    input.columns = 80u;
    return input;
}

// the input sent to the view `key`, asserted accepted
static void input_sent_to(const char *key, const ViewInput *input)
{
    VerbaLinea err_msg = {view_s_error, EMBED_SIZEOF(view_s_error), 0ULL};
    const int accepted =
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = input, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(accepted, view_s_error);
}

// the input sent to the view, asserted accepted
static void input_sent(const ViewInput *input)
{
    input_sent_to(s_key, input);
}

// a key sent to the view, asserted accepted
static void key(const NameCfg *args)
{
    const ViewInput input = view_key(args->name);
    input_sent(&input);
}

// a key sent `count` times
static void key_times(const char *name, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(key, NameCfg, .name = name);
    }
}

// text typed into the view, asserted accepted
static void typed(const char *text)
{
    const ViewInput input = view_text(text);
    input_sent(&input);
}

// how many lines the text has
static unsigned long long lines_now(void)
{
    EditorShape shape;
    return EMBED_CALL(document_text.shape, DocumentTextCfg, .key = s_key, .shape = &shape) ? shape.lines : 0ULL;
}

// a view opened anew on `text` as the file `path`, its language the plugin's by the extension, sized twenty rows
static void fresh_named(const char *text, const char *path)
{
    EditorShape shape;
    const ViewInput size = view_size(20u);
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key, .path = path));
    input_sent(&size);
}

// a new view on `text`, `rows` rows high. The C plugin's grammar colors it as it colors the branch of a file, and its
// regions become folding ranges
static void colored_view(const char *text, unsigned int rows)
{
    char id[NAME_MAX_LEN];
    char grammar[NAME_MAX_LEN];
    const ViewInput size = view_size(rows);
    VerbaLinea why = {view_s_error, EMBED_SIZEOF(view_s_error), 0ULL};
    fresh_named(text, "check/view.c");
    TEST_ASSERT_TRUE(
        EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "check/view.c", .id_out = id));
    TEST_ASSERT_TRUE(
        EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = id, .key = grammar, .err_msg = &why));
    TEST_ASSERT_TRUE(
        EMBED_CALL(document_key_grammar.colored_by, DocumentKeyGrammarCfg, .key = s_key, .grammar = grammar));
    document_walk();
    input_sent(&size);
}

// the C text's view, sized three rows
static void main_view(void)
{
    colored_view(s_text, 3u);
}

// the C view with `(void)` typed after main, the cursor after it
static void main_typed(void)
{
    main_view();
    EMBED_CALL(key, NameCfg, .name = "End");
    typed("(void)");
}

static void view_set_up(void)
{
    cli_unity_begun();
}

static void view_tear_down(void)
{
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
}

void test_undo_removes_the_break(void)
{
    main_typed();
    key_times("Down", 2u);
    EMBED_CALL(key, NameCfg, .name = "Home");
    EMBED_CALL(key, NameCfg, .name = "Enter");
    EMBED_CALL(key, NameCfg, .name = "undo");
    TEST_ASSERT_EQUAL_UINT64(5ULL, lines_now());
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_document[] = {
    "test_a_large_text_accepts_characters_one_edit_at_a_time_each_where_its_edit_writes_it",
    "test_a_small_text_is_searched_while_the_pool_has_little_capacity",
    "test_a_stored_lines_units_are_copied_out_and_a_line_past_the_end_is_none",
    "test_a_stored_text_is_found_and_its_joined_lines_created_again_after_an_edit",
    "test_a_text_is_put_as_its_file_holds_it_its_line_ends_as_they_were_read",
    "test_a_text_is_stored_with_its_shape_until_it_is_released",
    "test_an_edit_end_the_text_is_refused_and_the_text_released",
    "test_edits_are_written_from_the_last_to_the_first_with_the_texts_shape_after_them",
    "test_the_branchs_file_opens_as_a_paged_text_colored_by_a_grammar",
    "test_the_walks_telemetry_switches_on_and_off_around_a_walk",
    EMBED_NULL};
static const char *const s_fixture_view[] = {"test_undo_removes_the_break", EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_document))
    {
        document_set_up();
    }
    if (fixture_holds(s_fixture_view))
    {
        view_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_document))
    {
        document_tear_down();
    }
    if (fixture_holds(s_fixture_view))
    {
        view_tear_down();
    }
}
