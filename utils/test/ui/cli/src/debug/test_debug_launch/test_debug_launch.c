// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_debug_launch.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_session.c
#include "includes/base/pool/pool.h"
#include "includes/develop/debug/dap_internal.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/recording.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The place that a start takes, the first of the sessions
static CliDebugSession *s_place;
// The process that the adapter reports as it is ready, 0 for none
static unsigned long long s_pid;
// Whether the test's plan fails, and the plan that it gives otherwise. Its spec and its arguments are nodes of the
// case's tree, which the plan stores as the session's start
static int s_plan_fails;
static int s_plan_stores;
static CliDebugPlan s_plan;
static const Json *s_tree;
// whether the replay of a recording begins
static int s_replays;
// the adapter that each start gives, EMBED_NULL for one that fails, and the program, its words and PATH it started with
static Dap s_adapter;
static Dap *s_adapter_given;
static char s_started[256];
static int s_ends_program;
// whether the start of an adapter lets the session's stored start go, which leaves none to read after it
static int s_start_dropped;
// the tools whose folders the test finds, each between spaces, and the folders the PATH put first
static const char *s_tools_found;
static char s_ahead[256];
// what the adapter wrote last to its errors, and how many times the call stopped it
static const char *s_complaint;
static unsigned int s_stops;
// The requests the session sent, each after a comma, and the commands that fail. The capabilities that initialize
// answers, and the arguments of setExceptionBreakpoints
static char s_requests[256];
static const char *s_failing;
static const char *s_capabilities;
static char s_exceptions[128];
// how many times the call let the session go, released its lists, and set a file's breakpoints, and the files set
static unsigned int s_let_gos;
static unsigned int s_released;
static char s_set[256];
// Whether the launch sends, what it sent, and whether its answer came, as debug_dap_answer answers. Also whether the
// wait on the launch's answer succeeds
static int s_send_ok;
static char s_launch[256];
static int s_answer;
static int s_launched;
// the reads of the test's clock, how far each moves it, and the read at which the adapter reports it is ready, 0 for
// none
static unsigned long long s_now;
static unsigned long long s_step;
static unsigned int s_reads;
static unsigned int s_ready_at;

// `word` among the words of `list`, each between spaces
static int listed(const char *list, const char *word)
{
    char between[64];
    VerbaLinea line = {between, EMBED_SIZEOF(between), 0ULL};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    mmgr_line_ch(&line, ' ');
    (void)mmgr_line_finish(&line);
    return cellul.find(&(CatenaFinitaCfg){.src = list, .cap = POOL_BYTES, .other = between, .other_cap = POOL_BYTES}) !=
           EMBED_NULL;
}

// `text` put after what `out` holds, which has room for `size`, ended
static void appended(char *out, unsigned long long size, const char *text)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = size});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = out + at, .src = text, .cap = size - at});
}

static int plan_given(const CliDebugStartCfg *args)
{
    if (s_plan_fails)
    {
        mmgr_line_put(args->err_msg, "no such file");
        return 0;
    }
    if (s_plan_stores)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(json_tree_stored.json_stored, JsonTreeStoredCfg, .json_read = s_tree,
                                    .stored = &args->place->start, .owner = g_debug_owner));
    }
    *args->plan = s_plan;
    return 1;
}

static void *recording_given(const CliRecordingCfg *args)
{
    (void)args;
    static int s_replay;
    return s_replays ? &s_replay : EMBED_NULL;
}

// the adapter that each start gives, with why where it gives none
static Dap *adapter_or_why(VerbaLinea *err_msg)
{
    if (s_adapter_given == EMBED_NULL)
    {
        mmgr_line_put(err_msg, "the adapter did not start");
    }
    return s_adapter_given;
}

static Dap *within_given(const DapEmitCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_started, .src = "within", .cap = EMBED_SIZEOF(s_started)});
    return adapter_or_why(args->err_msg);
}

static Dap *connect_given(const DapEndsProgramCfg *args)
{
    VerbaLinea line = {s_started, EMBED_SIZEOF(s_started), 0ULL};
    mmgr_line_put(&line, "connect ");
    mmgr_line_put(&line, args->host);
    mmgr_line_ch(&line, ':');
    mmgr_line_decimal(&line, args->port, 1u);
    (void)mmgr_line_finish(&line);
    s_ends_program = args->ends_program;
    return adapter_or_why(args->err_msg);
}

static Dap *start_given(const DapProgramCfg *args)
{
    VerbaLinea line = {s_started, EMBED_SIZEOF(s_started), 0ULL};
    mmgr_line_put(&line, args->program);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, args->request[at]);
    }
    mmgr_line_put(&line, " in ");
    mmgr_line_put(&line, args->folder);
    mmgr_line_put(&line, " on ");
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
    s_ends_program = args->ends_program;
    if (s_start_dropped)
    {
        json_stored_release(&(JsonStoredCfg){.stored = &s_place->start});
    }
    return adapter_or_why(args->err_msg);
}

static int found_given(const ToolchainsIdFolderCfg *args)
{
    if (!listed(s_tools_found, args->id))
    {
        return 0;
    }
    VerbaLinea line = {args->folder, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "/opt/");
    mmgr_line_put(&line, args->id);
    (void)mmgr_line_finish(&line);
    return 1;
}

static void path_given(const ToolchainsCountPathCfg *args)
{
    VerbaLinea ahead = {s_ahead, EMBED_SIZEOF(s_ahead), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&ahead, (at > 0u) ? ":" : "");
        mmgr_line_put(&ahead, args->ahead[at]);
    }
    (void)mmgr_line_finish(&ahead);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "PATH", .cap = args->size});
}

static void complaint_given(const DapCfg *args)
{
    if (s_complaint != EMBED_NULL)
    {
        mmgr_line_put(args->out, s_complaint);
    }
}

static void stop_given(const DapCfg *args)
{
    (void)args;
    s_stops += 1u;
}

static int request_given(const CliDebugSessionCommandCtx *args)
{
    CliDebugAnswer *const answer = args->answer;
    appended(s_requests, EMBED_SIZEOF(s_requests), ",");
    appended(s_requests, EMBED_SIZEOF(s_requests), args->command);
    const unsigned long long written = platform_text_size(&answer->args);
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "setExceptionBreakpoints", .cap = POOL_BYTES}))
    {
        VerbaLinea sent = {s_exceptions, EMBED_SIZEOF(s_exceptions), 0ULL};
        mmgr_line_put_n(&sent, answer->args.cell, written);
        (void)mmgr_line_finish(&sent);
    }
    platform_text_reset(&answer->args);
    if (listed(s_failing, args->command))
    {
        mmgr_line_put(args->err_msg, "the adapter refused");
        return 0;
    }
    const char *const reply =
        cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "initialize", .cap = POOL_BYTES}) ? s_capabilities
                                                                                                      : "{}";
    g_platform_guard->buf_release(answer->json.node, mmgr_owner_of_buf(platform_pool_series(), answer->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&answer->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    answer->root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &answer->json,
                              .text = reply, .size = CLI_UNITY_LENGTH(reply), .nodes_more = 0u, .text_more = 0ULL,
                              .err_msg = args->err_msg, .owner = g_debug_owner);
    return answer->root != JSON_NONE;
}

static void let_go_given(const CliDebugSessionErrMsgCtx *args)
{
    (void)args;
    s_let_gos += 1u;
}

static void released_given(const CliDebugSessionErrMsgCtx *args)
{
    (void)args;
    s_released += 1u;
}

// a file whose language the session debugs: a C file in a C session
static int allocs_given(const CliDebugFileCtx *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->file);
    return (length > 2ULL) && (args->file[length - 2ULL] == '.') && (args->file[length - 1ULL] == 'c') &&
           cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "c", .cap = POOL_BYTES});
}

static void full_given(const JupyterRootCtx *args)
{
    VerbaLinea line = {args->joined, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->relative);
    (void)mmgr_line_finish(&line);
}

static int set_given(const CliDebugSessionCtx *args)
{
    appended(s_set, EMBED_SIZEOF(s_set), " ");
    appended(s_set, EMBED_SIZEOF(s_set), args->file);
    return 1;
}

static int send_given(const DapErrMsgCommandCfg *args)
{
    if (!s_send_ok)
    {
        mmgr_line_put(args->err_msg, "the pipe closed");
        return 0;
    }
    VerbaLinea line = {s_launch, EMBED_SIZEOF(s_launch), 0ULL};
    mmgr_line_put(&line, args->command);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put_n(&line, args->arguments, args->length);
    (void)mmgr_line_finish(&line);
    *args->seq_pointer = 7ULL;
    return 1;
}

static int answer_given(const DapErrMsgCommandSeqCfg *args)
{
    if (s_answer == 0)
    {
        mmgr_line_put(args->err_msg, "the launch failed");
    }
    return s_answer;
}

static int wait_given(const DapErrMsgCommandSeqCfg *args)
{
    *args->answer = (LspAnswer){EMBED_NULL, EMBED_NULL, 0ULL, 0};
    if (!s_launched)
    {
        mmgr_line_put(args->err_msg, "the launch did not answer");
    }
    return s_launched;
}

static void info_given(const CliDebugInfoCtx *args)
{
    const CliDebugInfo *const info = args->info;
    mmgr_line_put(args->out, info->name);
    mmgr_line_ch(args->out, '|');
    mmgr_line_put(args->out, info->tool);
    mmgr_line_ch(args->out, '|');
    mmgr_line_put(args->out, info->language);
    mmgr_line_ch(args->out, '|');
    for (unsigned int at = 0u; at < info->filter_count; at += 1u)
    {
        mmgr_line_put(args->out, info->filters[at].filter);
        mmgr_line_ch(args->out, '=');
        mmgr_line_put(args->out, info->filters[at].label);
        mmgr_line_put(args->out, info->filters[at].on ? "+" : "-");
    }
    mmgr_line_ch(args->out, '|');
    const int capabilities[8] = {info->conditions,  info->hits, info->logs,           info->memory,
                                 info->disassembly, info->data, info->exception_info, info->step_back};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        mmgr_line_ch(args->out, capabilities[at] ? '1' : '0');
    }
    mmgr_line_put(args->out, info->recorded ? "|recorded|" : "|run|");
    if (info->has_process)
    {
        mmgr_line_decimal(args->out, info->process, 1u);
    }
    mmgr_line_put(args->out, info->has_parent ? "|child" : "|top");
}

static unsigned long long clock_given(void)
{
    s_reads += 1u;
    if ((s_ready_at != 0u) && (s_reads == s_ready_at))
    {
        EMBED_ATOMIC_STORE(&s_place->initialized, 1u);
        EMBED_ATOMIC_STORE(&s_place->pid, s_pid);
    }
    s_now += s_step;
    return s_now;
}

static const CliDebugStartNs s_test_plan = {.debug_plan = plan_given};
static const CliRecordingNs s_test_recording = {.begin = recording_given};
static const DapEmitNs s_test_within = {.within = within_given};
static const DapEndsProgramNs s_test_connect = {.connect = connect_given};
static const DapProgramNs s_test_start = {.start = start_given};
static const ToolchainsIdFolderNs s_test_found = {.found = found_given};
static const ToolchainsCountPathNs s_test_path = {.run_path_with = path_given};
static const DapNsTable s_test_dap = {.complaint = complaint_given, .stop = stop_given};
static const RootNs s_test_root = {.full = full_given};
static const DapErrMsgCommandNs s_test_send = {.send = send_given};
static const DapErrMsgCommandSeqNs s_test_seq = {.wait = wait_given, .answer = answer_given};

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
static int(cli_debug_request)(const CliDebugSessionCommandCtx *args);
static void(cli_debug_let_go)(const CliDebugSessionErrMsgCtx *args);
static void(cli_debug_lists_released)(const CliDebugSessionErrMsgCtx *args);
static int(cli_debug_allocs)(const CliDebugFileCtx *args);
static int(cli_debug_set)(const CliDebugSessionCtx *args);
static void(cli_debug_info_write)(const CliDebugInfoCtx *args);

// the source compiled here, with the test's place, plan, adapters, tools, requests, files, launch, listing and clock
#define cli_debug_start_table s_test_plan
#define cli_recording s_test_recording
#define dap_emit s_test_within
#define dap_ends_program s_test_connect
#define dap_program s_test_start
#define toolchains_id_folder s_test_found
#define toolchains_count_path s_test_path
#define debug_dap s_test_dap
#define root_internal s_test_root
#define dap_err_msg_command s_test_send
#define dap_err_msg_command_seq s_test_seq
#define clock_milliseconds clock_given
#define cli_debug_request(args_) cli_debug_request_source(args_)
#define cli_debug_let_go(args_) cli_debug_let_go_source(args_)
#define cli_debug_lists_released(args_) cli_debug_lists_released_source(args_)
#define cli_debug_allocs(args_) cli_debug_allocs_source(args_)
#define cli_debug_set(args_) cli_debug_set_source(args_)
#define cli_debug_info_write(args_) cli_debug_info_write_source(args_)
#include "ui/cli/src/debug/debug_session.c"
#include "ui/cli/src/debug/debug_session_launch.c"
#include "ui/cli/src/debug/debug_session_processes.c"
#include "ui/cli/src/debug/debug_session_requests.c"
#undef cli_debug_request
#undef cli_debug_let_go
#undef cli_debug_lists_released
#undef cli_debug_allocs
#undef cli_debug_set
#undef cli_debug_info_write
#undef cli_debug_start_table
#undef cli_recording
#undef dap_emit
#undef dap_ends_program
#undef dap_program
#undef toolchains_id_folder
#undef toolchains_count_path
#undef debug_dap
#undef root_internal
#undef dap_err_msg_command
#undef dap_err_msg_command_seq
#undef clock_milliseconds

static int cli_debug_request(const CliDebugSessionCommandCtx *args)
{
    return request_given(args);
}

static void cli_debug_let_go(const CliDebugSessionErrMsgCtx *args)
{
    let_go_given(args);
}

static void cli_debug_lists_released(const CliDebugSessionErrMsgCtx *args)
{
    released_given(args);
}

static int cli_debug_allocs(const CliDebugFileCtx *args)
{
    return allocs_given(args);
}

static int cli_debug_set(const CliDebugSessionCtx *args)
{
    return set_given(args);
}

static void cli_debug_info_write(const CliDebugInfoCtx *args)
{
    info_given(args);
}

// The case's tree: the session's start, with its adapter's spec and the launch's arguments. Also the options of the
// session, with its exceptions and its breakpoints by file
static const char s_case[] =
    "{\"start\":{\"spec\":{\"program\":\"lldb-dap\",\"args\":[\"--repl\",3],\"pathTools\":[\"python\",\"gone\",4],"
    "\"setup\":\"apt install lldb\"},\"arguments\":{\"program\":\"/r/a.out\"}},"
    "\"options\":{\"exceptions\":[\"uncaught\",2],\"breakpoints\":{\"a.c\":[3],\"b.py\":[4]}}}";
static unsigned int s_start;
static unsigned int s_options;
// what the start wrote, and what it says of why it failed
static char s_written[1024];
static VerbaLinea s_out = {s_written, EMBED_SIZEOF(s_written), 0ULL};
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

// each place of the sessions in use, or free
static void places_reserved(int reserved)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        s_cli_debug.sessions[at].reserved = reserved;
    }
}

// the case's tree read from `text`, its start and options found
static void tree_given(const char *text)
{
    unsigned int root = 0u;
    s_tree = cli_unity_parsed(text, CLI_UNITY_LENGTH(text), &root);
    s_start = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_tree, .object = root,
                         .name = "start");
    s_options = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_tree, .object = root,
                           .name = "options");
    s_plan.spec = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_tree, .object = s_start,
                             .name = "spec");
    s_plan.arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = s_tree,
                                  .object = s_start, .name = "arguments");
}

// the session started in /r: what the start answers
static int started(void)
{
    return EMBED_CALL(debug_start, DebugRootCfg, .root = "/r", .json = s_tree, .start = s_start, .options = s_options,
                      .sink = EMBED_NULL, .out = &s_out, .err_msg = &s_err);
}

// the text of what `line` holds, ended
static const char *text_of(VerbaLinea *line)
{
    (void)mmgr_line_finish(line);
    return line->out;
}

void setUp(void)
{
    cli_unity_begun();
    s_place = &s_cli_debug.sessions[0];
    memor.set(&(MemoriaCfg){.dst = s_place, .val = 0, .bytes = EMBED_SIZEOF(*s_place)});
    places_reserved(0);
    s_pid = 0ULL;
    s_plan_fails = 0;
    s_plan_stores = 1;
    s_start_dropped = 0;
    memor.set(&(MemoriaCfg){.dst = &s_plan, .val = 0, .bytes = EMBED_SIZEOF(s_plan)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_plan.name, .src = "a.out", .cap = EMBED_SIZEOF(s_plan.name)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_plan.tool, .src = "LLVM", .cap = EMBED_SIZEOF(s_plan.tool)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_plan.language, .src = "c", .cap = EMBED_SIZEOF(s_plan.language)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_plan.program, .src = "/usr/bin/lldb-dap", .cap = PATH_MAX_LEN});
    s_plan.request = "launch";
    tree_given(s_case);
    s_replays = 1;
    memor.set(&(MemoriaCfg){.dst = &s_adapter, .val = 0, .bytes = EMBED_SIZEOF(s_adapter)});
    s_adapter_given = &s_adapter;
    s_started[0] = '\0';
    s_ends_program = -1;
    s_tools_found = " python ";
    s_ahead[0] = '\0';
    s_complaint = EMBED_NULL;
    s_stops = 0u;
    s_requests[0] = '\0';
    s_failing = "";
    s_capabilities = "{\"exceptionBreakpointFilters\":[{\"filter\":\"uncaught\",\"label\":\"Uncaught\"},"
                     "{\"filter\":\"raised\"},{\"label\":\"no filter\"}],\"supportsConditionalBreakpoints\":true,"
                     "\"supportsStepBack\":true}";
    s_exceptions[0] = '\0';
    s_let_gos = 0u;
    s_released = 0u;
    s_set[0] = '\0';
    s_send_ok = 1;
    s_launch[0] = '\0';
    s_answer = -1;
    s_launched = 1;
    s_now = 1000ULL;
    s_step = 100000ULL;
    s_reads = 0u;
    s_ready_at = 0u;
    s_out.at = 0ULL;
    s_written[0] = '\0';
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void tearDown(void)
{
    json_stored_release(&(JsonStoredCfg){.stored = &s_cli_debug.sessions[0].start});
    cli_unity_parsed_released();
    cli_unity_pool_emptied();
}

void test_a_start_with_every_place_in_use_says_so(void)
{
    places_reserved(1);
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-launch.four-debug-sessions-run"), text_of(&s_err));
}

void test_a_start_with_no_tree_open_is_refused_before_it_takes_a_place(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(debug_start, DebugRootCfg, .root = EMBED_NULL, .json = s_tree, .start = s_start,
                                 .options = s_options, .sink = EMBED_NULL, .out = &s_out, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(command_line_message("root.no-folder-open"), text_of(&s_err));
    TEST_ASSERT_FALSE(s_place->reserved);
}

void test_a_start_whose_plan_fails_gives_its_place_back(void)
{
    s_plan_fails = 1;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING("no such file", text_of(&s_err));
    TEST_ASSERT_FALSE(s_place->reserved);
    TEST_ASSERT_EQUAL_UINT(1u, s_released);
}

void test_a_program_adapter_starts_with_its_words_in_the_root_on_a_path_with_its_tools_first(void)
{
    s_ready_at = 3u;
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_EQUAL_STRING("/usr/bin/lldb-dap --repl  in /r on PATH", s_started);
    TEST_ASSERT_EQUAL_STRING("/opt/python", s_ahead);
    TEST_ASSERT_EQUAL_INT(1, s_ends_program);
    TEST_ASSERT_EQUAL_STRING(",initialize,setExceptionBreakpoints,configurationDone", s_requests);
    TEST_ASSERT_EQUAL_STRING("launch {\"program\":\"/r/a.out\"}", s_launch);
    // the C session sets the C file's breakpoints, and not the Python file's
    TEST_ASSERT_EQUAL_STRING(" /r/a.c", s_set);
    TEST_ASSERT_EQUAL_STRING("{\"filters\":[\"uncaught\"]}", s_exceptions);
    TEST_ASSERT_EQUAL_STRING("a.out|LLVM|c|uncaught=Uncaught+raised=raised-|10000001|run||top", text_of(&s_out));
    TEST_ASSERT_EQUAL_STRING("lldb-dap", s_place->program);
    TEST_ASSERT_TRUE(s_place->list_entries);
}

void test_an_adapter_with_no_tools_ahead_starts_on_the_path_alone(void)
{
    tree_given("{\"start\":{\"spec\":{\"program\":\"gdb\"},\"arguments\":{}},\"options\":{}}");
    s_plan.request = "attach";
    s_ready_at = 3u;
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_EQUAL_STRING("/usr/bin/lldb-dap in /r on PATH", s_started);
    TEST_ASSERT_EQUAL_STRING("", s_ahead);
    TEST_ASSERT_EQUAL_INT(0, s_ends_program);
    TEST_ASSERT_EQUAL_STRING("{\"filters\":[]}", s_exceptions);
}

void test_an_adapter_that_is_ready_before_the_launch_has_its_breakpoints_set_first(void)
{
    s_ready_at = 1u;
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_EQUAL_STRING(",initialize,setExceptionBreakpoints,configurationDone", s_requests);
    TEST_ASSERT_EQUAL_STRING(" /r/a.c", s_set);
}

void test_the_wait_for_ready_sleeps_on_the_wake_until_its_time_ends(void)
{
    // the first read leaves a millisecond of the early wait, and the next is past it
    s_step = 149ULL;
    s_ready_at = 5u;
    TEST_ASSERT_TRUE(started());
}

void test_a_recorded_run_replays_in_impero(void)
{
    s_plan.recording = 1;
    s_ready_at = 3u;
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_EQUAL_STRING("within", s_started);
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = text_of(&s_out), .cap = POOL_BYTES, .other = "|recorded|", .other_cap = POOL_BYTES}) !=
                     EMBED_NULL);
}

void test_a_recording_with_no_memory_to_replay_gives_its_place_back(void)
{
    s_plan.recording = 1;
    s_replays = 0;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-launch.not-enough-memory-replay"), text_of(&s_err));
    TEST_ASSERT_FALSE(s_place->reserved);
}

void test_a_debugger_that_listens_is_connected_to(void)
{
    s_plan.listening = 1;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_plan.host, .src = "127.0.0.1", .cap = EMBED_SIZEOF(s_plan.host)});
    s_plan.port = 4711u;
    s_plan.ends_program = 1;
    s_ready_at = 3u;
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_EQUAL_STRING("connect 127.0.0.1:4711", s_started);
    TEST_ASSERT_EQUAL_INT(1, s_ends_program);
}

void test_a_debugger_that_listens_and_stays_silent_serves_another_client(void)
{
    s_plan.listening = 1;
    s_failing = " initialize ";
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING(
        "a.out accepted the connection and did not answer. Another debugger can have it\napt install lldb installs "
        "lldb-dap",
        text_of(&s_err));
    TEST_ASSERT_EQUAL_UINT(1u, s_stops);
    TEST_ASSERT_EQUAL_UINT(1u, s_let_gos);
}

void test_an_adapter_that_does_not_start_gives_its_place_back(void)
{
    s_adapter_given = EMBED_NULL;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING("the adapter did not start", text_of(&s_err));
    TEST_ASSERT_FALSE(s_place->reserved);
}

void test_an_adapter_that_refuses_to_initialize_reports_its_complaint(void)
{
    s_failing = " initialize ";
    s_complaint = "lldb-dap: no python";
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING("the adapter refused: lldb-dap: no python\napt install lldb installs lldb-dap",
                             text_of(&s_err));
}

void test_a_failed_start_with_no_setup_names_no_install(void)
{
    tree_given("{\"start\":{\"spec\":{\"program\":\"gdb\"},\"arguments\":{}},\"options\":{}}");
    s_failing = " initialize ";
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING("the adapter refused", text_of(&s_err));
}

void test_a_launch_that_does_not_send_fails(void)
{
    s_send_ok = 0;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = text_of(&s_err), .cap = POOL_BYTES, .other = "the pipe closed"}));
}

void test_an_adapter_that_never_reports_ready_says_so_unless_the_launch_failed(void)
{
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){
        .src = text_of(&s_err), .cap = POOL_BYTES, .other = "lldb-dap did not report it was ready"}));
    tearDown();
    setUp();
    s_answer = 0;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = text_of(&s_err), .cap = POOL_BYTES, .other = "the launch failed"}));
}

void test_a_configuration_that_fails_fails_the_start(void)
{
    s_ready_at = 3u;
    s_failing = " configurationDone ";
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = text_of(&s_err), .cap = POOL_BYTES, .other = "the adapter refused"}));
}

void test_a_launch_that_does_not_answer_fails_the_start(void)
{
    s_ready_at = 3u;
    s_launched = 0;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = text_of(&s_err), .cap = POOL_BYTES, .other = "the launch did not answer"}));
}

void test_the_process_the_adapter_reports_is_listed_by_its_low_bits(void)
{
    s_ready_at = 3u;
    s_pid = 0x100000005ULL;
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){
                         .src = text_of(&s_out), .cap = POOL_BYTES, .other = "|run|5|", .other_cap = POOL_BYTES}) !=
                     EMBED_NULL);
}

void test_a_process_the_plan_names_and_a_parent_are_listed_as_the_plan_gives_them(void)
{
    s_ready_at = 3u;
    s_plan.has_pid = 1;
    s_plan.pid = 42u;
    s_plan.has_parent = 1;
    s_plan.parent = 9ULL;
    s_pid = 7ULL;
    TEST_ASSERT_TRUE(started());
    TEST_ASSERT_TRUE(
        cellul.find(&(CatenaFinitaCfg){
            .src = text_of(&s_out), .cap = POOL_BYTES, .other = "|run|42|child", .other_cap = POOL_BYTES}) !=
        EMBED_NULL);
}

void test_more_filters_than_a_session_holds_are_cut_at_its_max(void)
{
    static char capabilities[2048];
    VerbaLinea line = {capabilities, EMBED_SIZEOF(capabilities), 0ULL};
    mmgr_line_put(&line, "{\"exceptionBreakpointFilters\":[");
    for (unsigned int at = 0u; at < CLI_DEBUG_FILTERS + 2u; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? ",{\"filter\":\"f\"}" : "{\"filter\":\"f\"}");
    }
    mmgr_line_put(&line, "]}");
    (void)mmgr_line_finish(&line);
    s_capabilities = capabilities;
    s_ready_at = 3u;
    TEST_ASSERT_TRUE(started());
}

void test_a_filter_past_its_room_is_skipped_and_a_label_past_its_room_shows_cut(void)
{
    // a filter of NAME_MAX_LEN bytes, then a filter "ok" whose label passes its room
    static char capabilities[NAME_MAX_LEN * 4u];
    static char label[NAME_MAX_LEN];
    VerbaLinea line = {capabilities, EMBED_SIZEOF(capabilities), 0ULL};
    mmgr_line_put(&line, "{\"exceptionBreakpointFilters\":[{\"filter\":\"");
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "\"},{\"filter\":\"ok\",\"label\":\"");
    for (unsigned int at = 0u; at < NAME_MAX_LEN + 20u; at += 1u)
    {
        mmgr_line_ch(&line, 'L');
    }
    mmgr_line_put(&line, "\"}]}");
    (void)mmgr_line_finish(&line);
    memor.set(&(MemoriaCfg){.dst = label, .val = 'L', .bytes = NAME_MAX_LEN - 1u});
    label[NAME_MAX_LEN - 1u] = '\0';
    s_capabilities = capabilities;
    s_ready_at = 3u;
    TEST_ASSERT_TRUE(started());
    // the info's filters, between its third and fourth bars, are the one that fits with its label cut
    const char *const info = text_of(&s_out);
    const char *const filters =
        cellul.find(&(CatenaFinitaCfg){.src = info, .cap = POOL_BYTES, .other = "|ok=", .other_cap = POOL_BYTES});
    TEST_ASSERT_NOT_NULL(filters);
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = filters + 4, .other = label, .bytes = NAME_MAX_LEN - 1u}));
    TEST_ASSERT_EQUAL_CHAR('-', filters[4u + NAME_MAX_LEN - 1u]);
    TEST_ASSERT_EQUAL_CHAR('|', filters[5u + NAME_MAX_LEN - 1u]);
}

void test_a_start_that_was_not_stored_cannot_start_its_adapter(void)
{
    s_plan_stores = 0;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-launch.cannot-read-start-session"), text_of(&s_err));
    TEST_ASSERT_FALSE(s_place->reserved);
    TEST_ASSERT_EQUAL_STRING("", s_started);
}

void test_a_start_that_cannot_be_read_after_its_adapter_starts_stops_it(void)
{
    s_start_dropped = 1;
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING(command_line_message("debug-launch.cannot-read-start-session"), text_of(&s_err));
    TEST_ASSERT_EQUAL_UINT(1u, s_stops);
    TEST_ASSERT_EQUAL_UINT(1u, s_let_gos);
}

void test_launch_arguments_past_their_line_are_not_sent(void)
{
    // a launch's arguments of more bytes than its line grows to
    static char text[(1u << 20u) + 256u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "{\"start\":{\"spec\":{\"program\":\"gdb\"},\"arguments\":{\"pad\":\"");
    for (unsigned int at = 0u; at < (1u << 20u); at += 1u)
    {
        mmgr_line_ch(&line, 'x');
    }
    mmgr_line_put(&line, "\"}},\"options\":{}}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    tree_given(text);
    TEST_ASSERT_FALSE(started());
    TEST_ASSERT_EQUAL_STRING("", s_launch);
    TEST_ASSERT_EQUAL_UINT(1u, s_stops);
}
