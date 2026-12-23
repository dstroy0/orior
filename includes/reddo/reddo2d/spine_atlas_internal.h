// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_atlas_internal.h: what the sources of the atlas share. The walks of the lines call the read of one line and the
// test of a pair. Both sources call the test of a name in quotes. The atlas's own sources alone include this (atlas.c,
// atlas_read.c)
#ifndef REDDO2D_SPINE_ATLAS_INTERNAL_H
#define REDDO2D_SPINE_ATLAS_INTERNAL_H
#include "atlas.h"

// where the keys of a line go: before any page, to the last page, or to the last region
#define ATLAS_IN_NONE 0u
#define ATLAS_IN_PAGE 1u
#define ATLAS_IN_REGION 2u

typedef struct AtlasLineCfg AtlasLineCfg;

// whether the `length` bytes at `text`, with no blank at their ends, are a name in double quotes, which can hold a `:`
EMBED_INLINE int atlas_quoted(const char *text, unsigned int length)
{
    return (length >= 2u) && (text[0] == '"') && (text[length - 1u] == '"');
}

// The line of `length` bytes at `text`, without blanks at its ends, put into `atlas`. The line begins at the byte `at`
// of the text of the atlas, and `line` is its number. `blank` is 1 after a blank line, where a name begins a page. `in`
// holds where the keys go, and `head` the line of the last name. The call moves both on at each name. The answer is
// REDDO2D_READ, or a refusal of the format
unsigned int atlas_line_read(const AtlasLineCfg *args);
// Whether the line of `length` bytes at `text`, without blanks at its ends, is a pair where the keys go to `in`. The
// read of the line asks the same, and so the count of the pairs is the count that the read puts
int atlas_line_paired(const AtlasLineCfg *args);

struct AtlasLineCfg
{
    Reddo2dAtlas *atlas;
    unsigned int *in;
    unsigned int *head;
    const char *text;
    unsigned int length;
    unsigned int at;
    unsigned int line;
    int blank;
};

#endif
