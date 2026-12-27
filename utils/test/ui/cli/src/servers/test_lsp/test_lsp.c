// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_lsp.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/servers/lsp.c
//
// Its cases come from the first suite test_lsp.
//
// test_lsp.c: a path and its URI name each other. The record of a server that ends holds what it had open and why. The
// client answers a request of the server later, and it reads the server's next messages meanwhile. A request's answer
// is its message, and the reader reads a message by its length into a cell of the owner named.
//
// A method outside the server's table does not reach its receiver, its request gets Method not found, and the log holds
// the drop. The server and its child run in the server's box, which refuses a write outside it and the network. The
// server writes a folder that the box lists beside its own. A machine with no Python passes over the cases on a live
// server
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/pool/pool.h"
#include "includes/develop/servers/lsp.h"
#include "includes/develop/servers/lsp_internal.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// A language server in Python that answers initialize, writes on its errors each file that comes to it, and ends at
// orior/end
static const char s_are_in[] =
    "import json, sys\n"
    "def read():\n"
    "    length = 0\n"
    "    while True:\n"
    "        line = sys.stdin.buffer.readline()\n"
    "        if not line:\n"
    "            return None\n"
    "        line = line.strip()\n"
    "        if not line:\n"
    "            break\n"
    "        name, _, value = line.decode().partition(\":\")\n"
    "        if name.lower() == \"content-length\":\n"
    "            length = int(value)\n"
    "    return json.loads(sys.stdin.buffer.read(length))\n"
    "def send(message):\n"
    "    data = json.dumps(message).encode()\n"
    "    sys.stdout.buffer.write(b\"Content-Length: %d\\r\\n\\r\\n\" % len(data) + data)\n"
    "    sys.stdout.buffer.flush()\n"
    "while True:\n"
    "    message = read()\n"
    "    if message is None:\n"
    "        break\n"
    "    method = message.get(\"method\")\n"
    "    if method == \"initialize\":\n"
    "        send({\"jsonrpc\": \"2.0\", \"id\": message[\"id\"], \"result\": {\"capabilities\": {}}})\n"
    "    elif method == \"textDocument/didOpen\":\n"
    "        sys.stderr.write(\"given \" + message[\"params\"][\"textDocument\"][\"uri\"] + \"\\n\")\n"
    "        sys.stderr.flush()\n"
    "    elif method == \"orior/query\":\n"
    "        send({\"jsonrpc\": \"2.0\", \"id\": 7, \"method\": \"orior/question\", \"params\": {}})\n"
    "        send({\"jsonrpc\": \"2.0\", \"method\": \"orior/meanwhile\", \"params\": {}})\n"
    "    elif method is None and message.get(\"id\") == 7:\n"
    "        sys.stderr.write(\"answered \" + json.dumps(message.get(\"result\")) + \"\\n\")\n"
    "        sys.stderr.flush()\n"
    "    elif method == \"orior/stray\":\n"
    "        send({\"jsonrpc\": \"2.0\", \"id\": 9, \"method\": \"orior/unlisted\", \"params\": {}})\n"
    "        send({\"jsonrpc\": \"2.0\", \"method\": \"orior/listed\", \"params\": {}})\n"
    "    elif method is None and message.get(\"id\") == 9:\n"
    "        sys.stderr.write(\"refused \" + str(message.get(\"error\", {}).get(\"code\")) + \"\\n\")\n"
    "        sys.stderr.flush()\n"
    "    elif method == \"orior/box\":\n"
    "        import socket, subprocess\n"
    "        done = []\n"
    "        try:\n"
    "            subprocess.run([sys.executable, \"-c\", \"pass\"], check=True)\n"
    "            done.append(\"child ran\")\n"
    "        except OSError:\n"
    "            done.append(\"child refused\")\n"
    "        try:\n"
    "            open(message[\"params\"][\"outside\"], \"w\").write(\"x\")\n"
    "            done.append(\"outside written\")\n"
    "        except OSError:\n"
    "            done.append(\"outside refused\")\n"
    "        try:\n"
    "            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as reach:\n"
    "                reach.bind((\"127.0.0.1\", 0))\n"
    "            done.append(\"network opened\")\n"
    "        except OSError:\n"
    "            done.append(\"network refused\")\n"
    "        sys.stderr.write(\"box: \" + \", \".join(done) + \"\\n\")\n"
    "        sys.stderr.flush()\n"
    "    elif method == \"orior/echo\":\n"
    "        send({\"jsonrpc\": \"2.0\", \"id\": message[\"id\"], \"result\": message[\"params\"]})\n"
    "    elif method == \"orior/refuse\":\n"
    "        send({\"jsonrpc\": \"2.0\", \"id\": message[\"id\"], \"error\": {\"code\": 1, \"message\": "
    "\"refused\"}})\n"
    "    elif method == \"orior/end\":\n"
    "        sys.stderr.write(\"ending as requested\\n\")\n"
    "        sys.stderr.flush()\n"
    "        sys.exit(3)\n";

static int s_ended_run_result;

static int s_ended_started;

static int s_ended_alive_after;

static char s_open_text[PATH_MAX_LEN + 64u];

static unsigned long long s_open_size;

static char s_open_requested[PATH_MAX_LEN + 64u];

static char s_ended_complaint[LSP_COMPLAINT];

static unsigned long long s_ended_complaint_size;

static unsigned long long s_in_use_closed;

static unsigned long long s_in_use_open;

static unsigned long long s_in_use_released;

// what a server sends on its own answered null
static void request_answered_null(const LspRecvCfg *args)
{
    mmgr_line_put(args->answer, "null");
}

// the files a server had open, `path` and its text, each after the last
static void open_recorded(const EachPathTextLengthCfg *args)
{
    VerbaLinea *const out = args->context;
    for (const char *at = args->path; at[0] != '\0'; at += 1)
    {
        mmgr_line_ch(out, (at[0] == '\\') ? '/' : at[0]);
    }
    mmgr_line_ch(out, '|');
    mmgr_line_put_n(out, args->text, args->length);
}

// the methods that the stand-in server's receiver takes
static const char *const s_taken[1] = {"orior/listed"};

// the methods that the receiver of the stray case received, each with "|" after it
static char s_received[256];

static embed_atomic_word s_received_size;

// a method that the server sent appended to what the stray case received
static void method_recorded(const LspRecvCfg *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->method, .cap = LSP_METHOD_LEN});
    const unsigned long long at = (unsigned long long)EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg,
                                                                 .word = &s_received_size);
    if (at + length + 1ULL < EMBED_SIZEOF(s_received))
    {
        memor.cpy(&(MemoriaCfg){.dst = s_received + at, .src = args->method, .bytes = length});
        s_received[at + length] = '|';
        // the size, below the bound of s_received, widened into the atomic word
        EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_received_size,
                   .value = (embed_atomic_word_value)(at + length + 1ULL));
    }
}

// The stand-in server started in a folder of its own, with its request callback `on_request`. Its box also holds the
// folders of `more`. The return is EMBED_NULL where it did not start. With no Python, the call ignores the case
static Lsp *server_started_in(const char *name, void (*on_request)(const LspRecvCfg *args), void *context,
                              const PlatformBox *more, char *dir)
{
    char python[PATH_MAX_LEN];
    char script[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        TEST_IGNORE_MESSAGE("no Python on this machine");
    }
    cli_unity_folder(name, dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "are_in.py", .joined = script);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = script,
                                .bytes = s_are_in, .size = EMBED_SIZEOF(s_are_in) - 1u));
    const char *const args[1] = {script};
    return EMBED_CALL(lsp_err_msg.start, LspErrMsgCfg, .program = python, .request = args, .count = 1u, .root = dir,
                      .options = "null", .length = 4ULL, .settings = EMBED_NULL, .setting_count = 0u,
                      .recv = on_request, .context = context, .methods = s_taken, .method_count = 1u, .more = more,
                      .err_msg = &err_msg);
}

// The stand-in started as server_started_in starts it, in a box with no folders past its own
static Lsp *server_started(const char *name, void (*on_request)(const LspRecvCfg *args), void *context, char *dir)
{
    return server_started_in(name, on_request, context, EMBED_NULL, dir);
}

// a server that opened a file and took the request to end, and what it left in its record, once for the process
static void ended_run_result(void)
{
    char dir[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (s_ended_run_result)
    {
        return;
    }
    s_ended_run_result = 1;
    Lsp *const server = server_started("lsp_are_in", request_answered_null, EMBED_NULL, dir);
    s_ended_started = (server != EMBED_NULL) && EMBED_CALL(lsp_context.alive, LspContextCfg, .lsp = server);
    if (server == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "a.txt", .joined = file);
    s_in_use_closed = mmgr_owner_in_use(g_lsp_files_owner);
    (void)EMBED_CALL(lsp_err_msg_text.open, LspErrMsgTextCfg, .lsp = server, .path = file, .language_id = "plaintext",
                     .text = "one\n", .length = 4ULL, .err_msg = &err_msg);
    s_in_use_open = mmgr_owner_in_use(g_lsp_files_owner);
    (void)EMBED_CALL(lsp_err_msg_length.notify, LspErrMsgLengthCfg, .lsp = server, .method = "orior/end",
                     .params = "null", .length = 4ULL, .err_msg = &err_msg);
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    while (EMBED_CALL(lsp_context.alive, LspContextCfg, .lsp = server) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 50u);
    }
    s_ended_alive_after = EMBED_CALL(lsp_context.alive, LspContextCfg, .lsp = server);
    VerbaLinea open_line = {s_open_text, EMBED_SIZEOF(s_open_text), 0ULL};
    EMBED_CALL(lsp_context.open_each, LspContextCfg, .lsp = server, .each = open_recorded, .context = &open_line);
    s_open_size = open_line.at;
    VerbaLinea required = {s_open_requested, EMBED_SIZEOF(s_open_requested), 0ULL};
    EMBED_CALL(open_recorded, EachPathTextLengthCfg, .context = &required, .path = file, .text = "one\n",
               .length = 4ULL);
    (void)mmgr_line_finish(&required);
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 200u);
    VerbaLinea complaint = {s_ended_complaint, EMBED_SIZEOF(s_ended_complaint), 0ULL};
    EMBED_CALL(lsp_path_out.complaint, LspPathOutCfg, .lsp = server, .out = &complaint);
    s_ended_complaint_size = complaint.at;
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    s_in_use_released = mmgr_owner_in_use(g_lsp_files_owner);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// The stand-in `name` started in its box, which also writes the folder `outside_name` where `listed`. It tries a child,
// a write to that folder and a bind of a socket. The complaint that it writes on them comes into `complaint_text`, and
// whether it still ran then into `alive`
static void box_complaint_read(const char *name, const char *outside_name, int listed, char *complaint_text,
                               unsigned long long capacity, int *alive)
{
    char dir[PATH_MAX_LEN];
    char outside[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder(outside_name, outside);
    const char *const writes[1] = {outside};
    const PlatformBox more = {.writes = writes, .write_count = 1u};
    Lsp *const server = server_started_in(name, request_answered_null, EMBED_NULL, listed ? &more : EMBED_NULL, dir);
    TEST_ASSERT_NOT_NULL(server);
    char outside_file[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = outside, .relative = "written.txt", .joined = outside_file);
    char params[PATH_MAX_LEN * 2u];
    VerbaLinea params_line = {params, EMBED_SIZEOF(params), 0ULL};
    mmgr_line_put(&params_line, "{\"outside\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &params_line, .text = outside_file,
               .length = CLI_UNITY_LENGTH(outside_file));
    mmgr_line_put(&params_line, "}");
    TEST_ASSERT_TRUE(EMBED_CALL(lsp_err_msg_length.notify, LspErrMsgLengthCfg, .lsp = server, .method = "orior/box",
                                .params = params, .length = params_line.at, .err_msg = &err_msg));
    VerbaLinea complaint = {complaint_text, capacity, 0ULL};
    const unsigned long long until = clock_milliseconds() + 10000ULL;
    int notified = 0;
    while (!notified && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
        complaint.at = 0ULL;
        EMBED_CALL(lsp_path_out.complaint, LspPathOutCfg, .lsp = server, .out = &complaint);
        (void)mmgr_line_finish(&complaint);
        notified =
            cellul.find(&(CatenaFinitaCfg){
                .src = complaint_text, .cap = complaint.at, .other = "box: ", .other_cap = POOL_BYTES}) != EMBED_NULL;
    }
    *alive = EMBED_CALL(lsp_context.alive, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
}

void test_a_servers_end_is_known(void)
{
    ended_run_result();
    TEST_ASSERT_TRUE(s_ended_started);
    TEST_ASSERT_FALSE(s_ended_alive_after);
}

void test_what_an_ended_server_had_open_is_recorded(void)
{
    ended_run_result();
    CLI_TEST_ASSERT_TEXT(s_open_requested, s_open_text, s_open_size);
}

void test_the_last_thing_an_ended_server_wrote_is_recorded(void)
{
    ended_run_result();
    CLI_TEST_ASSERT_TEXT("ending as requested", s_ended_complaint, s_ended_complaint_size);
}

void test_a_file_open_stores_its_uri_in_a_cell_released_as_the_server_is(void)
{
    ended_run_result();
    TEST_ASSERT_GREATER_THAN_UINT64(s_in_use_closed, s_in_use_open);
    TEST_ASSERT_LESS_THAN_UINT64(s_in_use_open, s_in_use_released);
}

void test_a_server_is_shared_while_a_caller_has_it(void)
{
    char dir[PATH_MAX_LEN];
    Lsp *const server = server_started("shared", EMBED_NULL, EMBED_NULL, dir);
    TEST_ASSERT_NOT_NULL(server);
    const int alone = EMBED_CALL(lsp_context.shared, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = server);
    const int shared = EMBED_CALL(lsp_context.shared, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    const int after = EMBED_CALL(lsp_context.shared, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    TEST_ASSERT_FALSE(alone);
    TEST_ASSERT_TRUE(shared);
    TEST_ASSERT_FALSE(after);
}

void test_a_requests_answer_is_the_message_returned_its_result_ended_by_a_0(void)
{
    char dir[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    Lsp *const server = server_started("lsp_passed", request_answered_null, EMBED_NULL, dir);
    TEST_ASSERT_NOT_NULL(server);
    LspAnswer answer;
    TEST_ASSERT_TRUE(EMBED_CALL(lsp_err_msg_length.request, LspErrMsgLengthCfg, .lsp = server, .method = "orior/echo",
                                .params = "[1,2]", .length = 5ULL, .wait = 5000ULL, .answer = &answer,
                                .err_msg = &err_msg));
    TEST_ASSERT_NOT_NULL(answer.message);
    TEST_ASSERT_TRUE(answer.text > answer.message);
    CLI_TEST_ASSERT_TEXT("[1, 2]", answer.text, answer.size);
    TEST_ASSERT_EQUAL_CHAR('\0', answer.text[answer.size]);
    g_platform_guard->buf_release(answer.message, g_servers_owner);
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
}

void test_an_answers_cell_stays_allocated_until_the_caller_releases_it(void)
{
    char dir[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    Lsp *const server = server_started("lsp_passed", request_answered_null, EMBED_NULL, dir);
    TEST_ASSERT_NOT_NULL(server);
    const unsigned long long before = mmgr_owner_in_use(g_servers_owner);
    LspAnswer answer;
    TEST_ASSERT_TRUE(EMBED_CALL(lsp_err_msg_length.request, LspErrMsgLengthCfg, .lsp = server, .method = "orior/echo",
                                .params = "[1,2]", .length = 5ULL, .wait = 5000ULL, .answer = &answer,
                                .err_msg = &err_msg));
    TEST_ASSERT_GREATER_THAN_UINT64(before, mmgr_owner_in_use(g_servers_owner));
    g_platform_guard->buf_release(answer.message, g_servers_owner);
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_servers_owner));
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
}

void test_a_request_the_server_refuses_returns_nothing_and_records_its_reason(void)
{
    char dir[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    Lsp *const server = server_started("lsp_passed", request_answered_null, EMBED_NULL, dir);
    TEST_ASSERT_NOT_NULL(server);
    const unsigned long long before = mmgr_owner_in_use(g_servers_owner);
    LspAnswer answer;
    TEST_ASSERT_FALSE(EMBED_CALL(lsp_err_msg_length.request, LspErrMsgLengthCfg, .lsp = server,
                                 .method = "orior/refuse", .params = "null", .length = 4ULL, .wait = 5000ULL,
                                 .answer = &answer, .err_msg = &err_msg));
    TEST_ASSERT_NULL(answer.message);
    TEST_ASSERT_FALSE(answer.timed_out);
    (void)mmgr_line_finish(&err_msg);
    // the failure names the last line of the server's errors
    char complaint_text[LSP_COMPLAINT];
    VerbaLinea complaint = {complaint_text, EMBED_SIZEOF(complaint_text), 0ULL};
    EMBED_CALL(lsp_path_out.complaint, LspPathOutCfg, .lsp = server, .out = &complaint);
    (void)mmgr_line_finish(&complaint);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("refused", why, complaint_text);
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_servers_owner));
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
}

// a method that the server does not answer: the request ends at its wait, and its answer marks the time out
void test_a_request_the_server_does_not_answer_returns_nothing_and_marks_its_time_out(void)
{
    char dir[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    Lsp *const server = server_started("lsp_passed", request_answered_null, EMBED_NULL, dir);
    TEST_ASSERT_NOT_NULL(server);
    LspAnswer answer;
    TEST_ASSERT_FALSE(EMBED_CALL(lsp_err_msg_length.request, LspErrMsgLengthCfg, .lsp = server,
                                 .method = "orior/unanswered", .params = "null", .length = 4ULL, .wait = 300ULL,
                                 .answer = &answer, .err_msg = &err_msg));
    TEST_ASSERT_NULL(answer.message);
    TEST_ASSERT_TRUE(answer.timed_out);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, err_msg.at);
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
}

void test_a_method_outside_the_servers_table_is_dropped_logged_and_refused_as_method_not_found(void)
{
    char home[PATH_MAX_LEN];
    char dir[PATH_MAX_LEN];
    char log_path[PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("lsp_stray_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home));
    EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_received_size, .value = 0u);
    Lsp *const server = server_started("lsp_stray", method_recorded, EMBED_NULL, dir);
    TEST_ASSERT_NOT_NULL(server);
    TEST_ASSERT_TRUE(EMBED_CALL(lsp_err_msg_length.notify, LspErrMsgLengthCfg, .lsp = server, .method = "orior/stray",
                                .params = "null", .length = 4ULL, .err_msg = &err_msg));
    char complaint_text[LSP_COMPLAINT * 2u];
    VerbaLinea complaint = {complaint_text, EMBED_SIZEOF(complaint_text), 0ULL};
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    int refused = 0;
    int listed = 0;
    while ((!refused || !listed) && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
        complaint.at = 0ULL;
        EMBED_CALL(lsp_path_out.complaint, LspPathOutCfg, .lsp = server, .out = &complaint);
        (void)mmgr_line_finish(&complaint);
        refused =
            cellul.find(&(CatenaFinitaCfg){
                .src = complaint_text, .cap = complaint.at, .other = "refused", .other_cap = POOL_BYTES}) != EMBED_NULL;
        listed = EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg, .word = &s_received_size) != 0u;
    }
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    CLI_TEST_ASSERT_CONTAINS("refused -32601", complaint_text);
    CLI_TEST_ASSERT_TEXT("orior/listed|", s_received,
                         EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg, .word = &s_received_size));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = home, .relative = "confinement.jsonl", .joined = log_path);
    char logged[1024];
    const unsigned long long size = qry_member_file_read(log_path, (unsigned char *)logged, EMBED_SIZEOF(logged) - 1u);
    TEST_ASSERT_TRUE(size != QRY_MEMBER_UNREAD);
    logged[size] = '\0';
    CLI_TEST_ASSERT_CONTAINS("\"event\":\"dropped\"", logged);
    CLI_TEST_ASSERT_CONTAINS("\"detail\":\"orior/unlisted\"", logged);
}

void test_a_server_and_its_child_run_in_its_box_with_no_write_outside_it_and_no_network(void)
{
    char complaint_text[LSP_COMPLAINT * 2u];
    int alive = 0;
    box_complaint_read("lsp_box", "lsp_box_outside", 0, complaint_text, EMBED_SIZEOF(complaint_text), &alive);
    // Linux and macOS hold the box to its folders and refuse the network. Windows holds it to its job (platform.h)
#if defined(_WIN32)
    CLI_TEST_ASSERT_CONTAINS("box: child ran, outside written, network opened", complaint_text);
#else
    CLI_TEST_ASSERT_CONTAINS("box: child ran, outside refused, network refused", complaint_text);
#endif
    TEST_ASSERT_TRUE(alive);
}

void test_a_server_writes_a_folder_that_its_box_lists_beside_its_own(void)
{
    char complaint_text[LSP_COMPLAINT * 2u];
    int alive = 0;
    box_complaint_read("lsp_box_more", "lsp_box_more_outside", 1, complaint_text, EMBED_SIZEOF(complaint_text), &alive);
    // Each system lets the server write the folder that the box lists. Linux and macOS still refuse the network
    // (platform.h)
#if defined(_WIN32)
    CLI_TEST_ASSERT_CONTAINS("box: child ran, outside written, network opened", complaint_text);
#else
    CLI_TEST_ASSERT_CONTAINS("box: child ran, outside written, network refused", complaint_text);
#endif
    TEST_ASSERT_TRUE(alive);
}
