// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_latex_hyphen.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/preview_latex.c
//
// The patterns come from the tex plugin. The cases show words that TeX hyphenates, the words of the exceptions, and
// the exceptions that a text gives and a new pass takes out
#include "ui/cli/src/preview/preview_latex.c"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#include "verba_scribo/verba_linea.h"

void setUp(void)
{
    cli_unity_begun();
    s_cli_latex.plugin = "tex";
    latex_hyphens_loaded();
}

void tearDown(void)
{
}

// `word` with a - at each place that takes a hyphen is `hyphenated`
static void hyphenates(const char *word, const char *hyphenated)
{
    // a word is a few dozen letters
    const unsigned int length = (unsigned int)CLI_UNITY_LENGTH(word);
    const unsigned long long hyphens = latex_hyphens_of(word, length);
    char shown[128];
    VerbaLinea line = {shown, EMBED_SIZEOF(shown), 0ULL};
    for (unsigned int at = 0u; at < length; at += 1u)
    {
        if (((hyphens >> at) & 1ULL) != 0ULL)
        {
            mmgr_line_ch(&line, '-');
        }
        mmgr_line_ch(&line, word[at]);
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    TEST_ASSERT_EQUAL_STRING(hyphenated, shown);
}

void test_a_word_takes_the_hyphens_that_the_patterns_of_tex_give_it(void)
{
    hyphenates("hyphenation", "hy-phen-ation");
    hyphenates("concatenation", "con-cate-na-tion");
    hyphenates("representation", "rep-re-sen-ta-tion");
    hyphenates("supercalifragilisticexpialidocious", "su-per-cal-ifrag-ilis-tic-ex-pi-ali-do-cious");
    // two letters stay before a hyphen and three after it, and a short word takes none
    hyphenates("also", "also");
    hyphenates("the", "the");
}

void test_a_word_of_the_exceptions_takes_its_own_hyphens(void)
{
    hyphenates("associate", "as-so-ciate");
    hyphenates("table", "ta-ble");
    // the exceptions give the word no hyphen
    hyphenates("project", "project");
}

void test_the_exceptions_of_a_text_hold_until_the_next_pass_begins(void)
{
    static const char s_words[] = "hyphenat-ion Man-u-script";
    latex_hyphens_put(s_words, EMBED_SIZEOF(s_words) - 1u);
    hyphenates("hyphenation", "hyphenat-ion");
    hyphenates("manuscript", "man-u-script");
    hyphenates("associate", "as-so-ciate");
    latex_hyphens_begun();
    hyphenates("hyphenation", "hy-phen-ation");
    hyphenates("associate", "as-so-ciate");
}
