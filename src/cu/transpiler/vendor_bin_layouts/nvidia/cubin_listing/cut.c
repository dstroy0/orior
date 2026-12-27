// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cut.c: a cubin's listing cut into each kernel's, every label a kernel's lines name put as the offset it is at
#include "../../../../../../includes/platform/platform.h"
#include "../cubin_listing.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

// the offset that a label carries before the cut reads the instruction that it is before
#define CUBIN_LABEL_UNSET (~0ULL)

// one line of a code section the cut retains: where it lies in the listing, and the offset the vendor printed for it
typedef struct
{
    embed_word begin;
    embed_word end;
    unsigned long long offset;
} CubinLine;

// one label of a code section: its name where it lies in the listing, and the offset of the instruction after it
typedef struct
{
    embed_word begin;
    embed_word length;
    unsigned long long offset;
} CubinLabel;

// The lines and the labels of the section that the cut is in. The cut takes each once, at the count of the lines of the
// listing, and keeps them over the whole cut. No section holds more lines or labels than the listing holds lines
typedef struct
{
    CubinLine *lines;
    embed_word line_count;
    CubinLabel *labels;
    embed_word label_count;
} CubinSection;

// The most bytes that the cut's text holds for a listing of `length` bytes. A label of three bytes or more becomes
// eighteen bytes or fewer. A note of four bytes or more becomes one space. Each line gives one newline or fewer
#define CUBIN_CUT_MAX(length_) (((unsigned long long)(length_) * 6ULL) + 1ULL)

// `size` bytes at `bytes` added to the end of the cut's text: 1, or 0 where the text passes its max
static int cubin_text_added(CubinListingCut *cut, const char *bytes, embed_word size)
{
    return mmgr_line_put_n(&cut->text.line, bytes, size) == size;
}

// 1 where `c` is a space or a tab
static int cubin_blank(char c)
{
    return (c == ' ') || (c == '\t');
}

// the value of the hex digit `c`, or 16 where it is none
static unsigned int cubin_hex(char c)
{
    // Explicit casts read the byte as its code point, and the folded letter as a count from 'a'
    const embed_u8 code = (embed_u8)c;
    return !EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_HEX, .byte = code) ? 16u
           : EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = code)
               ? (unsigned int)(code - '0')
               : (unsigned int)(EMBED_CALL(ascii.lower, AsciiCfg, .byte = code) - 'a') + 10u;
}

// 1 where the line from `begin` to `end` is an instruction, its first word past its space a block comment of hex, the
// hex its offset through `offset`
static int cubin_instruction_line(const char *listing, embed_word begin, embed_word end, unsigned long long *offset)
{
    embed_word at = begin;
    at += (at < end) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &listing[at], .cap = end - at, .other = " \t")
                     : 0u;
    if (((at + 2u) >= end) || (listing[at] != '/') || (listing[at + 1u] != '*'))
    {
        return 0;
    }
    at += 2u;
    unsigned long long value = 0ULL;
    embed_word digits = 0u;
    while ((at < end) && (cubin_hex(listing[at]) < 16u))
    {
        value = (value << 4u) | cubin_hex(listing[at]);
        digits += 1u;
        at += 1u;
    }
    if ((digits == 0u) || ((at + 1u) >= end) || (listing[at] != '*') || (listing[at + 1u] != '/'))
    {
        return 0;
    }
    *offset = value;
    return 1;
}

// 1 where the line from `begin` to `end` is a label: no space before it, no space in it, and a `:` its last
static int cubin_label_line(const char *listing, embed_word begin, embed_word end)
{
    if ((end <= (begin + 1u)) || (listing[end - 1u] != ':'))
    {
        return 0;
    }
    // a label is one word: no blank before its colon
    const embed_word word = (end - 1u) - begin;
    return (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &listing[begin], .cap = word, .other = " \t") == word)
               ? 1
               : 0;
}

// the name of the code section that a `.section` line from `begin` to `end` opens, past `.text.` and short of its first
// `,`, through `name` and `length`. The return is 1, or 0 where it opens no code section
static int cubin_code_section(const char *listing, embed_word begin, embed_word end, embed_word *name,
                              embed_word *length)
{
    static const char s_section[] = ".section";
    static const char s_code[] = ".text.";
    embed_word at = begin;
    at += (at < end) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &listing[at], .cap = end - at, .other = " \t")
                     : 0u;
    // `.section` and a space: `.sectioninfo` and `.sectionflags` open no section
    if (((end - at) <= (EMBED_SIZEOF(s_section) - 1u)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = listing + at, .other = s_section,
                    .bytes = EMBED_SIZEOF(s_section) - 1u) != 0) ||
        !cubin_blank(listing[at + (EMBED_SIZEOF(s_section) - 1u)]))
    {
        return 0;
    }
    at += EMBED_SIZEOF(s_section) - 1u;
    at += (at < end) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &listing[at], .cap = end - at, .other = " \t")
                     : 0u;
    if (((end - at) < (EMBED_SIZEOF(s_code) - 1u)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = listing + at, .other = s_code, .bytes = EMBED_SIZEOF(s_code) - 1u) !=
         0))
    {
        *length = 0u;
        return 1;
    }
    at += EMBED_SIZEOF(s_code) - 1u;
    // the name up to its comma or its blank, inside the end
    const embed_word last = (at < end) ? at + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &listing[at],
                                                         .cap = end - at, .other = ", \t")
                                       : at;
    *name = at;
    *length = last - at;
    return 1;
}

// the place past the `*)` that ends a note begun before `from`, searched up to `end`, or EMBED_NULL where none ends it
static const char *cubin_note_end(const char *listing, embed_word from, embed_word end)
{
    const char *const close = (from < end) ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = listing + from,
                                                        .cap = end - from, .other = "*)", .other_len = 2u)
                                           : EMBED_NULL;
    return (close != EMBED_NULL) ? (close + 2) : EMBED_NULL;
}

// the section's retained lines written into the cut as kernel `kernel`'s listing, each label they name put as its
// offset
static int cubin_section_written(const char *listing, CubinSection *section, unsigned int kernel, CubinListingCut *cut)
{
    // a label after the last instruction is at the end of the code
    const unsigned long long end_offset =
        (section->line_count != 0u) ? (section->lines[section->line_count - 1u].offset + 16ULL) : 0ULL;
    for (embed_word at = 0u; at < section->label_count; at += 1u)
    {
        section->labels[at].offset =
            (section->labels[at].offset == CUBIN_LABEL_UNSET) ? end_offset : section->labels[at].offset;
    }
    cut->start[kernel] = (embed_word)platform_text_size(&cut->text);
    int written_ok = 1;
    for (embed_word line = 0u; written_ok && (line < section->line_count); line += 1u)
    {
        embed_word at = section->lines[line].begin;
        const embed_word end = section->lines[line].end;
        while (written_ok && (at < end))
        {
            const char *const open =
                (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = listing + at, .bytes = end - at, .val = '`');
            embed_word mark = (open != EMBED_NULL) ? (embed_word)(open - listing) : end;
            // a note that the cubin carries for an instruction, `(*"BRANCH_TARGETS ..."*)`, belongs to the container,
            // and is no part of the instruction. It is where a raw read prints one space. The call puts the note and
            // the spaces before it as that space
            const char *const note =
                (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = listing + at, .bytes = mark - at, .val = '(');
            const int noted = (note != EMBED_NULL) && (((embed_word)(note - listing) + 1u) < end) && (note[1] == '*');
            const char *const note_end =
                noted ? cubin_note_end(listing, (embed_word)(note - listing) + 2u, end) : EMBED_NULL;
            if (note_end != EMBED_NULL)
            {
                const embed_word prefix_length =
                    (embed_word)(note - listing) - EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = listing + at,
                                                              .cap = (embed_word)(note - listing) - at, .other = " \t");
                written_ok = cubin_text_added(cut, listing + at, prefix_length - at) && cubin_text_added(cut, " ", 1u);
                at = (embed_word)(note_end - listing);
                continue;
            }
            written_ok = cubin_text_added(cut, listing + at, mark - at);
            at = mark;
            if (!written_ok || (at >= end))
            {
                break;
            }
            // `(<label>): the label put as its offset where the section sets it, the mark retained as printed otherwise
            const char *const close = ((at + 2u) < end) && (listing[at + 1u] == '(')
                                          ? (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = listing + at + 2u,
                                                                     .bytes = end - (at + 2u), .val = ')')
                                          : EMBED_NULL;
            embed_word found = section->label_count;
            const embed_word name = at + 2u;
            const embed_word length = (close != EMBED_NULL) ? ((embed_word)(close - listing) - name) : 0u;
            for (embed_word label = 0u; (close != EMBED_NULL) && (label < section->label_count); label += 1u)
            {
                if ((section->labels[label].length == length) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = listing + section->labels[label].begin,
                                .other = listing + name, .bytes = length) == 0))
                {
                    found = label;
                }
            }
            if (found == section->label_count)
            {
                written_ok = cubin_text_added(cut, listing + at, 1u);
                at += 1u;
                continue;
            }
            char offset[32];
            VerbaLinea formed_line_1 = mmgr_line_over(offset, EMBED_SIZEOF(offset));
            mmgr_line_put(&formed_line_1, "0x");
            mmgr_line_hex(&formed_line_1, section->labels[found].offset, 1u);
            (void)mmgr_line_finish(&formed_line_1);
            const int written = (int)formed_line_1.at;
            written_ok = (written > 0) && cubin_text_added(cut, offset, (embed_word)written);
            at = (embed_word)(close - listing) + 1u;
        }
        written_ok = written_ok && cubin_text_added(cut, "\n", 1u);
    }
    cut->size[kernel] = (embed_word)platform_text_size(&cut->text) - cut->start[kernel];
    cut->found[kernel] = 1;
    return written_ok;
}

// the lines of the `length` bytes at `listing`: one for each newline, and one for the bytes after the last
static embed_word cubin_lines_counted(const char *listing, embed_word length)
{
    embed_word lines = 1u;
    const char *at = listing;
    const char *const end = listing + length;
    while (at < end)
    {
        const char *const newline =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .bytes = (embed_word)(end - at), .val = '\n');
        if (newline == EMBED_NULL)
        {
            break;
        }
        lines += 1u;
        at = newline + 1;
    }
    return lines;
}

int cubin_listing_cut(const char *listing, embed_word length, const char *const *names, unsigned int count,
                      CubinListingCut *cut)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cut, .bytes = EMBED_SIZEOF(*cut), .val = 0);
    // the text grows with each line of the cut, and its reader reads it after the cut returns
    platform_text_begun(&cut->text, CUBIN_CUT_MAX(length), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    cut->start = (embed_word *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(embed_word),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    cut->size = (embed_word *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(embed_word),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    cut->found = (int *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(int), platform_place_g_program_owner,
                                              PLATFORM_TIER_TEMPORARY);
    if ((cut->start == EMBED_NULL) || (cut->size == EMBED_NULL) || (cut->found == EMBED_NULL))
    {
        return 0;
    }
    // the lines of the listing counted first, then the lines and labels of a section taken once at that count. They
    // end with this call: cells of the temporary tier
    const embed_word lines = cubin_lines_counted(listing, length);
    CubinSection section;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &section, .bytes = EMBED_SIZEOF(section), .val = 0);
    section.lines = (CubinLine *)platform_cell_taken(lines * EMBED_SIZEOF(CubinLine), platform_place_g_program_owner,
                                                     PLATFORM_TIER_TEMPORARY);
    section.labels = (CubinLabel *)platform_cell_taken(lines * EMBED_SIZEOF(CubinLabel), platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    unsigned int kernel = count;
    int written_ok = (section.lines != EMBED_NULL) && (section.labels != EMBED_NULL);
    embed_word at = 0u;
    while (written_ok && (at < length))
    {
        const char *const newline =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = listing + at, .bytes = length - at, .val = '\n');
        embed_word end = (newline != EMBED_NULL) ? (embed_word)(newline - listing) : length;
        const embed_word next = end + 1u;
        end = ((end > at) && (listing[end - 1u] == '\r')) ? (end - 1u) : end;
        embed_word name = 0u;
        embed_word name_length = 0u;
        unsigned long long offset = 0ULL;
        if (cubin_code_section(listing, at, end, &name, &name_length))
        {
            // a section opened: the section the cut was in written as its kernel's
            if (kernel != count)
            {
                written_ok = cubin_section_written(listing, &section, kernel, cut);
            }
            section.line_count = 0u;
            section.label_count = 0u;
            kernel = count;
            for (unsigned int one = 0u; (name_length != 0u) && (one < count); one += 1u)
            {
                if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names[one], .cap = PLATFORM_TEXT_TO_TERMINATOR) ==
                     name_length) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = names[one], .other = listing + name,
                                .bytes = name_length) == 0) &&
                    !cut->found[one])
                {
                    kernel = one;
                }
            }
        }
        else if ((kernel != count) && cubin_instruction_line(listing, at, end, &offset))
        {
            // the section holds no more lines than the listing, and so the line has its place
            section.lines[section.line_count] = (CubinLine){at, end, offset};
            section.line_count += 1u;
            // every label read since the last instruction is before this one
            for (embed_word label = section.label_count; label > 0u; label -= 1u)
            {
                if (section.labels[label - 1u].offset != CUBIN_LABEL_UNSET)
                {
                    break;
                }
                section.labels[label - 1u].offset = offset;
            }
        }
        else if ((kernel != count) && cubin_label_line(listing, at, end))
        {
            // a label is a line of its own, and so it has its place as a line has
            section.labels[section.label_count] = (CubinLabel){at, (end - at) - 1u, CUBIN_LABEL_UNSET};
            section.label_count += 1u;
        }
        at = next;
    }
    // the listing ended: the section the cut was in written as its kernel's
    if (written_ok && (kernel != count))
    {
        written_ok = cubin_section_written(listing, &section, kernel, cut);
    }
    platform_cell_released(section.lines, platform_place_g_program_owner);
    platform_cell_released(section.labels, platform_place_g_program_owner);
    return written_ok;
}

void cubin_listing_cut_freed(CubinListingCut *cut)
{
    platform_text_ended(&cut->text);
    platform_cell_released(cut->start, platform_place_g_program_owner);
    platform_cell_released(cut->size, platform_place_g_program_owner);
    platform_cell_released(cut->found, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cut, .bytes = EMBED_SIZEOF(*cut), .val = 0);
}
