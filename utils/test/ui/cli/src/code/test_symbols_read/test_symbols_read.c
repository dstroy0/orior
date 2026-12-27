// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_symbols_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/symbols_read.c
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
#include "ui/cli/src/code/symbols_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// a declaration written after the others, `name type line` joined by `|`
static void declaration_recorded(const DeclaredCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, (out->at > 0ULL) ? "|" : "");
    mmgr_line_put_n(out, args->name, args->length);
    mmgr_line_ch(out, ' ');
    mmgr_line_put(out, args->type);
    mmgr_line_ch(out, ' ');
    mmgr_line_decimal(out, args->line, 1u);
}

// the declarations of `text` read as the file `path`, asserted against `required`
static void assert_declarations(const char *path, const char *text, const char *required)
{
    char out[1024];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    EMBED_CALL(symbols_path_text_size.declare, SymbolsPathTextSizeCfg, .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .each_declared = declaration_recorded, .context = &line);
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_pythons_declarations_are_read(void)
{
    assert_declarations(
        "x.py",
        "import os\nLIMIT = 3\nlimit = 4\nX: int = 5\nclass Page:\n    def read(self):\n        pass\nasync def "
        "go():\n    if a == b:\n        pass\n",
        "LIMIT constant 1|X constant 3|Page class 4|read function 5|go function 7");
}

void test_rusts_declarations_are_read(void)
{
    assert_declarations(
        "x.rs",
        "pub(crate) fn alpha() {}\npub struct Beta;\nconst GAMMA: u32 = 1;\nmacro_rules! delta {\n}\npub async "
        "unsafe fn epsilon() {}\nmod zeta;\nimpl Beta {\nextern \"C\" fn eta() {}\nstatic mut THETA: u8 = 0;\n",
        "alpha function 0|Beta class 1|GAMMA constant 2|delta function 3|epsilon function 5|zeta module 6|eta "
        "function 8|THETA constant 9");
}

void test_a_scripts_declarations_are_read(void)
{
    assert_declarations(
        "x.js",
        "export async function load(path) {\nclass Editor {\n  paint() {\n    if (x) {\n  }\nconst STEP = "
        "4;\nexport const go = (a) => a;\nlet run = async () => 1;\n",
        "load function 0|Editor class 1|paint method 2|STEP constant 5|go function 6|run function 7");
}

void test_cs_declarations_are_read(void)
{
    assert_declarations(
        "x.c",
        "#define LIMIT 4\n#  define TWICE(x) ((x) * 2)\nstruct grid {\ntypedef enum shade\nstatic int "
        "count_cells(const struct grid *g) {\nint scale(int a,\n  return helper(1);\nint value = make(2);\nvoid "
        "declared(int);\nif (x) {\n",
        "LIMIT constant 0|TWICE constant 1|grid class 2|shade class 3|count_cells function 4|scale function 5|value "
        "variable 7|declared function 8");
}

void test_a_shells_declarations_are_read(void)
{
    assert_declarations("x.sh", "build() {\nfunction clean {\necho hi\n", "build function 0|clean function 1");
}

void test_powershells_declarations_are_read(void)
{
    assert_declarations("x.ps1", "Function Get-Thing {\n", "Get-Thing function 0");
}

void test_tomls_tables_are_read(void)
{
    assert_declarations("x.toml", "[package]\n[[bin]]\nname = 1\n", "package module 0|bin module 1");
}

void test_markdowns_headings_are_read_none_in_code(void)
{
    assert_declarations("x.md", "# Title\n```\n# not this\n```\n## Part two ##\n",
                        "Title heading 0|Part two heading 4");
}

void test_texs_sections_are_read(void)
{
    assert_declarations("x.tex", "\\section*{Start}\n\\subsection[short]{Long}\n", "Start heading 0|Long heading 1");
}
