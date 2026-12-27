// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_send.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_send.c
#include "cellularum_laboro/cellularum_laboro.h"
#include "includes/base/pool/pool.h"
#include "includes/base/sort/sort.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The lines that the test's machines ran, each ended. Then the run that fails, counted from 1, 0 for none, and the runs
// counted. Also what each run that lists writes, in turn, EMBED_NULL past the last
static char s_lines_text[1u << 16u];
static VerbaLinea s_lines = {s_lines_text, EMBED_SIZEOF(s_lines_text), 0ULL};
static unsigned int s_fails_at;
static unsigned int s_runs;
static const char *s_listings[4];
static unsigned int s_listed;
// whether a listing fills its line, as one past the room of a listing would
static int s_listing_fills;
// what the run printed, each line ended, and the folder that each sent file comes from
static char s_printed_text[8192];
static VerbaLinea s_printed = {s_printed_text, EMBED_SIZEOF(s_printed_text), 0ULL};
static char s_source[(2u * PATH_MAX_LEN) + 16u];
// whether the test makes its tar, and whether it writes the tar where it makes it
static int s_tar_made;
static int s_tar_written;
// the temporary cells of the deploy owner that the test's guard grants before it refuses one, ~0u for all
static unsigned int s_grants;

static int remote_run_given(const CliDeploySizeCtx *args)
{
    mmgr_line_put(&s_lines, args->line_text);
    mmgr_line_ch(&s_lines, '\n');
    (void)mmgr_line_finish(&s_lines);
    s_runs += 1u;
    if (s_runs == s_fails_at)
    {
        mmgr_line_put(args->err_msg, "refused");
        return 0;
    }
    if ((args->out->capacity != 0ULL) && (s_listed < 4u) && (s_listings[s_listed] != EMBED_NULL))
    {
        mmgr_line_put(args->out, s_listings[s_listed]);
        s_listed += 1u;
        if (s_listing_fills)
        {
            args->out->at = args->out->capacity;
        }
    }
    return 1;
}

static void position_name_given(const CliDeploySizeCtx *args)
{
    mmgr_line_put(args->out, "place:");
    mmgr_line_put(args->out, args->place->here ? args->place->path : args->place->address.folder);
}

static const char *position_folder_given(const CliDeploySizeCtx *args)
{
    return args->place->address.folder;
}

static void print_given(const CliDeployCtx *args)
{
    mmgr_line_put_n(&s_printed, args->line->out, args->line->at);
    mmgr_line_ch(&s_printed, '\n');
    (void)mmgr_line_finish(&s_printed);
}

static void full_given(const CliDeployOutIndexCtx *args)
{
    mmgr_line_put(args->out, s_source);
    mmgr_line_ch(args->out, '/');
    mmgr_line_put(args->out, args->run->sent[args->index].path);
}

static int tar_given(const CliDeployErrMsgPathCtx *args)
{
    if (!s_tar_made)
    {
        mmgr_line_put(args->err_msg, "no tar");
        return 0;
    }
    if (s_tar_written)
    {
        static const unsigned char s_tar[4] = {'T', 'A', 'R', '!'};
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                    .path = args->path, .bytes = s_tar, .size = EMBED_SIZEOF(s_tar)));
    }
    return 1;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses a temporary cell of the deploy owner once s_grants runs out
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_counted(embed_word size, const CellOwner *owner)
{
    if ((owner == g_deploy_owner) && (s_grants != ~0u))
    {
        if (s_grants == 0u)
        {
            return EMBED_NULL;
        }
        s_grants -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

// whether the test's search back for a byte finds none, and whether its parent of a path refuses it
static int s_back_none;
static int s_parent_refused;

// a path's parent as the tree finds it, refused where the case asks
static int parent_given(const PathOutTypeCtx *args)
{
    return !s_parent_refused && path_out_type_internal.path_parent(args);
}

static const PathOutTypeNs s_test_parent = {.path_parent = parent_given};

// whether the test's remove of a path refuses it
static int s_remove_refused;

// a path removed as the tree removes it, refused where the case asks
static int remove_given(const QueryPathSecondsCtx *args)
{
    return !s_remove_refused && query_path_seconds_internal.remove(args);
}

static QueryPathSecondsNs s_test_paths;

// the place after the last of a set's bytes as the tree finds it, 0 where the case asks for none
static unsigned long long back_any_given(const TextAtSizeClassesCfg *args)
{
    return s_back_none ? 0ULL : text_at_size_classes.back_any(args);
}

static TextAtSizeClassesNs s_test_classes;
static CliDeploySizeNs s_test_size;
static CliDeployNsTable s_test_deploy;
static CliDeployOutIndexNs s_test_full;
static CliDeployErrMsgPathNs s_test_tar;

// the source compiled here, with the test's machines, places, printer, sent files, tar and guard
#define cli_deploy_size_internal s_test_size
#define cli_deploy_internal s_test_deploy
#define cli_deploy_out_index_internal s_test_full
#define cli_deploy_err_msg_path_internal s_test_tar
#define g_platform_guard s_test_guard
#define text_at_size_classes s_test_classes
#define path_out_type_internal s_test_parent
#define query_path_seconds_internal s_test_paths
#include "ui/cli/src/deploy/deploy_send.c"
#undef query_path_seconds_internal
#undef text_at_size_classes
#undef path_out_type_internal
#undef cli_deploy_size_internal
#undef cli_deploy_internal
#undef cli_deploy_out_index_internal
#undef cli_deploy_err_msg_path_internal
#undef g_platform_guard

// the run of the cases, its two places, and the files each place changed and the run took out there
static CliDeployRun s_run;
static CliDeployPosition s_place[2];
static CliDeploySent s_sent[2];
static CliDeployPair s_changed[2] = {{"a.txt", ""}, {"keep/c.txt", ""}};
static CliDeployPair s_removed[2] = {{"gone.txt", ""}, {"old/d.txt", ""}};
static CliDeployPair *s_changed_list[2] = {s_changed, s_changed};
static unsigned int s_changed_count[2] = {1u, 1u};
static CliDeployPair *s_removed_list[2] = {s_removed, s_removed};
static unsigned int s_removed_count[2] = {2u, 2u};
// the folder of a case's tree, and why a call failed
static char s_dir[PATH_MAX_LEN];
static char s_why_text[4096];
static VerbaLinea s_why = {s_why_text, EMBED_SIZEOF(s_why_text), 0ULL};

// the full path of `name` in the case's tree into `path`
static void path_of(const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = name, .joined = path);
}

// the files of the release sent to the place at `index`: 1, or 0 with why in s_why_text
static int sent_to(unsigned int index, int releases, int replace, int remove)
{
    s_why.at = 0ULL;
    const int sent = cli_deploy_send_to(&(CliDeployErrMsgCtx){.err_msg = &s_why,
                                                              .index = index,
                                                              .time = 0ULL,
                                                              .replace = replace,
                                                              .remove = remove,
                                                              .releases = releases,
                                                              .release = "r2",
                                                              .run = &s_run,
                                                              .work = EMBED_NULL});
    (void)mmgr_line_finish(&s_why);
    return sent;
}

// the gone files taken out at the place at `index`: 1, or 0 with why in s_why_text
static int removed_at(unsigned int index)
{
    s_why.at = 0ULL;
    const int removed = cli_deploy_remove(
        &(CliDeployErrMsgIndexCtx){.err_msg = &s_why, .index = index, .run = &s_run, .work = EMBED_NULL});
    (void)mmgr_line_finish(&s_why);
    return removed;
}

// each place turned back: 1, or 0 with why in s_why_text
static int rolled_back(void)
{
    s_why.at = 0ULL;
    const int rolled = cli_deploy_roll_back(&(CliDeployTextCtx){.err_msg = &s_why, .run = &s_run, .work = EMBED_NULL});
    (void)mmgr_line_finish(&s_why);
    return rolled;
}

// the old releases of the place at `index` let go of, the newest `retain` kept
static void pruned(unsigned long long retain)
{
    cli_deploy_prune(&(CliDeployIndexCtx){.index = 0u, .retain = retain, .run = &s_run, .work = EMBED_NULL});
}

void setUp(void)
{
    cli_unity_begun();
    s_lines.at = 0ULL;
    s_lines_text[0] = '\0';
    s_fails_at = 0u;
    s_runs = 0u;
    s_listings[0] = EMBED_NULL;
    s_listed = 0u;
    s_listing_fills = 0;
    s_printed.at = 0ULL;
    s_printed_text[0] = '\0';
    s_tar_made = 1;
    s_tar_written = 1;
    s_grants = ~0u;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_counted;
    s_test_size = cli_deploy_size_internal;
    s_test_size.remote_run = remote_run_given;
    s_test_size.position_name = position_name_given;
    s_test_size.position_folder = position_folder_given;
    s_test_deploy = cli_deploy_internal;
    s_test_deploy.print = print_given;
    s_test_full = cli_deploy_out_index_internal;
    s_test_full.full = full_given;
    s_test_tar = cli_deploy_err_msg_path_internal;
    s_test_tar.tar = tar_given;
    s_test_classes = text_at_size_classes;
    s_test_classes.back_any = back_any_given;
    s_back_none = 0;
    s_parent_refused = 0;
    s_remove_refused = 0;
    s_test_paths = query_path_seconds_internal;
    s_test_paths.remove = remove_given;
    s_changed_list[0] = s_changed;
    s_changed_count[0] = 1u;
    s_removed_list[0] = s_removed;
    s_removed_count[0] = 2u;
    cli_unity_folder("deploy_send", s_dir);
    path_of("src", s_source);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_source));
    cli_unity_file(s_dir, "src/a.txt", "a");
    memor.set(&(MemoriaCfg){.dst = &s_run.deployment, .val = 0, .bytes = EMBED_SIZEOF(s_run.deployment)});
    s_run.pool.used = 0ULL;
    s_run.pool.refused = 0;
    memor.set(&(MemoriaCfg){.dst = s_place, .val = 0, .bytes = EMBED_SIZEOF(s_place)});
    memor.cpy(&(MemoriaCfg){.dst = s_place[0].address.folder, .src = "/srv/app", .bytes = 9u});
    memor.cpy(&(MemoriaCfg){.dst = s_place[1].address.folder, .src = "/srv/two", .bytes = 9u});
    s_run.place = s_place;
    s_run.positions = 1u;
    s_sent[0] = (CliDeploySent){"a.txt", 0644u, ""};
    s_sent[1] = (CliDeploySent){"sub/b.txt", 0644u, ""};
    s_run.sent = s_sent;
    s_run.sents = 2u;
    s_run.changed_list = s_changed_list;
    s_run.changed = s_changed_count;
    s_run.removed_list = s_removed_list;
    s_run.deleted = s_removed_count;
    s_why_text[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_switch_line_turns_current_to_the_release(void)
{
    char line[512];
    VerbaLinea out = {line, EMBED_SIZEOF(line), 0ULL};
    cli_deploy_switch_line(&(CliDeployOutCtx){.out = &out, .folder = "/srv/app", .release = "r2", .run = &s_run});
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("cd ", line);
    CLI_TEST_ASSERT_CONTAINS("/srv/app", line);
    CLI_TEST_ASSERT_CONTAINS(" && ln -sfn ", line);
    CLI_TEST_ASSERT_CONTAINS("releases/r2", line);
    CLI_TEST_ASSERT_CONTAINS("mv -fT current.orior current", line);
}

// the folder `name` of the case's tree made
static void folder_made(const char *name)
{
    char path[PATH_MAX_LEN];
    path_of(name, path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
}

// whether the file `name` of the case's tree is there
static int file_there(const char *name)
{
    char path[PATH_MAX_LEN];
    path_of(name, path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// the place at 0 made the folder `name` of the case's tree on this machine
static void place_here(const char *name)
{
    s_place[0].here = 1;
    path_of(name, s_place[0].path);
}

void test_files_sent_here_are_copied_but_those_the_place_keeps(void)
{
    folder_made("src/sub");
    cli_unity_file(s_dir, "src/sub/b.txt", "b");
    place_here("out");
    TEST_ASSERT_EQUAL_INT(1, sent_to(0u, 0, 0, 0));
    TEST_ASSERT_TRUE(file_there("out/sub/b.txt"));
    TEST_ASSERT_FALSE(file_there("out/a.txt"));
    TEST_ASSERT_EQUAL_INT(1, sent_to(0u, 0, 1, 0));
    TEST_ASSERT_TRUE(file_there("out/a.txt"));
}

void test_a_file_sent_here_that_cannot_be_read_or_whose_folder_cannot_be_made_says_so(void)
{
    place_here("out");
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 0, 0, 0));
    CLI_TEST_ASSERT_CONTAINS("sub/b.txt", s_why_text);
    folder_made("blocked");
    cli_unity_file(s_dir, "blocked/sub", "a file in the place of the folder");
    place_here("blocked");
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 0, 0, 0));
    CLI_TEST_ASSERT_CONTAINS("sub/b.txt", s_why_text);
    static char s_long[(2u * PATH_MAX_LEN) + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'l', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    s_sent[1].path = s_long;
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 0, 1, 0));
    TEST_ASSERT_NOT_EQUAL(0ULL, s_why.at);
    s_sent[1].path = "sub/b.txt";
    memor.cpy(&(MemoriaCfg){.dst = s_source, .src = s_long, .bytes = EMBED_SIZEOF(s_long)});
    s_source[0] = '/';
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 0, 1, 0));
    path_of("src", s_source);
    s_parent_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 0, 1, 0));
    CLI_TEST_ASSERT_CONTAINS("sub/b.txt", s_why_text);
}

void test_a_release_goes_to_a_machine_as_a_tar_with_the_files_it_keeps_copied_from_current(void)
{
    TEST_ASSERT_EQUAL_INT(1, sent_to(0u, 1, 0, 0));
    CLI_TEST_ASSERT_CONTAINS("/srv/app/releases/r2", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS(" && tar -x -f - -C ", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS("mkdir -p ", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS(" && cp -p ", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS("/srv/app/current/a.txt", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS("/srv/app/current/old/d.txt", s_lines_text);
    TEST_ASSERT_EQUAL_UINT(2u, s_runs);
}

void test_files_sent_into_the_folder_itself_or_with_nothing_kept_need_no_copies(void)
{
    TEST_ASSERT_EQUAL_INT(1, sent_to(0u, 0, 0, 0));
    CLI_TEST_ASSERT_NOT_CONTAINS("releases", s_lines_text);
    TEST_ASSERT_EQUAL_UINT(1u, s_runs);
    TEST_ASSERT_EQUAL_INT(1, sent_to(0u, 1, 1, 1));
    TEST_ASSERT_EQUAL_UINT(2u, s_runs);
}

void test_a_release_whose_tar_or_its_run_fails_is_not_sent(void)
{
    s_tar_made = 0;
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 1, 0, 0));
    CLI_TEST_ASSERT_CONTAINS("no tar", s_why_text);
    s_tar_made = 1;
    s_tar_written = 0;
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 1, 0, 0));
    CLI_TEST_ASSERT_CONTAINS(".tar", s_why_text);
    s_tar_written = 1;
    s_runs = 0u;
    s_fails_at = 1u;
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 1, 0, 0));
    s_runs = 0u;
    s_fails_at = 2u;
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 1, 0, 0));
}

// `count` kept files of the place at 0, each with a path near the longest, so that their copies run past a line
static void many_kept(unsigned int count)
{
    static char s_long[PATH_MAX_LEN - 64u];
    static CliDeployPair s_many[1200];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'k', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_many[at] = (CliDeployPair){s_long, ""};
    }
    s_changed_list[0] = s_many;
    s_changed_count[0] = count;
    s_removed_list[0] = s_many;
    s_removed_count[0] = count;
}

void test_copies_or_removals_past_a_line_are_refused(void)
{
    many_kept(1200u);
    TEST_ASSERT_EQUAL_INT(0, sent_to(0u, 1, 0, 1));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("deploy-send.copy-command-too-long"), s_why_text);
    TEST_ASSERT_EQUAL_INT(0, removed_at(0u));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("deploy-send.delete-command-too-long"), s_why_text);
    s_changed_list[0] = s_changed;
    s_changed_count[0] = 1u;
    s_removed_list[0] = s_removed;
    s_removed_count[0] = 2u;
}

void test_old_releases_go_but_the_newest_and_the_one_current_names(void)
{
    s_listings[0] = "r1\nr4\n r3 \n\nr2\n<current>\n releases/r3/\n";
    pruned(1ULL);
    CLI_TEST_ASSERT_CONTAINS(" && rm -rf --", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS("place:/srv/app: removed 2 old releases", s_printed_text);
    s_lines.at = 0ULL;
    s_printed.at = 0ULL;
    s_listed = 0u;
    s_listings[0] = "r1\nr2\nr3\n<current>\nelsewhere\n";
    pruned(2ULL);
    CLI_TEST_ASSERT_CONTAINS("place:/srv/app", s_printed_text);
    s_printed.at = 0ULL;
    s_printed_text[0] = '\0';
    s_listed = 0u;
    s_listings[0] = "r1\nr2\nr3";
    pruned(0ULL);
    TEST_ASSERT_NOT_EQUAL(0ULL, s_printed.at);
}

void test_a_place_with_no_old_release_or_whose_listing_or_removal_fails_removes_none(void)
{
    s_listings[0] = "r1\n<current>\nreleases/r1\n";
    pruned(1ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_runs);
    s_fails_at = 1u;
    s_runs = 0u;
    pruned(1ULL);
    s_fails_at = 2u;
    s_runs = 0u;
    s_listed = 0u;
    s_listings[0] = "r1\nr2\nr3\n";
    pruned(1ULL);
    s_fails_at = 0u;
    s_listed = 0u;
    s_listing_fills = 1;
    pruned(1ULL);
    TEST_ASSERT_EQUAL_STRING("", s_printed_text);
}

void test_a_prune_or_roll_back_whose_cells_the_pool_refuses_does_nothing(void)
{
    s_listings[0] = "r1\nr2\nr3\n";
    s_grants = 0u;
    pruned(1ULL);
    TEST_ASSERT_EQUAL_STRING("", s_printed_text);
    s_grants = ~0u;
    cli_unity_pool_filled(g_deploy_owner);
    pruned(1ULL);
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    cli_unity_pool_emptied();
    CLI_TEST_ASSERT_CONTAINS(command_line_message("deploy-send.cells-cannot-meet-what"), s_why_text);
}

void test_each_place_turns_back_to_the_release_before_the_one_it_runs(void)
{
    s_run.positions = 2u;
    s_listings[0] = "r1\nr2\n<current>\nreleases/r2\n";
    s_listings[1] = "a\nb\nc\n<current>\nreleases/c\n";
    TEST_ASSERT_EQUAL_INT(1, rolled_back());
    CLI_TEST_ASSERT_CONTAINS("releases/r1", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS("releases/b", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS("place:/srv/two", s_printed_text);
}

void test_a_place_with_no_release_before_or_that_cannot_list_or_switch_is_not_turned_back(void)
{
    s_listings[0] = "r1\nr2\n<current>\nreleases/r1\n";
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    CLI_TEST_ASSERT_CONTAINS("place:/srv/app", s_why_text);
    s_listed = 0u;
    s_listings[0] = "r1\nr2\n<current>\nreleases/r9\n";
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    s_listed = 0u;
    s_listings[0] = "r1\nr2\n";
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    s_runs = 0u;
    s_fails_at = 1u;
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    CLI_TEST_ASSERT_CONTAINS("refused", s_why_text);
    s_runs = 0u;
    s_fails_at = 2u;
    s_listed = 0u;
    s_listings[0] = "r1\nr2\n<current>\nreleases/r2\n";
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    CLI_TEST_ASSERT_CONTAINS("refused", s_why_text);
}

void test_a_place_here_or_in_position_or_a_full_pool_is_not_turned_back(void)
{
    s_run.deployment.in_position = 1;
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    CLI_TEST_ASSERT_CONTAINS("place:/srv/app", s_why_text);
    s_run.deployment.in_position = 0;
    s_place[0].here = 1;
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    s_place[0].here = 0;
    s_run.pool.used = CLI_DEPLOY_POOL_BYTES;
    TEST_ASSERT_EQUAL_INT(0, rolled_back());
    CLI_TEST_ASSERT_CONTAINS(command_line_message("deploy-send.no-place-rolled-back"), s_why_text);
}

void test_gone_files_are_taken_out_here_or_on_a_machine_and_each_printed(void)
{
    TEST_ASSERT_EQUAL_INT(1, removed_at(0u));
    CLI_TEST_ASSERT_CONTAINS(" && rm -f --", s_lines_text);
    CLI_TEST_ASSERT_CONTAINS("deleted gone.txt at place:/srv/app\ndeleted old/d.txt at place:/srv/app\n",
                             s_printed_text);
    s_fails_at = 2u;
    TEST_ASSERT_EQUAL_INT(0, removed_at(0u));
    s_removed_count[0] = 0u;
    TEST_ASSERT_EQUAL_INT(1, removed_at(0u));
    s_removed_count[0] = 2u;
    place_here("out");
    folder_made("out/old");
    cli_unity_file(s_dir, "out/gone.txt", "g");
    cli_unity_file(s_dir, "out/old/d.txt", "d");
    TEST_ASSERT_EQUAL_INT(1, removed_at(0u));
    TEST_ASSERT_FALSE(file_there("out/gone.txt"));
    static char s_long[(2u * PATH_MAX_LEN) + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'l', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    CliDeployPair far[1] = {{s_long, ""}};
    s_removed_list[0] = far;
    s_removed_count[0] = 1u;
    TEST_ASSERT_EQUAL_INT(0, removed_at(0u));
    CLI_TEST_ASSERT_CONTAINS("lll", s_why_text);
    s_removed_list[0] = s_removed;
    s_remove_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, removed_at(0u));
    CLI_TEST_ASSERT_CONTAINS("gone.txt", s_why_text);
    s_removed_list[0] = s_removed;
    s_removed_count[0] = 2u;
}

void test_a_kept_file_whose_place_has_no_folder_is_made_at_the_top(void)
{
    s_back_none = 1;
    TEST_ASSERT_EQUAL_INT(1, sent_to(0u, 1, 0, 0));
    CLI_TEST_ASSERT_CONTAINS("mkdir -p ", s_lines_text);
}
