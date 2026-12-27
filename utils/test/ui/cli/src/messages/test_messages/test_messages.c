// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_messages.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/messages/messages.c
//
// Its cases come from the first suite test_messages.
//
// test_messages.c: the catalog of messages. An ID gives its English text, and an ID that no catalog holds gives the ID.
// A name in braces takes its value in the order that the text gives, and a brace that names nothing stays. A locale
// that no catalog has falls back to its language, then to English
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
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
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .cap = POOL_BYTES, .other = other, .other_cap = POOL_BYTES});
}

// The first case, since the code lists the files beside the program at the first read of the catalog. The file
// qaa.json beside the program adds a locale. Its text takes the place of the English text, and an ID that it does not
// hold reads in English
void test_a_catalog_beside_the_program_adds_a_locale(void)
{
    char program[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                                .capacity_bytes = EMBED_SIZEOF(program)));
    const unsigned long long separator =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = program,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = EMBED_SIZEOF(program)}), .set = "/\\");
    TEST_ASSERT_TRUE(separator != 0ULL);
    char folder[PATH_MAX_LEN];
    VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
    (void)mmgr_line_put_n(&line, program, (embed_word)(separator - 1ULL));
    mmgr_line_put(&line, "/messages");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    TEST_ASSERT_TRUE(platform_folder_made(folder));
    cli_unity_file(folder, "qaa.json",
                   "{\"locale\": \"qaa\", \"messages\": {\"editor.no-file\": \"Qaa: no file.\", \"no.such\": \"x\"}}");
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(messages_locale(&(MessageCfg){.tag = "qaa", .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_STRING("qaa", messages_tag());
    TEST_ASSERT_TRUE(same(command_line_message("editor.no-file"), "Qaa: no file."));
    TEST_ASSERT_TRUE(same(command_line_message("macro.recorded"), "Macro recorded."));
    TEST_ASSERT_TRUE(messages_locale(&(MessageCfg){.tag = "en", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(same(command_line_message("editor.no-file"), "No file is open in the editor."));
    line = (VerbaLinea){folder, EMBED_SIZEOF(folder), 0ULL};
    (void)mmgr_line_put_n(&line, program, (embed_word)(separator - 1ULL));
    mmgr_line_put(&line, "/messages/qaa.json");
    (void)mmgr_line_finish(&line);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = folder);
}

void test_an_id_gives_its_english_text(void)
{
    TEST_ASSERT_TRUE(same(command_line_message("editor.no-file"), "No file is open in the editor."));
    TEST_ASSERT_TRUE(same(command_line_message("macro.recorded"), "Macro recorded."));
}

void test_an_id_that_no_catalog_holds_gives_the_id(void)
{
    TEST_ASSERT_TRUE(same(command_line_message("no.such-message"), "no.such-message"));
}

void test_each_name_in_braces_takes_its_value_in_the_order_of_the_text(void)
{
    char said[256];
    VerbaLinea out = {said, EMBED_SIZEOF(said), 0ULL};
    static const char *const names[2] = {"count", "file"};
    static const char *const values[2] = {"3", "main.c"};
    // an ID that no catalog holds reads as its own text. Thus the ID carries the braces
    command_line_message_put(&(MessageCfg){.id = "{file} has {count} problems, {file} first.",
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
    VerbaLinea out = {said, EMBED_SIZEOF(said), 0ULL};
    static const char *const names[1] = {"file"};
    static const char *const values[1] = {"main.c"};
    command_line_message_put(&(MessageCfg){
        .id = "{other} and {file} and { and {", .out = &out, .names = names, .values = values, .count = 1u});
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_TRUE(same(said, "{other} and main.c and { and {"));
}

// A name in braces that no text value has takes its number value, written in decimal. A text value of the same name
// comes first
void test_a_name_with_no_text_value_takes_its_number(void)
{
    char said[256];
    VerbaLinea out = {said, EMBED_SIZEOF(said), 0ULL};
    static const char *const names[1] = {"file"};
    static const char *const values[1] = {"main.c"};
    static const char *const number_names[2] = {"count", "file"};
    static const unsigned long long numbers[2] = {12ULL, 7ULL};
    command_line_message_put(&(MessageCfg){.id = "{file} has {count} problems",
                                           .out = &out,
                                           .names = names,
                                           .values = values,
                                           .count = 1u,
                                           .number_names = number_names,
                                           .numbers = numbers,
                                           .number_count = 2u});
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_TRUE(same(said, "main.c has 12 problems"));
}

void test_a_value_with_a_size_takes_that_many_bytes(void)
{
    char said[256];
    VerbaLinea out = {said, EMBED_SIZEOF(said), 0ULL};
    static const char *const names[2] = {"key", "file"};
    static const char *const values[2] = {"version = 1", "main.c"};
    static const unsigned long long sizes[2] = {7ULL, MESSAGE_WHOLE};
    command_line_message_put(&(MessageCfg){
        .id = "{file} has no {key}", .out = &out, .names = names, .values = values, .sizes = sizes, .count = 2u});
    (void)mmgr_line_finish(&out);
    TEST_ASSERT_TRUE(same(said, "main.c has no version"));
}

void test_a_locale_with_no_catalog_falls_back_to_its_language_then_to_english(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(messages_locale(&(MessageCfg){.tag = "en-GB", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(same(messages_tag(), "en"));
    TEST_ASSERT_TRUE(messages_locale(&(MessageCfg){.tag = "xx-YY", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(same(messages_tag(), "en"));
    TEST_ASSERT_TRUE(same(command_line_message("editor.no-file"), "No file is open in the editor."));
}

void test_the_system_locale_reads_a_catalog(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(messages_locale(&(MessageCfg){.tag = "system", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(same(command_line_message("macro.recorded"), "Macro recorded."));
}
