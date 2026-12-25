// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugin_rights.c: each call of the table takes the rights from the store of the plugins (scripts.h)
#include "plugin_rights.h"

#include "../../cli/src/scripts/scripts.h"

_Static_assert((PREFERENCE_RIGHTS == CLI_SCRIPTS_RIGHTS) && (PREFERENCE_RIGHT_UNASKED == CLI_SCRIPTS_UNASKED) &&
                   (PREFERENCE_RIGHT_REFUSED == CLI_SCRIPTS_REFUSED) &&
                   (PREFERENCE_RIGHT_ALLOWED == CLI_SCRIPTS_ALLOWED),
               "Preferences counts the rights and the answers as the store of the plugins does");

static unsigned int plugin_declared(const PreferenceRightsCfg *args)
{
    return EMBED_CALL(cli_scripts_rights.declared, CliScriptsRightsCfg, .id = args->id, .right = args->right);
}

static const char *plugin_right_name(const PreferenceRightsCfg *args)
{
    return EMBED_CALL(cli_scripts_rights.right_name, CliScriptsRightsCfg, .id = args->id, .right = args->right);
}

static unsigned int plugin_answer(const PreferenceRightsCfg *args)
{
    return EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg, .id = args->id, .right = args->right);
}

static int plugin_answer_set(const PreferenceRightsCfg *args)
{
    return EMBED_CALL(cli_scripts_rights.answer_set, CliScriptsRightsCfg, .id = args->id, .right = args->right,
                      .answer = args->answer, .err_msg = args->err_msg);
}

const PreferenceRightsNs gui_plugin_rights = {
    .plugins_each = cli_scripts_rights_plugins_each,
    .declared = plugin_declared,
    .right_name = plugin_right_name,
    .answer = plugin_answer,
    .answer_set = plugin_answer_set,
};
