// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_builds_near.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/builds_near.c
//
// Its cases come from the first suite test_builds.
//
// test_builds.c: build files. The type goes by the file's name, and values complete after the typed text. Positions
// count UTF-16 columns, and the near names come as offers. The update of the snapshots runs the build's program in its
// folder
#include "includes/file_defs/qry/writer/qry_member.h"
#include "ui/cli/src/builds/builds.h"
#include "ui/cli/src/command_line/pool.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char *const s_known[3] = {"implementation", "api", "compileOnly"};

// the names near `name` among the first `count` known, joined by `|`, into `out`, 256 bytes
static const char *adjacent_names(const char *name, unsigned int count, char *out)
{
    CliBuildAdjacent adjacent;
    EMBED_CALL(cli_builds_size.build_adjacent_begin, CliBuildsSizeCfg, .adjacent = &adjacent, .name = name,
               .size = CLI_UNITY_LENGTH(name));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                   .one = s_known[at], .size = CLI_UNITY_LENGTH(s_known[at]));
    }
    VerbaLinea line = {out, 256u, 0ULL};
    for (unsigned int at = 0u; at < adjacent.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put_n(&line, adjacent.adjacent[at], adjacent.adjacent_size[at]);
    }
    (void)mmgr_line_finish(&line);
    return out;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_adjacent_name_is_offered(void)
{
    char adjacent[256];
    TEST_ASSERT_EQUAL_STRING("implementation", adjacent_names("implmentation", 3u, adjacent));
}

void test_a_far_name_is_not_offered(void)
{
    char adjacent[256];
    TEST_ASSERT_EQUAL_STRING("", adjacent_names("zzz", 1u, adjacent));
}
