// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_devcontainer_up.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/deploy/devcontainer_up.c
//
// No docker runs here. The system refuses each start of a process, and so the container that the plan names is none
// that runs yet
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/deploy/devcontainer.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// A docker of the case's script. Each start of a process takes the next of its runs: whether the process starts, what
// it writes and how it ends. With no script, the system refuses each start
typedef struct
{
    int starts;
    const char *out;
    long long code;
} DockerRun;
#define DOCKER_RUNS 16u
static DockerRun s_script[DOCKER_RUNS];
static unsigned int s_script_count;
// each start of a process counted, the run of the last, the bytes of its output read, and each line it ran
static unsigned int s_starts;
static DockerRun s_running;
static unsigned long long s_read_at;
static char s_ran[DOCKER_RUNS][512];

static int process_start_given(const QueryStartedCtx *args)
{
    const unsigned int at = s_starts;
    s_starts += 1u;
    if (at >= s_script_count)
    {
        return 0;
    }
    VerbaLinea ran = {s_ran[at], EMBED_SIZEOF(s_ran[at]), 0ULL};
    for (unsigned int word = 0u; args->words[word] != EMBED_NULL; word += 1u)
    {
        mmgr_line_put(&ran, (word != 0u) ? " " : "");
        mmgr_line_put(&ran, args->words[word]);
    }
    (void)mmgr_line_finish(&ran);
    s_running = s_script[at];
    s_read_at = 0ULL;
    return s_running.starts;
}

static const QueryStartedNs s_test_start = {.process_start = process_start_given};

static unsigned long long process_read_given(const QueryProcessPieceCtx *args)
{
    const unsigned long long size = (s_running.out != EMBED_NULL) ? CLI_UNITY_LENGTH(s_running.out) : 0ULL;
    const unsigned long long left = size - s_read_at;
    const unsigned long long piece = (left < args->capacity_u64) ? left : args->capacity_u64;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_running.out + s_read_at, .bytes = piece});
    s_read_at += piece;
    return piece;
}

static const QueryProcessPieceNs s_test_read = {.process_read = process_read_given};

static long long process_wait_given(const QueryProcessCtx *args)
{
    (void)args;
    return s_running.code;
}

static const QueryProcessNs s_test_wait = {.process_wait = process_wait_given};

// the source compiled here, with the case's system
#define query_started_internal s_test_start
#define query_process_piece_internal s_test_read
#define query_process_internal s_test_wait
#include "includes/develop/deploy/devcontainer_up.c"
#undef query_started_internal
#undef query_process_piece_internal
#undef query_process_internal

// ---- the fixture ----

static Plan s_plan;
static char s_error[512];

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_plan, .val = 0, .bytes = EMBED_SIZEOF(s_plan)});
    s_starts = 0u;
    s_script_count = 0u;
    memor.set(&(MemoriaCfg){.dst = s_ran, .val = 0, .bytes = EMBED_SIZEOF(s_ran)});
    s_error[0] = '\0';
}

void tearDown(void)
{
}

// `text` put in the plan's texts: its place
static unsigned int plan_text(const char *text)
{
    const unsigned int at = s_plan.used;
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}) + 1u;
    memor.cpy(&(MemoriaCfg){.dst = s_plan.text + at, .src = text, .bytes = size});
    s_plan.used += (unsigned int)size;
    return at;
}

// each line that the up prints, counted
static unsigned int s_printed;

static void printed(const EachLineSizeCfg *args)
{
    (void)args;
    s_printed += 1u;
}

// the plan's container brought up: what the call returns, why into s_error
static int up(void)
{
    char address[PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const int done = devcontainer_up(&(DevcontainerErrMsgCfg){
        .err_msg = &err_msg, .plan = &s_plan, .address = address, .sink = {printed, EMBED_NULL}});
    (void)mmgr_line_finish(&err_msg);
    return done;
}

// ---- the cases ----

void test_an_image_past_a_paths_room_brings_nothing_up_and_says_why(void)
{
    static char s_image[PATH_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_image, .val = 'i', .bytes = PATH_MAX_LEN});
    s_plan.source = SOURCE_IMAGE;
    s_plan.name = plan_text("box");
    s_plan.image = plan_text(s_image);
    TEST_ASSERT_FALSE(up());
    TEST_ASSERT_EQUAL_STRING(command_line_message("devcontainer-up.image-too-long"), s_error);
    // the one start is the read of whether the container runs
    TEST_ASSERT_EQUAL_UINT(1u, s_starts);
}

void test_an_image_that_fits_goes_on_to_run_its_container(void)
{
    static char s_image[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_image, .val = 'i', .bytes = PATH_MAX_LEN - 1u});
    s_image[PATH_MAX_LEN - 1u] = '\0';
    s_plan.source = SOURCE_IMAGE;
    s_plan.name = plan_text("box");
    s_plan.image = plan_text(s_image);
    TEST_ASSERT_FALSE(up());
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){
        .src = s_error, .other = command_line_message("devcontainer-up.image-too-long"), .cap = POOL_BYTES}));
    // the read of the container, then the run of the image
    TEST_ASSERT_EQUAL_UINT(2u, s_starts);
}

// ---- docker of the case's script: the image, the build, the compose project and their commands ----

static char s_address[PATH_MAX_LEN];

// the runs of the script, in order
static void scripted(const DockerRun *runs, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_script[at] = runs[at];
    }
    s_script_count = count;
}

// the plan's container brought up, its address into s_address: what the call returns, why into s_error
static int upped(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    s_address[0] = '\0';
    const int done = devcontainer_up(&(DevcontainerErrMsgCfg){
        .err_msg = &err_msg, .plan = &s_plan, .address = s_address, .sink = {printed, EMBED_NULL}});
    (void)mmgr_line_finish(&err_msg);
    return done;
}

// The plan of an image "img" and a container "box" at /work of the tree /tree. It has a user, one command on its
// creation and one on its start. The start's command is a line for a shell
static void image_plan(void)
{
    s_plan.source = SOURCE_IMAGE;
    s_plan.root = plan_text("/tree");
    s_plan.name = plan_text("box");
    s_plan.folder = plan_text("/work");
    s_plan.image = plan_text("img");
    s_plan.has_user = 1;
    s_plan.user = plan_text("dev");
    s_plan.words.at[0] = plan_text("make");
    s_plan.words.at[1] = plan_text("echo up");
    s_plan.words.count = 2u;
    s_plan.on_create[0] = (PlanCommand){0, 0u, 1u};
    s_plan.on_creates = 1u;
    s_plan.on_start[0] = (PlanCommand){1, 1u, 1u};
    s_plan.on_starts = 1u;
    s_plan.env.at[0] = plan_text("A");
    s_plan.env.at[1] = plan_text("1");
    s_plan.env.count = 2u;
    s_plan.mounts.at[0] = plan_text("type=volume,target=/v");
    s_plan.mounts.count = 1u;
    s_plan.run_args.at[0] = plan_text("--init");
    s_plan.run_args.count = 1u;
}

void test_a_container_that_runs_is_opened_and_one_that_stopped_starts_with_its_commands(void)
{
    image_plan();
    // the container runs: its address, and no other run
    static const DockerRun s_running_one[1] = {{1, "  true\n", 0LL}};
    scripted(s_running_one, 1u);
    TEST_ASSERT_TRUE(upped());
    TEST_ASSERT_EQUAL_STRING("docker:box:/work", s_address);
    TEST_ASSERT_EQUAL_STRING("docker inspect -f {{.State.Running}} box", s_ran[0]);
    // the container stopped: it starts, and the start's command runs in it as its user with a shell
    static const DockerRun s_stopped[3] = {{1, "false", 0LL}, {1, "", 0LL}, {1, "", 0LL}};
    s_starts = 0u;
    scripted(s_stopped, 3u);
    TEST_ASSERT_TRUE(upped());
    TEST_ASSERT_EQUAL_STRING("docker start box", s_ran[1]);
    TEST_ASSERT_EQUAL_STRING("docker exec -w /work -u dev box /bin/sh -c echo up", s_ran[2]);
    // a start that fails, and a command that fails, bring nothing up
    static const DockerRun s_start_failed[2] = {{1, "false", 0LL}, {1, "", 1LL}};
    s_starts = 0u;
    scripted(s_start_failed, 2u);
    TEST_ASSERT_FALSE(upped());
    CLI_TEST_ASSERT_CONTAINS("start", s_error);
    static const DockerRun s_command_failed[3] = {{1, "false", 0LL}, {1, "", 0LL}, {1, "", 2LL}};
    s_starts = 0u;
    scripted(s_command_failed, 3u);
    TEST_ASSERT_FALSE(upped());
    CLI_TEST_ASSERT_CONTAINS("exec", s_error);
}

void test_an_image_with_no_container_runs_one_with_its_mounts_and_runs_its_commands(void)
{
    image_plan();
    static const DockerRun s_made[4] = {{1, "", 1LL}, {1, "", 0LL}, {1, "", 0LL}, {1, "", 0LL}};
    scripted(s_made, 4u);
    TEST_ASSERT_TRUE(upped());
    TEST_ASSERT_EQUAL_STRING("docker run -d --name box --label orior.tree=/tree --mount "
                             "type=bind,source=/tree,target=/work -e A=1 --mount type=volume,target=/v --init -u dev "
                             "--entrypoint /bin/sh img -c " CONTAINER_IDLE_SCRIPT,
                             s_ran[1]);
    TEST_ASSERT_EQUAL_STRING("docker exec -w /work -u dev box make", s_ran[2]);
    TEST_ASSERT_EQUAL_STRING("docker:box:/work", s_address);
    // a run that a signal ends, and a docker that cannot start, say why
    static const DockerRun s_signalled[2] = {{1, "", 1LL}, {1, "", -9LL}};
    s_starts = 0u;
    scripted(s_signalled, 2u);
    TEST_ASSERT_FALSE(upped());
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_error[0]);
    static const DockerRun s_unstarted[2] = {{1, "", 1LL}, {0, "", 0LL}};
    s_starts = 0u;
    s_error[0] = '\0';
    scripted(s_unstarted, 2u);
    TEST_ASSERT_FALSE(upped());
    TEST_ASSERT_EQUAL_STRING(command_line_message("devcontainer-up.docker-cannot-start"), s_error);
    // the creation's command that fails, and the start's, each bring nothing up
    static const DockerRun s_create_failed[3] = {{1, "", 1LL}, {1, "", 0LL}, {1, "", 1LL}};
    s_starts = 0u;
    scripted(s_create_failed, 3u);
    TEST_ASSERT_FALSE(upped());
    static const DockerRun s_start_failed[4] = {{1, "", 1LL}, {1, "", 0LL}, {1, "", 0LL}, {1, "", 1LL}};
    s_starts = 0u;
    scripted(s_start_failed, 4u);
    TEST_ASSERT_FALSE(upped());
}

void test_a_dockerfile_is_built_with_its_args_and_target_and_its_image_runs(void)
{
    image_plan();
    s_plan.source = SOURCE_BUILD;
    s_plan.dockerfile = plan_text("Dockerfile");
    s_plan.context = plan_text(".");
    s_plan.args.at[0] = plan_text("V");
    s_plan.args.at[1] = plan_text("2");
    s_plan.args.count = 2u;
    s_plan.targeted = 1;
    s_plan.target = plan_text("dev");
    s_plan.on_creates = 0u;
    s_plan.on_starts = 0u;
    static const DockerRun s_built[3] = {{1, "", 1LL}, {1, "", 0LL}, {1, "", 0LL}};
    scripted(s_built, 3u);
    TEST_ASSERT_TRUE(upped());
    TEST_ASSERT_EQUAL_STRING("docker build -f Dockerfile -t box-image --build-arg V=2 --target dev .", s_ran[1]);
    // a build that fails brings nothing up
    static const DockerRun s_build_failed[2] = {{1, "", 1LL}, {1, "", 1LL}};
    s_starts = 0u;
    scripted(s_build_failed, 2u);
    TEST_ASSERT_FALSE(upped());
    // a plan of no known source has no image
    s_plan.source = 9u;
    static const DockerRun s_none[1] = {{1, "", 1LL}};
    s_starts = 0u;
    scripted(s_none, 1u);
    TEST_ASSERT_FALSE(upped());
    TEST_ASSERT_EQUAL_STRING(command_line_message("devcontainer-up.description-no-image"), s_error);
    // the words of a compose project come from a compose plan alone
    Words words;
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    TEST_ASSERT_FALSE(deploy_plan_compose_words(&(DevcontainerPlanWordsCfg){.plan = &s_plan, .words = &words}));
}

// The plan of the compose project "proj" of the file c.yml and its service "web". The service `service_also`, where
// the case gives one, comes up with it, and one command each runs on the creation and the start
static void compose_plan(const char *service_also)
{
    s_plan.source = SOURCE_COMPOSE;
    s_plan.name = plan_text("proj");
    s_plan.folder = plan_text("/work");
    s_plan.files.at[0] = plan_text("c.yml");
    s_plan.files.count = 1u;
    s_plan.service = plan_text("web");
    if (service_also != EMBED_NULL)
    {
        s_plan.services.at[0] = plan_text(service_also);
        s_plan.services.count = 1u;
    }
    s_plan.words.at[0] = plan_text("make");
    s_plan.words.count = 1u;
    s_plan.on_create[0] = (PlanCommand){0, 0u, 1u};
    s_plan.on_creates = 1u;
    s_plan.on_start[0] = (PlanCommand){0, 0u, 1u};
    s_plan.on_starts = 1u;
}

void test_a_compose_service_comes_up_with_its_others_and_runs_its_creations_or_its_starts_commands(void)
{
    // no container yet: up with the service and the one it names, then the creation's command in its first container
    compose_plan("db");
    static const DockerRun s_made[4] = {{1, "", 0LL}, {1, "", 0LL}, {1, "abc\r\nxyz\n", 0LL}, {1, "", 0LL}};
    scripted(s_made, 4u);
    TEST_ASSERT_TRUE(upped());
    TEST_ASSERT_EQUAL_STRING("docker compose -f c.yml -p proj ps -a -q web", s_ran[0]);
    TEST_ASSERT_EQUAL_STRING("docker compose -f c.yml -p proj up -d db web", s_ran[1]);
    TEST_ASSERT_EQUAL_STRING("docker exec -w /work abc make", s_ran[3]);
    TEST_ASSERT_EQUAL_STRING("docker:abc:/work", s_address);
    // a container there already, of a service the services name: its start's command
    setUp();
    compose_plan("web");
    static const DockerRun s_there[4] = {{1, "abc", 0LL}, {1, "", 0LL}, {1, "abc", 0LL}, {1, "", 0LL}};
    scripted(s_there, 4u);
    TEST_ASSERT_TRUE(upped());
    TEST_ASSERT_EQUAL_STRING("docker compose -f c.yml -p proj up -d web", s_ran[1]);
    // an up that fails, no container after it, and a command that fails each bring nothing up
    static const DockerRun s_up_failed[2] = {{1, "", 0LL}, {1, "", 1LL}};
    s_starts = 0u;
    scripted(s_up_failed, 2u);
    TEST_ASSERT_FALSE(upped());
    static const DockerRun s_none[3] = {{1, "", 0LL}, {1, "", 0LL}, {1, "", 0LL}};
    s_starts = 0u;
    s_error[0] = '\0';
    scripted(s_none, 3u);
    TEST_ASSERT_FALSE(upped());
    CLI_TEST_ASSERT_CONTAINS("web", s_error);
    static const DockerRun s_command_failed[4] = {{1, "", 0LL}, {1, "", 0LL}, {1, "abc", 0LL}, {1, "", 1LL}};
    s_starts = 0u;
    scripted(s_command_failed, 4u);
    TEST_ASSERT_FALSE(upped());
}

void test_a_compose_service_with_no_others_and_a_container_name_past_a_paths_room(void)
{
    compose_plan(EMBED_NULL);
    // the call cuts a container's id past a path's room to it, and the read cuts its output to docker's output room
    static char s_long[(1u << 16u) + 64u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'c', .bytes = EMBED_SIZEOF(s_long) - 1u});
    static const DockerRun s_long_id[4] = {{1, "", 0LL}, {1, "", 0LL}, {1, s_long, 0LL}, {1, "", 0LL}};
    scripted(s_long_id, 4u);
    TEST_ASSERT_TRUE(upped());
    // with no services named, the up names none, and every service of the project comes up
    TEST_ASSERT_EQUAL_STRING("docker compose -f c.yml -p proj up -d", s_ran[1]);
    // the address holds a path's room, and the id cut to that room fills it
    TEST_ASSERT_EQUAL_UINT64(PATH_MAX_LEN - 1u, CLI_UNITY_LENGTH(s_address));
}

void test_docker_takes_no_command_whose_words_pass_their_room(void)
{
    image_plan();
    // an env pair past the room of a joined word fills the words
    static char s_value[DEVCONTAINER_STRING_JOINED + 8u];
    memor.set(&(MemoriaCfg){.dst = s_value, .val = 'v', .bytes = EMBED_SIZEOF(s_value) - 1u});
    s_plan.env.at[1] = plan_text(s_value);
    static const DockerRun s_made[1] = {{1, "", 1LL}};
    scripted(s_made, 1u);
    TEST_ASSERT_FALSE(upped());
    TEST_ASSERT_EQUAL_STRING(command_line_message("devcontainer-up.docker-command-contains-more"), s_error);
    // a tree past the joined word's room, and a build arg past it, fill them too
    Words words;
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    words_join(&(DevcontainerUpCtx){.words_out = &words, .first = s_value, .second = "x"});
    TEST_ASSERT_TRUE(words.full);
    setUp();
    image_plan();
    s_plan.source = SOURCE_BUILD;
    s_plan.args.at[0] = plan_text("V");
    s_plan.args.at[1] = plan_text(s_value);
    s_plan.args.count = 2u;
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    char image[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(
        deploy_plan_build_words(&(DevcontainerPlanWordsCfg){.plan = &s_plan, .words = &words, .image = image}));
    TEST_ASSERT_TRUE(words.full);
}

// the sink of a run that prints nowhere
static void unprinted(const EachLineSizeCfg *args)
{
    (void)args;
}

void test_words_that_are_full_stay_full_and_docker_with_none_names_no_command(void)
{
    // a join into words full already keeps them full
    Words words;
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    words.full = 1;
    words_join(&(DevcontainerUpCtx){.words_out = &words, .first = "a", .second = "b"});
    TEST_ASSERT_TRUE(words.full);
    // a tree past a joined word's room fills the run's words at its label. The mount and the env pair after it find
    // them full
    image_plan();
    static char s_root[DEVCONTAINER_STRING_JOINED + 8u];
    memor.set(&(MemoriaCfg){.dst = s_root, .val = 'r', .bytes = EMBED_SIZEOF(s_root) - 1u});
    s_plan.root = plan_text(s_root);
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    deploy_plan_run_words(&(DevcontainerPlanWordsImageCfg){.plan = &s_plan, .image_read = "img", .words = &words});
    TEST_ASSERT_TRUE(words.full);
    // a build arg past the room, and one after it, find the words full
    s_plan.source = SOURCE_BUILD;
    s_plan.args.at[0] = plan_text("V");
    s_plan.args.at[1] = plan_text(s_root);
    s_plan.args.at[2] = plan_text("W");
    s_plan.args.at[3] = plan_text("3");
    s_plan.args.count = 4u;
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    char image[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(
        deploy_plan_build_words(&(DevcontainerPlanWordsCfg){.plan = &s_plan, .words = &words, .image = image}));
    TEST_ASSERT_TRUE(words.full);
    // full words start no read
    char output[DOCKER_OUTPUT];
    TEST_ASSERT_FALSE(docker_read(&(DevcontainerUpCtx){.words = &words, .out = output}));
    // docker run with no words that fails names no command
    static const DockerRun s_failed[1] = {{1, "", 3LL}};
    scripted(s_failed, 1u);
    memor.set(&(MemoriaCfg){.dst = &words, .val = 0, .bytes = EMBED_SIZEOF(words)});
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(
        docker_ran(&(DevcontainerUpCtx){.words = &words, .sink = {unprinted, EMBED_NULL}, .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_error[0]);
}

void test_a_compose_service_whose_reads_fail_or_whose_id_comes_after_an_end(void)
{
    // the first read fails: the service counts as new. The services name it first, and another after it. The read
    // trims the end before the id, and so the container is abc
    compose_plan(EMBED_NULL);
    s_plan.services.at[0] = plan_text("web");
    s_plan.services.at[1] = plan_text("db");
    s_plan.services.count = 2u;
    static const DockerRun s_odd[4] = {{1, "", 1LL}, {1, "", 0LL}, {1, "\nabc", 0LL}, {1, "", 0LL}};
    scripted(s_odd, 4u);
    TEST_ASSERT_TRUE(upped());
    TEST_ASSERT_EQUAL_STRING("docker compose -f c.yml -p proj up -d web db", s_ran[1]);
    TEST_ASSERT_EQUAL_STRING("docker:abc:/work", s_address);
    // the read after the up fails: no container came
    static const DockerRun s_unread[3] = {{1, "", 0LL}, {1, "", 0LL}, {1, "", 1LL}};
    s_starts = 0u;
    s_error[0] = '\0';
    scripted(s_unread, 3u);
    TEST_ASSERT_FALSE(upped());
    CLI_TEST_ASSERT_CONTAINS("web", s_error);
}
