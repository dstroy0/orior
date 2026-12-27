// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_version_catalog_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/version_catalog_read.c
//
// Its cases come from the first suite test_version_catalog.
//
// test_version_catalog.c: a version catalog reads its sections, is checked against itself, completes its sections, keys
// and aliases, and every catalog read is released
#include "ui/cli/src/builds/version_catalog_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_catalog[] =
    "[versions]\ngroovy = \"3.0.5\"\ncheckstyle = \"8.37\"\nmine = \"1.2-SNAPSHOT\"\n\n[libraries]\n"
    "groovy-core = { module = \"org.codehaus.groovy:groovy\", version.ref = \"groovy\" }\n"
    "groovy-json = { module = \"org.codehaus.groovy:groovy-json\", version.ref = \"grovy\" }\n"
    "commons-lang3 = { group = \"org.apache.commons\", name = \"commons-lang3\", version = { strictly = \"[3.8, "
    "4.0[\", "
    "prefer = \"3.9\" } }\nbad = \"only:two\"\n\n[bundles]\ngroovy = [\"groovy-core\", \"groovy-jsn\"]\n\n[plugins]\n"
    "versions = { id = \"com.github.ben-manes.versions\", version = \"0.45.0\" }\n\n[librarys]\n";

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_catalog_reads_its_sections_in_order_with_no_error(void)
{
    static const char *const s_names[5] = {"versions", "libraries", "bundles", "plugins", "librarys"};
    CliVersionsRead versions;
    memor.set(&(MemoriaCfg){.dst = &versions, .val = 0, .bytes = EMBED_SIZEOF(versions)});
    TEST_ASSERT_TRUE(EMBED_CALL(cli_version_catalog_text_internal.versions_parse, CliVersionCatalogTextCtx,
                                .text = s_catalog, .size = EMBED_SIZEOF(s_catalog) - 1u, .versions = &versions));
    const unsigned int errors = versions.parsed.errors;
    const unsigned int sections = versions.parsed.sections;
    int named = 1;
    for (unsigned int at = 0u; named && (at < 5u) && (at < sections); at += 1u)
    {
        named = (versions.parsed.section[at].name_size == CLI_UNITY_LENGTH(s_names[at])) &&
                (memor.cmp(
                     &(MemoriaCfg){.src = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                     .at = versions.parsed.section[at].name_at, .versions = &versions),
                                   .other = s_names[at],
                                   .bytes = versions.parsed.section[at].name_size}) == 0);
    }
    cli_versions_free(&versions);
    TEST_ASSERT_NULL(versions.parsed.section);
    TEST_ASSERT_EQUAL_UINT(0u, errors);
    TEST_ASSERT_EQUAL_UINT(5u, sections);
    TEST_ASSERT_TRUE(named);
}
