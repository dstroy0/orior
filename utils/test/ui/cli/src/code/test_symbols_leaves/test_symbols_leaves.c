// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_symbols_leaves.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/symbols_leaves.c
//
// Its cases come from the first suite test_symbols.
//
// test_symbols.c: Python's, Rust's, scripts', C's and the other languages' declarations are read; scores rank the name
// itself first; a first reading reports how far it has gone and a stop stores what it read; the tree is read and a file
// read again once it changes; a call's signature is read from the tree; a name's definition in effect is found through
// includes, conditions and the compilation database's defines; a slice is cut for a view; and a name's usages,
// definition, completions, hints, spans, bracket pair and call hierarchy are read
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "ui/cli/src/code/symbols_calls.h"
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/code/symbols_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_each_line_of_a_long_text_has_the_leaves_of_that_line_alone(void)
{
    static const char s_line[] = "int one = (two + 0x1f) << three(\"four\"); // five\n";
    static char s_text[1000u * EMBED_SIZEOF(s_line)];
    const unsigned long long length = EMBED_SIZEOF(s_line) - 1ULL;
    for (unsigned int line = 0u; line < 1000u; line += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_text + ((unsigned long long)line * length), .src = s_line, .bytes = length});
    }
    CliLeafRead alone;
    CliLeafRead whole;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = "one.c",
                                .state = "root", .text = s_line, .size = length, .read = &alone));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = "one.c",
                                .state = "root", .text = s_text, .size = 1000ULL * length, .read = &whole));
    TEST_ASSERT_GREATER_THAN_UINT(10u, alone.count);
    TEST_ASSERT_EQUAL_UINT(1000u * alone.count, whole.count);
    for (unsigned int at = 0u; at < whole.count; at += 1u)
    {
        const CliLeaf *const one = &alone.leaf[at % alone.count];
        const CliLeaf *const each = &whole.leaf[at];
        const unsigned int line = at / alone.count;
        TEST_ASSERT_EQUAL_UINT(line, each->line);
        TEST_ASSERT_EQUAL_UINT64(one->from + ((unsigned long long)line * length), each->from);
        TEST_ASSERT_EQUAL_UINT64(one->to + ((unsigned long long)line * length), each->to);
        TEST_ASSERT_EQUAL_UINT64(one->is, each->is);
        TEST_ASSERT_EQUAL_UINT(one->binds, each->binds);
        TEST_ASSERT_EQUAL_UINT(one->base, each->base);
        TEST_ASSERT_EQUAL_UINT(one->does, each->does);
    }
    g_platform_guard->buf_release(alone.leaf, g_leaves_owner);
    g_platform_guard->buf_release(whole.leaf, g_leaves_owner);
}

void test_a_token_names_roles_come_off_its_segments(void)
{
    TEST_ASSERT_BITS_HIGH(
        ROLE_REGION_OPENS | ROLE_DEPTH_OPENS,
        EMBED_CALL(symbols_query.name_roles, SymbolsQueryCfg, .name = "delimiter.bracket.region.depth.open"));
    TEST_ASSERT_BITS_HIGH(
        ROLE_REGION_CLOSES | ROLE_CLOSING,
        EMBED_CALL(symbols_query.name_roles, SymbolsQueryCfg, .name = "delimiter.bracket.region.depth.close"));
    TEST_ASSERT_EQUAL_UINT(ROLE_QUOTED, EMBED_CALL(symbols_query.name_roles, SymbolsQueryCfg, .name = "string"));
    TEST_ASSERT_BITS_HIGH(ROLE_NAME | ROLE_WORD,
                          EMBED_CALL(symbols_query.name_roles, SymbolsQueryCfg, .name = "identifier"));
}
