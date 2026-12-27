// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_usages.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_USAGES_H
#define CODE_SYMBOLS_USAGES_H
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

// One leaf of the name that a walk noted: its line, its span in UTF-16 units, and its line's text. Also a place among
// the texts, and how many bytes. Also the definition in effect there, its path a place among the paths, JSON_NONE
// for none, and its line. Then whether the function region it is in declares the name a local or a parameter. Last,
// that region's first leaf, JSON_NONE where it is in none
typedef struct
{
    unsigned int line;
    unsigned int from;
    unsigned int to;
    unsigned int region;
    unsigned long long text;
    unsigned long long length;
    unsigned int defined;
    unsigned int defined_line;
    int local;
} CliUsageNoted;

// The usages in the read: the name and its length. Also each walk's notes, their lines' texts and the definitions'
// paths, and the regions of the branch noted last, each a line. Last, that branch's leaves, and whether the cells
// refused a note. `scale` is the max scale that a walk with these notes needed, and the next one starts there
typedef struct
{
    const char *name;
    unsigned long long length;
    PlatformText notes;
    PlatformText texts;
    PlatformText paths;
    PlatformText regions;
    const CliLeafRead *read;
    unsigned int noted;
    unsigned int region_count;
    int refused;
    unsigned int scale;
} CliUsages;

typedef struct
{
    const CliUsages *usages;
    unsigned int at;
    CliUsages *usages_out;
    const CliLeafRead *read;
    unsigned int leaf;
    const char *path;
    const char *text;
    unsigned long long size;
    VerbaLinea *err_msg;
    const CliUsageNoted *one;
    const char *defined;
    unsigned int line;
    unsigned int region;
    CodeUsage each;
    void *context;
    OpenText open_text;
    void *open_text_context;
    unsigned long long *size_pointer;
    int *mapped;
    char *text_out;
    int mapped_value;
    unsigned int col;
    char *name;
    PlatformText *paths;
    int across;
    int definition;
} SymbolsUsagesCtx;

// the note at `at` of those read
CliUsageNoted symbols_usages_note_at(const SymbolsUsagesCtx *args);

// a leaf of the name that a walk passes, noted with the definition in effect there, its line's text and its span. Also
// whether a local of the function region it is in shadows it
void symbols_usages_note(const CliEffectNotedCfg *args);

// each note of the branch at `path` passed on as a usage where it is in the region `region` of a local. Else the call
// passes it on where a local does not shadow it, and its definition is `defined` at `line`
void symbols_usages_dispatch(const SymbolsUsagesCtx *args);

// the first note of the branch at `path`, passed on as the definition. It is the first in the region `region` of a
// local, else the first on the line `line` whose definition is `defined` at `line`. The call returns whether one was
// there
int symbols_usages_first_dispatch(const SymbolsUsagesCtx *args);

// the name that the leaf at `line`, `col` names in `size` bytes of `text`, read in the language of the file at `path`.
// It goes into `name`, sized for NAME_MAX_LEN. The call returns its length, 0 where the place names no name
unsigned long long symbols_usages_name_at(const SymbolsUsagesCtx *args);

#endif
