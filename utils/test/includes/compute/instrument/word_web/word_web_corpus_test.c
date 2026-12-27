// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// word_web_corpus_test.c: the cases of the word web that the Salishan corpus does not pin down. The first is the unit
// of a byte. The bound of a group of context holds at WORD_WEB_CONTEXT_MOST and fails one past it. A form given twice
// is one form, and two shared keys count 2. A leading run equal to a trailing run makes two groups
#include "../../../../../../includes/compute/instrument/word_web/word_web_corpus.h"
#include "../../../../../../includes/platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner

typedef struct
{
    unsigned int failed;
} WordWebTestCtx;

static WordWebTestCtx s_test;

static void test_check(int holds, const char *what)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, what);
    mmgr_line_ch(line, '\n');
    platform_line_out_ended();
    s_test.failed += holds ? 0u : 1u;
}

static const WordWebEdge *test_edge(const WordWeb *web, unsigned int first, unsigned int second, unsigned int type)
{
    for (unsigned long long at = 0ULL; at < web->edge_count; at += 1ULL)
    {
        const WordWebEdge *const one = &web->edges[at];
        if ((one->first == first) && (one->second == second) && (one->type == type))
        {
            return one;
        }
    }
    return EMBED_NULL;
}

// Two forms share the keys 7 and 9, and a third shares 9. The bytes "abcdXabcd" lead and trail with "abcd". The form
// "abcdQ" leads with it and "Qabcd" trails with it: the first joins the leading group, the second the trailing one
static void test_keys_and_shapes(void)
{
    static const unsigned int concepts[] = {7u, 9u, 9u, 7u, 9u};
    const WordWebRow rows[] = {
        {.form = (const unsigned char *)"abcdXabcd",
         .length = 9u,
         .context = 0u,
         .concept_at = 0u,
         .concept_count = 2u},
        {.form = (const unsigned char *)"abcdQ", .length = 5u, .context = 1u, .concept_at = 2u, .concept_count = 2u},
        {.form = (const unsigned char *)"Qabcd", .length = 5u, .context = 2u, .concept_at = 4u, .concept_count = 1u},
        {.form = (const unsigned char *)"abcd", .length = 4u, .context = 3u, .concept_at = 0u, .concept_count = 0u},
        {.form = (const unsigned char *)"abcdQ", .length = 5u, .context = 1u, .concept_at = 2u, .concept_count = 2u},
    };
    WordWeb web;
    const int joined = word_web_joined(&(WordWebCfg){.rows = rows,
                                                     .row_count = 5u,
                                                     .concepts = concepts,
                                                     .unit = WORD_WEB_UNIT_BYTE,
                                                     .place = TEST_PLACE,
                                                     .web = &web});
    test_check(joined, "the web of five rows joins");
    // the forms in byte order: Qabcd, abcd, abcdQ, abcdXabcd
    test_check(web.form_count == 4u, "a form given twice is one form");
    const WordWebEdge *const two = test_edge(&web, 2u, 3u, WORD_WEB_CONCEPT);
    test_check((two != EMBED_NULL) && (two->seen == 2u), "two shared keys make an edge of 2");
    const WordWebEdge *const one = test_edge(&web, 0u, 3u, WORD_WEB_CONCEPT);
    test_check((one != EMBED_NULL) && (one->seen == 1u), "one shared key makes an edge of 1");
    test_check(test_edge(&web, 2u, 3u, WORD_WEB_SHAPE) != EMBED_NULL, "a shared leading run joins");
    test_check(test_edge(&web, 0u, 3u, WORD_WEB_SHAPE) != EMBED_NULL, "a shared trailing run joins");
    test_check(test_edge(&web, 0u, 2u, WORD_WEB_SHAPE) == EMBED_NULL,
               "a leading run equal to a trailing run does not join");
    test_check(test_edge(&web, 1u, 3u, WORD_WEB_SHAPE) == EMBED_NULL,
               "a form of WORD_WEB_SHAPE_RUN units has no shape");
    test_check(test_edge(&web, 2u, 2u, WORD_WEB_CONTEXT) == EMBED_NULL, "a form never joins itself");
    test_check((web.seen[WORD_WEB_CONTEXT] == 0u) && (web.seen[WORD_WEB_CONCEPT] == 4u) &&
                   (web.seen[WORD_WEB_SHAPE] == 2u),
               "the counts of each type: 4 concept, 0 context, 2 shape");
    word_web_released(&web);
}

// a group of context of `count` forms, each two bytes and so with no shape, and the count of its context edges
static unsigned long long test_context_group(unsigned int count)
{
    static unsigned char names[2u * 32u];
    WordWebRow rows[32];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        names[2u * at] = (unsigned char)('a' + (at / 26u));
        names[(2u * at) + 1u] = (unsigned char)('a' + (at % 26u));
        rows[at] =
            (WordWebRow){.form = &names[2u * at], .length = 2u, .context = 5u, .concept_at = 0u, .concept_count = 0u};
    }
    WordWeb web;
    if (!word_web_joined(&(WordWebCfg){.rows = rows,
                                       .row_count = count,
                                       .concepts = EMBED_NULL,
                                       .unit = WORD_WEB_UNIT_BYTE,
                                       .place = TEST_PLACE,
                                       .web = &web}))
    {
        return ~0ULL;
    }
    const unsigned long long seen = web.seen[WORD_WEB_CONTEXT];
    word_web_released(&web);
    return seen;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!platform_open(PLATFORM_POOL_BYTES_LEAST))
    {
        return 2;
    }
    test_keys_and_shapes();
    test_check(test_context_group(WORD_WEB_CONTEXT_MOST) == 276ULL, "a group of context of 24 forms makes 276 edges");
    test_check(test_context_group(WORD_WEB_CONTEXT_MOST + 1u) == 0ULL, "a group of context of 25 forms makes none");
    WordWeb web;
    test_check(word_web_joined(&(WordWebCfg){.rows = EMBED_NULL,
                                             .row_count = 0u,
                                             .concepts = EMBED_NULL,
                                             .unit = WORD_WEB_UNIT_BYTE,
                                             .place = TEST_PLACE,
                                             .web = &web}) == 0,
               "the web refuses rows at NULL");
    const WordWebRow empty = {.form = (const unsigned char *)"", .length = 0u};
    test_check(word_web_joined(&(WordWebCfg){.rows = &empty,
                                             .row_count = 1u,
                                             .concepts = EMBED_NULL,
                                             .unit = WORD_WEB_UNIT_BYTE,
                                             .place = TEST_PLACE,
                                             .web = &web}) == 0,
               "the web refuses an empty form");
    test_check(
        word_web_joined(&(WordWebCfg){
            .rows = &empty, .row_count = 0u, .concepts = EMBED_NULL, .unit = 7u, .place = TEST_PLACE, .web = &web}) ==
            0,
        "the web refuses a unit of no kind");
    return (s_test.failed == 0u) ? 0 : 1;
}
