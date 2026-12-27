// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_there.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_there.c
//
// A place here is a folder of the case, hashed as it is. A place on another machine is a stand-in. It answers its
// command with a listing of the case. The name of a place is a stand-in too. orior's own folder is a folder of the
// case, which ORIOR_HOME names in this process
#if !defined(_WIN32)
#include "includes/platform/posix/posix_kernel.h"
#endif
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/platform/platform.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// The command that the remote place ran, and the listing it answers, EMBED_NULL where it does not run. Also whether the
// listing passes the room of a listing
static char s_command[4096];
static const char *s_listing;
static int s_listing_past;

static void position_name_given(const CliDeploySizeCtx *args)
{
    mmgr_line_put(args->out, args->place->here ? "here" : "deploy@host:/srv");
}

static int remote_run_given(const CliDeploySizeCtx *args)
{
    VerbaLinea command = {s_command, EMBED_SIZEOF(s_command), 0ULL};
    mmgr_line_put(&command, args->line_text);
    (void)mmgr_line_finish(&command);
    if (s_listing == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "no connection");
        return 0;
    }
    if (s_listing_past)
    {
        static char s_piece[1u << 20u];
        memor.set(&(MemoriaCfg){.dst = s_piece, .val = 'p', .bytes = EMBED_SIZEOF(s_piece) - 1u});
        s_piece[EMBED_SIZEOF(s_piece) - 1u] = '\0';
        for (unsigned int at = 0u; (at < 40u) && mmgr_line_ok(args->out); at += 1u)
        {
            mmgr_line_put(args->out, s_piece);
        }
        return 1;
    }
    mmgr_line_put(args->out, s_listing);
    return 1;
}

static const CliDeploySizeNs s_test_size = {.position_name = position_name_given, .remote_run = remote_run_given};

#define cli_deploy_size_internal s_test_size
#include "ui/cli/src/deploy/deploy_there.c"
#undef cli_deploy_size_internal

// ---- the fixture ----

static CliDeployRun s_run;
static CliDeployPosition s_places[2];
static CliDeployWork *s_work;
static char s_root[PATH_MAX_LEN];
static char s_home[PATH_MAX_LEN];
static char s_place_folder[PATH_MAX_LEN];
static char s_why_buf[1024];
static VerbaLinea s_why;

// the SHA-256 of `one\n` and of `two\n`
static const char s_one[] = "2c8b08da5ce60398e1f19af0e5dccc744df274b826abe585eaba68c525434806";
static const char s_two[] = "27dd8ed44a83ff94d557f9fd0412ed5a8cbca69ea04922d88c01184a07300a5a";

// the hashes of the place at `index`, its folder `folder`: what the call answers
static int hashed(unsigned int index, const char *folder)
{
    s_why = (VerbaLinea){s_why_buf, EMBED_SIZEOF(s_why_buf), 0ULL};
    const int done = cli_deploy_hashes(
        &(CliDeployErrMsgIndexCtx){.err_msg = &s_why, .index = index, .folder = folder, .run = &s_run, .work = s_work});
    (void)mmgr_line_finish(&s_why);
    return done;
}

// the record of the place at `index` written with `text`
static void record_written(unsigned int index, const char *text)
{
    char path[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(cli_deploy_record_path(
        &(CliDeployIndexPathCtx){.index = index, .path_out = path, .run = &s_run, .work = s_work}));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = text, .size = CLI_UNITY_LENGTH(text)));
}

// the record of the place at `index` read into the work
static void record_read(unsigned int index)
{
    s_why = (VerbaLinea){s_why_buf, EMBED_SIZEOF(s_why_buf), 0ULL};
    cli_deploy_last_read(&(CliDeployErrMsgIndexCtx){.err_msg = &s_why, .index = index, .run = &s_run, .work = s_work});
}

// ORIOR_HOME set to `home`
static void home_set(const char *home)
{
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
}

void setUp(void)
{
    char deployed[PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("deploy_there", s_root);
    cli_unity_folder("deploy_there_home", s_home);
    cli_unity_folder("deploy_there_home/deployed", deployed);
    cli_unity_folder("deploy_there_place", s_place_folder);
    cli_unity_folder("deploy_there_place/sub", deployed);
    cli_unity_file(s_place_folder, "a.txt", "one\n");
    cli_unity_file(deployed, "b.txt", "two\n");
    home_set(s_home);
    memor.set(&(MemoriaCfg){.dst = &s_run.deployment, .val = 0, .bytes = EMBED_SIZEOF(s_run.deployment)});
    s_run.deployment.name = "site";
    s_run.root = s_root;
    memor.set(&(MemoriaCfg){.dst = s_places, .val = 0, .bytes = EMBED_SIZEOF(s_places)});
    s_places[0].here = 1;
    s_run.place = s_places;
    s_run.positions = 2u;
    s_run.sent = EMBED_NULL;
    s_run.sents = 0u;
    s_command[0] = '\0';
    s_listing = "";
    s_listing_past = 0;
    s_work = cli_deploy_work_taken();
    TEST_ASSERT_NOT_NULL(s_work);
}

void tearDown(void)
{
    cli_deploy_work_released(s_work);
}

// ---- cli_deploy_work_taken and cli_deploy_work_released ----

void test_a_send_s_work_starts_empty_and_goes_back_whole(void)
{
    TEST_ASSERT_NULL(s_work->there);
    TEST_ASSERT_EQUAL_UINT(0u, s_work->there_count);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_work->pool.used);
    // no work goes back as none
    cli_deploy_work_released(EMBED_NULL);
}

void test_a_work_whose_cell_the_pool_refuses_is_none(void)
{
    cli_unity_pool_filled(g_deploy_owner);
    CliDeployWork *const none = cli_deploy_work_taken();
    cli_unity_pool_emptied();
    TEST_ASSERT_NULL(none);
}

// ---- cli_deploy_find and cli_deploy_ours ----

void test_a_path_is_found_among_sorted_pairs_or_not(void)
{
    static const CliDeployPair s_pairs[3] = {{"a.txt", "1"}, {"m/b.txt", "2"}, {"z", "3"}};
    static const char *const s_paths[5] = {"a.txt", "m/b.txt", "z", "0", "zz"};
    static const char *const s_texts[5] = {"1", "2", "3", EMBED_NULL, EMBED_NULL};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const char *const text = cli_deploy_find(
            &(CliDeployCountCtx){.count = 3u, .path = s_paths[at], .pairs = s_pairs, .run = &s_run, .work = s_work});
        if (s_texts[at] == EMBED_NULL)
        {
            TEST_ASSERT_NULL(text);
        }
        else
        {
            TEST_ASSERT_EQUAL_STRING(s_texts[at], text);
        }
    }
}

void test_the_hash_the_run_sends_a_path_with_is_found_or_not(void)
{
    static CliDeploySent s_sent[3] = {{"a.txt", 0644u, "h1"}, {"m/b.txt", 0644u, "h2"}, {"z", 0755u, "h3"}};
    s_run.sent = s_sent;
    s_run.sents = 3u;
    TEST_ASSERT_EQUAL_STRING("h1", cli_deploy_ours(&(CliDeployCountCtx){.path = "a.txt", .run = &s_run}));
    TEST_ASSERT_EQUAL_STRING("h3", cli_deploy_ours(&(CliDeployCountCtx){.path = "z", .run = &s_run}));
    TEST_ASSERT_NULL(cli_deploy_ours(&(CliDeployCountCtx){.path = "n", .run = &s_run}));
    TEST_ASSERT_NULL(cli_deploy_ours(&(CliDeployCountCtx){.path = "0", .run = &s_run}));
}

// ---- cli_deploy_record_path ----

void test_a_place_s_record_is_in_orior_s_folder_named_by_a_hash_of_its_tree_deployment_and_place(void)
{
    char here[PATH_MAX_LEN];
    char there[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(cli_deploy_record_path(&(CliDeployIndexPathCtx){.index = 0u, .path_out = here, .run = &s_run}));
    TEST_ASSERT_TRUE(cli_deploy_record_path(&(CliDeployIndexPathCtx){.index = 1u, .path_out = there, .run = &s_run}));
    const unsigned long long home = CLI_UNITY_LENGTH(s_home);
    TEST_ASSERT_EQUAL_STRING_LEN(s_home, here, home);
    TEST_ASSERT_EQUAL_STRING_LEN("/deployed/", here + home, 10u);
    TEST_ASSERT_EQUAL_STRING(".json", here + home + 10u + 16u);
    TEST_ASSERT_EQUAL_UINT64(home + 10u + 16u + 5u, CLI_UNITY_LENGTH(here));
    TEST_ASSERT_NOT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = here, .other = there, .bytes = home + 26u}));
}

void test_a_record_path_past_its_room_or_of_a_key_past_its_room_is_none(void)
{
    char path[PATH_MAX_LEN];
    static char s_long[PATH_MAX_LEN * 4u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'r', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    // a home whose record path passes the room of a path
    char home[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = home, .val = 'h', .bytes = EMBED_SIZEOF(home) - 20u});
    home[0] = '/';
    home[EMBED_SIZEOF(home) - 20u] = '\0';
    home_set(home);
    TEST_ASSERT_FALSE(cli_deploy_record_path(&(CliDeployIndexPathCtx){.index = 0u, .path_out = path, .run = &s_run}));
    // a tree whose key passes the room of a key
    home_set(s_home);
    s_run.root = s_long;
    TEST_ASSERT_FALSE(cli_deploy_record_path(&(CliDeployIndexPathCtx){.index = 0u, .path_out = path, .run = &s_run}));
}

void test_a_record_path_with_no_folder_of_orior_known_is_none(void)
{
    // ORIOR_HOME and each settings folder's variable read as unset where they are empty
    static char s_saved[8][PATH_MAX_LEN];
    const unsigned int count = system_facts()->config_folder_count;
    TEST_ASSERT_TRUE(count <= 8u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const name = system_facts()->config_folders[at].variable;
        s_saved[at][0] = '\0';
        (void)EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = name,
                         .value_out = s_saved[at], .capacity = PATH_MAX_LEN);
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = name, .value = "");
    }
    home_set("");
    char path[PATH_MAX_LEN];
    const int known = cli_deploy_record_path(&(CliDeployIndexPathCtx){.index = 0u, .path_out = path, .run = &s_run});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx,
                         .name = system_facts()->config_folders[at].variable, .value = s_saved[at]);
    }
    home_set(s_home);
    TEST_ASSERT_FALSE(known);
}

// ---- cli_deploy_last_read ----

void test_the_record_of_a_place_reads_as_its_paths_and_hashes_sorted(void)
{
    record_written(0u, "{\"z.txt\":\"h3\",\"a.txt\":\"h1\",\"m/b.txt\":\"h2\"}");
    record_read(0u);
    TEST_ASSERT_EQUAL_UINT(3u, s_work->last_count);
    TEST_ASSERT_EQUAL_STRING("a.txt", s_work->last[0].path);
    TEST_ASSERT_EQUAL_STRING("h1", s_work->last[0].text);
    TEST_ASSERT_EQUAL_STRING("z.txt", s_work->last[2].path);
    TEST_ASSERT_EQUAL_STRING("h3", s_work->last[2].text);
}

void test_a_record_that_is_not_there_or_no_object_of_texts_or_empty_reads_as_none(void)
{
    record_read(1u);
    TEST_ASSERT_NULL(s_work->last);
    static const char *const s_records[4] = {"[\"a\"]", "{\"a\":1}", "{}", "not json"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        record_written(0u, s_records[at]);
        record_read(0u);
        TEST_ASSERT_NULL(s_work->last);
        TEST_ASSERT_EQUAL_UINT(0u, s_work->last_count);
    }
}

void test_a_record_whose_pool_is_full_or_whose_path_is_not_known_reads_as_none(void)
{
    record_written(0u, "{\"a.txt\":\"h1\"}");
    s_work->pool.used = CLI_DEPLOY_POOL_BYTES;
    record_read(0u);
    TEST_ASSERT_NULL(s_work->last);
    s_work->pool.used = 0ULL;
    static char s_long[PATH_MAX_LEN * 4u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'r', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    s_run.root = s_long;
    record_read(0u);
    TEST_ASSERT_NULL(s_work->last);
}

// ---- cli_deploy_hashes and there_walk ----

void test_a_place_here_is_hashed_by_its_paths_sorted(void)
{
    TEST_ASSERT_TRUE(hashed(0u, s_place_folder));
    TEST_ASSERT_EQUAL_UINT(2u, s_work->there_count);
    TEST_ASSERT_EQUAL_STRING("a.txt", s_work->there[0].path);
    TEST_ASSERT_EQUAL_STRING(s_one, s_work->there[0].text);
    TEST_ASSERT_EQUAL_STRING("sub/b.txt", s_work->there[1].path);
    TEST_ASSERT_EQUAL_STRING(s_two, s_work->there[1].text);
    cli_deploy_there_free(s_work);
    TEST_ASSERT_NULL(s_work->there);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_work->pool.used);
}

void test_an_empty_place_or_a_file_that_cannot_be_read_has_no_hash(void)
{
    char empty[PATH_MAX_LEN];
    cli_unity_folder("deploy_there_empty", empty);
    TEST_ASSERT_TRUE(hashed(0u, empty));
    TEST_ASSERT_NULL(s_work->there);
    TEST_ASSERT_EQUAL_UINT(0u, s_work->there_count);
    char path[PATH_MAX_LEN * 2u];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_place_folder);
    mmgr_line_put(&line, "/a.txt");
    (void)mmgr_line_finish(&line);
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("Windows has no mode that keeps a file's owner from reading it");
#else
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(path, 0u));
#endif
    const int done = hashed(0u, s_place_folder);
#if !defined(_WIN32)
    (void)kernel_chmod(path, 0644u);
#endif
    TEST_ASSERT_TRUE(done);
    TEST_ASSERT_EQUAL_UINT(1u, s_work->there_count);
    TEST_ASSERT_EQUAL_STRING("sub/b.txt", s_work->there[0].path);
}

void test_a_place_whose_paths_or_pool_pass_their_room_says_it_has_more_files_than_impero_supports(void)
{
    // a name past the room of a path under the place
    char name[300];
    memor.set(&(MemoriaCfg){.dst = name, .val = 'n', .bytes = 250u});
    name[250] = '\0';
    char made[PATH_MAX_LEN * 2u];
    VerbaLinea line = {made, EMBED_SIZEOF(made), 0ULL};
    mmgr_line_put(&line, "deploy_there_place");
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, name);
    }
    (void)mmgr_line_finish(&line);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = made))
    {
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
    TEST_ASSERT_FALSE(hashed(0u, s_place_folder));
    TEST_ASSERT_EQUAL_STRING(command_line_message("deploy-send.more-files-than-impero"), s_why_buf);
    TEST_ASSERT_NULL(s_work->there);
    // the folders made are past what the case's folder removes, and so the case removes them from the deepest
    for (unsigned int at = 5u; at > 0u; at -= 1u)
    {
        (void)platform_folder_removed(made);
        made[CLI_UNITY_LENGTH(made) - 251u] = '\0';
    }
    s_work->pool.used = 0ULL;
}

void test_a_place_whose_folder_and_path_pass_the_room_of_a_full_path_says_so(void)
{
    // a place's folder of 1100 bytes, and a path under it of 1000, which fits the room of a path alone
    char name[200];
    memor.set(&(MemoriaCfg){.dst = name, .val = 'f', .bytes = 199u});
    name[199] = '\0';
    char made[PATH_MAX_LEN * 4u];
    VerbaLinea line = {made, EMBED_SIZEOF(made), 0ULL};
    mmgr_line_put(&line, s_place_folder);
    while (line.at < 1100u)
    {
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, name);
    }
    char folder[PATH_MAX_LEN * 2u];
    memor.cpy(&(MemoriaCfg){.dst = folder, .src = made, .bytes = line.at});
    folder[line.at] = '\0';
    const unsigned long long top = line.at;
    while ((line.at - top) < 1000u)
    {
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, name);
    }
    (void)mmgr_line_finish(&line);
    // macOS makes no path past its PATH_MAX of 1024 bytes, and so it can hold no place this deep for a walk to reach
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = made))
    {
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
    const int done = hashed(0u, folder);
    // the folders made are past what the case's folder removes, and so the case removes them from the deepest
    for (unsigned long long length = CLI_UNITY_LENGTH(made); length > CLI_UNITY_LENGTH(s_place_folder); length -= 200u)
    {
        made[length] = '\0';
        (void)platform_folder_removed(made);
    }
    TEST_ASSERT_FALSE(done);
    TEST_ASSERT_EQUAL_STRING(command_line_message("deploy-send.more-files-than-impero"), s_why_buf);
}

void test_a_remote_place_of_more_files_than_the_pool_holds_says_so(void)
{
    // 400000 files, past the pairs that the pool of 8 MiB holds
    static char s_many[400000u * 12u];
    VerbaLinea line = {s_many, EMBED_SIZEOF(s_many), 0ULL};
    for (unsigned int at = 0u; at < 400000u; at += 1u)
    {
        mmgr_line_put(&line, "h  f");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_ch(&line, '\n');
    }
    (void)mmgr_line_finish(&line);
    s_listing = s_many;
    TEST_ASSERT_FALSE(hashed(1u, "/srv/site"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("deploy-send.more-files-than-impero"), s_why_buf);
}

void test_a_remote_place_is_hashed_from_the_listing_that_its_command_answers(void)
{
    memor.cpy(&(MemoriaCfg){.dst = s_places[1].path, .src = "/srv/site", .bytes = 10u});
    s_listing = "hz  ./z.txt\n\\ha  ././a.txt\nno split here\nhm  ./m/b.txt";
    TEST_ASSERT_TRUE(hashed(1u, "/srv/it's"));
    CLI_TEST_ASSERT_CONTAINS("cd ", s_command);
    CLI_TEST_ASSERT_CONTAINS("find . -type f -exec sha256sum {} + 2>/dev/null; true", s_command);
    TEST_ASSERT_EQUAL_UINT(3u, s_work->there_count);
    TEST_ASSERT_EQUAL_STRING("a.txt", s_work->there[0].path);
    TEST_ASSERT_EQUAL_STRING("ha", s_work->there[0].text);
    TEST_ASSERT_EQUAL_STRING("m/b.txt", s_work->there[1].path);
    TEST_ASSERT_EQUAL_STRING("z.txt", s_work->there[2].path);
}

void test_a_remote_place_with_no_files_or_no_connection_or_too_long_a_listing(void)
{
    TEST_ASSERT_TRUE(hashed(1u, "/srv/site"));
    TEST_ASSERT_EQUAL_UINT(0u, s_work->there_count);
    s_listing = EMBED_NULL;
    TEST_ASSERT_FALSE(hashed(1u, "/srv/site"));
    TEST_ASSERT_EQUAL_STRING("no connection", s_why_buf);
    s_listing = "";
    s_listing_past = 1;
    TEST_ASSERT_FALSE(hashed(1u, "/srv/site"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("deploy-send.more-files-than-impero"), s_why_buf);
}
