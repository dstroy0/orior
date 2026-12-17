// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_keyed.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/text/keyed.c
//
// Its cases come from the first suite test_keyed.
//
// test_keyed.c: a keyed store's listed size is exactly the bytes its keys and side values write
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/text/keyed.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliKeyed s_keyed;

// a key and its side value written to the line `context`, each with its terminating 0
static void listing_append(const CliEachKeyedEntryCfg *args)
{
    VerbaLinea *const line = args->context;
    char texts[256];
    const unsigned long long bytes = (unsigned long long)args->entry.key_size + args->entry.adjacent_size + 2ULL;
    TEST_ASSERT_TRUE(bytes <= sizeof(texts));
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->entry.cell, .offset = 0u, .dst = texts, .bytes = (embed_word)bytes});
    (void)mmgr_line_put_n(line, texts, bytes);
}

// the store lists to `required` bytes: a line of that size and its 0 holds them, and a line a byte shorter does not
static void assert_listing_size(unsigned long long required)
{
    const unsigned long long size = EMBED_CALL(cli_keyed_table.listed_size, CliKeyedCfg, .keyed = &s_keyed);
    TEST_ASSERT_EQUAL_UINT64(required, size);
    char text[256];
    VerbaLinea line = {text, size + 1ULL, 0ULL};
    EMBED_CALL(cli_keyed_each_table.each, CliKeyedEachCfg, .keyed = &s_keyed, .each = listing_append, .context = &line);
    TEST_ASSERT_TRUE(mmgr_line_ok(&line));
    TEST_ASSERT_EQUAL_UINT64(size, line.at);
    if (size != 0ULL)
    {
        VerbaLinea short_line = {text, size, 0ULL};
        EMBED_CALL(cli_keyed_each_table.each, CliKeyedEachCfg, .keyed = &s_keyed, .each = listing_append,
                   .context = &short_line);
        TEST_ASSERT_FALSE(mmgr_line_ok(&short_line));
    }
}

void setUp(void)
{
    cli_unity_begun();
    EMBED_CALL(cli_keyed_name.begin, CliKeyedNameCfg, .keyed_out = &s_keyed, .name = "a test's texts",
               .entries_max = 16u);
}

void tearDown(void)
{
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &s_keyed);
}

void test_an_empty_store_lists_nothing(void)
{
    assert_listing_size(0ULL);
}

void test_keys_and_side_values_count_with_their_terminators_and_values_do_not(void)
{
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "one",
                     .adjacent_value = "beside", .text = "text", .size_value = 4ULL);
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "three",
                     .adjacent_value = "", .text = "", .size_value = 0ULL);
    assert_listing_size(18ULL);
}

void test_replacing_an_entry_counts_the_new_side_value(void)
{
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "one",
                     .adjacent_value = "beside", .text = "text", .size_value = 4ULL);
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "three",
                     .adjacent_value = "", .text = "", .size_value = 0ULL);
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "one",
                     .adjacent_value = "b", .text = "a longer text than it was", .size_value = 25ULL);
    assert_listing_size(13ULL);
}

void test_a_removed_entry_no_longer_counts(void)
{
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "one",
                     .adjacent_value = "b", .text = "text", .size_value = 4ULL);
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "three",
                     .adjacent_value = "", .text = "", .size_value = 0ULL);
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "three");
    assert_listing_size(6ULL);
}

void test_clearing_lists_nothing(void)
{
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "one",
                     .adjacent_value = "b", .text = "text", .size_value = 4ULL);
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &s_keyed);
    assert_listing_size(0ULL);
}

void test_a_key_is_found_by_its_hash_and_the_entry_at_a_place_is_taken_out(void)
{
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "one",
                     .adjacent_value = "b", .text = "text", .size_value = 4ULL);
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_keyed, .key = "two",
                     .adjacent_value = "", .text = "more", .size_value = 4ULL);
    const unsigned int hash =
        EMBED_CALL(cli_keyed_key_adjacent.hash, CliKeyedKeyAdjacentCfg, .keyed = &s_keyed, .key = "one");
    const unsigned int at =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_keyed, .key = "one");
    TEST_ASSERT_NOT_EQUAL(CLI_KEYED_NONE, at);
    TEST_ASSERT_EQUAL_UINT(
        at, EMBED_CALL(cli_keyed_key.find_hash, CliKeyedKeyCfg, .keyed = &s_keyed, .key = "one", .hash = hash));
    const unsigned int none_hash =
        EMBED_CALL(cli_keyed_key_adjacent.hash, CliKeyedKeyAdjacentCfg, .keyed = &s_keyed, .key = "none");
    TEST_ASSERT_EQUAL_UINT(CLI_KEYED_NONE, EMBED_CALL(cli_keyed_key.find_hash, CliKeyedKeyCfg, .keyed = &s_keyed,
                                                      .key = "none", .hash = none_hash));
    EMBED_CALL(cli_keyed_table.remove_at, CliKeyedCfg, .keyed_out = &s_keyed, .at = at);
    TEST_ASSERT_EQUAL_UINT(CLI_KEYED_NONE, EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg,
                                                      .keyed = &s_keyed, .key = "one"));
    TEST_ASSERT_NOT_EQUAL(CLI_KEYED_NONE, EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg,
                                                     .keyed = &s_keyed, .key = "two"));
    assert_listing_size(5ULL);
}
