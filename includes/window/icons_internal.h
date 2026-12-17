// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icons_internal.h: what the draw of the icons reaches of their shapes. The shape of an icon, and the table of the
// shapes with its count. The icons' own sources alone include this (icons.c, icons_shapes.c)
#ifndef GUI_ICONS_INTERNAL_H
#define GUI_ICONS_INTERNAL_H

// the paths of an icon at most
#define ICONS_PATHS 3u

// The shape of an icon. It holds its name, its paths, and its dots as `fills` triples of center x, center y and radius.
// It holds whether it is the cog, which the code draws from its teeth.
//
// Where it does not draw on the square of sixteen, it holds its own box: left, top, width and height in its units. The
// code fits the box to the square and centers it. Where it has a closed path to fill whole, it holds that path
typedef struct
{
    const char *name;
    const char *path[ICONS_PATHS];
    const float *fill;
    unsigned int fills;
    int cog;
    const float *box;
    const char *filled;
} GuiIconShape;

// the shapes of the icons, and their count (icons_shapes.c)
extern const GuiIconShape gui_icons_shapes[];
extern const unsigned int gui_icons_shapes_count;

#endif
