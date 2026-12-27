// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_standing.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_standing.c
//
// Its cases come from the first suite test_deploy.
//
// test_deploy.c: patterns leave out names, paths and folders, and a release takes its UTC time as its name. A place is
// a machine or a local folder. A tar stream contains each file with its mode and a long name in a PAX header. A
// difference shows removed and added lines
//
// The hashes at a place and the record of the last send are stand-ins, which give the pairs that a case names. So are
// the print of a line, the name of a place, the run on a machine elsewhere, and the path of the record. A place here is
// a folder of the case, and the files the run sends are in another. The pool's temporary cells refuse the one that a
// case names
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the pairs at the place and those of the last send, each list sorted by path, and whether the hashes read
static const CliDeployPair *s_there;
static unsigned int s_there_count;
static const CliDeployPair *s_last;
static unsigned int s_last_count;
static int s_hashes_read;

static int hashes_given(const CliDeployErrMsgIndexCtx *args)
{
    if (!s_hashes_read)
    {
        mmgr_line_put(args->err_msg, "no hashes");
        return 0;
    }
    args->work->there = (CliDeployPair *)(embed_word)s_there;
    args->work->there_count = s_there_count;
    return 1;
}

static void last_read_given(const CliDeployErrMsgIndexCtx *args)
{
    args->work->last = (CliDeployPair *)(embed_word)s_last;
    args->work->last_count = s_last_count;
}

// the lines the run printed, each after a `|`
static char s_printed[1u << 16u];

static void print_given(const CliDeployCtx *args)
{
    VerbaLinea line = {s_printed, EMBED_SIZEOF(s_printed), CLI_UNITY_LENGTH(s_printed)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, args->line->out, args->line->at);
    (void)mmgr_line_finish(&line);
}

static void position_name_given(const CliDeploySizeCtx *args)
{
    mmgr_line_put(args->out, args->place->here ? "here" : "host");
}

// what the machine elsewhere answers, EMBED_NULL where it does not run, and the command it got
static const char *s_remote;
static unsigned long long s_remote_size;
static char s_command[4096];

static int remote_run_given(const CliDeploySizeCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_command, .src = args->line_text, .cap = EMBED_SIZEOF(s_command)});
    if (s_remote == EMBED_NULL)
    {
        return 0;
    }
    mmgr_line_put_n(args->out, s_remote, (s_remote_size != 0ULL) ? s_remote_size : CLI_UNITY_LENGTH(s_remote));
    return 1;
}

// the bytes the record's text grows to, the usual where 0
static unsigned long long s_record_max;

static void text_begun_given(PlatformText *text, unsigned long long max, unsigned int place, int tier)
{
    platform_text_begun(text, (s_record_max != 0ULL) ? s_record_max : max, place, tier);
}

// the record's path, none where it is EMBED_NULL
static const char *s_record_path;

static int record_path_given(const CliDeployIndexPathCtx *args)
{
    if (s_record_path == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_record_path, .cap = PATH_MAX_LEN});
    return 1;
}

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CliDeployErrMsgIndexNs s_test_index = {.last_read = last_read_given, .hashes = hashes_given};
static const CliDeployNsTable s_test_print = {.print = print_given};
static const CliDeploySizeNs s_test_size = {.position_name = position_name_given, .remote_run = remote_run_given};
static const CliDeployIndexPathNs s_test_record = {.record_path = record_path_given};

#define cli_deploy_err_msg_index_internal s_test_index
#define cli_deploy_internal s_test_print
#define cli_deploy_size_internal s_test_size
#define cli_deploy_index_path_internal s_test_record
#define g_platform_guard s_test_guard
#define platform_text_begun text_begun_given
#include "ui/cli/src/deploy/deploy_standing.c"
#undef platform_text_begun
#undef cli_deploy_err_msg_index_internal
#undef cli_deploy_internal
#undef cli_deploy_size_internal
#undef cli_deploy_index_path_internal
#undef g_platform_guard

// ---- the run ----

static CliDeployRun s_run;
static CliDeployWork s_work;
static CliDeployPosition s_places[2];
static CliDeploySent s_sent[4];
static CliDeployPair *s_changed_list[2];
static unsigned int s_changed[2];
static CliDeployPair *s_removed_list[2];
static unsigned int s_deleted[2];
static char s_root[PATH_MAX_LEN];
static char s_place[PATH_MAX_LEN];
static char s_why[256];
static VerbaLinea s_err_msg;

// a file the run sends, its path and hash, written in the tree's sent folder with `text` where it is not EMBED_NULL
static void sent_add(const char *path, const char *hash, const char *text)
{
    CliDeploySent *const one = &s_sent[s_run.sents];
    one->path = path;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = one->hash, .src = hash, .cap = EMBED_SIZEOF(one->hash)});
    s_run.sents += 1u;
    if (text != EMBED_NULL)
    {
        char folder[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "site", .joined = folder);
        cli_unity_file(folder, path, text);
    }
}

static int existing(unsigned int index, int replace, int remove)
{
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int done =
        EMBED_CALL(cli_deploy_existing, CliDeployErrMsgIndexCtx, .run = &s_run, .work = &s_work, .index = index,
                   .folder = s_place, .replace = replace, .remove = remove, .err_msg = &s_err_msg);
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

static void difference(const char *old, const char *new_text)
{
    EMBED_CALL(cli_deploy_difference, CliDeployOldCtx, .run = &s_run, .work = &s_work, .old = old,
               .old_size = CLI_UNITY_LENGTH(old), .new_text = new_text, .new_size = CLI_UNITY_LENGTH(new_text));
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("deploy_standing", s_root);
    char site[PATH_MAX_LEN];
    cli_unity_folder("deploy_standing/site", site);
    cli_unity_folder("deploy_standing_place", s_place);
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
    memor.set(&(MemoriaCfg){.dst = &s_work, .val = 0, .bytes = EMBED_SIZEOF(s_work)});
    memor.set(&(MemoriaCfg){.dst = s_places, .val = 0, .bytes = EMBED_SIZEOF(s_places)});
    s_places[0].here = 1;
    s_run.root = s_root;
    s_run.deployment.name = "site";
    s_run.deployment.from = "site";
    s_run.place = s_places;
    s_run.positions = 2u;
    s_run.sent = s_sent;
    s_run.changed_list = s_changed_list;
    s_run.changed = s_changed;
    s_run.removed_list = s_removed_list;
    s_run.deleted = s_deleted;
    s_there = EMBED_NULL;
    s_there_count = 0u;
    s_last = EMBED_NULL;
    s_last_count = 0u;
    s_hashes_read = 1;
    s_printed[0] = '\0';
    s_remote = EMBED_NULL;
    s_remote_size = 0ULL;
    s_command[0] = '\0';
    s_record_path = EMBED_NULL;
    s_record_max = 0ULL;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
}

void tearDown(void)
{
}

// ---- cli_deploy_difference ----

void test_a_difference_shows_the_removed_and_added_lines(void)
{
    difference("a\nb\nc\n", "a\nB\nc\n");
    TEST_ASSERT_EQUAL_STRING("|  @@ line 2|  - b|  + B", s_printed);
}

void test_a_difference_reads_lines_as_rust_splits_them(void)
{
    difference("one\r\ntwo\r\n\rthree", "one\ntwo\n\rfour\nfive");
    TEST_ASSERT_EQUAL_STRING("|  @@ line 3|  - \rthree|  + \rfour|  + five", s_printed);
    s_printed[0] = '\0';
    difference("", "new\n");
    TEST_ASSERT_EQUAL_STRING("|  @@ line 1|  + new", s_printed);
    s_printed[0] = '\0';
    difference("same\n", "same\n");
    TEST_ASSERT_EQUAL_STRING("|  @@ line 2", s_printed);
    // the new text is the old's head, and then its tail
    s_printed[0] = '\0';
    difference("a\nb\n", "a\n");
    TEST_ASSERT_EQUAL_STRING("|  @@ line 2|  - b", s_printed);
    s_printed[0] = '\0';
    difference("x\na\n", "a\n");
    TEST_ASSERT_EQUAL_STRING("|  @@ line 1|  - x", s_printed);
}

void test_texts_of_too_many_lines_or_with_no_cell_show_no_difference(void)
{
    static char s_many[(CLI_DEPLOY_LINES + 2u) + 1u];
    memor.set(&(MemoriaCfg){.dst = s_many, .val = '\n', .bytes = CLI_DEPLOY_LINES + 2u});
    s_many[CLI_DEPLOY_LINES + 2u] = '\0';
    difference(s_many, "a\n");
    difference("a\n", s_many);
    TEST_ASSERT_EQUAL_STRING("", s_printed);
    s_refused = 1u;
    difference("a\n", "b\n");
    TEST_ASSERT_EQUAL_STRING("", s_printed);
}

// ---- cli_deploy_existing ----

void test_a_place_whose_hashes_do_not_read_says_why(void)
{
    s_hashes_read = 0;
    TEST_ASSERT_FALSE(existing(0u, 0, 0));
    TEST_ASSERT_EQUAL_STRING("no hashes", s_why);
}

void test_a_file_changed_at_the_place_shows_its_difference(void)
{
    // a.txt changed there, and b.txt is as the last send left it. c.txt changed there to what the run sends now. The
    // last send had no d.txt. e.txt changed there, and the tree no longer has it
    static const CliDeployPair s_at[5] = {
        {"a.txt", "h-a-there"}, {"b.txt", "h-b"}, {"c.txt", "h-c-new"}, {"d.txt", "h-d"}, {"e.txt", "h-e-there"}};
    static const CliDeployPair s_sent_last[4] = {
        {"a.txt", "h-a"}, {"b.txt", "h-b"}, {"c.txt", "h-c"}, {"e.txt", "h-e"}};
    s_there = s_at;
    s_there_count = 5u;
    s_last = s_sent_last;
    s_last_count = 4u;
    sent_add("a.txt", "h-a-now", "one\ntwo\n");
    sent_add("b.txt", "h-b", "b\n");
    sent_add("c.txt", "h-c-new", "c\n");
    sent_add("d.txt", "h-d", "d\n");
    cli_unity_file(s_place, "a.txt", "one\nTWO\n");
    TEST_ASSERT_TRUE(existing(0u, 0, 0));
    TEST_ASSERT_EQUAL_UINT(2u, s_changed[0]);
    TEST_ASSERT_EQUAL_STRING("a.txt", s_changed_list[0][0].path);
    TEST_ASSERT_EQUAL_STRING("h-a-there", s_changed_list[0][0].text);
    TEST_ASSERT_EQUAL_STRING("e.txt", s_changed_list[0][1].path);
    TEST_ASSERT_EQUAL_UINT(1u, s_deleted[0]);
    TEST_ASSERT_EQUAL_STRING("e.txt", s_removed_list[0][0].path);
    CLI_TEST_ASSERT_CONTAINS("|a.txt changed on here after the last deploy, and will be kept:|  @@ line 2|  - TWO|  "
                             "+ two|e.txt changed on here after the last deploy, and will be kept:",
                             s_printed);
    CLI_TEST_ASSERT_CONTAINS("|e.txt is on here but no longer in the project, and will be kept", s_printed);
}

void test_a_change_to_be_replaced_and_a_file_gone_to_be_deleted_say_so(void)
{
    static const CliDeployPair s_at[2] = {{"a.txt", "h-a-there"}, {"z.txt", "h-z"}};
    static const CliDeployPair s_sent_last[1] = {{"a.txt", "h-a"}};
    s_there = s_at;
    s_there_count = 2u;
    s_last = s_sent_last;
    s_last_count = 1u;
    sent_add("a.txt", "h-a-now", EMBED_NULL);
    s_run.deployment.in_position = 1;
    TEST_ASSERT_TRUE(existing(0u, 1, 1));
    CLI_TEST_ASSERT_CONTAINS("|a.txt changed on here after the last deploy, and will be replaced:", s_printed);
    CLI_TEST_ASSERT_CONTAINS("|z.txt is on here but no longer in the project, and will be deleted", s_printed);
}

void test_a_file_gone_from_a_release_elsewhere_is_left_out_unless_a_pattern_leaves_it_out(void)
{
    static const CliDeployPair s_at[2] = {{"keep.log", "h-l"}, {"z.txt", "h-z"}};
    static const char *s_patterns[1] = {"*.log"};
    s_there = s_at;
    s_there_count = 2u;
    s_run.pattern = s_patterns;
    s_run.patterns = 1u;
    TEST_ASSERT_TRUE(existing(1u, 0, 1));
    TEST_ASSERT_EQUAL_UINT(1u, s_deleted[1]);
    TEST_ASSERT_EQUAL_STRING("|z.txt is on host but no longer in the project, and will be left out of the new release",
                             s_printed);
}

void test_a_copy_elsewhere_is_read_by_its_machine(void)
{
    static const CliDeployPair s_at[1] = {{"a.txt", "h-a-there"}};
    static const CliDeployPair s_sent_last[1] = {{"a.txt", "h-a"}};
    s_there = s_at;
    s_there_count = 1u;
    s_last = s_sent_last;
    s_last_count = 1u;
    sent_add("a.txt", "h-a-now", "new\n");
    s_remote = "old\n";
    TEST_ASSERT_TRUE(existing(1u, 0, 0));
    CLI_TEST_ASSERT_CONTAINS("|  - old|  + new", s_printed);
    CLI_TEST_ASSERT_CONTAINS("head -c 65537 ", s_command);
    // the machine does not answer, and the change shows with no difference
    s_printed[0] = '\0';
    s_remote = EMBED_NULL;
    TEST_ASSERT_TRUE(existing(1u, 0, 0));
    TEST_ASSERT_EQUAL_STRING("|a.txt changed on host after the last deploy, and will be kept:", s_printed);
}

void test_a_copy_that_is_no_text_or_too_large_shows_no_difference(void)
{
    static const CliDeployPair s_at[1] = {{"a.txt", "h-a-there"}};
    static const CliDeployPair s_sent_last[1] = {{"a.txt", "h-a"}};
    s_there = s_at;
    s_there_count = 1u;
    s_last = s_sent_last;
    s_last_count = 1u;
    sent_add("a.txt", "h-a-now", "new\n");
    static char s_big[CLI_DEPLOY_COMPARED + 4u];
    memor.set(&(MemoriaCfg){.dst = s_big, .val = 'b', .bytes = CLI_DEPLOY_COMPARED + 1u});
    s_big[CLI_DEPLOY_COMPARED + 1u] = '\0';
    // A copy here past the max, and one here not there. Then one elsewhere past the max or past its cell, and one with
    // a zero byte
    cli_unity_file(s_place, "a.txt", s_big);
    TEST_ASSERT_TRUE(existing(0u, 0, 0));
    cli_unity_folder("deploy_standing_place", s_place);
    TEST_ASSERT_TRUE(existing(0u, 0, 0));
    s_remote = s_big;
    TEST_ASSERT_TRUE(existing(1u, 0, 0));
    static char s_huge[(CLI_DEPLOY_COMPARED * 2u) + 4u];
    memor.set(&(MemoriaCfg){.dst = s_huge, .val = 'h', .bytes = CLI_DEPLOY_COMPARED * 2u});
    s_huge[CLI_DEPLOY_COMPARED * 2u] = '\0';
    s_remote = s_huge;
    TEST_ASSERT_TRUE(existing(1u, 0, 0));
    s_remote = "a\0b";
    s_remote_size = 3ULL;
    TEST_ASSERT_TRUE(existing(1u, 0, 0));
    TEST_ASSERT_NULL(
        cellul.find(&(CatenaFinitaCfg){.src = s_printed, .cap = POOL_BYTES, .other = "@@", .other_cap = POOL_BYTES}));
}

void test_our_copy_that_is_not_there_or_no_text_shows_no_difference(void)
{
    static const CliDeployPair s_at[2] = {{"a.txt", "h-a-there"}, {"b.txt", "h-b-there"}};
    static const CliDeployPair s_sent_last[2] = {{"a.txt", "h-a"}, {"b.txt", "h-b"}};
    s_there = s_at;
    s_there_count = 2u;
    s_last = s_sent_last;
    s_last_count = 2u;
    sent_add("a.txt", "h-a-now", EMBED_NULL);
    sent_add("b.txt", "h-b-now", "\xff\xfe\n");
    cli_unity_file(s_place, "a.txt", "old\n");
    cli_unity_file(s_place, "b.txt", "old\n");
    TEST_ASSERT_TRUE(existing(0u, 0, 0));
    TEST_ASSERT_NULL(
        cellul.find(&(CatenaFinitaCfg){.src = s_printed, .cap = POOL_BYTES, .other = "@@", .other_cap = POOL_BYTES}));
}

void test_no_cell_for_a_copy_there_shows_no_difference(void)
{
    static const CliDeployPair s_at[1] = {{"a.txt", "h-a-there"}};
    static const CliDeployPair s_sent_last[1] = {{"a.txt", "h-a"}};
    s_there = s_at;
    s_there_count = 1u;
    s_last = s_sent_last;
    s_last_count = 1u;
    sent_add("a.txt", "h-a-now", "new\n");
    cli_unity_file(s_place, "a.txt", "old\n");
    s_refused = 1u;
    TEST_ASSERT_TRUE(existing(0u, 0, 0));
    TEST_ASSERT_EQUAL_STRING("|a.txt changed on here after the last deploy, and will be kept:", s_printed);
}

void test_a_pool_too_full_for_the_lists_says_so(void)
{
    static const CliDeployPair s_at[1] = {{"z.txt", "h-z"}};
    s_there = s_at;
    s_there_count = 1u;
    s_run.pool.used = CLI_DEPLOY_POOL_BYTES;
    TEST_ASSERT_FALSE(existing(0u, 0, 0));
    TEST_ASSERT_EQUAL_STRING(command_line_message("deploy-send.more-files-than-impero"), s_why);
    TEST_ASSERT_EQUAL_UINT(0u, s_deleted[0]);
}

// ---- cli_deploy_record ----

static void recorded(int replace)
{
    EMBED_CALL(cli_deploy_record, CliDeployErrMsgIndexCtx, .run = &s_run, .work = &s_work, .index = 0u,
               .replace = replace);
}

static const char *record_read(void)
{
    static char s_text[4096];
    unsigned long long size = 0ULL;
    unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_record_path,
                                            .size_pointer = &size, .owner = g_deploy_owner);
    TEST_ASSERT_NOT_NULL(bytes);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_text, .src = (const char *)bytes, .cap = EMBED_SIZEOF(s_text)});
    g_platform_guard->buf_release(bytes, g_deploy_owner);
    return s_text;
}

void test_the_record_holds_the_files_sent_and_those_kept_in_order(void)
{
    static char s_path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "records/site.json", .joined = s_path);
    s_record_path = s_path;
    sent_add("b.txt", "h-b", EMBED_NULL);
    sent_add("d.txt", "h-d", EMBED_NULL);
    static CliDeployPair s_kept[3] = {{"a.txt", "k-a"}, {"b.txt", "k-b"}, {"e.txt", "k-e"}};
    s_changed_list[0] = s_kept;
    s_changed[0] = 3u;
    recorded(0);
    TEST_ASSERT_EQUAL_STRING("{\n  \"a.txt\": \"k-a\",\n  \"b.txt\": \"k-b\",\n  \"d.txt\": \"h-d\",\n  \"e.txt\": "
                             "\"k-e\"\n}",
                             record_read());
    recorded(1);
    TEST_ASSERT_EQUAL_STRING("{\n  \"b.txt\": \"h-b\",\n  \"d.txt\": \"h-d\"\n}", record_read());
    s_run.sents = 0u;
    recorded(1);
    TEST_ASSERT_EQUAL_STRING("{}", record_read());
}

void test_a_record_past_the_room_of_its_text_is_not_written(void)
{
    static char s_path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "records/site.json", .joined = s_path);
    s_record_path = s_path;
    sent_add("b.txt", "h-b", EMBED_NULL);
    s_record_max = 8ULL;
    recorded(1);
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = s_path));
}

void test_no_record_is_written_where_its_path_is_none_or_has_no_folder(void)
{
    recorded(0);
    s_record_path = "record.json";
    recorded(0);
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = "record.json"));
}
