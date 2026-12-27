// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zip_write_test.c: the check of the writer of a ZIP archive. An archive of three members reads back from its end. They
// are a text that the deflate makes smaller, bytes that it does not, and a member with no byte. A value outside its
// range puts nothing
#include "../../../../../../includes/codecs/deflate/deflate.h"
#include "../../../../../../includes/codecs/inflate/inflate.h"
#include "../../../../../../includes/codecs/zip/zip.h"
#include "../../../../../../includes/codecs/zip/zip_write.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_MEMBERS 3u
#define CHECK_TEXT 20000u
#define CHECK_NOISE 777u
#define CHECK_ROOM 65536u

static unsigned char s_text[CHECK_TEXT];
static unsigned char s_noise[CHECK_NOISE];
static unsigned char s_zip[CHECK_ROOM];
static unsigned char s_packed[CHECK_ROOM];
static unsigned char s_back[CHECK_TEXT];
static ZipMember s_members[CHECK_MEMBERS];
static const char *const s_names[CHECK_MEMBERS] = {"hero.skeleton", "images/arm\xc3\xa9.png", "images/none.png"};
static const unsigned char *const s_bytes[CHECK_MEMBERS] = {s_text, s_noise, s_noise};
static const unsigned long long s_lengths[CHECK_MEMBERS] = {CHECK_TEXT, CHECK_NOISE, 0ULL};

static unsigned long long half_at(unsigned long long at)
{
    return EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_zip + at, .width = MMGR_ENDIAN_16);
}

static unsigned long long word_at(unsigned long long at)
{
    return EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_zip + at, .width = MMGR_ENDIAN_32);
}

static unsigned long long name_length(unsigned int at)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_names[at], .cap = 64u);
}

// the members and their records put into s_zip. The answer is the bytes of the archive
static unsigned long long zip_made(void)
{
    unsigned long long at = 0ULL;
    for (unsigned int each = 0u; each < CHECK_MEMBERS; each += 1u)
    {
        ZipMember *const member = &s_members[each];
        member->at = at;
        EMBED_CALL(zip_write.dated, ZipWriteCfg, .year = 2026u, .month = 12u, .day = 27u, .hour = 13u, .minute = 45u,
                   .member = member);
        const unsigned char *const packed =
            EMBED_CALL(zip_write.made, ZipWriteCfg, .bytes = s_bytes[each], .length = s_lengths[each], .out = s_packed,
                       .room = EMBED_SIZEOF(s_packed), .member = member);
        cli_check(packed != EMBED_NULL, "a member packs");
        at += EMBED_CALL(zip_write.head, ZipWriteCfg, .member_read = member, .name = s_names[each],
                         .length = name_length(each), .out = s_zip + at, .room = EMBED_SIZEOF(s_zip) - at);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_zip + at, .src = packed, .bytes = (embed_word)member->packed);
        at += member->packed;
    }
    const unsigned long long from = at;
    for (unsigned int each = 0u; each < CHECK_MEMBERS; each += 1u)
    {
        at += EMBED_CALL(zip_write.record, ZipWriteCfg, .member_read = &s_members[each], .name = s_names[each],
                         .length = name_length(each), .out = s_zip + at, .room = EMBED_SIZEOF(s_zip) - at);
    }
    return at + EMBED_CALL(zip_write.end, ZipWriteCfg, .count = CHECK_MEMBERS, .at = from, .length = at - from,
                           .out = s_zip + at, .room = EMBED_SIZEOF(s_zip) - at);
}

// The archive of `size` bytes read from its end, as a reader of a ZIP does: the records, then each head and its bytes
static void zip_read(unsigned long long size)
{
    const unsigned long long end = size - ZIP_WRITE_END;
    cli_check((word_at(end) == 0x06054b50ULL) && (half_at(end + 8u) == CHECK_MEMBERS) &&
                  (half_at(end + 10u) == CHECK_MEMBERS) && ((word_at(end + 16u) + word_at(end + 12u)) == end),
              "the end has the count, the bytes and the place of the records");
    unsigned long long record = word_at(end + 16u);
    for (unsigned int each = 0u; each < CHECK_MEMBERS; each += 1u)
    {
        const unsigned long long head = word_at(record + 42u);
        const unsigned long long named = half_at(record + 28u);
        cli_check((word_at(record) == 0x02014b50ULL) && (word_at(head) == 0x04034b50ULL) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_zip + head + 4u, .other = s_zip + record + 6u,
                                  .bytes = 24u) == 0),
                  "a record and its head have the same fields");
        cli_check((named == name_length(each)) && (half_at(head + 6u) == 0x0800ULL) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_zip + head + ZIP_WRITE_HEAD, .other = s_names[each],
                                  .bytes = (embed_word)named) == 0) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_zip + record + ZIP_WRITE_RECORD,
                                  .other = s_names[each], .bytes = (embed_word)named) == 0),
                  "both have the name, as UTF-8");
        cli_check((half_at(head + 10u) == ((13u << 11u) | (45u << 5u))) &&
                      (half_at(head + 12u) == ((46u << 9u) | (12u << 5u) | 27u)),
                  "a member has its date and its time");
        const unsigned char *const packed = s_zip + head + ZIP_WRITE_HEAD + named;
        const EngineBytesRequest request = {packed, word_at(head + 18u), s_back, EMBED_SIZEOF(s_back)};
        const int deflated = half_at(head + 8u) == ZIP_WRITE_DEFLATED;
        const long long got = deflated ? inflate_raw_decode(&request) : (long long)word_at(head + 18u);
        const unsigned char *const back = deflated ? s_back : packed;
        cli_check((deflated == (each == 0u)) && (got == (long long)s_lengths[each]) &&
                      (word_at(head + 22u) == s_lengths[each]) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = s_bytes[each],
                                  .bytes = (embed_word)s_lengths[each]) == 0) &&
                      (zip_crc32(back, s_lengths[each]) == word_at(head + 14u)),
                  "the bytes of a member come back, and their CRC is that of the head");
        record += ZIP_WRITE_RECORD + named;
    }
    cli_check(record == end, "the records end where the end begins");
}

static void refusals_checked(void)
{
    ZipMember member = s_members[0];
    cli_check(EMBED_CALL(zip_write.head, ZipWriteCfg, .member_read = &member, .name = "a", .length = 1u, .out = s_back,
                         .room = ZIP_WRITE_HEAD) == 0u,
              "a head past its room puts nothing");
    cli_check(EMBED_CALL(zip_write.head, ZipWriteCfg, .member_read = &member, .name = "", .length = 0u, .out = s_back,
                         .room = EMBED_SIZEOF(s_back)) == 0u,
              "a member has a name");
    member.at = ZIP_WRITE_BYTES + 1ULL;
    cli_check(EMBED_CALL(zip_write.record, ZipWriteCfg, .member_read = &member, .name = "a", .length = 1u,
                         .out = s_back, .room = EMBED_SIZEOF(s_back)) == 0u,
              "a member past 4 GiB has no record");
    cli_check(EMBED_CALL(zip_write.end, ZipWriteCfg, .count = ZIP_WRITE_MEMBERS + 1u, .out = s_back,
                         .room = EMBED_SIZEOF(s_back)) == 0u,
              "an archive with too many members has no end");
    EMBED_CALL(zip_write.dated, ZipWriteCfg, .year = 1979u, .month = 5u, .day = 5u, .member = &member);
    cli_check((member.date == 33u) && (member.clock == 0u), "a year before 1980 is the first day of 1980");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    static const char s_line[] = "bone root.left x -2 length 3 rotation 180\n";
    unsigned int noise = 0x2545f491u;
    for (unsigned int at = 0u; at < CHECK_TEXT; at += 1u)
    {
        // Explicit cast keeps the byte of the line
        s_text[at] = (unsigned char)s_line[at % (EMBED_SIZEOF(s_line) - 1u)];
    }
    for (unsigned int at = 0u; at < CHECK_NOISE; at += 1u)
    {
        noise ^= noise << 13u;
        noise ^= noise >> 17u;
        noise ^= noise << 5u;
        // Explicit cast keeps the low byte of the noise
        s_noise[at] = (unsigned char)noise;
    }
    const unsigned long long size = zip_made();
    cli_check((size > ZIP_WRITE_END) && (size < CHECK_TEXT), "the archive is smaller than its text");
    zip_read(size);
    refusals_checked();
    return cli_on_check();
}
