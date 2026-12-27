// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_read.c
//
// Its cases come from the first suite test_deploy.
//
// test_deploy.c: patterns leave out names, paths and folders, and a release takes its UTC time as its name. A place is
// a machine or a local folder. A tar stream contains each file with its mode and a long name in a PAX header. A
// difference shows removed and added lines
//
// Each case writes deploy.json into a tree of its own. A pool places bytes through the real call, and refuses the
// one that a case names. The run of a shell line on a machine is a stand-in, which answers as a case names
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/comms/link.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the place at count `s_place_refused` refused, none where 0
static unsigned int s_place_refused;
static unsigned int s_places;

static void *place_given(const CliDeployPoolCtx *args)
{
    s_places += 1u;
    if (s_places == s_place_refused)
    {
        args->pool->refused = 1;
        return EMBED_NULL;
    }
    return cli_deploy_pool_internal.place(args);
}

static const char *text_store_given(const CliDeployPoolCtx *args)
{
    return cli_deploy_pool_internal.text_store(args);
}

// whether the machine runs the line, and what it says where it does not
static int s_remote_runs;
static const char *s_remote_says;

static int remote_run_given(const CliLinkSizeCfg *args)
{
    if (s_remote_runs)
    {
        mmgr_line_put(args->out, "ran");
        return 1;
    }
    mmgr_line_put(args->err_msg, s_remote_says);
    return 0;
}

static const CliDeployPoolNs s_test_pool = {.place = place_given, .text_store = text_store_given};
static const CliLinkSizeNs s_test_link = {.remote_run = remote_run_given};

#define cli_deploy_pool_internal s_test_pool
#define cli_link_size s_test_link
#include "ui/cli/src/deploy/deploy_read.c"
#undef cli_deploy_pool_internal
#undef cli_link_size

// ---- the fixture ----

// the run that each internal call of a test reads
static CliDeployRun s_run;
static CliDeployTree s_tree;
static char s_root[PATH_MAX_LEN];
// a reason may name a whole path and the words about it
static char s_why[PATH_MAX_LEN * 2u];
static VerbaLinea s_err_msg;
static const CliDeployment *s_read;
static unsigned int s_count;

// whether `text` reads as a local place, 1, or a machine, 0; -1 where it reads as neither
static int position_is_local(const char *text)
{
    CliDeployPosition place;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .run = &s_run, .text = text, .root = "C:/tree",
                      .position_out = &place, .err_msg = &err_msg)
               ? place.here
               : -1;
}

// deploy.json of the tree written with `text`, and read: what the read returns
static int read_of(const char *text)
{
    if (text != EMBED_NULL)
    {
        cli_unity_file(s_root, "deploy.json", text);
    }
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int done = EMBED_CALL(cli_deploy_read, CliDeployRootCtx, .run = &s_run, .root = s_root, .tree = &s_tree,
                                .deployments = &s_read, .count_pointer = &s_count, .err_msg = &s_err_msg);
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("deploy_read", s_root);
    s_place_refused = 0u;
    s_places = 0u;
    s_remote_runs = 1;
    s_remote_says = "";
    s_why[0] = '\0';
}

void tearDown(void)
{
}

// ---- cli_deploy_position ----

void test_a_position_on_a_machine_is_not_local(void)
{
    TEST_ASSERT_EQUAL_INT(0, position_is_local("me@web1:/srv/site"));
}

void test_a_position_in_a_container_is_not_local(void)
{
    TEST_ASSERT_EQUAL_INT(0, position_is_local("docker:web:/srv"));
}

void test_a_folder_is_a_local_position(void)
{
    // a drive is the top of a whole path on Windows alone (path_top)
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_INT(1, position_is_local("C:/www/site"));
    TEST_ASSERT_EQUAL_INT(1, position_is_local("C:"));
#else
    TEST_ASSERT_EQUAL_INT(1, position_is_local("/www/site"));
#endif
}

void test_a_folder_under_the_tree_is_a_local_position(void)
{
    TEST_ASSERT_EQUAL_INT(1, position_is_local("./out"));
}

void test_a_position_is_read_without_the_white_space_rust_trims(void)
{
    // tabs, the no-break space, an em space, the ideographic space, a line separator, and others about the text
    TEST_ASSERT_EQUAL_INT(1, position_is_local(" \t\xc2\xa0\xe2\x80\x83./out\xe3\x80\x80\xe2\x80\xa8\xc2\x85\n"));
    static const char *const s_spaces[8] = {"\xe1\x9a\x80", "\xe2\x80\x8a", "\xe2\x80\xa9", "\xe2\x80\xaf",
                                            "\xe2\x81\x9f", "\x0d",         "\x20",         "\x09"};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        char text[32];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, s_spaces[at]);
        mmgr_line_put(&line, "./a");
        mmgr_line_put(&line, s_spaces[at]);
        (void)mmgr_line_finish(&line);
        TEST_ASSERT_EQUAL_INT(1, position_is_local(text));
    }
    // a text of white space alone. Then a text that ends in a control below the tab, and one that ends in a character
    // past U+2000 that is no white space
    TEST_ASSERT_EQUAL_INT(-1, position_is_local("   "));
    TEST_ASSERT_EQUAL_INT(1, position_is_local("./\x01"));
    TEST_ASSERT_EQUAL_INT(1, position_is_local("./\xe2\x80\x8b"));
}

void test_a_folder_too_long_to_join_is_refused(void)
{
    // a text that fills the trimmed path, and one twice as long that the trimmed path cuts
    static char s_long[PATH_MAX_LEN * 2u];
    s_long[0] = '.';
    s_long[1] = '/';
    memor.set(&(MemoriaCfg){.dst = s_long + 2, .val = 'p', .bytes = EMBED_SIZEOF(s_long) - 3u});
    static const embed_word s_lengths[2] = {PATH_MAX_LEN - 1u, EMBED_SIZEOF(s_long) - 1u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        s_long[s_lengths[at]] = '\0';
        CliDeployPosition place;
        VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
        TEST_ASSERT_FALSE(EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .run = &s_run, .text = s_long,
                                     .root = "/tree", .position_out = &place, .err_msg = &err_msg));
        (void)mmgr_line_finish(&err_msg);
        CLI_TEST_ASSERT_CONTAINS(": its path is too long", s_why);
        s_long[s_lengths[at]] = 'p';
    }
}

// ---- cli_deploy_position_name, cli_deploy_position_folder and cli_deploy_remote_run ----

void test_a_place_names_itself_by_its_folder_or_its_address(void)
{
    CliDeployPosition places[2];
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .run = &s_run, .text = "./out",
                                .root = "/tree", .position_out = &places[0], .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .run = &s_run,
                                .text = "me@web1:/srv/site", .root = "/tree", .position_out = &places[1],
                                .err_msg = &err_msg));
    char name[256];
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .run = &s_run, .place = &places[at],
                   .out = &line);
        (void)mmgr_line_finish(&line);
        CLI_TEST_ASSERT_CONTAINS((at == 0u) ? "out" : "web1", name);
    }
    CLI_TEST_ASSERT_CONTAINS("out", EMBED_CALL(cli_deploy_size_internal.position_folder, CliDeploySizeCtx,
                                               .run = &s_run, .place = &places[0]));
    TEST_ASSERT_EQUAL_STRING("/srv/site", EMBED_CALL(cli_deploy_size_internal.position_folder, CliDeploySizeCtx,
                                                     .run = &s_run, .place = &places[1]));
}

static int remote_ran(const CliDeployPosition *place)
{
    char out_text[64];
    VerbaLinea out = {out_text, EMBED_SIZEOF(out_text), 0ULL};
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int done =
        EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .run = &s_run, .place = place,
                   .line_text = "ls", .input = EMBED_NULL, .size = 0ULL, .out = &out, .err_msg = &s_err_msg);
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

void test_a_shell_line_runs_on_a_machine_and_not_in_a_folder(void)
{
    CliDeployPosition places[2];
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .run = &s_run, .text = "./out",
                                .root = "/tree", .position_out = &places[0], .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .run = &s_run,
                                .text = "me@web1:/srv/site", .root = "/tree", .position_out = &places[1],
                                .err_msg = &err_msg));
    TEST_ASSERT_FALSE(remote_ran(&places[0]));
    TEST_ASSERT_EQUAL_STRING("a folder on this machine does not accept a shell command", s_why);
    TEST_ASSERT_TRUE(remote_ran(&places[1]));
    s_remote_runs = 0;
    s_remote_says = "connection reset";
    TEST_ASSERT_FALSE(remote_ran(&places[1]));
    TEST_ASSERT_EQUAL_STRING("connection reset", s_why);
    s_remote_says = "me@web1: Permission denied (publickey)";
    TEST_ASSERT_FALSE(remote_ran(&places[1]));
    CLI_TEST_ASSERT_CONTAINS("Permission denied (publickey); ", s_why);
    CLI_TEST_ASSERT_CONTAINS(" asks for a password, which impero does not store", s_why);
    s_remote_says = "me@web1's password:";
    TEST_ASSERT_FALSE(remote_ran(&places[1]));
    CLI_TEST_ASSERT_CONTAINS("password:; ", s_why);
}

// ---- cli_deploy_on_position, cli_deploy_text_store and cli_deploy_order ----

void test_a_pool_places_bytes_on_a_words_boundary_until_it_is_full(void)
{
    static CliDeployPool s_pool;
    s_pool.used = 3ULL;
    s_pool.refused = 0;
    char *const placed = cli_deploy_on_position(&(CliDeployPoolCtx){.pool = &s_pool, .size = 5ULL});
    TEST_ASSERT_EQUAL_PTR(s_pool.bytes + 8, placed);
    TEST_ASSERT_EQUAL_UINT64(13ULL, s_pool.used);
    TEST_ASSERT_NULL(cli_deploy_on_position(&(CliDeployPoolCtx){.pool = &s_pool, .size = CLI_DEPLOY_POOL_BYTES}));
    TEST_ASSERT_TRUE(s_pool.refused);
    s_pool.used = CLI_DEPLOY_POOL_BYTES + 1ULL;
    TEST_ASSERT_NULL(cli_deploy_on_position(&(CliDeployPoolCtx){.pool = &s_pool, .size = 0ULL}));
}

void test_a_text_stored_in_a_pool_ends_and_one_that_does_not_fit_is_empty(void)
{
    static CliDeployPool s_pool;
    s_pool.used = 0ULL;
    TEST_ASSERT_EQUAL_STRING("ab",
                             cli_deploy_text_store(&(CliDeployPoolCtx){.pool = &s_pool, .text = "abc", .size = 2ULL}));
    s_pool.used = CLI_DEPLOY_POOL_BYTES;
    TEST_ASSERT_EQUAL_STRING("",
                             cli_deploy_text_store(&(CliDeployPoolCtx){.pool = &s_pool, .text = "abc", .size = 3ULL}));
}

void test_texts_order_by_their_bytes_the_shorter_first(void)
{
    TEST_ASSERT_EQUAL_INT(0, cli_deploy_order(&(CliDeployLeftCtx){.left = "ab", .right = "ab"}));
    TEST_ASSERT_EQUAL_INT(-1, cli_deploy_order(&(CliDeployLeftCtx){.left = "ab", .right = "abc"}));
    TEST_ASSERT_EQUAL_INT(1, cli_deploy_order(&(CliDeployLeftCtx){.left = "b", .right = "abc"}));
}

// ---- cli_deploy_read ----

void test_the_deployments_read_with_their_lists_and_defaults(void)
{
    TEST_ASSERT_TRUE(read_of("{\"deployments\": [{\"name\": \"site\", \"from\": \"out\", \"retain\": 12, "
                             "\"inPlace\": true, \"exclude\": [\"*.log\", \"tmp/\"], \"to\": [\"./a\", \"me@b:/c\"]}, "
                             "{\"name\": \"docs\", \"inPlace\": false, \"exclude\": [], \"to\": []}]}"));
    TEST_ASSERT_EQUAL_UINT(2u, s_count);
    TEST_ASSERT_EQUAL_STRING("site", s_read[0].name);
    TEST_ASSERT_EQUAL_STRING("out", s_read[0].from);
    TEST_ASSERT_EQUAL_UINT64(12ULL, s_read[0].retain);
    TEST_ASSERT_TRUE(s_read[0].in_position);
    TEST_ASSERT_EQUAL_UINT(2u, s_read[0].excludes);
    TEST_ASSERT_EQUAL_STRING("tmp/", s_read[0].exclude[1]);
    TEST_ASSERT_EQUAL_STRING("me@b:/c", s_read[0].to[1]);
    TEST_ASSERT_EQUAL_STRING(".", s_read[1].from);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_read[1].retain);
    TEST_ASSERT_FALSE(s_read[1].in_position);
    TEST_ASSERT_EQUAL_UINT(0u, s_read[1].tos);
}

void test_no_deploy_json_or_one_not_utf8_or_with_none_reads_as_no_deployment(void)
{
    TEST_ASSERT_TRUE(read_of(EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, s_count);
    TEST_ASSERT_TRUE(read_of("{\"deployments\": [\"\xff\"]}"));
    TEST_ASSERT_EQUAL_UINT(0u, s_count);
    TEST_ASSERT_TRUE(read_of("{\"deployments\": []}"));
    TEST_ASSERT_EQUAL_UINT(0u, s_count);
}

void test_a_deploy_json_that_is_no_json_says_why(void)
{
    TEST_ASSERT_FALSE(read_of("{\"deployments\": "));
    CLI_TEST_ASSERT_CONTAINS("deploy.json: ", s_why);
}

void test_each_value_of_the_wrong_type_says_so_as_serde_does(void)
{
    static const char *const s_cases[13][2] = {
        {"[]", "invalid type: sequence, expected struct Named"},
        {"{\"deployments\": {}}", "invalid type: map, expected a sequence"},
        {"{\"deployments\": [5]}", "invalid type: integer, expected struct Deployment"},
        {"{\"deployments\": [{\"name\": true, \"to\": []}]}", "invalid type: boolean, expected a string"},
        {"{\"deployments\": [{\"name\": \"a\", \"from\": null, \"to\": []}]}", "invalid type: null, expected a string"},
        {"{\"deployments\": [{\"name\": \"a\", \"retain\": -1, \"to\": []}]}", "invalid type: integer, expected usize"},
        {"{\"deployments\": [{\"name\": \"a\", \"retain\": 1.5, \"to\": []}]}",
         "invalid type: integer, expected usize"},
        {"{\"deployments\": [{\"name\": \"a\", \"retain\": 99999999999999999999, \"to\": []}]}",
         "invalid type: integer, expected usize"},
        {"{\"deployments\": [{\"name\": \"a\", \"retain\": \"5\", \"to\": []}]}",
         "invalid type: string, expected usize"},
        {"{\"deployments\": [{\"name\": \"a\", \"inPlace\": 1, \"to\": []}]}",
         "invalid type: integer, expected a boolean"},
        {"{\"deployments\": [{\"name\": \"a\", \"exclude\": \"x\", \"to\": []}]}", "invalid type: string, expected a "
                                                                                   "sequence"},
        {"{\"deployments\": [{\"name\": \"a\", \"to\": [false]}]}", "invalid type: boolean, expected a string"},
        {"{\"deployments\": [{\"name\": \"a\", \"to\": [[]]}]}", "invalid type: sequence, expected a string"},
    };
    for (unsigned int at = 0u; at < 13u; at += 1u)
    {
        TEST_ASSERT_FALSE_MESSAGE(read_of(s_cases[at][0]), s_cases[at][0]);
        CLI_TEST_ASSERT_CONTAINS(s_cases[at][1], s_why);
    }
}

void test_a_field_that_is_not_there_says_so_as_serde_does(void)
{
    TEST_ASSERT_FALSE(read_of("{}"));
    TEST_ASSERT_EQUAL_STRING("deploy.json: missing field `deployments`", s_why);
    TEST_ASSERT_FALSE(read_of("{\"deployments\": [{\"to\": []}]}"));
    TEST_ASSERT_EQUAL_STRING("deploy.json: missing field `name`", s_why);
    TEST_ASSERT_FALSE(read_of("{\"deployments\": [{\"name\": \"a\"}]}"));
    TEST_ASSERT_EQUAL_STRING("deploy.json: missing field `to`", s_why);
}

void test_a_pool_too_full_for_the_deployments_or_a_list_says_so(void)
{
    static const char s_one[] = "{\"deployments\": [{\"name\": \"a\", \"exclude\": [\"x\"], \"to\": [\"./b\"]}]}";
    s_place_refused = 1u;
    TEST_ASSERT_FALSE(read_of(s_one));
    TEST_ASSERT_EQUAL_STRING("deploy.json has more deployments than impero supports", s_why);
    s_places = 0u;
    s_place_refused = 2u;
    TEST_ASSERT_FALSE(read_of(s_one));
    TEST_ASSERT_EQUAL_STRING("deploy.json: exclude has more items than impero supports", s_why);
}
