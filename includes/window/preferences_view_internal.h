// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_view_internal.h: what the sources of the window of Preferences share (preferences_view.c)
#ifndef WINDOW_PREFERENCES_VIEW_INTERNAL_H
#define WINDOW_PREFERENCES_VIEW_INTERNAL_H
#include "../base/pool/pool.h"
#include "../program/command_line/command_line.h"
#include "../program/command_line/command_line_base.h"
#include "../program/machine/settings.h"
#include "../text/messages/messages.h"
#include "../text/text.h"
#include "preferences_view.h"

// The start of the key of the row of a right. The id of the plugin, a `.` and the name of the right follow it. Then
// the most choices that the note of a choice row holds, and the most items that one node of the menu lists
#define WINDOW_PREFERENCES_RIGHTS_KEY "rights."
#define WINDOW_PREFERENCES_CHOICES 16u
#define WINDOW_PREFERENCES_ITEMS 128u
#define WINDOW_PREFERENCES_ANSWERS 3u

// the answers of a right in the order that its row steps through them (preferences_rows.c)
static const unsigned int preferences_answers[WINDOW_PREFERENCES_ANSWERS] = {
    PREFERENCE_RIGHT_UNASKED, PREFERENCE_RIGHT_ALLOWED, PREFERENCE_RIGHT_REFUSED};

// whether `name` is `key`
EMBED_INLINE int preferences_is(const WindowPreferencesViewCfg *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->key, .cap = LABEL_MAX_LEN});
}

#endif
