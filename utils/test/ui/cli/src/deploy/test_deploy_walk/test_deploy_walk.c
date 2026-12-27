// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_walk.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_walk.c
//
// Each case walks a folder of the case's tree, which is no git repository. Thus each file's mode comes from its own
// bits. The patterns, the pools and the hashes are the deployment's own
#if !defined(_WIN32)
#include "includes/platform/posix/posix_kernel.h"
#endif
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/platform/platform.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the fixture ----

static CliDeployRun s_run;
static char s_root[PATH_MAX_LEN];
static char s_why_buf[1024];
static VerbaLinea s_why;
static const char *s_patterns[2] = {"*.log", "cache/"};

// the folder `relative` under the tree made, and its full path into `full`
static void folder_made(const char *relative, char *full)
{
    char name[PATH_MAX_LEN * 2u];
    VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&line, "deploy_walk/");
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = name));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = full);
}

// the file `name` written with `text` in the folder `relative` under the tree
static void file_made(const char *relative, const char *name, const char *text)
{
    char full[PATH_MAX_LEN];
    folder_made(relative, full);
    cli_unity_file(full, name, text);
}

// the deployment `site` of the folder `from` gathered: what the call answers
static int gathered(const char *from)
{
    s_run.deployment.name = "site";
    s_run.deployment.from = from;
    s_why = (VerbaLinea){s_why_buf, EMBED_SIZEOF(s_why_buf), 0ULL};
    const int done = cli_deploy_gather(&(CliDeployTextCtx){.err_msg = &s_why, .run = &s_run});
    (void)mmgr_line_finish(&s_why);
    return done;
}

// the message `id` of the deployment `site`, with `from` where it names one
static const char *message_of(const char *id, const char *from)
{
    static char s_text[1024];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){"name", "from"},
                                           .values = (const char *const[]){"site", from},
                                           .count = (from != EMBED_NULL) ? 2u : 1u});
    (void)mmgr_line_finish(&line);
    return s_text;
}

// the deep folder that a case made, as the working folder reaches it, empty for none. The folder of the case cannot
// remove a path past the room of a path. Thus tearDown removes it a folder at a time from its deepest
static char s_deep_made[PATH_MAX_LEN * 4u];

static void deep_folder_made(const char *relative);
static void deep_folder_removed(void);

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("deploy_walk", s_root);
    memor.set(&(MemoriaCfg){.dst = &s_run.deployment, .val = 0, .bytes = EMBED_SIZEOF(s_run.deployment)});
    s_run.root = s_root;
    s_run.pattern = s_patterns;
    s_run.patterns = 2u;
    s_run.pool.used = 0ULL;
    s_run.pool.refused = 0;
    file_made("site", "index.html", "hello\n");
    file_made("site", "debug.log", "noise\n");
    file_made("site/cache", "kept.bin", "x");
    file_made("site/sub", "page.html", "page\n");
    file_made("site/sub/deep", "a.txt", "a\n");
}

void tearDown(void)
{
    if (s_deep_made[0] != '\0')
    {
        deep_folder_removed();
    }
}

// ---- cli_deploy_gather and cli_deploy_full ----

void test_a_walk_finds_each_file_sent_and_each_left_out_sorted_by_path(void)
{
    TEST_ASSERT_TRUE(gathered("site"));
    TEST_ASSERT_EQUAL_UINT(3u, s_run.sents);
    TEST_ASSERT_EQUAL_STRING("index.html", s_run.sent[0].path);
    TEST_ASSERT_EQUAL_STRING("sub/deep/a.txt", s_run.sent[1].path);
    TEST_ASSERT_EQUAL_STRING("sub/page.html", s_run.sent[2].path);
    TEST_ASSERT_EQUAL_UINT(0644u, s_run.sent[0].mode);
    // the SHA-256 of `hello\n`
    TEST_ASSERT_EQUAL_STRING("5891b5b522d5df086d0ff0b110fbd9d21bb4fc7163af34d08286a2e846f6be03", s_run.sent[0].hash);
    TEST_ASSERT_EQUAL_UINT(2u, s_run.outs);
    TEST_ASSERT_EQUAL_STRING("cache/", s_run.out[0].path);
    TEST_ASSERT_EQUAL_STRING("cache/", s_run.out[0].text);
    TEST_ASSERT_EQUAL_STRING("debug.log", s_run.out[1].path);
    TEST_ASSERT_EQUAL_STRING("*.log", s_run.out[1].text);
    // the walk gives its own pool back
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_run.walk_pool.used);
    TEST_ASSERT_NULL(s_run.walk_folder_patterns);
}

void test_the_folder_sent_is_read_with_its_dots_and_empty_parts_taken_out(void)
{
    TEST_ASSERT_TRUE(gathered("./site//"));
    TEST_ASSERT_EQUAL_STRING("site", s_run.walk_from);
    TEST_ASSERT_EQUAL_UINT(3u, s_run.sents);
    TEST_ASSERT_TRUE(gathered("site\\sub"));
    TEST_ASSERT_EQUAL_STRING("site/sub", s_run.walk_from);
    TEST_ASSERT_EQUAL_UINT(2u, s_run.sents);
}

void test_a_file_s_full_path_is_the_folder_sent_and_its_path(void)
{
    TEST_ASSERT_TRUE(gathered("site"));
    char full[PATH_MAX_LEN * 2u];
    VerbaLinea line = {full, EMBED_SIZEOF(full), 0ULL};
    cli_deploy_full(&(CliDeployOutIndexCtx){.out = &line, .index = 1u, .run = &s_run});
    (void)mmgr_line_finish(&line);
    char expected[PATH_MAX_LEN * 2u];
    VerbaLinea want = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&want, s_root);
    mmgr_line_put(&want, "/site/sub/deep/a.txt");
    (void)mmgr_line_finish(&want);
    TEST_ASSERT_EQUAL_STRING(expected, full);
}

void test_a_folder_that_is_not_there_is_refused(void)
{
    TEST_ASSERT_FALSE(gathered("missing"));
    TEST_ASSERT_EQUAL_STRING(message_of("deploy-walk.names-which-not-folder", "missing"), s_why_buf);
}

void test_a_walk_with_no_pattern_sends_every_file(void)
{
    s_run.patterns = 0u;
    TEST_ASSERT_TRUE(gathered("site"));
    TEST_ASSERT_EQUAL_UINT(5u, s_run.sents);
    TEST_ASSERT_EQUAL_UINT(0u, s_run.outs);
    TEST_ASSERT_EQUAL_STRING("cache/kept.bin", s_run.sent[0].path);
}

void test_a_walk_whose_path_passes_its_room_sends_nothing(void)
{
    // a path under the folder sent past the room of a path
    char deep[PATH_MAX_LEN * 2u];
    VerbaLinea line = {deep, EMBED_SIZEOF(deep), 0ULL};
    mmgr_line_put(&line, "site");
    while (line.at < (PATH_MAX_LEN + 64u))
    {
        mmgr_line_ch(&line, '/');
        for (unsigned int at = 0u; at < 200u; at += 1u)
        {
            mmgr_line_ch(&line, 'd');
        }
    }
    (void)mmgr_line_finish(&line);
    deep_folder_made(deep);
    TEST_ASSERT_FALSE(gathered("site"));
    TEST_ASSERT_EQUAL_STRING(message_of("deploy-walk.sends-more-files-than", EMBED_NULL), s_why_buf);
    TEST_ASSERT_EQUAL_UINT(0u, s_run.sents);
    TEST_ASSERT_EQUAL_UINT(0u, s_run.outs);
}

void test_a_walk_whose_pool_is_full_sends_nothing(void)
{
    s_run.pool.used = CLI_DEPLOY_POOL_BYTES;
    TEST_ASSERT_FALSE(gathered("site"));
    TEST_ASSERT_EQUAL_STRING(message_of("deploy-walk.sends-more-files-than", EMBED_NULL), s_why_buf);
}

void test_an_empty_pattern_leaves_nothing_out_and_a_one_letter_folder_is_sent(void)
{
    static const char *s_with_empty[3] = {"", "*.log", "cache/"};
    s_run.pattern = s_with_empty;
    s_run.patterns = 3u;
    file_made("site/x", "f.txt", "f\n");
    TEST_ASSERT_TRUE(gathered("./site/x"));
    TEST_ASSERT_EQUAL_STRING("site/x", s_run.walk_from);
    TEST_ASSERT_EQUAL_UINT(1u, s_run.sents);
    TEST_ASSERT_EQUAL_STRING("f.txt", s_run.sent[0].path);
}

void test_a_file_that_cannot_be_read_is_sent_with_no_hash(void)
{
    char path[PATH_MAX_LEN * 2u];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/site/index.html");
    (void)mmgr_line_finish(&line);
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("Windows has no mode that keeps a file's owner from reading it");
#else
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(path, 0u));
#endif
    const int walked = gathered("site");
#if !defined(_WIN32)
    (void)kernel_chmod(path, 0644u);
#endif
    TEST_ASSERT_TRUE(walked);
    TEST_ASSERT_EQUAL_STRING("index.html", s_run.sent[0].path);
    TEST_ASSERT_EQUAL_STRING("", s_run.sent[0].hash);
}

// The patterns that fill the walk's own pool: `count` of them that leave nothing out, the first `first` where it is not
// EMBED_NULL. The pool holds a pointer for each, and then the walk's folders, files and texts
static const char *s_many[(CLI_DEPLOY_POOL_BYTES / 8u) + 2u];

static void many_patterns(unsigned long long count, const char *first)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        s_many[at] = "zz";
    }
    s_many[0] = (first != EMBED_NULL) ? first : "zz";
    s_run.pattern = s_many;
    s_run.patterns = (unsigned int)count;
}

void test_a_walk_whose_own_pool_holds_the_first_folder_alone_sends_nothing(void)
{
    // the patterns and the first folder fill the pool, and so no folder, file or text of the walk fits
    many_patterns((CLI_DEPLOY_POOL_BYTES / 8u) - 2u, EMBED_NULL);
    TEST_ASSERT_FALSE(gathered("site"));
    TEST_ASSERT_EQUAL_STRING(message_of("deploy-walk.sends-more-files-than", EMBED_NULL), s_why_buf);
    // a pattern that leaves out every file finds no room to say so either
    many_patterns((CLI_DEPLOY_POOL_BYTES / 8u) - 2u, "*");
    TEST_ASSERT_FALSE(gathered("site"));
    TEST_ASSERT_EQUAL_STRING(message_of("deploy-walk.sends-more-files-than", EMBED_NULL), s_why_buf);
}

void test_a_walk_whose_own_pool_cannot_hold_its_patterns_or_first_folder_sends_nothing(void)
{
    many_patterns((CLI_DEPLOY_POOL_BYTES / 8u) + 1u, EMBED_NULL);
    TEST_ASSERT_FALSE(gathered("site"));
    TEST_ASSERT_EQUAL_STRING(message_of("deploy-walk.sends-more-files-than", EMBED_NULL), s_why_buf);
    many_patterns((CLI_DEPLOY_POOL_BYTES / 8u) - 1u, EMBED_NULL);
    TEST_ASSERT_FALSE(gathered("site"));
    TEST_ASSERT_EQUAL_STRING(message_of("deploy-walk.sends-more-files-than", EMBED_NULL), s_why_buf);
}

// the folder `relative` under the case's folder made, a path of any length
static void deep_folder_made(const char *relative)
{
    VerbaLinea line = {s_deep_made, EMBED_SIZEOF(s_deep_made), 0ULL};
    mmgr_line_put(&line, "deploy_walk/");
    mmgr_line_put(&line, relative);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    // macOS makes no path past its PATH_MAX of 1024 bytes, and so it can hold no folder this deep for a walk to reach
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_deep_made))
    {
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
}

// the deep folder removed, from its deepest folder up to the case's folder
static void deep_folder_removed(void)
{
    const unsigned long long top = CLI_UNITY_LENGTH("deploy_walk");
    unsigned long long length = CLI_UNITY_LENGTH(s_deep_made);
    while (length > top)
    {
        s_deep_made[length] = '\0';
        (void)platform_folder_removed(s_deep_made);
        while ((length > top) && (s_deep_made[length - 1u] != '/'))
        {
            length -= 1u;
        }
        length -= (length > top) ? 1u : 0u;
    }
    s_deep_made[0] = '\0';
}
