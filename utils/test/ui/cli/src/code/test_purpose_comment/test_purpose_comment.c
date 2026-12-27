// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_purpose_comment.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/purpose_comment.c
//
// Its cases come from the first suite test_purpose.
//
// test_purpose.c: the first comment past the license says what a file is for, a file uses another by its name or an
// import of its name, and a file's purpose names the files of the tree that use it
#include "includes/program/plugins/plugins.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/purpose.h"
#include "ui/cli/src/code/purpose_lines.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/toolchains/format.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the source compiled here, to reach the read of a plugin's marks
#include "ui/cli/src/code/purpose_comment.c"

static char s_out[1u << 14u];

// the first comment of `text`, the text of the file at `path`, is `required`
static void assert_comment(const char *required, const char *path, const char *text)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_purpose_path_text.first_comment, CliPurposePathTextCfg, .path = path, .text = text,
               .size = CLI_UNITY_LENGTH(text), .out = &out);
    CLI_TEST_ASSERT_TEXT(required, s_out, out.at);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_scripts_comment_end_its_license(void)
{
    assert_comment(
        "The live preview: the file in the editor displayed as it reads.", "a.js",
        "// orior - Copyright (C) 2026\n// SPDX-License-Identifier: AGPL-3.0\n\n// The live preview: the file\n"
        "// in the editor displayed as it reads.\n\nimport x from \"./x.js\";\n// later\n");
}

void test_a_rust_files_comment(void)
{
    assert_comment("Archives as folders: a zip opens as a folder.", "a.rs",
                   "// Copyright\n\n//! Archives as folders: a zip\n//! opens as a folder.\n\nuse std::io;\n");
}

void test_a_python_modules_docstring(void)
{
    assert_comment("Rebuilds the oracles from their scripts.", "a.py",
                   "#!/usr/bin/env python3\n\"\"\"Rebuilds the oracles\nfrom their scripts.\"\"\"\nimport sys\n");
}

void test_a_stylesheets_block_comment(void)
{
    assert_comment("The window's look: its colors and its type.", "a.css",
                   "/* The window's look:\n * its colors and its type. */\nbody { }\n");
}

void test_a_comment_after_the_code_is_not_the_first(void)
{
    assert_comment("", "a.js", "const a = 1;\n// late\n");
}

void test_a_markdown_files_first_paragraph(void)
{
    assert_comment("An IDE of its own, with no libraries from outside.", "README.md",
                   "# orior\n\n![badge](x.svg)\n\nAn IDE of its own, with **no** [libraries](https://x) from "
                   "outside.\n\nMore.\n");
}

void test_a_long_comment_is_cut_at_a_sentence(void)
{
    static char s_long[4096];
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, "// ");
    for (unsigned int at = 0u; at < 60u; at += 1u)
    {
        mmgr_line_put(&line, "A sentence of words. ");
    }
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_purpose_path_text.first_comment, CliPurposePathTextCfg, .path = "a.js", .text = s_long,
               .size = line.at, .out = &out);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(6ULL, out.at);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(CLI_PURPOSE_TEXT_MAX_LEN, out.at);
    TEST_ASSERT_EQUAL_MEMORY("words.", s_out + out.at - 6u, 6u);
}

void test_a_comments_memory_is_sized_to_its_text_and_released(void)
{
    assert_comment("", "a.js", "const a = 1;\n// late\n");
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_purpose_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_purpose_owner));
    TEST_ASSERT_LESS_THAN_UINT64(65536ULL, mmgr_owner_high_water(g_purpose_owner));
}

// a plugin of the id "lang" whose plugin.json is `text`, read for its comment marks into `work_state`
static void marks_read(const char *text, CliCommentWorkState *work_state)
{
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(text, CLI_UNITY_LENGTH(text), &root);
    const Plugin plugin = {"lang", "bundled", EMBED_NULL, text, CLI_UNITY_LENGTH(text), json, root};
    memor.set(&(MemoriaCfg){.dst = work_state, .val = 0, .bytes = EMBED_SIZEOF(*work_state)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = work_state->id, .src = "lang", .cap = EMBED_SIZEOF(work_state->id)});
    cli_plugin_each(&(EachPluginCfg){.context = work_state, .plugin = &plugin});
}

// a plugin.json whose line mark is `line` and whose block marks are `open` and `close`, into `out`
static const char *marks_of(char *out, unsigned long long capacity, const char *line, const char *open,
                            const char *close)
{
    VerbaLinea json = {out, capacity, 0ULL};
    mmgr_line_put(&json, "{\"comments\":{\"line\":\"");
    mmgr_line_put(&json, line);
    mmgr_line_put(&json, "\",\"block\":[\"");
    mmgr_line_put(&json, open);
    mmgr_line_put(&json, "\",\"");
    mmgr_line_put(&json, close);
    mmgr_line_put(&json, "\"]}}");
    (void)mmgr_line_finish(&json);
    return out;
}

void test_a_plugins_comment_marks_are_read_and_a_mark_past_its_room_counts_as_none(void)
{
    static CliCommentWorkState s_state;
    static char s_long[NAME_MAX_LEN + 1u];
    static char s_json[NAME_MAX_LEN * 4u];
    marks_read(marks_of(s_json, EMBED_SIZEOF(s_json), "--", "{-", "-}"), &s_state);
    TEST_ASSERT_TRUE(s_state.has_line);
    TEST_ASSERT_TRUE(s_state.has_block);
    TEST_ASSERT_EQUAL_STRING("--", s_state.line_mark);
    TEST_ASSERT_EQUAL_STRING("{-", s_state.open);
    TEST_ASSERT_EQUAL_STRING("-}", s_state.close);
    // a line mark, an opening and a closing each the length of its room
    memor.set(&(MemoriaCfg){.dst = s_long, .val = '#', .bytes = NAME_MAX_LEN});
    const char *const kinds[3][3] = {{s_long, "{-", "-}"}, {"--", s_long, "-}"}, {"--", "{-", s_long}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        marks_read(marks_of(s_json, EMBED_SIZEOF(s_json), kinds[at][0], kinds[at][1], kinds[at][2]), &s_state);
        TEST_ASSERT_EQUAL_INT(at != 0u, s_state.has_line);
        TEST_ASSERT_EQUAL_INT(at == 0u, s_state.has_block);
        TEST_ASSERT_EQUAL_STRING((at != 0u) ? "--" : "", s_state.line_mark);
        TEST_ASSERT_EQUAL_STRING((at == 0u) ? "{-" : "", s_state.open);
        TEST_ASSERT_EQUAL_STRING((at == 0u) ? "-}" : "", s_state.close);
    }
    // one byte shorter fits
    s_long[NAME_MAX_LEN - 1u] = '\0';
    marks_read(marks_of(s_json, EMBED_SIZEOF(s_json), s_long, s_long, s_long), &s_state);
    TEST_ASSERT_TRUE(s_state.has_line);
    TEST_ASSERT_TRUE(s_state.has_block);
    TEST_ASSERT_EQUAL_STRING(s_long, s_state.open);
}
