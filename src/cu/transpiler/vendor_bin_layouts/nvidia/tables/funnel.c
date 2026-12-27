// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// funnel.c: the vendor's tables read off a capture of its disassembler. They are the records, and the instruction set
// unpacked from its LZ4 archive. Also the latencies gathered from the copies out of their buffer.
#include "funnel.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the max an archive unpacks to: a table is a few million bytes, and a header past this is no header
#define TABLES_MAX (256u * 1024u * 1024u)

int tables_text_taken(TablesText *text, embed_word room)
{
    if (text->bytes != EMBED_NULL)
    {
        return 0;
    }
    if (room == 0u)
    {
        return 1;
    }
    // the caller reads the text after the call that fills it returns, and frees it: a cell of the persistent tier
    text->bytes = (unsigned char *)platform_cell_taken(room, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    text->room = (text->bytes != EMBED_NULL) ? room : 0u;
    return text->bytes != EMBED_NULL;
}

int tables_text_added(TablesText *text, const void *bytes, embed_word count)
{
    if (count > (text->room - text->length))
    {
        return 0;
    }
    if (count != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text->bytes + text->length, .src = bytes, .bytes = count);
    }
    text->length += count;
    return 1;
}

void tables_text_freed(TablesText *text)
{
    platform_cell_released(text->bytes, platform_place_g_program_owner);
    text->bytes = EMBED_NULL;
    text->length = 0u;
    text->room = 0u;
}

int tables_record_read(const unsigned char *bytes, embed_word size, embed_word *at, TablesRecord *record)
{
    // the line is short: two addresses and a count, past which nothing of it is
    char line[96];
    embed_word place = *at;
    if ((place + 2u > size) || (bytes[place] != '\n') || (bytes[place + 1u] != '<'))
    {
        return 0;
    }
    // the line up to its end, or up to the room of the copy
    const embed_word left = size - (place + 1u);
    const embed_word reach = (left < (EMBED_SIZEOF(line) - 1u)) ? left : (EMBED_SIZEOF(line) - 1u);
    const unsigned char *const newline = (const unsigned char *)EMBED_CALL(
        memor.chr, MemoriaCfg, .src = bytes + place + 1u, .bytes = reach, .val = '\n');
    const embed_word length = (newline != EMBED_NULL) ? (embed_word)(newline - (bytes + place + 1u)) : reach;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line, .src = bytes + place + 1u, .bytes = length);
    line[length] = '\0';
    unsigned long long to = 0ULL;
    unsigned long long from = 0ULL;
    unsigned long long count = 0ULL;
    const char *read = line + 1;
    if ((line[0] != '<') || !line_number(&read, 1, &to) || !line_number(&read, 1, &from) ||
        !line_number(&read, 0, &count) || (*read != '>'))
    {
        return 0;
    }
    place += 1u + length + 1u;
    if (count > (unsigned long long)(size - place))
    {
        return 0;
    }
    record->to = to;
    record->from = from;
    record->bytes = bytes + place;
    // the count is within the capture, which an embed_word spans
    record->size = (embed_word)count;
    *at = place + record->size;
    return 1;
}

int tables_archive(const unsigned char *bytes, embed_word size)
{
    if (size < 16u)
    {
        return 0;
    }
    const unsigned long long own = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes, .width = MMGR_ENDIAN_32);
    const unsigned long long zero =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + 4u, .width = MMGR_ENDIAN_32);
    const unsigned long long unpacked =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + 8u, .width = MMGR_ENDIAN_32);
    const unsigned long long packed =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + 12u, .width = MMGR_ENDIAN_32);
    return (own == (unsigned long long)size) && (zero == 0ULL) && (unpacked == TABLES_BLOCK) && (packed != 0ULL) &&
           (packed <= (unsigned long long)(size - 16u));
}

// a length of an LZ4 sequence past its nibble: each byte added, until one below 255
static int tables_length_read(const unsigned char *bytes, embed_word size, embed_word *at, embed_word *length)
{
    for (;;)
    {
        if (*at >= size)
        {
            return 0;
        }
        const unsigned char more = bytes[*at];
        *at += 1u;
        *length += more;
        if (more != 255u)
        {
            return 1;
        }
    }
}

// one LZ4 block `bytes`, `size` long, unpacked onto the end of `text`, with its matches that reach back into all of
// the text. The return is the count unpacked, or 0 where the block has a bad form or there was no memory
static embed_word tables_block_unpacked(const unsigned char *bytes, embed_word size, TablesText *text)
{
    const embed_word before = text->length;
    embed_word at = 0u;
    while (at < size)
    {
        const unsigned char token = bytes[at];
        at += 1u;
        embed_word literals = (embed_word)(token >> 4u);
        if ((literals == 15u) && !tables_length_read(bytes, size, &at, &literals))
        {
            return 0u;
        }
        if ((literals > size - at) || !tables_text_added(text, bytes + at, literals))
        {
            return 0u;
        }
        at += literals;
        if (at >= size)
        {
            break;
        }
        if (at + 2u > size)
        {
            return 0u;
        }
        const embed_word offset = (embed_word)bytes[at] | ((embed_word)bytes[at + 1u] << 8u);
        at += 2u;
        embed_word match = (embed_word)(token & 15u) + 4u;
        if (((token & 15u) == 15u) && !tables_length_read(bytes, size, &at, &match))
        {
            return 0u;
        }
        if ((offset == 0u) || (offset > text->length))
        {
            return 0u;
        }
        // a match that reaches past the end of the text repeats what it copies, one byte at a time where it
        // overlaps
        for (embed_word copied = 0u; copied < match; copied += 1u)
        {
            const unsigned char byte = text->bytes[text->length - offset];
            if (!tables_text_added(text, &byte, 1u))
            {
                return 0u;
            }
        }
    }
    return text->length - before;
}

int tables_unpacked(const unsigned char *bytes, embed_word size, TablesText *text)
{
    if (!tables_archive(bytes, size))
    {
        return 0;
    }
    // the unpacked counts of the blocks summed first, then the text taken once at that sum
    embed_word total = 0u;
    for (embed_word head = 8u; head + 8u <= size;)
    {
        const unsigned long long unpacked =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + head, .width = MMGR_ENDIAN_32);
        const unsigned long long packed =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + head + 4u, .width = MMGR_ENDIAN_32);
        head += 8u;
        if ((packed == 0ULL) || (packed > (unsigned long long)(size - head)) || (unpacked > TABLES_MAX) ||
            (total > (TABLES_MAX - (embed_word)unpacked)))
        {
            return 0;
        }
        // the counts are within the archive and TABLES_MAX, which an embed_word spans
        total += (embed_word)unpacked;
        head += (embed_word)packed;
    }
    if (!tables_text_taken(text, total))
    {
        return 0;
    }
    embed_word at = 8u;
    while (at + 8u <= size)
    {
        const unsigned long long unpacked =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + at, .width = MMGR_ENDIAN_32);
        const unsigned long long packed =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + at + 4u, .width = MMGR_ENDIAN_32);
        at += 8u;
        if ((packed == 0ULL) || (packed > (unsigned long long)(size - at)) || (unpacked > TABLES_MAX))
        {
            return 0;
        }
        // the counts are within the archive, which an embed_word spans
        if (tables_block_unpacked(bytes + at, (embed_word)packed, text) != (embed_word)unpacked)
        {
            return 0;
        }
        at += (embed_word)packed;
    }
    return 1;
}

static const char s_latencies_head[] = "OPERATION SETS";

// 1 where `record` is a copy whose bytes begin with the head of the latencies, past the line ends and spaces before it
static int tables_latencies_head(const TablesRecord *record)
{
    // Explicit cast reads the copied bytes as text
    const embed_word lead = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = (const char *)record->bytes,
                                       .cap = record->size, .other = "\n ");
    return (record->from != record->to) && (record->size - lead >= EMBED_SIZEOF(s_latencies_head) - 1u) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = record->bytes + lead, .other = s_latencies_head,
                       .bytes = EMBED_SIZEOF(s_latencies_head) - 1u) == 0);
}

// the bytes of the copies out of the latencies' buffer in the capture, from the first that begins with its head
static embed_word tables_latencies_counted(const unsigned char *bytes, embed_word size)
{
    embed_word total = 0u;
    int buffer_found = 0;
    unsigned long long buffer = 0ULL;
    embed_word at = 0u;
    TablesRecord record;
    while (tables_record_read(bytes, size, &at, &record))
    {
        if (!buffer_found && tables_latencies_head(&record))
        {
            buffer_found = 1;
            buffer = record.from;
        }
        // each record lies within the capture, and so the sum does not pass its size
        total += (buffer_found && (record.from != record.to) && (record.from == buffer)) ? record.size : 0u;
    }
    return total;
}

unsigned int tables_funnelled(const unsigned char *bytes, embed_word size, TablesText *instructions,
                              TablesText *latencies)
{
    // the copies of the latencies counted first, then their text taken once at that count
    if (!tables_text_taken(latencies, tables_latencies_counted(bytes, size)))
    {
        return 0u;
    }
    unsigned int found = 0u;
    int archive_read = 0;
    unsigned long long buffer = 0ULL;
    int buffer_found = 0;
    embed_word at = 0u;
    TablesRecord record;
    while (tables_record_read(bytes, size, &at, &record))
    {
        if (!archive_read && tables_archive(record.bytes, record.size))
        {
            archive_read = 1;
            found += tables_unpacked(record.bytes, record.size, instructions) ? 1u : 0u;
        }
        const int copy = (record.from != record.to);
        // the buffer's first copy begins with the head
        if (!buffer_found && tables_latencies_head(&record))
        {
            buffer_found = 1;
            buffer = record.from;
            found += 1u;
        }
        if ((buffer_found && copy && (record.from == buffer)) &&
            (!tables_text_added(latencies, record.bytes, record.size)))
        {
            return found;
        }
    }
    return found;
}
