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
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/code/symbols_tree.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_token_names_roles_come_off_its_segments(void)
{
    TEST_ASSERT_BITS_HIGH(
        CLI_ROLE_REGION_OPENS | CLI_ROLE_DEPTH_OPENS,
        EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg, .name = "delimiter.bracket.region.depth.open"));
    TEST_ASSERT_BITS_HIGH(
        CLI_ROLE_REGION_CLOSES | CLI_ROLE_CLOSING,
        EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg, .name = "delimiter.bracket.region.depth.close"));
    TEST_ASSERT_EQUAL_UINT(CLI_ROLE_QUOTED,
                           EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg, .name = "string"));
    TEST_ASSERT_BITS_HIGH(CLI_ROLE_NAME | CLI_ROLE_WORD,
                          EMBED_CALL(cli_symbols_query.name_roles, CliSymbolsQueryCfg, .name = "identifier"));
}
