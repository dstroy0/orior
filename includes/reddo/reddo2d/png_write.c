// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_write.c: the page of an atlas through the write of a PNG file (formats/png/png_write.h), with the answers of
// reddo2d
#include "png_write.h"

unsigned long long reddo2d_png_bound(const Reddo2dPngCfg *args)
{
    return EMBED_CALL(formats_png_write.bound, PngWriteCfg, .width = args->width, .height = args->height);
}

unsigned int reddo2d_png_written(const Reddo2dPngCfg *args)
{
    static const unsigned int s_answers[4] = {[PNG_WRITTEN] = REDDO2D_READ,
                                              [PNG_WRITE_RANGE] = REDDO2D_RANGE,
                                              [PNG_WRITE_LARGE] = REDDO2D_TOO_LARGE,
                                              [PNG_WRITE_NO_CELL] = REDDO2D_NO_CELL};
    return s_answers[EMBED_CALL(formats_png_write.written, PngWriteCfg, .width = args->width, .height = args->height,
                                .raster = args->raster, .out = args->out, .room = args->room,
                                .size_out = args->size_out, .level = args->level) %
                     4u];
}
