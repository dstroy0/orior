// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_effect.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_EFFECT_H
#define CODE_SYMBOLS_EFFECT_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/sift.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "embed_dispatch_layout.h"
#include "symbols_calls.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

// the bytes of the walk's texts at the max scale
#define CLI_EFFECT_TEXT_CAPACITY (8ULL << 20u)

// A branch that a sifted walk reads: its bytes and how many. Also the byte that each line starts at, with a last entry
// one past the end. Also how many lines, and for each line whether the read lexes it and whether it declares a name
// that the walk sifts for
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long *start;
    unsigned int lines;
    unsigned char *taken;
    unsigned char *declares;
    unsigned char *named;
} CliEffectSifted;

typedef struct
{
    CliEffect *effect;
    const char *path;
    CliEffectSifted *sifted;
    const unsigned char *marked;
    CliLeafRead *read;
    Declared each;
    void *context;
    unsigned long long at;
    unsigned int line;
    unsigned int upto;
    int starting;
    const char *name;
    unsigned long long length;
    const char *bytes;
    unsigned long long size;
} EffectSiftCtx;

// the branch at `path`, `size` bytes of `text`, read as a sifted walk reads it into `read`. The sift finds each mark of
// the grammar that opens a directive, and each place where a name that the walk sifts for is whole. The code lexes only
// those lines, and the view's lines where the walk starts from this branch. There it takes a name's hits only above
// `upto`. The code reads each line that declares a name that the walk sifts for on to the statement's end. Every
// declaration that the lines name goes to `each` at its line: 1, or 0 where the cells or the grammar refused it
int symbols_effect_sift_read(const EffectSiftCtx *args);

// the names that the view's lines of the branch that the walk starts from hold, put among those that the walk sifts
// for. That is each leaf that its grammar names a name or a type, but not one that declares, and not a string's or a
// comment's. The code lexes the lines alone and lets them go
void symbols_effect_sift_view_names(const EffectSiftCtx *args);

// the least scale whose lists and texts fit what `effect` put in them
unsigned int symbols_effect_scale_held(const CliEffect *effect);

#endif
