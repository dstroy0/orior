// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pairs_judged.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/pairs_judged.c
//
// Its cases come from the first suite test_query_pairs.
//
// test_query_pairs.c: the pairs' modes. The cases hold the part's name for the vendor's reader, and the modes and their
// targets. The dry carrier's flags come first, as the carrier reads them. The kernel goes before the frame and the
// pairs. The pairs read their words
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/compute/learn/pairs_internal.h"
#include "includes/file_defs/kernel_blob/kernel_blob.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void judged_set_up(void);

static QueryWords s_words;

static char s_out[1024];

// the words joined by spaces from `from` into `out`, `capacity` bytes
static const char *words_joined(unsigned int from, char *out, unsigned long long capacity)
{
    VerbaLinea line = {out, capacity, 0ULL};
    for (unsigned int at = from; at < s_words.count; at += 1u)
    {
        mmgr_line_put(&line, (at > from) ? " " : "");
        mmgr_line_put(&line, s_words.word_text[at]);
    }
    (void)mmgr_line_finish(&line);
    return out;
}

// the targets of `mode` over part sm_86 in the tree T, with `words` given, joined by spaces
static const char *targets_of(const char *mode, const char *const *words, unsigned int count)
{
    QueryContext context;
    memor.set(&(MemoriaCfg){.dst = &context, .val = 0, .bytes = EMBED_SIZEOF(context)});
    context.root = "T";
    QueryPairsMode read;
    memor.set(&(MemoriaCfg){.dst = &read, .val = 0, .bytes = EMBED_SIZEOF(read)});
    read.mode = mode;
    read.part = "sm_86";
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        read.words[at] = words[at];
    }
    read.word_count = count;
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    EMBED_CALL(query_pairs_words_internal.targets, QueryPairsWordsCtx, .context_read = &context, .mode = &read,
               .words = &s_words);
    return words_joined(0u, s_out, EMBED_SIZEOF(s_out));
}

void setUp(void)
{
    cli_unity_begun();
    judged_set_up();
}

void tearDown(void)
{
}

void test_the_queues_target_is_the_stick(void)
{
    TEST_ASSERT_EQUAL_STRING("T/build/measuring_stick/measuring_stick.tsv", targets_of("queue", EMBED_NULL, 0u));
}

void test_the_pairs_targets_are_the_bridge_and_the_machine_file(void)
{
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/Lstar.klq T/" QUERY_TABLE "/sm_86.khw",
                             targets_of("pair", EMBED_NULL, 0u));
}

void test_targets_use_forward_slashes_on_every_platform(void)
{
    TEST_ASSERT_NULL(
        cellul.chr(&(CatenaFinitaCfg){.src = targets_of("pair", EMBED_NULL, 0u), .cap = POOL_BYTES, .byte = '\\'}));
}

void test_the_stalls_target_is_the_machine_file(void)
{
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.khw", targets_of("stall", EMBED_NULL, 0u));
}

void test_the_costs_targets(void)
{
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.kdm T/" QUERY_TABLE "/sm_86.khw",
                             targets_of("cost", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.kdm T/" QUERY_TABLE "/sm_86.khw",
                             targets_of("writings", EMBED_NULL, 0u));
}

void test_the_curves_targets_are_its_own_words(void)
{
    static const char *const s_curve[2] = {"1006", "1007"};
    TEST_ASSERT_EQUAL_STRING("1006 1007", targets_of("curve", s_curve, 2u));
}

void test_the_register_frame_and_fixed_modes_have_no_targets(void)
{
    TEST_ASSERT_EQUAL_STRING("", targets_of("register", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", targets_of("frame", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", targets_of("fixed", EMBED_NULL, 0u));
}

void test_the_kernels_words(void)
{
    static QueryFiles s_files;
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = "T", .part = "sm_86", .files = &s_files);
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    EMBED_CALL(query_pairs_part_internal.kernel_words, QueryPairsPartCtx, .words = &s_words, .part = "sm_86",
               .files = &s_files);
    TEST_ASSERT_EQUAL_UINT(6u, s_words.count);
    TEST_ASSERT_EQUAL_STRING("sm_86", s_words.word_text[0]);
    CLI_TEST_ASSERT_CONTAINS("/table/sm_86.khw", s_words.word_text[1]);
    CLI_TEST_ASSERT_CONTAINS("/nvidia/elf64_nvidia.tsv", s_words.word_text[2]);
    CLI_TEST_ASSERT_CONTAINS("/nvidia/mnemonic_nvidia.tsv", s_words.word_text[3]);
    // the name of the blob that the vendor's writer appends the kernel as, which the frame reads (kernel_blob.h)
    TEST_ASSERT_EQUAL_STRING(KERNEL_BLOB_NAME, s_words.word_text[4]);
    TEST_ASSERT_EQUAL_STRING("kernel", s_words.word_text[5]);
}

void test_the_kernel_is_transferred_before_the_frame_the_fixed_and_the_pairs(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "frame"));
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "fixed"));
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "writings"));
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "pair"));
}

void test_the_kernel_is_not_transferred_before_the_register_mode(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "register"));
}

// ---- the judged modes' run and the stick's slicing ----
//
// Stand-ins take the run, its tools, its writer and its programs, and the files it reads and carries. They also take
// the carrier's words, the identity and the host's answers. Each stand-in is a step by a name, and the step named in
// s_refused fails. The tree of the case, its folders, its paths and its words stay the tree's own

// the steps taken, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `word` is among the steps taken
static int called_any(const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){.src = s_calls,
                                          .cap = EMBED_SIZEOF(s_calls),
                                          .other = word,
                                          .other_cap = CLI_UNITY_LENGTH(word) + 1u}) != EMBED_NULL;
}

// The step that fails, EMBED_NULL for none. Then the step that ends with a code and that code. Last, whether the tree
// has a crystal
static const char *s_refused;
static const char *s_coded;
static long long s_code;
static int s_crystal;
// the words of the last identity run and of the last run of the vendor's writer or the decoder, joined by spaces
static char s_identity_words[4096];
static char s_teed_words[4096];

// the step `step` taken: whether it fails, with why into `err_msg` where the caller gives one
static int refused(const char *step, VerbaLinea *err_msg)
{
    called(step);
    const int fails =
        (s_refused != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_refused, .cap = 64u});
    if (fails && (err_msg != EMBED_NULL))
    {
        mmgr_line_put(err_msg, "no ");
        mmgr_line_put(err_msg, step);
    }
    return fails;
}

// the code that the step `step` ends with
static long long code_of(const char *step)
{
    return ((s_coded != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_coded, .cap = 64u}))
               ? s_code
               : 0LL;
}

// `count` words into `out` with a space between each. Where `count` is 0, the words up to an EMBED_NULL
static void joined(const char *const *words, unsigned int count, char *out, unsigned long long capacity)
{
    VerbaLinea line = {out, capacity, 0ULL};
    for (unsigned int at = 0u; (count != 0u) ? (at < count) : (words[at] != EMBED_NULL); at += 1u)
    {
        mmgr_line_put(&line, (at == 0u) ? "" : " ");
        mmgr_line_put(&line, words[at]);
    }
    (void)mmgr_line_finish(&line);
}

static int start_given(const QueryLoopsContextRunCfg *args)
{
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = args->run_out->writer.qry, .src = "runs/pairs.qry", .cap = QUERY_PATH_MAX_LEN});
    return !refused("start", args->err_msg);
}

static int end_given(const QueryLoopsContextRunCfg *args)
{
    return !refused("end", args->err_msg);
}

// the step of a tool is "tool:" and its name, apart from the run of the same name
static int tool_given(const QueryLoopsErrMsgContextCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->binary, .src = args->name, .cap = QUERY_PATH_MAX_LEN});
    char step[64];
    VerbaLinea line = {step, EMBED_SIZEOF(step), 0ULL};
    mmgr_line_put(&line, "tool:");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    return !refused(step, args->err_msg);
}

// A run of the vendor's writer or the decoder. The writer's step is its last word: "kernel", "krs" or "writings". The
// decoder's step is "decoder"
static int teed(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    joined(args->words, 0u, s_teed_words, EMBED_SIZEOF(s_teed_words));
    unsigned int last = 0u;
    while (args->words[last + 1u] != EMBED_NULL)
    {
        last += 1u;
    }
    const int decoder = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "orior_klq_decoder", .cap = 64u});
    const char *const step = decoder ? "decoder" : args->words[last];
    *args->code = code_of(step);
    return !refused(step, args->err_msg);
}

static int crystal_given(const QueryCapacityRootCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->program, .src = "crystal", .cap = args->capacity});
    return s_crystal;
}

static int relay_given(const QueryCountFolderCtx *args)
{
    called((args->crystal != EMBED_NULL) ? "with-crystal" : "no-crystal");
    return !refused("relay", args->err_msg);
}

static int latest_given(const QueryCountNameCtx *args)
{
    static const unsigned char s_blob[1] = {'x'};
    *args->bytes_u8s = s_blob;
    *args->size_pointer = 1ULL;
    return !refused(args->name, EMBED_NULL);
}

static int configs_given(const QueryPairsPartContextCtx *args)
{
    return !refused("configs", args->err_msg);
}

static int kdm_given(const QueryCountErrMsgCtx *args)
{
    return !refused("kdm", args->err_msg);
}

static int tools_given(const QueryPairsPartContextDryCtx *args)
{
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = args->words,
               .word_text = args->dry ? "DRY" : "CARRIER");
    return !refused("tools", args->err_msg);
}

// a run of the identity: its step is its first word
static int identity_given(const QueryPairsContextErrMsgRunCtx *args)
{
    joined(args->words_characters, args->count, s_identity_words, EMBED_SIZEOF(s_identity_words));
    *args->code = code_of(args->words_characters[0]);
    return !refused(args->words_characters[0], args->err_msg);
}

static int host_given(const QueryPairsContextCtx *args)
{
    return !refused("host", args->err_msg);
}

static const QueryLoopsContextRunNs s_test_run = {.context_start = start_given, .context_end = end_given};
static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = teed, .context_dispatch = teed};
static const QueryCapacityRootNs s_test_crystal = {.crystal = crystal_given};
static const QueryCountFolderNs s_test_relay = {.run_output_relay = relay_given};
static const QueryCountNameNs s_test_latest = {.writer_latest = latest_given};
static const QueryPairsPartContextNs s_test_configs = {.configs = configs_given};
static const QueryCountErrMsgNs s_test_kdm = {.run_read = kdm_given};
static const QueryPairsPartContextDryNs s_test_tools_words = {.tools_words = tools_given};
static const QueryPairsContextErrMsgRunNs s_test_identity = {.identity_run = identity_given};
static const QueryPairsContextNs s_test_host = {.host_answer = host_given};

// the source compiled here, with the test's steps
#define query_loops_context_run s_test_run
#define query_loops_err_msg_context s_test_tools
#define query_loops_context_err_msg_name_run s_test_runs
#define query_capacity_root_internal s_test_crystal
#define query_count_folder_internal s_test_relay
#define query_count_name_internal s_test_latest
#define query_pairs_part_context_internal s_test_configs
#define query_count_err_msg_internal s_test_kdm
#define query_pairs_part_context_dry_internal s_test_tools_words
#define query_pairs_context_err_msg_run_internal s_test_identity
#define query_pairs_context_internal s_test_host
#include "includes/compute/learn/pairs_judged.c"
#undef query_loops_context_run
#undef query_loops_err_msg_context
#undef query_loops_context_err_msg_name_run
#undef query_capacity_root_internal
#undef query_count_folder_internal
#undef query_count_name_internal
#undef query_pairs_part_context_internal
#undef query_count_err_msg_internal
#undef query_pairs_part_context_dry_internal
#undef query_pairs_context_err_msg_run_internal
#undef query_pairs_context_internal

// the tree of the case, its context, the mode, and why a call failed
static char s_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static QueryPairsMode s_mode;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void judged_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_coded = EMBED_NULL;
    s_code = 0LL;
    s_crystal = 1;
    s_identity_words[0] = '\0';
    s_teed_words[0] = '\0';
    cli_unity_folder("pairs_judged", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_root;
    memor.set(&(MemoriaCfg){.dst = &s_mode, .val = 0, .bytes = EMBED_SIZEOF(s_mode)});
    s_mode.part = "sm_86";
    s_mode.to = "sass";
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

// `relative` under the case's tree into `path`
static const char *in_tree(const char *relative, char *path)
{
    VerbaLinea line = {path, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
    return path;
}

// the file `relative` of the case's tree written, its folder made
static void tree_file(const char *relative)
{
    char path[QUERY_PATH_MAX_LEN];
    char folder[QUERY_PATH_MAX_LEN];
    (void)in_tree(relative, path);
    TEST_ASSERT_TRUE(EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = "x", .size = 1ULL));
}

// the stick sliced: the code it answers
static int sliced(void)
{
    s_mode.mode = "stick";
    s_err.at = 0ULL;
    return EMBED_CALL(query_stick_slice, QueryPairsContextErrMsgCtx, .context = &s_context, .err_msg = &s_err,
                      .folder = "build/engine/qry", .identity = "identity", .mode = &s_mode);
}

// the judged mode `mode` run: the code it answers
static int judged(const char *mode)
{
    s_mode.mode = mode;
    s_err.at = 0ULL;
    return EMBED_CALL(query_judged, QueryPairsContextErrMsgCtx, .context = &s_context, .err_msg = &s_err,
                      .folder = "build/engine/qry", .identity = "identity", .mode = &s_mode);
}

// the words that a judged mode's identity gets: the mode, the engine's folder, the answers, the part's costs and the
// mode's folder, then `rest`
static const char *identity_words_of(const char *mode, const char *rest)
{
    static char s_expected[4096];
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {s_expected, EMBED_SIZEOF(s_expected), 0ULL};
    mmgr_line_put(&line, mode);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_STICK "/engine", path));
    mmgr_line_put(&line, " host_answers.txt ");
    mmgr_line_put(&line, in_tree(QUERY_TABLE "/sm_86.ksc", path));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_WORK, path));
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, mode);
    mmgr_line_put(&line, rest);
    (void)mmgr_line_finish(&line);
    return s_expected;
}

void test_a_judged_mode_runs_the_identity_over_its_folders_and_the_carriers_words(void)
{
    TEST_ASSERT_EQUAL_INT(0, judged("register"));
    TEST_ASSERT_EQUAL_STRING(identity_words_of("register", " -- CARRIER"), s_identity_words);
    TEST_ASSERT_TRUE(called_any(" start tool:orior_khw_machine_write with-crystal relay host_answers.txt configs tools "
                                "register end"));
    char out[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx,
                                .path = in_tree(QUERY_PAIRS_WORK "/register", out)));
}

void test_a_judged_mode_in_a_tree_with_no_crystal_carries_none(void)
{
    s_crystal = 0;
    TEST_ASSERT_EQUAL_INT(0, judged("register"));
    TEST_ASSERT_TRUE(called_any(" no-crystal relay"));
}

void test_the_frame_and_the_fixed_take_the_kernel_and_need_no_host_answers(void)
{
    static const char *const s_modes[2] = {"frame", "fixed"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        judged_set_up();
        TEST_ASSERT_EQUAL_INT(0, judged(s_modes[at]));
        TEST_ASSERT_TRUE(called_any(" tool:orior_khw_machine_write kernel with-crystal relay configs tools"));
        TEST_ASSERT_FALSE(called_any("host_answers.txt"));
        CLI_TEST_ASSERT_CONTAINS("orior_khw_machine_write sm_86 ", s_teed_words);
        CLI_TEST_ASSERT_CONTAINS(" " KERNEL_BLOB_NAME " kernel", s_teed_words);
    }
}

void test_a_kernel_the_writer_does_not_pass_stops_the_mode(void)
{
    s_refused = "kernel";
    TEST_ASSERT_EQUAL_INT(-1, judged("frame"));
    TEST_ASSERT_EQUAL_STRING("no kernel", why_read());
    TEST_ASSERT_FALSE(called_any("relay"));
    TEST_ASSERT_TRUE(called_any(" end"));
    judged_set_up();
    s_coded = "kernel";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, judged("frame"));
    TEST_ASSERT_EQUAL_STRING("the vendor's writer passed the run no kernel", why_read());
    judged_set_up();
    s_refused = "tool:orior_khw_machine_write";
    TEST_ASSERT_EQUAL_INT(-1, judged("frame"));
    TEST_ASSERT_FALSE(called_any(" kernel"));
}

void test_a_judged_mode_stops_where_its_folder_or_run_is_not_made(void)
{
    // a file where the mode's folder goes
    tree_file(QUERY_PAIRS_WORK "/register");
    TEST_ASSERT_EQUAL_INT(-1, judged("register"));
    CLI_TEST_ASSERT_CONTAINS("/" QUERY_PAIRS_WORK "/register could not be made", why_read());
    TEST_ASSERT_FALSE(called_any("start"));
    judged_set_up();
    s_refused = "start";
    TEST_ASSERT_EQUAL_INT(-1, judged("register"));
    TEST_ASSERT_FALSE(called_any("tool:"));
}

void test_a_judged_mode_stops_where_a_step_of_its_reading_fails(void)
{
    static const char *const s_steps[5] = {"relay", "configs", "tools", "register", "end"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        judged_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, judged("register"));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
        TEST_ASSERT_TRUE(called_any(" end"));
    }
    judged_set_up();
    s_refused = "host_answers.txt";
    TEST_ASSERT_EQUAL_INT(-1, judged("register"));
    TEST_ASSERT_EQUAL_STRING("no host answers: run imp protocol pairs stick first", why_read());
    TEST_ASSERT_FALSE(called_any("configs"));
}

void test_a_cost_and_the_writings_place_the_forms_and_hand_them_to_the_identity(void)
{
    TEST_ASSERT_EQUAL_INT(0, judged("cost"));
    TEST_ASSERT_TRUE(called_any(" configs kdm krs tools cost end"));
    CLI_TEST_ASSERT_CONTAINS(" krs_forms.bin krs", s_teed_words);
    char kdm[QUERY_PATH_MAX_LEN];
    char khw[QUERY_PATH_MAX_LEN];
    char rest[3 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {rest, EMBED_SIZEOF(rest), 0ULL};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_TABLE "/sm_86.kdm", kdm));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_TABLE "/sm_86.khw", khw));
    mmgr_line_put(&line, " krs_forms.bin -- CARRIER");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(identity_words_of("cost", rest), s_identity_words);
    judged_set_up();
    s_mode.dry = 1;
    TEST_ASSERT_EQUAL_INT(0, judged("writings"));
    TEST_ASSERT_TRUE(called_any(" tool:orior_khw_machine_write kernel with-crystal relay host_answers.txt configs kdm "
                                "writings tools writings end"));
    CLI_TEST_ASSERT_CONTAINS(" writings_forms.bin -- DRY", s_identity_words);
}

void test_forms_the_writer_does_not_place_stop_the_mode(void)
{
    s_refused = "kdm";
    TEST_ASSERT_EQUAL_INT(-1, judged("cost"));
    TEST_ASSERT_FALSE(called_any(" krs"));
    judged_set_up();
    s_refused = "krs";
    TEST_ASSERT_EQUAL_INT(-1, judged("cost"));
    TEST_ASSERT_EQUAL_STRING("no krs", why_read());
    TEST_ASSERT_FALSE(called_any("tools"));
    judged_set_up();
    s_coded = "krs";
    s_code = 1LL;
    TEST_ASSERT_EQUAL_INT(-1, judged("cost"));
    TEST_ASSERT_EQUAL_STRING("the vendor's writer placed no forms", why_read());
}

void test_an_identity_that_does_not_end_clean_ends_the_run_with_one(void)
{
    s_coded = "register";
    s_code = 4LL;
    TEST_ASSERT_EQUAL_INT(1, judged("register"));
    TEST_ASSERT_TRUE(called_any(" register end"));
    judged_set_up();
    s_coded = "register";
    s_code = 4LL;
    s_refused = "end";
    TEST_ASSERT_EQUAL_INT(-1, judged("register"));
}

void test_a_pairs_log_goes_through_the_decoder_into_the_bridge(void)
{
    s_coded = "decoder";
    s_code = 6LL;
    TEST_ASSERT_EQUAL_INT(6, judged("pair"));
    TEST_ASSERT_TRUE(called_any(" pair log tool:orior_klq_decoder decoder end"));
    char engine[QUERY_PATH_MAX_LEN];
    char klq[QUERY_PATH_MAX_LEN];
    char expected[3 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "orior_klq_decoder runs/pairs.qry ");
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_STICK "/engine", engine));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_TABLE "/Lstar.klq", klq));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_teed_words);
    judged_set_up();
    s_refused = "tool:orior_klq_decoder";
    TEST_ASSERT_EQUAL_INT(-1, judged("pair"));
    TEST_ASSERT_FALSE(called_any(" decoder"));
    judged_set_up();
    s_refused = "log";
    TEST_ASSERT_EQUAL_INT(0, judged("pair"));
    TEST_ASSERT_FALSE(called_any("decoder"));
}

void test_the_stick_is_sliced_answered_read_and_permuted(void)
{
    TEST_ASSERT_EQUAL_INT(0, sliced());
    TEST_ASSERT_TRUE(called_any(" start configs slice host read permute end"));
    TEST_ASSERT_FALSE(called_any("known"));
    char work[QUERY_PATH_MAX_LEN];
    char klq[QUERY_PATH_MAX_LEN];
    char expected[3 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "permute ");
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_STICK "/measuring_stick_nvcc.sass", klq));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_STICK "/measuring_stick.tsv", klq));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_WORK, work));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_identity_words);
}

void test_the_sticks_read_takes_the_sass_ruleset_or_the_given_ones(void)
{
    char work[QUERY_PATH_MAX_LEN];
    char klq[QUERY_PATH_MAX_LEN];
    char expected[3 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "read ");
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_WORK, work));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_TABLE "/Lstar.klq", klq));
    const embed_word head = line.at;
    mmgr_line_put(&line, " sass.krs");
    (void)mmgr_line_finish(&line);
    s_coded = "read";
    s_code = 2LL;
    TEST_ASSERT_EQUAL_INT(1, sliced());
    TEST_ASSERT_EQUAL_STRING(expected, s_identity_words);
    TEST_ASSERT_FALSE(called_any("permute"));
    judged_set_up();
    s_mode.words[0] = "a.krs";
    s_mode.words[1] = "b.krs";
    s_mode.word_count = 2u;
    s_coded = "read";
    s_code = 2LL;
    TEST_ASSERT_EQUAL_INT(1, sliced());
    line.at = head;
    mmgr_line_put(&line, " a.krs b.krs");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_identity_words);
}

void test_a_step_of_the_stick_that_does_not_end_clean_ends_it_with_one(void)
{
    static const char *const s_steps[2] = {"slice", "permute"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        judged_set_up();
        s_coded = s_steps[at];
        s_code = 3LL;
        TEST_ASSERT_EQUAL_INT(1, sliced());
        TEST_ASSERT_TRUE(called_any(" end"));
    }
    TEST_ASSERT_TRUE(called_any(" read permute end"));
    judged_set_up();
    s_coded = "slice";
    s_code = 3LL;
    TEST_ASSERT_EQUAL_INT(1, sliced());
    TEST_ASSERT_FALSE(called_any("host"));
}

void test_a_step_of_the_stick_that_fails_stops_it(void)
{
    static const char *const s_steps[7] = {"start", "configs", "slice", "host", "read", "permute", "end"};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        judged_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, sliced());
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
    }
}

// the engine's folder of the stick, with a file of no dot, a folder whose name ends `.dis`, and a file of another kind
static void engine_written(void)
{
    tree_file(QUERY_PAIRS_STICK "/engine/notes");
    tree_file(QUERY_PAIRS_STICK "/engine/kernels.dis/a");
    tree_file(QUERY_PAIRS_STICK "/engine/a.txt");
}

void test_an_engine_with_no_read_back_listing_is_not_known_or_broken(void)
{
    engine_written();
    TEST_ASSERT_EQUAL_INT(0, sliced());
    TEST_ASSERT_FALSE(called_any("known"));
}

void test_an_engines_read_back_listing_is_known_then_broken_over_the_read_rulesets(void)
{
    engine_written();
    tree_file(QUERY_PAIRS_STICK "/engine/k.dis");
    s_coded = "broken";
    s_code = 7LL;
    TEST_ASSERT_EQUAL_INT(7, sliced());
    TEST_ASSERT_TRUE(called_any(" permute known broken end"));
    char path[QUERY_PATH_MAX_LEN];
    char expected[5 * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "broken ");
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_STICK "/measuring_stick_nvcc.sass", path));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_STICK "/measuring_stick.tsv", path));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_WORK, path));
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, in_tree(QUERY_PAIRS_STICK "/engine", path));
    mmgr_line_put(&line, " -- sass.krs");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_identity_words);
}

void test_a_known_listing_that_fails_or_does_not_end_clean_breaks_nothing(void)
{
    engine_written();
    tree_file(QUERY_PAIRS_STICK "/engine/k.dis");
    s_coded = "known";
    s_code = 5LL;
    TEST_ASSERT_EQUAL_INT(1, sliced());
    TEST_ASSERT_FALSE(called_any("broken"));
    judged_set_up();
    engine_written();
    tree_file(QUERY_PAIRS_STICK "/engine/k.dis");
    s_refused = "known";
    TEST_ASSERT_EQUAL_INT(-1, sliced());
    TEST_ASSERT_FALSE(called_any("broken"));
    judged_set_up();
    engine_written();
    tree_file(QUERY_PAIRS_STICK "/engine/k.dis");
    s_refused = "broken";
    TEST_ASSERT_EQUAL_INT(-1, sliced());
}
