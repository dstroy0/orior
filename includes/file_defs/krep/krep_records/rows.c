// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rows.c: the rows and the texts. It holds a number's halves, and the read, the measure, the put and the add of a
// number. It holds the hash, a row passed to the run with its who, and the row of a record and of a text. For the
// texts it begins the written texts, and it finds, takes and copies a text by its span
#include "../../../parsers/who.h"
#include "../../../platform/platform.h"
#include "krep_records_internal.h"
#include "memoria_operor/memoria_operor.h"

// the texts of the written spans that one read takes, and the bytes of a written text that one compare reads
#define KREP_SPANS_READ 64u
#define KREP_COMPARED_BYTES 4096u

// the 32-bit word of the four little-endian bytes at `bytes`, the head's version
unsigned int krep_half_of(const unsigned char *bytes)
{
    return (unsigned int)bytes[0] | ((unsigned int)bytes[1] << 8u) | ((unsigned int)bytes[2] << 16u) |
           ((unsigned int)bytes[3] << 24u);
}

// `half` as four little-endian bytes into `bytes`, the head's version
void krep_half_put(unsigned char *bytes, unsigned int half)
{
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        bytes[at] = (unsigned char)(half >> (8u * at));
    }
}

// the number at `*at` of the `size` bytes at `bytes` into `value`, `*at` moved past it: 1, or 0 where it runs past
// the end or past ten bytes. Each byte is a step of the number, seven bits of it
int krep_number_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                     unsigned long long *value)
{
    *value = 0ULL;
    for (unsigned int taken = 0u; (taken < KREP_NUMBER_MAX) && (*at < size); taken += 1u)
    {
        const unsigned char byte = bytes[*at];
        *at += 1ULL;
        *value |= (unsigned long long)(byte & 0x7fu) << (7u * taken);
        if ((byte & 0x80u) == 0u)
        {
            return 1;
        }
    }
    return 0;
}

// the bytes that `value` takes, seven bits a byte. The loop tests the count before the shift. A value of 2^63 or more
// reaches 10 bytes, and a shift of 70 bits is past the 64 of the word
unsigned int krep_number_bytes(unsigned long long value)
{
    unsigned int taken = 1u;
    while ((taken < KREP_NUMBER_MAX) && ((value >> (7u * taken)) != 0ULL))
    {
        taken += 1u;
    }
    return taken;
}

// `value` written into `bytes`, which has room for KREP_NUMBER_MAX, seven bits a byte: the bytes it took
static unsigned int krep_number_put(unsigned char *bytes, unsigned long long value)
{
    unsigned int taken = 0u;
    do
    {
        const unsigned char low = (unsigned char)(value & 0x7fULL);
        value >>= 7u;
        bytes[taken] = (unsigned char)(low | ((value != 0ULL) ? 0x80u : 0u));
        taken += 1u;
    } while (value != 0ULL);
    return taken;
}

// `value` written at `at` into `out`, which has room for `cap`, seven bits a byte: the offset after it, or `cap` where
// it did not fit
size_t krep_number_added(char *out, size_t cap, size_t at, unsigned long long value)
{
    unsigned char bytes[KREP_NUMBER_MAX];
    const unsigned int taken = krep_number_put(bytes, value);
    return verba_textus.put_n(
        &(VerbaTextusCfg){.out = out, .cap = cap, .at = at, .text = (const char *)bytes, .text_len = taken});
}

// a 64-bit FNV-1a hash of `length` bytes at `bytes`. Each byte is a step of the hash
unsigned long long krep_hash(const char *bytes, unsigned long long length)
{
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)bytes[at]) * 0x100000001b3ULL;
    }
    return hash;
}

// A row of the table of `file` of the key `key`, of the who that two words `who` carry, and of the change `change`. It
// holds its `count` numbers from `numbers`, then `size` bytes at `bytes` filled out to a whole word with zeros. It goes
// at `priority`. The call builds it in a cell of the temporary tier at its size, and gives the cell back.
//
// The result is its sequence where it is critical, and 1 where it is ordinary. It is 0 where the pass failed, and the
// file then belongs to no table
unsigned long long krep_row_passed(KrepFile *file, unsigned long long key, const unsigned long long *who,
                                   unsigned int change, const unsigned long long *numbers, unsigned int count,
                                   const void *bytes, unsigned long long size, unsigned int priority)
{
    const unsigned long long opening[KREP_ROW_OPENING] = {key, who[0], who[1], change};
    const unsigned long long numbered = (unsigned long long)count * sizeof(unsigned long long);
    const unsigned long long length = sizeof(opening) + numbered + ((size + 7ULL) & ~7ULL);
    char *const row_bytes =
        (length <= (QRY_WRITER_RING_BYTES / 2ULL))
            ? (char *)platform_cell_taken(length, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : NULL;
    if (row_bytes == NULL)
    {
        file->key = 0ULL;
        return 0ULL;
    }
    // a row is at max half a ring, which a size_t counts. Its last word starts as zeros, the fill after the bytes
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row_bytes, .src = opening, .bytes = sizeof(opening));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row_bytes + sizeof(opening), .src = numbers, .bytes = (size_t)numbered);
    if (size != 0ULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = row_bytes + (length - 8ULL), .bytes = 8u, .val = 0);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row_bytes + sizeof(opening) + numbered, .src = bytes,
                   .bytes = (size_t)size);
    }
    const unsigned long long sequence = qry_member_append(file->table, row_bytes, length, priority);
    platform_cell_released(row_bytes, platform_place_g_program_owner);
    file->key = (sequence != 0ULL) ? file->key : 0ULL;
    return sequence;
}

// the two words of the who in force over the record at `at` of `file`, into `words`. They are the own words of a who
// record, or those of the nearest one before it, zeros where none is
void krep_who_words_at(const KrepFile *file, unsigned int at, unsigned long long *words)
{
    words[0] = 0ULL;
    words[1] = 0ULL;
    KrepRecord record;
    unsigned long long own[2] = {0ULL, 0ULL};
    if (krep_record_read(file, at, &record, own, 2u) && (record.code == KREP_RECORD_WHO))
    {
        words[0] = (record.count == 2u) ? own[0] : 0ULL;
        words[1] = (record.count == 2u) ? own[1] : 0ULL;
        return;
    }
    Who who;
    if (krep_who_at(file, at, &who))
    {
        who_words(who, words);
    }
}

// the row of a record put at `at` of `file`, its code `code` and its `count` words from `words`, of the who two words
// `who` carry, passed to its table
void krep_record_row(KrepFile *file, unsigned int at, unsigned int code, const unsigned long long *words,
                     unsigned int count, const unsigned long long *who)
{
    const unsigned long long numbers[3] = {at, code, count};
    krep_row_passed(file, file->key, who, KREP_ROW_PUT, numbers, 3u, words,
                    (unsigned long long)count * sizeof(unsigned long long), QRY_ORDINARY);
}

// The three written texts of `file` begun on the movable tier, where the file has none yet. They are the words and the
// bytes, the places of the written records, and the spans of the written texts. A text that grows and outlasts the call
// that begins it goes on the movable tier (identity_internal.h, identity_movable_begun). The result is 1
int krep_written_begun(KrepFile *file)
{
    if (!file->written_begun)
    {
        platform_text_begun(&file->written, KREP_WRITTEN_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        platform_text_begun(&file->written_place, KREP_WRITTEN_MAX, platform_place_g_program_owner,
                            PLATFORM_TIER_MOVABLE);
        platform_text_begun(&file->written_text, KREP_WRITTEN_MAX, platform_place_g_program_owner,
                            PLATFORM_TIER_MOVABLE);
        file->written_begun = 1;
    }
    return 1;
}

// The span of the text of the number `number` of `file` into `span`. `*written` is 1 where its bytes are in the
// written text, and 0 where they are in the bytes read. 1, or 0 where the file gives no such text
int krep_text_span(const KrepFile *file, unsigned long long number, KrepTextSpan *span, int *written)
{
    if ((number == 0ULL) || (number > file->texts))
    {
        return 0;
    }
    *written = (number > file->base_texts);
    if (!*written)
    {
        *span = file->base_text[number - 1ULL];
        return 1;
    }
    return platform_text_read(&file->written_text, (number - file->base_texts - 1ULL) * sizeof(KrepTextSpan), span,
                              sizeof(KrepTextSpan));
}

// The row of the text of the number `number` of `file`, of no who, passed to its table. A text of the bytes read goes
// from where it lies. A written text is first copied into a cell of the temporary tier at its length. 1, or 0 where
// the file gives no such text or the pool cannot meet the cell
int krep_text_row(KrepFile *file, unsigned int number)
{
    static const unsigned long long s_none[2] = {0ULL, 0ULL};
    KrepTextSpan span;
    int written = 0;
    if (!krep_text_span(file, number, &span, &written))
    {
        return 0;
    }
    char *const copied =
        (written && (span.length != 0ULL))
            ? (char *)platform_cell_taken(span.length, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : NULL;
    const char *const bytes = written ? copied : (const char *)(file->base + span.at);
    if (written && (span.length != 0ULL) &&
        ((copied == NULL) || !platform_text_read(&file->written, span.at, copied, span.length)))
    {
        platform_cell_released(copied, platform_place_g_program_owner);
        return 0;
    }
    const unsigned long long numbers[2] = {number, span.length};
    krep_row_passed(file, file->key, s_none, KREP_ROW_TEXT, numbers, 2u, bytes, span.length, QRY_ORDINARY);
    platform_cell_released(copied, platform_place_g_program_owner);
    return 1;
}

// 1 where the written text at `span` is the `length` bytes at `bytes`. The call reads the written text
// KREP_COMPARED_BYTES at a time
static int krep_written_same(const KrepFile *file, const KrepTextSpan *span, const char *bytes,
                             unsigned long long length)
{
    char piece[KREP_COMPARED_BYTES];
    int same = (span->length == length);
    for (unsigned long long done = 0ULL; same && (done < length); done += KREP_COMPARED_BYTES)
    {
        const unsigned long long count =
            ((length - done) < KREP_COMPARED_BYTES) ? (length - done) : KREP_COMPARED_BYTES;
        same = platform_text_read(&file->written, span->at + done, piece, count) &&
               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = piece, .other = bytes + done, .bytes = (size_t)count) == 0);
    }
    return same;
}

// The number of the text of `length` bytes at `bytes` in `file`, 0 where the file has none. The call binary searches
// the order of the texts of the bytes read, from the first place of the hash. Then it reads the spans of the written
// texts, KREP_SPANS_READ at a time, and compares the bytes of each span of the hash
unsigned int krep_text_found(const KrepFile *file, const char *bytes, unsigned long long length)
{
    const unsigned long long hash = krep_hash(bytes, length);
    unsigned int low = 0u;
    unsigned int high = file->base_texts;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (file->text_order[middle].hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low; (each < file->base_texts) && (file->text_order[each].hash == hash); each += 1u)
    {
        const KrepTextSpan *const span = &file->base_text[file->text_order[each].number - 1u];
        // a text is at max the bytes read, which a size_t counts
        if ((span->length == length) &&
            ((length == 0ULL) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = file->base + span->at, .other = bytes,
                                             .bytes = (size_t)length) == 0)))
        {
            return file->text_order[each].number;
        }
    }
    KrepTextSpan batch[KREP_SPANS_READ];
    for (unsigned int first = 0u; first < file->written_texts; first += KREP_SPANS_READ)
    {
        const unsigned int count =
            ((file->written_texts - first) < KREP_SPANS_READ) ? (file->written_texts - first) : KREP_SPANS_READ;
        if (!platform_text_read(&file->written_text, (unsigned long long)first * sizeof(KrepTextSpan), batch,
                                (unsigned long long)count * sizeof(KrepTextSpan)))
        {
            return 0u;
        }
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            if ((batch[each].hash == hash) && krep_written_same(file, &batch[each], bytes, length))
            {
                return file->base_texts + first + each + 1u;
            }
        }
    }
    return 0u;
}

// The text of `length` bytes at `bytes`, taken as the next number, whether `file` gives it one or not. Its bytes go
// after the written text, and its span after the written spans. The result is the number, or 0 where there was no
// memory for it
unsigned long long krep_text_taken(KrepFile *file, const char *bytes, unsigned long long length)
{
    if (!krep_written_begun(file) || (file->texts == 0xffffffffu))
    {
        return 0ULL;
    }
    // a text is at max the bytes of a file, which a size_t counts
    const KrepTextSpan span = {platform_text_size(&file->written), length, krep_hash(bytes, length)};
    if (((length != 0ULL) && (mmgr_line_put_n(&file->written.line, bytes, (size_t)length) != (size_t)length)) ||
        (mmgr_line_put_n(&file->written_text.line, (const char *)&span, sizeof(span)) != sizeof(span)))
    {
        return 0ULL;
    }
    file->written_texts += 1u;
    file->texts += 1u;
    file->edited = 1;
    if (file->key != 0ULL)
    {
        (void)krep_text_row(file, file->texts);
    }
    return file->texts;
}

unsigned long long krep_text_copied(const KrepFile *file, unsigned long long number, unsigned long long offset,
                                    char *into, unsigned long long room)
{
    KrepTextSpan span;
    int written = 0;
    if (!krep_text_span(file, number, &span, &written))
    {
        return KREP_TEXT_NONE;
    }
    const unsigned long long left = (offset < span.length) ? (span.length - offset) : 0ULL;
    const unsigned long long count = (left < room) ? left : room;
    if (count == 0ULL)
    {
        return span.length;
    }
    if (written)
    {
        return platform_text_read(&file->written, span.at + offset, into, count) ? span.length : KREP_TEXT_NONE;
    }
    // a text is at max the bytes read, which a size_t counts
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = file->base + span.at + offset, .bytes = (size_t)count);
    return span.length;
}
