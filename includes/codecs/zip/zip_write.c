// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zip_write.c: the parts of a ZIP archive. Its numbers have their low byte first. The head of a member and its record
// share the fields from the version that a reader needs to the length of the name
#include "zip_write.h"

#include "../deflate/deflate.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "zip.h"

// the bytes of the mark of each part
#define ZIP_MARK_BYTES 4u
// the version 2.0 of the format, which has the deflate and the folders, and the flag of a name in UTF-8
#define ZIP_VERSION 20u
#define ZIP_FLAG_UTF8 0x0800u
// the first and the last year of a date
#define ZIP_YEAR_FIRST 1980u
#define ZIP_YEAR_LAST 2107u

static const unsigned char s_head_mark[ZIP_MARK_BYTES] = {'P', 'K', 0x03u, 0x04u};
static const unsigned char s_record_mark[ZIP_MARK_BYTES] = {'P', 'K', 0x01u, 0x02u};
static const unsigned char s_end_mark[ZIP_MARK_BYTES] = {'P', 'K', 0x05u, 0x06u};

static void zip_half_put(unsigned char *out, unsigned long long value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_16);
}

static void zip_word_put(unsigned char *out, unsigned long long value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_32);
}

// 1 where the sizes, the place and the name of the member of `args` fit the format. Its part of `bytes` bytes and the
// name must fit the room too
static int zip_member_fits(const ZipWriteCfg *args, unsigned int bytes)
{
    const ZipMember *const member = args->member_read;
    return (args->length != 0ULL) && (args->length <= ZIP_WRITE_NAME) && (member->at <= ZIP_WRITE_BYTES) &&
           (member->packed <= ZIP_WRITE_BYTES) && (member->bytes <= ZIP_WRITE_BYTES) &&
           ((bytes + args->length) <= args->room);
}

// the fields that a head and a record share, at `out`
static void zip_fields_put(const ZipWriteCfg *args, unsigned char *out)
{
    const ZipMember *const member = args->member_read;
    zip_half_put(out, ZIP_VERSION);
    zip_half_put(out + 2u, ZIP_FLAG_UTF8);
    zip_half_put(out + 4u, member->method);
    zip_half_put(out + 6u, member->clock);
    zip_half_put(out + 8u, member->date);
    zip_word_put(out + 10u, member->crc);
    zip_word_put(out + 14u, member->packed);
    zip_word_put(out + 18u, member->bytes);
    zip_half_put(out + 22u, args->length);
}

// a run of the bytes of a member, for the deflate, whose context is the first byte
static void zip_filled(void *context, void *room, unsigned long long from, unsigned long long bytes, unsigned char *to)
{
    (void)room;
    // Explicit cast reads the context as the bytes of the member, which no one changes
    const unsigned char *const all = (const unsigned char *)context;
    // the bytes of a member are in memory, and thus their count fits a size
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = all + from, .bytes = (embed_word)bytes);
}

void zip_write_dated(const ZipWriteCfg *args)
{
    const int fits = (args->year >= ZIP_YEAR_FIRST) && (args->year <= ZIP_YEAR_LAST);
    // the first day of 1980 stands for a date outside of the format
    args->member->date =
        fits ? (((args->year - ZIP_YEAR_FIRST) << 9u) | (args->month << 5u) | args->day) : ((1u << 5u) | 1u);
    args->member->clock = fits ? ((args->hour << 11u) | (args->minute << 5u)) : 0u;
}

const unsigned char *zip_write_made(const ZipWriteCfg *args)
{
    ZipMember *const member = args->member;
    if (args->length > ZIP_WRITE_BYTES)
    {
        return EMBED_NULL;
    }
    unsigned int adler = 0u;
    // Explicit cast takes the const off the bytes, as a context has none, and the call alone reads them
    const DeflateRequest request = {.filled = zip_filled,
                                    .context = (void *)args->bytes,
                                    .in_bytes = args->length,
                                    .out = args->out,
                                    .out_capacity = args->room,
                                    .adler_out = &adler,
                                    .level = DEFLATE_LEVEL_NONE};
    const long long packed = (args->length != 0ULL) ? deflate_raw_encode(&request) : 0LL;
    // a count above 0 is the same number with no sign
    const int fewer = (packed > 0LL) && ((unsigned long long)packed < args->length);
    member->bytes = args->length;
    member->packed = fewer ? (unsigned long long)packed : args->length;
    // a CRC-32 has 32 bits
    member->crc = (unsigned int)zip_crc32(args->bytes, args->length);
    member->method = fewer ? ZIP_WRITE_DEFLATED : ZIP_WRITE_STORED;
    return fewer ? args->out : args->bytes;
}

unsigned int zip_write_head(const ZipWriteCfg *args)
{
    if (!zip_member_fits(args, ZIP_WRITE_HEAD))
    {
        return 0u;
    }
    unsigned char *const out = args->out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = ZIP_WRITE_HEAD);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = s_head_mark, .bytes = ZIP_MARK_BYTES);
    zip_fields_put(args, out + ZIP_MARK_BYTES);
    // a name is ZIP_WRITE_NAME bytes at most, which an unsigned int holds
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + ZIP_WRITE_HEAD, .src = args->name,
               .bytes = (embed_word)args->length);
    return ZIP_WRITE_HEAD + (unsigned int)args->length;
}

unsigned int zip_write_record(const ZipWriteCfg *args)
{
    if (!zip_member_fits(args, ZIP_WRITE_RECORD))
    {
        return 0u;
    }
    unsigned char *const out = args->out;
    // the comment, the disk and the attributes of a member are 0
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = ZIP_WRITE_RECORD);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = s_record_mark, .bytes = ZIP_MARK_BYTES);
    zip_half_put(out + ZIP_MARK_BYTES, ZIP_VERSION);
    zip_fields_put(args, out + ZIP_MARK_BYTES + 2u);
    zip_word_put(out + 42u, args->member_read->at);
    // a name is ZIP_WRITE_NAME bytes at most, which an unsigned int holds
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + ZIP_WRITE_RECORD, .src = args->name,
               .bytes = (embed_word)args->length);
    return ZIP_WRITE_RECORD + (unsigned int)args->length;
}

unsigned int zip_write_end(const ZipWriteCfg *args)
{
    if ((args->count > ZIP_WRITE_MEMBERS) || (args->at > ZIP_WRITE_BYTES) || (args->length > ZIP_WRITE_BYTES) ||
        (args->room < ZIP_WRITE_END))
    {
        return 0u;
    }
    unsigned char *const out = args->out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = ZIP_WRITE_END);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = s_end_mark, .bytes = ZIP_MARK_BYTES);
    zip_half_put(out + 8u, args->count);
    zip_half_put(out + 10u, args->count);
    zip_word_put(out + 12u, args->length);
    zip_word_put(out + 16u, args->at);
    return ZIP_WRITE_END;
}
