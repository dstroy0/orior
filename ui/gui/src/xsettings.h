#include "embed_dispatch_layout.h"
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// xsettings.h: the X settings list as its manager lays it out. The window reads it for the setting a desktop asks for
// less motion by, and for the name of its theme (xsettings.c)
#ifndef GUI_XSETTINGS_H
#define GUI_XSETTINGS_H
typedef struct GuiXsettingsCfg GuiXsettingsCfg;

// `size` bytes of an _XSETTINGS_SETTINGS list, read for Gtk/EnableAnimations in the byte order that the list names. 1
// with whether it is on into `enabled`. Or 0, with `enabled` as it was, where the list does not hold it or ends short
int gui_xsettings_animations(const GuiXsettingsCfg *args);
// The same list read for Net/ThemeName. 1 with whether the theme's name holds "dark", in any case, into `enabled`. Or
// 0, with `enabled` as it was, where the list does not hold it or ends short
int gui_xsettings_theme_dark(const GuiXsettingsCfg *args);
struct GuiXsettingsCfg
{
    const unsigned char *data;
    unsigned long long size;
    int *enabled;
};

typedef struct
{
    int (*animations)(const GuiXsettingsCfg *args);
    int (*theme_dark)(const GuiXsettingsCfg *args);
} GuiXsettingsNs;
EMBED_TABLE_LAYOUT(GuiXsettingsNs, animations, theme_dark);
EMBED_TABLE_STORAGE GuiXsettingsNs gui_xsettings EMBED_UNUSED = {
    .animations = gui_xsettings_animations,
    .theme_dark = gui_xsettings_theme_dark,
};

#endif
