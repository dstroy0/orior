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
    size_t begin;
    size_t end;
    unsigned long long offset;
} CubinLine;

// one label of a code section: its name where it lies in the listing, and the offset of the instruction after it
typedef struct
{
    size_t begin;
    size_t length;
    unsigned long long offset;
} CubinLabel;

// the lines and the labels of the section that the cut is in, stored in memory that grows as a section needs. The
// cut keeps it over the whole cut, so that a section takes no memory of its own
typedef struct
{
    CubinLine *lines;
    size_t line_count;
    size_t line_room;
    CubinLabel *labels;
    size_t label_count;
    size_t label_room;
} CubinSection;

// `size` bytes at `bytes` added to the end of the cut's text: 1, or 0 where the system gave no memory
static int cubin_text_added(CubinListingCut *cut, const char *bytes, size_t size)
{
    if ((cut->text_size + size) > cut->text_room)
    {
        size_t grown = (cut->text_room != 0u) ? cut->text_room : 1048576u;
        while (grown < (cut->text_size + size))
        {
            grown *= 2u;
        }
        char *const larger =
            (char *)platform_cell_grown(cut->text, cut->text_room, grown, platform_place_g_program_owner, 0);
        if (larger == NULL)
        {
            return 0;
        }
        cut->text = larger;
        cut->text_room = grown;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cut->text + cut->text_size, .src = bytes, .bytes = size);
    cut->text_size += size;
    return 1;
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
static int cubin_instruction_line(const char *listing, size_t begin, size_t end, unsigned long long *offset)
{
    size_t at = begin;
    at += (at < end) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &listing[at], .cap = end - at, .other = " \t")
                     : 0u;
    if (((at + 2u) >= end) || (listing[at] != '/') || (listing[at + 1u] != '*'))
    {
        return 0;
    }
    at += 2u;
    unsigned long long value = 0ULL;
    size_t digits = 0u;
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
static int cubin_label_line(const char *listing, size_t begin, size_t end)
{
    if ((end <= (begin + 1u)) || (listing[end - 1u] != ':'))
    {
        return 0;
    }
    // a label is one word: no blank before its colon
    const size_t word = (end - 1u) - begin;
    return (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &listing[begin], .cap = word, .other = " \t") == word)
               ? 1
               : 0;
}

// the name of the code section that a `.section` line from `begin` to `end` opens, past `.text.` and short of its first
// `,`, through `name` and `length`. The return is 1, or 0 where it opens no code section
static int cubin_code_section(const char *listing, size_t begin, size_t end, size_t *name, size_t *length)
{
    static const char s_section[] = ".section";
    static const char s_code[] = ".text.";
    size_t at = begin;
    at += (at < end) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &listing[at], .cap = end - at, .other = " \t")
                     : 0u;
    // `.section` and a space: `.sectioninfo` and `.sectionflags` open no section
    if (((end - at) <= (sizeof(s_section) - 1u)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = listing + at, .other = s_section, .bytes = sizeof(s_section) - 1u) !=
         0) ||
        !cubin_blank(listing[at + (sizeof(s_section) - 1u)]))
    {
        return 0;
    }
    at += sizeof(s_section) - 1u;
    at += (at < end) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &listing[at], .cap = end - at, .other = " \t")
                     : 0u;
    if (((end - at) < (sizeof(s_code) - 1u)) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = listing + at, .other = s_code, .bytes = sizeof(s_code) - 1u) != 0))
    {
        *length = 0u;
        return 1;
    }
    at += sizeof(s_code) - 1u;
    // the name up to its comma or its blank, inside the end
    const size_t last = (at < end) ? at + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &listing[at],
                                                     .cap = end - at, .other = ", \t")
                                   : at;
    *name = at;
    *length = last - at;
    return 1;
}

// the place past the `*)` that ends a note begun before `from`, searched up to `end`, or NULL where none ends it
static const char *cubin_note_end(const char *listing, size_t from, size_t end)
{
    for (size_t at = from; (at + 1u) < end; at += 1u)
    {
        if ((listing[at] == '*') && (listing[at + 1u] == ')'))
        {
            return listing + at + 2u;
        }
    }
    return NULL;
}

// the section's retained lines written into the cut as kernel `kernel`'s listing, each label they name put as its
// offset
static int cubin_section_written(const char *listing, CubinSection *section, unsigned int kernel, CubinListingCut *cut)
{
    // a label after the last instruction is at the end of the code
    const unsigned long long end_offset =
        (section->line_count != 0u) ? (section->lines[section->line_count - 1u].offset + 16ULL) : 0ULL;
    for (size_t at = 0u; at < section->label_count; at += 1u)
    {
        section->labels[at].offset =
            (section->labels[at].offset == CUBIN_LABEL_UNSET) ? end_offset : section->labels[at].offset;
    }
    cut->start[kernel] = cut->text_size;
    int written_ok = 1;
    for (size_t line = 0u; written_ok && (line < section->line_count); line += 1u)
    {
        size_t at = section->lines[line].begin;
        const size_t end = section->lines[line].end;
        while (written_ok && (at < end))
        {
            const char *const open =
                (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = listing + at, .bytes = end - at, .val = '`');
            size_t mark = (open != NULL) ? (size_t)(open - listing) : end;
            // a note that the cubin carries for an instruction, `(*"BRANCH_TARGETS ..."*)`, belongs to the container,
            // and is no part of the instruction. It is where a raw read prints one space. The call puts the note and
            // the spaces before it as that space
            const char *const note =
                (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = listing + at, .bytes = mark - at, .val = '(');
            const int noted = (note != NULL) && (((size_t)(note - listing) + 1u) < end) && (note[1] == '*');
            const char *const note_end = noted ? cubin_note_end(listing, (size_t)(note - listing) + 2u, end) : NULL;
            if (note_end != NULL)
            {
                size_t prefix_length = (size_t)(note - listing);
                while ((prefix_length > at) && cubin_blank(listing[prefix_length - 1u]))
                {
                    prefix_length -= 1u;
                }
                written_ok = cubin_text_added(cut, listing + at, prefix_length - at) && cubin_text_added(cut, " ", 1u);
                at = (size_t)(note_end - listing);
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
                                          : NULL;
            size_t found = section->label_count;
            const size_t name = at + 2u;
            const size_t length = (close != NULL) ? ((size_t)(close - listing) - name) : 0u;
            for (size_t label = 0u; (close != NULL) && (label < section->label_count); label += 1u)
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
            VerbaLinea formed_line_1 = mmgr_line_over(offset, sizeof(offset));
            mmgr_line_put(&formed_line_1, "0x");
            mmgr_line_hex(&formed_line_1, section->labels[found].offset, 1u);
            (void)mmgr_line_finish(&formed_line_1);
            const int written = (int)formed_line_1.at;
            written_ok = (written > 0) && cubin_text_added(cut, offset, (size_t)written);
            at = (size_t)(close - listing) + 1u;
        }
        written_ok = written_ok && cubin_text_added(cut, "\n", 1u);
    }
    cut->size[kernel] = cut->text_size - cut->start[kernel];
    cut->found[kernel] = 1;
    return written_ok;
}

// room for one more of `size` bytes in `*items`, which has room for `*room`: 1, or 0 where the system gave no memory
static int cubin_room(void **items, size_t *room, size_t count, size_t size)
{
    if (count < *room)
    {
        return 1;
    }
    const size_t grown = (*room != 0u) ? (*room * 2u) : 256u;
    void *const larger = platform_cell_grown(*items, *room * size, grown * size, platform_place_g_program_owner, 0);
    if (larger == NULL)
    {
        return 0;
    }
    *items = larger;
    *room = grown;
    return 1;
}

int cubin_listing_cut(const char *listing, size_t length, const char *const *names, unsigned int count,
                      CubinListingCut *cut)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cut, .bytes = sizeof(*cut), .val = 0);
    cut->start = (size_t *)platform_cell_cleared((size_t)count + 1u, sizeof(size_t), platform_place_g_program_owner, 0);
    cut->size = (size_t *)platform_cell_cleared((size_t)count + 1u, sizeof(size_t), platform_place_g_program_owner, 0);
    cut->found = (int *)platform_cell_cleared((size_t)count + 1u, sizeof(int), platform_place_g_program_owner, 0);
    if ((cut->start == NULL) || (cut->size == NULL) || (cut->found == NULL))
    {
        return 0;
    }
    CubinSection section;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &section, .bytes = sizeof(section), .val = 0);
    unsigned int kernel = count;
    int written_ok = 1;
    size_t at = 0u;
    while (written_ok && (at < length))
    {
        const char *const newline =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = listing + at, .bytes = length - at, .val = '\n');
        size_t end = (newline != NULL) ? (size_t)(newline - listing) : length;
        const size_t next = end + 1u;
        end = ((end > at) && (listing[end - 1u] == '\r')) ? (end - 1u) : end;
        size_t name = 0u;
        size_t name_length = 0u;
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
            written_ok = cubin_room((void **)&section.lines, &section.line_room, section.line_count, sizeof(CubinLine));
            if (written_ok)
            {
                section.lines[section.line_count] = (CubinLine){at, end, offset};
                section.line_count += 1u;
            }
            // every label read since the last instruction is before this one
            for (size_t label = section.label_count; label > 0u; label -= 1u)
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
            written_ok =
                cubin_room((void **)&section.labels, &section.label_room, section.label_count, sizeof(CubinLabel));
            if (written_ok)
            {
                section.labels[section.label_count] = (CubinLabel){at, (end - at) - 1u, CUBIN_LABEL_UNSET};
                section.label_count += 1u;
            }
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
    platform_cell_released(cut->text, platform_place_g_program_owner);
    platform_cell_released(cut->start, platform_place_g_program_owner);
    platform_cell_released(cut->size, platform_place_g_program_owner);
    platform_cell_released(cut->found, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cut, .bytes = sizeof(*cut), .val = 0);
}
