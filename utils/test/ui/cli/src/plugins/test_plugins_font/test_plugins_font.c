// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins_font.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins_font.c
#include "includes/font/font_input.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/comms/entry.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/scripts/scripts.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// a font program of one glyph, a corner, at a character of the last private plane
static const char s_corner[] = "font corner\nbaseline 800\nglyph corner U+10FFFD\nline 100 100 400 100\n"
                               "line 400 100 400 700\nend\n";

// `text` written to the file `name` of the folder `folder`, the folders it is in made
static void file_written(const char *folder, const char *name, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(folder) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             name);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_font_that_declares_a_right_past_reads_is_refused(void)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    FontProgram program;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugins_font.read, CliPluginsFontCfg, .id = "corner", .text = s_corner,
                                 .size = sizeof(s_corner) - 1ULL,
                                 .declared = (1u << CLI_SCRIPTS_READS) | (1u << CLI_SCRIPTS_REACHES),
                                 .program_out = &program, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("corner", why);
    CLI_TEST_ASSERT_CONTAINS("reaches", why);
}

void test_a_font_whose_program_does_not_read_is_refused_with_its_line_and_reason(void)
{
    static const char s_unknown[] = "font corner\nbaseline 800\nwobble 1\n";
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    FontProgram program;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_plugins_font.read, CliPluginsFontCfg, .id = "corner", .text = s_unknown,
                                 .size = sizeof(s_unknown) - 1ULL, .program_out = &program, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING("corner:3: a statement, a chain, a fact, a tip or a direction has no meaning here", why);
}

void test_a_font_that_declares_reads_alone_reads_as_a_kept_program(void)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    FontProgram program;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_font.read, CliPluginsFontCfg, .id = "corner", .text = s_corner,
                                .size = sizeof(s_corner) - 1ULL, .declared = 1u << CLI_SCRIPTS_READS,
                                .program_out = &program, .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL_UINT(FONT_BASE, font_program_coded(&program, 0x10fffdu));
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &program);
}

// The font `id` that comes with orior, read whole into `program`. The read must pass. The call counts the code, takes
// one cell at that count, and gives the cell back once the program reads
static void builtin_read(const char *id, FontProgram *program)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long bytes = 0ULL;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id.code_get, CliPluginsIdCfg, .id = id, .err_msg = &err_msg, .bytes_out = &bytes));
    char *const text = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_cli_plugins_owner);
    TEST_ASSERT_NOT_NULL(text);
    VerbaLinea code = mmgr_line_over(text, bytes + 1ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_id.code_get, CliPluginsIdCfg, .id = id, .err_msg = &err_msg, .out = &code));
    (void)mmgr_line_finish(&code);
    const int read = EMBED_CALL(cli_plugins_font.read, CliPluginsFontCfg, .id = id, .text = text, .size = code.at,
                                .program_out = program, .err_msg = &err_msg);
    g_platform_guard->buf_release(text, g_cli_plugins_owner);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(read, why);
}

void test_the_latin_font_that_comes_with_orior_reads_whole_and_draws_each_printable_character(void)
{
    FontProgram program;
    builtin_read("latin", &program);
    for (unsigned int character = 0x20u; character <= 0x7eu; character += 1u)
    {
        TEST_ASSERT_NOT_EQUAL_UINT_MESSAGE(FONT_BASE, font_program_coded(&program, character),
                                           "each printable character of ASCII has a glyph");
    }
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &program);
}

void test_the_cjk_font_that_comes_with_orior_draws_each_stroke_and_characters_of_those_strokes(void)
{
    FontProgram program;
    builtin_read("cjk", &program);
    for (unsigned int character = 0x31c0u; character <= 0x31e5u; character += 1u)
    {
        TEST_ASSERT_NOT_EQUAL_UINT_MESSAGE(FONT_BASE, font_program_coded(&program, character),
                                           "each stroke of the CJK Strokes block has a glyph");
    }
    // the characters one, ten, mouth, sun, tree, water and heart. Then the first and the last
    // character of four, five, six and seven strokes in the table. Then U+20676, U+2C8D9, U+2C613
    // and U+2C618 above the basic plane.
    static const unsigned int s_built[19] = {0x4e00u, 0x5341u, 0x53e3u, 0x65e5u, 0x6728u, 0x6c34u, 0x5fc3u,
                                             0x4e30u, 0x5e7bu, 0x7389u, 0x4e1du, 0x5321u, 0x5de1u, 0x5bffu,
                                             0x7ebeu, 0x20676u, 0x2c8d9u, 0x2c613u, 0x2c618u};
    for (unsigned int each = 0u; each < 19u; each += 1u)
    {
        TEST_ASSERT_NOT_EQUAL_UINT_MESSAGE(FONT_BASE, font_program_coded(&program, s_built[each]),
                                           "a character of strokes has a glyph");
    }
    // The font bakes whole. Sweat, U+6C57, places the three strokes of water on its left, then the three strokes of
    // its right side. Its order gives the six strokes from 1 to 6
    const unsigned long long bytes = EMBED_CALL(font_bake_table.bytes, FontBakeCfg, .program = &program, .pixels = 16u);
    FontSheet sheet;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &program, .pixels = 16u,
                                                 .budget = bytes, .owner = g_cli_plugins_owner, .sheet_out = &sheet));
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x6c57u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(6u, glyph.pieces);
    for (unsigned int piece = 0u; piece < 6u; piece += 1u)
    {
        TEST_ASSERT_EQUAL_UINT8(piece + 1u, glyph.piece[piece]);
    }
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &sheet);
    // In the ja-JP layer the guide writes the vertical of king, U+738B, after its first horizontal, and the base
    // writes it after its second
    static const unsigned char s_king[4] = {1u, 3u, 2u, 4u};
    TEST_ASSERT_EQUAL_UINT(FONT_READ, EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &program, .pixels = 16u,
                                                 .tag = "ja-JP", .budget = bytes, .owner = g_cli_plugins_owner,
                                                 .sheet_out = &sheet));
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x738bu, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(4u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_king, glyph.piece, 4u);
    // Retainer, U+81E3, joins its left vertical and its bottom horizontal in the base. The guide writes the vertical
    // first and the horizontal last, as two strokes, and no piece joins the piece before it
    static const unsigned char s_retainer[8] = {7u, 1u, 2u, 3u, 4u, 5u, 6u, 8u};
    static const unsigned char s_retainer_joined[8] = {0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x81e3u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(8u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_retainer, glyph.piece, 8u);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_retainer_joined, glyph.joined, 8u);
    // Shout, U+53EB, takes the form of the layer. Its stroke that goes up to the right is a stroke of its own. The
    // glyph has six strokes, and the base joins that stroke to the short vertical
    static const unsigned char s_shout[7] = {1u, 2u, 3u, 4u, 5u, 6u, 7u};
    static const unsigned char s_shout_joined[7] = {0u, 0u, 1u, 0u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x53ebu, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(7u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_shout, glyph.piece, 7u);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_shout_joined, glyph.joined, 7u);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &sheet);
    // In the zh-TW layer the handbook writes the left stroke of then, U+4E43, first, and the base writes it last
    static const unsigned char s_then[7] = {6u, 7u, 1u, 2u, 3u, 4u, 5u};
    static const unsigned char s_then_joined[7] = {0u, 1u, 0u, 1u, 1u, 1u, 1u};
    TEST_ASSERT_EQUAL_UINT(FONT_READ, EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &program, .pixels = 16u,
                                                 .tag = "zh-TW", .budget = bytes, .owner = g_cli_plugins_owner,
                                                 .sheet_out = &sheet));
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x4e43u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(7u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_then, glyph.piece, 7u);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_then_joined, glyph.joined, 7u);
    // Inhale, U+5438, takes the form of the layer, with fourteen pieces in seven strokes
    static const unsigned char s_inhale[14] = {1u, 2u, 3u, 5u, 4u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u};
    static const unsigned char s_inhale_joined[14] = {0u, 0u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 1u, 1u, 0u, 1u, 1u};
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x5438u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(14u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_inhale, glyph.piece, 14u);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_inhale_joined, glyph.joined, 14u);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &sheet);
    // In the zh-HK layer the list writes the left dot of must, U+5FC5, first and its long left stroke last. The
    // base writes the top dot first
    static const unsigned char s_must[6] = {4u, 2u, 3u, 1u, 6u, 5u};
    static const unsigned char s_must_joined[6] = {0u, 0u, 1u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_UINT(FONT_READ, EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &program, .pixels = 16u,
                                                 .tag = "zh-HK", .budget = bytes, .owner = g_cli_plugins_owner,
                                                 .sheet_out = &sheet));
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x5fc5u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(6u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_must, glyph.piece, 6u);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_must_joined, glyph.joined, 6u);
    // Convex, U+51F8, takes the form of the layer. Its top horizontal joins the inner vertical on its right, and its
    // right vertical is a stroke of its own
    static const unsigned char s_convex[8] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u};
    static const unsigned char s_convex_joined[8] = {0u, 0u, 1u, 1u, 0u, 0u, 1u, 0u};
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &sheet, .code = 0x51f8u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(8u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_convex, glyph.piece, 8u);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_convex_joined, glyph.joined, 8u);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &sheet);
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &program);
}

void test_the_font_plugins_load_in_order_and_a_refused_one_loads_no_part(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("plugins_font_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    file_written(home, "plugins/corner/plugin.json",
                 "{\"id\": \"corner\", \"name\": \"Corner\", \"version\": \"1.0.0\", \"type\": \"font\"}");
    file_written(home, "plugins/corner/font.pen", s_corner);
    file_written(home, "plugins/wide/plugin.json",
                 "{\"id\": \"wide\", \"name\": \"Wide\", \"version\": \"1.0.0\", \"type\": \"font\"}");
    file_written(home, "plugins/wide/font.pen",
                 "font wide\nstep w s\ncategory wide U+A000..U+A48F\nwidth 2\nend\n"
                 "category digit U+0660..U+0669\nstep e\nend\n");
    file_written(home, "plugins/writer/plugin.json",
                 "{\"id\": \"writer\", \"name\": \"Writer\", \"version\": \"1.0.0\", \"type\": \"font\", "
                 "\"writes\": [\"out\"]}");
    file_written(home, "plugins/writer/font.pen", s_corner);
    // the test tells the plugins module of the change, as the folder watch tells it in the window
    cli_plugins_languages_changed();
    unsigned long long bytes = 0ULL;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id.code_get, CliPluginsIdCfg, .id = "corner", .err_msg = &err_msg, .bytes_out = &bytes));
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(sizeof(s_corner) - 1ULL, bytes,
                                     "a font's code with no `main` is font.pen, counted before it is read");
    const FontProgram *programs[CLI_PLUGINS_FONTS];
    unsigned int count = 0u;
    EMBED_CALL(cli_plugins_font.load, CliPluginsFontCfg, .programs_out = programs, .count_out = &count);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(
        4u, count, "the fonts that come with orior load first, and the font that declares a write loads no part");
    TEST_ASSERT_NOT_EQUAL_UINT(FONT_BASE, font_program_coded(programs[2], 0x10fffdu));
    TEST_ASSERT_EQUAL_UINT_MESSAGE(2u, EMBED_CALL(cli_plugins_font.width, CliPluginsFontCfg, .code = 0xa000u),
                                   "a category of the font file gives its width, with no glyph");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(1u, EMBED_CALL(cli_plugins_font.width, CliPluginsFontCfg, .code = 0x10fffdu),
                                   "a glyph in no category is 1 wide");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(1u, EMBED_CALL(cli_plugins_font.width, CliPluginsFontCfg, .code = 0x0e01u),
                                   "a character that no font names is 1 wide");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(FONT_DIRECTION_W,
                                   EMBED_CALL(cli_plugins_font.step, CliPluginsFontCfg, .code = 0xa000u),
                                   "a category that gives no step takes the step of its font");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(FONT_DIRECTION_E,
                                   EMBED_CALL(cli_plugins_font.step, CliPluginsFontCfg, .code = 0x0661u),
                                   "a category of the font file gives its step");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(FONT_DIRECTION_E,
                                   EMBED_CALL(cli_plugins_font.step, CliPluginsFontCfg, .code = 0x10fffdu),
                                   "a glyph in no category takes the step of its font");
    TEST_ASSERT_EQUAL_UINT_MESSAGE(FONT_DIRECTION_E,
                                   EMBED_CALL(cli_plugins_font.step, CliPluginsFontCfg, .code = 0x0e01u),
                                   "a character that no font names steps east");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, EMBED_CALL(cli_plugins_font.west, CliPluginsFontCfg, .code = 0u),
                                  "a loaded font gives a step west");
    EMBED_CALL(cli_plugins_font.load, CliPluginsFontCfg, .programs_out = programs, .count_out = &count);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(4u, count, "a second load gives back the first and loads the same fonts");
    cli_unity_folder("plugins_font_empty_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    cli_plugins_languages_changed();
    EMBED_CALL(cli_plugins_font.load, CliPluginsFontCfg, .programs_out = programs, .count_out = &count);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(2u, count, "with no font of the reader, the fonts that come with orior load alone");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, EMBED_CALL(cli_plugins_font.west, CliPluginsFontCfg, .code = 0u),
                                  "the fonts that come with orior step east");
}

// each byte of `keys` given as a typed key to the input that is on, the answers joined
static unsigned int input_typed(const char *keys)
{
    unsigned int answers = 0u;
    for (const char *at = keys; at[0] != '\0'; at += 1)
    {
        answers |= EMBED_CALL(cli_plugins_font.input_key, CliPluginsFontCfg, .kind = FONT_INPUT_TYPED, .byte = at[0]);
    }
    return answers;
}

void test_an_input_of_a_font_sends_the_macros_of_text_entry(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_folder("plugins_font_input_home", home);
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    file_written(home, "plugins/letters/plugin.json",
                 "{\"id\": \"letters\", \"name\": \"Letters\", \"version\": \"1.0.0\", \"type\": \"font\"}");
    file_written(home, "plugins/letters/font.pen",
                 "font letters\nglyph corner U+10FFFD\nline 100 100 400 100\nend\n"
                 "input letters\ndictionary letters.dict\nend\n");
    file_written(home, "plugins/letters/letters.dict", "ab\t\xc3\xa5 \xc3\xa6\n");
    cli_plugins_languages_changed();
    const FontProgram *programs[CLI_PLUGINS_FONTS];
    unsigned int count = 0u;
    EMBED_CALL(cli_plugins_font.load, CliPluginsFontCfg, .programs_out = programs, .count_out = &count);
    TEST_ASSERT_EQUAL_UINT(3u, count);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, input_typed("ri"), "a load turns no input on, and the keys go to the view");
    char names[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea listed = {names, sizeof(names), 0ULL};
    char on[FONT_PROGRAM_NAME];
    EMBED_CALL(cli_plugins_font.inputs, CliPluginsFontCfg, .err_msg = &listed, .name_out = on);
    (void)mmgr_line_finish(&listed);
    TEST_ASSERT_EQUAL_STRING(" kana kanji zhuyin pinyin cangjie hangul letters", names);
    TEST_ASSERT_EQUAL_STRING("off", on);
    // The pinyin of the CJK font reads its dictionary from the program. Sun, U+65E5, is the first candidate of ri
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_font.input_choose, CliPluginsFontCfg, .name = "pinyin", .err_msg = &err_msg));
    const unsigned int typed = input_typed("ri");
    TEST_ASSERT_TRUE((typed & FONT_INPUT_TAKEN) != 0u);
    const CliEntry *const entry = cli_entry_state();
    TEST_ASSERT_EQUAL_STRING("ri", entry->compose);
    TEST_ASSERT_TRUE(entry->candidates >= 1u);
    TEST_ASSERT_EQUAL_STRING("\xe6\x97\xa5", entry->candidate[0]);
    // Down selects the second candidate. Space commits it, which empties the composition and the list. No view is on
    // display, and the part refuses the commit with that reason
    (void)EMBED_CALL(cli_plugins_font.input_key, CliPluginsFontCfg, .kind = FONT_INPUT_DOWN);
    TEST_ASSERT_EQUAL_UINT(1u, entry->selected);
    const unsigned int spaced = EMBED_CALL(cli_plugins_font.input_key, CliPluginsFontCfg, .kind = FONT_INPUT_SPACE);
    TEST_ASSERT_TRUE((spaced & FONT_INPUT_COMMITTED) != 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_ENTRY_NO_VIEW, entry->reason);
    // Hangul composes the jamo of r and k into the syllable ga, U+AC00
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_font.input_choose, CliPluginsFontCfg, .name = "hangul", .err_msg = &err_msg));
    (void)input_typed("rk");
    TEST_ASSERT_EQUAL_STRING("\xea\xb0\x80", entry->compose);
    // A choice of another input lets the composition go
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_font.input_choose, CliPluginsFontCfg, .name = "letters", .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("", entry->compose);
    // the reader's font reads its dictionary from its folder
    (void)input_typed("ab");
    TEST_ASSERT_EQUAL_UINT(2u, entry->candidates);
    TEST_ASSERT_EQUAL_STRING("\xc3\xa6", entry->candidate[1]);
    (void)EMBED_CALL(cli_plugins_font.input_key, CliPluginsFontCfg, .kind = FONT_INPUT_ESCAPE);
    TEST_ASSERT_EQUAL_UINT(0u, entry->candidates);
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_plugins_font.input_choose, CliPluginsFontCfg, .name = "none", .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING("no font has the input none", why);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, input_typed("ab"), "a refused choice leaves no input on");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_font.input_choose, CliPluginsFontCfg, .name = "off", .err_msg = &err_msg));
}
