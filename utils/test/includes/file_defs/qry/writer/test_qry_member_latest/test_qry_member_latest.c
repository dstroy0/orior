// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_qry_member_latest.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/file_defs/qry/writer/qry_member_latest.c
//
// The runs whose writer writes are the cases of test_qry. These cases hold each call where no run is
#include "file_defs/qry/writer/qry_member.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static unsigned char s_gathered[64];

void setUp(void)
{
    cli_unity_begun();
    (void)qry_member_joined(EMBED_NULL);
}

void tearDown(void)
{
}

void test_with_no_run_a_name_has_no_latest_record(void)
{
    const QryRecord *record = EMBED_NULL;
    unsigned long long place = 7ULL;
    TEST_ASSERT_FALSE(qry_member_latest("name", &record, &place));
    TEST_ASSERT_NULL(record);
    TEST_ASSERT_EQUAL_UINT64(7ULL, place);
}

void test_with_no_run_a_name_has_no_blob(void)
{
    const unsigned char *blob = EMBED_NULL;
    unsigned long long size = 0ULL;
    TEST_ASSERT_FALSE(qry_member_blob("name", &blob, &size, EMBED_NULL));
    TEST_ASSERT_NULL(blob);
}

void test_with_no_run_nothing_is_gathered(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, qry_member_gathered("name", s_gathered, EMBED_SIZEOF(s_gathered)));
}

void test_with_no_run_no_name_of_many_is_found(void)
{
    QryNamed named[1];
    QryNamed scratch[1];
    const QryRecord *records[1] = {(const QryRecord *)s_gathered};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = named, .bytes = EMBED_SIZEOF(named), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named[0].name, .src = "name", .bytes = 4u);
    TEST_ASSERT_EQUAL_UINT(0u, qry_member_latest_named(named, scratch, 1u, 0ULL, records, EMBED_NULL));
    TEST_ASSERT_NULL(records[0]);
}

void test_with_no_run_many_names_count_no_bytes(void)
{
    QryGathered named[1];
    QryGathered scratch[1];
    unsigned long long to = 7ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = named, .bytes = EMBED_SIZEOF(named), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named[0].name, .src = "name", .bytes = 4u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, qry_member_named_counted(named, scratch, 1u, &to));
    TEST_ASSERT_EQUAL_UINT64(0ULL, to);
    TEST_ASSERT_EQUAL_UINT64(0ULL, named[0].size);
}
