// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_tools.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_tools.c
#include "includes/develop/toolchains/toolchains.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// what the command printed on its output and on its errors, each line ended by a newline
static char s_out_text[1u << 18u];
static VerbaLinea s_out = {s_out_text, EMBED_SIZEOF(s_out_text), 0ULL};
static char s_err_text[1u << 16u];
static VerbaLinea s_err = {s_err_text, EMBED_SIZEOF(s_err_text), 0ULL};

// One plugin that the test's walk gives: its id, where it comes from, and its plugin.json, EMBED_NULL for none that
// reads
typedef struct
{
    const char *id;
    const char *source;
    const char *text;
} TestPlugin;

// the plugins that the test's walk gives, their count, and the copies of one plugin past them
static const TestPlugin *s_plugins;
static unsigned int s_plugin_count;
static unsigned int s_copies;
// whether the test finds the reader's plugins folder, makes a plugin and adds a toolchain
static int s_home_found;
static int s_created;
static int s_added;
// whether the next begin of a tree fills the pool, so that the pool refuses the tree's cells
static int s_fill_at_begin;
// whether the test's writer fills each line of 64 KiB as it writes, and whether its reader of JSON says more than
// 512 bytes of why
static int s_lines_fill;
static int s_why_long;
// the plugin and the toolchain that the command made, written as JSON
static char s_made[1u << 14u];

static void line_kept(VerbaLinea *into, const char *text, unsigned long long size)
{
    mmgr_line_put_n(into, text, size);
    mmgr_line_ch(into, '\n');
    (void)mmgr_line_finish(into);
}

static void out_given(const CommandLineCommandLineCtx *args)
{
    line_kept(&s_out, args->text, CLI_UNITY_LENGTH(args->text));
}

static void err_given(const CommandLineCommandLineCtx *args)
{
    line_kept(&s_err, args->text, CLI_UNITY_LENGTH(args->text));
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    line_kept(&s_out, args->text, args->size);
}

static void err_line_given(const CommandLineTextSizeCtx *args)
{
    line_kept(&s_err, args->text, args->size);
}

// one plugin of the walk passed to `each`, its plugin.json read into a tree where it reads
static void plugin_given(const PluginsEachCfg *args, const TestPlugin *plugin)
{
    Json json;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = plugin->text, .size = CLI_UNITY_LENGTH(plugin->text), .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &err_msg, .owner = g_command_line_owner);
    const Plugin made = {.id = plugin->id,
                         .source = plugin->source,
                         .folder = "/p",
                         .text = plugin->text,
                         .size = CLI_UNITY_LENGTH(plugin->text),
                         .json = (root != JSON_NONE) ? &json : EMBED_NULL,
                         .root = root};
    args->each(&(EachPluginCfg){.context = args->context, .plugin = &made});
    g_platform_guard->buf_release(json.node, g_command_line_owner);
}

static void each_given(const PluginsEachCfg *args)
{
    for (unsigned int at = 0u; at < s_plugin_count; at += 1u)
    {
        plugin_given(args, &s_plugins[at]);
    }
    for (unsigned int copy = 0u; copy < s_copies; copy += 1u)
    {
        plugin_given(args, &(TestPlugin){"copy", "user", "{}"});
    }
}

static int home_plugins_given(const FolderCtx *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->folder_out, .src = "/home/u/.orior/plugins", .bytes = 23u});
    return s_home_found;
}

// the tree at `node` written as JSON into s_made
static void made_written(const Json *json, unsigned int node)
{
    VerbaLinea made = {s_made, EMBED_SIZEOF(s_made), 0ULL};
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = node, .out = &made,
               .indent = 0u, .sorted = 1);
    (void)mmgr_line_finish(&made);
}

static int create_given(const PluginsErrMsgCfg *args)
{
    made_written(args->json, args->spec);
    if (!s_created)
    {
        mmgr_line_put(args->err_msg, "the plugin exists");
        for (unsigned int at = 0u; s_why_long && (at < 5000u); at += 1u)
        {
            mmgr_line_ch(args->err_msg, 'w');
        }
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->folder, .src = "/home/u/.orior/plugins/mine", .bytes = 28u});
    return args->replace + 1;
}

static int add_given(const ToolchainsErrMsgCfg *args)
{
    made_written(args->supplied, args->tool);
    if (!s_added)
    {
        mmgr_line_put(args->err_msg, "the toolchain exists");
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->id_out, .src = "my-tool", .bytes = 8u});
    return 1;
}

// a tree begun as the tree begins it, with the pool filled after where the case asks
static void begin_given(const JsonTreeNodeNodeCfg *args)
{
    json_tree_json_begin(args);
    if (s_fill_at_begin)
    {
        s_fill_at_begin = 0;
        cli_unity_pool_filled(g_command_line_owner);
    }
}

// `text` put after `line` as the tree puts it, with a line of 64 KiB filled where the case asks
static embed_word line_put_given(VerbaLinea *line, const char *text)
{
    const embed_word put = mmgr_line_put(line, text);
    if (s_lines_fill && (line->capacity == (1u << 16u)))
    {
        line->at = line->capacity;
    }
    return put;
}

// a message put after its line as the tree puts it, with a line of 64 KiB filled where the case asks
static void message_put_given(const MessageCfg *args)
{
    command_line_message_put(args);
    if (s_lines_fill && (args->out->capacity == (1u << 16u)))
    {
        args->out->at = args->out->capacity;
    }
}

// a text read as JSON as the tree reads it, with 600 bytes more of why where the case asks
static unsigned int json_alloc_given(const JsonTreeTextSizeErrMsgCfg *args)
{
    const unsigned int root = json_tree_json_alloc(args);
    for (unsigned int at = 0u; s_why_long && (at < 600u); at += 1u)
    {
        mmgr_line_ch(args->err_msg, 'w');
    }
    return root;
}

static const JsonTreeTextSizeErrMsgNs s_test_json_alloc = {.json_alloc = json_alloc_given};
static const CommandLineNsTable s_test_command_line = {
    .out = out_given, .err = err_given, .contains_word = command_line_contains_word};
static const CommandLineTextSizeNs s_test_text_size = {
    .out_line = out_line_given, .err_line = err_line_given, .cut = command_line_cut};
static const PluginsEachNs s_test_each = {.each = each_given};
static const FolderNs s_test_folder = {.temp_folder = platform_temp_folder,
                                       .home_folder = machine_home_folder,
                                       .home_plugins = home_plugins_given,
                                       .home_languages = machine_home_languages};
static const PluginsErrMsgNs s_test_create = {.create_in = plugins_create_in, .create = create_given};
static const ToolchainsErrMsgNs s_test_add = {.add = add_given};
static const JsonTreeNodeNodeNs s_test_begin = {.json_begin = begin_given};

// the source compiled here, with the test's output, plugins, folder, plugin creation, toolchain addition and trees
#define command_line_internal s_test_command_line
#define command_line_text_size_internal s_test_text_size
#define plugins_each_table s_test_each
#define folder_internal s_test_folder
#define plugins_err_msg s_test_create
#define toolchains_err_msg s_test_add
#define json_tree_node_node s_test_begin
#define json_tree_text_size_err_msg s_test_json_alloc
#define mmgr_line_put line_put_given
#define command_line_message_put message_put_given
#include "ui/cli/src/command_line/command_line_tools.c"
#undef json_tree_text_size_err_msg
#undef mmgr_line_put
#undef command_line_message_put
#undef command_line_internal
#undef command_line_text_size_internal
#undef plugins_each_table
#undef folder_internal
#undef plugins_err_msg
#undef toolchains_err_msg
#undef json_tree_node_node

// the toolchain that `words` describe added: whether it is, with what the call printed and why it failed
static int toolchain_added(const char *const *words, unsigned int count, char *out_text, char *why)
{
    VerbaLinea out = {out_text, 1024u, 0ULL};
    VerbaLinea err_msg = {why, 1024u, 0ULL};
    const int added = command_line_toolchain_add(
        &(CommandLineOutErrMsgCtx){.out = &out, .err_msg = &err_msg, .words = words, .count = count});
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&err_msg);
    return added;
}

void setUp(void)
{
    cli_unity_begun();
    s_out.at = 0ULL;
    s_out_text[0] = '\0';
    s_err.at = 0ULL;
    s_err_text[0] = '\0';
    s_plugins = EMBED_NULL;
    s_plugin_count = 0u;
    s_copies = 0u;
    s_home_found = 1;
    s_created = 1;
    s_added = 1;
    s_fill_at_begin = 0;
    s_made[0] = '\0';
    s_lines_fill = 0;
    s_why_long = 0;
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_the_plugins_list_each_with_its_columns_padded_and_the_readers_folder(void)
{
    static const TestPlugin s_list[4] = {
        {"python", "bundled", "{\"name\": \"Python\", \"extensions\": [\"py\", 3, \"pyi\"]}"},
        {"python", "user", "{\"name\": \"My Python\", \"extensions\": \"py\"}"},
        {"go", "bundled", "{\"extensions\": []}"},
        {"broken", "user", "{\"name\": "}};
    s_plugins = s_list;
    s_plugin_count = 4u;
    TEST_ASSERT_EQUAL_INT(0, plugins_list());
    CLI_TEST_ASSERT_CONTAINS("python  bundled, replaced  Python ", s_out_text);
    CLI_TEST_ASSERT_CONTAINS(" .py .pyi\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("python  user     My Python ", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("go      bundled  go ", s_out_text);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-tools.does-not-read"), s_out_text);
    CLI_TEST_ASSERT_CONTAINS("/home/u/.orior/plugins", s_out_text);
}

void test_the_plugins_list_without_a_readers_folder_names_none(void)
{
    s_home_found = 0;
    TEST_ASSERT_EQUAL_INT(0, plugins_list());
    TEST_ASSERT_EQUAL_STRING("", s_out_text);
}

void test_the_plugins_list_holds_its_max_and_cuts_a_long_list_of_extensions(void)
{
    static char s_long[8192];
    VerbaLinea text = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&text, "{\"name\": \"many\", \"extensions\": [");
    for (unsigned int at = 0u; at < 400u; at += 1u)
    {
        mmgr_line_put(&text, (at > 0u) ? ", \"ext\"" : "\"ext\"");
    }
    mmgr_line_put(&text, "]}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&text) != 0ULL);
    const TestPlugin s_list[1] = {{"many", "bundled", s_long}};
    s_plugins = s_list;
    s_plugin_count = 1u;
    s_copies = CLI_PLUGINS_LISTING;
    TEST_ASSERT_EQUAL_INT(0, plugins_list());
    CLI_TEST_ASSERT_CONTAINS("many  bundled  many  \n", s_out_text);
}

void test_a_plugin_whose_id_runs_past_its_row_or_whose_lines_fill_is_cut(void)
{
    static char s_id[NAME_MAX_LEN + 32u];
    memor.set(&(MemoriaCfg){.dst = s_id, .val = 'i', .bytes = EMBED_SIZEOF(s_id) - 1u});
    s_id[EMBED_SIZEOF(s_id) - 1u] = '\0';
    const TestPlugin s_list[2] = {{s_id, "user", "{\"name\": \"long\"}"}, {"bad", "user", "{"}};
    s_plugins = s_list;
    s_plugin_count = 2u;
    s_why_long = 1;
    TEST_ASSERT_EQUAL_INT(0, plugins_list());
    CLI_TEST_ASSERT_CONTAINS("long", s_out_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("wwww", s_out_text);
    s_out.at = 0ULL;
    s_lines_fill = 1;
    TEST_ASSERT_EQUAL_INT(0, plugins_list());
    TEST_ASSERT_EQUAL_STRING("\n\n\n", s_out_text);
}

void test_the_plugins_list_whose_cell_the_pool_refuses_says_so(void)
{
    cli_unity_pool_filled(g_command_line_owner);
    TEST_ASSERT_EQUAL_INT(NO_CODE, plugins_list());
    cli_unity_pool_emptied();
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-tools.not-enough-memory-list"), s_err_text);
}

void test_a_new_plugin_takes_its_name_and_each_flag(void)
{
    const char *const words[24] = {"My",
                                   "Lang",
                                   "--ext",
                                   " a, b, ,c ",
                                   "--keywords",
                                   "if,else",
                                   "--types",
                                   "int",
                                   "--constants",
                                   "true",
                                   "--quotes",
                                   "\",'",
                                   "--id",
                                   "mylang",
                                   "--from",
                                   "bundled",
                                   "--line-comment",
                                   "//",
                                   "--block-comment",
                                   "/*",
                                   "*/",
                                   "--replace",
                                   "x",
                                   "y"};
    TEST_ASSERT_EQUAL_INT(0, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = words, .count = 24u}));
    TEST_ASSERT_EQUAL_STRING("/home/u/.orior/plugins/mine\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("\"blockComment\":[\"/*\",\"*/\"]", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"extensions\":[\"a\",\"b\",\"c\"]", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"from\":\"bundled\"", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"mylang\"", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"lineComment\":\"//\"", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"name\":\"My Lang x y\"", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"quotes\":[\"\\\"\",\"'\"]", s_made);
}

void test_a_new_plugin_whose_block_comment_has_no_closing_is_refused(void)
{
    const char *const words[3] = {"Lang", "--block-comment", "/*"};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = words, .count = 3u}));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-tools.block-comment-needs-two"), s_err_text);
}

void test_a_new_plugin_refuses_a_flag_it_does_not_take_or_one_with_no_value(void)
{
    const char *const unknown[3] = {"Lang", "--colour", "red"};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = unknown, .count = 3u}));
    CLI_TEST_ASSERT_CONTAINS("--colour", s_err_text);
    const char *const last[2] = {"Lang", "--ext"};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = last, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS("--ext needs a value\n", s_err_text);
}

void test_a_new_plugin_that_cannot_be_made_says_why(void)
{
    const char *const words[1] = {"Lang"};
    s_created = 0;
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("the plugin exists\n", s_err_text);
    s_why_long = 1;
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("the plugin exists\n\n", s_err_text);
}

void test_a_flag_named_past_a_line_is_refused_with_an_empty_line(void)
{
    static char s_flag[(1u << 16u) + 64u];
    memor.set(&(MemoriaCfg){.dst = s_flag, .val = 'f', .bytes = EMBED_SIZEOF(s_flag) - 1u});
    s_flag[0] = '-';
    s_flag[1] = '-';
    s_flag[EMBED_SIZEOF(s_flag) - 1u] = '\0';
    const char *const valued[3] = {"Lang", s_flag, "x"};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = valued, .count = 3u}));
    const char *const last[2] = {"Lang", s_flag};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = last, .count = 2u}));
    TEST_ASSERT_EQUAL_STRING("\n\n", s_err_text);
}

void test_a_new_plugin_whose_cells_the_pool_refuses_says_so(void)
{
    const char *const words[1] = {"Lang"};
    s_fill_at_begin = 1;
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    cli_unity_pool_emptied();
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-tools.not-enough-memory-words-2"), s_err_text);
    cli_unity_pool_filled(g_command_line_owner);
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_new_plugin(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
}

void test_a_toolchain_added_takes_its_name_and_each_flag(void)
{
    char out[1024];
    char why[1024];
    const char *const words[13] = {"Tool",      "--group",   "build",           "--for", "linux",
                                   "--id",      "tool",      "--program",       "a, b",  "--version",
                                   "--version", "--install", "apt install tool"};
    const char *const also[15] = {"Tool",      "--group",   "build",     "--for",     "linux",
                                  "--id",      "tool",      "--program", "a, b",      "--version",
                                  "--version", "--install", "x",         "--install", "apt install tool"};
    TEST_ASSERT_TRUE(toolchain_added(words, 13u, out, why));
    CLI_TEST_ASSERT_CONTAINS("my-tool", out);
    CLI_TEST_ASSERT_CONTAINS("\"for\":\"linux\"", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"group\":\"build\"", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"programs\":[\"a\",\"b\"]", s_made);
    CLI_TEST_ASSERT_CONTAINS("\"version\":[\"--version\"]", s_made);
    TEST_ASSERT_TRUE(toolchain_added(also, 15u, out, why));
    CLI_TEST_ASSERT_CONTAINS("\"install\":{\"any\":\"apt install tool\"}", s_made);
}

void test_a_toolchain_needs_its_name_first(void)
{
    char out[1024];
    char why[1024];
    const char *const flag[2] = {"--group", "x"};
    TEST_ASSERT_FALSE(toolchain_added(flag, 0u, out, why));
    TEST_ASSERT_EQUAL_STRING(command_line_message("command-line-tools.add-needs-toolchain-name"), why);
    TEST_ASSERT_FALSE(toolchain_added(flag, 2u, out, why));
    TEST_ASSERT_EQUAL_STRING(command_line_message("command-line-tools.add-needs-toolchain-name"), why);
}

void test_a_toolchain_flag_with_no_value_or_that_add_does_not_know_is_refused(void)
{
    char out[1024];
    char why[1024];
    const char *const last[2] = {"Tool", "--group"};
    TEST_ASSERT_FALSE(toolchain_added(last, 2u, out, why));
    CLI_TEST_ASSERT_CONTAINS("--group", why);
    const char *const unknown[3] = {"Tool", "--colour", "red"};
    TEST_ASSERT_FALSE(toolchain_added(unknown, 3u, out, why));
    CLI_TEST_ASSERT_CONTAINS("--colour", why);
}

void test_a_toolchain_that_cannot_be_added_says_why(void)
{
    char out[1024];
    char why[1024];
    const char *const words[1] = {"Tool"};
    s_added = 0;
    TEST_ASSERT_FALSE(toolchain_added(words, 1u, out, why));
    TEST_ASSERT_EQUAL_STRING("the toolchain exists", why);
}

void test_a_toolchain_whose_cells_the_pool_refuses_says_so(void)
{
    char out[1024];
    char why[1024];
    const char *const words[1] = {"Tool"};
    s_fill_at_begin = 1;
    TEST_ASSERT_FALSE(toolchain_added(words, 1u, out, why));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(command_line_message("command-line-tools.not-enough-memory-words"), why);
    cli_unity_pool_filled(g_command_line_owner);
    TEST_ASSERT_FALSE(toolchain_added(words, 1u, out, why));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(command_line_message("command-line-tools.cells-cannot-meet-addition"), why);
}
