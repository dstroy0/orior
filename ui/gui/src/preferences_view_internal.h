// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_view_internal.h: what the sources of the window of Preferences share (preferences_view.c)
#ifndef GUI_PREFERENCES_VIEW_INTERNAL_H
#define GUI_PREFERENCES_VIEW_INTERNAL_H
#include "../../../includes/command_line/command_line.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/machine/settings.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/pool/pool.h"
#include "../../../includes/text/text.h"
#include "../../cli/src/scripts/scripts.h"
#include "preferences_view.h"

// The start of the key of the row of a right. The id of the plugin, a `.` and the name of the right follow it. Then
// the most choices that the note of a choice row holds, and the most items that one node of the menu lists
#define GUI_PREFERENCES_RIGHTS_KEY "rights."
#define GUI_PREFERENCES_CHOICES 16u
#define GUI_PREFERENCES_ITEMS 128u
#define GUI_PREFERENCES_ANSWERS 3u

// the answers of a right in the order that its row steps through them (preferences_rows.c)
static const unsigned int preferences_answers[GUI_PREFERENCES_ANSWERS] = {CLI_SCRIPTS_UNASKED, CLI_SCRIPTS_ALLOWED,
                                                                          CLI_SCRIPTS_REFUSED};

// whether `name` is `key`
EMBED_INLINE int preferences_is(const GuiPreferencesViewCfg *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->key, .cap = LABEL_MAX_LEN});
}

#endif
