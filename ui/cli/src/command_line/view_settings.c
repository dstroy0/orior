// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_settings.c: a setting saved in orior's folder, with a notice where the save fails. The key and the value saved
// last stay here until a view takes them
#include "view_settings.h"

#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/machine/state.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/system_calls/system_calls.h"

// the setting saved last, new while `saved` is 1
static struct
{
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    int saved;
} s_setting;

// the text `from` into `to` of `capacity`, empty where `from` is NULL or does not fit
static void setting_text(const char *from, char *to, unsigned long long capacity)
{
    VerbaLinea line = {to, capacity, 0ULL};
    mmgr_line_put(&line, (from != NULL) ? from : "");
    if (mmgr_line_finish(&line) == 0ULL)
    {
        to[0] = '\0';
    }
}

void cli_view_settings_save(const CliViewSettingsCfg *args)
{
    char folder[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    if (!state_value_save(
            &(StateValueCfg){.folder = folder, .key = args->key, .value = args->value, .err_msg = &err_msg}))
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                              ? why
                                              : command_line_message("window-notice.cannot-save-setting"),
                                  .failed = 1});
        return;
    }
    cli_view_settings_given(args);
}

void cli_view_settings_given(const CliViewSettingsCfg *args)
{
    setting_text(args->key, s_setting.key, sizeof(s_setting.key));
    setting_text(args->value, s_setting.value, sizeof(s_setting.value));
    s_setting.saved = 1;
}

int cli_view_settings_taken(const CliViewSettingsCfg *args)
{
    if (!s_setting.saved)
    {
        return 0;
    }
    s_setting.saved = 0;
    setting_text(s_setting.key, args->key_out, NAME_MAX_LEN);
    setting_text(s_setting.value, args->value_out, PATH_MAX_LEN);
    return 1;
}

void cli_view_settings_passed(void)
{
    s_setting.saved = 0;
}

int cli_view_settings_on(const CliViewSettingsCfg *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return 0;
    }
    char text[NAME_MAX_LEN];
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    const char *const value = state_entry_value(
        &(StateEntryCfg){.entries = &entries, .key = args->key, .out = text, .capacity = sizeof(text)});
    const int on = (value != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "true", .cap = NAME_MAX_LEN});
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    return on;
}
