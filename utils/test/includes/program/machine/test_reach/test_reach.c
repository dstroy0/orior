// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_reach.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/reach.c
//
// A command line finds the window on its tree, and the window answers. The first command line that finds the interface
// of a window closed takes away the file of that window. On POSIX, only its owner can read the stored file
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/network/comms/comms.h"
#include "includes/network/comms/interface.h"
#include "includes/program/machine/reach.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#if !defined(_WIN32)
#include "includes/platform/posix/posix_kernel.h"
#endif

static const char *const s_on[1] = {"on"};

static const char *const s_off[1] = {"off"};

static char s_window[COMMS_KEY];

static char s_persistent_key[COMMS_KEY];

static char s_address[PATH_MAX_LEN];

static char s_home[PATH_MAX_LEN];

static char s_tree[PATH_MAX_LEN];

static char s_error[512];

static VerbaLinea s_err_msg;

static unsigned int s_listener;

static ReachAnswer s_answer;

// the first byte of the answer of the window
static char s_mark;

// The answer of the window to a command, on `answer/` and the id of the command. Its text is the menu, the command and
// the first word. The bytes of a command are its id, menu, command and words, each with a 0 at its end
static int command_answered(const CommsRecvCfg *args)
{
    const char *const id = args->body;
    const char *const menu = id + CLI_UNITY_LENGTH(id) + 1u;
    const char *const command = menu + CLI_UNITY_LENGTH(menu) + 1u;
    const char *const first = command + CLI_UNITY_LENGTH(command) + 1u;
    char answer_channel[NAME_MAX_LEN];
    VerbaLinea channel_line = {answer_channel, EMBED_SIZEOF(answer_channel), 0ULL};
    mmgr_line_put(&channel_line, "answer/");
    mmgr_line_put(&channel_line, id);
    (void)mmgr_line_finish(&channel_line);
    char reply[512];
    VerbaLinea out = {reply, EMBED_SIZEOF(reply), 0ULL};
    mmgr_line_ch(&out, s_mark);
    mmgr_line_put(&out, menu);
    mmgr_line_ch(&out, ' ');
    mmgr_line_put(&out, command);
    mmgr_line_ch(&out, ' ');
    mmgr_line_put(&out, first);
    unsigned long long delivered = 0ULL;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = s_window, .channel = answer_channel,
                     .body = reply, .size = out.at, .delivered = &delivered, .err_msg = &err_msg);
    return 1;
}

// a file of the folder counted
static void file_counted(const EachNameIsFolderCfg *args)
{
    unsigned int *const count = args->context;
    *count += args->is_folder ? 0u : 1u;
}

// the windows stored in the home: how many
static unsigned int stored_windows(void)
{
    char windows[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows", .joined = windows);
    unsigned int count = 0u;
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = windows,
                     .each = file_counted, .context_bytess = &count);
    return count;
}

// the interface opened and the window and the command line registered, once for the process
static void ipc_opened(void)
{
    static const char *const s_command[1] = {"command"};
    static const char *const s_answers[1] = {"answer/*"};
    static int s_opened;
    if (!s_opened)
    {
        TEST_ASSERT_TRUE(
            EMBED_CALL(comms_ipc_address.open, IpcAddressCfg, .address = s_address, .err_msg = &s_err_msg));
        TEST_ASSERT_TRUE(EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = "window", .has_process = 0,
                                    .process = 0u, .listen = s_command, .listens = 1u, .send_grant = s_answers,
                                    .send_grants = 1u, .key_out = s_window, .err_msg = &s_err_msg));
        TEST_ASSERT_TRUE(EMBED_CALL(comms_name.register_persistent, CommsNameCfg, .name = "command line",
                                    .listen = s_answers, .listens = 1u, .send_grant = s_command, .send_grants = 1u,
                                    .key_out = s_persistent_key, .err_msg = &s_err_msg));
        s_opened = 1;
    }
}

// a window stored on the tree, which answers commands
static void window_answering(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 1u, .root = s_tree,
                                .address = s_address, .key = s_persistent_key, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = s_window, .channel = "command",
                                .queued = 0, .recv = command_answered, .context = EMBED_NULL, .listener = &s_listener,
                                .err_msg = &s_err_msg));
}

// a window on the tree stored behind a closed interface
static void window_closed(void)
{
    char closed[PATH_MAX_LEN];
#if defined(_WIN32)
    static const char s_pipe[] = "\\\\.\\pipe\\orior-comms-gone-0";
    memor.cpy(&(MemoriaCfg){.dst = closed, .src = s_pipe, .bytes = EMBED_SIZEOF(s_pipe)});
#else
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "interface", .joined = closed);
#endif
    (void)EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 2u, .root = s_tree, .address = closed,
                     .key = "00", .err_msg = &s_err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_answer, .val = 0, .bytes = EMBED_SIZEOF(s_answer)});
    ipc_opened();
    cli_unity_folder("reach", s_home);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "tree", .joined = s_tree);
    s_listener = 0u;
    s_mark = REACH_DONE;
}

void tearDown(void)
{
    if (s_listener != 0u)
    {
        EMBED_CALL(comms_listener.unlisten, CommsListenerCfg, .listener_value = s_listener);
    }
}

void test_a_window_on_the_tree_answers(void)
{
    window_answering();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                             .menu = "view", .command = "word-wrap", .request = s_on, .count = 1u,
                                             .answer = &s_answer, .err_msg = &s_err_msg),
                                  s_error);
    TEST_ASSERT_TRUE(s_answer.done);
    TEST_ASSERT_EQUAL_STRING("view word-wrap on", s_answer.text);
}

void test_a_command_of_another_program_is_none_of_the_window(void)
{
    window_answering();
    s_mark = REACH_OTHER;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                        .menu = "view", .command = "word-wrap", .request = s_on, .count = 1u,
                                        .answer = &s_answer, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(s_answer.other);
    TEST_ASSERT_FALSE(s_answer.done);
    s_mark = REACH_REFUSED;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                        .menu = "view", .command = "word-wrap", .request = s_on, .count = 1u,
                                        .answer = &s_answer, .err_msg = &s_err_msg));
    TEST_ASSERT_FALSE(s_answer.other);
}

void test_no_window_answers_on_another_tree(void)
{
    char other[PATH_MAX_LEN];
    window_answering();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "other", .joined = other);
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = other,
                                         .menu = "view", .command = "word-wrap", .request = EMBED_NULL, .count = 0u,
                                         .answer = &s_answer, .err_msg = &s_err_msg));
}

void test_the_only_window_answers_with_no_tree_named(void)
{
    window_answering();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = EMBED_NULL,
                                             .menu = "view", .command = "word-wrap", .request = s_off, .count = 1u,
                                             .answer = &s_answer, .err_msg = &s_err_msg),
                                  s_error);
}

void test_a_window_is_stored(void)
{
    window_closed();
    TEST_ASSERT_EQUAL_UINT(1u, stored_windows());
}

void test_a_window_whose_ipc_is_closed_does_not_answer(void)
{
    window_closed();
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                         .menu = "file", .command = "save", .request = EMBED_NULL, .count = 0u,
                                         .answer = &s_answer, .err_msg = &s_err_msg));
}

void test_a_window_whose_ipc_is_closed_is_forgotten(void)
{
    window_closed();
    (void)EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree, .menu = "file",
                     .command = "save", .request = EMBED_NULL, .count = 0u, .answer = &s_answer, .err_msg = &s_err_msg);
    TEST_ASSERT_EQUAL_UINT(0u, stored_windows());
}

void test_posix_the_stored_file_is_readable_only_by_its_owner(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("POSIX file modes");
#else
    char path[PATH_MAX_LEN];
    KernelFacts file;
    (void)EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 3u, .root = EMBED_NULL,
                     .address = "a", .key = "k", .err_msg = &s_err_msg);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows/3.window", .joined = path);
    TEST_ASSERT_EQUAL_INT(0, kernel_stat(path, &file));
    TEST_ASSERT_EQUAL_UINT(0600u, file.st_mode & 0777u);
#endif
}

void test_posix_the_stored_folder_is_readable_only_by_its_owner(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("POSIX file modes");
#else
    char path[PATH_MAX_LEN];
    KernelFacts folder;
    (void)EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 3u, .root = EMBED_NULL,
                     .address = "a", .key = "k", .err_msg = &s_err_msg);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows", .joined = path);
    TEST_ASSERT_EQUAL_INT(0, kernel_stat(path, &folder));
    TEST_ASSERT_EQUAL_UINT(0700u, folder.st_mode & 0777u);
#endif
}
