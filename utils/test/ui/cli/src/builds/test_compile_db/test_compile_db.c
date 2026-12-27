// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_compile_db.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/compile_db.c
//
// Its cases come from the first suite test_compile_db.
//
// test_compile_db.c: the compilation database: a CMake reply gives each source the build's compiler, includes and
// defines, a tree's own database is read for its compilers, and a command line's quoted words stay whole
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/text/text.h"
#include "ui/cli/src/builds/compile_db_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_text[1u << 16u];

static Words s_words;

// a word of a command line appended, `|` between them
static void word_recorded(const EachWordSizeCfg *args)
{
    VerbaLinea *const line = args->context;
    mmgr_line_put(line, (line->at > 0ULL) ? "|" : "");
    mmgr_line_put_n(line, args->word_text, args->size);
}

void setUp(void)
{
    cli_unity_begun();
    s_words.count = 0u;
    s_words.used = 0u;
}

void tearDown(void)
{
}

void test_a_command_lines_quoted_words_stay_complete(void)
{
    static const char s_line[] = "\"C:/Program Files/LLVM/bin/clang.exe\" -I \"a b\" -c x.c";
    VerbaLinea words = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    EMBED_CALL(cli_compile_db_text_internal.compile_words_each, CliCompileDbTextCtx, .text = s_line,
               .length = EMBED_SIZEOF(s_line) - 1u, .each = word_recorded, .context = &words);
    CLI_TEST_ASSERT_TEXT("C:/Program Files/LLVM/bin/clang.exe|-I|a b|-c|x.c", s_text, words.at);
}
