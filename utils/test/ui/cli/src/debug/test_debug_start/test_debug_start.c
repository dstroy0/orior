// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_start.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_session.c
#include "includes/base/pool/pool.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/builds/compile_db.h"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/tests/cargo_tests.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether a test's id is a Rust test, and whether its program builds
static int s_rust;
static int s_cargo_builds;
// the program that the compile database gives a C file, EMBED_NULL for none, and the compiler that builds it
static const char *s_db_program;
static const char *s_db_compiler;
// What the call asked the adapter search, and whether it finds one. The spec that it gives, read from s_spec_text
static char s_asked[64];
static int s_adapter_found;
static const char *s_spec_text;
static Json s_spec;
static unsigned int s_spec_root;
// whether each build succeeds, and whether the language's build builds a program or runs the file
static int s_build_ok;
static int s_builds_program;
// the Python that the tests run, EMBED_NULL for none
static const char *s_python;
// whether the pool is full as the plan begins
static int s_pool_full;

// `text` copied into `out`, which has room for PATH_MAX_LEN
static void put(char *out, const char *text)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = out, .src = text, .cap = PATH_MAX_LEN});
}

static int is_rust_given(const CliCargoTestsIdCfg *args)
{
    (void)args;
    return s_rust;
}

static int binary_given(const CliCargoTestsIdCfg *args)
{
    if (!s_cargo_builds)
    {
        mmgr_line_put(args->err_msg, "cargo failed");
        return 0;
    }
    put(args->program, "/r/target/debug/deps/t-1");
    put(args->full, "t::one");
    put(args->package, "/r/crate");
    return 1;
}

static int program_get_given(const CliCompileDbRootFileCfg *args)
{
    if (s_db_program == EMBED_NULL)
    {
        return 0;
    }
    put(args->program->program, s_db_program);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->program->compiler, .src = s_db_compiler, .cap = NAME_MAX_LEN});
    return 1;
}

static int adapter_given(const CliDebugErrMsgCtx *args)
{
    VerbaLinea asked = {s_asked, EMBED_SIZEOF(s_asked), 0ULL};
    mmgr_line_put(&asked, args->language);
    mmgr_line_ch(&asked, '/');
    mmgr_line_put(&asked, args->ahead);
    (void)mmgr_line_finish(&asked);
    if (!s_adapter_found)
    {
        mmgr_line_put(args->err_msg, "no debugger");
        return 0;
    }
    *args->spec = EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = args->json_out, .from = &s_spec,
                             .node = s_spec_root);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->tool, .src = "LLVM", .cap = NAME_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->tool_id, .src = "llvm", .cap = NAME_MAX_LEN});
    put(args->program, "/usr/bin/lldb-dap");
    return 1;
}

static int build_program_given(const CliDebugErrMsgProgramCtx *args)
{
    if (!s_build_ok)
    {
        mmgr_line_put(args->err_msg, "the build failed");
        return 0;
    }
    put(args->program, args->made->program);
    return 1;
}

static int build_given(const CliDebugErrMsgLanguageCtx *args)
{
    if (!s_build_ok)
    {
        mmgr_line_put(args->err_msg, "the build failed");
        return 0;
    }
    *args->built = s_builds_program;
    put(args->program, "/r/built");
    return 1;
}

static int python_given(const CliTestRunsCfg *args)
{
    if (s_python == EMBED_NULL)
    {
        return 0;
    }
    put(args->python, s_python);
    return 1;
}

static void full_given(const JupyterRootCtx *args)
{
    VerbaLinea line = {args->joined, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->relative);
    (void)mmgr_line_finish(&line);
}

static const CliCargoTestsIdNs s_test_cargo = {.cargo_is_rust = is_rust_given, .cargo_binary = binary_given};
static const CliCompileDbRootFileNs s_test_db = {.program_get = program_get_given};
static const CliTestRunsNs s_test_python = {.test_python = python_given};
static const RootNs s_test_root = {.full = full_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static int(cli_debug_adapter)(const CliDebugErrMsgCtx *args);
static int(cli_debug_build_program)(const CliDebugErrMsgProgramCtx *args);
static int(cli_debug_build)(const CliDebugErrMsgLanguageCtx *args);

// the source compiled here, with the test's Rust tests, compile database, adapter, builds, Python and root
#define cli_cargo_tests_id s_test_cargo
#define cli_compile_db_root_file s_test_db
#define cli_test_runs s_test_python
#define root_internal s_test_root
#define cli_debug_adapter(args_) cli_debug_adapter_source(args_)
#define cli_debug_build_program(args_) cli_debug_build_program_source(args_)
#define cli_debug_build(args_) cli_debug_build_source(args_)
#include "ui/cli/src/debug/debug_session.c"
#include "ui/cli/src/debug/debug_session_launch.c"
#include "ui/cli/src/debug/debug_session_processes.c"
#include "ui/cli/src/debug/debug_session_requests.c"
#undef cli_debug_adapter
#undef cli_debug_build_program
#undef cli_debug_build
#undef cli_cargo_tests_id
#undef cli_compile_db_root_file
#undef cli_test_runs
#undef root_internal

static int cli_debug_adapter(const CliDebugErrMsgCtx *args)
{
    return adapter_given(args);
}

static int cli_debug_build_program(const CliDebugErrMsgProgramCtx *args)
{
    return build_program_given(args);
}

static int cli_debug_build(const CliDebugErrMsgLanguageCtx *args)
{
    return build_given(args);
}

// The place that the plan stores the session's start in, and the plan. Also what a plan says of why it failed, and the
// arguments that it made, written
static CliDebugSession *s_place;
static CliDebugPlan s_plan;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};
static char s_arguments[2048];

static const char s_spec_full[] = "{\"program\":\"lldb-dap\",\"launch\":{\"program\":\"{program}\",\"cwd\":\"{root}\","
                                  "\"file\":\"{path}\"},\"attach\":{\"pid\":\"{pid}\",\"cwd\":\"{root}\"}}";

// the plan of the start `start`, with the options `options`, both JSON: what it answers. Its arguments go into
// s_arguments, written from the stored start
static int planned(const char *start, const char *options)
{
    // the spec of the adapter that the search gives, read anew for the case
    g_platform_guard->buf_release(s_spec.node, mmgr_owner_of_buf(platform_pool_series(), s_spec.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &s_spec,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    s_spec_root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &s_spec,
                             .text = s_spec_text, .size = CLI_UNITY_LENGTH(s_spec_text), .nodes_more = 0u,
                             .text_more = 0ULL, .err_msg = &s_err, .owner = g_checks_owner);
    TEST_ASSERT_NOT_EQUAL_UINT(JSON_NONE, s_spec_root);
    static char text[1u << 17u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "{\"start\":");
    mmgr_line_put(&line, start);
    mmgr_line_put(&line, ",\"options\":");
    mmgr_line_put(&line, options);
    mmgr_line_ch(&line, '}');
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    unsigned int root = 0u;
    const Json *const json = cli_unity_parsed(text, line.at, &root);
    TEST_ASSERT_NOT_EQUAL_UINT(JSON_NONE, root);
    if (s_pool_full)
    {
        cli_unity_pool_filled(g_debug_owner);
    }
    const int made = EMBED_CALL(cli_debug_plan, CliDebugStartCfg, .place = s_place, .root = "/r", .json = json,
                                .start = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                    .object = root, .name = "start"),
                                .options = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                      .json_read = json, .object = root, .name = "options"),
                                .plan = &s_plan, .err_msg = &s_err);
    s_arguments[0] = '\0';
    Json stored;
    if (made &&
        EMBED_CALL(json_tree_stored.json_pinned, JsonTreeStoredCfg, .stored_read = &s_place->start, .json = &stored))
    {
        VerbaLinea written = {s_arguments, EMBED_SIZEOF(s_arguments), 0ULL};
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &stored, .node = s_plan.arguments,
                   .out = &written, .indent = 0u, .sorted = 1);
        (void)mmgr_line_finish(&written);
        g_platform_guard->buf_release(stored.node, g_debug_owner);
    }
    return made;
}

// the text of why the plan failed, ended
static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// whether the arguments made hold `part`
static int arguments_hold(const char *part)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = s_arguments, .cap = EMBED_SIZEOF(s_arguments), .other = part, .other_cap = POOL_BYTES}) !=
           EMBED_NULL;
}

void setUp(void)
{
    cli_unity_begun();
    s_place = &s_cli_debug.sessions[0];
    memor.set(&(MemoriaCfg){.dst = s_cli_debug.sessions, .val = 0, .bytes = EMBED_SIZEOF(s_cli_debug.sessions)});
    s_rust = 0;
    s_cargo_builds = 1;
    s_db_program = EMBED_NULL;
    s_db_compiler = "GNU";
    s_asked[0] = '\0';
    s_adapter_found = 1;
    s_spec_text = s_spec_full;
    s_build_ok = 1;
    s_builds_program = 0;
    s_python = EMBED_NULL;
    s_pool_full = 0;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    json_stored_release(&(JsonStoredCfg){.stored = &s_cli_debug.sessions[0].start});
    g_platform_guard->buf_release(s_spec.node, mmgr_owner_of_buf(platform_pool_series(), s_spec.node));
    s_spec.node = EMBED_NULL;
    cli_unity_parsed_released();
    cli_unity_pool_emptied();
}

void test_a_start_with_no_room_for_its_tree_says_so(void)
{
    // the messages read before the pool fills, as the program reads them before it runs out of memory. A first read
    // with a full pool gives each message's id
    const char *const expected = command_line_message("debug-start.not-enough-memory-start");
    s_pool_full = 1;
    TEST_ASSERT_FALSE(planned("{\"type\":\"file\"}", "{}"));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(expected, why_read());
}

void test_a_start_with_no_type_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `type`", why_read());
}

void test_a_start_of_a_type_no_one_knows_names_the_types_there_are(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"boat\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("unknown variant `boat`, expected one of `file`, `test`, `process`, `address`, `child`, "
                             "`record`",
                             why_read());
}

void test_a_file_with_no_language_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"file\",\"path\":\"a.py\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `language`", why_read());
}

void test_a_file_for_which_no_adapter_is_found_fails(void)
{
    s_adapter_found = 0;
    TEST_ASSERT_FALSE(planned("{\"type\":\"file\",\"path\":\"a.py\",\"language\":\"python\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("no debugger", why_read());
    TEST_ASSERT_EQUAL_STRING("python/", s_asked);
}

void test_a_python_file_launches_itself_and_its_subprocesses(void)
{
    TEST_ASSERT_TRUE(planned("{\"type\":\"file\",\"path\":\"a.py\",\"language\":\"python\"}", "{\"entry\":true}"));
    TEST_ASSERT_EQUAL_STRING("launch", s_plan.request);
    TEST_ASSERT_EQUAL_STRING("a.py", s_plan.name);
    TEST_ASSERT_EQUAL_STRING("python", s_plan.language);
    TEST_ASSERT_EQUAL_STRING("LLVM", s_plan.tool);
    TEST_ASSERT_TRUE(arguments_hold("\"program\":\"/r/a.py\""));
    TEST_ASSERT_TRUE(arguments_hold("\"cwd\":\"/r\""));
    TEST_ASSERT_TRUE(arguments_hold("\"subProcess\":true"));
    TEST_ASSERT_TRUE(arguments_hold("\"stopOnEntry\":true"));
}

void test_a_file_whose_language_builds_launches_its_program(void)
{
    s_builds_program = 1;
    TEST_ASSERT_TRUE(planned("{\"type\":\"file\",\"path\":\"main.go\",\"language\":\"go\"}", "{}"));
    TEST_ASSERT_TRUE(arguments_hold("\"program\":\"/r/built\""));
    TEST_ASSERT_TRUE(arguments_hold("\"file\":\"/r/main.go\""));
}

void test_a_file_whose_build_fails_fails(void)
{
    s_build_ok = 0;
    TEST_ASSERT_FALSE(planned("{\"type\":\"file\",\"path\":\"main.go\",\"language\":\"go\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("the build failed", why_read());
}

void test_a_file_with_no_path_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"file\",\"language\":\"go\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `path`", why_read());
}

void test_a_c_file_of_a_gnu_build_launches_the_program_its_build_makes_and_asks_gdb_first(void)
{
    s_db_program = "/r/build/app";
    TEST_ASSERT_TRUE(planned("{\"type\":\"file\",\"path\":\"main.c\",\"language\":\"c\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("c/gcc", s_asked);
    TEST_ASSERT_TRUE(s_plan.has_created);
    TEST_ASSERT_TRUE(arguments_hold("\"program\":\"/r/build/app\""));
}

void test_a_c_file_of_another_compiler_asks_llvm_first(void)
{
    s_db_program = "/r/build/app";
    s_db_compiler = "Clang";
    TEST_ASSERT_TRUE(planned("{\"type\":\"file\",\"path\":\"main.c\",\"language\":\"c\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("c/llvm", s_asked);
}

void test_a_c_file_whose_build_program_fails_fails(void)
{
    s_db_program = "/r/build/app";
    s_build_ok = 0;
    TEST_ASSERT_FALSE(planned("{\"type\":\"file\",\"path\":\"main.c\",\"language\":\"c\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("the build failed", why_read());
}

void test_a_c_file_outside_any_build_asks_no_toolchain_first(void)
{
    TEST_ASSERT_TRUE(planned("{\"type\":\"file\",\"path\":\"main.c\",\"language\":\"c\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("c/", s_asked);
    TEST_ASSERT_FALSE(s_plan.has_created);
}

void test_a_c_file_with_no_path_names_the_field_before_its_adapter(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"file\",\"language\":\"c\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `path`", why_read());
    TEST_ASSERT_EQUAL_STRING("", s_asked);
}

void test_a_test_with_no_id_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"test\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `id`", why_read());
}

void test_a_rust_test_launches_its_program_for_itself_alone_in_its_crate(void)
{
    s_rust = 1;
    TEST_ASSERT_TRUE(planned("{\"type\":\"test\",\"id\":\"crate::t::one\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("rust", s_plan.language);
    TEST_ASSERT_EQUAL_STRING("crate::t::one", s_plan.name);
    TEST_ASSERT_TRUE(arguments_hold("\"args\":[\"t::one\",\"--exact\",\"--nocapture\",\"--test-threads=1\"]"));
    TEST_ASSERT_TRUE(arguments_hold("\"cwd\":\"/r/crate\""));
    TEST_ASSERT_TRUE(arguments_hold("\"program\":\"/r/target/debug/deps/t-1\""));
}

void test_a_rust_test_with_no_launch_in_its_spec_gets_arguments_of_its_own(void)
{
    s_rust = 1;
    s_spec_text = "{\"program\":\"lldb-dap\"}";
    TEST_ASSERT_TRUE(planned("{\"type\":\"test\",\"id\":\"crate::t::one\"}", "{}"));
    TEST_ASSERT_TRUE(arguments_hold("\"cwd\":\"/r/crate\""));
}

void test_a_rust_test_whose_program_does_not_build_fails(void)
{
    s_rust = 1;
    s_cargo_builds = 0;
    TEST_ASSERT_FALSE(planned("{\"type\":\"test\",\"id\":\"crate::t::one\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("cargo failed", why_read());
}

void test_a_python_test_runs_pytest_on_it_with_the_tests_python(void)
{
    s_python = "/usr/bin/python3";
    TEST_ASSERT_TRUE(planned("{\"type\":\"test\",\"id\":\"t.py::one\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("python", s_plan.language);
    TEST_ASSERT_TRUE(arguments_hold("\"module\":\"pytest\""));
    TEST_ASSERT_TRUE(arguments_hold("\"args\":[\"t.py::one\",\"-p\",\"no:cacheprovider\",\"-q\"]"));
    TEST_ASSERT_TRUE(arguments_hold("\"python\":\"/usr/bin/python3\""));
    TEST_ASSERT_FALSE(arguments_hold("\"program\""));
}

void test_a_python_test_with_no_python_found_names_none(void)
{
    TEST_ASSERT_TRUE(planned("{\"type\":\"test\",\"id\":\"t.py::one\"}", "{}"));
    TEST_ASSERT_FALSE(arguments_hold("\"python\""));
}

void test_a_python_test_with_no_launch_in_its_spec_takes_its_entry_on_arguments_of_its_own(void)
{
    s_spec_text = "{\"program\":\"debugpy\"}";
    TEST_ASSERT_TRUE(planned("{\"type\":\"test\",\"id\":\"t.py::one\"}", "{\"entry\":true}"));
    TEST_ASSERT_EQUAL_STRING("{\"stopOnEntry\":true}", s_arguments);
}

void test_a_process_with_no_pid_or_one_past_32_bits_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"process\",\"language\":\"c\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `pid`", why_read());
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(planned("{\"type\":\"process\",\"language\":\"c\",\"pid\":4294967296}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `pid`", why_read());
}

void test_a_process_is_attached_to_by_its_number(void)
{
    TEST_ASSERT_TRUE(planned("{\"type\":\"process\",\"language\":\"c\",\"pid\":42}", "{\"entry\":true}"));
    TEST_ASSERT_EQUAL_STRING("attach", s_plan.request);
    TEST_ASSERT_EQUAL_STRING("process 42", s_plan.name);
    TEST_ASSERT_TRUE(s_plan.has_pid);
    TEST_ASSERT_EQUAL_UINT(42u, s_plan.pid);
    TEST_ASSERT_FALSE(s_plan.has_parent);
    TEST_ASSERT_TRUE(arguments_hold("\"pid\":42"));
    TEST_ASSERT_FALSE(arguments_hold("stopOnEntry"));
}

void test_a_process_a_session_started_is_attached_to_as_its_native_code(void)
{
    s_spec_text = "{\"program\":\"lldb-dap\"}";
    TEST_ASSERT_TRUE(planned("{\"type\":\"process\",\"language\":\"c\",\"pid\":42,\"parent\":3}", "{}"));
    TEST_ASSERT_EQUAL_STRING("native code of process 42", s_plan.name);
    TEST_ASSERT_TRUE(s_plan.has_parent);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_plan.parent);
    TEST_ASSERT_EQUAL_STRING("{\"pid\":42}", s_arguments);
}

void test_an_address_is_connected_to_with_its_paths_mapped(void)
{
    TEST_ASSERT_TRUE(planned("{\"type\":\"address\",\"host\":\"10.0.0.2\",\"port\":5678,\"remote\":\"/srv\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("attach", s_plan.request);
    TEST_ASSERT_EQUAL_STRING("10.0.0.2:5678", s_plan.name);
    TEST_ASSERT_TRUE(s_plan.listening);
    TEST_ASSERT_FALSE(s_plan.ends_program);
    TEST_ASSERT_EQUAL_UINT(5678u, s_plan.port);
    TEST_ASSERT_TRUE(arguments_hold("\"connect\":{\"host\":\"10.0.0.2\",\"port\":5678}"));
    TEST_ASSERT_TRUE(arguments_hold("\"pathMappings\":[{\"localRoot\":\"/r\",\"remoteRoot\":\"/srv\"}]"));
}

void test_an_address_with_no_remote_maps_no_paths(void)
{
    TEST_ASSERT_TRUE(planned("{\"type\":\"address\",\"host\":\"h\",\"port\":1,\"remote\":\"\"}", "{}"));
    TEST_ASSERT_FALSE(arguments_hold("pathMappings"));
    TEST_ASSERT_TRUE(planned("{\"type\":\"address\",\"host\":\"h\",\"port\":1}", "{}"));
    TEST_ASSERT_FALSE(arguments_hold("pathMappings"));
}

void test_an_address_with_no_host_or_port_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"address\",\"port\":1}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `host`", why_read());
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(planned("{\"type\":\"address\",\"host\":\"h\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `port`", why_read());
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(planned("{\"type\":\"address\",\"host\":\"h\",\"port\":65536}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `port`", why_read());
}

void test_a_child_with_no_parent_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"child\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `parent`", why_read());
}

void test_a_child_of_a_session_that_ended_says_so(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"child\",\"parent\":5}", "{}"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-session.session-ended"), why_read());
}

// session 5 listed in the second place, in `language`
static void parent_listed(const char *language)
{
    CliDebugSession *const parent = &s_cli_debug.sessions[1];
    parent->reserved = 1;
    parent->list_entries = 1;
    parent->info.id = 5ULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = parent->info.language, .src = language, .cap = NAME_MAX_LEN});
    // a place of another session that the list does not hold, and a listed session of another number
    s_cli_debug.sessions[2].reserved = 1;
    s_cli_debug.sessions[2].info.id = 5ULL;
    s_cli_debug.sessions[3].reserved = 1;
    s_cli_debug.sessions[3].list_entries = 1;
    s_cli_debug.sessions[3].info.id = 9ULL;
}

void test_a_child_named_in_its_config_attaches_in_its_parents_language(void)
{
    parent_listed("python");
    TEST_ASSERT_TRUE(planned("{\"type\":\"child\",\"parent\":5,\"config\":{\"name\":\"worker\",\"connect\":{"
                             "\"host\":\"h\",\"port\":70000}}}",
                             "{\"entry\":true}"));
    TEST_ASSERT_EQUAL_STRING("python", s_plan.language);
    TEST_ASSERT_EQUAL_STRING("worker", s_plan.name);
    TEST_ASSERT_TRUE(s_plan.has_parent);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_plan.parent);
    TEST_ASSERT_TRUE(s_plan.listening);
    TEST_ASSERT_EQUAL_UINT(70000u & 0xffffu, s_plan.port);
    TEST_ASSERT_EQUAL_STRING("h", s_plan.host);
    TEST_ASSERT_TRUE(s_plan.ends_program);
    TEST_ASSERT_TRUE(arguments_hold("\"name\":\"worker\""));
}

// a start of the JSON `head`, then a text of `size` 'h's, then `tail`, into s_long
static char s_long[PATH_MAX_LEN * 4u];
static const char *long_start(const char *head, unsigned int size, const char *tail)
{
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, head);
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        mmgr_line_ch(&line, 'h');
    }
    mmgr_line_put(&line, tail);
    (void)mmgr_line_finish(&line);
    return s_long;
}

void test_a_field_or_a_childs_host_past_its_room_names_the_field_and_one_that_fits_plans(void)
{
    // an address's host of NAME_MAX_LEN bytes has no room for its end, and one byte less fits
    TEST_ASSERT_FALSE(planned(long_start("{\"type\":\"address\",\"port\":1,\"host\":\"", NAME_MAX_LEN, "\"}"), "{}"));
    TEST_ASSERT_EQUAL_STRING("field `host` is longer than impero holds", why_read());
    s_err.at = 0ULL;
    TEST_ASSERT_TRUE(
        planned(long_start("{\"type\":\"address\",\"port\":1,\"host\":\"", NAME_MAX_LEN - 1u, "\"}"), "{}"));
    TEST_ASSERT_EQUAL_UINT64(NAME_MAX_LEN - 1u, CLI_UNITY_LENGTH(s_plan.host));
    // a type past its room
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(planned(long_start("{\"type\":\"", NAME_MAX_LEN, "\"}"), "{}"));
    TEST_ASSERT_EQUAL_STRING("field `type` is longer than impero holds", why_read());
    // a child's host past its room, and one that fits
    parent_listed("python");
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(
        planned(long_start("{\"type\":\"child\",\"parent\":5,\"config\":{\"connect\":{\"port\":1,\"host\":\"",
                           NAME_MAX_LEN, "\"}}}"),
                "{}"));
    TEST_ASSERT_EQUAL_STRING("field `host` is longer than impero holds", why_read());
    s_err.at = 0ULL;
    TEST_ASSERT_TRUE(
        planned(long_start("{\"type\":\"child\",\"parent\":5,\"config\":{\"connect\":{\"port\":1,\"host\":\"",
                           NAME_MAX_LEN - 1u, "\"}}}"),
                "{}"));
    TEST_ASSERT_EQUAL_UINT64(NAME_MAX_LEN - 1u, CLI_UNITY_LENGTH(s_plan.host));
}

void test_a_child_with_a_process_number_is_named_by_it_and_connects_locally(void)
{
    parent_listed("python");
    TEST_ASSERT_TRUE(planned("{\"type\":\"child\",\"parent\":5,\"config\":{\"subProcessId\":77}}", "{}"));
    TEST_ASSERT_EQUAL_STRING("process 77", s_plan.name);
    TEST_ASSERT_FALSE(s_plan.listening);
    TEST_ASSERT_EQUAL_STRING("127.0.0.1", s_plan.host);
}

void test_a_child_with_no_config_is_a_child_with_null_arguments(void)
{
    parent_listed("c");
    TEST_ASSERT_TRUE(planned("{\"type\":\"child\",\"parent\":5}", "{}"));
    TEST_ASSERT_EQUAL_STRING("child", s_plan.name);
    TEST_ASSERT_EQUAL_STRING("null", s_arguments);
}

void test_a_recording_replays_in_impero_with_the_tests_python(void)
{
    s_python = "/usr/bin/python3";
    TEST_ASSERT_TRUE(planned("{\"type\":\"record\",\"path\":\"run.rec\"}", "{}"));
    TEST_ASSERT_TRUE(s_plan.recording);
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-start.orior-recorder"), s_plan.tool);
    TEST_ASSERT_EQUAL_STRING("", s_plan.program);
    TEST_ASSERT_EQUAL_STRING("run.rec", s_plan.name);
    TEST_ASSERT_EQUAL_STRING("launch", s_plan.request);
    TEST_ASSERT_TRUE(arguments_hold("\"program\":\"/r/run.rec\""));
    TEST_ASSERT_TRUE(arguments_hold("\"python\":\"/usr/bin/python3\""));
    // a recording's launch is no Python program's, and starts no subprocess
    TEST_ASSERT_FALSE(arguments_hold("subProcess"));
}

void test_a_recording_with_no_path_names_the_field(void)
{
    TEST_ASSERT_FALSE(planned("{\"type\":\"record\"}", "{}"));
    TEST_ASSERT_EQUAL_STRING("missing field `path`", why_read());
}

void test_a_start_past_its_tree_says_it_does_not_fit(void)
{
    parent_listed("python");
    // a config of more nodes than the start's tree holds
    static char start[1u << 16u];
    VerbaLinea line = {start, EMBED_SIZEOF(start), 0ULL};
    mmgr_line_put(&line, "{\"type\":\"child\",\"parent\":5,\"config\":{\"many\":[");
    for (unsigned int at = 0u; at < CLI_DEBUG_START_NODES + 8u; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? ",0" : "0");
    }
    mmgr_line_put(&line, "]}}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    TEST_ASSERT_FALSE(planned(start, "{}"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-start.session-s-start-does"), why_read());
}
