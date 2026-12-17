// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_document_branch_reads.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/document_branch_reads.c
//
// Its cases come from the first suites test_document, test_view and test_view_edits.
//
// test_document.c: a text is split as the page splits a file; edits are written from the last to the first; the marks
// show whether the commit contains the file and carry each change's lines; a text is stored until it is released; find
// returns each match with case and without, a pattern's by the regular expressions the colorer reads; a branch is
// colored by a grammar and read through its view; its uses and brackets read off its grammar's roles; texts colored at
// once by walkers on threads of their own read as one walked alone; and a paged text is colored the same way through
// the pages
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/document_internal.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/editor/view_edits.h"
#include "ui/cli/src/editor/view_tidy.h"
#include "ui/cli/src/machine/state.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/text/edits.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the lines of the branch, a comment opened on the first and closed on the one before the last
#define DOCUMENT_BRANCH_LINES 401u

// a grammar whose comments run over lines: `""` is its name 0, `comment` 1 and `identifier` 2
static const char s_branch_grammar[] =
    "{\"tokenizer\": {\"root\": [[\"\\\\/\\\\*\", \"comment\", \"@comment\"], [\"[a-z]+\", \"identifier\"], "
    "[\"\\\\s+\", \"\"]], \"comment\": [[\"\\\\*\\\\/\", \"comment\", \"@pop\"], [\"[^*]+\", \"comment\"], "
    "[\"\\\\*\", \"comment\"]]}}";

static char s_error[256];

static char s_branch[4u * DOCUMENT_BRANCH_LINES];

static int s_begun;

// what each step of the live sequences recorded
static int s_branch_run_result;

static int s_branch_step[12];

// the state the branch's second line enters in, as the walk left it
static char s_branch_entered[64];

// the branch's text written into s_branch: its bytes
static unsigned long long branch_text_written(void)
{
    VerbaLinea text = {s_branch, sizeof(s_branch), 0ULL};
    mmgr_line_put(&text, "/*\n");
    for (unsigned int line = 1u; line < (DOCUMENT_BRANCH_LINES - 2u); line += 1u)
    {
        mmgr_line_put(&text, "b\n");
    }
    mmgr_line_put(&text, "*/\nc");
    return text.at;
}

// the lines the document gives, which the branch check reads only for the state they enter in
static void lines_given(const CliEachTextLengthCfg *args)
{
    (void)args;
}

// a branch viewed far from its first line, walked and edited, what each step answered recorded, once for the process
static void branch_run_result(void)
{
    CliShape shape;
    if (s_branch_run_result)
    {
        return;
    }
    s_branch_run_result = 1;
    const unsigned long long size = branch_text_written();
    (void)EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = "branch", .text = s_branch, .size = size,
                     .shape = &shape);
    s_branch_step[0] =
        EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = "branch", .grammar = "branch");
    cli_document_walk();
    s_branch_step[6] =
        EMBED_CALL(cli_document_key_from.cache, CliDocumentKeyFromCfg, .key = "branch", .from = 100ULL, .to = 110ULL);
    // the second line enters in the comment's state, which the states' index answers by its number
    s_branch_step[7] =
        EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = "branch", .first = 1ULL, .last = 1ULL,
                   .state = s_branch_entered, .capacity = sizeof(s_branch_entered), .each = lines_given);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = "branch");
}

static void document_set_up(void)
{
    unsigned int root = CLI_JSON_NONE;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    cli_unity_begun();
    if (!s_begun)
    {
        s_begun = 1;
        const CliJson *const json = cli_unity_parsed(s_branch_grammar, sizeof(s_branch_grammar) - 1u, &root);
        TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = "branch", .json = json,
                                    .def = root, .err_msg = &err_msg));
        EMBED_CALL(cli_document_colored.colors_to, CliDocumentColoredCfg, .colored = NULL, .threaded = 0);
    }
}

static void document_tear_down(void)
{
}

// The text whose runs cell the compaction moves while the pool starves. First come its lines and the bytes of its wide
// line, whose runs pass the cell's room. Then come the bytes left between the tiers: the compaction's work cell fits
// them, and the cell it moves the runs into does not. Last come the cell for a hole that holds one moved cell, the
// cut's margin, and the max cells the starved pool takes
#define DOCUMENT_COMPACT_LINES 4000u

#define DOCUMENT_COMPACT_WIDE 10000u

#define DOCUMENT_COMPACT_LEFT (860ULL << 10u)

#define DOCUMENT_COMPACT_HOLE (64ULL << 10u)

#define DOCUMENT_COMPACT_MARGIN (32ULL << 10u)

#define DOCUMENT_COMPACT_CELLS 4096u

// the cells of the checks' own that starve the pool: the persistent ones, the cut among them, and the temporary ones
static void *s_starved[DOCUMENT_COMPACT_CELLS];

static unsigned int s_starved_count;

static void *s_starved_temporary[DOCUMENT_COMPACT_CELLS];

static unsigned int s_starved_temporary_count;

// cells of `bytes` of `tier` taken until the pool refuses one, kept among the starved pool's cells: 1, or 0 where
// those cells are at max
static int pool_taken_until_refused(unsigned long long bytes, int temporary)
{
    void **const cells = temporary ? s_starved_temporary : s_starved;
    unsigned int *const count = temporary ? &s_starved_temporary_count : &s_starved_count;
    while (*count < DOCUMENT_COMPACT_CELLS)
    {
        cells[*count] = temporary ? g_platform_guard->temporary_buf_alloc(bytes, g_checks_owner)
                                  : g_platform_guard->persistent_buf_alloc(bytes, g_checks_owner);
        if (cells[*count] == NULL)
        {
            return 1;
        }
        *count += 1u;
    }
    return 0;
}

// a take the pool cannot meet. After it, the pool trims the cells let go at the persistent tier's boundary, as it
// sweeps for a free run
static void pool_trimmed(void)
{
    TEST_ASSERT_NULL(g_platform_guard->persistent_buf_alloc(64ULL << 20u, g_checks_owner));
}

// The pool starved so that a compaction's work cell fits the bytes between the tiers. The cell it moves the runs into
// does not fit, and no hole in either tier holds the moved cell. A take goes into a hole only after the bytes between
// the tiers refuse it. The steps first cut those bytes to the margin, then take each hole of both tiers that holds the
// moved cell. Last, they let the cut go and cut the bytes between the tiers to the bytes left
static void pool_starved(void)
{
    s_starved_count = 0u;
    s_starved_temporary_count = 0u;
    TEST_ASSERT_TRUE(pool_taken_until_refused(8ULL << 20u, 0) && pool_taken_until_refused(1ULL << 20u, 0));
    while ((s_starved_count != 0u) &&
           (g_platform_guard->buf_available() < (DOCUMENT_COMPACT_LEFT + DOCUMENT_COMPACT_MARGIN)))
    {
        s_starved_count -= 1u;
        g_platform_guard->buf_release(s_starved[s_starved_count], g_checks_owner);
        pool_trimmed();
    }
    const unsigned long long before = g_platform_guard->buf_available();
    TEST_ASSERT_TRUE(before >= (DOCUMENT_COMPACT_LEFT + DOCUMENT_COMPACT_MARGIN));
    const unsigned int cut = s_starved_count;
    s_starved[cut] = g_platform_guard->persistent_buf_alloc(before - DOCUMENT_COMPACT_MARGIN, g_checks_owner);
    TEST_ASSERT_NOT_NULL(s_starved[cut]);
    s_starved_count += 1u;
    TEST_ASSERT_TRUE(pool_taken_until_refused(DOCUMENT_COMPACT_HOLE, 0) &&
                     pool_taken_until_refused(DOCUMENT_COMPACT_HOLE, 1));
    g_platform_guard->buf_release(s_starved[cut], g_checks_owner);
    pool_trimmed();
    const unsigned long long available = g_platform_guard->buf_available();
    TEST_ASSERT_TRUE(available >= DOCUMENT_COMPACT_LEFT);
    s_starved[cut] = g_platform_guard->persistent_buf_alloc(available - DOCUMENT_COMPACT_LEFT, g_checks_owner);
    TEST_ASSERT_NOT_NULL(s_starved[cut]);
}

// the starved pool's cells given back
static void pool_given_back(void)
{
    for (unsigned int at = 0u; at < s_starved_temporary_count; at += 1u)
    {
        g_platform_guard->buf_release(s_starved_temporary[at], g_checks_owner);
    }
    for (unsigned int at = 0u; at < s_starved_count; at += 1u)
    {
        g_platform_guard->buf_release(s_starved[at], g_checks_owner);
    }
    s_starved_temporary_count = 0u;
    s_starved_count = 0u;
}

// the runs the line `line` of the text under `key` saves, 0 where it saves none
static unsigned int runs_of(const char *key, unsigned long long line)
{
    const unsigned long long number[1] = {line};
    (void)EMBED_CALL(cli_document_runs.runs_walk, CliDocumentRunsCfg, .key = key, .number = number, .count = 1ULL,
                     .mirrored = 0);
    return EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg, .key = key, .line = line,
                      .mirrored = 0);
}

// the line `line` of the text under `key` replaced with `text`
static void line_rewritten(const char *key, unsigned int line, unsigned int length, const char *text)
{
    const CliEdit edit[1] = {{{line, 0u}, {line, length}, text, CLI_UNITY_LENGTH(text)}};
    const CliEdit *const changes[1] = {edit};
    const unsigned int counts[1] = {1u};
    CliShape shape;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_err_msg.edit, CliDocumentErrMsgCfg, .key = key, .changes = changes,
                                .edits = counts, .count_u32 = 1u, .shape = &shape, .err_msg = &err_msg));
}

// the words a call passes, each put after the others with a space, and their count
static char s_words[1024];

static VerbaLinea s_words_line;

static unsigned int s_words_count;

static void word_noted(const CliEachTextLengthCfg *args)
{
    mmgr_line_put_n(&s_words_line, args->text, args->length);
    mmgr_line_ch(&s_words_line, ' ');
    s_words_count += 1u;
}

// a grammar whose blocks nest: `{` stacks a brace and `(` a paren, each closed by its own sign
static const char s_nest_grammar[] =
    "{\"tokenizer\": {\"root\": [[\"\\\\{\", \"\", \"@brace\"], [\"\\\\(\", \"\", \"@paren\"]], "
    "\"brace\": [[\"\\\\{\", \"\", \"@brace\"], [\"\\\\}\", \"\", \"@pop\"]], "
    "\"paren\": [[\"\\\\(\", \"\", \"@paren\"], [\"\\\\)\", \"\", \"@pop\"]]}}";

// the state that the line `line` of the text `key` enters in, written into `state`, which has room for `room`
static void nest_entered(unsigned long long line, char *state, unsigned long long room)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = "nest", .first = line,
                                .last = line, .state = state, .capacity = room, .each = lines_given));
}

void test_a_branch_is_colored_by_a_grammar(void)
{
    branch_run_result();
    TEST_ASSERT_TRUE(s_branch_step[0]);
}

void test_a_text_read_complete_names_the_lines_the_page_stores(void)
{
    branch_run_result();
    TEST_ASSERT_TRUE(s_branch_step[6]);
}

void test_a_lines_entered_state_reads_back_by_its_number_after_the_walk(void)
{
    branch_run_result();
    TEST_ASSERT_TRUE(s_branch_step[7]);
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){
        .src = s_branch_entered, .cap = sizeof(s_branch_entered), .other = "comment", .other_cap = 8ULL}));
}

void test_a_runs_compaction_the_cells_refuse_leaves_every_lines_runs_as_they_were(void)
{
    // The text's first line has three runs and its third has five. The test rewrites the second line twice as a wide
    // line of many runs, the first time past the cell's room. The document then compacts the runs again, with the
    // second line's record last. Next the test rewrites the first line wide past the room, while the pool has room for
    // the compaction's work cell alone. The pool refuses the compaction: the third line keeps its runs and the first
    // line has none. With the pool given back, the next edit colors the text again
    static char s_compact[4u * DOCUMENT_COMPACT_LINES];
    static char s_wide[DOCUMENT_COMPACT_WIDE];
    VerbaLinea text = {s_compact, sizeof(s_compact), 0ULL};
    mmgr_line_put(&text, "x y\nb\nx y z\n");
    for (unsigned int line = 3u; line < DOCUMENT_COMPACT_LINES; line += 1u)
    {
        mmgr_line_put(&text, "b\n");
    }
    VerbaLinea wide = {s_wide, sizeof(s_wide), 0ULL};
    mmgr_line_ch(&wide, 'a');
    while (mmgr_line_ok(&wide) && (wide.at + 2ULL < sizeof(s_wide)))
    {
        mmgr_line_put(&wide, " a");
    }
    const unsigned int wide_length = (unsigned int)mmgr_line_finish(&wide);
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = "compact", .text = s_compact,
                                .size = text.at, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = "compact",
                                .grammar = "branch"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key_from.cache, CliDocumentKeyFromCfg, .key = "compact", .from = 0ULL,
                                .to = DOCUMENT_COMPACT_LINES));
    cli_document_walk();
    TEST_ASSERT_EQUAL_UINT(3u, runs_of("compact", 0ULL));
    TEST_ASSERT_EQUAL_UINT(5u, runs_of("compact", 2ULL));
    line_rewritten("compact", 1u, 1u, s_wide);
    cli_document_walk();
    line_rewritten("compact", 1u, wide_length, s_wide);
    cli_document_walk();
    TEST_ASSERT_EQUAL_UINT(wide_length, runs_of("compact", 1ULL));
    line_rewritten("compact", 0u, 3u, s_wide);
    pool_starved();
    cli_document_walk();
    const unsigned int third = runs_of("compact", 2ULL);
    const unsigned int refused = runs_of("compact", 0ULL);
    pool_given_back();
    line_rewritten("compact", 1u, wide_length, "a b c");
    cli_document_walk();
    const unsigned int again = runs_of("compact", 1ULL);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = "compact");
    TEST_ASSERT_EQUAL_UINT(5u, third);
    TEST_ASSERT_EQUAL_UINT(0u, refused);
    TEST_ASSERT_EQUAL_UINT(5u, again);
}

void test_a_runs_roles_say_whether_a_col_is_inside_a_comment(void)
{
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = "roles", .text = "x /* y */ z\n",
                                .size = 12ULL, .shape = &shape));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = "roles", .grammar = "branch"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_from.cache, CliDocumentKeyFromCfg, .key = "roles", .from = 0ULL, .to = 1ULL));
    cli_document_walk();
    const unsigned int outside =
        EMBED_CALL(cli_document_key_line.run_roles, CliDocumentKeyLineCfg, .key = "roles", .line = 0u, .col = 0ULL);
    const unsigned int inside =
        EMBED_CALL(cli_document_key_line.run_roles, CliDocumentKeyLineCfg, .key = "roles", .line = 0u, .col = 5ULL);
    const unsigned int none =
        EMBED_CALL(cli_document_key_line.run_roles, CliDocumentKeyLineCfg, .key = "roles", .line = 1u, .col = 0ULL);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = "roles");
    TEST_ASSERT_EQUAL_UINT(0u, outside & CLI_ROLE_QUOTED);
    TEST_ASSERT_EQUAL_UINT(CLI_ROLE_QUOTED, inside & CLI_ROLE_QUOTED);
    TEST_ASSERT_EQUAL_UINT(0u, none);
}

// More states than a run of the states' index holds, and the index then merges its runs. 150 braces opened a line
// each and closed again, then 150 parens the same way. Each depth of each sign is one state, root's the one more. A
// line that closes back to a depth enters in the state of the line that opened to it. The depth keeps the deepest
// state's text inside the colorer's bound for it
void test_the_states_of_deep_blocks_hold_through_the_merges_of_the_index(void)
{
    enum
    {
        DEPTH = 150u
    };
    static const char s_signs[4] = {'{', '}', '(', ')'};
    static char s_text[(8u * DEPTH) + 1u];
    static char s_opened[8192];
    static char s_closed[8192];
    unsigned int root = CLI_JSON_NONE;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const CliJson *const json = cli_unity_parsed(s_nest_grammar, sizeof(s_nest_grammar) - 1u, &root);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = "nest", .json = json,
                                .def = root, .err_msg = &err_msg));
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    for (unsigned int line = 0u; line < (4u * DEPTH); line += 1u)
    {
        mmgr_line_ch(&text, s_signs[line / DEPTH]);
        mmgr_line_ch(&text, '\n');
    }
    const unsigned long long size = mmgr_line_finish(&text);
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = "nest", .text = s_text,
                                .size = size, .shape = &shape));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = "nest", .grammar = "nest"));
    cli_document_walk();
    (void)EMBED_CALL(cli_document_key_from.cache, CliDocumentKeyFromCfg, .key = "nest", .from = 0ULL,
                     .to = 4ULL * DEPTH);
    for (unsigned int depth = 0u; depth < DEPTH; depth += 7u)
    {
        nest_entered(depth, s_opened, sizeof(s_opened));
        nest_entered((2u * DEPTH) - depth, s_closed, sizeof(s_closed));
        TEST_ASSERT_EQUAL_STRING(s_opened, s_closed);
        nest_entered((2u * DEPTH) + depth, s_opened, sizeof(s_opened));
        nest_entered((4u * DEPTH) - depth, s_closed, sizeof(s_closed));
        TEST_ASSERT_EQUAL_STRING(s_opened, s_closed);
    }
    nest_entered(DEPTH, s_opened, sizeof(s_opened));
    nest_entered(3u * DEPTH, s_closed, sizeof(s_closed));
    // root and a `/brace` for each depth, at the deepest
    TEST_ASSERT_EQUAL_UINT64(4ULL + (6ULL * DEPTH),
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_opened, .cap = sizeof(s_opened)));
    TEST_ASSERT_TRUE(!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_opened, .cap = sizeof(s_opened),
                                 .other = s_closed, .other_cap = sizeof(s_closed)));
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = "nest");
    TEST_ASSERT_NOT_NULL(one);
    TEST_ASSERT_EQUAL_UINT((2u * DEPTH) + 1u, one->state_count);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = "nest");
}

void test_the_names_on_a_texts_lines_come_once_each_the_cursors_own_left_out(void)
{
    static const char s_names[] = "alpha beta\nalp gamma\nalpha x\n";
    CliShape shape;
    char grammar[CLI_NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = "words", .text = s_names,
                                .size = sizeof(s_names) - 1u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = "c", .key = grammar,
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = "words", .grammar = grammar));
    cli_document_walk();
    const unsigned long long held = mmgr_owner_in_use(g_cli_editor_owner);
    s_words_count = 0u;
    s_words_line = (VerbaLinea){s_words, sizeof(s_words), 0ULL};
    EMBED_CALL(cli_document_words.words_each, CliDocumentWordsCfg, .key = "words", .first = 0ULL, .last = 2ULL,
               .cursor = {1ULL, 3ULL}, .each = word_noted, .context = NULL);
    (void)mmgr_line_finish(&s_words_line);
    TEST_ASSERT_EQUAL_UINT(3u, s_words_count);
    CLI_TEST_ASSERT_CONTAINS("beta", s_words);
    CLI_TEST_ASSERT_CONTAINS("gamma", s_words);
    TEST_ASSERT_EQUAL_UINT64(held, mmgr_owner_in_use(g_cli_editor_owner));
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = "words");
}

// ---- the cases of the first suite test_view ----

static const char s_key[] = "check:view";

static const char s_text[] = "int main\n{\n    return 0;\n}\n";

static char view_s_error[256];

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
    VerbaLinea err_msg = {view_s_error, sizeof(view_s_error), 0ULL};
    const int accepted =
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = input, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(accepted, view_s_error);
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

// a key sent `count` times
static void key_times(const char *name, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(key, CliNameCfg, .name = name);
    }
}

// text typed into the view, asserted accepted
static void typed(const char *text)
{
    const CliViewInput input = view_text(text);
    input_sent(&input);
}

// the lines the document gives asserted to read as the text the context holds
static void lines_match(const CliEachTextLengthCfg *args)
{
    CLI_TEST_ASSERT_TEXT((const char *)args->context, args->text, args->length);
}

// the text's lines from `first` to before `last` asserted to read as `required`, joined by "\n"
static void assert_reads(unsigned long long first, unsigned long long last, const char *required)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = s_key, .first = first,
                                .last = last - 1ULL, .each = lines_match, .context = (void *)required));
}

// how many lines the text has
static unsigned long long lines_now(void)
{
    CliShape shape;
    return EMBED_CALL(cli_document_text.shape, CliDocumentTextCfg, .key = s_key, .shape = &shape) ? shape.lines : 0ULL;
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
    VerbaLinea why = {view_s_error, sizeof(view_s_error), 0ULL};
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

// the C view with `(void)` typed after main, the cursor after it
static void main_typed(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    typed("(void)");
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

// a fold written after the others as `first-last`, `|` between them
static void fold_recorded(const CliFoldEachCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, (out->at > 0ULL) ? "|" : "");
    mmgr_line_decimal(out, args->first, 1u);
    mmgr_line_ch(out, '-');
    mmgr_line_decimal(out, args->last, 1u);
}

void test_redo_restores_the_typing(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    EMBED_CALL(key, CliNameCfg, .name = "redo");
    assert_reads(0ULL, 1ULL, "int main(void)");
}

void test_undo_parts_the_joined_lines(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Delete");
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    TEST_ASSERT_EQUAL_UINT64(5ULL, lines_now());
    assert_reads(0ULL, 1ULL, "int main(void)");
}

void test_delete_removes_the_selection_and_undo_restores_it(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "select-all");
    EMBED_CALL(key, CliNameCfg, .name = "Delete");
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines_now());
    assert_reads(0ULL, 1ULL, "");
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    TEST_ASSERT_EQUAL_UINT64(5ULL, lines_now());
    assert_reads(0ULL, 1ULL, "int main(void)");
}

void test_the_frame_carries_the_head_lines_of_the_regions_the_top_line_is_in_as_sticky_rows(void)
{
    main_view();
    const CliViewFrame *const at_top = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(at_top);
    TEST_ASSERT_EQUAL_UINT(0u, at_top->stickies);
    // scroll the view to `return 0;`, inside the folding range that the brace line opens. The head of that range,
    // `int main`, becomes the sticky line. It comes after the displayed rows, with its text and runs
    CliViewInput scroll = view_key("");
    scroll.type = CLI_VIEW_SCROLL;
    scroll.top = 2ULL;
    input_sent(&scroll);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(2ULL, frame->top);
    TEST_ASSERT_EQUAL_UINT(1u, frame->stickies);
    const CliViewFrameRow *const sticky = &frame->row[frame->count];
    TEST_ASSERT_EQUAL_UINT64(0ULL, sticky->number);
    TEST_ASSERT_EQUAL_UINT64(8ULL, sticky->length);
    TEST_ASSERT_EQUAL_MEMORY("int main", frame->bytes + sticky->text, 8u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg, .key = frame->key,
                                .line = sticky->number, .mirrored = 1) > 0u);
}

void test_nested_regions_pin_each_head_line_outermost_first(void)
{
    static const char s_nested[] = "int main\n{\n    if (x)\n    {\n        return 0;\n    }\n}\n";
    colored_view(s_nested, 3u);
    CliViewInput scroll = view_key("");
    scroll.type = CLI_VIEW_SCROLL;
    scroll.top = 4ULL;
    input_sent(&scroll);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT(2u, frame->stickies);
    TEST_ASSERT_EQUAL_UINT64(0ULL, frame->row[frame->count].number);
    TEST_ASSERT_EQUAL_UINT64(2ULL, frame->row[frame->count + 1u].number);
}

void test_undo_removes_the_wrap(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Home");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Shift+Left", 6u);
    typed("[");
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    assert_reads(0ULL, 1ULL, "int main(void)");
}

void test_a_replace_writes_its_text_over_the_span_as_one_step(void)
{
    fresh(s_text);
    CliViewInput input = view_key("");
    input.type = CLI_VIEW_REPLACE;
    input.from = (CliPosition){0ULL, 4ULL};
    input.to = (CliPosition){0ULL, 8ULL};
    input.text = "start";
    input.length = 5ULL;
    input_sent(&input);
    assert_reads(0ULL, 1ULL, "int start");
    EMBED_CALL(key, CliNameCfg, .name = "undo");
    assert_reads(0ULL, 1ULL, "int main");
}

void test_the_openers_above_a_line_and_the_texts_folds_come_off_the_coloring(void)
{
    main_view();
    unsigned int opener[4];
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(cli_document_key_line.openers, CliDocumentKeyLineCfg, .key = s_key,
                                          .line = 2u, .opener = opener, .max_u32 = 4u));
    TEST_ASSERT_EQUAL_UINT(1u, opener[0]);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_document_key_line.openers, CliDocumentKeyLineCfg, .key = "check:none",
                                          .line = 2u, .opener = opener, .max_u32 = 4u));
    char folds[64];
    VerbaLinea line = mmgr_line_over(folds, sizeof(folds));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = s_key,
                                .each_fold_each = fold_recorded, .context = &line));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE_MESSAGE(cellul.starts(&(CatenaFinitaCfg){.src = folds, .other = "1-", .cap = sizeof(folds)}),
                             folds);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = "check:none",
                                 .each_fold_each = fold_recorded, .context = &line));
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

// the text the document gives asserted to read as the text the context holds
static void text_matches(const CliEachTextLengthCfg *args)
{
    CLI_TEST_ASSERT_TEXT((const char *)args->context, args->text, args->length);
}

// the whole text asserted to read as `required`
static void text_is(const char *required)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = view_edits_s_key,
                                .each = text_matches, .context = (void *)required));
}

// the key `name` sent to the view
static void keyed(const char *name)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_KEY;
    input.name = name;
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = view_edits_s_key, .input = &input,
                                .err_msg = &err_msg));
}

// two edits, the first line's word and the third's, written as one step
static void two_written(void)
{
    const CliEdit edits[2] = {{{0ULL, 0ULL}, {0ULL, 5ULL}, "ALPHA", 5ULL}, {{2ULL, 0ULL}, {2ULL, 5ULL}, "G", 1ULL}};
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = view_edits_s_key, .edit = edits,
                                .count = 2u, .err_msg = &err_msg));
}

// the view tidied as the two switches ask
static void tidied(int trim, int final_newline)
{
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_tidy_table.tidy, CliViewTidyCfg, .key = view_edits_s_key, .trim = trim,
                                .final_newline = final_newline, .err_msg = &err_msg));
}

// the view's text replaced by `text`, `size` bytes
static void replaced(const char *text, unsigned long long size)
{
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_replace_table.replace, CliViewReplaceCfg, .key = view_edits_s_key,
                                .text = text, .length = size, .err_msg = &err_msg));
}

void test_two_edits_are_written_with_the_cursor_at_the_first(void)
{
    two_written();
    text_is("ALPHA\nbeta\nG\n");
    CliPosition cursor;
    CliPosition anchor;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = view_edits_s_key,
                                .cursor = &cursor, .anchor = &anchor));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cursor.col);
}

void test_one_undo_takes_both_back_and_one_redo_brings_both_again(void)
{
    two_written();
    keyed("undo");
    text_is(view_edits_s_text);
    keyed("redo");
    text_is("ALPHA\nbeta\nG\n");
}

void test_an_edit_after_them_is_a_step_of_its_own(void)
{
    two_written();
    const CliEdit edit = {{1ULL, 0ULL}, {1ULL, 4ULL}, "B", 1ULL};
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = view_edits_s_key, .edit = &edit,
                                .count = 1u, .err_msg = &err_msg));
    text_is("ALPHA\nB\nG\n");
    keyed("undo");
    text_is("ALPHA\nbeta\nG\n");
    keyed("undo");
    text_is(view_edits_s_text);
}

void test_a_tidy_with_nothing_to_change_leaves_the_text_and_its_steps(void)
{
    tidied(1, 1);
    text_is(view_edits_s_text);
    keyed("undo");
    text_is(view_edits_s_text);
}

void test_a_replace_reaches_the_texts_end_where_the_last_lines_differ(void)
{
    static const char s_other[] = "alpha\nbeta\nGAMMA";
    replaced(s_other, sizeof(s_other) - 1u);
    text_is(s_other);
}

void test_a_replace_with_the_same_text_changes_nothing(void)
{
    replaced(view_edits_s_text, sizeof(view_edits_s_text) - 1u);
    text_is(view_edits_s_text);
    keyed("undo");
    text_is(view_edits_s_text);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_document[] = {
    "test_a_branch_is_colored_by_a_grammar",
    "test_a_lines_entered_state_reads_back_by_its_number_after_the_walk",
    "test_a_runs_compaction_the_cells_refuse_leaves_every_lines_runs_as_they_were",
    "test_a_runs_roles_say_whether_a_col_is_inside_a_comment",
    "test_a_text_read_complete_names_the_lines_the_page_stores",
    "test_the_names_on_a_texts_lines_come_once_each_the_cursors_own_left_out",
    "test_the_states_of_deep_blocks_hold_through_the_merges_of_the_index",
    NULL};
static const char *const s_fixture_view[] = {
    "test_redo_restores_the_typing",
    "test_undo_parts_the_joined_lines",
    "test_delete_removes_the_selection_and_undo_restores_it",
    "test_the_frame_carries_the_head_lines_of_the_regions_the_top_line_is_in_as_sticky_rows",
    "test_nested_regions_pin_each_head_line_outermost_first",
    "test_undo_removes_the_wrap",
    "test_a_replace_writes_its_text_over_the_span_as_one_step",
    "test_the_openers_above_a_line_and_the_texts_folds_come_off_the_coloring",
    NULL};
static const char *const s_fixture_view_edits[] = {"test_two_edits_are_written_with_the_cursor_at_the_first",
                                                   "test_one_undo_takes_both_back_and_one_redo_brings_both_again",
                                                   "test_an_edit_after_them_is_a_step_of_its_own",
                                                   "test_a_tidy_with_nothing_to_change_leaves_the_text_and_its_steps",
                                                   "test_a_replace_reaches_the_texts_end_where_the_last_lines_differ",
                                                   "test_a_replace_with_the_same_text_changes_nothing",
                                                   NULL};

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
    if (fixture_holds(s_fixture_document))
    {
        document_set_up();
    }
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
    if (fixture_holds(s_fixture_document))
    {
        document_tear_down();
    }
    if (fixture_holds(s_fixture_view))
    {
        view_tear_down();
    }
    if (fixture_holds(s_fixture_view_edits))
    {
        view_edits_tear_down();
    }
}
