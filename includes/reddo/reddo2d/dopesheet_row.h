// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_row.h: the words of a row of the Dopesheet and of the Graph, as Spine shows them, and the item that a row
// is of. The calls hold no state (dopesheet_row.c)
#ifndef REDDO2D_DOPESHEET_ROW_H
#define REDDO2D_DOPESHEET_ROW_H
#include "dopesheet.h"

typedef struct Reddo2dDopesheetRowCfg Reddo2dDopesheetRowCfg;

// The record that has the keys of `target` under it, a place of the table of names. The keys of a `slot` go under its
// bone, and the keys of a constraint under its first bone. The keys of each global constraint go under
// REDDO2D_DOPESHEET_EVERY. Each other place has its keys under itself
unsigned int reddo2d_dopesheet_row_owner(const Reddo2dDopesheetRowCfg *args);
// The record of the whole name `name`, a place of the table of names or REDDO2D_DOPESHEET_EVERY. REDDO2D_NONE where
// none has it
unsigned int reddo2d_dopesheet_row_found(const Reddo2dDopesheetRowCfg *args);
// The item of the key `key_read` of the animation `animation`, a place of the table of names. The keys of the draw
// order have REDDO2D_DOPESHEET_DRAW_ORDER, and those of a folder of it REDDO2D_DOPESHEET_FOLDER of the first of them
unsigned int reddo2d_dopesheet_row_item(const Reddo2dDopesheetRowCfg *args);
// The place in the table of attachments of the attachment that the key `key_read` keys, for a deform key and a sequence
// key. REDDO2D_NONE for each other key, and for a key with no such attachment
unsigned int reddo2d_dopesheet_row_attachment(const Reddo2dDopesheetRowCfg *args);
// The words that the row `row` shows onto `out`. The overview has the name of the animation. A record has its name
// without its parents. A timeline of a bone has its word alone, as in `Rotate`. Each other timeline has
// its item after its word, as in `Attach: mouth`.
//
// `part` is the name of one curve of the timeline, or EMBED_NULL. It goes after the word
void reddo2d_dopesheet_row_named(const Reddo2dDopesheetRowCfg *args);
// The whole name of the item of the row `row` onto `out`, nothing for the overview. A deform row and a sequence row
// have their `slot`, their attachment and their skin
void reddo2d_dopesheet_row_whole(const Reddo2dDopesheetRowCfg *args);
// The line of the statement of the item of the row `row`: the bone, the `slot`, the attachment, the constraint or the
// event. The overview has the line of the animation, and the draw order has 0
unsigned int reddo2d_dopesheet_row_line(const Reddo2dDopesheetRowCfg *args);

struct Reddo2dDopesheetRowCfg
{
    const Reddo2dSkeleton *skeleton_read;
    unsigned int animation;
    unsigned int target;
    const Reddo2dKey *key_read;
    const Reddo2dDopesheetRow *row;
    const char *part;
    const char *name;
    VerbaLinea *out;
};

typedef struct
{
    unsigned int (*owner)(const Reddo2dDopesheetRowCfg *args);
    unsigned int (*item)(const Reddo2dDopesheetRowCfg *args);
    unsigned int (*attachment)(const Reddo2dDopesheetRowCfg *args);
    void (*named)(const Reddo2dDopesheetRowCfg *args);
    void (*whole)(const Reddo2dDopesheetRowCfg *args);
    unsigned int (*line)(const Reddo2dDopesheetRowCfg *args);
    unsigned int (*found)(const Reddo2dDopesheetRowCfg *args);
} Reddo2dDopesheetRowNs;
EMBED_TABLE_LAYOUT(Reddo2dDopesheetRowNs, owner, item, attachment, named, whole, line, found);
EMBED_TABLE_STORAGE Reddo2dDopesheetRowNs reddo2d_dopesheet_row EMBED_UNUSED = {
    .owner = reddo2d_dopesheet_row_owner,
    .item = reddo2d_dopesheet_row_item,
    .attachment = reddo2d_dopesheet_row_attachment,
    .named = reddo2d_dopesheet_row_named,
    .whole = reddo2d_dopesheet_row_whole,
    .line = reddo2d_dopesheet_row_line,
    .found = reddo2d_dopesheet_row_found,
};

#endif
