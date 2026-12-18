// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_atlas_internal.h: what the sources of the atlas share. That is the read of one line, which the walk of the
// lines calls. The atlas's own sources alone include this (atlas.c, atlas_read.c)
#ifndef REDDO2D_SPINE_ATLAS_INTERNAL_H
#define REDDO2D_SPINE_ATLAS_INTERNAL_H
#include "atlas.h"

// where the keys of a line go: before any page, to the last page, or to the last region
#define ATLAS_IN_NONE 0u
#define ATLAS_IN_PAGE 1u
#define ATLAS_IN_REGION 2u

typedef struct AtlasLineCfg AtlasLineCfg;

// The line of `length` bytes at `text`, without blanks at its ends, put into `atlas`. `blank` is 1 after a blank line,
// where a name begins a page. `in` holds where the keys go, and the call moves it on at each name. The answer is
// REDDO2D_READ, or a refusal of the format
unsigned int atlas_line_read(const AtlasLineCfg *args);

struct AtlasLineCfg
{
    Reddo2dAtlas *atlas;
    unsigned int *in;
    const char *text;
    unsigned int length;
    int blank;
};

#endif
