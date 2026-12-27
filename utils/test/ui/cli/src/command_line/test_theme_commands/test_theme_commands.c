// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_theme_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/theme_commands.c
//
// The clipboard, the PNG reader and the folder of the settings are stand-ins. The settings go into a folder of the
// test, and no case writes the settings of the reader
#include "includes/base/system_calls/system_calls.h"
#include "includes/formats/png/png.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/command_line/saved_setting.h"
#include "includes/program/machine/settings.h"
#include "includes/text/messages/messages.h"
#include "includes/text/reply.h"
#include "includes/window/palette.h"
#include "ui/cli/src/command_line/theme_commands.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_home[PATH_MAX_LEN];
static char s_notice[ERR_MSG_MAX_LEN];
static char s_asked[64];
static char s_clipboard[8192];
// the answer of the PNG reader, and whether the file of an image is there
static unsigned int s_png;
static int s_file;

static void text_kept(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, (embed_word)capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static void notice_given(const NoticesCfg *args)
{
    text_kept(s_notice, EMBED_SIZEOF(s_notice), args->text);
}

static int ask_given(const CliViewCommandsCfg *args)
{
    text_kept(s_asked, EMBED_SIZEOF(s_asked), args->name);
    return 0;
}

static void setting_given(const SavedSettingCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(state_value_save(&(StateValueCfg){
                                 .folder = s_home, .key = args->key, .value = args->value, .err_msg = &err_msg}),
                             args->key);
}

static int home_given(const FolderCtx *args)
{
    text_kept(args->folder_out, PATH_MAX_LEN, s_home);
    return 1;
}

static int clipboard_written(const SizeTextCtx *args)
{
    text_kept(s_clipboard, EMBED_SIZEOF(s_clipboard), args->text);
    return 1;
}

static int clipboard_read(const Ctx *args)
{
    mmgr_line_put(args->text_verba_linea_pointer, s_clipboard);
    return 1;
}

// the text of user.css as a read gives it, and the file that a command opened last
static char s_css[1u << 14u];
static char s_opened[PATH_MAX_LEN];

static int own_opened(const char *path)
{
    text_kept(s_opened, EMBED_SIZEOF(s_opened), path);
    return 1;
}

static int file_given(const ReplyPathCfg *args)
{
    if (cellul.has(&(CatenaFinitaCfg){
            .src = args->path, .other = "/user.css", .cap = PATH_MAX_LEN, .other_cap = EMBED_SIZEOF("/user.css")}))
    {
        args->reply_out->text = s_css;
        return platform_file_read(args->path, s_css, EMBED_SIZEOF(s_css), &args->reply_out->size);
    }
    args->reply_out->text = "png";
    args->reply_out->size = 3ULL;
    return s_file;
}

static void file_ended(const ReplyPathCfg *args)
{
    args->reply_out->text = EMBED_NULL;
}

static unsigned int png_given(const PngCfg *args)
{
    (void)args;
    return s_png;
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given};
static const struct
{
    void (*save)(const SavedSettingCfg *args);
} s_test_settings = {setting_given};
static const struct
{
    int (*home_folder)(const FolderCtx *args);
} s_test_folder = {home_given};
static const struct
{
    int (*read)(const ReplyPathCfg *args);
    void (*let_go)(const ReplyPathCfg *args);
} s_test_reply = {file_given, file_ended};
static const PngNs s_test_png = {.read = png_given};

#define notice_post notice_given
#define cli_view_commands s_test_view
#define saved_setting s_test_settings
#define folder_internal s_test_folder
#define command_line_clipboard_text_write clipboard_written
#define command_line_clipboard_text_read clipboard_read
#define reply_path s_test_reply
#define formats_png s_test_png
#define cli_view_opens_own own_opened
#include "ui/cli/src/command_line/theme_commands.c"
#undef notice_post
#undef cli_view_commands
#undef saved_setting
#undef folder_internal
#undef command_line_clipboard_text_write
#undef command_line_clipboard_text_read
#undef reply_path
#undef formats_png
#undef cli_view_opens_own

// ---- the fixture ----

static PaletteOwn s_own;

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("build/theme_home", s_home);
    s_notice[0] = '\0';
    s_asked[0] = '\0';
    s_clipboard[0] = '\0';
    s_png = PNG_READ;
    s_file = 1;
    cli_theme_commands_open();
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &s_own, .scheme = SCHEME_DARK);
    cli_theme_commands_palette(&s_own.colors);
}

void tearDown(void)
{
    cli_theme_commands_close();
}

// the command `name` run with the words `first` and `second`, each EMBED_NULL for none. What the command gave, -1 where
// the module has no command of the name
static int ran(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    int answer = -1;
    const unsigned int count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u);
    (void)cli_theme_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = s_home, .ran_out = &answer});
    return answer;
}

// the setting `key` of the test holds `wanted`
static void saved(const char *key, const char *wanted)
{
    char text[NAME_MAX_LEN];
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_home, .owner = g_view_owner});
    const char *const value = state_entry_value(
        &(StateEntryCfg){.entries = &entries, .key = key, .out = text, .capacity = EMBED_SIZEOF(text)});
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    TEST_ASSERT_NOT_NULL_MESSAGE(value, key);
    TEST_ASSERT_EQUAL_STRING(wanted, text);
}

// the theme that shows has the name `name`
static void shows(const char *name)
{
    const CliTheme *const theme = cli_theme_commands_displayed();
    TEST_ASSERT_NOT_NULL_MESSAGE(theme, name);
    TEST_ASSERT_EQUAL_STRING(name, theme->name);
}

// ---- the themes ----

void test_a_new_theme_shows_and_its_name_is_in_the_setting(void)
{
    TEST_ASSERT_NULL(cli_theme_commands_displayed());
    TEST_ASSERT_EQUAL_INT(1, ran("theme-new", EMBED_NULL, EMBED_NULL));
    shows("Dark 2");
    saved("theme.dark", "Dark 2");
    TEST_ASSERT_TRUE(cli_theme_commands_wish_taken().palette);
    TEST_ASSERT_FALSE(cli_theme_commands_wish_taken().palette);
    TEST_ASSERT_EQUAL_INT(1, ran("theme-rename", "Night", EMBED_NULL));
    shows("Night");
    saved("theme.dark", "Night");
    TEST_ASSERT_EQUAL_INT(1, ran("theme-choose", "Dark", EMBED_NULL));
    TEST_ASSERT_NULL(cli_theme_commands_displayed());
    TEST_ASSERT_EQUAL_INT(1, ran("theme-choose", "Night", EMBED_NULL));
    shows("Night");
    TEST_ASSERT_EQUAL_INT(0, ran("theme-choose", "Nowhere", EMBED_NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    TEST_ASSERT_EQUAL_INT(0, ran("theme-choose", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("theme-choose", s_asked);
    TEST_ASSERT_EQUAL_INT(1, ran("theme-delete", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_NULL(cli_theme_commands_displayed());
    TEST_ASSERT_EQUAL_UINT(0u, cli_theme_commands_state()->themes.count);
    saved("theme.dark", "Dark");
}

void test_a_change_of_the_scheme_alone_is_a_refusal(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("theme-delete", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    TEST_ASSERT_EQUAL_INT(0, ran("theme-rename", "Night", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("theme-image-share", "40", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("theme-image-remove", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("theme-icon-remove", "*.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(-1, ran("no-such-command", EMBED_NULL, EMBED_NULL));
}

void test_the_themes_read_back_from_the_settings(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("theme-new", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-rename", "Night", EMBED_NULL));
    cli_theme_commands_close();
    cli_theme_commands_open();
    TEST_ASSERT_NULL(cli_theme_commands_displayed());
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_home, .owner = g_view_owner});
    cli_theme_commands_read(&entries);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    shows("Night");
}

void test_the_themes_are_full_at_their_bound(void)
{
    for (unsigned int at = 0u; at < CLI_THEMES_MAX; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, ran("theme-new", EMBED_NULL, EMBED_NULL));
    }
    TEST_ASSERT_EQUAL_INT(0, ran("theme-new", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("themes.full"), s_notice);
}

// ---- the parts of a theme ----

void test_a_color_goes_into_the_theme_or_into_its_setting(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("theme-color", "no-such-color", "#102030"));
    TEST_ASSERT_EQUAL_INT(0, ran("theme-color", "accent", "no-color"));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-color", "accent", "#102030"));
    saved("color.accent", "#102030");
    TEST_ASSERT_EQUAL_INT(0, cli_theme_commands_colored("accent", FORMATS_RGB(1u, 2u, 3u)));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-new", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-color", "accent", "#112233"));
    TEST_ASSERT_EQUAL_UINT(1u, cli_theme_commands_displayed()->colors);
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(0x11u, 0x22u, 0x33u), cli_theme_commands_displayed()->color[0].color);
    TEST_ASSERT_EQUAL_INT(1, cli_theme_commands_colored("accent", FORMATS_RGB(1u, 2u, 3u)));
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(1u, 2u, 3u), cli_theme_commands_displayed()->color[0].color);
    (void)cli_theme_commands_wish_taken();
    // no value gives the color of the scheme back
    TEST_ASSERT_EQUAL_INT(1, ran("theme-color", "accent", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, cli_theme_commands_displayed()->colors);
    TEST_ASSERT_EQUAL_STRING("accent", cli_theme_commands_wish_taken().color);
}

void test_an_icon_goes_into_a_theme_and_out(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("theme-icon", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("themes.icon-pattern-needed"), s_notice);
    // the scheme alone takes no icon, and a theme of the reader comes for it
    TEST_ASSERT_EQUAL_INT(1, ran("theme-icon", "*.txt", "Tx"));
    shows("Dark 2");
    TEST_ASSERT_EQUAL_UINT(1u, cli_theme_commands_displayed()->icons);
    TEST_ASSERT_EQUAL_INT(1, ran("theme-icon-remove", "*.txt", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, cli_theme_commands_displayed()->icons);
}

void test_an_image_reads_before_the_theme_takes_it(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("theme-image", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("theme-image", s_asked);
    s_png = PNG_UNREAD;
    TEST_ASSERT_EQUAL_INT(0, ran("theme-image", "not.png", EMBED_NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    s_png = PNG_READ;
    s_file = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("theme-image", "gone.png", EMBED_NULL));
    // a file that does not read leaves no theme
    TEST_ASSERT_EQUAL_UINT(0u, cli_theme_commands_state()->themes.count);
    s_file = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("theme-image", "my", "red.png"));
    CLI_TEST_ASSERT_CONTAINS("my red.png", cli_theme_commands_displayed()->image);
    TEST_ASSERT_EQUAL_UINT(CLI_THEME_IMAGE_SHARE, cli_theme_commands_displayed()->image_share);
    TEST_ASSERT_EQUAL_INT(1, ran("theme-image-share", "40%", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(40u, cli_theme_commands_displayed()->image_share);
    TEST_ASSERT_EQUAL_INT(0, ran("theme-image-share", "101", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("theme-image-share", "most", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("theme-image-share", s_asked);
    // another image keeps the share
    TEST_ASSERT_EQUAL_INT(1, ran("theme-image", "blue.png", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(40u, cli_theme_commands_displayed()->image_share);
    TEST_ASSERT_EQUAL_INT(1, ran("theme-image-remove", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", cli_theme_commands_displayed()->image);
}

void test_a_theme_goes_to_the_clipboard_and_comes_back(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("theme-import", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("themes.clipboard-no-theme"), s_notice);
    TEST_ASSERT_EQUAL_INT(1, ran("theme-export", EMBED_NULL, EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS("\"Dark\"", s_clipboard);
    TEST_ASSERT_EQUAL_INT(1, ran("theme-icon", "*.txt", "Tx"));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-color", "accent", "#112233"));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-rename", "Night", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-export", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-import", EMBED_NULL, EMBED_NULL));
    shows("Night 2");
    TEST_ASSERT_EQUAL_UINT(1u, cli_theme_commands_displayed()->icons);
    TEST_ASSERT_EQUAL_UINT(1u, cli_theme_commands_displayed()->colors);
}

void test_the_window_colors_go_to_user_css_and_come_back(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "user.css", .joined = path);
    // no file is there yet
    TEST_ASSERT_EQUAL_INT(0, ran("user-css-import", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    TEST_ASSERT_EQUAL_INT(1, ran("theme-icon", "*.txt", "Tx"));
    TEST_ASSERT_EQUAL_INT(1, ran("theme-rename", "Night", EMBED_NULL));
    s_own.colors.signal = FORMATS_RGB(0x11u, 0x22u, 0x33u);
    TEST_ASSERT_EQUAL_INT(1, ran("user-css-export", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(path, s_opened);
    TEST_ASSERT_EQUAL_INT(1, ran("user-css-import", EMBED_NULL, EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS("--accent: #112233;", s_css);
    shows("Night 2");
    saved("theme.dark", "Night 2");
    // the colors of the window came, and the icon of the theme did not
    const CliTheme *const theme = cli_theme_commands_displayed();
    TEST_ASSERT_EQUAL_UINT(EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &s_own.colors),
                           theme->colors);
    TEST_ASSERT_EQUAL_UINT(0u, theme->icons);
    Color color = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_themes_at_color.color_get, CliThemesAtColorCfg, .themes = &s_themes.themes,
                                .at = s_themes.chosen, .name = "accent", .color_pointer = &color));
    TEST_ASSERT_EQUAL_HEX32(FORMATS_RGB(0x11u, 0x22u, 0x33u), color);
}

void test_a_user_css_that_does_not_read_adds_no_theme(void)
{
    cli_unity_file(s_home, "user.css", ":root { --accent: papaya; }");
    TEST_ASSERT_EQUAL_INT(0, ran("user-css-import", EMBED_NULL, EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS("papaya", s_notice);
    cli_unity_file(s_home, "user.css", "body { color: red; }");
    TEST_ASSERT_EQUAL_INT(0, ran("user-css-import", EMBED_NULL, EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS("user.css", s_notice);
    TEST_ASSERT_EQUAL_UINT(0u, cli_theme_commands_state()->themes.count);
}

// ---- the scheme ----

void test_the_scheme_turns_and_each_scheme_has_its_theme(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("theme-new", EMBED_NULL, EMBED_NULL));
    (void)cli_theme_commands_wish_taken();
    TEST_ASSERT_EQUAL_INT(1, ran("toggle-light-dark-themes", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(SCHEME_LIGHT, cli_theme_commands_scheme());
    TEST_ASSERT_EQUAL_STRING("theme.light", cli_theme_commands_key());
    TEST_ASSERT_TRUE(cli_theme_commands_wish_taken().scheme);
    TEST_ASSERT_NULL(cli_theme_commands_displayed());
    saved("toggle-light-dark-themes", "light");
    saved("auto-detect-color-scheme", "false");
    TEST_ASSERT_EQUAL_INT(1, ran("toggle-light-dark-themes", "dark", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(SCHEME_DARK, cli_theme_commands_scheme());
    shows("Dark 2");
    TEST_ASSERT_EQUAL_INT(0, ran("toggle-light-dark-themes", "grey", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("toggle-light-dark-themes", s_asked);
    TEST_ASSERT_EQUAL_UINT(SCHEME_DARK, cli_theme_commands_scheme());
}

void test_the_scheme_of_the_system_shows_only_while_the_window_follows_it(void)
{
    TEST_ASSERT_EQUAL_INT(0, cli_theme_commands_system(1));
    TEST_ASSERT_EQUAL_UINT(SCHEME_DARK, cli_theme_commands_scheme());
    TEST_ASSERT_EQUAL_INT(1, cli_theme_commands_setting("auto-detect-color-scheme", "true"));
    TEST_ASSERT_EQUAL_UINT(SCHEME_LIGHT, cli_theme_commands_scheme());
    TEST_ASSERT_EQUAL_INT(0, cli_theme_commands_system(1));
    TEST_ASSERT_EQUAL_INT(1, cli_theme_commands_system(0));
    TEST_ASSERT_EQUAL_UINT(SCHEME_DARK, cli_theme_commands_scheme());
    TEST_ASSERT_TRUE(cli_theme_commands_wish_taken().scheme);
    TEST_ASSERT_EQUAL_INT(1, cli_theme_commands_setting("toggle-light-dark-themes", "light"));
    TEST_ASSERT_EQUAL_INT(0, cli_theme_commands_setting("zoom", "2"));
    cli_theme_commands_begin();
    TEST_ASSERT_EQUAL_UINT(SCHEME_DARK, cli_theme_commands_scheme());
    // a scheme that the reader names takes the place of the one of the system
    TEST_ASSERT_EQUAL_INT(1, cli_theme_commands_setting("auto-detect-color-scheme", "true"));
    TEST_ASSERT_EQUAL_INT(1, ran("toggle-light-dark-themes", "dark", EMBED_NULL));
    TEST_ASSERT_FALSE(cli_theme_commands_state()->follows);
}
