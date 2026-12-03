// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_messages.c: the catalog of messages. An ID gives its English text, and an ID that no catalog holds gives the ID.
// A name in braces takes its value in the order that the text gives, and a brace that names nothing stays. A locale
// that no catalog has falls back to its language, then to English
#include "ui/cli/src/command_line/command_line.h"
#include "ui/cli/src/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// whether `one` and `other` are the same text
static int same(const char *one, const char *other)
{
    return cellul.eq(
        &(CatenaFinitaCfg){.src = one, .cap = CLI_POOL_BYTES, .other = other, .other_cap = CLI_POOL_BYTES});
}

void test_an_id_gives_its_english_text(void)
{
    TEST_ASSERT_TRUE(same(cli_message("editor.no-file"), "No file is open in the editor."));
    TEST_ASSERT_TRUE(same(cli_message("macro.recorded"), "Macro recorded."));
}

void test_an_id_that_no_catalog_holds_gives_the_id(void)
{
    TEST_ASSERT_TRUE(same(cli_message("no.such-message"), "no.such-message"));
}

void test_each_name_in_braces_takes_its_value_in_the_order_of_the_text(void)
{
    char said[256];
    VerbaLinea out = {said, sizeof(said), 0ULL};
    static const char *const names[2] = {"count", "file"};
    static const char *const values[2] = {"3", "main.c"};
    // an ID that no catalog holds reads as its own text. Thus the ID carries the braces
    cli_message_put(&(CliMessageCfg){.id = "{file} has {count} problems, {file} first.",
                                     .out = &out,
                                     .names = names,
                                     .values = values,
                                     .count = 2u});
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_TRUE(same(said, "main.c has 3 problems, main.c first."));
}

void test_a_brace_that_names_nothing_stays_as_it_is(void)
{
    char said[256];
    VerbaLinea out = {said, sizeof(said), 0ULL};
    static const char *const names[1] = {"file"};
    static const char *const values[1] = {"main.c"};
    cli_message_put(&(CliMessageCfg){
        .id = "{other} and {file} and { and {", .out = &out, .names = names, .values = values, .count = 1u});
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_TRUE(same(said, "{other} and main.c and { and {"));
}

void test_a_locale_with_no_catalog_falls_back_to_its_language_then_to_english(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(cli_messages_locale(&(CliMessageCfg){.tag = "en-GB", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(same(cli_messages_tag(), "en"));
    TEST_ASSERT_TRUE(cli_messages_locale(&(CliMessageCfg){.tag = "xx-YY", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(same(cli_messages_tag(), "en"));
    TEST_ASSERT_TRUE(same(cli_message("editor.no-file"), "No file is open in the editor."));
}

void test_the_system_locale_reads_a_catalog(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(cli_messages_locale(&(CliMessageCfg){.tag = "system", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(same(cli_message("macro.recorded"), "Macro recorded."));
}
