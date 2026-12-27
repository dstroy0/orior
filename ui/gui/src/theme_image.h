// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// theme_image.h: the image of the shown theme, behind the editor. theme_image.c holds its raster and the path of the
// file that the raster shows. The raster sits in its part of the window's block
#ifndef GUI_THEME_IMAGE_H
#define GUI_THEME_IMAGE_H
#include "../../../includes/graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct ThemeImageCfg ThemeImageCfg;

// The raster follows the shown theme. The call reads the theme's image where its path is not the path of the raster's
// pixels. Where the theme has no image, the raster's pages go back to the system. A read that fails keeps the path,
// and the raster then shows nothing until the theme's image changes. The raster is at most `width_max` by
// `height_max`, the largest monitor's size
void theme_image_follow(const ThemeImageCfg *args);
// The raster of the theme's image, to read. Its pixels are EMBED_NULL until the first read of an image
const Raster *theme_image_raster(const ThemeImageCfg *args);
// The path of the file that the raster shows, or the path of the last read that failed
const char *theme_image_path(const ThemeImageCfg *args);
// The raster and the path are empty. The call gives no pages back: the window gives its block back whole
void theme_image_reset(const ThemeImageCfg *args);

struct ThemeImageCfg
{
    unsigned int width_max;
    unsigned int height_max;
};

typedef struct
{
    void (*follow)(const ThemeImageCfg *args);
    const Raster *(*raster)(const ThemeImageCfg *args);
    const char *(*path)(const ThemeImageCfg *args);
    void (*reset)(const ThemeImageCfg *args);
} ThemeImageNs;
EMBED_TABLE_LAYOUT(ThemeImageNs, follow, raster, path, reset);
EMBED_TABLE_STORAGE ThemeImageNs gui_theme_image EMBED_UNUSED = {
    .follow = theme_image_follow,
    .raster = theme_image_raster,
    .path = theme_image_path,
    .reset = theme_image_reset,
};

#endif
