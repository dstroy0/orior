// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pairs_judged.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/pairs_judged.c
//
// Its cases come from the first suite test_query_pairs.
//
// test_query_pairs.c: the pairs' modes: the part's name for the vendor's reader, the modes and their targets, the dry
// carrier's flags first as the carrier reads them, the kernel passed before the frame and the pairs, and the words read
#include "includes/file_defs/kernel_blob/kernel_blob.h"
#include "ui/cli/src/text/text.h"
#include "ui/query/src/learn/pairs_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static QueryWords s_words;

static char s_out[1024];

// the words joined by spaces from `from` into `out`, `capacity` bytes
static const char *words_joined(unsigned int from, char *out, unsigned long long capacity)
{
    VerbaLinea line = {out, capacity, 0ULL};
    for (unsigned int at = from; at < s_words.count; at += 1u)
    {
        mmgr_line_put(&line, (at > from) ? " " : "");
        mmgr_line_put(&line, s_words.word_text[at]);
    }
    (void)mmgr_line_finish(&line);
    return out;
}

// the targets of `mode` over part sm_86 in the tree T, with `words` given, joined by spaces
static const char *targets_of(const char *mode, const char *const *words, unsigned int count)
{
    QueryContext context;
    memor.set(&(MemoriaCfg){.dst = &context, .val = 0, .bytes = sizeof(context)});
    context.root = "T";
    QueryPairsMode read;
    memor.set(&(MemoriaCfg){.dst = &read, .val = 0, .bytes = sizeof(read)});
    read.mode = mode;
    read.part = "sm_86";
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        read.words[at] = words[at];
    }
    read.word_count = count;
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    EMBED_CALL(query_pairs_words_internal.targets, QueryPairsWordsCtx, .context_read = &context, .mode = &read,
               .words = &s_words);
    return words_joined(0u, s_out, sizeof(s_out));
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_queues_target_is_the_stick(void)
{
    TEST_ASSERT_EQUAL_STRING("T/build/measuring_stick/measuring_stick.tsv", targets_of("queue", NULL, 0u));
}

void test_the_pairs_targets_are_the_bridge_and_the_machine_file(void)
{
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/Lstar.klq T/" QUERY_TABLE "/sm_86.khw", targets_of("pair", NULL, 0u));
}

void test_targets_use_forward_slashes_on_every_platform(void)
{
    TEST_ASSERT_NULL(
        cellul.chr(&(CatenaFinitaCfg){.src = targets_of("pair", NULL, 0u), .cap = CLI_POOL_BYTES, .byte = '\\'}));
}

void test_the_stalls_target_is_the_machine_file(void)
{
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.khw", targets_of("stall", NULL, 0u));
}

void test_the_costs_targets(void)
{
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.kdm T/" QUERY_TABLE "/sm_86.khw", targets_of("cost", NULL, 0u));
}

void test_the_curves_targets_are_its_own_words(void)
{
    static const char *const s_curve[2] = {"1006", "1007"};
    TEST_ASSERT_EQUAL_STRING("1006 1007", targets_of("curve", s_curve, 2u));
}

void test_the_register_frame_and_fixed_modes_have_no_targets(void)
{
    TEST_ASSERT_EQUAL_STRING("", targets_of("register", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", targets_of("frame", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", targets_of("fixed", NULL, 0u));
}

void test_the_kernels_words(void)
{
    static QueryFiles s_files;
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = "T", .part = "sm_86", .files = &s_files);
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    EMBED_CALL(query_pairs_part_internal.kernel_words, QueryPairsPartCtx, .words = &s_words, .part = "sm_86",
               .files = &s_files);
    TEST_ASSERT_EQUAL_UINT(6u, s_words.count);
    TEST_ASSERT_EQUAL_STRING("sm_86", s_words.word_text[0]);
    CLI_TEST_ASSERT_CONTAINS("/table/sm_86.khw", s_words.word_text[1]);
    CLI_TEST_ASSERT_CONTAINS("/nvidia/elf64_nvidia.tsv", s_words.word_text[2]);
    CLI_TEST_ASSERT_CONTAINS("/nvidia/mnemonic_nvidia.tsv", s_words.word_text[3]);
    // the name of the blob that the vendor's writer appends the kernel as, which the frame reads (kernel_blob.h)
    TEST_ASSERT_EQUAL_STRING(KERNEL_BLOB_NAME, s_words.word_text[4]);
    TEST_ASSERT_EQUAL_STRING("kernel", s_words.word_text[5]);
}

void test_the_kernel_is_transferred_before_the_frame_the_fixed_and_the_pairs(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "frame"));
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "fixed"));
    TEST_ASSERT_TRUE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "pair"));
}

void test_the_kernel_is_not_transferred_before_the_register_mode(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(query_pairs_internal.kernel_dispatch, QueryPairsCtx, .mode_text = "register"));
}
