// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_debug.c: a kernel's next run of a file's code, made ready for the debugger under that file's name. From the
// first ask, debugpy listens in the kernel's process.
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/develop/jupyter/jupyter_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// The jobs that get a kernel ready to debug, one at a time, on a claim and job ring of their own
static JobRing s_debug_ready_jobs = JOB_RING_INIT(s_debug_ready_jobs);

// `run` with `context` run as one job of the debug ring
static void cli_debug_ready_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_debug_ready_jobs, run, context);
}

// how long the kernel has to ready the run, in milliseconds
#define CLI_KERNEL_DEBUG_WAIT 30000ULL

// The kernel's next run of the code that `{file}` contains, named by that file, in place of the name that the kernel
// gives a cell. A breakpoint set in the file stops it. A run of other code keeps the kernel's own name. The first run
// of that code puts the kernel's own name back
static const char s_debug_next[] =
    "def _orior_named(raw_code, transformed_code, number, _shell=get_ipython(), _file={file}, "
    "_named=type(get_ipython().compile).get_code_name):\n"
    "    with open(_file, encoding=\"utf-8\") as source:\n"
    "        meant = source.read()\n"
    "    if raw_code.replace(\"\\r\\n\", \"\\n\") != meant.replace(\"\\r\\n\", \"\\n\"):\n"
    "        return _named(_shell.compile, raw_code, transformed_code, number)\n"
    "    del _shell.compile.get_code_name\n"
    "    return _file\n"
    "get_ipython().compile.get_code_name = _orior_named\n"
    "del _orior_named\n";

typedef struct
{
    const Json *json;
    unsigned int node;
    const char *first;
    const char *second;
    VerbaLinea *err_msg;
    const char *text;
    unsigned int *port;
    JupyterKernel *kernel;
    const Json *reply_json;
    unsigned int root;
    const char *file;
} JupyterDebugCtx;
// the string a path of members names under `node`, EMBED_NULL where it names none or no string
EMBED_INLINE const char *jupyter_string_at(const JupyterDebugCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                           .object = node, .name = args->first);
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                      .node = (args->second != EMBED_NULL)
                                  ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = member, .name = args->second)
                                  : member,
                      .length_pointer = EMBED_NULL);
}

// an error a reply gives written as `ename: evalue`
EMBED_INLINE void jupyter_fail(const JupyterDebugCtx *args)
{
    const char *const name = EMBED_CALL(jupyter_string_at, JupyterDebugCtx, .json = args->json, .node = args->node,
                                        .first = "ename", .second = EMBED_NULL);
    const char *const value = EMBED_CALL(jupyter_string_at, JupyterDebugCtx, .json = args->json, .node = args->node,
                                         .first = "evalue", .second = EMBED_NULL);
    mmgr_line_put(args->err_msg, (name != EMBED_NULL) ? name : command_line_message("jupyter-debug.error"));
    mmgr_line_put(args->err_msg, ": ");
    mmgr_line_put(args->err_msg, (value != EMBED_NULL) ? value : "");
}

// a whole text read as a port, a + before it as Rust takes one: 1, or 0 where it reads as none
EMBED_INLINE int jupyter_port_read(const JupyterDebugCtx *args)
{
    const char *text = args->text;
    unsigned int *port = args->port;
    unsigned long long start = 0ULL;
    unsigned long long end = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
    start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = start, .size = end,
                       .set = " \t\n\r");
    end = (start + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = text + start,
                              .at = end - start, .set = " \t\n\r"));
    start += ((start < end) && (text[start] == '+')) ? 1ULL : 0ULL;
    unsigned int value = 0u;
    for (unsigned long long at = start; at < end; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]})))
        {
            return 0;
        }
        value = (value * 10u) + (unsigned int)(text[at] - '0');
        if (value > 65535u)
        {
            return 0;
        }
    }
    *port = value;
    return start < end;
}

// what the reply to the request to get ready reports, read into `json` at `root`: the port that debugpy listens at. 1,
// or 0 with why
EMBED_INLINE int jupyter_reply_read(const JupyterDebugCtx *args)
{
    JupyterKernel *kernel = args->kernel;
    unsigned int *port = args->port;
    const char *const displayed = EMBED_CALL(jupyter.display_name, JupyterCfg, .kernel_read = kernel);
    const Json json = *args->reply_json;
    const unsigned int content = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = args->root, .name = "content");
    const char *const status = EMBED_CALL(jupyter_string_at, JupyterDebugCtx, .json = &json, .node = content,
                                          .first = "status", .second = EMBED_NULL);
    if ((status == EMBED_NULL) || (!cellul.eq(&(CatenaFinitaCfg){.src = status, .other = "ok", .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "jupyter-debug.cannot-name-cell-s",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"displayed"},
                                               .values = (const char *const[]){displayed},
                                               .count = 1u});
        EMBED_CALL(jupyter_fail, JupyterDebugCtx, .json = &json, .node = content, .err_msg = args->err_msg);
        return 0;
    }
    if (kernel->listening)
    {
        *port = kernel->debug_port;
        return 1;
    }
    const unsigned int listened =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                   .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                        .object = content, .name = "user_expressions"),
                   .name = "port");
    const char *const listened_status = EMBED_CALL(jupyter_string_at, JupyterDebugCtx, .json = &json, .node = listened,
                                                   .first = "status", .second = EMBED_NULL);
    if ((listened_status == EMBED_NULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = listened_status, .other = "ok", .cap = POOL_BYTES})))
    {
        const char *const name = EMBED_CALL(jupyter_string_at, JupyterDebugCtx, .json = &json, .node = listened,
                                            .first = "ename", .second = EMBED_NULL);
        if ((name != EMBED_NULL) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "ModuleNotFoundError", .cap = POOL_BYTES})))
        {
            const char *const python = (kernel->spec.argv_count > 0u)
                                           ? EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx,
                                                        .spec = &kernel->spec, .at = kernel->spec.argv[0])
                                           : "python";
            command_line_message_put(&(MessageCfg){.id = "jupyter-debug.no-debugpy-m-pip",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"displayed", "python"},
                                                   .values = (const char *const[]){displayed, python},
                                                   .count = 2u});
            return 0;
        }
        command_line_message_put(&(MessageCfg){.id = "jupyter-debug.debugpy-did-not-listen",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"displayed"},
                                               .values = (const char *const[]){displayed},
                                               .count = 1u});
        EMBED_CALL(jupyter_fail, JupyterDebugCtx, .json = &json, .node = listened, .err_msg = args->err_msg);
        return 0;
    }
    const char *const plain = EMBED_CALL(jupyter_string_at, JupyterDebugCtx, .json = &json, .node = listened,
                                         .first = "data", .second = "text/plain");
    unsigned int listening = 0u;
    if ((plain == EMBED_NULL) || !EMBED_CALL(jupyter_port_read, JupyterDebugCtx, .text = plain, .port = &listening))
    {
        mmgr_line_put(args->err_msg, command_line_message("jupyter-debug.debugpy-did-not-give"));
        return 0;
    }
    kernel->debug_port = listening;
    kernel->listening = 1;
    *port = listening;
    return 1;
}

// the request to get ready, sent to the kernel, and its reply read, as one job of the debug ring
EMBED_INLINE int jupyter_debug_request_run(const JupyterDebugCtx *args)
{
    JupyterKernel *kernel = args->kernel;
    VerbaLinea *err_msg = args->err_msg;
    char text[16384];
    char content[32768];
    VerbaLinea code = {text, EMBED_SIZEOF(text), 0ULL};
    const char *const mark = cellul.find(
        &(CatenaFinitaCfg){.src = s_debug_next, .cap = POOL_BYTES, .other = "{file}", .other_cap = POOL_BYTES});
    mmgr_line_put_n(&code, s_debug_next, (unsigned long long)(mark - s_debug_next));
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &code, .text = args->file,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}));
    mmgr_line_put(&code, mark + 6);
    VerbaLinea content_line = {content, EMBED_SIZEOF(content), 0ULL};
    mmgr_line_put(&content_line, "{\"code\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &content_line, .text = code.out,
               .length = code.at);
    mmgr_line_put(&content_line, ",\"silent\":true,\"store_history\":false,\"user_expressions\":");
    mmgr_line_put(&content_line,
                  kernel->listening ? "{}" : "{\"port\":\"__import__('debugpy').listen(('127.0.0.1', 0))[1]\"}");
    mmgr_line_put(&content_line, ",\"allow_stdin\":false,\"stop_on_error\":false}");
    const unsigned long long length = content_line.at;
    // The quote of the code at most doubles a byte, and the template's 480 bytes double only 25. Thus the code's 16384
    // bytes take at most 32482 of the content's 32768, and the content fits wherever the code does
    if (!mmgr_line_ok(&code) || !mmgr_line_ok(&content_line)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        command_line_message_put(&(MessageCfg){.id = "jupyter-debug.path-too-long",
                                               .out = err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
        return 0;
    }
    VerbaLinea reply = {kernel->debug_reply, KERNEL_REPLY_CAPACITY, 0ULL};
    if (!EMBED_CALL(jupyter_err_msg.request, JupyterErrMsgCfg, .kernel = kernel, .channel = "shell",
                    .msg_type = "execute_request", .content = content, .length = length, .wait = CLI_KERNEL_DEBUG_WAIT,
                    .reply = &reply, .err_msg = err_msg))
    {
        return 0;
    }
    // the reply read into a tree taken to its size and given back
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = reply.out, .size = reply.at, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &unread, .owner = g_notebook_owner);
    const int read = EMBED_CALL(jupyter_reply_read, JupyterDebugCtx, .kernel = kernel, .reply_json = &json,
                                .root = root, .port = args->port, .err_msg = err_msg);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return read;
}

// One call of jupyter_debug_request as a job of the debug_ready: its arguments, and its result as the job ends
typedef struct
{
    const JupyterDebugCtx *args;
    int result;
} CliDebugReadyJobJupyterDebugRequest;

// the job of jupyter_debug_request, run by the thread that holds the claim of the debug_ready
static void jupyter_debug_request_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliDebugReadyJobJupyterDebugRequest *const call = (CliDebugReadyJobJupyterDebugRequest *)context;
    call->result = jupyter_debug_request_run(call->args);
}

EMBED_INLINE int jupyter_debug_request(const JupyterDebugCtx *args)
{
    CliDebugReadyJobJupyterDebugRequest call = {args, 0};
    cli_debug_ready_run(jupyter_debug_request_job, &call);
    return call.result;
}

int jupyter_debug_next(const JupyterErrMsgKernelFileCfg *args)
{
    const int requested = EMBED_CALL(jupyter_debug_request, JupyterDebugCtx, .kernel = args->kernel, .file = args->file,
                                     .port = args->port, .err_msg = args->err_msg);
    return requested;
}
