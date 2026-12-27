// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_version_catalog_aliases.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/version_catalog_aliases.c
//
// Its cases come from the first suite test_version_catalog.
//
// test_version_catalog.c: a version catalog reads its sections, is checked against itself, completes its sections, keys
// and aliases, and every catalog read is released
#include "ui/cli/src/builds/version_catalog_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define CATALOG_PATH "/tree/gradle/libs.versions.toml"

static const char s_catalog[] =
    "[versions]\ngroovy = \"3.0.5\"\ncheckstyle = \"8.37\"\nmine = \"1.2-SNAPSHOT\"\n\n[libraries]\n"
    "groovy-core = { module = \"org.codehaus.groovy:groovy\", version.ref = \"groovy\" }\n"
    "groovy-json = { module = \"org.codehaus.groovy:groovy-json\", version.ref = \"grovy\" }\n"
    "commons-lang3 = { group = \"org.apache.commons\", name = \"commons-lang3\", version = { strictly = \"[3.8, "
    "4.0[\", "
    "prefer = \"3.9\" } }\nbad = \"only:two\"\n\n[bundles]\ngroovy = [\"groovy-core\", \"groovy-jsn\"]\n\n[plugins]\n"
    "versions = { id = \"com.github.ben-manes.versions\", version = \"0.45.0\" }\n\n[librarys]\n";

static CliVersionsAliases s_aliases;

// the first alias of the section `section`, the test failed where it has none
static const CliVersionsAlias *first_alias(unsigned int section)
{
    for (unsigned int at = 0u; at < s_aliases.count; at += 1u)
    {
        if (s_aliases.alias[at].section == section)
        {
            return &s_aliases.alias[at];
        }
    }
    TEST_FAIL_MESSAGE("the section has no alias");
    return EMBED_NULL;
}

// what completes the end of `text`
static const Completions *completed(const char *text)
{
    return cli_unity_build_completed("/tree", CATALOG_PATH, text);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_librarys_alias_reads_its_module_and_version(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_version_catalog_text_size_aliases_internal.versions_aliases,
                                CliVersionCatalogTextSizeAliasesCtx, .text = s_catalog,
                                .size = EMBED_SIZEOF(s_catalog) - 1u, .aliases = &s_aliases));
    const CliVersionsAlias *const library = first_alias(CLI_VERSIONS_LIBRARIES);
    CLI_TEST_ASSERT_TEXT("groovy-core", s_aliases.text + library->alias_at, library->alias_size);
    CLI_TEST_ASSERT_TEXT("org.codehaus.groovy:groovy, version groovy", s_aliases.text + library->about_at,
                         library->about_size);
    g_platform_guard->buf_release(s_aliases.text, g_versions_owner);
    g_platform_guard->buf_release(s_aliases.alias, g_versions_owner);
    s_aliases.alias = EMBED_NULL;
    s_aliases.text = EMBED_NULL;
    s_aliases.count = 0u;
    s_aliases.used = 0u;
    s_aliases.capacity = 0u;
}

void test_a_bundles_alias_reads_its_libraries(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_version_catalog_text_size_aliases_internal.versions_aliases,
                                CliVersionCatalogTextSizeAliasesCtx, .text = s_catalog,
                                .size = EMBED_SIZEOF(s_catalog) - 1u, .aliases = &s_aliases));
    const CliVersionsAlias *const bundle = first_alias(CLI_VERSIONS_BUNDLES);
    CLI_TEST_ASSERT_TEXT("groovy-core, groovy-jsn", s_aliases.text + bundle->about_at, bundle->about_size);
    g_platform_guard->buf_release(s_aliases.text, g_versions_owner);
    g_platform_guard->buf_release(s_aliases.alias, g_versions_owner);
    s_aliases.alias = EMBED_NULL;
    s_aliases.text = EMBED_NULL;
    s_aliases.count = 0u;
    s_aliases.used = 0u;
    s_aliases.capacity = 0u;
}

void test_a_sections_name_completes(void)
{
    TEST_ASSERT_TRUE(cli_unity_completes(completed("[versions]\na = \"1\"\n[lib"), "libraries"));
}

void test_a_version_reference_completes(void)
{
    const Completions *const items =
        completed("[versions]\ngroovy = \"1\"\n[libraries]\nx = { module = \"a:b\", version.ref = \"gr");
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_TRUE(cli_unity_completes(items, "groovy"));
}

void test_a_tables_key_completes(void)
{
    TEST_ASSERT_TRUE(cli_unity_completes(completed("[libraries]\nx = { mod"), "module"));
}

void test_a_tables_key_completes_after_a_dot(void)
{
    const Completions *const items = completed("[libraries]\nx = { module = \"a:b\", version.");
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_TRUE(cli_unity_completes(items, "ref"));
}

void test_a_bundles_library_completes(void)
{
    const Completions *const items = completed("[libraries]\ngroovy-core = \"a:b:1\"\n[bundles]\nall = [\"gro");
    TEST_ASSERT_EQUAL_UINT(1u, items->count);
    TEST_ASSERT_TRUE(cli_unity_completes(items, "groovy-core"));
}
