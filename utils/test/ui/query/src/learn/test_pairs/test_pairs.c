// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pairs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/compute/learn/pairs.c
//
// Its cases come from the first suite test_query_pairs.
//
// test_query_pairs.c: the pairs' modes. The cases hold the part's name for the vendor's reader, and the modes and their
// targets. The dry carrier's flags come first, as the carrier reads them. The kernel goes before the frame and the
// pairs. The pairs read their words
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/pairs_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void pairs_set_up(void);

static QueryWords s_words;

static char s_out[1024];

static QueryPairsMode s_mode;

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

// the words of the carrier, dry or live
static void transport_words(int dry)
{
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    EMBED_CALL(query_pairs_part_dry_internal.words_add, QueryPairsPartDryCtx, .words = &s_words, .transport = "C",
               .cross = "X", .nvdisasm = "N", .machine = "M", .layout = "L", .faulted = "F", .part = "sm_86",
               .dry = dry);
}

// `words` read as a pairs' mode into s_mode: 1, or 0 where the read refuses them
static int mode_read(const char *const *words, unsigned int count)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(query_pairs_err_msg_internal.read, QueryPairsErrMsgCtx, .words_characters = words, .count = count,
                      .mode_out = &s_mode, .err_msg = &err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    pairs_set_up();
}

void tearDown(void)
{
}

void test_a_parts_name_for_the_vendors_reader(void)
{
    char name[64];
    EMBED_CALL(query_pairs_part_name_internal.part_read, QueryPairsPartNameCtx, .part = "sm_86", .name = name,
               .capacity = EMBED_SIZEOF(name));
    TEST_ASSERT_EQUAL_STRING("SM86", name);
}

void test_a_parts_name_with_a_character_after_it(void)
{
    char name[64];
    EMBED_CALL(query_pairs_part_name_internal.part_read, QueryPairsPartNameCtx, .part = "sm_120a", .name = name,
               .capacity = EMBED_SIZEOF(name));
    TEST_ASSERT_EQUAL_STRING("SM120A", name);
}

void test_the_dry_transports_flags_come_first(void)
{
    transport_words(1);
    TEST_ASSERT_EQUAL_STRING("C --dry --full --faulted F --gated gated.txt --lessons overseer.txt M L --pop C --dry "
                             "--diff-output-against-vendor --faulted F --lessons overseer.txt M L --cross X N SM86 "
                             "airlock.md gated.txt",
                             words_joined(0u, s_out, EMBED_SIZEOF(s_out)));
}

void test_a_live_transport_has_no_dry_flags(void)
{
    transport_words(0);
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = words_joined(0u, s_out, EMBED_SIZEOF(s_out)),
                                .other_pointer = "C --faulted F --gated gated.txt --lessons overseer.txt M L ",
                                .size = 58u));
}

void test_a_live_transports_remaining_words_match_the_dry_ones(void)
{
    char rest[1024];
    transport_words(1);
    (void)words_joined(11u, rest, EMBED_SIZEOF(rest));
    transport_words(0);
    TEST_ASSERT_EQUAL_STRING(rest, words_joined(9u, s_out, EMBED_SIZEOF(s_out)));
}

void test_a_pairs_words_are_read(void)
{
    static const char *const s_pair[6] = {"pair", "--part", "sm_86", "--dry", "--seed", "2"};
    TEST_ASSERT_TRUE(mode_read(s_pair, 6u));
    TEST_ASSERT_EQUAL_STRING("pair", s_mode.mode);
    TEST_ASSERT_EQUAL_STRING("sm_86", s_mode.part);
    TEST_ASSERT_TRUE(s_mode.dry);
    TEST_ASSERT_EQUAL_STRING("2", s_mode.seed);
    TEST_ASSERT_EQUAL_STRING("sass", s_mode.to);
    TEST_ASSERT_EQUAL_UINT(0u, s_mode.word_count);
}

void test_a_curves_words_are_read_with_its_trace(void)
{
    static const char *const s_curve[4] = {"curve", "1006", "--trace", "build/x"};
    TEST_ASSERT_TRUE(mode_read(s_curve, 4u));
    TEST_ASSERT_EQUAL_UINT(1u, s_mode.word_count);
    TEST_ASSERT_EQUAL_STRING("1006", s_mode.words[0]);
    TEST_ASSERT_EQUAL_STRING("build/x", s_mode.trace);
}

void test_a_sticks_rulesets_are_read(void)
{
    static const char *const s_stick[3] = {"stick", "sass.krs", "c.krs"};
    TEST_ASSERT_TRUE(mode_read(s_stick, 3u));
    TEST_ASSERT_EQUAL_UINT(2u, s_mode.word_count);
    TEST_ASSERT_EQUAL_STRING("sass.krs", s_mode.words[0]);
    TEST_ASSERT_EQUAL_STRING("c.krs", s_mode.words[1]);
}

void test_a_frames_words_are_read(void)
{
    static const char *const s_frame[3] = {"frame", "--part", "sm_86"};
    TEST_ASSERT_TRUE(mode_read(s_frame, 3u));
    TEST_ASSERT_EQUAL_STRING("frame", s_mode.mode);
    TEST_ASSERT_EQUAL_UINT(0u, s_mode.word_count);
}

void test_a_dry_fixeds_words_are_read(void)
{
    static const char *const s_fixed[2] = {"fixed", "--dry"};
    TEST_ASSERT_TRUE(mode_read(s_fixed, 2u));
    TEST_ASSERT_EQUAL_STRING("fixed", s_mode.mode);
    TEST_ASSERT_TRUE(s_mode.dry);
    TEST_ASSERT_EQUAL_UINT(0u, s_mode.word_count);
}

void test_a_target_language_other_than_sass_is_refused(void)
{
    static const char *const s_ptx[3] = {"pair", "--to", "ptx"};
    TEST_ASSERT_FALSE(mode_read(s_ptx, 3u));
}

void test_an_unknown_mode_is_refused(void)
{
    static const char *const s_fly[1] = {"fly"};
    TEST_ASSERT_FALSE(mode_read(s_fly, 1u));
}

void test_a_flag_with_no_value_is_refused(void)
{
    static const char *const s_seed[2] = {"pair", "--seed"};
    TEST_ASSERT_FALSE(mode_read(s_seed, 2u));
}

void test_no_words_are_refused(void)
{
    TEST_ASSERT_FALSE(mode_read(EMBED_NULL, 0u));
}

void test_a_trace_folder_past_a_paths_room_is_refused_before_the_run_reads_its_tree(void)
{
    static char s_trace[QUERY_PATH_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_trace, .val = 't', .bytes = QUERY_PATH_MAX_LEN});
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the run refuses before it reads the context, which the case does not give
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(query_loops_context_err_msg_part.pairs_pair, QueryLoopsContextErrMsgPartCfg,
                                         .context = EMBED_NULL, .err_msg = &err_msg, .part = "sm_86", .to = "sass",
                                         .dry = 1, .seed = EMBED_NULL, .trace = s_trace));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING(command_line_message("pairs.trace-too-long"), why);
}

void test_words_past_a_modes_room_are_dropped(void)
{
    static const char *s_many[QUERY_WORDS_MAX + 3u];
    s_many[0] = "curve";
    for (unsigned int at = 1u; at < (QUERY_WORDS_MAX + 3u); at += 1u)
    {
        s_many[at] = "1006";
    }
    TEST_ASSERT_TRUE(mode_read(s_many, QUERY_WORDS_MAX + 3u));
    TEST_ASSERT_EQUAL_UINT(QUERY_WORDS_MAX, s_mode.word_count);
}

// ---- the tools, the files, the host's answers and the modes' run ----
//
// Stand-ins take the programs of the pairs, the run's writer and its runs, and the modes. Each stand-in is a step by a
// name, and the step named in s_refused fails. The tree of the case, its folders, its paths and its words stay the
// tree's own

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

// The step that fails, EMBED_NULL for none. Then the exit codes of the host's compile and of its answers. Then the code
// that a mode answers. Last, the vendor's writer as the tools give it
static const char *s_refused;
static long long s_compile_code;
static long long s_answer_code;
static int s_mode_code;
static const char *s_writer;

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

// the step of a tool is "tool:" and its name. The vendor's writer is s_writer
static int tool_given(const QueryLoopsErrMsgContextCfg *args)
{
    const int writer = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "orior_khw_machine_write", .cap = 64u});
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = args->binary, .src = writer ? s_writer : args->name, .cap = QUERY_PATH_MAX_LEN});
    char step[64];
    VerbaLinea line = {step, EMBED_SIZEOF(step), 0ULL};
    mmgr_line_put(&line, "tool:");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    return !refused(step, args->err_msg);
}

static int nvdisasm_given(const QueryLoopsErrMsgCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "nvdisasm", .cap = QUERY_PATH_MAX_LEN});
    return !refused("nvdisasm", args->err_msg);
}

// the files a run reads, their count and the last of them
static unsigned int s_read_count;
static char s_read_first[QUERY_PATH_MAX_LEN];
static char s_read_last[QUERY_PATH_MAX_LEN];

static int run_read_given(const QueryCountErrMsgCtx *args)
{
    s_read_count = args->count;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_read_first, .src = args->paths_characters[0], .cap = EMBED_SIZEOF(s_read_first)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_read_last, .src = args->paths_characters[args->count - 1u], .cap = EMBED_SIZEOF(s_read_last)});
    return !refused("read", args->err_msg);
}

static int latest_given(const QueryCountNameCtx *args)
{
    static const char s_host[] = "int main(void) { return 0; }\n";
    *args->bytes_u8s = (const unsigned char *)s_host;
    *args->size_pointer = EMBED_SIZEOF(s_host) - 1u;
    return !refused(args->name, EMBED_NULL);
}

// the words of the host's compile, joined by spaces
static char s_compile[2048];

static int ran(const QueryLoopsContextErrMsgNameRunCfg *args)
{
    const int compile = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "host_questions_compile", .cap = 64u});
    if (compile)
    {
        VerbaLinea line = {s_compile, EMBED_SIZEOF(s_compile), 0ULL};
        for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
        {
            mmgr_line_put(&line, (at == 0u) ? "" : " ");
            mmgr_line_put(&line, args->words[at]);
        }
        (void)mmgr_line_finish(&line);
    }
    *args->code = compile ? s_compile_code : s_answer_code;
    return !refused(args->name, args->err_msg);
}

// the program of each role, by its name; the step of the compiler is "cxx"
static int program_given(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "c++", .cap = args->capacity});
    return !refused("cxx", args->err_msg);
}

static const QueryPrograms s_programs = {.program = program_given};

// the mode run: its name and the folder it goes in, with the settings that the context holds as it runs
static char s_mode_folder[QUERY_PATH_MAX_LEN];
static unsigned int s_mode_settings;
static unsigned long long s_seed_read;

static int mode_given(const char *name, const QueryPairsContextErrMsgCtx *args)
{
    called(name);
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_mode_folder, .src = args->folder, .cap = EMBED_SIZEOF(s_mode_folder)});
    s_mode_settings = args->context->settings;
    s_seed_read = 0ULL;
    for (unsigned int at = 0u; at < args->context->settings; at += 1u)
    {
        const QuerySetting *const setting = &args->context->setting[at];
        called(setting->name);
        if (cellul.eq(&(CatenaFinitaCfg){.src = setting->name, .other = "identity.seed", .cap = 64u}))
        {
            for (unsigned int byte = 0u; byte < 8u; byte += 1u)
            {
                // the seed's bytes, the low first
                s_seed_read |= (unsigned long long)((const unsigned char *)setting->blob)[byte] << (8u * byte);
            }
        }
    }
    return s_mode_code;
}

static int text_identity_given(const QueryPairsContextErrMsgCtx *args)
{
    return mode_given("text_identity", args);
}

static int judged_given(const QueryPairsContextErrMsgCtx *args)
{
    return mode_given("judged", args);
}

static int stick_slice_given(const QueryPairsContextErrMsgCtx *args)
{
    return mode_given("stick_slice", args);
}

static const QueryLoopsErrMsgContextNs s_test_tools = {.context_tool = tool_given};
static const QueryLoopsErrMsgNs s_test_nvdisasm = {.nvdisasm = nvdisasm_given};
static const QueryCountErrMsgNs s_test_read = {.run_read = run_read_given};
static const QueryCountNameNs s_test_latest = {.writer_latest = latest_given};
static const QueryLoopsContextErrMsgNameRunNs s_test_runs = {.context_teed = ran, .context_dispatch = ran};
static const QueryPairsContextErrMsgNs s_test_modes = {
    .text_identity = text_identity_given, .judged = judged_given, .stick_slice = stick_slice_given};

// the source compiled here, with the test's steps
#define query_loops_err_msg_context s_test_tools
#define query_loops_err_msg s_test_nvdisasm
#define query_count_err_msg_internal s_test_read
#define query_count_name_internal s_test_latest
#define query_loops_context_err_msg_name_run s_test_runs
#define query_pairs_context_err_msg_internal s_test_modes
#include "includes/compute/learn/pairs.c"
#undef query_loops_err_msg_context
#undef query_loops_err_msg
#undef query_count_err_msg_internal
#undef query_count_name_internal
#undef query_loops_context_err_msg_name_run
#undef query_pairs_context_err_msg_internal

// the tree of the case, its context, and why a call failed
static char s_root[QUERY_PATH_MAX_LEN];
static QueryContext s_context;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void pairs_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_compile_code = 0LL;
    s_answer_code = 0LL;
    s_mode_code = 0;
    s_writer = "orior_khw_machine_write";
    s_read_count = 0u;
    s_compile[0] = '\0';
    s_mode_folder[0] = '\0';
    s_mode_settings = 0u;
    cli_unity_folder("pairs", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = s_root;
    s_context.programs = &s_programs;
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

// the stick and the part's three files beside the bridge, as a mode wants them
static void part_files(const char *part)
{
    static const char *const s_types[3] = {".khw", ".ksc", ".kqr"};
    tree_file(QUERY_PAIRS_STICK "/measuring_stick_nvcc.sass");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char name[QUERY_PATH_MAX_LEN];
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, QUERY_TABLE "/");
        mmgr_line_put(&line, part);
        mmgr_line_put(&line, s_types[at]);
        (void)mmgr_line_finish(&line);
        tree_file(name);
    }
}

// whether the words hold `word`
static int words_hold(const char *word)
{
    for (unsigned int at = 0u; at < s_words.count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_words.word_text[at], .other = word, .cap = QUERY_PATH_MAX_LEN}))
        {
            return 1;
        }
    }
    return 0;
}

void test_the_carriers_words_name_its_tools_and_the_parts_files(void)
{
    char machine[QUERY_PATH_MAX_LEN];
    char layout[QUERY_PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_part_context_dry_internal.tools_words, QueryPairsPartContextDryCtx,
                                .part = "sm_86", .context = &s_context, .dry = 1, .words = &s_words,
                                .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("orior_cubin_run", s_words.word_text[0]);
    TEST_ASSERT_EQUAL_STRING("--dry", s_words.word_text[1]);
    TEST_ASSERT_TRUE(words_hold(in_tree(QUERY_TABLE "/sm_86.khw", machine)));
    TEST_ASSERT_TRUE(words_hold(in_tree(QUERY_NVIDIA "/elf64_nvidia.tsv", layout)));
    TEST_ASSERT_TRUE(words_hold("orior_measuring_stick_query"));
    TEST_ASSERT_TRUE(words_hold("nvdisasm"));
}

void test_the_carriers_words_are_not_given_where_a_tool_is_missing(void)
{
    static const char *const s_steps[3] = {"tool:orior_cubin_run", "tool:orior_measuring_stick_query", "nvdisasm"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        pairs_set_up();
        s_refused = s_steps[at];
        memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
        TEST_ASSERT_FALSE(EMBED_CALL(query_pairs_part_context_dry_internal.tools_words, QueryPairsPartContextDryCtx,
                                     .part = "sm_86", .context = &s_context, .dry = 0, .words = &s_words,
                                     .err_msg = &s_err));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
        TEST_ASSERT_EQUAL_UINT(0u, s_words.count);
    }
}

void test_a_run_reads_the_parts_files_the_faulted_table_the_bridge_the_rulesets_and_the_sticks_manifest(void)
{
    char path[QUERY_PATH_MAX_LEN];
    QueryRun run;
    memor.set(&(MemoriaCfg){.dst = &run, .val = 0, .bytes = EMBED_SIZEOF(run)});
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_part_context_internal.configs, QueryPairsPartContextCtx, .part = "sm_86",
                                .context = &s_context, .err_msg = &s_err, .run_out = &run));
    TEST_ASSERT_EQUAL_UINT(8u, s_read_count);
    TEST_ASSERT_EQUAL_STRING(in_tree(QUERY_TABLE "/sm_86.khw", path), s_read_first);
    TEST_ASSERT_EQUAL_STRING(in_tree(QUERY_PAIRS_STICK "/measuring_stick.tsv", path), s_read_last);
    s_refused = "read";
    TEST_ASSERT_FALSE(EMBED_CALL(query_pairs_part_context_internal.configs, QueryPairsPartContextCtx, .part = "sm_86",
                                 .context = &s_context, .err_msg = &s_err, .run_out = &run));
}

// the host's answers given with the run's questions, compiled under the case's tree: 1, or 0 with why
static int host_answered(const char *out)
{
    static QueryRun s_run;
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
    s_err.at = 0ULL;
    return EMBED_CALL(query_pairs_context_internal.host_answer, QueryPairsContextCtx, .context = &s_context,
                      .err_msg = &s_err, .run = &s_run, .out = out);
}

void test_the_hosts_questions_are_compiled_with_wrapping_and_run_for_its_answers(void)
{
    char expected[2048];
    TEST_ASSERT_EQUAL_INT(1, host_answered(s_root));
    // the program's name as the system ends it, host_questions.exe on Windows
    char program[64];
    EMBED_CALL(query_name_capacity_internal.binary_name, QueryNameCapacityCtx, .name = "host_questions",
               .binary = program, .capacity = EMBED_SIZEOF(program));
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "c++ -std=c++17 -O0 -fwrapv -w -o ");
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, program);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/host_questions.cpp");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_compile);
    TEST_ASSERT_TRUE(called_any(" host_questions.cpp cxx host_questions_compile host_answers.txt"));
    char source[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx,
                                .path = in_tree("host_questions.cpp", source)));
}

void test_the_host_answers_nothing_where_a_step_of_it_fails(void)
{
    s_refused = "host_questions.cpp";
    TEST_ASSERT_EQUAL_INT(0, host_answered(s_root));
    TEST_ASSERT_EQUAL_STRING("the run contains no host_questions.cpp", why_read());
    static const char *const s_steps[3] = {"cxx", "host_questions_compile", "host_answers.txt"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        pairs_set_up();
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(0, host_answered(s_root));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
    }
    pairs_set_up();
    s_compile_code = 1LL;
    TEST_ASSERT_EQUAL_INT(0, host_answered(s_root));
    TEST_ASSERT_EQUAL_STRING("the host questions did not compile", why_read());
    TEST_ASSERT_FALSE(called_any("host_answers.txt"));
    pairs_set_up();
    s_answer_code = 1LL;
    TEST_ASSERT_EQUAL_INT(0, host_answered(s_root));
    TEST_ASSERT_EQUAL_STRING("the host questions did not run", why_read());
}

void test_the_host_answers_nothing_where_its_source_cannot_be_written(void)
{
    char out[QUERY_PATH_MAX_LEN];
    (void)in_tree("no/such/folder", out);
    TEST_ASSERT_EQUAL_INT(0, host_answered(out));
    CLI_TEST_ASSERT_CONTAINS("/no/such/folder/host_questions.cpp could not be written", why_read());
    TEST_ASSERT_FALSE(called_any("cxx"));
}

// a pairs run with `words`, split at each space: the code it answers
static int pairs_of(const char *text)
{
    static char s_text[256];
    static const char *s_split[16];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_text, .src = text, .cap = EMBED_SIZEOF(s_text)});
    unsigned int count = 0u;
    for (char *at = s_text; (at[0] != '\0') && (count < 16u);)
    {
        s_split[count] = at;
        count += 1u;
        while ((at[0] != ' ') && (at[0] != '\0'))
        {
            at += 1;
        }
        if (at[0] == ' ')
        {
            at[0] = '\0';
            at += 1;
        }
    }
    s_err.at = 0ULL;
    return query_pairs_run(&(QueryLoopCfg){.context = &s_context, .words = s_split, .count = count, .err_msg = &s_err});
}

void test_each_mode_runs_with_the_writer_and_the_ruleset_given_and_takes_them_back(void)
{
    part_files("sm_86");
    s_mode_code = 5;
    TEST_ASSERT_EQUAL_INT(5, pairs_of("pair"));
    TEST_ASSERT_TRUE(called_any(" tool:orior_khw_machine_write tool:orior_klq_identity judged identity.writer "
                                "identity.ruleset"));
    TEST_ASSERT_EQUAL_UINT(2u, s_mode_settings);
    TEST_ASSERT_EQUAL_UINT(0u, s_context.settings);
    TEST_ASSERT_EQUAL_STRING(QUERY_PAIRS_FOLDER, s_mode_folder);
    // the writer's fields, each at the start of its room
    TEST_ASSERT_EQUAL_STRING("orior_khw_machine_write", (const char *)s_writer_setting);
    TEST_ASSERT_EQUAL_STRING("sm_86", (const char *)&s_writer_setting[1024]);
    CLI_TEST_ASSERT_CONTAINS("/elf64_nvidia.tsv", (const char *)&s_writer_setting[1088]);
    CLI_TEST_ASSERT_CONTAINS("/mnemonic_nvidia.tsv", (const char *)&s_writer_setting[2112]);
    TEST_ASSERT_EQUAL_STRING("sass.krs", s_ruleset_setting);
    pairs_set_up();
    part_files("sm_86");
    TEST_ASSERT_EQUAL_INT(0, pairs_of("text_identity --trace build/t"));
    TEST_ASSERT_TRUE(called_any(" text_identity"));
    TEST_ASSERT_EQUAL_STRING("build/t", s_mode_folder);
    pairs_set_up();
    part_files("sm_86");
    TEST_ASSERT_EQUAL_INT(0, pairs_of("stick"));
    TEST_ASSERT_TRUE(called_any(" stick_slice"));
}

void test_a_seed_is_given_as_its_eight_bytes(void)
{
    part_files("sm_86");
    TEST_ASSERT_EQUAL_INT(0, pairs_of("pair --seed 258"));
    TEST_ASSERT_EQUAL_UINT(3u, s_mode_settings);
    TEST_ASSERT_EQUAL_UINT64(258ULL, s_seed_read);
    TEST_ASSERT_TRUE(called_any(" judged identity.seed identity.writer identity.ruleset"));
}

void test_a_seed_that_is_no_number_is_refused(void)
{
    part_files("sm_86");
    TEST_ASSERT_EQUAL_INT(-1, pairs_of("pair --seed x"));
    TEST_ASSERT_EQUAL_STRING("the seed x is no number", why_read());
    TEST_ASSERT_EQUAL_INT(-1, pairs_of("pair --seed 12x"));
    TEST_ASSERT_EQUAL_STRING("the seed 12x is no number", why_read());
    TEST_ASSERT_FALSE(called_any("tool:"));
}

void test_a_mode_with_no_stick_or_part_file_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(-1, pairs_of("pair"));
    TEST_ASSERT_EQUAL_STRING("no stick: run imp protocol stick", why_read());
    tree_file(QUERY_PAIRS_STICK "/measuring_stick_nvcc.sass");
    tree_file(QUERY_TABLE "/sm_86.khw");
    tree_file(QUERY_TABLE "/sm_86.ksc");
    TEST_ASSERT_EQUAL_INT(-1, pairs_of("pair"));
    TEST_ASSERT_EQUAL_STRING("no sm_86.kqr beside the bridge: --part names no part the tree contains", why_read());
    TEST_ASSERT_EQUAL_INT(-1, pairs_of("pair --part sm_90"));
    TEST_ASSERT_EQUAL_STRING("no sm_90.khw beside the bridge: --part names no part the tree contains", why_read());
    TEST_ASSERT_FALSE(called_any("tool:"));
}

void test_a_mode_stops_where_its_tools_or_its_work_folder_are_missing(void)
{
    static const char *const s_steps[2] = {"tool:orior_khw_machine_write", "tool:orior_klq_identity"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        pairs_set_up();
        part_files("sm_86");
        s_refused = s_steps[at];
        TEST_ASSERT_EQUAL_INT(-1, pairs_of("pair"));
        TEST_ASSERT_EQUAL_STRING(s_steps[at], why_read() + 3);
        TEST_ASSERT_FALSE(called_any("judged"));
    }
    pairs_set_up();
    part_files("sm_86");
    // a file where the work's folder goes
    tree_file(QUERY_PAIRS_WORK);
    TEST_ASSERT_EQUAL_INT(-1, pairs_of("pair"));
    CLI_TEST_ASSERT_CONTAINS("/" QUERY_PAIRS_WORK " could not be made", why_read());
    TEST_ASSERT_FALSE(called_any("judged"));
}

void test_a_part_past_the_writers_room_is_refused(void)
{
    // a part of 64 characters, which the writer's 64 bytes cannot end
    static const char s_part[] = "sm_0123456789012345678901234567890123456789012345678901234567890";
    part_files(s_part);
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(query_loops_context_err_msg_part.pairs_pair, QueryLoopsContextErrMsgPartCfg,
                                         .context = &s_context, .err_msg = &s_err, .part = s_part, .to = "sass",
                                         .dry = 0, .seed = EMBED_NULL, .trace = EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS(" does not fit the writer's capacity", why_read());
    TEST_ASSERT_FALSE(called_any("tool:orior_klq_identity"));
}

void test_a_pair_writes_in_sass_alone_and_its_words_must_be_read(void)
{
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(query_loops_context_err_msg_part.pairs_pair, QueryLoopsContextErrMsgPartCfg,
                                         .context = &s_context, .err_msg = &s_err, .part = "sm_86", .to = "ptx",
                                         .dry = 0, .seed = EMBED_NULL, .trace = EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("orior_klq_identity writes forms in sass alone, and --to names ptx", why_read());
    TEST_ASSERT_EQUAL_INT(-1, pairs_of("fly"));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}
