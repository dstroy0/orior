// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_query.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/posix/posix_query.c
//
// The cases make a path full within the caller's room. The path is there, or is whole and not there yet, or runs from
// the process's folder
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/query/src/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_full[CLI_PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = s_full, .val = 'z', .bytes = sizeof(s_full)});
}

void tearDown(void)
{
}

// `path` made full into s_full of `capacity` bytes: what the call returns
static int full_of(const char *path, unsigned long long capacity)
{
    return EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path, .full = s_full,
                      .capacity = capacity);
}

void test_a_path_that_is_there_is_made_full_where_it_fits_its_room_with_its_end(void)
{
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("posix_query", folder);
    const unsigned long long length = CLI_UNITY_LENGTH(folder);
    // the room holds the path but not its end
    TEST_ASSERT_FALSE(full_of(folder, length));
    TEST_ASSERT_EQUAL_CHAR('z', s_full[0]);
    TEST_ASSERT_TRUE(full_of(folder, length + 1u));
    TEST_ASSERT_EQUAL_STRING(folder, s_full);
}

void test_a_whole_path_not_there_yet_is_kept_where_it_fits_its_room_with_its_end(void)
{
    static const char s_path[] = "/orior-no-such-folder/x";
    TEST_ASSERT_FALSE(full_of(s_path, sizeof(s_path) - 1u));
    TEST_ASSERT_EQUAL_CHAR('z', s_full[0]);
    TEST_ASSERT_TRUE(full_of(s_path, sizeof(s_path)));
    TEST_ASSERT_EQUAL_STRING(s_path, s_full);
}

void test_a_path_not_there_yet_from_the_processs_folder_fits_its_room_or_gives_none(void)
{
    TEST_ASSERT_TRUE(full_of("orior-no-such-file", sizeof(s_full)));
    TEST_ASSERT_EQUAL_CHAR('/', s_full[0]);
    CLI_TEST_ASSERT_CONTAINS("/orior-no-such-file", s_full);
    TEST_ASSERT_FALSE(full_of("orior-no-such-file", 4u));
}
