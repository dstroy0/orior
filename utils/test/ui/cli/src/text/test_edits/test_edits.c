// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_edits.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/text/edits.c
//
// Its cases come from the first suites test_servers, test_shape and test_view_edits.
//
// test_servers.c: the projects a server is sent are found to six folders down, in order; a check stopped releases its
// files waiting and reports it is done; clangd serves C and names CUDA files as CUDA; the box of rust's server reads
// cargo's folder, runs rustup's and names the setting of its builds' folder; rust-analyzer and pyright find a type
// error in their boxes, which needs the folders of their toolchains; a hover reads as Markdown in each
// shape; a workspace edit reads in either shape; edits are written by UTF-16 columns and preserve line ends; a
// signature names each parameter by its span; a server requesting settings is sent its defaults; a file the check
// releases stores its diagnostics and wakes its checker; a file names another in its includes and imports only; a
// report of an attribute names it and its class; a completion is named by what it inserts; and the check slices a file
// a view's height at a time
#include "embed_atomic.h"
#include "ui/cli/src/code/shape_internal.h"
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/view_edits.h"
#include "ui/cli/src/editor/view_tidy.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "ui/cli/src/text/edits.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 16u];

static char s_events[16][4096];

static unsigned int s_event_count;

static CliServersSink s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

// an event received recorded as `event json`
static void event_recorded(const CliEachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], sizeof(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const CliServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, sizeof(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// the progress of the tree's check, at its last move
static void check_counted(const CliServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

static void servers_set_up(void)
{
    cli_unity_begun();
    s_sink = (CliServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
}

static void servers_tear_down(void)
{
}

void test_edits_are_written_by_utf16_columns_the_line_ends_preserved(void)
{
    static const char s_text[] = "a\xF0\x9F\x98\x80"
                                 "b x\r\nsecond x\r\n";
    const CliTextEdit edits[3] = {
        {{0u, 3u}, {0u, 4u}, "B", 1ULL}, {{1u, 7u}, {1u, 8u}, "yy", 2ULL}, {{0u, 5u}, {0u, 9u}, "!", 1ULL}};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_edits_out.text_apply, CliEditsOutCfg, .text = s_text, .size = sizeof(s_text) - 1u,
                                .edits = edits, .count = 3u, .out = &out));
    CLI_TEST_ASSERT_TEXT("a\xF0\x9F\x98\x80"
                         "B !\r\nsecond yy\r\n",
                         s_out, out.at);
}

// ---- the cases of the first suite test_shape ----

static const char s_calls[] = "x = len( items ) + len(other(1, 2))\nprint(len(z))\n";

static const char s_names[] = "a = a + 1\nb = c + 1\nd.e = d.e + 1\n";

static const char s_script[] = "if (ready) {\n  start(); // go\n  log(\"started\");\n}\nif(done){finish();}\n";

static const char s_total[] = "total = a + b * c\nname = \"a + b\"\n";

static CliTextEdit s_edits[64];

static char s_with[1u << 14u];

static unsigned int s_count;

static unsigned int s_used;

static char s_after[1u << 14u];

// a match recorded with its span and its rewritten text
static void match_recorded(const CliShapeEachCfg *args)
{
    if ((s_count >= 64u) || (s_used + args->found->with_size > sizeof(s_with)))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_with + s_used,
                            .src = args->found->has_with ? args->found->with : "",
                            .bytes = args->found->has_with ? args->found->with_size : 0ULL});
    s_edits[s_count] = (CliTextEdit){args->found->from, args->found->to, s_with + s_used,
                                     args->found->has_with ? args->found->with_size : 0ULL};
    // the recorded texts stay below the buffer's size, which an unsigned int represents
    s_used += (unsigned int)s_edits[s_count].size;
    s_count += 1u;
}

// how many matches of `pattern` `src` has, each rewritten with `template_text` where that is not NULL
static unsigned int matches_of(const char *language, const char *src, const char *pattern, const char *template_text)
{
    s_count = 0u;
    s_used = 0u;
    EMBED_CALL(cli_shape_languages.search, CliShapeLanguagesCfg, .language = language, .src = src,
               .size = CLI_UNITY_LENGTH(src), .pattern = pattern, .template_text = template_text,
               .each = match_recorded, .context = NULL);
    return s_count;
}

// `src` with each match of `pattern` rewritten as `template_text` is `required`
static void assert_replaced(const char *required, const char *language, const char *src, const char *pattern,
                            const char *template_text)
{
    (void)matches_of(language, src, pattern, template_text);
    VerbaLinea after = {s_after, sizeof(s_after), 0ULL};
    (void)EMBED_CALL(cli_edits_out.text_apply, CliEditsOutCfg, .text = src, .size = CLI_UNITY_LENGTH(src),
                     .edits = s_edits, .count = s_count, .out = &after);
    CLI_TEST_ASSERT_TEXT(required, s_after, after.at);
}

static void shape_set_up(void)
{
    cli_unity_begun();
}

static void shape_tear_down(void)
{
}

void test_an_expression_placeholder_writes_its_text_back(void)
{
    assert_replaced("x = count(items) + count(other(1, 2))\nprint(count(z))\n", "python", s_calls, "len($a$)",
                    "count($a$)");
}

void test_a_name_placeholder_matches_one_name_and_the_same_both_times(void)
{
    assert_replaced("a += 1\nb = c + 1\nd.e = d.e + 1\n", "python", s_names, "$x:name$ = $x:name$ + 1", "$x$ += 1");
}

void test_an_expression_named_twice_matches_the_same_text_both_times(void)
{
    assert_replaced("a += 1\nb = c + 1\nd.e += 1\n", "python", s_names, "$x$ = $x$ + 1", "$x$ += 1");
}

void test_statements_are_written_back_unchanged(void)
{
    assert_replaced("when(ready, () => { start(); // go\n  log(\"started\"); })\nwhen(done, () => { finish(); })\n",
                    "javascript", s_script, "if ($c$) { $body:stmt$ }", "when($c$, () => { $body$ })");
}

void test_an_expression_last_in_a_pattern_allocs_the_remainder_of_its_statement(void)
{
    assert_replaced("total = (a + b * c)\nname = \"a + b\"\n", "python", s_total, "total = $v$", "total = ($v$)");
}

// ---- the cases of the first suite test_view_edits ----

static const char s_key[] = "view_edits_check";

static const char s_text[] = "alpha\nbeta\ngamma\n";

static void view_edits_set_up(void)
{
    cli_unity_begun();
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = s_text,
                                .size = sizeof(s_text) - 1u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = "check/edits.txt"));
}

static void view_edits_tear_down(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
}

void test_a_place_and_an_edit_are_written_as_json_and_a_column_finds_its_byte(void)
{
    char buffer[96];
    VerbaLinea out = mmgr_line_over(buffer, sizeof(buffer));
    EMBED_CALL(cli_edits_position.text_position_write, CliEditsPositionCfg, .place = (CliTextPosition){3u, 7u},
               .out = &out);
    CLI_TEST_ASSERT_TEXT("{\"line\":3,\"col\":7}", buffer, out.at);
    out = mmgr_line_over(buffer, sizeof(buffer));
    const CliTextEdit edit = {{1u, 2u}, {1u, 4u}, "a\"b", 3ULL};
    EMBED_CALL(cli_edits.text_edit_write, CliEditsCfg, .edit = &edit, .out = &out);
    CLI_TEST_ASSERT_TEXT("{\"from\":{\"line\":1,\"col\":2},\"to\":{\"line\":1,\"col\":4},\"text\":\"a\\\"b\"}", buffer,
                         out.at);
    // "a", a two byte character, a four byte character of two units, "b": column 2 is byte 3, column 4 is byte 7
    const char line[] = "a\xc3\xa9\xf0\x9f\x98\x80"
                        "b";
    TEST_ASSERT_EQUAL_UINT64(3ULL, EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = line,
                                              .size = sizeof(line) - 1u, .col = 2u));
    TEST_ASSERT_EQUAL_UINT64(7ULL, EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = line,
                                              .size = sizeof(line) - 1u, .col = 4u));
    TEST_ASSERT_EQUAL_UINT64(8ULL, EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = line,
                                              .size = sizeof(line) - 1u, .col = 40u));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_servers[] = {"test_edits_are_written_by_utf16_columns_the_line_ends_preserved",
                                                NULL};
static const char *const s_fixture_shape[] = {
    "test_an_expression_placeholder_writes_its_text_back",
    "test_a_name_placeholder_matches_one_name_and_the_same_both_times",
    "test_an_expression_named_twice_matches_the_same_text_both_times",
    "test_statements_are_written_back_unchanged",
    "test_an_expression_last_in_a_pattern_allocs_the_remainder_of_its_statement",
    NULL};
static const char *const s_fixture_view_edits[] = {
    "test_a_place_and_an_edit_are_written_as_json_and_a_column_finds_its_byte", NULL};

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
    if (fixture_holds(s_fixture_servers))
    {
        servers_set_up();
    }
    if (fixture_holds(s_fixture_shape))
    {
        shape_set_up();
    }
    if (fixture_holds(s_fixture_view_edits))
    {
        view_edits_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_servers))
    {
        servers_tear_down();
    }
    if (fixture_holds(s_fixture_shape))
    {
        shape_tear_down();
    }
    if (fixture_holds(s_fixture_view_edits))
    {
        view_edits_tear_down();
    }
}
