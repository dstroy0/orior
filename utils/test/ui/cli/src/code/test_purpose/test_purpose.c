// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_purpose.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/purpose.c
//
// Its cases come from the first suite test_purpose.
//
// test_purpose.c: the first comment past the license says what a file is for, a file uses another by its name or an
// import of its name, and a file's purpose names the files of the tree that use it
#include "ui/cli/src/code/purpose.h"
#include "ui/cli/src/code/purpose_lines.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether `text` uses the file `name`, `stem` its name without its extension
static int text_uses(const char *text, const char *name, const char *stem)
{
    return EMBED_CALL(cli_purpose_text.uses, CliPurposeTextCfg, .text = text, .size = CLI_UNITY_LENGTH(text),
                      .name = name, .stem = stem);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_an_import_uses_a_script(void)
{
    TEST_ASSERT_TRUE(text_uses("import { x } from \"./preview.js\";", "preview.js", "preview"));
}

void test_a_longer_name_is_another_file(void)
{
    TEST_ASSERT_FALSE(text_uses("import { x } from \"./mdpreview.js\";", "preview.js", "preview"));
}

void test_a_python_import_uses_a_module(void)
{
    TEST_ASSERT_TRUE(text_uses("from tools.oracle import check\n", "oracle.py", "oracle"));
}

void test_a_rust_mod_uses_a_module(void)
{
    TEST_ASSERT_TRUE(text_uses("pub mod archive;\nuse crate::archive;\n", "archive.rs", "archive"));
}

void test_an_include_uses_a_header(void)
{
    TEST_ASSERT_TRUE(text_uses("#include \"qry_buffer.h\"\n", "qry_buffer.h", "qry_buffer"));
}

void test_tex_input_uses_a_file(void)
{
    TEST_ASSERT_TRUE(text_uses("\\input{chapters/one}\n", "one.tex", "one"));
}

void test_a_word_in_prose_does_not_use_a_file(void)
{
    TEST_ASSERT_FALSE(text_uses("the preview shows\n", "preview.js", "preview"));
}
