// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// saved_setting.h: one setting saved in orior's folder, and the setting saved last for a view to show. It stands apart
// from the commands of the views, as a program can save its settings here and have none of those commands
// (saved_setting.c)
#ifndef SAVED_SETTING_H
#define SAVED_SETTING_H
#include "embed_dispatch_layout.h"

typedef struct SavedSettingCfg SavedSettingCfg;

// the setting `key` saved as `value` in orior's folder, or taken out where `value` is EMBED_NULL. A notice says where
// it fails
void saved_setting_save(const SavedSettingCfg *args);
// the setting `key` with the text `value`, which another program saved, new for the view as one saved here is
void saved_setting_given(const SavedSettingCfg *args);
// The setting saved last, its key into `key_out` and its value into `value_out`. The first has room for NAME_MAX_LEN
// and the second for PATH_MAX_LEN. 1, or 0 where no setting is new since the last call
int saved_setting_taken(const SavedSettingCfg *args);
// the setting saved last is not new from here on
void saved_setting_passed(void);
// whether orior's folder holds the setting `key` as `true`
int saved_setting_on(const SavedSettingCfg *args);

struct SavedSettingCfg
{
    const char *key;
    const char *value;
    char *key_out;
    char *value_out;
};

typedef struct
{
    void (*save)(const SavedSettingCfg *args);
    void (*given)(const SavedSettingCfg *args);
    int (*taken)(const SavedSettingCfg *args);
    int (*on)(const SavedSettingCfg *args);
} SavedSettingNs;
EMBED_TABLE_LAYOUT(SavedSettingNs, save, given, taken, on);
EMBED_TABLE_STORAGE SavedSettingNs saved_setting EMBED_UNUSED = {
    .save = saved_setting_save,
    .given = saved_setting_given,
    .taken = saved_setting_taken,
    .on = saved_setting_on,
};

#endif
