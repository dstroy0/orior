// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_envs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/envs.c
//
// Each case writes a folder's setup.cfg, Pipfile and requirements.txt, and reads the names they require. The pool's
// temporary cells are a stand-in that refuses the one a case names
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/toolchains/envs_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the pool's temporary cells, the one at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

#define g_platform_guard s_test_guard
#include "ui/cli/src/toolchains/envs.c"
#undef g_platform_guard

// ---- the fixture ----

static char s_folder[PATH_MAX_LEN];
static CliRequired s_required;
static char s_names[4096];

// the names that the folder requires, read into `s_required`, joined by `|` into s_names
static const char *required(void)
{
    cli_required_in(&(CliEnvsCtx){.required = &s_required, .folder = s_folder});
    VerbaLinea line = {s_names, EMBED_SIZEOF(s_names), 0ULL};
    for (unsigned int at = 0u; at < s_required.count; at += 1u)
    {
        mmgr_line_ch(&line, '|');
        mmgr_line_put_n(&line, s_required.text + s_required.name[at].start, s_required.name[at].length);
    }
    (void)mmgr_line_finish(&line);
    return s_names;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    cli_unity_folder("envs", s_folder);
    cli_required_alloc(&(CliEnvsCtx){.required = &s_required});
    TEST_ASSERT_NOT_NULL(s_required.name);
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_required.name, g_envs_owner);
}

// ---- cli_required_alloc ----

void test_the_names_take_one_cell_at_their_max(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, s_required.count);
    TEST_ASSERT_EQUAL_UINT(CLI_ENVS_NAMES, s_required.capacity);
    TEST_ASSERT_EQUAL_UINT(CLI_ENVS_TEXT, s_required.text_capacity);
    TEST_ASSERT_EQUAL_PTR((char *)(void *)s_required.name + (CLI_ENVS_NAMES * EMBED_SIZEOF(CliRequiredName)),
                          s_required.text);
}

void test_names_whose_cell_the_pool_refuses_are_empty(void)
{
    CliRequired none;
    s_refused = s_taken + 1u;
    cli_required_alloc(&(CliEnvsCtx){.required = &none});
    TEST_ASSERT_NULL(none.name);
    TEST_ASSERT_NULL(none.text);
    TEST_ASSERT_EQUAL_UINT(0u, none.capacity);
    TEST_ASSERT_EQUAL_UINT(0u, none.text_capacity);
}

// ---- cli_required_in ----

void test_a_folder_with_none_of_the_files_requires_nothing(void)
{
    TEST_ASSERT_EQUAL_STRING("", required());
}

void test_setup_cfg_requires_the_names_of_install_requires_under_options(void)
{
    cli_unity_file(s_folder, "setup.cfg",
                   "[metadata]\ninstall_requires = notme\n[options]\n# a comment\n\n"
                   "install_requires = numpy>=1.0, scipy; pandas\n"
                   "    requests\n\tflask[async]\n"
                   "python_requires = >=3.8\n    notme2\n"
                   "install_requires_extra: other\n"
                   "install_requires\t= rich\n"
                   "install_requires=\n  attrs\n"
                   "install_requires\n    colorama\n"
                   "[options.extras_require]\n    notme3\n");
    // a key with no value still opens the lines indented below it
    TEST_ASSERT_EQUAL_STRING("|numpy|scipy|pandas|requests|flask|rich|attrs|colorama", required());
}

void test_a_pipfile_requires_the_names_under_packages(void)
{
    cli_unity_file(s_folder, "Pipfile",
                   "[[source]]\nurl = \"https://pypi.org/simple\"\n[packages]\n"
                   "\"django\" = \"*\"\nrequests = {version = \"*\"}\nnot a name\n"
                   "[dev-packages]\npytest = \"*\"\n");
    TEST_ASSERT_EQUAL_STRING("|django|requests", required());
}

void test_requirements_txt_requires_each_line_but_comments_and_options(void)
{
    cli_unity_file(s_folder, "requirements.txt",
                   "# pinned\n-r base.txt\n\nflask>=2.0\r\nwerkzeug==3.0.1  # why\n=bad\n"
                   "python-dateutil\nzope.interface~=5\n");
    TEST_ASSERT_EQUAL_STRING("|flask|werkzeug|python-dateutil|zope.interface", required());
}

void test_a_name_required_twice_in_any_case_is_named_once(void)
{
    cli_unity_file(s_folder, "setup.cfg", "[options]\ninstall_requires = Requests, numpy\n");
    cli_unity_file(s_folder, "Pipfile", "[packages]\nrequests = \"*\"\nnumpyx = \"*\"\n");
    cli_unity_file(s_folder, "requirements.txt", "NUMPY\nnumpz\n");
    TEST_ASSERT_EQUAL_STRING("|Requests|numpy|numpyx|numpz", required());
}

void test_a_file_that_is_not_utf8_is_skipped(void)
{
    cli_unity_file(s_folder, "requirements.txt", "flask\n\xff\xfe\n");
    TEST_ASSERT_EQUAL_STRING("", required());
}

void test_names_past_the_count_or_the_text_are_left_out(void)
{
    // a cell of one name and eight bytes, short of the max
    CliRequired small = {s_required.name, 0u, 1u, s_required.text, 0u, 8u};
    cli_unity_file(s_folder, "requirements.txt", "toolongname\nab\ncd\n");
    cli_required_in(&(CliEnvsCtx){.required = &small, .folder = s_folder});
    TEST_ASSERT_EQUAL_UINT(1u, small.count);
    TEST_ASSERT_EQUAL_STRING_LEN("ab", small.text, 2u);
}

void test_names_past_the_max_count_are_left_out(void)
{
    static char s_text[(CLI_ENVS_NAMES + 8u) * 8u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int at = 0u; at < (CLI_ENVS_NAMES + 4u); at += 1u)
    {
        mmgr_line_put(&line, "p");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_ch(&line, '\n');
    }
    (void)mmgr_line_finish(&line);
    cli_unity_file(s_folder, "requirements.txt", s_text);
    (void)required();
    TEST_ASSERT_EQUAL_UINT(CLI_ENVS_NAMES, s_required.count);
}

void test_names_past_the_max_text_are_left_out(void)
{
    // 600 names of 2000 bytes each pass the text's 1 MiB
    static char s_text[600u * 2006u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int at = 0u; at < 600u; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
        mmgr_line_decimal(&line, 100u + at, 1u);
        for (unsigned int pad = 4u; pad < 2000u; pad += 1u)
        {
            mmgr_line_ch(&line, 'x');
        }
        mmgr_line_ch(&line, '\n');
    }
    (void)mmgr_line_finish(&line);
    cli_unity_file(s_folder, "requirements.txt", s_text);
    (void)required();
    TEST_ASSERT_EQUAL_UINT(CLI_ENVS_TEXT / 2000u, s_required.count);
    TEST_ASSERT_TRUE(s_required.used <= CLI_ENVS_TEXT);
}
