// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cargo_targets.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/cargo_targets.c
#include "ui/cli/src/tests/cargo_tests_internal.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    cli_cargo_firsts_free();
}

void test_a_listed_target_whose_name_passes_its_room_is_no_target_and_one_that_fits_is(void)
{
    // a manifest that lists a binary whose name fills a name's room, then one whose name fits
    static char s_manifest[CLI_NAME_MAX_LEN * 4u];
    VerbaLinea text = {s_manifest, sizeof(s_manifest), 0ULL};
    mmgr_line_put(&text, "[package]\nname = \"thing\"\nautobins = false\nautotests = false\n\n[[bin]]\nname = \"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 'b');
    }
    mmgr_line_put(&text, "\"\npath = \"src/long.rs\"\n\n[[bin]]\nname = \"");
    for (unsigned int at = 1u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 's');
    }
    mmgr_line_put(&text, "\"\npath = \"src/fits.rs\"\n");
    (void)mmgr_line_finish(&text);
    char dir[CLI_PATH_MAX_LEN];
    cli_unity_folder("cargo_targets", dir);
    unsigned int count = 0u;
    const CliCargoFirst *const firsts = cli_cargo_targets(&(CliCargoTestsTextSizeCtx){
        .text = s_manifest, .size = text.at, .folder = dir, .package = "thing", .count = &count});
    TEST_ASSERT_NOT_NULL(firsts);
    TEST_ASSERT_EQUAL_UINT(1u, count);
    TEST_ASSERT_EQUAL_STRING("src/fits.rs", firsts[0].path);
    TEST_ASSERT_EQUAL_UINT64(CLI_NAME_MAX_LEN - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = firsts[0].name, .cap = CLI_NAME_MAX_LEN}));
}
