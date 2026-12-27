// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jupyter_debug.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/jupyter/jupyter_debug.c
//
// The request to the kernel is a stand-in, which records what it sends and gives the reply that a case names. So are
// the kernel's display name and the text of its spec. Thus the suite starts no kernel
#include "includes/develop/jupyter/jupyter.h"
#include "includes/develop/jupyter/jupyter_internal.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// whether the request reaches the kernel, the reply that it gives, and the content that it sent
static int s_reached;
static const char *s_reply;
static char s_sent[1u << 16u];

static int request_given(const JupyterErrMsgCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_sent, .src = args->content, .cap = EMBED_SIZEOF(s_sent)});
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(args->content), args->length);
    TEST_ASSERT_EQUAL_STRING("shell", args->channel);
    TEST_ASSERT_EQUAL_STRING("execute_request", args->msg_type);
    if (!s_reached)
    {
        mmgr_line_put(args->err_msg, "the kernel did not answer");
        return 0;
    }
    mmgr_line_put(args->reply, s_reply);
    return 1;
}

static const char *display_given(const JupyterCfg *args)
{
    (void)args;
    return "Python 3";
}

static const char *kernel_text_given(const JupyterSpecCtx *args)
{
    (void)args;
    return "/opt/py/bin/python3";
}

static const JupyterErrMsgNs s_test_request = {.request = request_given};
static const JupyterNs s_test_jupyter = {.display_name = display_given};
static const JupyterSpecNs s_test_spec = {.kernel_text = kernel_text_given};

#define jupyter_err_msg s_test_request
#define jupyter s_test_jupyter
#define jupyter_spec_internal s_test_spec
#include "includes/develop/jupyter/jupyter_debug.c"
#undef jupyter_err_msg
#undef jupyter
#undef jupyter_spec_internal

// ---- the kernel ----

static JupyterKernel s_kernel;
static char s_reply_cell[KERNEL_REPLY_CAPACITY];
static unsigned int s_port;
static char s_why[1u << 16u];
static VerbaLinea s_err_msg;

// the kernel's next run of `file` readied: 1 with the port, or 0 with why
static int readied(const char *file)
{
    return EMBED_CALL(jupyter_debug_next, JupyterErrMsgKernelFileCfg, .kernel = &s_kernel, .file = file,
                      .port = &s_port, .err_msg = &s_err_msg);
}

static const char *said(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    return s_why;
}

// a reply whose content is `content`
static void replies(const char *content)
{
    static char s_text[4096];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, "{\"header\": {}, \"content\": ");
    mmgr_line_put(&line, content);
    mmgr_line_ch(&line, '}');
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    s_reached = 1;
    s_reply = s_text;
}

// a reply that the run went, with the port's expression `port`
static void replies_port(const char *port)
{
    static char s_content[2048];
    VerbaLinea line = {s_content, EMBED_SIZEOF(s_content), 0ULL};
    mmgr_line_put(&line, "{\"status\": \"ok\", \"user_expressions\": {\"port\": ");
    mmgr_line_put(&line, port);
    mmgr_line_put(&line, "}}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    replies(s_content);
}

void setUp(void)
{
    cli_unity_begun();
    s_kernel.listening = 0;
    s_kernel.debug_port = 0u;
    s_kernel.spec.argv_count = 1u;
    s_kernel.debug_reply = s_reply_cell;
    s_reached = 0;
    s_sent[0] = '\0';
    s_port = 0u;
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    s_why[0] = '\0';
}

void tearDown(void)
{
}

// ---- jupyter_debug_next ----

void test_the_first_ask_starts_debugpy_and_reads_its_port(void)
{
    replies_port("{\"status\": \"ok\", \"data\": {\"text/plain\": \" +5678\\n\"}}");
    TEST_ASSERT_TRUE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_UINT(5678u, s_port);
    TEST_ASSERT_TRUE(s_kernel.listening);
    TEST_ASSERT_EQUAL_UINT(5678u, s_kernel.debug_port);
    CLI_TEST_ASSERT_CONTAINS("_file=\\\"/w/a.py\\\"", s_sent);
    CLI_TEST_ASSERT_CONTAINS("\"user_expressions\":{\"port\":\"__import__('debugpy').listen(('127.0.0.1', 0))[1]\"}",
                             s_sent);
    CLI_TEST_ASSERT_CONTAINS("\"silent\":true", s_sent);
}

void test_a_kernel_already_listening_keeps_its_port(void)
{
    s_kernel.listening = 1;
    s_kernel.debug_port = 4321u;
    replies("{\"status\": \"ok\", \"user_expressions\": {}}");
    TEST_ASSERT_TRUE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_UINT(4321u, s_port);
    CLI_TEST_ASSERT_CONTAINS("\"user_expressions\":{}", s_sent);
}

void test_a_run_that_fails_says_the_kernels_error(void)
{
    replies("{\"status\": \"error\", \"ename\": \"AttributeError\", \"evalue\": \"no get_code_name\"}");
    TEST_ASSERT_FALSE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_STRING("Python 3 cannot name a cell's code as its own file, as IPython 8 and later can: "
                             "AttributeError: no get_code_name",
                             said());
}

void test_a_reply_with_no_status_or_error_says_an_error(void)
{
    replies("{}");
    TEST_ASSERT_FALSE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_STRING("Python 3 cannot name a cell's code as its own file, as IPython 8 and later can: error: ",
                             said());
}

void test_a_kernel_with_no_debugpy_says_how_to_install_it(void)
{
    replies_port("{\"status\": \"error\", \"ename\": \"ModuleNotFoundError\", \"evalue\": \"debugpy\"}");
    TEST_ASSERT_FALSE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_STRING("Python 3 has no debugpy: \"/opt/py/bin/python3\" -m pip install debugpy installs it",
                             said());
    TEST_ASSERT_FALSE(s_kernel.listening);
}

void test_a_kernel_with_no_words_names_python(void)
{
    s_kernel.spec.argv_count = 0u;
    replies_port("{\"status\": \"error\", \"ename\": \"ModuleNotFoundError\", \"evalue\": \"debugpy\"}");
    TEST_ASSERT_FALSE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_STRING("Python 3 has no debugpy: \"python\" -m pip install debugpy installs it", said());
}

void test_debugpy_that_does_not_listen_says_why(void)
{
    replies_port("{\"status\": \"error\", \"ename\": \"OSError\", \"evalue\": \"in use\"}");
    TEST_ASSERT_FALSE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_STRING("debugpy did not listen in Python 3: OSError: in use", said());
}

void test_a_reply_with_no_port_says_debugpy_did_not_listen(void)
{
    replies("{\"status\": \"ok\", \"user_expressions\": {}}");
    TEST_ASSERT_FALSE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_STRING("debugpy did not listen in Python 3: error: ", said());
}

void test_a_port_that_is_no_port_says_debugpy_gave_none(void)
{
    static const char *const s_ports[6] = {
        "{\"status\": \"ok\"}",
        "{\"status\": \"ok\", \"data\": {\"text/plain\": \"abc\"}}",
        "{\"status\": \"ok\", \"data\": {\"text/plain\": \"70000\"}}",
        "{\"status\": \"ok\", \"data\": {\"text/plain\": \"  \"}}",
        "{\"status\": \"ok\", \"data\": {\"text/plain\": \"+\"}}",
        "{\"status\": \"ok\", \"data\": {\"text/plain\": 5678}}",
    };
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
        replies_port(s_ports[at]);
        TEST_ASSERT_FALSE(readied("/w/a.py"));
        TEST_ASSERT_EQUAL_STRING("debugpy did not give its port", said());
    }
    TEST_ASSERT_FALSE(s_kernel.listening);
}

void test_a_kernel_that_does_not_answer_says_why(void)
{
    TEST_ASSERT_FALSE(readied("/w/a.py"));
    TEST_ASSERT_EQUAL_STRING("the kernel did not answer", said());
}

void test_a_path_too_long_for_the_code_is_refused(void)
{
    static char s_long[20000];
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_long) - 1u; at += 1u)
    {
        s_long[at] = 'p';
    }
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    TEST_ASSERT_FALSE(readied(s_long));
    CLI_TEST_ASSERT_CONTAINS("is a path that is too long", said());
    TEST_ASSERT_EQUAL_STRING("", s_sent);
}
