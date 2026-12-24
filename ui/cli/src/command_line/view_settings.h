// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_settings.h: one setting saved in orior's folder, and the setting saved last for a view to show. It stands apart
// from the commands of the views, as r2d saves its settings here and has none of those commands (view_settings.c)
#ifndef CLI_VIEW_SETTINGS_H
#define CLI_VIEW_SETTINGS_H
#include "embed_dispatch_layout.h"

typedef struct CliViewSettingsCfg CliViewSettingsCfg;

// the setting `key` saved as `value` in orior's folder, or taken out where `value` is NULL. A notice says where it
// fails
void cli_view_settings_save(const CliViewSettingsCfg *args);
// the setting `key` with the text `value`, which another program saved, new for the view as one saved here is
void cli_view_settings_given(const CliViewSettingsCfg *args);
// The setting saved last, its key into `key_out` and its value into `value_out`. The first has room for NAME_MAX_LEN
// and the second for PATH_MAX_LEN. 1, or 0 where no setting is new since the last call
int cli_view_settings_taken(const CliViewSettingsCfg *args);
// the setting saved last is not new from here on
void cli_view_settings_passed(void);
// whether orior's folder holds the setting `key` as `true`
int cli_view_settings_on(const CliViewSettingsCfg *args);

struct CliViewSettingsCfg
{
    const char *key;
    const char *value;
    char *key_out;
    char *value_out;
};

typedef struct
{
    void (*save)(const CliViewSettingsCfg *args);
    void (*given)(const CliViewSettingsCfg *args);
    int (*taken)(const CliViewSettingsCfg *args);
    int (*on)(const CliViewSettingsCfg *args);
} CliViewSettingsNs;
EMBED_TABLE_LAYOUT(CliViewSettingsNs, save, given, taken, on);
EMBED_TABLE_STORAGE CliViewSettingsNs cli_view_settings EMBED_UNUSED = {
    .save = cli_view_settings_save,
    .given = cli_view_settings_given,
    .taken = cli_view_settings_taken,
    .on = cli_view_settings_on,
};

#endif
