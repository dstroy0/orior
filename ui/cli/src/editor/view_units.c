// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_units.c: the calls of view_units.h, with the steps that only they take
#include "view_units.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
#include "pages.h"
#include "view_edits.h"
#include "view_types.h"
#include "vim.h"

EMBED_INLINE int view_unit_small(const ViewCtx *args);
EMBED_INLINE int view_unit_capital(const ViewCtx *args);
EMBED_INLINE unsigned int view_unit_case_paired(const ViewCtx *args);

// A view's lists live in movable cells, which the mover sorts down. A read copies a record by value, and a write puts
// it back. `count` records of `size` bytes copied from `cell` into a temporary cell, NULL where there are none or no
// cell is there. The caller gives the copy back
void *view_cell_copy(const ViewCtx *args)
{
    if ((args->entry == NULL) || (args->count == 0ULL))
    {
        return NULL;
    }
    void *const copy = g_platform_guard->temporary_buf_alloc(args->count * args->size, g_views_owner);
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry, .dst = copy, .bytes = args->count * args->size});
    }
    return copy;
}

// A kept edit's text put in, where `put` is 1, else the text it took out, copied with its zero into a temporary cell.
// Returns the cell, or NULL where no cell is there to take. The caller gives it back
char *view_edit_text_copy(const ViewCtx *args)
{
    const unsigned long long length = args->put ? args->retained->append_length : args->retained->consumed_length;
    const unsigned long long offset =
        sizeof(*args->retained) + (args->put ? 0ULL : args->retained->append_length + 1ULL);
    char *const copy = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_views_owner);
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry, .offset = offset, .dst = copy, .bytes = length + 1ULL});
    }
    return copy;
}

// The units of the line read last copied into a temporary cell with a zero unit after them, NULL where no cell is
// there. The caller gives the copy back
unsigned short *view_units_copy(const ViewCtx *args)
{
    unsigned short *const copy =
        g_platform_guard->temporary_buf_alloc((args->view_read->line_length + 1ULL) * sizeof(*copy), g_views_owner);
    if (copy == NULL)
    {
        return NULL;
    }
    if (args->view_read->line_length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->view_read->line_units, .dst = copy, .bytes = args->view_read->line_length * sizeof(*copy)});
    }
    copy[args->view_read->line_length] = 0u;
    return copy;
}

// the first character of the string node `node` as a unit, 0 where the node is no string or it is empty
unsigned int view_character_get(const ViewCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = node, .length_pointer = &length);
    unsigned long long consumed = 0ULL;
    return ((text != NULL) && (length != 0ULL)) ? EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text,
                                                             .size = length, .at = 0ULL, .length = &consumed)
                                                : 0u;
}

// 1 where the units from `from_u64` to before `to_u64` of `units_read` are spaces and tabs alone. They go into a
// temporary cell as UTF-8, and a span of blanks measures them there
int view_units_blank(const ViewCtx *args)
{
    const unsigned long long count = args->to_u64 - args->from_u64;
    if (count == 0ULL)
    {
        return 1;
    }
    // a unit is three bytes of UTF-8 at max
    const unsigned long long bytes = (3ULL * count) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_views_owner);
    if (text == NULL)
    {
        return 0;
    }
    VerbaLinea written = {text, bytes, 0ULL};
    EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &written,
               .units = args->units_read + args->from_u64, .count = count);
    const int blank = cellul.span(&(CatenaFinitaCfg){.src = text, .cap = written.at, .other = " \t"}) == written.at;
    g_platform_guard->buf_release(text, g_views_owner);
    return blank;
}

// The units of the line `line` into a temporary cell, and their count into `capacity_pointer`. A paged text reads
// the line through the pages. The caller gives the cell back. The call gives NULL where no cell is there
unsigned short *view_units_alloc(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    *args->capacity_pointer = 0ULL;
    if (view->paged)
    {
        const char *text = NULL;
        unsigned long long count = 0ULL;
        char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = view->key, .from = args->line,
                                      .to = args->line + 1ULL, .line = &text, .count = &count, .owner = g_views_owner);
        unsigned short *units = NULL;
        if ((cell != NULL) && (count != 0ULL))
        {
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
            units = g_platform_guard->temporary_buf_alloc((size + 1ULL) * sizeof(*units), g_views_owner);
            if (units != NULL)
            {
                *args->capacity_pointer = EMBED_CALL(view_units_get, ViewCtx, .text = text, .size = size,
                                                     .units = units, .capacity = size + 1ULL);
            }
        }
        g_platform_guard->buf_release(cell, g_views_owner);
        return units;
    }
    // the line's count first, then its units, each read as a job of the store
    unsigned long long length = 0ULL;
    if (EMBED_CALL(document_line_units, DocumentLineUnitsCfg, .key = view->key, .line = args->line, .count = &length,
                   .dst = NULL, .capacity = 0ULL, .from = 0ULL) == 0ULL)
    {
        return NULL;
    }
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc((length + 1ULL) * sizeof(*units), g_views_owner);
    if (units != NULL)
    {
        unsigned long long count = 0ULL;
        (void)EMBED_CALL(document_line_units, DocumentLineUnitsCfg, .key = view->key, .line = args->line,
                         .count = &count, .dst = units, .capacity = length, .from = 0ULL);
        *args->capacity_pointer = (count < length) ? count : length;
    }
    return units;
}

// `size` bytes of UTF-8 as UTF-16 units into `units`, `capacity` of them: their count, a character past the basic plane
// two units
unsigned long long view_units_get(const ViewCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    unsigned long long count = 0ULL;
    while ((at < size) && (count < args->capacity))
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text, .size = size,
                                                  .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        if (character >= 0x10000u)
        {
            // Each caller gives a unit of room for each byte, and a character past the basic plane takes four bytes
            // and two units. The check keeps the units inside their room for a caller that gives less
            if (count + 2ULL > args->capacity) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
            {
                break; // GCOVR_EXCL_LINE
            }
            // a character past the basic plane as its two surrogates, each a unit
            args->units[count] = (unsigned short)(0xd800u + ((character - 0x10000u) >> 10u));
            args->units[count + 1ULL] = (unsigned short)(0xdc00u + ((character - 0x10000u) & 0x3ffu));
            count += 2ULL;
        }
        else
        {
            // a character of the basic plane is one unit
            args->units[count] = (unsigned short)character;
            count += 1ULL;
        }
    }
    return count;
}

// whether a unit is a character of a word
int view_word_unit(const ViewCtx *args)
{
    return (args->unit == '_') || EMBED_CALL(text_table.alphanumeric, TextCfg, .character = args->unit);
}

int view_blank_unit(const ViewCtx *args)
{
    return (args->unit == ' ') || (args->unit == '\t');
}

// the place `bytes` bytes of UTF-8 `text` end at when they begin at `from`
Position view_position_end(const ViewCtx *args)
{
    const char *text = args->text;
    Position place = args->from;
    unsigned long long start = 0ULL;
    for (unsigned long long at = 0ULL; at < args->bytes; at += 1ULL)
    {
        if (text[at] == '\n')
        {
            place.line += 1ULL;
            start = at + 1ULL;
        }
    }
    const unsigned long long units =
        EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = text + start, .size = args->bytes - start);
    place.col = (place.line == args->from.line) ? args->from.col + units : units;
    return place;
}

// whether a unit is a small character of a run of Latin-1, Greek or Cyrillic whose capitals are 0x20 before its small
// characters
EMBED_INLINE int view_unit_small(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    // Explicit cast reads the byte as its code point
    return ((unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)unit})) ||
           ((unit >= 0xe0u) && (unit <= 0xfeu) && (unit != 0xf7u)) ||
           ((unit >= 0x3b1u) && (unit <= 0x3c9u) && (unit != 0x3c2u)) || ((unit >= 0x430u) && (unit <= 0x44fu));
}

// whether a unit is a capital of a run of Latin-1, Greek or Cyrillic whose small characters are 0x20 after its capitals
EMBED_INLINE int view_unit_capital(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    // Explicit cast reads the byte as its code point
    return ((unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)unit})) ||
           ((unit >= 0xc0u) && (unit <= 0xdeu) && (unit != 0xd7u)) || ((unit >= 0x391u) && (unit <= 0x3a9u)) ||
           ((unit >= 0x410u) && (unit <= 0x42fu));
}

// A unit of Latin Extended-A, which pairs each capital with the character after it, an even or an odd capital by its
// run. It goes into capitals where `upper`, else into small characters, and any other unit stays as it is
EMBED_INLINE unsigned int view_unit_case_paired(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    const int even_run = ((unit >= 0x100u) && (unit <= 0x137u)) || ((unit >= 0x14au) && (unit <= 0x177u));
    const int odd_run = ((unit >= 0x139u) && (unit <= 0x148u)) || ((unit >= 0x179u) && (unit <= 0x17eu));
    if (!even_run && !odd_run)
    {
        return unit;
    }
    const int capital = even_run ? ((unit & 1u) == 0u) : ((unit & 1u) == 1u);
    if (args->upper && !capital)
    {
        return unit - 1u;
    }
    if (!args->upper && capital)
    {
        return unit + 1u;
    }
    return unit;
}

// A character in its other case: with `upper` its capital, else its small character. This covers the characters of
// ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic, and any other stays as it is. Each stays as many bytes of UTF-8
// as it was
unsigned int view_unit_case(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    if (args->upper && EMBED_CALL(view_unit_small, ViewCtx, .unit = unit))
    {
        return unit - 0x20u;
    }
    if (!args->upper && EMBED_CALL(view_unit_capital, ViewCtx, .unit = unit))
    {
        return unit + 0x20u;
    }
    if (args->upper && (unit >= 0x450u) && (unit <= 0x45fu))
    {
        return unit - 0x50u;
    }
    if (!args->upper && (unit >= 0x400u) && (unit <= 0x40fu))
    {
        return unit + 0x50u;
    }
    return EMBED_CALL(view_unit_case_paired, ViewCtx, .unit = unit, .upper = args->upper);
}

// whether a unit is a character, and whether it carries a title's word on, a character, a digit or an apostrophe
int view_unit_character(const ViewCtx *args)
{
    // Explicit cast reads the byte as its code point
    return EMBED_CALL(text_table.alphanumeric, TextCfg, .character = args->unit) &&
           !((args->unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->unit}));
}

int view_unit_word_on(const ViewCtx *args)
{
    return EMBED_CALL(text_table.alphanumeric, TextCfg, .character = args->unit) || (args->unit == '\'') ||
           (args->unit == 0x2019u);
}
