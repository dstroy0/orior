// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_palette.c: the palette of the program (gui_palette.h)
#include "gui_palette.h"
#include "gui_preferences.h"

#include "../../cli/src/notebooks/notebook_kernel.h"

#include "theme_image.h"
#include "window_texts.h"

// The palette. Then the id of the plugin whose tokens it holds, empty where it holds none, and the key of the view
// that they are for. Also the language of the notebook of that view, empty where the view shows its text. Last, the
// accent of the last script plugin that set one, empty for none (scripts.h)
static struct
{
    PaletteOwn own;
    char tokens_id[NAME_MAX_LEN];
    char tokens_key[PATH_MAX_LEN];
    char tokens_notebook[NAME_MAX_LEN];
    char accent[CLI_SCRIPTS_ACCENT];
} s_palette;

const Palette *gui_palette_begin(void)
{
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &s_palette.own, .scheme = SCHEME_DARK);
    s_palette.tokens_id[0] = '\0';
    s_palette.tokens_key[0] = '\0';
    s_palette.tokens_notebook[0] = '\0';
    s_palette.accent[0] = '\0';
    return &s_palette.own.colors;
}

PaletteOwn *gui_palette_own(void)
{
    return &s_palette.own;
}

void gui_palette_tokens_load(const GuiPaletteCfg *args)
{
    const char *const key = (args->key != EMBED_NULL) ? args->key : "";
    // a tab can turn from the text of a file into its notebook under one key, and back
    const char *const notebook = EMBED_CALL(cli_notebook_kernel_state.language, CliNotebookKernelStateCfg, .key = key);
    if (cellul.eq(
            &(CatenaFinitaCfg){.src = s_palette.tokens_key, .other = key, .cap = EMBED_SIZEOF(s_palette.tokens_key)}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_palette.tokens_notebook, .other = notebook, .cap = NAME_MAX_LEN}))
    {
        return;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_palette.tokens_notebook, .src = notebook, .cap = NAME_MAX_LEN});
    memor.cpy(&(MemoriaCfg){
        .dst = s_palette.tokens_key,
        .src = key,
        .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = EMBED_SIZEOF(s_palette.tokens_key)}) + 1ULL});
    EMBED_CALL(window_palette_own.tokens_clear, PaletteOwnCfg, .own = &s_palette.own);
    s_palette.tokens_id[0] = '\0';
    char path[PATH_MAX_LEN];
    if ((key[0] == '\0') || !EMBED_CALL(view_path_type.path, ViewPathTypeCfg, .key = key, .path_out = path) ||
        (path[0] == '\0'))
    {
        return;
    }
    // the cells of a notebook have the colors of its kernel's language, and any other view those of its file's
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_palette.tokens_id, .src = notebook, .cap = NAME_MAX_LEN});
    const int known = (notebook[0] != '\0') || EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg,
                                                          .path = path, .id_out = s_palette.tokens_id);
    if (known)
    {
        (void)EMBED_CALL(plugins_id_each.palette_each, PluginsIdEachCfg, .id = s_palette.tokens_id,
                         .each = window_preferences_view_token_each, .context = &s_palette.own);
        // the language's tokens, one concern, put in the colors of the scheme once each token is in
        EMBED_CALL(window_palette_own.tokens_place, PaletteOwnCfg, .own = &s_palette.own);
    }
    else
    {
        s_palette.tokens_id[0] = '\0';
    }
}

void gui_palette_rebuild(const GuiPaletteCfg *args)
{
    char tokens_key[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = tokens_key, .src = s_palette.tokens_key, .bytes = EMBED_SIZEOF(tokens_key)});
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &s_palette.own, .scheme = cli_theme_commands_scheme());
    s_palette.tokens_key[0] = '\0';
    EMBED_CALL(gui_palette_tokens_load, GuiPaletteCfg, .key = tokens_key);
    // the color settings read out of orior's folder for this call, and given back before it returns
    StateEntries entries = {EMBED_NULL, g_view_owner, 0u};
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    }
    for (unsigned int each = 0u; each < entries.count; each += 1u)
    {
        char key[NAME_MAX_LEN];
        char value[WINDOW_PREFERENCES_TEXT];
        if ((state_entry_key(&(StateEntryCfg){
                 .entries = &entries, .at = each, .out = key, .capacity = EMBED_SIZEOF(key)}) != EMBED_NULL) &&
            cellul.starts(&(CatenaFinitaCfg){.src = key, .other = WINDOW_PREFERENCES_COLOR_KEY, .cap = 64ULL}) &&
            (state_entry_text(&(StateEntryCfg){
                 .entries = &entries, .at = each, .out = value, .capacity = EMBED_SIZEOF(value)}) != EMBED_NULL))
        {
            (void)EMBED_CALL(gui_preferences.setting_apply, WindowPreferencesViewCfg, .key = key, .value = value);
        }
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    const CliTheme *const theme = cli_theme_commands_displayed();
    for (unsigned int at = 0u; (theme != EMBED_NULL) && (at < theme->colors); at += 1u)
    {
        const unsigned int place = cli_theme_commands_place(theme->color[at].name);
        if (place < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &s_palette.own.colors))
        {
            EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &s_palette.own, .at = place,
                       .color = theme->color[at].color);
        }
    }
    if (gui_preferences_record.state()->preferences.palette_chosen != 0u)
    {
        const WindowPreferenceChange chosen = {.at = gui_preferences_record.state()->preferences.palette_chosen};
        EMBED_CALL(gui_preferences.palette_choose, WindowPreferencesViewCfg, .change = &chosen);
    }
    // the accent of the last script plugin that set one, over the scheme, the settings and the theme
    Color accent = s_palette.own.colors.signal;
    const unsigned int accent_at = cli_theme_commands_place("accent");
    if ((s_palette.accent[0] != '\0') &&
        (accent_at < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &s_palette.own.colors)) &&
        EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = s_palette.accent,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_palette.accent, .cap = CLI_SCRIPTS_ACCENT}),
                   .current = accent, .color_pointer = &accent))
    {
        EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &s_palette.own, .at = accent_at, .color = accent);
    }
    EMBED_CALL(gui_explorer_theme.set, GuiExplorerThemeCfg, .theme_read = theme);
    EMBED_CALL(gui_theme_image.follow, ThemeImageCfg, .width_max = args->width_max, .height_max = args->height_max);
}

void gui_palette_color_set(const GuiPaletteCfg *args)
{
    EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &s_palette.own, .at = args->at, .color = args->color);
}

int gui_palette_token_set(const GuiPaletteCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){
            .src = s_palette.tokens_id, .other = args->id, .cap = EMBED_SIZEOF(s_palette.tokens_id)}))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < s_palette.own.colors.token_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = s_palette.own.token[at].name, .other = args->name, .cap = PALETTE_TOKEN_NAME}))
        {
            s_palette.own.token[at].color = args->color;
        }
    }
    return 1;
}

int gui_palette_accent_set(const GuiPaletteCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->accent, .other = s_palette.accent, .cap = CLI_SCRIPTS_ACCENT}))
    {
        return 0;
    }
    VerbaLinea accent = {s_palette.accent, EMBED_SIZEOF(s_palette.accent), 0ULL};
    mmgr_line_put(&accent, args->accent);
    (void)mmgr_line_finish(&accent);
    return 1;
}

void gui_palette_opacity(const GuiPaletteCfg *args)
{
    EMBED_CALL(palette_own_bar_percent.opacity_layout, PaletteOwnBarPercentCfg, .own = &s_palette.own,
               .bar_percent = args->bar_percent, .editor_percent = args->editor_percent);
}
