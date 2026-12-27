// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// theme_commands.h: the commands of the reader's themes and of the light and the dark scheme. The module holds the
// themes, the theme that shows and the scheme, and the window draws them (theme_commands.c)
#ifndef CLI_THEME_COMMANDS_H
#define CLI_THEME_COMMANDS_H
#include "../../../../includes/program/machine/state.h"
#include "../../../../includes/window/palette.h"
#include "themes.h"
#include "view_commands.h"

// the settings that name the scheme, whether it follows the system's, and the theme of each scheme
#define CLI_THEME_SCHEME_KEY "toggle-light-dark-themes"
#define CLI_THEME_SCHEME_SYSTEM_KEY "auto-detect-color-scheme"
#define CLI_THEME_DARK_KEY "theme.dark"
#define CLI_THEME_LIGHT_KEY "theme.light"

typedef struct CliThemeImageCfg CliThemeImageCfg;

// The state of the themes:
// - `themes`: the themes of the reader, with no cell where the pool had none
// - `chosen`: the place of the theme that shows, or the count of the themes for the colors of the scheme alone
// - `displayed`: the record of that theme
// - `scheme`: the scheme that the reader chose, SCHEME_DARK or SCHEME_LIGHT
// - `follows`: whether the scheme of the system takes its place
// - `system_light`: whether the scheme of the system is light
typedef struct
{
    CliThemes themes;
    unsigned int chosen;
    CliTheme displayed;
    unsigned int scheme;
    int follows;
    int system_light;
} CliThemeState;

// What a command asks of the window:
// - `palette`: 1 for the palette made again from the scheme, the settings and the theme
// - `scheme`: 1 where the scheme that shows can be another one
// - `color`: the color that goes back to the one of the scheme, empty for none
typedef struct
{
    int palette;
    int scheme;
    char color[CLI_THEME_NAME];
} CliThemeWish;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_theme_commands_command(const CliViewCommandsCfg *args);
// The cell of the themes taken, which lasts until cli_theme_commands_close. The themes start with none. With no cell,
// each command of the themes is a refusal
void cli_theme_commands_open(void);
void cli_theme_commands_close(void);
// the scheme back to the one that it has with no setting
void cli_theme_commands_begin(void);
// the setting `key` with the text `value` taken where it is one of the scheme. 1, or 0 where it is not
int cli_theme_commands_setting(const char *key, const char *value);
// the themes read from the settings `entries`, and the theme that they name for the scheme that shows
void cli_theme_commands_read(const StateEntries *entries);
// The theme of the scheme that shows read again from the settings of the reader. The window follows it by its wish
void cli_theme_commands_followed(void);
// The scheme of the system is now light where `light` is 1. The call gives 1 where the scheme that shows follows it
int cli_theme_commands_system(int light);
// the palette that the window draws with, whose names the commands of the colors take. It stays until the next call
void cli_theme_commands_palette(const Palette *palette);
// the place of the color `name` in that palette, or the count of its colors where it has no such color
unsigned int cli_theme_commands_place(const char *name);
// the state, the theme that shows or EMBED_NULL for the colors of the scheme alone, and the scheme that shows
const CliThemeState *cli_theme_commands_state(void);
const CliTheme *cli_theme_commands_displayed(void);
unsigned int cli_theme_commands_scheme(void);
// the setting that names the theme of the scheme that shows
const char *cli_theme_commands_key(void);
// The color `name` set to `color` in the theme that shows, and saved. 1, or 0 where the scheme shows alone
int cli_theme_commands_colored(const char *name, Color color);
// what the commands asked of the window since the last call
CliThemeWish cli_theme_commands_wish_taken(void);
// The PNG file at `path` read into `raster`, whose pixels hold `width_max` by `height_max`. 1, or 0 with a notice of
// why and the raster as before
int cli_theme_image_read(const CliThemeImageCfg *args);

struct CliThemeImageCfg
{
    const char *path;
    Raster *raster;
    unsigned int width_max;
    unsigned int height_max;
};

#endif
