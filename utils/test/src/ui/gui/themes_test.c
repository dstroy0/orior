// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// themes_test.c: the themes' check. The entry's list reads and writes back the same. The check finds a theme, makes a
// free name, adds one theme from another, renames it and takes it out. It sets the colors and puts them back, and it
// sets the icons, takes them off and matches them to a file's name. It shares one theme as text and reads it back, with
// its image and the image's share. A share past its max reads as the default, and a share set past its max is the max
#include "../../../../../includes/platform/owners.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../ui/cli/src/command_line/themes.h"
#include "../cli/cli_check.h"

static CliThemes s_themes;
static CliThemes s_again;
static CliTheme s_read;

// the theme `at` of `themes` read into a record of the check's: the record, zero where `at` names none
static const CliTheme *theme_at(CliThemes *themes, unsigned int at)
{
    s_read = (CliTheme){0};
    (void)EMBED_CALL(cli_themes_at.get, CliThemesAtCfg, .themes = themes, .at = at, .theme_out = &s_read);
    return &s_read;
}

// the list `[Night, Day]`: Night sets two colors and gives two icons, and Day sets one color. The list leaves out a
// light theme and a color that does not read
static const char s_list[] =
    "[{\"name\":\"Night\",\"base\":\"dark\",\"colors\":{\"accent\":\"#112233\",\"text.primary\":\"#aabbccdd\","
    "\"divider\":\"blue\"},\"icons\":[{\"pattern\":\"*.c\",\"mark\":\"C\",\"color\":\"accent\"},"
    "{\"pattern\":\"Make*\",\"mark\":\"mk\",\"color\":\"\"},{\"mark\":\"x\"}]},"
    "{\"name\":\"Noon\",\"base\":\"light\",\"colors\":{}},"
    "{\"name\":\"Day\",\"base\":\"dark\",\"colors\":{\"accent\":\"#445566\"}}]";

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    cli_check(EMBED_CALL(cli_themes_owner.init, CliThemesOwnerCfg, .themes = &s_themes, .owner = g_view_owner) &&
                  EMBED_CALL(cli_themes_owner.init, CliThemesOwnerCfg, .themes = &s_again, .owner = g_view_owner),
              "the themes take their cells");
    EMBED_CALL(cli_themes_text_table.read, CliThemesTextCfg, .themes = &s_themes, .text = s_list,
               .size = EMBED_SIZEOF(s_list) - 1ULL, .owner = g_view_owner);
    cli_check(s_themes.count == 2u, "the two dark themes are read and the light one is left out");
    cli_check((theme_at(&s_themes, 0u)->colors == 2u) &&
                  (theme_at(&s_themes, 0u)->color[0].color == FORMATS_RGB(0x11u, 0x22u, 0x33u)) &&
                  (theme_at(&s_themes, 0u)->color[1].color == RGBA(0xaau, 0xbbu, 0xccu, 0xddu)),
              "a theme's colors read with their alpha, and a value that is no color is left out");
    cli_check(
        (theme_at(&s_themes, 0u)->icons == 2u) &&
            cellul.eq(&(CatenaFinitaCfg){.src = theme_at(&s_themes, 0u)->icon[1].mark, .other = "mk", .cap = 8ULL}) &&
            (theme_at(&s_themes, 0u)->icon[1].color[0] == '\0'),
        "the icons with a pattern are read, the one without left out");
    cli_check(EMBED_CALL(cli_themes_name.find, CliThemesNameCfg, .themes_read = &s_themes, .name = "Day") == 1u,
              "a theme is found by its name");
    cli_check(EMBED_CALL(cli_themes_name.find, CliThemesNameCfg, .themes_read = &s_themes, .name = "Dusk") == 2u,
              "a name no theme has finds the count");

    char text[4096];
    VerbaLinea out = {text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(cli_themes_out.text, CliThemesOutCfg, .themes_read = &s_themes, .out = &out);
    const unsigned long long written = mmgr_line_finish(&out);
    EMBED_CALL(cli_themes_text_table.read, CliThemesTextCfg, .themes = &s_again, .text = text, .size = written,
               .owner = g_view_owner);
    cli_check(
        (s_again.count == 2u) && (theme_at(&s_again, 0u)->colors == 2u) && (theme_at(&s_again, 0u)->icons == 2u) &&
            (theme_at(&s_again, 1u)->color[0].color == FORMATS_RGB(0x44u, 0x55u, 0x66u)) &&
            cellul.eq(&(CatenaFinitaCfg){.src = theme_at(&s_again, 0u)->icon[0].pattern, .other = "*.c", .cap = 8ULL}),
        "the list written reads back the same");

    char name[CLI_THEME_NAME];
    EMBED_CALL(cli_themes_name.free_name, CliThemesNameCfg, .themes_read = &s_themes, .name = "Dusk", .name_out = name);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Dusk", .cap = EMBED_SIZEOF(name)}),
              "a name no theme has is free as it is");
    EMBED_CALL(cli_themes_name.free_name, CliThemesNameCfg, .themes_read = &s_themes, .name = "Night",
               .name_out = name);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Night 2", .cap = EMBED_SIZEOF(name)}),
              "a taken name takes a number");
    EMBED_CALL(cli_themes_name.free_name, CliThemesNameCfg, .themes_read = &s_themes, .name = CLI_THEME_BASE_NAME,
               .name_out = name);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Dark 2", .cap = EMBED_SIZEOF(name)}),
              "the scheme's own name is taken too");
    const unsigned int added =
        EMBED_CALL(cli_themes_at_name.add, CliThemesAtNameCfg, .themes = &s_themes, .from = 0u, .name = name);
    cli_check((added == 2u) && (s_themes.count == 3u) && (theme_at(&s_themes, 2u)->colors == 2u) &&
                  (theme_at(&s_themes, 2u)->icons == 2u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = theme_at(&s_themes, 2u)->name, .other = "Dark 2", .cap = 8ULL}),
              "a theme added from another takes its colors and icons under the new name");
    EMBED_CALL(cli_themes_name.free_name, CliThemesNameCfg, .themes_read = &s_themes, .name = "Dark 2",
               .name_out = name);
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Dark 3", .cap = EMBED_SIZEOF(name)}),
              "a numbered name taken counts on from its stem");
    EMBED_CALL(cli_themes_at_name.rename, CliThemesAtNameCfg, .themes = &s_themes, .at = 2u, .name = "Dusk");
    cli_check(EMBED_CALL(cli_themes_name.find, CliThemesNameCfg, .themes_read = &s_themes, .name = "Dusk") == 2u,
              "a theme renamed is found by the new name");

    Color color = 0u;
    EMBED_CALL(cli_themes_at_color.color_set, CliThemesAtColorCfg, .themes = &s_themes, .at = 2u, .name = "divider",
               .color = FORMATS_RGB(1u, 2u, 3u), .on = 1);
    cli_check((theme_at(&s_themes, 2u)->colors == 3u) &&
                  EMBED_CALL(cli_themes_at_color.color_get, CliThemesAtColorCfg, .themes = &s_themes, .at = 2u,
                             .name = "divider", .color_pointer = &color) &&
                  (color == FORMATS_RGB(1u, 2u, 3u)),
              "a color set is read back");
    EMBED_CALL(cli_themes_at_color.color_set, CliThemesAtColorCfg, .themes = &s_themes, .at = 2u, .name = "accent",
               .color = FORMATS_RGB(9u, 9u, 9u), .on = 1);
    cli_check((theme_at(&s_themes, 2u)->colors == 3u) &&
                  EMBED_CALL(cli_themes_at_color.color_get, CliThemesAtColorCfg, .themes = &s_themes, .at = 2u,
                             .name = "accent", .color_pointer = &color) &&
                  (color == FORMATS_RGB(9u, 9u, 9u)),
              "a color set again takes the place it had");
    EMBED_CALL(cli_themes_at_color.color_set, CliThemesAtColorCfg, .themes = &s_themes, .at = 2u, .name = "accent",
               .on = 0);
    cli_check((theme_at(&s_themes, 2u)->colors == 2u) &&
                  !EMBED_CALL(cli_themes_at_color.color_get, CliThemesAtColorCfg, .themes = &s_themes, .at = 2u,
                              .name = "accent", .color_pointer = &color),
              "a color put back is no longer set");

    EMBED_CALL(cli_themes_at_icon.icon_set, CliThemesAtIconCfg, .themes = &s_themes, .at = 2u, .pattern = "*.h",
               .mark = "H", .color = "#ff0000");
    cli_check(theme_at(&s_themes, 2u)->icons == 3u, "an icon of a new pattern is added");
    EMBED_CALL(cli_themes_at_icon.icon_set, CliThemesAtIconCfg, .themes = &s_themes, .at = 2u, .pattern = "*.c",
               .mark = "CC", .color = "");
    cli_check(
        (theme_at(&s_themes, 2u)->icons == 3u) &&
            cellul.eq(&(CatenaFinitaCfg){.src = theme_at(&s_themes, 2u)->icon[0].mark, .other = "CC", .cap = 8ULL}),
        "an icon of a pattern set again takes its place");
    const CliThemeIcon *icon = EMBED_CALL(cli_theme_name.icon_match, CliThemeNameCfg,
                                          .theme_read = theme_at(&s_themes, 2u), .name = "window.H", .length = 8ULL);
    cli_check((icon != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = icon->mark, .other = "H", .cap = 8ULL}),
              "a pattern covers a name without case");
    icon = EMBED_CALL(cli_theme_name.icon_match, CliThemeNameCfg, .theme_read = theme_at(&s_themes, 2u),
                      .name = "makefile", .length = 8ULL);
    cli_check((icon != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = icon->mark, .other = "mk", .cap = 8ULL}),
              "a star at the end covers the rest of the name");
    icon = EMBED_CALL(cli_theme_name.icon_match, CliThemeNameCfg, .theme_read = theme_at(&s_themes, 2u), .name = "a.cc",
                      .length = 4ULL);
    cli_check(icon == EMBED_NULL, "a name no pattern covers has no icon");
    EMBED_CALL(cli_themes_at_icon.icon_remove, CliThemesAtIconCfg, .themes = &s_themes, .at = 2u, .pattern = "*.c");
    cli_check((theme_at(&s_themes, 2u)->icons == 2u) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = theme_at(&s_themes, 2u)->icon[0].pattern, .other = "Make*", .cap = 8ULL}),
              "an icon taken off closes the gap");
    EMBED_CALL(cli_themes_at_image.image_set, CliThemesAtImageCfg, .themes = &s_themes, .at = 2u,
               .image = "pictures/sky.png", .share = 35u);
    cli_check(cellul.eq(&(CatenaFinitaCfg){
                  .src = theme_at(&s_themes, 2u)->image, .other = "pictures/sky.png", .cap = CLI_THEME_IMAGE}) &&
                  (theme_at(&s_themes, 2u)->image_share == 35u),
              "a theme's image is set with its share");

    out = (VerbaLinea){text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(cli_theme_out.text, CliThemeOutCfg, .theme_read = theme_at(&s_themes, 2u), .out = &out);
    const unsigned long long shared = mmgr_line_finish(&out);
    cli_check((shared != 0ULL) && (text[0] == '{') && (text[shared - 1ULL] == '\n') &&
                  cellul.has(&(CatenaFinitaCfg){
                      .src = text, .other = "\n  \"name\": \"Dusk\",", .cap = EMBED_SIZEOF(text), .other_cap = 19u}),
              "a theme shared is pretty text, one member a line");
    CliTheme read;
    cli_check(EMBED_CALL(cli_theme_text_table.read, CliThemeTextCfg, .text = text, .size = shared, .theme_out = &read,
                         .owner = g_view_owner) &&
                  (read.colors == 2u) && (read.icons == 2u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = read.name, .other = "Dusk", .cap = EMBED_SIZEOF(read.name)}),
              "the text shared reads back as the theme");
    cli_check(cellul.has(&(CatenaFinitaCfg){
                  .src = text, .other = "\n  \"image_share\": 35\n", .cap = EMBED_SIZEOF(text), .other_cap = 22u}) &&
                  (read.image_share == 35u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = read.image, .other = "pictures/sky.png", .cap = CLI_THEME_IMAGE}),
              "the image and its share are shared, and read back");
    static const char s_glow[] =
        "{\"name\":\"Glow\",\"base\":\"dark\",\"colors\":{},\"image\":\"a.png\",\"image_share\":250}";
    cli_check(EMBED_CALL(cli_theme_text_table.read, CliThemeTextCfg, .text = s_glow,
                         .size = EMBED_SIZEOF(s_glow) - 1ULL, .theme_out = &read, .owner = g_view_owner) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = read.image, .other = "a.png", .cap = CLI_THEME_IMAGE}) &&
                  (read.image_share == CLI_THEME_IMAGE_SHARE),
              "a share past its max reads as the default");
    EMBED_CALL(cli_themes_at_image.image_set, CliThemesAtImageCfg, .themes = &s_themes, .at = 2u, .image = "",
               .share = 300u);
    cli_check((theme_at(&s_themes, 2u)->image[0] == '\0') &&
                  (theme_at(&s_themes, 2u)->image_share == CLI_THEME_IMAGE_SHARE_MAX),
              "an image taken off leaves none, and a share set past its max is the max");
    static const char s_light[] = "{\"name\":\"Noon\",\"base\":\"light\",\"colors\":{}}";
    cli_check(!EMBED_CALL(cli_theme_text_table.read, CliThemeTextCfg, .text = s_light,
                          .size = EMBED_SIZEOF(s_light) - 1ULL, .theme_out = &read, .owner = g_view_owner),
              "a theme of another scheme does not read");
    static const char s_words[] = "some words";
    cli_check(!EMBED_CALL(cli_theme_text_table.read, CliThemeTextCfg, .text = s_words,
                          .size = EMBED_SIZEOF(s_words) - 1ULL, .theme_out = &read, .owner = g_view_owner),
              "text that is no JSON does not read");

    EMBED_CALL(cli_themes_at.remove, CliThemesAtCfg, .themes = &s_themes, .at = 0u);
    cli_check((s_themes.count == 2u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = theme_at(&s_themes, 0u)->name, .other = "Day", .cap = 8ULL}) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = theme_at(&s_themes, 1u)->name, .other = "Dusk", .cap = 8ULL}),
              "a theme taken out closes the gap");
    EMBED_CALL(cli_themes_owner.free, CliThemesOwnerCfg, .themes = &s_themes);
    EMBED_CALL(cli_themes_owner.free, CliThemesOwnerCfg, .themes = &s_again);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
