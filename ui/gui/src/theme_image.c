// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// theme_image.c: the raster of the shown theme's image and the path of its file. Each call of this file reads and
// writes them
#include "theme_image.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/window/block.h"
#include "../../cli/src/command_line/theme_commands.h"
#include "../../cli/src/command_line/themes.h"

typedef struct
{
    Raster raster;
    char path[CLI_THEME_IMAGE];
} ThemeImage;

// The image of the shown theme. Each call of this file reads and writes it
static ThemeImage s_theme_image;

// The PNG file at `name` read into the raster. The raster takes its part of the window's block on the first read.
// 1, or 0 with a notice of why and the raster's pixels as they were
EMBED_INLINE int theme_image_read(const ThemeImageCfg *args, const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int read = 1;
    if (s_theme_image.raster.pixels == EMBED_NULL)
    {
        read = EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_theme_image.raster, .width = args->width_max,
                          .height = args->height_max, .part = BLOCK_THEME_IMAGE) &&
               (s_theme_image.raster.pixels != EMBED_NULL);
        s_theme_image.raster.width = 0u;
        s_theme_image.raster.height = 0u;
        if (!read)
        {
            s_theme_image.raster.pixels = EMBED_NULL;
            command_line_message_put(&(MessageCfg){.id = "archive-path.not-enough-memory",
                                                   .out = &err_msg,
                                                   .names = (const char *const[]){"what"},
                                                   .values = (const char *const[]){name},
                                                   .count = 1u});
        }
    }
    if (!read)
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : name, .failed = 1});
        return 0;
    }
    if (!cli_theme_image_read(&(CliThemeImageCfg){.path = name,
                                                  .raster = &s_theme_image.raster,
                                                  .width_max = args->width_max,
                                                  .height_max = args->height_max}))
    {
        return 0;
    }
    VerbaLinea path = {s_theme_image.path, EMBED_SIZEOF(s_theme_image.path), 0ULL};
    mmgr_line_put(&path, name);
    (void)mmgr_line_finish(&path);
    return 1;
}

void theme_image_follow(const ThemeImageCfg *args)
{
    const CliTheme *const theme = cli_theme_commands_displayed();
    const char *const image = (theme != EMBED_NULL) ? theme->image : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = image, .other = s_theme_image.path, .cap = CLI_THEME_IMAGE}))
    {
        return;
    }
    if ((image[0] == '\0') || !theme_image_read(args, image))
    {
        if (image[0] == '\0')
        {
            EMBED_CALL(block_part.given, BlockPartCfg, .part = BLOCK_THEME_IMAGE, .segment = 0u);
            s_theme_image.raster.pixels = EMBED_NULL;
        }
        s_theme_image.raster.width = 0u;
        s_theme_image.raster.height = 0u;
        VerbaLinea path = {s_theme_image.path, EMBED_SIZEOF(s_theme_image.path), 0ULL};
        mmgr_line_put(&path, image);
        (void)mmgr_line_finish(&path);
    }
}

const Raster *theme_image_raster(const ThemeImageCfg *args)
{
    (void)args;
    return &s_theme_image.raster;
}

const char *theme_image_path(const ThemeImageCfg *args)
{
    (void)args;
    return s_theme_image.path;
}

void theme_image_reset(const ThemeImageCfg *args)
{
    (void)args;
    s_theme_image.raster = (Raster){0};
    s_theme_image.path[0] = '\0';
}
