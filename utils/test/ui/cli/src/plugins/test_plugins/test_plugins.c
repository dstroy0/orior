// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins.c
//
// Its cases come from the first suites test_pool and test_plugins.
//
// test_pool.c: the memory pool: a pool emptied for a request is idle, a cell is counted to the owner named and
// listed in the audit, a take past the pool is refused, the owner table holds the owners declared, a file of whole
// pages in a cell is measured and searched past its end, and a movable cell moves at a quiet time with its bytes. The
// cases run in source order: the mover's is last, the pool not being made anew once the option is assigned
#include "base/callback_cfg/callback_cfg.h"
#include "base/pool/pool.h"
#include "embed_types.h"
#include "includes/develop/code/symbols.h"
#include "program/plugins/plugins.h"
#include "text/text.h"
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/plugins/plugin_catalog.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define PAGE 4096ULL

static unsigned long long s_pool;

static unsigned long long s_persistent;

static unsigned long long s_temporary;

static char s_bytes[2u * PAGE];

static char s_folder[PATH_MAX_LEN];

// a found path counted
static void path_counted(const EachPathLengthCfg *args)
{
    void *context = args->context;
    *(unsigned int *)context += 1u;
}

// the pool made anew at its full size, which resets the peaks
static void pool_created_anew(void)
{
    plugins_languages_end();
    TEST_ASSERT_TRUE(pool_made(POOL_BYTES));
}

// the tiers' peaks read into s_pool, s_persistent and s_temporary
static void peaks_read(void)
{
    pool_report(&s_pool, &s_persistent, &s_temporary);
}

static void pool_set_up(void)
{
    cli_unity_begun();
    cli_unity_folder("pool", s_folder);
    for (unsigned long long at = 0ULL; at < EMBED_SIZEOF(s_bytes); at += 1ULL)
    {
        // a character of the alphabet
        s_bytes[at] = (char)('a' + (at % 26ULL));
    }
}

static void pool_tear_down(void)
{
    cli_unity_parsed_released();
}

void test_a_new_pool_has_reached_nothing(void)
{
    pool_created_anew();
    peaks_read();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_persistent);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_temporary);
}

void test_a_walks_paths_stay_out_of_the_persistent_tier(void)
{
    unsigned int found = 0u;
    pool_created_anew();
    EMBED_CALL(cli_files_root_each_context.walk, FilesRootEachContextCfg, .root = ".", .each = path_counted,
               .context = &found);
    peaks_read();
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_persistent);
}

void test_a_walks_paths_are_in_the_temporary_tier(void)
{
    unsigned int found = 0u;
    pool_created_anew();
    EMBED_CALL(cli_files_root_each_context.walk, FilesRootEachContextCfg, .root = ".", .each = path_counted,
               .context = &found);
    peaks_read();
    TEST_ASSERT_NOT_EQUAL(0ULL, s_temporary);
}

void test_the_languages_are_read_in_the_temporary_tier_and_stored_in_one_cell_sized_to_them(void)
{
    pool_created_anew();
    char id[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "build.zig", .id_out = id));
    peaks_read();
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64((unsigned long long)LANGUAGE_PAIRS * 2ULL * NAME_MAX_LEN, s_temporary);
    TEST_ASSERT_LESS_THAN_UINT64((unsigned long long)LANGUAGE_PAIRS * 2ULL * NAME_MAX_LEN, s_persistent);
}

void test_a_grammar_a_call_reads_takes_no_persistent_cell(void)
{
    pool_created_anew();
    char id[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "build.zig", .id_out = id));
    peaks_read();
    const unsigned long long built = s_persistent;
    LanguageGrammar grammar = {0};
    const int read = EMBED_CALL(plugins_languages_path.grammar_of, PluginsGrammarOfCfg, .path = "build.zig",
                                .id = EMBED_NULL, .store = 0, .grammar_out = &grammar);
    peaks_read();
    plugins_languages_end();
    TEST_ASSERT_TRUE(read);
    // the languages' cell stays in the pool through the read: a persistent take of the read raises the peak past it
    TEST_ASSERT_EQUAL_UINT64(built, s_persistent);
}

// ---- the cases of the first suite test_plugins ----

static JsonTreeJsonNode s_node[1u << 16u];

static char s_text[1u << 20u];

static CfgJsonToken s_token[1u << 16u];

static Json s_json;

static char s_out[1u << 18u];

static char s_error[256];

static int s_folders_run_result;

static char s_folders_alpha[NAME_MAX_LEN];

static char s_folders_beta[NAME_MAX_LEN];

static char s_folders_gamma[NAME_MAX_LEN];

static char s_folders_delta[NAME_MAX_LEN];

static char s_folders_tree[PATH_MAX_LEN];

static char s_folders_klm[NAME_MAX_LEN];

// `size` bytes of JSON read into the tree, begun again: its root
static unsigned int tree_read(const char *text, unsigned long long size)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &s_json, .node_json_node_pointer = s_node,
               .nodes_max = EMBED_SIZEOF(s_node) / EMBED_SIZEOF(s_node[0]), .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    return EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = &s_json, .text = text,
                      .size = size, .tokens = s_token, .tokens_max = EMBED_SIZEOF(s_token) / EMBED_SIZEOF(s_token[0]),
                      .err_msg = &err_msg);
}

// the language `path` opens as, empty where none
static const char *language_of(const char *path)
{
    static char s_id[NAME_MAX_LEN];
    return EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = s_id) ? s_id
                                                                                                                  : "";
}

// the id a name becomes
static const char *id_of(const char *name)
{
    static char s_id[NAME_MAX_LEN];
    EMBED_CALL(plugins_id_name.slug, PluginsIdNameCfg, .name = name, .id_out = s_id);
    return s_id;
}

// the reader's plugin recorded where the plugins list it as the reader's
static void reader_plugin_found(const EachPluginCfg *args)
{
    int *const found = args->context;
    *found |= cellul.eq(&(CatenaFinitaCfg){.src = args->plugin->id, .other = "readers", .cap = POOL_BYTES}) &&
              cellul.eq(&(CatenaFinitaCfg){.src = args->plugin->source, .other = "user", .cap = POOL_BYTES});
}

// `text` written to the file `name` of the folder `folder`, the folders it is in made
static void file_written(const char *folder, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(folder) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

// a reader's plugin written in a fresh ORIOR_HOME
static void reader_plugin_written(void)
{
    static const char s_manifest[] = "{\"id\": \"readers\", \"name\": \"Readers\", \"version\": \"1.0.0\", \"type\": "
                                     "\"script\", \"api\": 1}";
    char home[PATH_MAX_LEN];
    cli_unity_folder("plugins_reader_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    file_written(home, "plugins/readers/plugin.json", s_manifest);
    // the test tells the plugins module of the change, as the folder watch tells it in the window
    plugins_languages_changed();
}

// a script plugin whose `main` names `main_list`, with its code, written in a fresh ORIOR_HOME
static void parts_plugin_written(const char *main_list)
{
    char home[PATH_MAX_LEN];
    char manifest[512];
    VerbaLinea line = {manifest, EMBED_SIZEOF(manifest), 0ULL};
    cli_unity_folder("plugins_code_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    mmgr_line_put(&line,
                  "{\"id\": \"parts\", \"name\": \"Parts\", \"version\": \"1.0.0\", \"type\": \"script\", \"main\": ");
    mmgr_line_put(&line, main_list);
    mmgr_line_ch(&line, '}');
    (void)mmgr_line_finish(&line);
    file_written(home, "plugins/parts/plugin.json", manifest);
    file_written(home, "plugins/parts/one.js", "const one = 1;");
    file_written(home, "plugins/parts/lib/two.js", "const two = one + 1;");
    // the test tells the plugins module of the change, as the folder watch tells it in the window
    plugins_languages_changed();
}

// a plugin that serves the folders of a tree, and what it says of each, read once for the process
static void folders_read(void)
{
    char home[PATH_MAX_LEN];
    char tree[PATH_MAX_LEN];
    char empty[PATH_MAX_LEN];
    if (s_folders_run_result)
    {
        return;
    }
    s_folders_run_result = 1;
    cli_unity_folder("plugins_folders_home", home);
    cli_unity_folder("plugins_folders_tree", tree);
    VerbaLinea tree_copy = {s_folders_tree, EMBED_SIZEOF(s_folders_tree), 0ULL};
    mmgr_line_put(&tree_copy, tree);
    (void)mmgr_line_finish(&tree_copy);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    file_written(home, "plugins/folders/plugin.json",
                 "{\"id\": \"folders\", \"name\": \"Folders\", \"version\": \"1.0.0\", \"type\": \"language\", "
                 "\"each\": {\"folder\": \"defs\", \"table\": \"{name}/{name}.table.tsv\", \"unless\": {\"column\": "
                 "\"where\", \"match\": \"^head \\\\d\"}, \"except\": [\"gamma\"]}, \"grammar\": {\"keywords\": "
                 "{\"table\": \"defs/{name}/{name}.table.tsv\", \"columns\": [\"form\"], \"match\": \"^([a-z]+)\"}, "
                 "\"tokenizer\": {\"root\": [[\"[a-z]+\", {\"cases\": {\"@keywords\": \"keyword\", \"@default\": "
                 "\"identifier\"}}], [\"\\\\s+\", \"\"]]}}}");
    file_written(tree, "defs/alpha/alpha.table.tsv", "where\tform\nline 1\tgo <x>\n");
    file_written(tree, "defs/beta/beta.table.tsv", "where\tform\nhead 0\tmagic\n");
    file_written(tree, "defs/gamma/gamma.table.tsv", "where\tform\nline 1\tgo <x>\n");
    // the k-file plugin that comes with orior serves the folders of includes/file_defs, as in orior's own tree
    file_written(tree, "deps/base/includes/file_defs/klm/klm.oracle.tsv",
                 "where\twho\ttype\tform\tgloss\nline 1\torior_klq_write\tklm\tklm <language>\tthe language\nbody\t"
                 "orior_klq_write\tkey\tkey <name> <form>\ta name the language gives\n");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = tree, .relative = "defs/delta", .joined = empty);
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = empty);
    EMBED_CALL(plugins_root.set_tree, PluginsRootCfg, .root = tree);
    (void)EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "x/one.alpha",
                     .id_out = s_folders_alpha);
    (void)EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "x/one.beta",
                     .id_out = s_folders_beta);
    (void)EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "x/one.gamma",
                     .id_out = s_folders_gamma);
    (void)EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "x/one.delta",
                     .id_out = s_folders_delta);
    (void)EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = "x/cu.klm",
                     .id_out = s_folders_klm);
}

static void plugins_set_up(void)
{
    cli_unity_begun();
}

static void plugins_tear_down(void)
{
}

void test_every_bundled_plugin_reads_and_names_itself_and_a_script_transfers_its_code(void)
{
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(16u, bundled_plugins_count());
    for (unsigned int at = 0u; at < bundled_plugins_count(); at += 1u)
    {
        const unsigned int root = tree_read((const char *)bundled_plugins()[at].text, bundled_plugins()[at].size);
        const char *const id =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                          .object = root, .name = "id"),
                       .length_pointer = EMBED_NULL);
        const char *const type =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                          .object = root, .name = "type"),
                       .length_pointer = EMBED_NULL);
        TEST_ASSERT_NOT_NULL_MESSAGE(id, bundled_plugins()[at].id);
        TEST_ASSERT_EQUAL_STRING(bundled_plugins()[at].id, id);
        TEST_ASSERT_NOT_NULL_MESSAGE(type, bundled_plugins()[at].id);
        if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "language", .cap = POOL_BYTES}))
        {
            static const char *const s_keys[3] = {"extensions", "names", "paths"};
            // a language opens files by their extensions, names or paths, or serves the folders of its `each`
            int any = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &s_json,
                                 .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                    .json_read = &s_json, .object = root, .name = "each"),
                                 .type = CFG_JSON_OBJECT);
            for (unsigned int key = 0u; key < 3u; key += 1u)
            {
                const unsigned int list = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                     .json_read = &s_json, .object = root, .name = s_keys[key]);
                any |= EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &s_json, .node = list,
                                  .type = CFG_JSON_ARRAY) &&
                       (s_json.node[list].count > 0u);
            }
            TEST_ASSERT_TRUE_MESSAGE(any, id);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "tool", .cap = POOL_BYTES}))
        {
            const unsigned int list = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                                 .object = root, .name = "languages");
            TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &s_json,
                                                .node = list, .type = CFG_JSON_ARRAY) &&
                                         (s_json.node[list].count > 0u),
                                     id);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "font", .cap = POOL_BYTES}))
        {
            // a font plugin that comes with orior has its program in the font format built into the program
            TEST_ASSERT_NOT_NULL_MESSAGE(bundled_plugins()[at].code, id);
            TEST_ASSERT_GREATER_THAN_UINT64(0ULL, bundled_plugins()[at].code_size);
        }
        else
        {
            TEST_ASSERT_EQUAL_STRING_MESSAGE("script", type, id);
            // a script plugin that comes with orior runs the code built into the program beside its plugin.json
            TEST_ASSERT_NOT_NULL_MESSAGE(bundled_plugins()[at].code, id);
            TEST_ASSERT_GREATER_THAN_UINT64(0ULL, bundled_plugins()[at].code_size);
        }
    }
}

void test_a_plugin_written_in_oriors_folder_is_listing_as_the_readers(void)
{
    int found = 0;
    reader_plugin_written();
    EMBED_CALL(plugins_each_table.each, PluginsEachCfg, .each = reader_plugin_found, .context = &found);
    TEST_ASSERT_TRUE(found);
}

void test_a_plugins_code_is_each_file_its_main_names_in_order(void)
{
    char code[256];
    char why[PATH_MAX_LEN * 2u];
    VerbaLinea out = {code, EMBED_SIZEOF(code), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    parts_plugin_written("[\"one.js\", \"lib/two.js\"]");
    TEST_ASSERT_TRUE(EMBED_CALL(plugins_id.code_get, PluginsIdCfg, .id = "parts", .out = &out, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING("const one = 1;\nconst two = one + 1;", code);
}

void test_a_file_main_names_outside_its_folder_is_refused(void)
{
    char code[256];
    char why[PATH_MAX_LEN * 2u];
    VerbaLinea out = {code, EMBED_SIZEOF(code), 0ULL};
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    parts_plugin_written("[\"one.js\", \"../two.js\"]");
    TEST_ASSERT_FALSE(EMBED_CALL(plugins_id.code_get, PluginsIdCfg, .id = "parts", .out = &out, .err_msg = &err_msg));
}

void test_a_file_opens_by_its_complete_name(void)
{
    TEST_ASSERT_EQUAL_STRING("python", language_of("src/SConscript"));
    TEST_ASSERT_EQUAL_STRING("jenkins", language_of("ci/Jenkinsfile"));
}

void test_a_file_opens_by_its_path(void)
{
    TEST_ASSERT_EQUAL_STRING("ansible", language_of("deploy/roles/web/tasks/main.yml"));
}

void test_a_path_opens_whichever_way_its_slashes_lean(void)
{
    TEST_ASSERT_EQUAL_STRING("ansible", language_of("deploy\\playbooks\\site.yaml"));
}

void test_a_file_opens_by_its_extension(void)
{
    TEST_ASSERT_EQUAL_STRING("yaml", language_of("config/app.yml"));
    TEST_ASSERT_EQUAL_STRING("zig", language_of("build.zig"));
    // a file of text with SGR sequences in it opens with the grammar the terminal colors its text by
    TEST_ASSERT_EQUAL_STRING("xterm", language_of("logs/build.ansi"));
    TEST_ASSERT_EQUAL_STRING("xterm", language_of("art/title.ans"));
}

void test_the_languages_are_one_cell_sized_to_their_keys(void)
{
    TEST_ASSERT_EQUAL_STRING("zig", language_of("build.zig"));
    const unsigned long long held = mmgr_owner_in_use(g_plugins_owner);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, held);
    TEST_ASSERT_LESS_THAN_UINT64((unsigned long long)LANGUAGE_PAIRS * 2ULL * NAME_MAX_LEN, held);
}

void test_each_call_reads_the_one_cell_and_takes_none(void)
{
    TEST_ASSERT_EQUAL_STRING("zig", language_of("build.zig"));
    const unsigned long long held = mmgr_owner_in_use(g_plugins_owner);
    TEST_ASSERT_EQUAL_STRING("yaml", language_of("config/app.yml"));
    TEST_ASSERT_EQUAL_UINT64(held, mmgr_owner_in_use(g_plugins_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_plugins_owner));
}

void test_a_name_becomes_an_id(void)
{
    TEST_ASSERT_EQUAL_STRING("toy-lang", id_of("Toy Lang"));
}

void test_each_run_of_other_characters_is_one_dash(void)
{
    TEST_ASSERT_EQUAL_STRING("c-more", id_of("  C++ & More!! "));
}

void test_a_name_of_no_characters_has_no_id(void)
{
    TEST_ASSERT_EQUAL_STRING("", id_of("!!!"));
}

void test_a_plugin_serves_a_folder_containing_its_table_named_by_the_folder(void)
{
    folders_read();
    TEST_ASSERT_EQUAL_STRING("folders:alpha", s_folders_alpha);
}

void test_a_plugin_serves_no_folder_unless_matches_except_names_or_with_no_table(void)
{
    folders_read();
    TEST_ASSERT_EQUAL_STRING("", s_folders_beta);
    TEST_ASSERT_EQUAL_STRING("", s_folders_gamma);
    TEST_ASSERT_EQUAL_STRING("", s_folders_delta);
}

void test_a_folders_grammar_is_stored_under_the_plugin_and_folder(void)
{
    char key[NAME_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    folders_read();
    TEST_ASSERT_TRUE(EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = "folders:alpha", .key = key,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("plugin:folders:alpha", key);
}

void test_a_word_of_the_folders_table_is_colored_as_a_keyword(void)
{
    char key[NAME_MAX_LEN];
    const char *const lines[1] = {"go x"};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    folders_read();
    TEST_ASSERT_TRUE(EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = "folders:alpha", .key = key,
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key_err_msg.color, CliHighlightKeyErrMsgCfg, .key = key, .state = "root",
                                .lines = lines, .count = 1u, .out = &out, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("\"keyword\"", s_out);
}

void test_a_k_file_opens_as_the_k_file_language_of_its_folder(void)
{
    folders_read();
    TEST_ASSERT_EQUAL_STRING("kfile:klm", s_folders_klm);
}

void test_a_word_of_a_table_in_the_second_folder_of_a_list_is_colored_as_a_keyword(void)
{
    char key[NAME_MAX_LEN];
    const char *const lines[1] = {"key x"};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    folders_read();
    TEST_ASSERT_TRUE(
        EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = "kfile:klm", .key = key, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key_err_msg.color, CliHighlightKeyErrMsgCfg, .key = key, .state = "root",
                                .lines = lines, .count = 1u, .out = &out, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("\"keyword\"", s_out);
}

void test_a_word_of_a_k_files_table_is_colored_as_a_keyword(void)
{
    char key[NAME_MAX_LEN];
    const char *const lines[1] = {"key word_copy word_copy"};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    folders_read();
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = "kfile:klm", .key = key, .err_msg = &err_msg),
        s_error);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_highlight_key_err_msg.color, CliHighlightKeyErrMsgCfg, .key = key,
                                        .state = "root", .lines = lines, .count = 1u, .out = &out, .err_msg = &err_msg),
                             s_error);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("\"keyword\"", s_out);
}

// a color of a palette counted where the palette names the keyword's color
static void keyword_color_counted(const PluginColorCfg *args)
{
    unsigned int *const counted = (unsigned int *)args->context;
    *counted += cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "keyword", .cap = POOL_BYTES}) ? 1u : 0u;
}

void test_a_k_files_palette_is_the_palette_of_its_plugin(void)
{
    unsigned int counted = 0u;
    folders_read();
    TEST_ASSERT_TRUE(EMBED_CALL(plugins_id_each.palette_each, PluginsIdEachCfg, .id = "kfile:klm",
                                .each = keyword_color_counted, .context = &counted));
    TEST_ASSERT_EQUAL_UINT(1u, counted);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_pool[] = {
    "test_a_grammar_a_call_reads_takes_no_persistent_cell",
    "test_a_new_pool_has_reached_nothing",
    "test_a_walks_paths_are_in_the_temporary_tier",
    "test_a_walks_paths_stay_out_of_the_persistent_tier",
    "test_the_languages_are_read_in_the_temporary_tier_and_stored_in_one_cell_sized_to_them",
    EMBED_NULL};
static const char *const s_fixture_plugins[] = {
    "test_every_bundled_plugin_reads_and_names_itself_and_a_script_transfers_its_code",
    "test_a_plugin_written_in_oriors_folder_is_listing_as_the_readers",
    "test_a_plugins_code_is_each_file_its_main_names_in_order",
    "test_a_file_main_names_outside_its_folder_is_refused",
    "test_a_file_opens_by_its_complete_name",
    "test_a_file_opens_by_its_path",
    "test_a_path_opens_whichever_way_its_slashes_lean",
    "test_a_file_opens_by_its_extension",
    "test_the_languages_are_one_cell_sized_to_their_keys",
    "test_each_call_reads_the_one_cell_and_takes_none",
    "test_a_name_becomes_an_id",
    "test_each_run_of_other_characters_is_one_dash",
    "test_a_name_of_no_characters_has_no_id",
    "test_a_plugin_serves_a_folder_containing_its_table_named_by_the_folder",
    "test_a_plugin_serves_no_folder_unless_matches_except_names_or_with_no_table",
    "test_a_folders_grammar_is_stored_under_the_plugin_and_folder",
    "test_a_word_of_the_folders_table_is_colored_as_a_keyword",
    "test_a_k_file_opens_as_the_k_file_language_of_its_folder",
    "test_a_word_of_a_k_files_table_is_colored_as_a_keyword",
    "test_a_k_files_palette_is_the_palette_of_its_plugin",
    EMBED_NULL};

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
    if (fixture_holds(s_fixture_pool))
    {
        pool_set_up();
    }
    if (fixture_holds(s_fixture_plugins))
    {
        plugins_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_pool))
    {
        pool_tear_down();
    }
    if (fixture_holds(s_fixture_plugins))
    {
        plugins_tear_down();
    }
}
