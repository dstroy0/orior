// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_gather.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_gather.c
//
// Its cases come from the first suite test_deploy.
//
// test_deploy.c: patterns leave out names, paths and folders, a release is named by its UTC time, a place is a machine
// or a local folder, a tar stream contains each file with its mode and a long name in a PAX header, and a difference
// shows removed and added lines
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the run that each internal call of a test reads
static CliDeployRun s_run;

static char s_release[32];

// the pattern that leaves out `path`, the empty string where none does
static const char *left_out_by(const char *path)
{
    static const char *const s_patterns[4] = {".git/", "*.map", "drafts/", "secret/key.txt"};
    const char *const pattern = EMBED_CALL(cli_deploy_patterns_internal.left_out_by, CliDeployPatternsCtx,
                                           .run = &s_run, .patterns = s_patterns, .count = 4u, .path = path);
    return (pattern != EMBED_NULL) ? pattern : "";
}

// the release named `seconds` after 1970 began
static const char *release_named(unsigned long long seconds)
{
    VerbaLinea line = {s_release, EMBED_SIZEOF(s_release), 0ULL};
    EMBED_CALL(cli_deploy_out_seconds_internal.release_name, CliDeployOutSecondsCtx, .run = &s_run, .seconds = seconds,
               .out = &line);
    (void)mmgr_line_finish(&line);
    return s_release;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_pattern_leaves_out_a_name(void)
{
    TEST_ASSERT_EQUAL_STRING("*.map", left_out_by("app.js.map"));
}

void test_a_pattern_leaves_out_a_name_in_any_folder(void)
{
    TEST_ASSERT_EQUAL_STRING("*.map", left_out_by("deep/app.js.map"));
}

void test_a_folders_pattern_leaves_out_its_contents(void)
{
    TEST_ASSERT_EQUAL_STRING("drafts/", left_out_by("drafts/one.md"));
}

void test_a_folders_pattern_applies_at_any_depth(void)
{
    TEST_ASSERT_EQUAL_STRING("drafts/", left_out_by("site/drafts/one.md"));
}

void test_a_path_leaves_out_its_file(void)
{
    TEST_ASSERT_EQUAL_STRING("secret/key.txt", left_out_by("secret/key.txt"));
}

void test_gits_folder_is_left_out(void)
{
    TEST_ASSERT_EQUAL_STRING(".git/", left_out_by(".git/HEAD"));
}

void test_a_file_no_pattern_names_is_sent(void)
{
    TEST_ASSERT_EQUAL_STRING("", left_out_by("index.html"));
}

void test_a_name_starting_like_a_folder_is_sent(void)
{
    TEST_ASSERT_EQUAL_STRING("", left_out_by("drafts.html"));
}

void test_a_release_is_named_by_its_utc_time(void)
{
    TEST_ASSERT_EQUAL_STRING("19700101-000000", release_named(0ULL));
}

void test_a_release_is_named_to_the_second(void)
{
    TEST_ASSERT_EQUAL_STRING("20261010-224453", release_named(1791672293ULL));
}
