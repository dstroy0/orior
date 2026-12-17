// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_settings_layers.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/settings_layers.c
//
// Each case writes the reader's settings and the tree's into a folder of its own, reads both chains, and then the
// layers over them. The pool's temporary cells refuse the one that a case names. The start of the layers' texts is a
// stand-in, which can refuse the cell or give one that cannot grow past a few bytes
#include "ui/cli/src/machine/settings.h"
#include "ui/cli/src/machine/settings_internal.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

// whether the start of the texts refuses its cell, and the bytes that its cell grows to, the usual where 0
static int s_text_refused;
static unsigned long long s_text_max;

static void text_begun_given(PlatformText *text, unsigned long long max, unsigned int place, int tier)
{
    if (s_text_refused)
    {
        memor.set(&(MemoriaCfg){.dst = text, .val = 0, .bytes = sizeof(*text)});
        return;
    }
    platform_text_begun(text, (s_text_max != 0ULL) ? s_text_max : max, place, tier);
}

#define g_platform_guard s_test_guard
#define platform_text_begun text_begun_given
#include "ui/cli/src/machine/settings_layers.c"
#undef g_platform_guard
#undef platform_text_begun

// ---- the layers ----

static char s_root[CLI_PATH_MAX_LEN];
static CliChain s_reader;
static CliChain s_tree;
static CliLayers s_layers;

static void chain_let_go(CliChain *chain)
{
    g_platform_guard->buf_release(chain->json.node, mmgr_owner_of_buf(platform_pool_series(), chain->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &chain->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    chain->files = 0u;
    chain->problems = 0u;
}

// `text` written as the file `name` of the case's folder
static void file(const char *name, const char *text)
{
    cli_unity_file(s_root, name, text);
}

// the reader's chain from reader/settings.json, the tree's from .orior/settings.json, and the layers over them for the
// tree at `root`
static void layers_read(const char *root)
{
    char reader[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "reader/settings.json",
               .joined = reader);
    EMBED_CALL(cli_settings_path_table.chain, CliSettingsPathCfg, .path = reader, .root = s_root, .chain = &s_reader);
    EMBED_CALL(cli_settings_path_table.tree, CliSettingsPathCfg, .root = s_root, .chain = &s_tree);
    EMBED_CALL(cli_settings_root.layers, CliSettingsRootCfg, .root = root, .reader = &s_reader, .tree = &s_tree,
               .layers = &s_layers);
}

static const char *over(const char *key)
{
    return EMBED_CALL(cli_settings_key.layer, CliSettingsKeyCfg, .key = key, .layers_read = &s_layers, .over = 1);
}

static const char *under(const char *key)
{
    return EMBED_CALL(cli_settings_key.layer, CliSettingsKeyCfg, .key = key, .layers_read = &s_layers, .over = 0);
}

static const char *text_at(unsigned int place)
{
    return s_layers.text + place;
}

// whether a problem of the layers contains `part`
static int problem_found(const char *part)
{
    for (unsigned int at = 0u; at < s_layers.problems; at += 1u)
    {
        if (cellul.find(&(CatenaFinitaCfg){.src = text_at(s_layers.problem[at]),
                                           .cap = CLI_POOL_BYTES,
                                           .other = part,
                                           .other_cap = CLI_POOL_BYTES}) != NULL)
        {
            return 1;
        }
    }
    return 0;
}

// `text` with the case's folder put where `{root}` is, and the system where `{system}` is
static const char *filled(const char *text)
{
    // the folder as a JSON string writes it, its backslashes escaped, without its quotes
    char quoted[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea json = {quoted, sizeof(quoted), 0ULL};
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &json, .text = s_root,
               .length = CLI_UNITY_LENGTH(s_root));
    TEST_ASSERT_TRUE(mmgr_line_finish(&json));
    quoted[json.at - 1u] = '\0';
    static char s_json_filled[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea json_line = {s_json_filled, sizeof(s_json_filled), 0ULL};
    EMBED_CALL(cli_text_out_name.append_fill, CliTextOutNameCfg, .out = &json_line, .text = text, .name = "{json_root}",
               .value = quoted + 1);
    (void)mmgr_line_finish(&json_line);
    static char s_filled[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea line = {s_filled, sizeof(s_filled), 0ULL};
    EMBED_CALL(cli_text_out_name.append_fill, CliTextOutNameCfg, .out = &line, .text = s_json_filled, .name = "{root}",
               .value = s_root);
    (void)mmgr_line_finish(&line);
    static char s_again[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea again = {s_again, sizeof(s_again), 0ULL};
    EMBED_CALL(cli_text_out_name.append_fill, CliTextOutNameCfg, .out = &again, .text = s_filled, .name = "{system}",
               .value = cli_settings_system());
    (void)mmgr_line_finish(&again);
    return s_again;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_text_refused = 0;
    s_text_max = 0ULL;
    cli_unity_folder("settings_layers", s_root);
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = ".orior", .joined = folder);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "reader", .joined = folder);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
}

void tearDown(void)
{
    chain_let_go(&s_reader);
    chain_let_go(&s_tree);
    if (s_layers.capacity != 0ULL)
    {
        platform_text_ended(&s_layers.grown);
    }
}

// ---- cli_settings_layers ----

void test_the_tree_goes_over_the_readers_own_file_and_the_files_it_takes_go_under(void)
{
    file("reader/base.json", "{\"c\": 2, \"a\": 0}");
    file("reader/settings.json", "{\"takes\": \"base.json\", \"a\": 1, \"n\": \"${system}\"}");
    file(".orior/settings.json", "{\"b\": \"x\"}");
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING("x", over("b"));
    TEST_ASSERT_EQUAL_STRING(cli_settings_system(), over("n"));
    TEST_ASSERT_NULL(over("a"));
    TEST_ASSERT_EQUAL_STRING("2", under("c"));
    TEST_ASSERT_NULL(under("a"));
    TEST_ASSERT_EQUAL_UINT(1u, s_layers.owner);
    TEST_ASSERT_EQUAL_STRING("n", text_at(s_layers.own[0]));
    TEST_ASSERT_EQUAL_UINT(5u, s_layers.froms);
    TEST_ASSERT_EQUAL_STRING("b", text_at(s_layers.from[0].key));
    CLI_TEST_ASSERT_CONTAINS("settings.json", text_at(s_layers.from[0].file));
    TEST_ASSERT_FALSE(s_layers.from[0].has_part);
    TEST_ASSERT_TRUE(s_layers.has_own_file);
    CLI_TEST_ASSERT_CONTAINS("settings.json", s_layers.own_file);
    TEST_ASSERT_EQUAL_UINT(3u, s_layers.files);
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.problems);
    TEST_ASSERT_EQUAL_STRING(cli_settings_system(), s_layers.system);
}

void test_a_value_the_tree_sets_is_over_the_readers_own(void)
{
    file("reader/settings.json", "{\"a\": 1}");
    file(".orior/settings.json", "{\"a\": \"t\"}");
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING("t", over("a"));
    TEST_ASSERT_EQUAL_UINT(2u, s_layers.froms);
    CLI_TEST_ASSERT_CONTAINS(".orior", text_at(s_layers.from[0].file));
}

void test_a_systems_part_and_the_machines_part_name_themselves(void)
{
    file("reader/settings.json", filled("{\"{system}\": {\"s\": 1}, \"machine\": {\"m\": \"${tree}\"}}"));
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING(s_root, over("m"));
    TEST_ASSERT_EQUAL_STRING("1", over("s"));
    unsigned int parts = 0u;
    for (unsigned int at = 0u; at < s_layers.froms; at += 1u)
    {
        parts += s_layers.from[at].has_part ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(2u, parts);
}

void test_each_name_in_a_value_reads_what_gives_it(void)
{
    file("reader/settings.json", "{\"t\": \"${tree}/x\", \"s\": \"${setting:t}\", \"e\": \"<${env:PATH}>\", "
                                 "\"h\": \"${home}\", \"y\": \"${system}\", \"ab\": \"a\", \"ac\": \"${setting:ab}\"}");
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING(filled("{root}/x"), over("t"));
    TEST_ASSERT_EQUAL_STRING(filled("{root}/x"), over("s"));
    TEST_ASSERT_TRUE(CLI_UNITY_LENGTH(over("e")) > 2u);
    TEST_ASSERT_EQUAL_STRING(cli_settings_system(), over("y"));
    TEST_ASSERT_EQUAL_STRING("a", over("ac"));
    TEST_ASSERT_NOT_NULL(over("h"));
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.problems);
}

void test_a_name_that_nothing_gives_stays_and_is_a_problem_once(void)
{
    file("reader/settings.json",
         "{\"u\": \"${nothing}${nothing}\", \"m\": \"${env:ORIOR_NO_SUCH_VARIABLE_7}\", \"g\": \"${setting:absent}\", "
         "\"f\": \"${abcd}${setting:}${env:}${abcdef}${abcdefghij}\", \"loop\": \"${setting:loop}\"}");
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING("${nothing}${nothing}", over("u"));
    TEST_ASSERT_EQUAL_STRING("${abcd}${setting:}${env:}${abcdef}${abcdefghij}", over("f"));
    TEST_ASSERT_TRUE(problem_found("u uses ${nothing}, which is not defined"));
    TEST_ASSERT_TRUE(problem_found("m uses ${env:ORIOR_NO_SUCH_VARIABLE_7}"));
    TEST_ASSERT_TRUE(problem_found("g uses ${setting:absent}"));
    TEST_ASSERT_TRUE(problem_found("f uses ${abcd}"));
    TEST_ASSERT_TRUE(problem_found("f uses ${setting:}"));
    TEST_ASSERT_TRUE(problem_found("f uses ${env:}"));
    TEST_ASSERT_TRUE(problem_found("f uses ${abcdef}"));
    TEST_ASSERT_TRUE(problem_found("f uses ${abcdefghij}"));
    TEST_ASSERT_TRUE(problem_found("loop uses ${setting:loop}"));
    TEST_ASSERT_EQUAL_UINT(9u, s_layers.problems);
}

// ---- the caps ----

// A file of `count` settings: each key `prefix` and its number, and each value `value`. `wrap` puts `[` and `]` around
// each key, and `"`, `{` and `}` mark the value's own JSON
static char s_big[1u << 20u];

static void keys_file(const char *name, const char *prefix, unsigned int count, const char *value, int wrap,
                      int numbered)
{
    VerbaLinea line = {s_big, sizeof(s_big), 0ULL};
    mmgr_line_ch(&line, '{');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? ", \"" : "\"");
        mmgr_line_put(&line, wrap ? "[" : "");
        mmgr_line_put(&line, prefix);
        if (numbered)
        {
            mmgr_line_decimal(&line, at, 4u);
        }
        mmgr_line_put(&line, wrap ? "]" : "");
        mmgr_line_put(&line, "\": ");
        mmgr_line_put(&line, value);
    }
    mmgr_line_ch(&line, '}');
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file(name, s_big);
}

void test_the_problems_stop_at_their_max(void)
{
    keys_file("reader/settings.json", "k", (CLI_SETTINGS_PROBLEMS * 2u) + 4u, "\"${nope}\"", 0, 1);
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(CLI_SETTINGS_PROBLEMS * 2u, s_layers.problems);
}

void test_the_missing_names_of_one_value_stop_at_their_max(void)
{
    keys_file("reader/settings.json", "${a}", 1u, "\"\"", 0, 0);
    VerbaLinea line = {s_big, sizeof(s_big), 0ULL};
    mmgr_line_put(&line, "{\"v\": \"");
    for (unsigned int at = 0u; at < CLI_SETTINGS_PROBLEMS + 2u; at += 1u)
    {
        mmgr_line_put(&line, "${a}");
    }
    mmgr_line_put(&line, "\"}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file("reader/settings.json", s_big);
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(1u, s_layers.problems);
    TEST_ASSERT_TRUE(problem_found("v uses ${a}"));
}

void test_a_value_too_long_to_read_stores_the_empty_text(void)
{
    VerbaLinea line = {s_big, sizeof(s_big), 0ULL};
    mmgr_line_put(&line, "{\"big\": \"");
    for (unsigned int at = 0u; at < (16u * 1024u); at += 1u)
    {
        mmgr_line_ch(&line, 'z');
    }
    mmgr_line_put(&line, "\", \"v\": \"${setting:big}${setting:big}${setting:big}${setting:big}${setting:big}\"}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file("reader/settings.json", s_big);
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING("", over("v"));
}

void test_the_keys_over_stop_at_their_max(void)
{
    keys_file(".orior/settings.json", "k", CLI_LAYERS_KEYS + 1u, "1", 0, 1);
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(CLI_LAYERS_KEYS, s_layers.overs);
    TEST_ASSERT_NULL(over("k4096"));
}

void test_the_readers_own_keys_stop_at_their_max(void)
{
    keys_file("reader/settings.json", "k", CLI_LAYERS_KEYS + 1u, "\"${system}\"", 0, 1);
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(CLI_LAYERS_KEYS, s_layers.owner);
}

void test_the_types_settings_stop_at_their_max(void)
{
    keys_file(".orior/settings.json", "t", CLI_LAYERS_KEYS + 1u, "{\"theme.dark\": \"x\"}", 1, 1);
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(CLI_LAYERS_KEYS, s_layers.types);
}

void test_past_the_sources_max_the_file_read_first_stays_in_force(void)
{
    // The tree's keys fill the sources. Then two files the reader's own takes set one key, which ranks under. The call
    // reads the one nearer the reader's own first, and it stays in force
    keys_file(".orior/settings.json", "k", CLI_LAYERS_SOURCES, "1", 0, 1);
    file("reader/settings.json", "{\"takes\": \"base.json\"}");
    file("reader/base.json", "{\"takes\": \"base2.json\", \"z\": \"first\"}");
    file("reader/base2.json", "{\"z\": \"second\"}");
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(CLI_LAYERS_SOURCES, s_layers.froms);
    TEST_ASSERT_EQUAL_STRING("first", under("z"));
}

void test_the_trees_name_reads_nothing_where_the_layers_have_no_tree(void)
{
    file("reader/settings.json", "{\"t\": \"${tree}\"}");
    layers_read("");
    TEST_ASSERT_EQUAL_STRING("${tree}", over("t"));
    TEST_ASSERT_TRUE(problem_found("t uses ${tree}"));
}

void test_a_list_or_an_object_reads_the_names_in_its_texts(void)
{
    file("reader/settings.json", "{\"list\": [\"${system}\", 1, {\"k\": \"${tree}\", \"e\": {}}, true, null, []], "
                                 "\"deep\": \"${setting:list}\"}");
    file(".orior/settings.json", "{\"num\": 5, \"arr\": [], \"obj\": {\"a\": \"b\"}}");
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING(filled("[\"{system}\",1,{\"k\":\"{json_root}\",\"e\":{}},true,null,[]]"), over("list"));
    TEST_ASSERT_EQUAL_STRING(filled("[\"{system}\",1,{\"k\":\"{json_root}\",\"e\":{}},true,null,[]]"), over("deep"));
    TEST_ASSERT_EQUAL_STRING("5", over("num"));
    TEST_ASSERT_EQUAL_STRING("[]", over("arr"));
    TEST_ASSERT_EQUAL_STRING("{\"a\":\"b\"}", over("obj"));
}

void test_a_text_in_a_list_too_long_to_read_reads_empty(void)
{
    static char s_text[(CLI_LAYER_VALUE / 2u) + 256u];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, "{\"big\": \"");
    for (unsigned int at = 0u; at < (CLI_LAYER_VALUE / 4u); at += 1u)
    {
        mmgr_line_ch(&line, 'z');
    }
    mmgr_line_put(&line, "\", \"list\": [\"${setting:big}${setting:big}${setting:big}${setting:big}\"]}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file("reader/settings.json", s_text);
    layers_read(s_root);
    TEST_ASSERT_EQUAL_STRING("[\"\"]", over("list"));
}

void test_a_types_themes_are_its_own_and_another_setting_of_it_is_a_problem(void)
{
    file("reader/settings.json",
         "{\"[markdown]\": {\"theme.dark\": \"d\", \"theme.light\": \"${system}\", \"fontSize\": 3}}");
    file(".orior/settings.json", "{\"[markdown]\": {\"theme.dark\": \"t\"}, \"[python]\": {\"theme.dark\": \"p\"}}");
    layers_read(s_root);
    // the types read from the last file's last, the tree's python first
    TEST_ASSERT_EQUAL_UINT(3u, s_layers.types);
    TEST_ASSERT_EQUAL_STRING("python", text_at(s_layers.type[0].type));
    TEST_ASSERT_EQUAL_STRING("p", text_at(s_layers.type[0].text));
    TEST_ASSERT_EQUAL_STRING("markdown", text_at(s_layers.type[1].type));
    TEST_ASSERT_EQUAL_STRING("theme.dark", text_at(s_layers.type[1].key));
    TEST_ASSERT_EQUAL_STRING("t", text_at(s_layers.type[1].text));
    TEST_ASSERT_EQUAL_STRING("theme.light", text_at(s_layers.type[2].key));
    TEST_ASSERT_EQUAL_STRING(cli_settings_system(), text_at(s_layers.type[2].text));
    TEST_ASSERT_TRUE(problem_found("[markdown] sets fontSize, but a file type sets only its own theme"));
    TEST_ASSERT_EQUAL_STRING("[python] theme.dark", text_at(s_layers.from[0].key));
    TEST_ASSERT_EQUAL_STRING("[markdown] theme.dark", text_at(s_layers.from[1].key));
}

void test_the_chains_problems_are_the_layers_once_each(void)
{
    file("reader/settings.json", "{\"takes\": \"gone.json\"}");
    file(".orior/settings.json", "{\"takes\": \"away.json\", \"[markdown]\": 1}");
    layers_read(s_root);
    TEST_ASSERT_TRUE(problem_found("gone.json: file not found"));
    TEST_ASSERT_TRUE(problem_found("away.json: file not found"));
    TEST_ASSERT_TRUE(problem_found("[markdown] is an object of settings"));
    TEST_ASSERT_EQUAL_UINT(3u, s_layers.problems);
}

void test_no_reader_file_gives_no_own_file(void)
{
    file(".orior/settings.json", "{\"a\": 1}");
    layers_read(s_root);
    TEST_ASSERT_FALSE(s_layers.has_own_file);
    TEST_ASSERT_EQUAL_STRING("1", over("a"));
}

void test_no_cell_for_the_read_leaves_the_layers_begun(void)
{
    file("reader/settings.json", "{\"a\": \"${system}\"}");
    s_refused = 1u;
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(0u, s_layers.froms);
    TEST_ASSERT_NULL(over("a"));
    TEST_ASSERT_TRUE(s_layers.has_own_file);
}

void test_texts_past_their_max_read_empty(void)
{
    // 48 values of 48 KiB each pass the 2 MiB of the layers' texts
    static char s_text[(16u * 1024u) + 4096u];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, "{\"big\": \"");
    for (unsigned int at = 0u; at < (16u * 1024u); at += 1u)
    {
        mmgr_line_ch(&line, 'z');
    }
    mmgr_line_ch(&line, '"');
    for (unsigned int at = 0u; at < 48u; at += 1u)
    {
        mmgr_line_put(&line, ", \"v");
        mmgr_line_decimal(&line, at, 2u);
        mmgr_line_put(&line, "\": \"${setting:big}${setting:big}${setting:big}\"");
    }
    mmgr_line_ch(&line, '}');
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file("reader/settings.json", s_text);
    layers_read(s_root);
    // the first values fill the texts. A short key still fits after them, and its long text reads empty
    TEST_ASSERT_EQUAL_UINT(3u * 16u * 1024u, CLI_UNITY_LENGTH(over("v00")));
    TEST_ASSERT_EQUAL_STRING("", over("v47"));
}

void test_a_text_cell_that_cannot_grow_stores_the_empty_text(void)
{
    file("reader/settings.json", "{\"a\": \"${system}\"}");
    s_text_max = 4ULL;
    layers_read(s_root);
    TEST_ASSERT_NULL(over("a"));
    TEST_ASSERT_EQUAL_UINT(1u, s_layers.overs);
    TEST_ASSERT_EQUAL_STRING("", text_at(s_layers.over[0].key));
    TEST_ASSERT_EQUAL_STRING("", text_at(s_layers.over[0].text));
}

void test_no_cell_for_the_texts_reads_each_as_empty(void)
{
    file("reader/settings.json", "{\"a\": \"${system}\", \"b\": \"${system}\"}");
    file(".orior/settings.json", "{\"takes\": \"gone.json\", \"c\": \"${nothing}\"}");
    s_text_refused = 1;
    layers_read(s_root);
    TEST_ASSERT_EQUAL_UINT(3u, s_layers.froms);
    TEST_ASSERT_EQUAL_UINT(3u, s_layers.overs);
    TEST_ASSERT_TRUE(s_layers.problems >= 1u);
    for (unsigned int at = 0u; at < s_layers.overs; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING("", text_at(s_layers.over[at].key));
        TEST_ASSERT_EQUAL_STRING("", text_at(s_layers.over[at].text));
    }
    TEST_ASSERT_EQUAL_STRING("", text_at(s_layers.problem[0]));
    TEST_ASSERT_NULL(over("a"));
}
