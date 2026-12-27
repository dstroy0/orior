// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// theme_commands.c: the commands of the reader's themes and of the scheme, each a row of one table with its function.
// Each change goes into the settings here, and the window then makes its palette again
#include "theme_commands.h"

#include "../../../../includes/program/command_line/saved_setting.h"
#include "save_commands.h"
#include "theme_css.h"
#include "view_opens.h"
#include "view_switches.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/formats/png/png.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/reply.h"
#include "../../../../includes/text/text.h"

// the setting of the themes, the bytes that they write to at most, and the bytes of one theme as text
#define THEME_LIST_KEY "themes"
#define THEME_LIST_TEXT (1ULL << 19u)
#define THEME_TEXT (1ULL << 16u)
// the start of the setting of one color, and the bytes of the name of a color and of its value
#define THEME_COLOR_KEY "color."
#define THEME_WORD 64u
// the file of the window colors in the own folder of orior, and the ending of the file that a write makes beside it
#define THEME_CSS_FILE "/user.css"
#define THEME_CSS_SAVING ".saving"

static CliThemeState s_themes = {.scheme = SCHEME_DARK};
static CliThemeWish s_wish;
static const Palette *s_palette;

static int theme_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the message `id` as the notice of a refusal. Always 0
static int theme_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the message `id` with `value` for its name `key` as the notice of a refusal. Always 0
static int theme_refused_name(const char *id, const char *key, const char *value)
{
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){key},
                                           .values = (const char *const[]){value},
                                           .count = 1u});
    notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : value, .failed = 1});
    return 0;
}

// the words of the command with a space between them, into `out` of `capacity` bytes, empty where they do not fit
static void theme_words(const CliViewCommandsCfg *args, char *out, unsigned long long capacity)
{
    VerbaLinea line = {out, capacity, 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        out[0] = '\0';
    }
}

// ---- the state ----

unsigned int cli_theme_commands_scheme(void)
{
    const int light = s_themes.follows ? s_themes.system_light : (s_themes.scheme == SCHEME_LIGHT);
    return light ? SCHEME_LIGHT : SCHEME_DARK;
}

const char *cli_theme_commands_key(void)
{
    return (cli_theme_commands_scheme() == SCHEME_LIGHT) ? CLI_THEME_LIGHT_KEY : CLI_THEME_DARK_KEY;
}

const CliThemeState *cli_theme_commands_state(void)
{
    return &s_themes;
}

const CliTheme *cli_theme_commands_displayed(void)
{
    return ((s_themes.themes.cell != EMBED_NULL) && (s_themes.chosen < s_themes.themes.count)) ? &s_themes.displayed
                                                                                               : EMBED_NULL;
}

CliThemeWish cli_theme_commands_wish_taken(void)
{
    const CliThemeWish wish = s_wish;
    s_wish = (CliThemeWish){0};
    return wish;
}

void cli_theme_commands_palette(const Palette *palette)
{
    s_palette = palette;
}

void cli_theme_commands_open(void)
{
    s_themes = (CliThemeState){.scheme = SCHEME_DARK};
    s_wish = (CliThemeWish){0};
    // the cell lasts as long as the window, and no other part holds that life
    (void)EMBED_CALL(cli_themes_owner.init, CliThemesOwnerCfg, .themes = &s_themes.themes, .owner = g_view_owner);
}

void cli_theme_commands_close(void)
{
    EMBED_CALL(cli_themes_owner.free, CliThemesOwnerCfg, .themes = &s_themes.themes);
    s_palette = EMBED_NULL;
}

void cli_theme_commands_begin(void)
{
    s_themes.scheme = SCHEME_DARK;
    s_themes.follows = 0;
}

int cli_theme_commands_setting(const char *key, const char *value)
{
    if (theme_is(key, CLI_THEME_SCHEME_KEY))
    {
        s_themes.scheme = theme_is(value, "light") ? SCHEME_LIGHT : SCHEME_DARK;
        return 1;
    }
    if (theme_is(key, CLI_THEME_SCHEME_SYSTEM_KEY))
    {
        s_themes.follows = theme_is(value, "true");
        return 1;
    }
    return 0;
}

// the record of the theme that shows read again, and the palette of the window wished for
static void theme_changed(void)
{
    if (s_themes.chosen < s_themes.themes.count)
    {
        (void)EMBED_CALL(cli_themes_at.get, CliThemesAtCfg, .themes = &s_themes.themes, .at = s_themes.chosen,
                         .theme_out = &s_themes.displayed);
    }
    s_wish.palette = 1;
}

// the theme that the settings `entries` name for the scheme that shows, or the colors of the scheme alone
static void theme_named(const StateEntries *entries)
{
    char text[NAME_MAX_LEN];
    const char *const name = state_entry_value(&(StateEntryCfg){
        .entries = entries, .key = cli_theme_commands_key(), .out = text, .capacity = EMBED_SIZEOF(text)});
    s_themes.chosen = (name != EMBED_NULL) ? EMBED_CALL(cli_themes_name.find, CliThemesNameCfg,
                                                        .themes_read = &s_themes.themes, .name = name)
                                           : s_themes.themes.count;
    theme_changed();
}

void cli_theme_commands_read(const StateEntries *entries)
{
    if (s_themes.themes.cell == EMBED_NULL)
    {
        s_wish.palette = 1;
        return;
    }
    // the text of the themes is in a cell of this call
    const unsigned long long size = state_entry_size(&(StateEntryCfg){.entries = entries, .key = THEME_LIST_KEY});
    char *const cell = ((size != STATE_NONE) && (size < THEME_LIST_TEXT))
                           ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_view_owner)
                           : EMBED_NULL;
    const char *const text = (cell != EMBED_NULL)
                                 ? state_entry_value(&(StateEntryCfg){
                                       .entries = entries, .key = THEME_LIST_KEY, .out = cell, .capacity = size + 1ULL})
                                 : EMBED_NULL;
    EMBED_CALL(cli_themes_text_table.read, CliThemesTextCfg, .themes = &s_themes.themes, .text = text,
               .size = (text != EMBED_NULL) ? size : 0ULL, .owner = g_view_owner);
    g_platform_guard->buf_release(cell, g_view_owner);
    theme_named(entries);
}

void cli_theme_commands_followed(void)
{
    // the settings of the reader are in a cell of this call
    StateEntries entries = {EMBED_NULL, g_view_owner, 0u};
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    }
    theme_named(&entries);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    s_wish.scheme = 1;
}

int cli_theme_commands_system(int light)
{
    const int changed = (s_themes.system_light != 0) != (light != 0);
    s_themes.system_light = light != 0;
    if (!changed || !s_themes.follows)
    {
        return 0;
    }
    cli_theme_commands_followed();
    return 1;
}

// ---- the changes ----

// the themes written into the settings, and the theme that shows read again
static void theme_saved(void)
{
    PlatformText out;
    platform_text_begun(&out, THEME_LIST_TEXT, platform_place_g_view_owner, PLATFORM_TIER_TEMPORARY);
    if (out.cell != EMBED_NULL)
    {
        EMBED_CALL(cli_themes_out.text, CliThemesOutCfg, .themes_read = &s_themes.themes, .out = &out.line);
        if (mmgr_line_finish(&out.line) != 0ULL)
        {
            EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = THEME_LIST_KEY, .value = out.cell);
        }
        platform_text_ended(&out);
    }
    theme_changed();
}

// the theme `at` shown, the count of the themes for the colors of the scheme alone, with its name in the setting
static void theme_shown(unsigned int at)
{
    s_themes.chosen = (at < s_themes.themes.count) ? at : s_themes.themes.count;
    theme_changed();
    const CliTheme *const theme = cli_theme_commands_displayed();
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = cli_theme_commands_key(),
               .value = (theme != EMBED_NULL) ? theme->name : CLI_THEME_BASE_NAME);
}

// A theme with a free name near `wanted`, from the theme `from`, the count of the themes for none. Its place, or the
// count of the themes with a notice where they are full
static unsigned int theme_added(const char *wanted, unsigned int from)
{
    char name[CLI_THEME_NAME];
    EMBED_CALL(cli_themes_name.free_name, CliThemesNameCfg, .themes_read = &s_themes.themes, .name = wanted,
               .name_out = name);
    const unsigned int at =
        EMBED_CALL(cli_themes_at_name.add, CliThemesAtNameCfg, .themes = &s_themes.themes, .from = from, .name = name);
    if (at >= s_themes.themes.count)
    {
        (void)theme_refused("themes.full");
    }
    return at;
}

// The place of the theme that a command changes. That is the theme that shows, or a new one where the scheme shows
// alone. The count of the themes where they are full
static unsigned int theme_own(void)
{
    if (s_themes.chosen < s_themes.themes.count)
    {
        return s_themes.chosen;
    }
    const unsigned int at = theme_added(CLI_THEME_BASE_NAME " 2", s_themes.themes.count);
    if (at < s_themes.themes.count)
    {
        theme_shown(at);
    }
    return at;
}

int cli_theme_commands_colored(const char *name, Color color)
{
    if (cli_theme_commands_displayed() == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_themes_at_color.color_set, CliThemesAtColorCfg, .themes = &s_themes.themes, .at = s_themes.chosen,
               .name = name, .color = color, .on = 1);
    theme_saved();
    return 1;
}

// the count of the colors of the palette, 0 while the window has none
static unsigned int theme_colors(void)
{
    return (s_palette != EMBED_NULL) ? EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = s_palette)
                                     : 0u;
}

// the place of the color `name` in the palette, or the count of its colors where it has no such color
unsigned int cli_theme_commands_place(const char *name)
{
    const unsigned int colors = theme_colors();
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char named[THEME_WORD];
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = s_palette, .at = at, .name = named,
                   .size = EMBED_SIZEOF(named));
        if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = name, .cap = EMBED_SIZEOF(named)}))
        {
            return at;
        }
    }
    return colors;
}

int cli_theme_image_read(const CliThemeImageCfg *args)
{
    Reply mapped = {EMBED_NULL, 0ULL};
    if (!EMBED_CALL(reply_path.read, ReplyPathCfg, .path = args->path, .reply_out = &mapped))
    {
        return theme_refused_name("command-line-files.cannot-read", "file", args->path);
    }
    // the bytes of a file are the bytes of the PNG
    const unsigned int answer = EMBED_CALL(
        formats_png.read, PngCfg, .bytes = (const unsigned char *)(const void *)mapped.text, .size = mapped.size,
        .raster = args->raster, .capacity = (unsigned long long)args->width_max * args->height_max,
        .width_max = args->width_max, .height_max = args->height_max, .owner = g_view_owner);
    EMBED_CALL(reply_path.let_go, ReplyPathCfg, .path = args->path, .reply_out = &mapped);
    if (answer == PNG_READ)
    {
        return 1;
    }
    // the message of each refusal and the name of its value, in the order of the answers
    static const char *const s_ids[3] = {"command-line-files.cannot-read", "archive.larger-than-impero-supports",
                                         "archive-path.not-enough-memory"};
    static const char *const s_keys[3] = {"file", "name", "what"};
    _Static_assert((PNG_LARGE == PNG_UNREAD + 1u) && (PNG_NO_CELL == PNG_UNREAD + 2u),
                   "the refusals of a PNG read follow each other from PNG_UNREAD");
    return theme_refused_name(s_ids[answer - PNG_UNREAD], s_keys[answer - PNG_UNREAD], args->path);
}

// ---- the commands ----

static int theme_choose(const CliViewCommandsCfg *args)
{
    char name[CLI_THEME_NAME];
    theme_words(args, name, EMBED_SIZEOF(name));
    const int base = theme_is(name, CLI_THEME_BASE_NAME) || theme_is(name, "dark");
    const unsigned int at =
        base ? s_themes.themes.count
             : EMBED_CALL(cli_themes_name.find, CliThemesNameCfg, .themes_read = &s_themes.themes, .name = name);
    if (!base && (at == s_themes.themes.count))
    {
        return theme_refused_name("window-themes.no-theme-named", "name", (name[0] != '\0') ? name : args->words[0]);
    }
    theme_shown(at);
    return 1;
}

// a theme from the one that shows, or from the colors of the scheme, with the number 2 after its name
static int theme_new(const CliViewCommandsCfg *args)
{
    (void)args;
    const CliTheme *const theme = cli_theme_commands_displayed();
    char wanted[CLI_THEME_NAME];
    VerbaLinea line = {wanted, EMBED_SIZEOF(wanted), 0ULL};
    mmgr_line_put(&line, (theme != EMBED_NULL) ? theme->name : CLI_THEME_BASE_NAME);
    mmgr_line_put(&line, " 2");
    (void)mmgr_line_finish(&line);
    const unsigned int at = theme_added(wanted, s_themes.chosen);
    if (at >= s_themes.themes.count)
    {
        return 0;
    }
    theme_saved();
    theme_shown(at);
    return 1;
}

// the parts of the theme `read` put into the theme `at`, without the colors that the palette does not name
static void theme_filled(unsigned int at, const CliTheme *read)
{
    const unsigned int colors = theme_colors();
    for (unsigned int each = 0u; each < read->colors; each += 1u)
    {
        if (cli_theme_commands_place(read->color[each].name) < colors)
        {
            EMBED_CALL(cli_themes_at_color.color_set, CliThemesAtColorCfg, .themes = &s_themes.themes, .at = at,
                       .name = read->color[each].name, .color = read->color[each].color, .on = 1);
        }
    }
    for (unsigned int each = 0u; each < read->icons; each += 1u)
    {
        EMBED_CALL(cli_themes_at_icon.icon_set, CliThemesAtIconCfg, .themes = &s_themes.themes, .at = at,
                   .pattern = read->icon[each].pattern, .mark = read->icon[each].mark, .color = read->icon[each].color);
    }
    if (read->image[0] != '\0')
    {
        EMBED_CALL(cli_themes_at_image.image_set, CliThemesAtImageCfg, .themes = &s_themes.themes, .at = at,
                   .image = read->image, .share = read->image_share);
    }
}

// the theme `read` added under a free name and shown. 1, or 0 with a notice where the themes are full
static int theme_taken(const CliTheme *read)
{
    const unsigned int at = theme_added(read->name, s_themes.themes.count);
    if (at >= s_themes.themes.count)
    {
        return 0;
    }
    theme_filled(at, read);
    theme_saved();
    theme_shown(at);
    return 1;
}

// a theme from the text on the clipboard. The text and its record are in one cell of this call
static int theme_import(const CliViewCommandsCfg *args)
{
    (void)args;
    char *const cell = g_platform_guard->temporary_buf_alloc(THEME_TEXT + EMBED_SIZEOF(CliTheme), g_view_owner);
    if (cell == EMBED_NULL)
    {
        return theme_refused_name("archive-path.not-enough-memory", "what", args->name);
    }
    // the text is a whole number of the alignment of a record, and thus the cell past it holds one
    CliTheme *const read = (CliTheme *)(void *)(cell + THEME_TEXT);
    VerbaLinea text = mmgr_line_over(cell, THEME_TEXT);
    (void)command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &text});
    const unsigned long long length = mmgr_line_finish(&text);
    int taken = EMBED_CALL(cli_theme_text_table.read, CliThemeTextCfg, .text = cell, .size = length, .theme_out = read,
                           .owner = g_view_owner);
    if (!taken)
    {
        (void)theme_refused("themes.clipboard-no-theme");
    }
    else
    {
        taken = theme_taken(read);
    }
    g_platform_guard->buf_release(cell, g_view_owner);
    return taken;
}

// the theme that shows, or one with no part for the scheme alone, as text on the clipboard
static int theme_export(const CliViewCommandsCfg *args)
{
    char *const cell = g_platform_guard->temporary_buf_alloc(THEME_TEXT + EMBED_SIZEOF(CliTheme), g_view_owner);
    if (cell == EMBED_NULL)
    {
        return theme_refused_name("archive-path.not-enough-memory", "what", args->name);
    }
    const CliTheme *theme = cli_theme_commands_displayed();
    if (theme == EMBED_NULL)
    {
        CliTheme *const base = (CliTheme *)(void *)(cell + THEME_TEXT);
        memor.set(&(MemoriaCfg){.dst = base, .val = 0, .bytes = EMBED_SIZEOF(*base)});
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = base->name, .src = CLI_THEME_BASE_NAME, .cap = EMBED_SIZEOF(base->name)});
        theme = base;
    }
    VerbaLinea text = mmgr_line_over(cell, THEME_TEXT);
    EMBED_CALL(cli_theme_out.text, CliThemeOutCfg, .theme_read = theme, .out = &text);
    const unsigned long long length = mmgr_line_finish(&text);
    if (length != 0ULL)
    {
        (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = length, .text = cell});
    }
    g_platform_guard->buf_release(cell, g_view_owner);
    return length != 0ULL;
}

// the path of user.css into `path`, sized PATH_MAX_LEN, with its folder made. 1, or 0 with a notice
static int theme_css_path(char *path)
{
    char folder[PATH_MAX_LEN];
    VerbaLinea line = {path, PATH_MAX_LEN, 0ULL};
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        mmgr_line_put(&line, folder);
        mmgr_line_put(&line, THEME_CSS_FILE);
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return theme_refused("command-line-console.cannot-find-settings");
    }
    return EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder) ||
           theme_refused_name("history.cannot-make", "folder", folder);
}

// The colors of the window as they show, written to user.css, which then opens. The write goes beside the file and
// moves over it, and thus a write that fails leaves the file as it was
static int theme_css_export(const CliViewCommandsCfg *args)
{
    char path[PATH_MAX_LEN];
    if ((s_palette == EMBED_NULL) || !theme_css_path(path))
    {
        return 0;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(THEME_TEXT, g_view_owner);
    if (cell == EMBED_NULL)
    {
        return theme_refused_name("archive-path.not-enough-memory", "what", args->name);
    }
    const CliTheme *const theme = cli_theme_commands_displayed();
    VerbaLinea text = mmgr_line_over(cell, THEME_TEXT);
    cli_theme_css_write(&(CliThemeCssWriteCfg){
        .palette = s_palette, .name = (theme != EMBED_NULL) ? theme->name : CLI_THEME_BASE_NAME, .out = &text});
    const unsigned long long length = mmgr_line_finish(&text);
    char adjacent[PATH_MAX_LEN];
    VerbaLinea beside = {adjacent, EMBED_SIZEOF(adjacent), 0ULL};
    mmgr_line_put(&beside, path);
    mmgr_line_put(&beside, THEME_CSS_SAVING);
    const int written = (length != 0ULL) && (mmgr_line_finish(&beside) != 0ULL) &&
                        EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = adjacent,
                                   .bytes = cell, .size = length) &&
                        EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = adjacent, .to = path);
    g_platform_guard->buf_release(cell, g_view_owner);
    if (!written)
    {
        return theme_refused_name("deploy-tar.cannot-write", "path", path);
    }
    // the watch does not see the own folder of orior, and an open view of the file reads it again by this
    cli_save_commands_disk_changed();
    return cli_view_opens_own(path);
}

// a theme from the colors of the window in user.css
static int theme_css_import(const CliViewCommandsCfg *args)
{
    char path[PATH_MAX_LEN];
    if ((s_palette == EMBED_NULL) || !theme_css_path(path))
    {
        return 0;
    }
    CliTheme *const read = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*read), g_view_owner);
    if (read == EMBED_NULL)
    {
        return theme_refused_name("archive-path.not-enough-memory", "what", args->name);
    }
    Reply mapped = {EMBED_NULL, 0ULL};
    int taken = EMBED_CALL(reply_path.read, ReplyPathCfg, .path = path, .reply_out = &mapped);
    if (!taken)
    {
        (void)theme_refused_name("command-line-files.cannot-read", "file", path);
    }
    else
    {
        char unread[CLI_THEME_NAME + 1u];
        VerbaLinea value = {unread, EMBED_SIZEOF(unread), 0ULL};
        taken = cli_theme_css_read(&(CliThemeCssReadCfg){
            .palette = s_palette, .text = mapped.text, .size = mapped.size, .theme_out = read, .unread_out = &value});
        EMBED_CALL(reply_path.let_go, ReplyPathCfg, .path = path, .reply_out = &mapped);
        if (taken)
        {
            taken = theme_taken(read);
        }
        else if (mmgr_line_finish(&value) != 0ULL)
        {
            (void)theme_refused_name("window-themes.no-color-reads", "name", unread);
        }
        else
        {
            (void)theme_refused_name("themes.css-no-color", "path", path);
        }
    }
    g_platform_guard->buf_release(read, g_view_owner);
    return taken;
}

// The color of the first word set to the second word, or back to the one of the scheme with no second word. It goes
// into the theme that shows, or into the setting of the color where the scheme shows alone
static int theme_color(const CliViewCommandsCfg *args)
{
    const char *const name = args->words[0];
    const char *const value = (args->count > 1u) ? args->words[1] : "";
    const unsigned int place = cli_theme_commands_place(name);
    if (place == theme_colors())
    {
        return theme_refused_name("window-themes.no-color-named", "name", name);
    }
    Color color = EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = s_palette, .at = place);
    if ((value[0] != '\0') && !EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = value,
                                          .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = THEME_WORD}),
                                          .current = color, .color_pointer = &color))
    {
        return theme_refused_name("window-themes.no-color-reads", "name", value);
    }
    if (cli_theme_commands_displayed() != EMBED_NULL)
    {
        EMBED_CALL(cli_themes_at_color.color_set, CliThemesAtColorCfg, .themes = &s_themes.themes,
                   .at = s_themes.chosen, .name = name, .color = color, .on = value[0] != '\0');
        theme_saved();
    }
    else
    {
        char key[THEME_WORD + EMBED_SIZEOF(THEME_COLOR_KEY)];
        VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
        mmgr_line_put(&line, THEME_COLOR_KEY);
        mmgr_line_put(&line, name);
        (void)mmgr_line_finish(&line);
        char text[THEME_WORD] = "";
        if (value[0] != '\0')
        {
            EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .color = color, .text = text,
                       .size = EMBED_SIZEOF(text));
        }
        EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = key, .value = text);
        s_wish.palette = 1;
    }
    if (value[0] == '\0')
    {
        // the name is one of the palette, and each of those fits
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_wish.color, .src = name, .cap = EMBED_SIZEOF(s_wish.color)});
    }
    return 1;
}

// the mark and the color of the files that the pattern covers
static int theme_icon(const CliViewCommandsCfg *args)
{
    if ((args->count == 0u) || (args->words[0][0] == '\0'))
    {
        return theme_refused("themes.icon-pattern-needed");
    }
    const unsigned int at = theme_own();
    if (at >= s_themes.themes.count)
    {
        return 0;
    }
    EMBED_CALL(cli_themes_at_icon.icon_set, CliThemesAtIconCfg, .themes = &s_themes.themes, .at = at,
               .pattern = args->words[0], .mark = (args->count > 1u) ? args->words[1] : "",
               .color = (args->count > 2u) ? args->words[2] : "");
    theme_saved();
    return 1;
}

static int theme_icon_removed(const CliViewCommandsCfg *args)
{
    EMBED_CALL(cli_themes_at_icon.icon_remove, CliThemesAtIconCfg, .themes = &s_themes.themes, .at = s_themes.chosen,
               .pattern = (args->count != 0u) ? args->words[0] : "");
    theme_saved();
    return 1;
}

// The PNG file that the words name behind the editor. A path that is not whole starts at the folder of the tree. The
// file reads whole into one pixel first, and thus a file that is no image never goes into a theme
static int theme_image(const CliViewCommandsCfg *args)
{
    char given[CLI_THEME_IMAGE];
    char path[CLI_THEME_IMAGE];
    theme_words(args, given, EMBED_SIZEOF(given));
    VerbaLinea full = {path, EMBED_SIZEOF(path), 0ULL};
    if (given[0] != '\0')
    {
        EMBED_CALL(path_join_internal.onto, PathJoinCtx, .root = args->root, .path = given, .out = &full);
    }
    if (mmgr_line_finish(&full) == 0ULL)
    {
        return theme_refused_name("archive.larger-than-impero-supports", "name", args->words[0]);
    }
    Color pixel = 0u;
    Raster one = {.pixels = &pixel, .width = 1u, .height = 1u};
    if (!cli_theme_image_read(&(CliThemeImageCfg){.path = path, .raster = &one, .width_max = 1u, .height_max = 1u}))
    {
        return 0;
    }
    const CliTheme *const theme = cli_theme_commands_displayed();
    const unsigned int share =
        ((theme != EMBED_NULL) && (theme->image[0] != '\0')) ? theme->image_share : CLI_THEME_IMAGE_SHARE;
    const unsigned int at = theme_own();
    if (at >= s_themes.themes.count)
    {
        return 0;
    }
    EMBED_CALL(cli_themes_at_image.image_set, CliThemesAtImageCfg, .themes = &s_themes.themes, .at = at, .image = path,
               .share = share);
    theme_saved();
    return 1;
}

// the share of the image, a whole percent with its sign or without it. A word that does not read asks again
static int theme_image_share(const CliViewCommandsCfg *args)
{
    const char *const value = (args->count != 0u) ? args->words[0] : "";
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = THEME_WORD});
    unsigned long long end = 0ULL;
    const unsigned long long percent =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = value, .at = 0ULL, .size = size, .end = &end);
    const int whole = (end == size) || ((end + 1ULL == size) && (value[end] == '%'));
    if ((end == 0ULL) || !whole || (percent > CLI_THEME_IMAGE_SHARE_MAX))
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    // the percent is at most its max
    EMBED_CALL(cli_themes_at_image.image_set, CliThemesAtImageCfg, .themes = &s_themes.themes, .at = s_themes.chosen,
               .image = s_themes.displayed.image, .share = (unsigned int)percent);
    theme_saved();
    return 1;
}

static int theme_image_removed(const CliViewCommandsCfg *args)
{
    (void)args;
    EMBED_CALL(cli_themes_at_image.image_set, CliThemesAtImageCfg, .themes = &s_themes.themes, .at = s_themes.chosen,
               .image = "", .share = s_themes.displayed.image_share);
    theme_saved();
    return 1;
}

static int theme_deleted(const CliViewCommandsCfg *args)
{
    (void)args;
    EMBED_CALL(cli_themes_at.remove, CliThemesAtCfg, .themes = &s_themes.themes, .at = s_themes.chosen);
    s_themes.chosen = s_themes.themes.count;
    theme_saved();
    theme_shown(s_themes.themes.count);
    return 1;
}

static int theme_renamed(const CliViewCommandsCfg *args)
{
    char wanted[CLI_THEME_NAME];
    theme_words(args, wanted, EMBED_SIZEOF(wanted));
    if ((wanted[0] == '\0') ||
        cellul.eq(&(CatenaFinitaCfg){.src = wanted, .other = s_themes.displayed.name, .cap = CLI_THEME_NAME}))
    {
        return 1;
    }
    char name[CLI_THEME_NAME];
    EMBED_CALL(cli_themes_name.free_name, CliThemesNameCfg, .themes_read = &s_themes.themes, .name = wanted,
               .name_out = name);
    EMBED_CALL(cli_themes_at_name.rename, CliThemesAtNameCfg, .themes = &s_themes.themes, .at = s_themes.chosen,
               .name = name);
    theme_saved();
    theme_shown(s_themes.chosen);
    return 1;
}

// The scheme of the word, in place of the one of the system. No word turns the scheme that shows to the other
static int theme_scheme(const CliViewCommandsCfg *args)
{
    const int named = args->count != 0u;
    const int light = named ? theme_is(args->words[0], "light") : (cli_theme_commands_scheme() == SCHEME_DARK);
    if (named && !light && !theme_is(args->words[0], "dark"))
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    s_themes.scheme = light ? SCHEME_LIGHT : SCHEME_DARK;
    s_themes.follows = 0;
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = CLI_THEME_SCHEME_SYSTEM_KEY, .value = "false");
    (void)EMBED_CALL(cli_view_switches.setting, CliViewSwitchesCfg, .key = CLI_THEME_SCHEME_SYSTEM_KEY,
                     .value = "false");
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = CLI_THEME_SCHEME_KEY, .value = light ? "light" : "dark");
    cli_theme_commands_followed();
    return 1;
}

// whether a command that needs a cell of the themes, or a theme of the reader, has it. A notice says where it has not
static int theme_ready(const CliViewCommandsCfg *args, int own)
{
    if (s_themes.themes.cell == EMBED_NULL)
    {
        return theme_refused_name("archive-path.not-enough-memory", "what", args->name);
    }
    if (own && (cli_theme_commands_displayed() == EMBED_NULL))
    {
        return theme_refused_name("window-themes.base-theme", "name", CLI_THEME_BASE_NAME);
    }
    return 1;
}

int cli_theme_commands_command(const CliViewCommandsCfg *args)
{
    // `least` is the count of the words that the command needs, and `own` is 1 where it needs a theme of the reader
    static const struct
    {
        const char *name;
        unsigned int least;
        int own;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"theme-choose", 1u, 0, theme_choose},
        {"theme-color", 1u, 0, theme_color},
        {"theme-delete", 0u, 1, theme_deleted},
        {"theme-export", 0u, 0, theme_export},
        {"theme-icon", 0u, 0, theme_icon},
        {"theme-icon-remove", 0u, 1, theme_icon_removed},
        {"theme-image", 1u, 0, theme_image},
        {"theme-image-remove", 0u, 1, theme_image_removed},
        {"theme-image-share", 0u, 1, theme_image_share},
        {"theme-import", 0u, 0, theme_import},
        {"theme-new", 0u, 0, theme_new},
        {"theme-rename", 0u, 1, theme_renamed},
        {"user-css-export", 0u, 0, theme_css_export},
        {"user-css-import", 0u, 0, theme_css_import},
    };
    if (theme_is(args->name, CLI_THEME_SCHEME_KEY))
    {
        *args->ran_out = theme_scheme(args);
        return 1;
    }
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (!theme_is(args->name, s_commands[at].name))
        {
            continue;
        }
        const int worded =
            (args->count >= s_commands[at].least) && ((s_commands[at].least == 0u) || (args->words[0][0] != '\0'));
        if (!theme_ready(args, s_commands[at].own))
        {
            *args->ran_out = 0;
        }
        else
        {
            *args->ran_out = worded ? s_commands[at].run(args)
                                    : EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
        }
        return 1;
    }
    return 0;
}
