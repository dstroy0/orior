// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_theme_css.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/theme_css.c
#include "ui/cli/src/command_line/theme_css.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static PaletteOwn s_own;
static CliTheme s_theme;
static char s_css[1u << 14u];
static unsigned long long s_size;
static char s_unread[CLI_THEME_NAME + 1u];

void setUp(void)
{
    cli_unity_begun();
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &s_own, .scheme = SCHEME_DARK);
}

void tearDown(void)
{
}

static void css_written(const char *name)
{
    VerbaLinea out = {s_css, EMBED_SIZEOF(s_css), 0ULL};
    cli_theme_css_write(&(CliThemeCssWriteCfg){.palette = &s_own.colors, .name = name, .out = &out});
    s_size = mmgr_line_finish(&out);
    TEST_ASSERT_NOT_EQUAL(0ULL, s_size);
}

static int css_read(const char *text, unsigned long long size)
{
    VerbaLinea unread = {s_unread, EMBED_SIZEOF(s_unread), 0ULL};
    const int read = cli_theme_css_read(&(CliThemeCssReadCfg){
        .palette = &s_own.colors, .text = text, .size = size, .theme_out = &s_theme, .unread_out = &unread});
    s_unread[(mmgr_line_finish(&unread) != 0ULL) ? unread.at : 0ULL] = '\0';
    return read;
}

// the color `name` of the theme that a read gave
static Color color_of(const char *name)
{
    for (unsigned int at = 0u; at < s_theme.colors; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_theme.color[at].name, .other = name, .cap = CLI_THEME_NAME}))
        {
            return s_theme.color[at].color;
        }
    }
    TEST_FAIL_MESSAGE(name);
    return 0u;
}

void test_each_color_of_the_window_reads_back_as_written(void)
{
    css_written("Night");
    TEST_ASSERT_TRUE(css_read(s_css, s_size));
    TEST_ASSERT_EQUAL_STRING("Night", s_theme.name);
    const unsigned int colors = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &s_own.colors);
    TEST_ASSERT_EQUAL_UINT(colors, s_theme.colors);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char name[CLI_THEME_NAME];
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = &s_own.colors, .at = at, .name = name,
                   .size = EMBED_SIZEOF(name));
        TEST_ASSERT_EQUAL_STRING(name, s_theme.color[at].name);
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(
            EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = &s_own.colors, .at = at),
            s_theme.color[at].color, name);
    }
    TEST_ASSERT_EQUAL_UINT(0u, s_theme.icons);
    TEST_ASSERT_EQUAL_STRING("", s_theme.image);
}

void test_the_colors_of_a_language_do_not_go_into_the_text(void)
{
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &s_own, .name = "keyword",
               .color = FORMATS_RGB(1u, 2u, 3u));
    TEST_ASSERT_EQUAL_UINT(1u, s_own.colors.token_count);
    css_written("Night");
    CLI_TEST_ASSERT_CONTAINS("--fuse-fire: #", s_css);
    CLI_TEST_ASSERT_NOT_CONTAINS("keyword", s_css);
    // and one in the text does not go into the theme
    static const char s_token[] = ":root { --token-keyword: #010203; --accent: #112233; }";
    TEST_ASSERT_TRUE(css_read(s_token, EMBED_SIZEOF(s_token) - 1u));
    TEST_ASSERT_EQUAL_UINT(1u, s_theme.colors);
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(0x11u, 0x22u, 0x33u), color_of("accent"));
}

void test_a_name_with_a_quote_and_a_backslash_reads_back(void)
{
    css_written("My \"dim\" \\ one");
    TEST_ASSERT_TRUE(css_read(s_css, s_size));
    TEST_ASSERT_EQUAL_STRING("My \"dim\" \\ one", s_theme.name);
}

void test_the_text_reads_as_css_does(void)
{
    static const char s_text[] = "/* --accent: #000000; it's a note */\n"
                                 ":root[data-scheme] {\n"
                                 "  --code: \"Fira; --accent: #000001; Code\", monospace;\n"
                                 "  --editor-background : #10203040 ;\n"
                                 "  --accent:#112233;\n"
                                 "  color: var(--accent);\n"
                                 "  --accent: #445566\n"
                                 "}\n";
    TEST_ASSERT_TRUE(css_read(s_text, EMBED_SIZEOF(s_text) - 1u));
    // no name is in the text
    TEST_ASSERT_EQUAL_STRING("", s_theme.name);
    TEST_ASSERT_EQUAL_UINT(2u, s_theme.colors);
    // the last value counts, and six digits are opaque
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(0x44u, 0x55u, 0x66u), color_of("accent"));
    TEST_ASSERT_EQUAL_HEX32(0x40102030u, color_of("editor.background"));
}

void test_a_value_that_does_not_read_is_a_refusal_with_the_value(void)
{
    static const char s_text[] = ":root { --accent: papaya; }";
    TEST_ASSERT_FALSE(css_read(s_text, EMBED_SIZEOF(s_text) - 1u));
    TEST_ASSERT_EQUAL_STRING("papaya", s_unread);
}

void test_a_text_with_no_color_of_the_window_is_a_refusal(void)
{
    static const char *const s_texts[] = {"",
                                          "-",
                                          "--",
                                          "/*",
                                          "/* --accent: #112233;",
                                          "a--accent: #112233;",
                                          "--accent",
                                          "--other: #112233;",
                                          "\"--accent: #112233;",
                                          "--theme: \""};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_texts) / EMBED_SIZEOF(s_texts[0])); at += 1u)
    {
        TEST_ASSERT_FALSE_MESSAGE(css_read(s_texts[at], CLI_UNITY_LENGTH(s_texts[at])), s_texts[at]);
        TEST_ASSERT_EQUAL_STRING("", s_unread);
    }
}
