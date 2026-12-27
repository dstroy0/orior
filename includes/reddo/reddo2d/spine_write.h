// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write.h: the export of a skeleton of reddo2d as the JSON or the binary of Spine. The ruleset of a version of
// Spine gives each member, each sign and each default of that version (rules.h, rulesets/spine4_2.rrs). The export
// walks the skeleton and writes the rows of the ruleset (spine_write.c, spine_write_row.c, spine_write_animation.c).
// The binary `.skel` is the bytes of that JSON by the records `bytes` of the ruleset (spine_pack.c, spine_pack_field.c,
// spine_pack_key.c).
//
// A name of a bone or a `slot` in Spine is one link, and it names one record. The export takes the last link of the
// chain. Where two records have that link, each takes the link before it too, with a `-` between them
#ifndef REDDO2D_SPINE_WRITE_H
#define REDDO2D_SPINE_WRITE_H
#include "../../platform/platform.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "rules.h"
#include "skeleton.h"

typedef struct Reddo2dSpineWriteCfg Reddo2dSpineWriteCfg;

// The formats of the JSON, as the setting Format of Spine gives them:
// - JSON is the standard, with each name and each text in quotes.
// - JavaScript has quotes round a name only where JavaScript needs them.
// - Minimal has no quotes round most names and texts. Only a lenient parser reads it, such as the one of libGDX
#define REDDO2D_DATA_JSON 0u
#define REDDO2D_DATA_JAVASCRIPT 1u
#define REDDO2D_DATA_MINIMAL 2u

// The skeleton `skeleton_read` written onto `text_out` as the JSON of the version of `rules_read`. Where `pretty` is 1,
// each member has a line of its own, as Pretty print of Spine gives it. `data_format` is one of the formats
// above. Where `essential` is 1, the values that the ruleset marks as `nonessential` stay out.
//
// Where `notes_out` is not EMBED_NULL, a thing that the version does not hold stays out. One note goes on that text for
// each name of a record, as `<line>: <text>`. `newest_read` is then the ruleset of the newest version, for the defaults
// (spine_write_lost.c).
//
//
// The names and the order of the keys take cells of the temporary tier from `owner`, and give them back before the call
// returns. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_UNKNOWN for a region of inline shapes. With an EMBED_NULL `notes_out` it is also for a thing that the
// version does
//   not hold.
// - REDDO2D_TWICE for two bones or two `slot` records whose whole chains give one name.
// - REDDO2D_TEXT_LONG for a name past REDDO2D_CHAIN_BYTES.
// - REDDO2D_WORD_COUNT for a path with no `lengths`, which Spine needs.
// - REDDO2D_TOO_LARGE for a text past the bound of `text_out`, and REDDO2D_NO_CELL.
//
// The line of the refusal in the text of the skeleton goes into `line_out`, 0 for a refusal that names no line. A
// refusal cuts `text_out` back to its size at the call
unsigned int reddo2d_spine_written(const Reddo2dSpineWriteCfg *args);
// The skeleton `skeleton_read` written onto `text_out` as the binary `.skel` of the version of `rules_read`. The JSON
// of the call above lies on a text of its own up to the return, in the standard format. The answer is one of the call
// above, or one of these refusals, which name no line:
// - REDDO2D_UNKNOWN for a ruleset with no bytes, a word with no code, and a default skin that names bones.
// - REDDO2D_RANGE for a number that its form does not hold. It is also for a mesh whose triangles do not agree with its
//   hull, as the binary gives no count of them.
// - REDDO2D_NAME_UNKNOWN for a name that no record has
unsigned int reddo2d_spine_packed(const Reddo2dSpineWriteCfg *args);

struct Reddo2dSpineWriteCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dRules *rules_read;
    PlatformText *text_out;
    const CellOwner *owner;
    unsigned int *line_out;
    int pretty;
    unsigned int data_format;
    int essential;
    const Reddo2dRules *newest_read;
    PlatformText *notes_out;
};

typedef struct
{
    unsigned int (*written)(const Reddo2dSpineWriteCfg *args);
    unsigned int (*packed)(const Reddo2dSpineWriteCfg *args);
} Reddo2dSpineWriteNs;
EMBED_TABLE_LAYOUT(Reddo2dSpineWriteNs, written, packed);
EMBED_TABLE_STORAGE Reddo2dSpineWriteNs reddo2d_spine_write EMBED_UNUSED = {
    .written = reddo2d_spine_written,
    .packed = reddo2d_spine_packed,
};

#endif
