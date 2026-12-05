// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_maven_model.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/maven_model.c
//
// Its cases come from the first suite test_maven.
//
// test_maven.c: a POM is checked, broken XML is found, a POM completes its elements, properties and values, and the
// compiler's settings are read and set
#include "ui/cli/src/builds/maven.h"
#include "ui/cli/src/builds/maven_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define POM_PATH "/t/pom.xml"

// the item of `items` that shows `label`, NULL where none does
static const CliCompletion *item_labeled(const CliCompletions *items, const char *label)
{
    for (unsigned int at = 0u; at < items->count; at += 1u)
    {
        const CliCompletion *const item = &items->item[at];
        if ((item->label_size == CLI_UNITY_LENGTH(label)) &&
            (memor.cmp(&(MemoriaCfg){.src = items->text + item->label_at, .other = label, .bytes = item->label_size}) ==
             0))
        {
            return item;
        }
    }
    return NULL;
}

// the item inserts `required`
static void assert_inserts(const char *required, const CliCompletions *items, const CliCompletion *item)
{
    TEST_ASSERT_NOT_NULL(item);
    CLI_TEST_ASSERT_TEXT(required, items->text + item->insert_at, item->insert_size);
}

// what completes the POM ending in `text`
static const CliCompletions *completed(const char *text)
{
    return cli_unity_build_completed("/t", POM_PATH, text);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the bytes of the file at `path` compared with `text`: 1 where they are the same
static int file_reads(const char *path, const char *text)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_checks_owner);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
    const int same = (bytes != NULL) && (size == length) &&
                     (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = length}) == 0);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_checks_owner);
    return same;
}

void test_group_id_is_offered_as_a_snippet(void)
{
    const CliCompletions *const items = completed("<project>\n  <dependencies>\n    <dependency>\n      <gr");
    const CliCompletion *const group = item_labeled(items, "groupId");
    assert_inserts("groupId>$0</groupId>", items, group);
    TEST_ASSERT_TRUE(group->snippet);
}

void test_a_closing_tag_is_offered(void)
{
    const CliCompletions *const items = completed("<project>\n  <build>\n  </");
    TEST_ASSERT_GREATER_THAN_UINT(0u, items->count);
    assert_inserts("build>", items, &items->item[0]);
}

void test_a_property_completes_after_its_dot(void)
{
    const CliCompletions *const items = completed("<project><properties><a.b>1</a.b></properties><version>${a.");
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_NOT_NULL(item_labeled(items, "b"));
}

void test_a_scope_completes(void)
{
    TEST_ASSERT_NOT_NULL(item_labeled(completed("<project><dependencies><dependency><scope>te"), "test"));
}

void test_a_compiler_property_completes_inside_the_properties(void)
{
    const CliCompletions *const items = completed("<project><properties><maven.");
    assert_inserts("compiler.release>$0</maven.compiler.release>", items, item_labeled(items, "compiler.release"));
}

void test_mavens_settings_are_made_where_there_are_none_and_left_where_there_are(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("maven_home", home);
    char was_profile[CLI_PATH_MAX_LEN];
    char was_home[CLI_PATH_MAX_LEN];
    const int had_profile = platform_environment("USERPROFILE", was_profile, sizeof(was_profile)) != 0ULL;
    const int had_home = platform_environment("HOME", was_home, sizeof(was_home)) != 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("USERPROFILE", home));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("HOME", home));
    char path[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int found = EMBED_CALL(cli_maven_out_internal.user_settings, CliMavenOutCtx, .out_capacity = path);
    const int made = found && EMBED_CALL(cli_path_text_err_msg_internal.home_file_ensure, CliPathTextErrMsgCtx,
                                         .path = path, .text = CLI_MAVEN_SETTINGS_EMPTY, .err_msg = &err_msg);
    const int empty_document =
        made && file_reads(path, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                                 "<settings xmlns=\"http://maven.apache.org/SETTINGS/1.2.0\"\n"
                                 "          xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n"
                                 "          xsi:schemaLocation=\"http://maven.apache.org/SETTINGS/1.2.0 "
                                 "https://maven.apache.org/xsd/settings-1.2.0.xsd\">\n"
                                 "</settings>\n");
    const int under_m2 =
        cellul.has(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path), .other = ".m2", .other_cap = sizeof(".m2")});
    TEST_ASSERT_TRUE(EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = path,
                                .bytes = "<settings/>\n", .size = 12u, .fresh = 1));
    const int again = EMBED_CALL(cli_path_text_err_msg_internal.home_file_ensure, CliPathTextErrMsgCtx, .path = path,
                                 .text = CLI_MAVEN_SETTINGS_EMPTY, .err_msg = &err_msg);
    const int retained = again && file_reads(path, "<settings/>\n");
    (void)platform_environment_set("USERPROFILE", had_profile ? was_profile : "");
    (void)platform_environment_set("HOME", had_home ? was_home : "");
    TEST_ASSERT_TRUE_MESSAGE(made, why);
    TEST_ASSERT_TRUE_MESSAGE(under_m2, path);
    TEST_ASSERT_TRUE_MESSAGE(empty_document, "Maven's empty settings document is written where none was");
    TEST_ASSERT_TRUE_MESSAGE(retained, "settings already there are kept");
}
