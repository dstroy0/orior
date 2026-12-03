// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_containers_pane.c: the Containers pane's list, read on its thread from a fake docker and a fake kubectl.
//
// - The fakes are one Python file that the test writes. ORIOR_DOCKER and ORIOR_KUBECTL name it, with its kind.
// - docker's list gives each container its image, its status and whether it runs.
// - kubectl's list gives each pod its namespace, its containers and its phase.
// - A start runs before the list comes again, and an act that fails keeps the list and reports why.
// - A row's menu holds the commands of its kind, and a text past its bytes keeps its record out
// - The command lines of logs, a terminal and a command name the container, or the pod with its namespace and container
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/deploy/containers_pane.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[CLI_PATH_MAX_LEN];

// The fake tool. Its first word is its kind. docker's ps writes a JSON object a line. A start of db writes started.txt,
// and db runs while it is there. An act on `missing` fails. kubectl's get writes one object with its pods in `items`
static const char s_fake[] =
    "import os, sys\n"
    "here = os.path.dirname(os.path.abspath(__file__))\n"
    "started = os.path.join(here, 'started.txt')\n"
    "kind, words = sys.argv[1], sys.argv[2:]\n"
    "long = 'x' * 200\n"
    "if kind == 'docker' and words[0] == 'ps':\n"
    "    print('{\"Names\":\"web\",\"Image\":\"nginx:1\",\"State\":\"running\",\"Status\":\"Up 2 hours\"}')\n"
    "    if os.path.exists(started):\n"
    "        print('{\"Names\":\"db\",\"Image\":\"postgres:16\",\"State\":\"running\",\"Status\":\"Up 1 second\"}')\n"
    "    else:\n"
    "        print('{\"Names\":\"db\",\"Image\":\"postgres:16\",\"State\":\"exited\",\"Status\":\"Exited (0) 3 "
    "minutes ago\"}')\n"
    "    print('{\"Names\":\"' + long + '\",\"Image\":\"a\",\"State\":\"running\",\"Status\":\"Up\"}')\n"
    "elif kind == 'docker':\n"
    "    if words[1] == 'missing':\n"
    "        sys.stderr.write('Error response from daemon: No such container: missing\\n')\n"
    "        sys.exit(1)\n"
    "    if words[0] == 'start' and words[1] == 'db':\n"
    "        open(started, 'w').write('db')\n"
    "else:\n"
    "    print('{\"items\":[{\"metadata\":{\"name\":\"web-7f\",\"namespace\":\"shop\"},\"spec\":{\"containers\":"
    "[{\"name\":\"web\"},{\"name\":\"proxy\"}]},\"status\":{\"phase\":\"Running\"}},{\"metadata\":{\"name\":"
    "\"job-1\",\"namespace\":\"batch\"},\"spec\":{\"containers\":[{\"name\":\"run\"}]},\"status\":{\"phase\":"
    "\"Succeeded\"}}]}')\n";

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// The variable's text that runs the fake as `kind`: the Python of ORIOR_TEST_PYTHON, then the fake and the kind, each
// path in single quotes. Unity ignores the test where ORIOR_TEST_PYTHON names no Python
static void fake_line(char *text, unsigned long long capacity, const char *kind)
{
    char python[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TEST_PYTHON",
                    .value_out = python, .capacity = sizeof(python)))
    {
        TEST_IGNORE_MESSAGE("ORIOR_TEST_PYTHON names no Python to run the fake tool");
    }
    VerbaLinea line = {text, capacity, 0ULL};
    mmgr_line_ch(&line, '\'');
    mmgr_line_put(&line, python);
    mmgr_line_put(&line, "' -I '");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/fake.py' ");
    mmgr_line_put(&line, kind);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
}

// the fake written, and ORIOR_DOCKER and ORIOR_KUBECTL set to run it with its kind
static void fake_named(void)
{
    cli_unity_folder("containers_pane_tree", s_root);
    cli_unity_file(s_root, "fake.py", s_fake);
    static char s_docker[(2u * CLI_PATH_MAX_LEN) + 64u];
    static char s_kubectl[(2u * CLI_PATH_MAX_LEN) + 64u];
    fake_line(s_docker, sizeof(s_docker), "docker");
    fake_line(s_kubectl, sizeof(s_kubectl), "kubectl");
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_DOCKER", .value = s_docker));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_KUBECTL", .value = s_kubectl));
}

// 1 where the menu's own rows hold the command `command` with the args `words`
static int own_has(const char *command, const char *words)
{
    for (unsigned int at = 0u; at < cli_menus_own_count(); at += 1u)
    {
        CliItem row;
        if (cli_menus_own_read(&(CliMenusCfg){.at = at, .item = &row}) && (row.command != NULL) &&
            (row.args != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = row.command, .other = command, .cap = 64ULL}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row.args, .other = words, .cap = 512ULL}))
        {
            return 1;
        }
    }
    return 0;
}

// the job that is out waited for on its ticket, and its list taken: 1 where the step took it
static int run_taken(void)
{
    EMBED_CALL(cli_containers_pane.waited, CliContainersPaneCfg, .kind = 0u);
    return EMBED_CALL(cli_containers_pane.step, CliContainersPaneCfg, .kind = 0u);
}

// the pane's status line, ignored where the system has no python to run the fake
static CliContainersPaneStatus status_read(void)
{
    CliContainersPaneStatus status;
    EMBED_CALL(cli_containers_pane.status, CliContainersPaneCfg, .status_out = &status);
    if (status.failed && cellul.starts(&(CatenaFinitaCfg){.src = status.text, .other = "python is not found",
                                                          .cap = status.length + 1ULL}))
    {
        TEST_IGNORE_MESSAGE("the system has no python to run the fake tool");
    }
    return status;
}

// the pane begun on Docker, and its first list read through the first look at its rows
static void docker_read(void)
{
    fake_named();
    EMBED_CALL(cli_containers_pane.begin, CliContainersPaneCfg, .woken = NULL);
    EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg, .kind = CLI_CONTAINERS_DOCKER);
    TEST_ASSERT_TRUE(run_taken());
}

void test_docker_lists_each_container_with_its_image_status_and_run(void)
{
    docker_read();
    const CliContainersPaneStatus status = status_read();
    TEST_ASSERT_FALSE(status.failed);
    TEST_ASSERT_EQUAL_STRING("Docker: 2 containers, 1 runs, 1 out of the list, a text past its bytes", status.text);
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_containers_pane.rows, CliContainersPaneCfg, .kind = 0u));
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 0u, .row = &row));
    TEST_ASSERT_EQUAL_UINT(CLI_CONTAINERS_ROW_ITEM, row.type);
    TEST_ASSERT_EQUAL_STRING("web", row.text);
    TEST_ASSERT_EQUAL_STRING("nginx:1", row.second);
    TEST_ASSERT_EQUAL_STRING("Up 2 hours", row.third);
    TEST_ASSERT_TRUE(row.running);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 1u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("db", row.text);
    TEST_ASSERT_FALSE(row.running);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 2u, .row = &row));
}

void test_kubectl_lists_each_pod_with_its_containers_and_phase(void)
{
    docker_read();
    EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg, .kind = CLI_CONTAINERS_PODS);
    TEST_ASSERT_TRUE(run_taken());
    const CliContainersPaneStatus status = status_read();
    TEST_ASSERT_EQUAL_STRING("Kubernetes: 2 pods, 1 runs", status.text);
    TEST_ASSERT_EQUAL_UINT(CLI_CONTAINERS_PODS, status.kind);
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 0u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("shop/web-7f", row.text);
    TEST_ASSERT_EQUAL_STRING("web, proxy", row.second);
    TEST_ASSERT_EQUAL_STRING("Running", row.third);
    TEST_ASSERT_EQUAL_STRING("web", row.container);
    TEST_ASSERT_TRUE(row.running);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 1u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("batch/job-1", row.text);
    TEST_ASSERT_FALSE(row.running);
}

void test_a_start_runs_before_the_list_comes_again(void)
{
    docker_read();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.act, CliContainersPaneCfg, .name = "db", .act = "start"));
    CliContainersPaneStatus status;
    EMBED_CALL(cli_containers_pane.status, CliContainersPaneCfg, .status_out = &status);
    TEST_ASSERT_TRUE(status.running);
    TEST_ASSERT_EQUAL_STRING("docker start db", status.text);
    // a second run waits for the first to end
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.read, CliContainersPaneCfg, .kind = 0u));
    TEST_ASSERT_TRUE(run_taken());
    status = status_read();
    TEST_ASSERT_FALSE(status.failed);
    TEST_ASSERT_EQUAL_STRING("Docker: 2 containers, 2 run, 1 out of the list, a text past its bytes", status.text);
    CliContainersPaneRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = 1u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("db", row.text);
    TEST_ASSERT_TRUE(row.running);
    TEST_ASSERT_EQUAL_STRING("Up 1 second", row.third);
}

void test_an_act_that_fails_keeps_the_list_and_tells_why(void)
{
    docker_read();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.act, CliContainersPaneCfg, .name = "missing", .act = "stop"));
    TEST_ASSERT_TRUE(run_taken());
    const CliContainersPaneStatus status = status_read();
    TEST_ASSERT_TRUE(status.failed);
    TEST_ASSERT_EQUAL_STRING("Error response from daemon: No such container: missing", status.text);
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_containers_pane.rows, CliContainersPaneCfg, .kind = 0u));
}

void test_a_row_menu_holds_the_commands_of_its_kind(void)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_commands.read, CliCommandsCfg, .err_msg = &err_msg));
    docker_read();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.menu, CliContainersPaneCfg, .at = 0u));
    TEST_ASSERT_TRUE(own_has("container-stop", "web"));
    TEST_ASSERT_FALSE(own_has("container-start", "web"));
    TEST_ASSERT_TRUE(own_has("containers-type", "pods"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.menu, CliContainersPaneCfg, .at = 1u));
    TEST_ASSERT_TRUE(own_has("container-start", "db"));
    EMBED_CALL(cli_containers_pane.kind_set, CliContainersPaneCfg, .kind = CLI_CONTAINERS_PODS);
    TEST_ASSERT_TRUE(run_taken());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.menu, CliContainersPaneCfg, .at = 0u));
    TEST_ASSERT_TRUE(own_has("container-logs", "shop/web-7f\tweb"));
    TEST_ASSERT_FALSE(own_has("container-run", "shop/web-7f"));
}

void test_the_line_puts_the_variable_words_first(void)
{
    fake_named();
    const char *const words[3] = {"logs", "-f", "web"};
    CliContainersLine line;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.line, CliContainersPaneCfg, .kind = CLI_CONTAINERS_DOCKER,
                                .words = words, .count = 3u, .line_out = &line));
    TEST_ASSERT_EQUAL_UINT(7u, line.count);
    TEST_ASSERT_EQUAL_STRING("-I", line.word[1]);
    TEST_ASSERT_EQUAL_STRING("docker", line.word[3]);
    TEST_ASSERT_EQUAL_STRING("web", line.word[6]);
    TEST_ASSERT_NULL(line.word[7]);
}

// The command line of `act` on `words`, `count` of them, with the words after the fake's 4 in `expected`, ended by
// NULL. The fake's fourth word is its kind
static void command_is(const char *act, const char *const *words, unsigned int count, const char *const *expected)
{
    fake_named();
    CliContainersLine line;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = act, .words = words,
                                .count = count, .line_out = &line));
    unsigned int at = 0u;
    while (expected[at] != NULL)
    {
        TEST_ASSERT_EQUAL_STRING(expected[at], line.word[4u + at]);
        at += 1u;
    }
    TEST_ASSERT_EQUAL_UINT(4u + at, line.count);
    TEST_ASSERT_NULL(line.word[line.count]);
}

void test_a_containers_logs_follow_its_last_lines_in_docker(void)
{
    const char *const words[1] = {"web"};
    const char *const expected[] = {"logs", "-f", "--tail", "500", "web", NULL};
    command_is("logs", words, 1u, expected);
}

void test_a_pods_terminal_runs_a_shell_in_its_namespace_and_container(void)
{
    const char *const words[2] = {"shop/web-7f", "web"};
    const char *const expected[] = {"exec", "-it", "-n", "shop", "web-7f", "-c", "web", "--", "sh", NULL};
    command_is("terminal", words, 2u, expected);
}

void test_a_pods_logs_with_no_container_name_none(void)
{
    const char *const words[1] = {"shop/web-7f"};
    const char *const expected[] = {"logs", "-f", "--tail=500", "-n", "shop", "web-7f", NULL};
    command_is("logs", words, 1u, expected);
}

void test_a_command_runs_in_a_container_with_its_words_after(void)
{
    const char *const words[3] = {"db", "ls", "/data"};
    const char *const expected[] = {"exec", "-it", "db", "ls", "/data", NULL};
    command_is("run", words, 3u, expected);
}

void test_a_command_line_refuses_no_name_a_pods_run_and_an_unknown_act(void)
{
    fake_named();
    CliContainersLine line;
    const char *const pod[2] = {"shop/web-7f", "ls"};
    const char *const bare[1] = {"db"};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "logs", .words = NULL,
                                 .count = 0u, .line_out = &line));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "run", .words = pod,
                                 .count = 2u, .line_out = &line));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "run", .words = bare,
                                 .count = 1u, .line_out = &line));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_containers_pane.command, CliContainersPaneCfg, .act = "remove", .words = bare,
                                 .count = 1u, .line_out = &line));
}
