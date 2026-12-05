// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_learn_files.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/learn/learn_files.c
//
// Its cases come from the first suite test_query_learn.
//
// test_query_learn.c: the learn's passes and the measuring stick: files are passed with forward slashes, the carrier's
// words, the steps' words are read, the part's files are beside the bridge, paths given to the vendor are native on
// Windows and on Linux, and the stick is compiled again only where its text changed
#include "ui/query/src/learn/learn_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static QueryFiles s_files;

static QueryWords s_words;

static char s_joined[1024];

// the words joined by spaces into s_joined
static const char *words_joined(void)
{
    VerbaLinea line = {s_joined, sizeof(s_joined), 0ULL};
    for (unsigned int at = 0u; at < s_words.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, s_words.word_text[at]);
    }
    (void)mmgr_line_finish(&line);
    return s_joined;
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
}

void tearDown(void)
{
}

void test_the_files_are_transferred_with_forward_slashes(void)
{
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = "D:/top/tree", .part = "sm_86",
               .files = &s_files);
    const unsigned long long length = CLI_UNITY_LENGTH(s_files.costs);
    TEST_ASSERT_NULL(cellul.chr(&(CatenaFinitaCfg){.src = s_files.costs, .cap = CLI_POOL_BYTES, .byte = '\\'}));
    TEST_ASSERT_NULL(cellul.chr(&(CatenaFinitaCfg){.src = s_files.layout, .cap = CLI_POOL_BYTES, .byte = '\\'}));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(16ULL, length);
    TEST_ASSERT_EQUAL_STRING("/table/sm_86.ksc", s_files.costs + length - 16u);
}

void test_the_parts_files_are_adjacent_the_bridge(void)
{
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = "T", .part = "sm_86", .files = &s_files);
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.khw", s_files.machine);
    TEST_ASSERT_EQUAL_STRING("T/" QUERY_TABLE "/sm_86.kqr", s_files.record);
    TEST_ASSERT_EQUAL_STRING("T/src/cu/transpiler/vendor_bin_layouts/nvidia/sass_nvidia.tsv", s_files.fields);
}

void test_the_transports_words_with_the_lessons(void)
{
    EMBED_CALL(query_loops_words_words_transport.transport_words, QueryLoopsWordsWordsTransportCfg,
               .words_words_pointer = &s_words, .transport = "C", .cross = "X", .nvdisasm = "N", .machine = "M",
               .layout = "L", .lessons = 1);
    TEST_ASSERT_EQUAL_STRING("C --gated gated.txt --lessons overseer.txt M L --pop C --dry --full --lessons "
                             "overseer.txt M L --cross X N SM86 airlock.md gated.txt",
                             words_joined());
}

void test_the_transports_words_without_the_lessons(void)
{
    EMBED_CALL(query_loops_words_words_transport.transport_words, QueryLoopsWordsWordsTransportCfg,
               .words_words_pointer = &s_words, .transport = "C", .cross = "X", .nvdisasm = "N", .machine = "M",
               .layout = "L", .lessons = 0);
    TEST_ASSERT_EQUAL_STRING("C --gated gated.txt M L --pop C --dry --full M L --cross X N SM86 airlock.md gated.txt",
                             words_joined());
}
