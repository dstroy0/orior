// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_highlight.c: the checks of the coloring. A JSON line with a string of thousands of characters colors. The rules
// of a line color it, each token a run of its own. A state carries to the next line. Columns count as the page counts
// them. A rule reads its groups, and a grammar reads its includes.
//
// What matches no rule has no token. A grammar gives its leaves a line at a time. Colorings run at once, beside one
// another and within one another. A grammar takes a new store while a coloring reads it. The store keeps the grammar of
// a language plugin under the key of its id. The grammars of C, Python, Rust and JavaScript name the parameters of a
// function, their types and the locals of a body
#include "ui/cli/src/command_line/job_ring.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_grammar[] =
    "{\"keywords\": [\"if\", \"return\"], \"tokenizer\": {\"root\": ["
    "[{\"pattern\": \"(\\\\w+)(:)\", \"flags\": \"\"}, [\"label\", \"delimiter\"]],"
    "[{\"pattern\": \"[a-z_]\\\\w*\", \"flags\": \"\"}, {\"cases\": {\"@keywords\": \"keyword\", \"@default\": "
    "\"identifier\"}}],"
    "[{\"pattern\": \"\\\\d+\", \"flags\": \"\"}, \"number\"],"
    "[{\"pattern\": \"\\\"\", \"flags\": \"\"}, \"string\", \"@string\"],"
    "[{\"pattern\": \"\\\\/\\\\*\", \"flags\": \"\"}, \"comment\", \"@comment\"],"
    "[{\"pattern\": \"[()]\", \"flags\": \"\"}, \"@brackets\"],"
    "{\"include\": \"@space\"}],"
    "\"space\": [[{\"pattern\": \"\\\\s+\", \"flags\": \"\"}, \"\"]],"
    "\"string\": [[{\"pattern\": \"[^\\\"]+\", \"flags\": \"\"}, \"string\"], [{\"pattern\": \"\\\"\", \"flags\": "
    "\"\"}, "
    "\"string\", \"@pop\"]],"
    "\"comment\": [[{\"pattern\": \"[^*]+\", \"flags\": \"\"}, \"comment\"], [{\"pattern\": \"\\\\*\\\\/\", \"flags\": "
    "\"\"}, \"comment\", \"@pop\"], [{\"pattern\": \"\\\\*\", \"flags\": \"\"}, \"comment\"]]}}";

// a grammar that names every word `word`
static const char s_words[] = "{\"tokenizer\": {\"root\": [[\"[a-z]+\", \"word\"], [\"\\\\s+\", \"\"]]}}";

// a grammar whose `indent` state reads a block by its indent, a tab to the next fourth column. It skips a line of
// blanks or of a `;` note alone, and it has statements in root and in a block
static const char s_indented[] =
    "{\"indent\": {\"states\": {\"block\": \"close\"}, \"tab\": 4, \"skip\": \"^\\\\s*(?:;.*)?$\", "
    "\"begins\": [\"root\", \"block\"]}, \"tokenizer\": {"
    "\"root\": [[\"$\", \"end\"], [\":$\", \"open\", \"@block\"], {\"include\": \"@code\"}],"
    "\"block\": [[\"$\", \"end\"], [\":$\", \"open\", \"@block\"], {\"include\": \"@code\"}],"
    "\"code\": [[\"[a-z]+\", \"word\"], [\";.*$\", \"note\"], [\"\\\\s+\", \"\"]]}}";

static const char s_one_line[] = "0 keyword|2 |3 delimiter.bracket|4 identifier|5 delimiter.bracket/";

static char s_out[1u << 20u];
static char s_line[1u << 15u];
static char s_plugin[1u << 18u];
static char s_state[256];
static char s_runs[1u << 16u];

// Work beside a coloring that runs, on a thread of its own: what it does, and the wake that tells its end. The end is
// 1 where the work ended and did its work, -1 where it ended and did not, and 0 before it ends. It is -2 where the
// coloring gave up on the work, and only a job of the ring of the aside reads and writes it. Last come the leaves it
// colored
static int (*s_aside_work)(void);
static CliWake s_aside_wake = CLI_WAKE_INIT;
static int s_aside_ended;
static char s_aside_leaves[256];
static int s_test_grammar_stored;

// the grammar of `size` bytes of JSON, its `member` where it is not NULL, stored under `key`: 1, or 0 where the
// store refuses it
static int grammar_stored(const char *key, const char *text, unsigned long long size, const char *member)
{
    unsigned int root = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(text, size, &root);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = key, .json = json,
                      .def = (member != NULL) ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                           .json_read = json, .object = root, .name = member)
                                              : root,
                      .err_msg = &err_msg);
}

// `line` colored from `state` with the grammar under `key`, its runs `column name` joined by `|` in s_runs, and the
// state it ends in in s_state
static const char *line_colored(const char *key, const char *line, const char *state)
{
    const char *const lines[1] = {line};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    VerbaLinea colored = {s_out, sizeof(s_out), 0ULL};
    VerbaLinea runs_line = {s_runs, sizeof(s_runs), 0ULL};
    s_state[0] = '\0';
    if (EMBED_CALL(cli_highlight_key_err_msg.color, CliHighlightKeyErrMsgCfg, .key = key, .state = state,
                   .lines = lines, .count = 1u, .out = &colored, .err_msg = &err_msg))
    {
        unsigned int found = CLI_JSON_NONE;
        const CliJson *const json = cli_unity_parsed(s_out, colored.at, &found);
        const unsigned int names = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                              .object = found, .name = "names");
        const unsigned int runs =
            EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = json,
                       .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = found, .name = "runs"),
                       .index = 0u);
        for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = runs, .index = at) != CLI_JSON_NONE;
             at += 1u)
        {
            const unsigned int run = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                .json_read = json, .array = runs, .index = at);
            const unsigned int column = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                   .json_read = json, .array = run, .index = 0u);
            const unsigned int name = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                 .json_read = json, .array = run, .index = 1u);
            unsigned int index = 0u;
            for (unsigned long long digit = 0ULL; digit < json->node[name].length; digit += 1ULL)
            {
                // a digit's value is below 10
                index = index * 10u + (unsigned int)(json->text[json->node[name].text + digit] - '0');
            }
            const char *const named =
                EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = names, .index = index),
                           .length_pointer = NULL);
            mmgr_line_put(&runs_line, (at > 0u) ? "|" : "");
            mmgr_line_put_n(&runs_line, json->text + json->node[column].text, json->node[column].length);
            mmgr_line_ch(&runs_line, ' ');
            mmgr_line_put(&runs_line, (named != NULL) ? named : "?");
        }
        const char *const ended = EMBED_CALL(
            cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
            .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = json,
                               .array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                   .json_read = json, .object = found, .name = "states"),
                               .index = 0u),
            .length_pointer = NULL);
        const char *const copied = (ended != NULL) ? ended : "";
        memor.cpy(&(MemoriaCfg){.dst = s_state, .src = copied, .bytes = CLI_UNITY_LENGTH(copied) + 1u});
    }
    (void)mmgr_line_finish(&runs_line);
    return s_runs;
}

// each line's leaves written after those before, `col name` joined by `|`, each line ended by `/`
static void leaves_recorded(const CliLeavesEachCfg *args)
{
    VerbaLinea *const out = args->context;
    for (unsigned int run = 0u; run < args->leaves->runs; run += 1u)
    {
        mmgr_line_put(out, (run != 0u) ? "|" : "");
        mmgr_line_decimal(out, args->leaves->col[run], 1u);
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, args->leaves->text + args->leaves->name_at[args->leaves->name[run]]);
    }
    mmgr_line_ch(out, '/');
}

// a line colored by the grammar `test` beside a coloring under way: 1 where it colored
static int aside_colored(void)
{
    static const char *const s_lines[1] = {"if (x)"};
    char ended[64];
    char why[256];
    VerbaLinea out = {s_aside_leaves, sizeof(s_aside_leaves), 0ULL};
    VerbaLinea ended_line = {ended, sizeof(ended), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int colored = EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = "test", .state = "root",
                                   .lines = s_lines, .count = 1u, .ends = 0, .each = leaves_recorded, .context = &out,
                                   .ended = &ended_line, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    return colored;
}

// the grammar `swapped` stored again beside a coloring that reads it, another in its place: 1 where the store took it
static int aside_stored(void)
{
    return grammar_stored("swapped", s_words, sizeof(s_words) - 1u, NULL);
}

// the ring of the jobs that read and write the end of the aside's work
static CliJobRing s_aside_jobs = CLI_JOB_RING_INIT(s_aside_jobs);

// One job on the end of the aside's work: the end to set, or the end as the job ends
typedef struct
{
    int ended;
} AsideJobEnd;

// the job that sets the end of the aside's work
static void aside_ended_set_job(void *context)
{
    // Explicit cast reads the context as the job on the end
    const AsideJobEnd *const call = (const AsideJobEnd *)context;
    s_aside_ended = call->ended;
}

// the job that reads the end of the aside's work
static void aside_ended_read_job(void *context)
{
    // Explicit cast reads the context as the job on the end
    AsideJobEnd *const call = (AsideJobEnd *)context;
    call->ended = s_aside_ended;
}

// the job that gives up on the aside's work where it did not end, and reads the end
static void aside_given_up_job(void *context)
{
    // Explicit cast reads the context as the job on the end
    AsideJobEnd *const call = (AsideJobEnd *)context;
    s_aside_ended = (s_aside_ended == 0) ? -2 : s_aside_ended;
    call->ended = s_aside_ended;
}

// the end of the aside's work set to `ended`
static void aside_ended_set(int ended)
{
    AsideJobEnd call = {ended};
    cli_job_ring_run(&s_aside_jobs, aside_ended_set_job, &call);
}

// the end of the aside's work
static int aside_ended_read(void)
{
    AsideJobEnd call = {0};
    cli_job_ring_run(&s_aside_jobs, aside_ended_read_job, &call);
    return call.ended;
}

// the aside's work given up on where it did not end
static void aside_given_up(void)
{
    AsideJobEnd call = {0};
    cli_job_ring_run(&s_aside_jobs, aside_given_up_job, &call);
}

// the aside's work done and its end reported
static void aside_run(void *context)
{
    (void)context;
    const int done = s_aside_work();
    aside_ended_set(done ? 1 : -1);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_aside_wake);
}

// the first line of a coloring recorded, then the aside's work started on a thread of its own. The coloring waits for
// that work, five seconds at max, before it goes on. It records each line after that alone
static void leaves_waiting(const CliLeavesEachCfg *args)
{
    static CliThread s_thread = {aside_run, NULL, PLATFORM_PRIORITY_WORK};
    leaves_recorded(args);
    const int first = aside_ended_read() == 0;
    const unsigned long long until = cli_clock_milliseconds() + 5000ULL;
    if (first && EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_thread))
    {
        for (unsigned long long now = cli_clock_milliseconds(); (aside_ended_read() == 0) && (now < until);
             now = cli_clock_milliseconds())
        {
            (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_aside_wake,
                             .milliseconds_u64 = until - now);
        }
    }
    if (first)
    {
        aside_given_up();
    }
}

// two lines of the grammar under `key` colored, with the aside's work `work` beside the first. Their leaves go into
// `leaves`, `capacity` bytes: 1 where they colored, and the aside ended while the first waited and did its work
static int colored_adjacent(const char *key, int (*work)(void), char *leaves, unsigned long long capacity)
{
    static const char *const s_lines[2] = {"if (x)", "if (x)"};
    char ended[64];
    char why[256];
    VerbaLinea out = {leaves, capacity, 0ULL};
    VerbaLinea ended_line = {ended, sizeof(ended), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    s_aside_work = work;
    aside_ended_set(0);
    const int returned = EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = key, .state = "root",
                                    .lines = s_lines, .count = 2u, .ends = 0, .each = leaves_waiting, .context = &out,
                                    .ended = &ended_line, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    return returned && (aside_ended_read() == 1);
}

// a line colored and its leaves recorded on the thread of a coloring that runs: the call returns them. The coloring
// that runs then goes on in its own capacity
static void leaves_nested(const CliLeavesEachCfg *args)
{
    leaves_recorded(args);
    if (s_aside_leaves[0] == '\0')
    {
        (void)aside_colored();
    }
}

// the line `text` colored by the grammar of the plugin `id` from root, asserted against `required`
static void assert_plugin_line(const char *id, const char *text, const char *required)
{
    char key[CLI_NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = id, .key = key, .err_msg = &err_msg),
        id);
    TEST_ASSERT_EQUAL_STRING(required, line_colored(key, text, "root"));
}

void setUp(void)
{
    cli_unity_begun();
    if (!s_test_grammar_stored)
    {
        s_test_grammar_stored = 1;
        TEST_ASSERT_TRUE(grammar_stored("test", s_grammar, sizeof(s_grammar) - 1u, NULL));
    }
}

void tearDown(void)
{
}

void test_a_string_of_thousands_of_characters_runs_to_its_closing_quote(void)
{
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char required[32];
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = root))
    {
        TEST_IGNORE_MESSAGE("no tree is found: JSON's grammar is not read");
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = "ui/plugins/json/plugin.json",
               .joined = path);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_plugin, sizeof(s_plugin));
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    TEST_ASSERT_TRUE(grammar_stored("json", s_plugin, size, "grammar"));
    VerbaLinea line = {s_line, sizeof(s_line), 0ULL};
    mmgr_line_put(&line, "{\"body\": \"");
    unsigned int length = 0u;
    for (unsigned int at = 0u; at < 15000u; at += 1u)
    {
        mmgr_line_put(&line, ((at % 1000u) == 0u) ? "\\\"" : "x");
        length += ((at % 1000u) == 0u) ? 2u : 1u;
    }
    mmgr_line_put(&line, "\", \"n\": 1}");
    (void)mmgr_line_finish(&line);
    (void)line_colored("json", s_line, "root");
    const char *const string = cellul.find(
        &(CatenaFinitaCfg){.src = s_runs, .cap = CLI_POOL_BYTES, .other = "|9 ", .other_cap = CLI_POOL_BYTES});
    TEST_ASSERT_NOT_NULL(string);
    CLI_TEST_ASSERT_CONTAINS("string", string);
    VerbaLinea next = {required, sizeof(required), 0ULL};
    mmgr_line_ch(&next, '|');
    mmgr_line_decimal(&next, 9u + length + 2u, 1u);
    mmgr_line_ch(&next, ' ');
    (void)mmgr_line_finish(&next);
    const char *const bar = cellul.chr(&(CatenaFinitaCfg){.src = string + 1, .cap = CLI_POOL_BYTES, .byte = '|'});
    TEST_ASSERT_NOT_NULL(bar);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = bar, .other_pointer = required,
                                .size = CLI_UNITY_LENGTH(required)));
}

void test_a_line_is_colored_by_its_rules_and_ends_in_root(void)
{
    TEST_ASSERT_EQUAL_STRING(
        "0 keyword|2 |3 delimiter.bracket|4 identifier|5 delimiter.bracket|6 |7 keyword|13 |14 number",
        line_colored("test", "if (x) return 12", "root"));
    TEST_ASSERT_EQUAL_STRING("root", s_state);
}

void test_each_bracket_is_a_token_of_its_own(void)
{
    TEST_ASSERT_EQUAL_STRING("0 delimiter.bracket|1 delimiter.bracket|2 delimiter.bracket|3 delimiter.bracket|4 "
                             "delimiter.bracket|5 delimiter.bracket|6 delimiter.bracket|7 delimiter.bracket",
                             line_colored("test", "(((())))", "root"));
}

void test_a_comment_opened_colors_and_its_state_transfers(void)
{
    TEST_ASSERT_EQUAL_STRING("0 identifier|1 |2 comment|4 comment", line_colored("test", "a /* open", "root"));
    TEST_ASSERT_EQUAL_STRING("root/comment", s_state);
}

void test_a_comments_state_transfers_to_the_next_line_until_it_closes(void)
{
    TEST_ASSERT_EQUAL_STRING("0 comment|6 comment|8 |9 identifier", line_colored("test", "still */ b", "root/comment"));
    TEST_ASSERT_EQUAL_STRING("root", s_state);
}

void test_columns_count_as_the_page_counts_them(void)
{
    TEST_ASSERT_EQUAL_STRING("0 string|1 string|3 string|4 |5 number",
                             line_colored("test", "\"\xF0\x9F\x98\x80\" 7", "root"));
}

// each name passed written after those before as `place name`, `|` between them
static char s_names[1024];

static void name_recorded(const CliNameEachCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, (args->place != 0u) ? "|" : "");
    mmgr_line_decimal(out, args->place, 1u);
    mmgr_line_ch(out, ' ');
    mmgr_line_put(out, args->name);
}

void test_a_grammars_names_are_passed_each_with_its_place_the_empty_name_first(void)
{
    VerbaLinea out = {s_names, sizeof(s_names), 0ULL};
    const unsigned int count = EMBED_CALL(cli_highlight_key_context.names_each, CliHighlightKeyContextCfg,
                                          .key = "test", .each_name_each = name_recorded, .context = &out);
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_GREATER_THAN_UINT(1u, count);
    TEST_ASSERT_EQUAL_CHAR('0', s_names[0]);
    TEST_ASSERT_EQUAL_CHAR(' ', s_names[1]);
    TEST_ASSERT_EQUAL_CHAR('|', s_names[2]);
    CLI_TEST_ASSERT_CONTAINS("keyword", s_names);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_highlight_key_context.names_each, CliHighlightKeyContextCfg,
                                          .key = "none", .each_name_each = name_recorded, .context = &out));
}

void test_the_store_holds_a_grammars_names_table_read_by_place_and_by_name(void)
{
    const unsigned int count = EMBED_CALL(cli_highlight_names.count, CliHighlightNamesCfg, .key = "test");
    TEST_ASSERT_GREATER_THAN_UINT(1u, count);
    const unsigned int keyword =
        EMBED_CALL(cli_highlight_names.place, CliHighlightNamesCfg, .key = "test", .text = "keyword");
    TEST_ASSERT_LESS_THAN_UINT(count, keyword);
    char text[64];
    VerbaLinea out = {text, sizeof(text), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_highlight_names.read, CliHighlightNamesCfg, .key = "test", .name = keyword, .out = &out));
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING("keyword", text);
    TEST_ASSERT_EQUAL_UINT(
        count, EMBED_CALL(cli_highlight_names.place, CliHighlightNamesCfg, .key = "test", .text = "keyword.none"));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_highlight_names.read, CliHighlightNamesCfg, .key = "test", .name = count, .out = &out));
    // a key with no grammar stored has the empty name alone, at serial 0
    unsigned int serial = 7u;
    TEST_ASSERT_EQUAL_UINT(
        1u, EMBED_CALL(cli_highlight_names.count, CliHighlightNamesCfg, .key = "none", .serial = &serial));
    TEST_ASSERT_EQUAL_UINT(0u, serial);
}

void test_a_grammar_stored_again_takes_a_new_names_table_at_a_new_serial(void)
{
    TEST_ASSERT_TRUE(grammar_stored("names_again", s_grammar, sizeof(s_grammar) - 1u, NULL));
    unsigned int first = 0u;
    const unsigned int count =
        EMBED_CALL(cli_highlight_names.count, CliHighlightNamesCfg, .key = "names_again", .serial = &first);
    TEST_ASSERT_TRUE(grammar_stored("names_again", s_grammar, sizeof(s_grammar) - 1u, NULL));
    unsigned int second = 0u;
    TEST_ASSERT_EQUAL_UINT(
        count, EMBED_CALL(cli_highlight_names.count, CliHighlightNamesCfg, .key = "names_again", .serial = &second));
    TEST_ASSERT_NOT_EQUAL_UINT(0u, first);
    TEST_ASSERT_NOT_EQUAL_UINT(first, second);
}

// a line's leaves written as the page reads a line's colors
static void runs_written(const CliLeavesEachCfg *args)
{
    EMBED_CALL(cli_highlight.runs_write, CliHighlightCfg, .leaves = args->leaves, .out = args->context);
}

void test_a_lines_runs_are_written_as_columns_and_names(void)
{
    static const char *const s_lines[1] = {"if (x)"};
    char ended[64];
    char why[256];
    VerbaLinea out = {s_runs, sizeof(s_runs), 0ULL};
    VerbaLinea ended_line = {ended, sizeof(ended), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = "test", .state = "root",
                                .lines = s_lines, .count = 1u, .ends = 0, .each = runs_written, .context = &out,
                                .ended = &ended_line, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    // the five runs of `if (x)`, each its column and its name's place, the keyword's run first at column 0
    TEST_ASSERT_EQUAL_CHAR('[', s_runs[0]);
    TEST_ASSERT_EQUAL_CHAR('0', s_runs[1]);
    TEST_ASSERT_EQUAL_CHAR(',', s_runs[2]);
    unsigned int commas = 0u;
    for (unsigned long long at = 0ULL; at < out.at; at += 1ULL)
    {
        commas += (s_runs[at] == ',') ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(9u, commas);
    TEST_ASSERT_EQUAL_CHAR(']', s_runs[out.at - 1ULL]);
}

void test_a_rule_reads_its_groups_and_a_grammar_its_includes(void)
{
    TEST_ASSERT_EQUAL_STRING("0 label|3 delimiter|4 |5 number", line_colored("test", "key: 1", "root"));
}

void test_what_matches_no_rule_has_no_token(void)
{
    TEST_ASSERT_EQUAL_STRING("0 ", line_colored("test", "#", "root"));
}

void test_a_hundred_grammars_are_stored_each_under_its_key(void)
{
    for (unsigned int at = 0u; at < 100u; at += 1u)
    {
        char key[32];
        VerbaLinea named = {key, sizeof(key), 0ULL};
        mmgr_line_put(&named, "many_");
        mmgr_line_decimal(&named, at, 1u);
        (void)mmgr_line_finish(&named);
        TEST_ASSERT_TRUE_MESSAGE(grammar_stored(key, s_grammar, sizeof(s_grammar) - 1u, NULL), key);
    }
    TEST_ASSERT_EQUAL_STRING("0 keyword", line_colored("many_0", "if", "root"));
    TEST_ASSERT_EQUAL_STRING("0 keyword", line_colored("many_99", "if", "root"));
}

void test_a_grammars_leaves_are_returned_a_line_at_a_time(void)
{
    static const char *const s_lines[3] = {"if (x)", "a /* open", "still */ b"};
    char leaves[512];
    char ended[64];
    char why[256];
    VerbaLinea out = {leaves, sizeof(leaves), 0ULL};
    VerbaLinea ended_line = {ended, sizeof(ended), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = "test", .state = "root",
                                .lines = s_lines, .count = 3u, .ends = 0, .each = leaves_recorded, .context = &out,
                                .ended = &ended_line, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&ended_line);
    TEST_ASSERT_EQUAL_STRING("0 keyword|2 |3 delimiter.bracket|4 identifier|5 "
                             "delimiter.bracket/0 identifier|1 |2 comment|4 comment/0 "
                             "comment|6 comment|8 |9 identifier/",
                             leaves);
    TEST_ASSERT_EQUAL_STRING("root", ended);
}

void test_a_plugins_grammar_is_stored_under_its_key_and_colors(void)
{
    char key[CLI_NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = "c", .key = key, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("plugin:c", key);
    TEST_ASSERT_EQUAL_STRING("0 type.number|3 |4 identifier.declaration.variable|5 delimiter.statement",
                             line_colored(key, "int x;", "root"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = "c", .key = key, .err_msg = &err_msg));
}

void test_a_plugin_there_is_none_of_is_refused_with_error(void)
{
    char key[CLI_NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = "no_such_plugin",
                                 .key = key, .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
}

void test_a_line_is_colored_while_a_coloring_under_way_waits_on_it(void)
{
    char leaves[512];
    s_aside_leaves[0] = '\0';
    TEST_ASSERT_TRUE(colored_adjacent("test", aside_colored, leaves, sizeof(leaves)));
    TEST_ASSERT_EQUAL_STRING(s_one_line, s_aside_leaves);
    TEST_ASSERT_EQUAL_STRING("0 keyword|2 |3 delimiter.bracket|4 identifier|5 "
                             "delimiter.bracket/0 keyword|2 |3 delimiter.bracket|4 "
                             "identifier|5 delimiter.bracket/",
                             leaves);
}

void test_a_grammar_stored_again_leaves_a_coloring_read_state_the_one_it_found_and_the_next_the_new(void)
{
    char leaves[512];
    TEST_ASSERT_TRUE(grammar_stored("swapped", s_grammar, sizeof(s_grammar) - 1u, NULL));
    TEST_ASSERT_TRUE(colored_adjacent("swapped", aside_stored, leaves, sizeof(leaves)));
    TEST_ASSERT_EQUAL_STRING("0 keyword|2 |3 delimiter.bracket|4 identifier|5 "
                             "delimiter.bracket/0 keyword|2 |3 delimiter.bracket|4 "
                             "identifier|5 delimiter.bracket/",
                             leaves);
    TEST_ASSERT_EQUAL_STRING("0 word|2 |3 word", line_colored("swapped", "if x", "root"));
}

void test_a_coloring_begun_within_another_on_its_thread_colors_and_the_other_goes_on(void)
{
    static const char *const s_lines[2] = {"a /* open", "still */ b"};
    char leaves[512];
    char ended[64];
    char why[256];
    VerbaLinea out = {leaves, sizeof(leaves), 0ULL};
    VerbaLinea ended_line = {ended, sizeof(ended), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    s_aside_leaves[0] = '\0';
    TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = "test", .state = "root",
                                .lines = s_lines, .count = 2u, .ends = 0, .each = leaves_nested, .context = &out,
                                .ended = &ended_line, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_EQUAL_STRING(s_one_line, s_aside_leaves);
    TEST_ASSERT_EQUAL_STRING("0 identifier|1 |2 comment|4 comment/0 comment|6 comment|8 |9 identifier/", leaves);
}

void test_a_grammars_indent_runs_its_block_each_close_a_mark(void)
{
    static const char *const s_lines[6] = {"a:", "\tb", "; note", "c", "d:", "  e"};
    char leaves[512];
    char ended[64];
    char why[256];
    VerbaLinea out = {leaves, sizeof(leaves), 0ULL};
    VerbaLinea ended_line = {ended, sizeof(ended), 0ULL};
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(grammar_stored("indented", s_indented, sizeof(s_indented) - 1u, NULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key.leaves, CliHighlightKeyCfg, .key = "indented", .state = "root",
                                .lines = s_lines, .count = 6u, .ends = 1, .each = leaves_recorded, .context = &out,
                                .ended = &ended_line, .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&ended_line);
    TEST_ASSERT_EQUAL_STRING("0 word|1 open|2 end/0 |1 word|2 end/0 note|6 end/0 "
                             "close|0 word|1 end/0 word|1 open|2 end/0 |2 word|3 "
                             "end|3 close/",
                             leaves);
    TEST_ASSERT_EQUAL_STRING("2|root", ended);
}

void test_cs_prototype_names_its_parameters_and_their_types(void)
{
    assert_plugin_line("c", "static int add(const char *name, unsigned int count);",
                       "0 keyword|6 |7 type|10 |11 identifier.declaration.function|14 "
                       "delimiter.bracket.parameter.depth.open|15 keyword|20 |21 type.string|25 |26 operator.memory|27 "
                       "identifier.parameter|31 delimiter.separator|32 |33 type.number|41 |42 type.number|45 |46 "
                       "identifier.parameter|51 delimiter.bracket.parameter.depth.close|52 delimiter.statement");
}

void test_a_c_pointer_to_a_function_names_no_function_and_its_type_is_a_type(void)
{
    assert_plugin_line("c", "static int (*s_aside_work)(void);",
                       "0 keyword|6 |7 type|10 |11 delimiter.bracket.depth.open|12 operator.memory|13 identifier|25 "
                       "delimiter.bracket.depth.close|26 delimiter.bracket.depth.open|27 type|31 "
                       "delimiter.bracket.depth.close|32 delimiter.statement");
}

void test_a_c_function_that_returns_a_pointer_is_named_inside_its_brackets(void)
{
    assert_plugin_line(
        "c", "const unsigned int (*khw_frame_cases(unsigned int *count))[2]",
        "0 keyword|5 |6 type|14 |15 type|18 |19 delimiter.bracket.depth.open|20 operator.memory|21 "
        "identifier.declaration.function|36 delimiter.bracket.parameter.depth.open|37 type.number|45 |46 "
        "type.number|49 |50 operator.memory|51 identifier.parameter|56 "
        "delimiter.bracket.parameter.depth.close|57 delimiter.bracket.depth.close|58 "
        "delimiter.bracket.depth.open|59 number|60 delimiter.bracket.depth.close");
}

void test_a_c_variable_at_file_scope_is_a_declaration(void)
{
    assert_plugin_line("c", "static unsigned int total = 0u;",
                       "0 keyword|6 |7 type.number|15 |16 type.number|19 |20 identifier.declaration.variable|25 |26 "
                       "operator.assign|27 |28 number|29 number.suffix|30 delimiter.statement");
}

void test_a_c_struct_named_ahead_declares_no_variable(void)
{
    assert_plugin_line("c", "struct shape;", "0 keyword|6 |7 identifier|12 delimiter.statement");
}

void test_a_c_variable_of_a_struct_type_is_a_declaration(void)
{
    assert_plugin_line("c", "struct shape square;",
                       "0 keyword|6 |7 type|12 |13 identifier.declaration.variable|19 delimiter.statement");
}

void test_a_c_local_and_its_type_are_named(void)
{
    assert_plugin_line("c", "    unsigned int total = 0u;",
                       "0 |4 type.number|12 |13 type.number|16 |17 identifier.local|22 |23 operator.assign|24 |25 "
                       "number|26 number.suffix|27 delimiter.statement");
}

void test_pythons_head_names_its_parameters_and_an_annotations_type(void)
{
    assert_plugin_line(
        "python", "def total(first: int, second=\"x\"):",
        "0 keyword|3 |4 identifier.declaration.function|9 delimiter.bracket.parameter.depth.open|10 "
        "identifier.parameter|15 delimiter|16 |17 type.number|20 delimiter.separator|21 |22 "
        "identifier.parameter|28 operator.assign|29 string|32 delimiter.bracket.parameter.depth.close|33 "
        "operator.region.open|34 delimiter.statement");
}

void test_a_python_local_with_its_annotation_is_named(void)
{
    assert_plugin_line("python", "    count: int = 0",
                       "0 |4 identifier.local|9 delimiter|10 |11 type.number|14 |15 operator.assign|16 |17 "
                       "number|18 delimiter.statement");
}

void test_a_python_local_without_an_annotation_is_named(void)
{
    assert_plugin_line("python", "    total = 4",
                       "0 |4 identifier.local|9 |10 operator.assign|11 |12 number|13 delimiter.statement");
}

void test_rusts_head_names_its_parameters_and_their_types(void)
{
    assert_plugin_line("rust", "fn add(name: &str, count: u32) -> u32 {",
                       "0 keyword|2 |3 identifier.declaration.function|6 delimiter.bracket.parameter.depth.open|7 "
                       "identifier.parameter|11 delimiter|12 |13 operator.memory|14 type.string|17 "
                       "delimiter.separator|18 |19 identifier.parameter|24 delimiter|25 |26 type.number|29 "
                       "delimiter.bracket.parameter.depth.close|30 |31 operator|33 |34 type|37 |38 "
                       "delimiter.bracket.region.depth.open");
}

void test_a_rust_local_and_its_type_are_named(void)
{
    assert_plugin_line("rust", "    let mut total: u64 = 0;",
                       "0 |4 keyword|7 |8 keyword|12 identifier.local|17 delimiter|18 |19 type.number|22 |23 "
                       "operator.assign|24 |25 number|26 delimiter.statement");
}

void test_javascripts_head_names_its_parameters(void)
{
    assert_plugin_line("javascript", "function add(name, count = 1) {",
                       "0 keyword|8 |9 identifier.declaration.function|12 delimiter.bracket.parameter.depth.open|13 "
                       "identifier.parameter|17 delimiter.separator|18 |19 identifier.parameter|24 |25 "
                       "operator.assign|26 |27 number|28 delimiter.bracket.parameter.depth.close|29 |30 "
                       "delimiter.bracket.region.depth.open");
}

void test_a_javascript_local_is_named(void)
{
    assert_plugin_line("javascript", "  const total = 4;",
                       "0 |2 keyword|7 |8 identifier.local|13 |14 operator.assign|15 |16 number|17 "
                       "delimiter.statement");
}

void test_an_sgr_sequence_is_a_keyword_each_number_its_dotted_token_and_the_characters_after_it_plain(void)
{
    assert_plugin_line("xterm", "\x1b[31mred\x1b[0m plain",
                       "0 keyword|2 keyword.foreground.1|4 keyword|5 |8 keyword|10 keyword.reset|11 keyword|12 ");
}

void test_a_leading_zero_is_a_keyword_of_its_own_and_a_bright_color_its_number_among_the_sixteen(void)
{
    assert_plugin_line("xterm", "\x1b[01;34mdir",
                       "0 keyword|2 keyword|3 keyword.bold|4 keyword|5 keyword.foreground.4|7 keyword|8 ");
    assert_plugin_line("xterm", "\x1b[91m!\x1b[m",
                       "0 keyword|2 keyword.foreground.9|4 keyword|5 |6 keyword.reset|8 keyword");
}

void test_a_color_of_the_256_and_of_red_green_and_blue_are_keywords_by_their_parts(void)
{
    assert_plugin_line("xterm", "\x1b[38;5;31mx",
                       "0 keyword|2 keyword.foreground.indexed|4 keyword|7 keyword.foreground.index|9 keyword|10 ");
    assert_plugin_line("xterm", "\x1b[48;2;1;2;3mx",
                       "0 keyword|2 keyword.background.direct|4 keyword|7 keyword.background.red|8 keyword|"
                       "9 keyword.background.green|10 keyword|11 keyword.background.blue|12 keyword|13 ");
}

void test_the_c_grammar_names_a_local_at_its_declaration_and_an_identifier_at_its_use(void)
{
    char key[CLI_NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = "c", .key = key, .err_msg = &err_msg));
    // the lines of a function body colored in turn, each from the state the one before it ends in
    static const char *const s_body[] = {
        "EMBED_INLINE void window_pane_read_event(const GuiWindowCtx *args)",
        "{",
        "    const GuiPaneTable *const tables[2] = {EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = "
        "args->window),",
        "                                           EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = "
        "args->window)};",
        "    const int displayed = cli_view_displayed();",
        "    for (unsigned int at = 0u; at < 2u; at += 1u)",
        "    {",
        "        if (tables[at] == NULL)",
    };
    static char s_state_retained[256] = "root";
    static char s_line_runs[8][1u << 12u];
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        const char *const runs = line_colored(key, s_body[at], s_state_retained);
        memor.cpy(&(MemoriaCfg){.dst = s_line_runs[at], .src = runs, .bytes = CLI_UNITY_LENGTH(runs) + 1u});
        memor.cpy(&(MemoriaCfg){.dst = s_state_retained, .src = s_state, .bytes = CLI_UNITY_LENGTH(s_state) + 1u});
    }
    CLI_TEST_ASSERT_CONTAINS("identifier.declaration.function", s_line_runs[0]);
    CLI_TEST_ASSERT_CONTAINS("identifier.parameter", s_line_runs[0]);
    CLI_TEST_ASSERT_CONTAINS("30 identifier.local", s_line_runs[2]);
    CLI_TEST_ASSERT_CONTAINS("14 identifier.local", s_line_runs[4]);
    CLI_TEST_ASSERT_NOT_CONTAINS("identifier.local", s_line_runs[7]);
    CLI_TEST_ASSERT_CONTAINS("12 identifier|", s_line_runs[7]);
}

void test_a_pattern_not_read_here_is_refused(void)
{
    static const char s_bad[] = "{\"tokenizer\": {\"root\": [[{\"pattern\": \"(?<=a)b\"}, \"x\"]]}}";
    TEST_ASSERT_FALSE(grammar_stored("bad", s_bad, sizeof(s_bad) - 1u, NULL));
}

void test_the_grammars_report_the_max_they_and_their_capacities_used_of_the_series_cellularum(void)
{
    char report[160];
    VerbaLinea report_line = {report, sizeof(report), 0ULL};
    EMBED_CALL(cli_highlight.cells_usage_write, CliHighlightCfg, .out = &report_line);
    (void)mmgr_line_finish(&report_line);
    const char *const mark = cellul.chr(&(CatenaFinitaCfg){.src = report, .cap = CLI_POOL_BYTES, .byte = ' '});
    TEST_ASSERT_NOT_NULL_MESSAGE(mark, report);
    TEST_ASSERT_NOT_EQUAL_MESSAGE('0', mark[1], report);
}
