#include "embed_dispatch_layout.h"
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// xsettings.h: the X settings list as its manager lays it out. The window reads it for the setting a desktop asks for
// less motion by, and for the name of its theme (xsettings.c)
#ifndef XSETTINGS_H
#define XSETTINGS_H
typedef struct XsettingsCfg XsettingsCfg;

// `size` bytes of an _XSETTINGS_SETTINGS list, read for Gtk/EnableAnimations in the byte order that the list names. 1
// with whether it is on into `enabled`. Or 0, with `enabled` as it was, where the list does not hold it or ends short
int xsettings_animations(const XsettingsCfg *args);
// The same list read for Net/ThemeName. 1 with whether the theme's name holds "dark", in any case, into `enabled`. Or
// 0, with `enabled` as it was, where the list does not hold it or ends short
int xsettings_theme_dark(const XsettingsCfg *args);
struct XsettingsCfg
{
    const unsigned char *data;
    unsigned long long size;
    int *enabled;
};

typedef struct
{
    int (*animations)(const XsettingsCfg *args);
    int (*theme_dark)(const XsettingsCfg *args);
} XsettingsNs;
EMBED_TABLE_LAYOUT(XsettingsNs, animations, theme_dark);
EMBED_TABLE_STORAGE XsettingsNs xsettings EMBED_UNUSED = {
    .animations = xsettings_animations,
    .theme_dark = xsettings_theme_dark,
};

#endif
