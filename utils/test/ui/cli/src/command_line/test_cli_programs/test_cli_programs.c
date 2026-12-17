// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_programs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/cli_programs.c
//
// Its cases come from the first suites test_container, test_debug and test_ssh.
//
// test_container.c: a group's end ends every process its first started and their output, descendants are every process
// under a root and no other, a process dying too often is not restarted, and a container's members end with it while
// what it starts outside does not. The last two run this program again as the head of a container: setUp sees the
// variable and the program ends as the head before any case runs
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/codecs/chacha20/chacha20.h"
#include "includes/codecs/ed25519/x25519.h"
#include "includes/platform/platform.h"
#include "ui/cli/src/command_line/command_line.h"
#include "includes/container/container.h"
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/profile.h"
#include "ui/cli/src/remote/remote_mode.h"
#include "ui/cli/src/remote/remote_programs.h"
#include "ui/cli/src/remote/remote_ssh.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "ui/cli/src/remote/remote_views.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/servers/servers.h"
#include "ui/cli/src/tests/test_runs.h"
#include "includes/text/text.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliProcess s_list_result[1u << 14u];

static char s_output[1u << 16u];

static CliRestarts s_restarts;

static int s_heads_run_result;

static unsigned int s_container_ids;

static int s_member_still;

static int s_outside_alive;

// the words of a program that waits a while, as a server does
static const char *const *waiting_words(void)
{
#if defined(_WIN32)
    static const char *const s_words[5] = {"ping", "-n", "30", "127.0.0.1", NULL};
#else
    static const char *const s_words[3] = {"sleep", "30", NULL};
#endif
    return s_words;
}

// whether the process `id` runs: the system lists it, and on Linux it is no zombie
static int process_alive(unsigned int id)
{
    const unsigned int count =
        EMBED_CALL(cli_capacity_processes_internal.processes_list, CliCapacityProcessesCtx, .processes = s_list_result,
                   .capacity_u32 = sizeof(s_list_result) / sizeof(s_list_result[0]));
    int list_entries = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        list_entries |= s_list_result[at].id == id;
    }
#if defined(__linux__)
    char path[64];
    char stat[512];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, "/proc/");
    mmgr_line_decimal(&line, id, 1u);
    mmgr_line_put(&line, "/stat");
    (void)mmgr_line_finish(&line);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)stat, sizeof(stat) - 1u);
    stat[(size == QRY_MEMBER_UNREAD) ? 0u : size] = '\0';
    const char *const close = EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = stat,
                                         .length_value = CLI_UNITY_LENGTH(stat), .byte = ')');
    list_entries &= (close != NULL) && (close[1] == ' ') && (close[2] != 'Z');
#endif
    return list_entries;
}

// the process `id` waited for to end, up to five seconds: whether it still runs
static int process_still(unsigned int id)
{
    const unsigned long long until = cli_clock_milliseconds() + 5000ULL;
    while (process_alive(id) && (cli_clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 100u);
    }
    return process_alive(id);
}

// what a started process writes to its output read whole into s_output, until its end
static unsigned long long output_read(PlatformProgram *spawned)
{
    unsigned long long size = 0ULL;
    for (;;)
    {
        const unsigned long long piece =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = spawned->out, .piece = s_output + size, .capacity = sizeof(s_output) - 1u - size);
        if (piece == 0ULL)
        {
            break;
        }
        size += piece;
    }
    s_output[size] = '\0';
    return size;
}

// this program run again with `variable` set: the ids its head reports, into `ids`, which is sized for 2: their count
static unsigned int head_run_result(const char *variable, unsigned int *ids)
{
    char program[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                     .capacity_bytes = sizeof(program));
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[1] = {{variable, "1"}};
    PlatformProgram spawned;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &spawned, .words = words,
                    .folder = NULL, .settings = settings, .count = 1u, .detached = 0, .err_msg = &err_msg))
    {
        return 0u;
    }
    (void)output_read(&spawned);
    const long long code = EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &spawned);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
    const char *at = cellul.find(
        &(CatenaFinitaCfg){.src = s_output, .cap = CLI_POOL_BYTES, .other = "ids ", .other_cap = CLI_POOL_BYTES});
    unsigned int count = 0u;
    if ((code != 0LL) || (at == NULL))
    {
        return 0u;
    }
    at += 4;
    // Explicit cast reads the byte as its code point
    while ((count < 2u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)at[0]}))
    {
        ids[count] = 0u;
        // Explicit cast reads the byte as its code point
        for (; ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)at[0]}); at += 1)
        {
            ids[count] = ids[count] * 10u + (unsigned int)(at[0] - '0');
        }
        count += 1u;
        at += (at[0] == ' ') ? 1 : 0;
    }
    return count;
}

// the ids a head reports written to the output, `ids` then each
static void ids_written(const unsigned int *ids, unsigned int count)
{
    char text[64];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "ids");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, ids[at], 1u);
    }
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = text, .length = line.at);
}

// the head of a container. It starts a program that waits inside and one outside, reports their ids and ends. The
// return is the exit code of the process
static int head_code(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!cli_container_init())
    {
        return 1;
    }
    PlatformProgram inside;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &inside, .words = waiting_words(),
                    .folder = NULL, .settings = NULL, .count = 0u, .detached = 0, .err_msg = &err_msg))
    {
        return 1;
    }
    unsigned int ids[2] = {(unsigned int)inside.id, 0u};
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 300u);
    if (!EMBED_CALL(cli_words_id_internal.started_outside, CliWordsIdCtx, .words = waiting_words(), .id = &ids[1]))
    {
        return 1;
    }
    unsigned int members[256];
    const unsigned int count =
        EMBED_CALL(cli_ids_internal.container_members, CliIdsCtx, .ids = members, .capacity_u32 = 256u);
    int lists_inside = 0;
    int lists_outside = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lists_inside |= members[at] == ids[0];
        lists_outside |= members[at] == ids[1];
    }
    if (!lists_inside || lists_outside)
    {
        return 1;
    }
    ids_written(ids, 2u);
#if !defined(_WIN32)
    cli_container_members_end();
#endif
    return 0;
}

// both heads run and what they left recorded, once for the process
static void heads_run_result(void)
{
    if (s_heads_run_result)
    {
        return;
    }
    s_heads_run_result = 1;
    unsigned int ids[2] = {0u, 0u};
    s_container_ids = head_run_result("ORIOR_CONTAINER_HEAD", ids);
    s_member_still = (s_container_ids == 2u) && process_still(ids[0]);
    s_outside_alive = (s_container_ids == 2u) && process_alive(ids[1]);
    if (s_container_ids == 2u)
    {
        EMBED_CALL(cli_id_internal.spawn_tree_end, CliIdCtx, .id_u64 = ids[1]);
    }
}

static void container_set_up(void)
{
    char head[8];
    cli_unity_begun();
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_CONTAINER_HEAD",
                   .value_out = head, .capacity = sizeof(head)))
    {
        platform_process_ended(head_code());
    }
    EMBED_CALL(cli_container_restarts.restarts_init, CliContainerRestartsCfg, .restarts = &s_restarts, .max = 3u,
               .within = 60000ULL);
}

static void container_tear_down(void)
{
}

void test_windows_a_process_started_in_a_group_has_its_own_job_and_runs(void)
{
#if defined(_WIN32)
    static const char *const s_ran[4] = {"cmd", "/c", "echo ran", NULL};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &spawned,
                                .words = s_ran, .folder = NULL, .settings = NULL, .count = 0u, .detached = 1,
                                .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, spawned.group);
    (void)output_read(&spawned);
    (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &spawned);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = s_output, .other = "ran", .cap = CLI_POOL_BYTES}));
#else
    TEST_IGNORE_MESSAGE("a job object is Windows's");
#endif
}

void test_windows_a_groups_end_ends_every_process_and_their_output(void)
{
#if defined(_WIN32)
    static const char *const s_late[4] = {"cmd", "/c", "cmd /c ping -n 30 127.0.0.1 >nul & echo late", NULL};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &spawned,
                                .words = s_late, .folder = NULL, .settings = NULL, .count = 0u, .detached = 1,
                                .err_msg = &err_msg));
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 800u);
    const unsigned long long ended = cli_clock_milliseconds();
    EMBED_CALL(cli_group_internal.spawn_group_end, CliGroupCtx, .group = spawned.group);
    (void)output_read(&spawned);
    (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &spawned);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
    TEST_ASSERT_LESS_THAN_UINT64(5000ULL, cli_clock_milliseconds() - ended);
    CLI_TEST_ASSERT_NOT_CONTAINS("late", s_output);
#else
    TEST_IGNORE_MESSAGE("a job object is Windows's");
#endif
}

void test_windows_a_group_released_as_orior_ends_ends_every_process_in_it(void)
{
#if defined(_WIN32)
    static const char *const s_late[4] = {"cmd", "/c", "cmd /c ping -n 30 127.0.0.1 >nul & echo late", NULL};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &spawned,
                                .words = s_late, .folder = NULL, .settings = NULL, .count = 0u, .detached = 1,
                                .err_msg = &err_msg));
    // a process id fits 32 bits
    const unsigned int left = (unsigned int)spawned.id;
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 800u);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
    TEST_ASSERT_FALSE(process_still(left));
#else
    TEST_IGNORE_MESSAGE("a job object is Windows's");
#endif
}

void test_windows_a_groups_end_ends_a_scripts_processes_under_gits_bash_launcher(void)
{
#if defined(_WIN32)
    char bash[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_runner_name.bash, CliRunnerNameCfg, .path = bash, .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no bash on this machine");
    }
    const char *const script[4] = {bash, "-c", "echo began; sleep 20; echo late", NULL};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &spawned,
                                .words = script, .folder = NULL, .settings = NULL, .count = 0u, .detached = 1,
                                .err_msg = &err_msg));
    char first[8] = "";
    unsigned long long size = 0ULL;
    while (size < 5ULL)
    {
        const unsigned long long piece =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = spawned.out, .piece = first + size, .capacity = 5ULL - size);
        size += piece;
        if (piece == 0ULL)
        {
            break;
        }
    }
    TEST_ASSERT_EQUAL_MEMORY("began", first, 5u);
    const unsigned long long ended = cli_clock_milliseconds();
    EMBED_CALL(cli_group_internal.spawn_group_end, CliGroupCtx, .group = spawned.group);
    (void)output_read(&spawned);
    (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &spawned);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
    TEST_ASSERT_LESS_THAN_UINT64(5000ULL, cli_clock_milliseconds() - ended);
    CLI_TEST_ASSERT_NOT_CONTAINS("late", s_output);
#else
    TEST_IGNORE_MESSAGE("git's bash launcher is Windows's");
#endif
}

void test_posix_a_tree_end_ends_a_detached_groups_processes_and_their_output(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a process group is POSIX's");
#else
    static const char *const s_late[4] = {"sh", "-c", "echo began; sleep 20; echo late", NULL};
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    PlatformProgram spawned;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &spawned,
                                .words = s_late, .folder = NULL, .settings = NULL, .count = 0u, .detached = 1,
                                .err_msg = &err_msg));
    char first[8] = "";
    unsigned long long size = 0ULL;
    while (size < 5ULL)
    {
        const unsigned long long piece =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = spawned.out, .piece = first + size, .capacity = 5ULL - size);
        size += piece;
        if (piece == 0ULL)
        {
            break;
        }
    }
    TEST_ASSERT_EQUAL_MEMORY("began", first, 5u);
    const unsigned long long ended = cli_clock_milliseconds();
    EMBED_CALL(cli_id_internal.spawn_tree_end, CliIdCtx, .id_u64 = spawned.id);
    (void)output_read(&spawned);
    (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &spawned);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &spawned);
    TEST_ASSERT_LESS_THAN_UINT64(5000ULL, cli_clock_milliseconds() - ended);
    CLI_TEST_ASSERT_NOT_CONTAINS("late", s_output);
#endif
}

void test_the_head_starts_a_member_and_one_outside(void)
{
    heads_run_result();
    TEST_ASSERT_EQUAL_UINT(2u, s_container_ids);
}

void test_the_member_ended_with_the_container(void)
{
    heads_run_result();
    TEST_ASSERT_FALSE(s_member_still);
}

void test_what_was_started_outside_lives_on(void)
{
    heads_run_result();
    TEST_ASSERT_TRUE(s_outside_alive);
}

// ---- the cases of the first suite test_debug ----

static char s_out[1u << 20u];

static int s_processes_run_result;

static int s_process_started;

static int s_own_listing;

static int s_child_listing;

static char s_child_line[4096];

static unsigned long long s_in_use_before;

static unsigned long long s_in_use_after;

static unsigned long long s_high_water;

static unsigned long long s_list_consumed;

// the word of the line that the child starts with
#if defined(_WIN32)
static const char s_expected[] = "127.0.0.1";
#else
static const char s_expected[] = "3";
#endif

// whether the list of processes holds `pid` with a line that it started with. Its line goes into s_child_line, and a
// flag records whether the list holds this process
static int process_listing(unsigned long long pid)
{
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_debug_out_err_msg_id_step.processes, CliDebugOutErrMsgIdStepCfg, .out = &out);
    unsigned int read = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &read);
    s_child_line[0] = '\0';
    int found = 0;
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = read, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = read, .index = at);
        const unsigned int number = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = json, .object = one, .name = "pid");
        unsigned long long value = 0ULL;
        for (unsigned long long digit = 0ULL; (number != CLI_JSON_NONE) && (digit < json->node[number].length);
             digit += 1ULL)
        {
            // a digit's value is below 10
            value = (value * 10ULL) + (unsigned long long)(json->text[json->node[number].text + digit] - '0');
        }
        s_own_listing = s_own_listing || (value == cli_process_own());
        if (value == pid)
        {
            const char *const command = cli_unity_member_text(one, "command");
            memor.cpy(&(MemoriaCfg){.dst = s_child_line, .src = command, .bytes = CLI_UNITY_LENGTH(command) + 1u});
            found = 1;
        }
    }
    return found && (s_child_line[0] != '\0');
}

// a child process started and listed, what the list reported recorded, once for the process
static void processes_run_result(void)
{
#if defined(_WIN32)
    const char *const words[8] = {"cmd", "/c", "ping", "-n", "4", "127.0.0.1", ">NUL", NULL};
#else
    const char *const words[3] = {"sleep", "3", NULL};
#endif
    PlatformProgram child;
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (s_processes_run_result)
    {
        return;
    }
    s_processes_run_result = 1;
    s_process_started =
        EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &child, .words = words,
                   .folder = NULL, .settings = NULL, .count = 0u, .detached = 1, .err_msg = &err_msg);
    if (!s_process_started)
    {
        return;
    }
    s_in_use_before = mmgr_owner_in_use(g_cli_debug_processes_owner);
    const unsigned long long began = cli_clock_milliseconds();
    s_child_listing = process_listing(child.id);
    s_list_consumed = cli_clock_milliseconds() - began;
    s_in_use_after = mmgr_owner_in_use(g_cli_debug_processes_owner);
    s_high_water = mmgr_owner_high_water(g_cli_debug_processes_owner);
    // On Linux a process shows its parent's line until it starts its program, and its own line an instant after. The
    // loop reads the list again until the child's own line shows
    for (unsigned int tries = 0u;
         (!s_child_listing ||
          (cellul.find(&(CatenaFinitaCfg){
               .src = s_child_line, .cap = CLI_POOL_BYTES, .other = s_expected, .other_cap = CLI_POOL_BYTES}) ==
           NULL)) &&
         (tries < 40u);
         tries += 1u)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 25u);
        s_child_listing = process_listing(child.id);
    }
    EMBED_CALL(cli_id_internal.spawn_tree_end, CliIdCtx, .id_u64 = child.id);
    (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &child);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &child);
}

static void debug_set_up(void)
{
    cli_unity_begun();
}

static void debug_tear_down(void)
{
}

void test_the_machines_processes_are_listing_with_the_lines_they_started_with(void)
{
    processes_run_result();
    TEST_ASSERT_TRUE(s_process_started);
    TEST_ASSERT_TRUE(s_child_listing);
    CLI_TEST_ASSERT_CONTAINS(s_expected, s_child_line);
}

void test_this_process_is_not_listing(void)
{
    processes_run_result();
    TEST_ASSERT_FALSE(s_own_listing);
}

void test_the_processes_are_listing_in_their_own_cells_released_once_written(void)
{
    processes_run_result();
    TEST_ASSERT_EQUAL_UINT64(s_in_use_before, s_in_use_after);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, s_high_water);
}

void test_the_list_is_quick_enough_for_a_picker(void)
{
    processes_run_result();
    TEST_ASSERT_LESS_THAN_UINT64(2000ULL, s_list_consumed);
}

// ---- the cases of the first suite test_ssh ----

static void ssh_set_up(void)
{
    cli_unity_begun();
}

static void ssh_tear_down(void)
{
}

// The far host of the live cases, `user@host`, from ORIOR_REMOTE_TEST_HOST: its user into `user` and its host into
// `host`, each sized for 256. 1, or 0 where the variable names none
static int far_host_named(char *user, char *host)
{
    char named[512];
    if (platform_environment("ORIOR_REMOTE_TEST_HOST", named, sizeof(named)) == 0ULL)
    {
        return 0;
    }
    const char *const at = cellul.chr(&(CatenaFinitaCfg){.src = named, .cap = sizeof(named), .byte = '@'});
    TEST_ASSERT_NOT_NULL_MESSAGE(at, "ORIOR_REMOTE_TEST_HOST names user@host");
    // the user lies before the @, within the name
    const unsigned long long user_size = (unsigned long long)(at - named);
    memor.cpy(&(MemoriaCfg){.dst = user, .src = named, .bytes = user_size});
    user[user_size] = '\0';
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = host, .src = at + 1, .cap = 256u});
    return 1;
}

// the output of `spawned` read to its end into `out`, sized for `capacity`, ended by a 0: its count
static unsigned long long ssh_output_read(PlatformProgram *spawned, char *out, unsigned long long capacity)
{
    unsigned long long size = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = spawned->out, .piece = &out[size], .capacity = capacity - 1u - size);
        if (got == 0ULL)
        {
            break;
        }
        size += got;
    }
    out[size] = '\0';
    return size;
}

void test_in_the_remote_mode_a_program_runs_on_the_far_host_and_its_output_input_and_code_cross_the_link(void)
{
    char user[256];
    char host[256];
    char imp[CLI_PATH_MAX_LEN];
    if (!far_host_named(user, host) || (platform_environment("ORIOR_REMOTE_TEST_IMP", imp, sizeof(imp)) == 0ULL))
    {
        TEST_IGNORE_MESSAGE("ORIOR_REMOTE_TEST_HOST and ORIOR_REMOTE_TEST_IMP name no far host and its imp");
    }
    char command[CLI_PATH_MAX_LEN + 32u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, imp);
    // the serve of a tree, which joins the host of that tree
    mmgr_line_put(&line, " sessions remote-serve remote_test_tree");
    (void)mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = host, .user = user,
                                 .command = command, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(begun, why);
    // a program whose output and code come back over the link
    static char s_out[4096];
    const char *const shell[4] = {"sh", "-c", "uname -s; echo far_ran; exit 3", NULL};
    PlatformProgram spawned;
    err_msg.at = 0ULL;
    const PlatformStart shell_start = {.words = shell, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &shell_start,
                                .program = &spawned, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(cli_remote_program_is(&spawned));
    (void)ssh_output_read(&spawned, s_out, sizeof(s_out));
    TEST_ASSERT_EQUAL_INT64(3LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    CLI_TEST_ASSERT_CONTAINS("Linux\nfar_ran\n", s_out);
    // a program whose input goes out over the link and whose output comes back
    const char *const cat[2] = {"cat", NULL};
    const PlatformStart cat_start = {.words = cat, .input_piped = 1, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &cat_start,
                                .program = &spawned, .err_msg = &err_msg));
    static const char s_input[] = "the input crosses the link and comes back\n";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pipe_handle_internal.spawn_write, CliPipeHandleCtx, .pipe_handle = spawned.in,
                                .bytes = s_input, .size = sizeof(s_input) - 1u));
    EMBED_CALL(cli_remote_program_input_closed, CliRemoteProgramsCfg, .program = &spawned);
    (void)ssh_output_read(&spawned, s_out, sizeof(s_out));
    TEST_ASSERT_EQUAL_INT64(0LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    TEST_ASSERT_EQUAL_STRING(s_input, s_out);
    // a terminal of the far host, whose size the program reads there
    const char *const sized[4] = {"sh", "-c", "stty size; echo terminal_ran", NULL};
    const PlatformStart sized_start = {.words = sized, .err_msg = &err_msg};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_program_started, CliRemoteProgramsCfg, .start = &sized_start, .terminal = 1,
                                .cols = 80u, .rows = 24u, .program = &spawned, .err_msg = &err_msg));
    (void)ssh_output_read(&spawned, s_out, sizeof(s_out));
    TEST_ASSERT_EQUAL_INT64(0LL, EMBED_CALL(cli_remote_program_waited, CliRemoteProgramsCfg, .program_read = &spawned));
    EMBED_CALL(cli_remote_program_closed, CliRemoteProgramsCfg, .program = &spawned);
    CLI_TEST_ASSERT_CONTAINS("24 80", s_out);
    CLI_TEST_ASSERT_CONTAINS("terminal_ran", s_out);
    cli_remote_mode_ended();
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_container[] = {
    "test_posix_a_tree_end_ends_a_detached_groups_processes_and_their_output",
    "test_the_head_starts_a_member_and_one_outside",
    "test_the_member_ended_with_the_container",
    "test_what_was_started_outside_lives_on",
    "test_windows_a_group_released_as_orior_ends_ends_every_process_in_it",
    "test_windows_a_groups_end_ends_a_scripts_processes_under_gits_bash_launcher",
    "test_windows_a_groups_end_ends_every_process_and_their_output",
    "test_windows_a_process_started_in_a_group_has_its_own_job_and_runs",
    NULL};
static const char *const s_fixture_debug[] = {
    "test_the_machines_processes_are_listing_with_the_lines_they_started_with", "test_this_process_is_not_listing",
    "test_the_processes_are_listing_in_their_own_cells_released_once_written",
    "test_the_list_is_quick_enough_for_a_picker", NULL};
static const char *const s_fixture_ssh[] = {
    "test_in_the_remote_mode_a_program_runs_on_the_far_host_and_its_output_input_and_code_cross_the_link", NULL};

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
    if (fixture_holds(s_fixture_container))
    {
        container_set_up();
    }
    if (fixture_holds(s_fixture_debug))
    {
        debug_set_up();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_container))
    {
        container_tear_down();
    }
    if (fixture_holds(s_fixture_debug))
    {
        debug_tear_down();
    }
    if (fixture_holds(s_fixture_ssh))
    {
        ssh_tear_down();
    }
}
