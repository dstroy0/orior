// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_minimal.h: the JavaScript form and the Minimal form of JSON that libGDX and Spine read, made JSON. In those
// forms a name or a value can go with no quotes. A line end can take the place of a `,`, and a `,` can stand at the end
// of a list. A text can have comments, from `//` to the end of a line and from `/*` to `*/`. A `pack.json` of Spine has
// that form.
//
// Each line of the text stays on its line. Thus a reader of the JSON gives the line of the first text (json_minimal.c)
#ifndef REDDO2D_JSON_MINIMAL_H
#define REDDO2D_JSON_MINIMAL_H
#include "../../platform/platform.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dJsonMinimalCfg Reddo2dJsonMinimalCfg;

// The `length` bytes at `text` put on `text_out` as JSON. A value with no quotes is a number, `true`, `false` or `null`
// where it reads as one, and else a string. A name with no value has `null`. The answer is REDDO2D_READ, or one of
// these refusals at the line in `line_out`:
// - REDDO2D_MARKUP for a bracket that closes another one, a string or a comment with no end, or a value where a name
//   goes.
// - REDDO2D_RANGE for brackets deeper than 64 levels.
// - REDDO2D_TOO_LARGE past the bound of `text_out`
unsigned int reddo2d_json_minimal_put(const Reddo2dJsonMinimalCfg *args);

struct Reddo2dJsonMinimalCfg
{
    const char *text;
    embed_word length;
    PlatformText *text_out;
    unsigned int *line_out;
};

typedef struct
{
    unsigned int (*put)(const Reddo2dJsonMinimalCfg *args);
} Reddo2dJsonMinimalNs;
EMBED_TABLE_LAYOUT(Reddo2dJsonMinimalNs, put);
EMBED_TABLE_STORAGE Reddo2dJsonMinimalNs reddo2d_json_minimal EMBED_UNUSED = {
    .put = reddo2d_json_minimal_put,
};

#endif
