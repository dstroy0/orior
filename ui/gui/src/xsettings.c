// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// xsettings.c: the X settings list as its manager lays it out. The window reads it for the setting by which a desktop
// asks for less motion, and for the name of the desktop's theme. The list is a byte order, a serial and a count. Then
// each setting is its type, its name padded to four bytes, a serial and its value
#include "../../../includes/window/xsettings/xsettings.h"

#include "../../../includes/program/command_line/command_line_base.h"

// a setting's types; the head's bytes, and the settings asked for
#define XSETTINGS_INTEGER 0u
#define XSETTINGS_STRING 1u
#define XSETTINGS_COLOR 2u
#define XSETTINGS_HEAD 12ULL
static const char s_animations[] = "Gtk/EnableAnimations";
static const char s_theme_name[] = "Net/ThemeName";

typedef struct
{
    const unsigned char *at;
    int high_first;
    const XsettingsCfg *list;
    const char *name;
    unsigned long long name_size;
    unsigned int type;
    unsigned long long *value_at;
} XsettingsCtx;
// the four bytes at `at` as a word, in the list's byte order
EMBED_INLINE unsigned int xsettings_word(const XsettingsCtx *args)
{
    return args->high_first ? (((unsigned int)args->at[0] << 24u) | ((unsigned int)args->at[1] << 16u) |
                               ((unsigned int)args->at[2] << 8u) | args->at[3])
                            : (((unsigned int)args->at[3] << 24u) | ((unsigned int)args->at[2] << 16u) |
                               ((unsigned int)args->at[1] << 8u) | args->at[0]);
}

// The setting `name`, `name_size` bytes, of the type `type` found in the list. Its value's place goes into
// `value_at`, with its whole value inside the list. 1, or 0 where the list does not hold it or ends short
static int xsettings_found(const XsettingsCtx *args)
{
    const unsigned char *const data = args->list->data;
    const unsigned long long size = args->list->size;
    if ((data == NULL) || (size < XSETTINGS_HEAD))
    {
        return 0;
    }
    const int high_first = data[0] != 0u;
    const unsigned int settings = EMBED_CALL(xsettings_word, XsettingsCtx, .at = data + 8u, .high_first = high_first);
    unsigned long long at = XSETTINGS_HEAD;
    for (unsigned int setting = 0u; setting < settings; setting += 1u)
    {
        if (at + 4ULL > size)
        {
            return 0;
        }
        const unsigned int type = data[at];
        const unsigned long long name_size = high_first
                                                 ? (((unsigned long long)data[at + 2ULL] << 8u) | data[at + 3ULL])
                                                 : (((unsigned long long)data[at + 3ULL] << 8u) | data[at + 2ULL]);
        const unsigned long long name_at = at + 4ULL;
        // past the name, padded to four, and the setting's serial
        const unsigned long long value_at = name_at + ((name_size + 3ULL) & ~3ULL) + 4ULL;
        // an integer is a word, a string a word of its length and its bytes padded to four, and a color eight bytes
        unsigned long long next = value_at + 8ULL;
        if ((type == XSETTINGS_INTEGER) || (type == XSETTINGS_STRING))
        {
            if (value_at + 4ULL > size)
            {
                return 0;
            }
            const unsigned long long length =
                EMBED_CALL(xsettings_word, XsettingsCtx, .at = data + value_at, .high_first = high_first);
            next = (type == XSETTINGS_INTEGER) ? (value_at + 4ULL) : (value_at + 4ULL + ((length + 3ULL) & ~3ULL));
        }
        else if (type != XSETTINGS_COLOR)
        {
            return 0;
        }
        if (next > size)
        {
            return 0;
        }
        if ((type == args->type) && (name_size == args->name_size) &&
            (memor.cmp(&(MemoriaCfg){.src = data + name_at, .other = args->name, .bytes = name_size}) == 0))
        {
            *args->value_at = value_at;
            return 1;
        }
        at = next;
    }
    return 0;
}

int xsettings_animations(const XsettingsCfg *args)
{
    unsigned long long value_at = 0ULL;
    if (!EMBED_CALL(xsettings_found, XsettingsCtx, .list = args, .name = s_animations,
                    .name_size = sizeof(s_animations) - 1u, .type = XSETTINGS_INTEGER, .value_at = &value_at))
    {
        return 0;
    }
    *args->enabled =
        EMBED_CALL(xsettings_word, XsettingsCtx, .at = args->data + value_at, .high_first = args->data[0] != 0u) != 0u;
    return 1;
}

int xsettings_theme_dark(const XsettingsCfg *args)
{
    unsigned long long value_at = 0ULL;
    if (!EMBED_CALL(xsettings_found, XsettingsCtx, .list = args, .name = s_theme_name,
                    .name_size = sizeof(s_theme_name) - 1u, .type = XSETTINGS_STRING, .value_at = &value_at))
    {
        return 0;
    }
    const unsigned long long length =
        EMBED_CALL(xsettings_word, XsettingsCtx, .at = args->data + value_at, .high_first = args->data[0] != 0u);
    // Explicit cast reads the bytes of the theme's name as characters
    *args->enabled = cellul.has(&(CatenaFinitaCfg){
        .src = (const char *)(args->data + value_at + 4ULL), .cap = length, .other = "dark", .other_cap = 4u, .ci = 1});
    return 1;
}
