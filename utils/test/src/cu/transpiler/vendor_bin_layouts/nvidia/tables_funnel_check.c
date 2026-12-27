// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tables_funnel_check.c: the vendor's tables read off a capture of its disassembler
//
//   records    a capture's records are read in order, each its addresses and its bytes, and the reading ends at a line
//   that is no record archive    an archive is its own byte count, a zero and a first block of TABLES_BLOCK; a block of
//   another size
//              is no archive
//   unpacked   an archive's LZ4 blocks unpack with one window: a match reaches into the block before, and a match
//              longer than its offset repeats what it copies
//   tables     the instruction set is the first archive unpacked and the latencies the copies out of the buffer
//              that begins with OPERATION SETS, a block of that buffer passed over
//
//     tables_funnel_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/vendor_bin_layouts/nvidia/tables/funnel.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static void word_put(unsigned char *at, unsigned long long value)
{
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        at[byte] = (unsigned char)((value >> (8u * byte)) & 0xffu);
    }
}

// the archive of three blocks: the first TABLES_BLOCK literal bytes, the head and dots. The second one sequence,
// `CLASS "a"\n` and a match twice its length over it; the third a match reaching back to the archive's first byte
static const char s_head[] = "ARCHITECTURE \"Test\"\n";
static const char s_class[] = "CLASS \"a\"\n";

static embed_word archive_made(unsigned char *bytes)
{
    embed_word at = 16u;
    // block 1: the token's literal nibble at 15, the rest of the count in bytes of 255 and a last one
    const embed_word literals = TABLES_BLOCK;
    bytes[at] = 0xf0u;
    at += 1u;
    embed_word left = literals - 15u;
    while (left >= 255u)
    {
        bytes[at] = 255u;
        at += 1u;
        left -= 255u;
    }
    bytes[at] = (unsigned char)left;
    at += 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + at, .src = s_head, .bytes = EMBED_SIZEOF(s_head) - 1u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes + at + EMBED_SIZEOF(s_head) - 1u,
               .bytes = literals - (EMBED_SIZEOF(s_head) - 1u), .val = '.');
    at += literals;
    word_put(bytes + 8u, TABLES_BLOCK);
    word_put(bytes + 12u, (unsigned long long)(at - 16u));
    // block 2: 10 literals and a match of 20 at offset 10, the count 16 past the nibble's 4 as one more byte
    const embed_word block2 = at;
    at += 8u;
    bytes[at] = 0xafu;
    at += 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + at, .src = s_class, .bytes = 10u);
    at += 10u;
    bytes[at] = 10u;
    bytes[at + 1u] = 0u;
    bytes[at + 2u] = 1u;
    at += 3u;
    word_put(bytes + block2, 30ULL);
    word_put(bytes + block2 + 4u, (unsigned long long)(at - block2 - 8u));
    // block 3: no literal and a match of 12 at the offset of the whole text so far
    const embed_word block3 = at;
    at += 8u;
    bytes[at] = 0x08u;
    bytes[at + 1u] = (unsigned char)((TABLES_BLOCK + 30u) & 0xffu);
    bytes[at + 2u] = (unsigned char)(((TABLES_BLOCK + 30u) >> 8u) & 0xffu);
    at += 3u;
    word_put(bytes + block3, 12ULL);
    word_put(bytes + block3 + 4u, 3ULL);
    word_put(bytes, (unsigned long long)at);
    word_put(bytes + 4u, 0ULL);
    return at;
}

static embed_word record_put(unsigned char *capture, embed_word at, unsigned long long to, unsigned long long from,
                             const unsigned char *bytes, embed_word size)
{
    // The head of a record: two words of 64 bits in base 16 and a size, at max 64 bytes. Explicit cast writes the
    // capture as its bytes of text
    VerbaLinea head_line = mmgr_line_over((char *)capture + at, 64u);
    mmgr_line_put(&head_line, "\n<0x");
    mmgr_line_hex(&head_line, to, 1u);
    mmgr_line_put(&head_line, " 0x");
    mmgr_line_hex(&head_line, from, 1u);
    mmgr_line_ch(&head_line, ' ');
    mmgr_line_decimal(&head_line, size, 1u);
    mmgr_line_put(&head_line, ">\n");
    at += mmgr_line_finish(&head_line);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = capture + at, .src = bytes, .bytes = size);
    return at + size;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static unsigned char s_archive[TABLES_BLOCK + 256u];
    static unsigned char s_capture[2u * TABLES_BLOCK + 2048u];
    static unsigned char s_expected[TABLES_BLOCK + 64u];
    const embed_word archive = archive_made(s_archive);
    check_that(tables_archive(s_archive, archive), "archive: its own count, a zero and a first block of TABLES_BLOCK");
    unsigned char other[32];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = other, .src = s_archive, .bytes = 16u);
    word_put(other, 32ULL);
    word_put(other + 8u, 100ULL);
    check_that(!tables_archive(other, 32u), "archive: a first block of another size is no archive");

    TablesText text = {EMBED_NULL, 0u, 0u};
    check_that(tables_unpacked(s_archive, archive, &text), "unpacked: the three blocks unpack");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_expected, .src = s_head, .bytes = EMBED_SIZEOF(s_head) - 1u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_expected + EMBED_SIZEOF(s_head) - 1u,
               .bytes = TABLES_BLOCK - (EMBED_SIZEOF(s_head) - 1u), .val = '.');
    embed_word expected = TABLES_BLOCK;
    for (unsigned int times = 0u; times < 3u; times += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_expected + expected, .src = s_class, .bytes = 10u);
        expected += 10u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_expected + expected, .src = "ARCHITECTURE", .bytes = 12u);
    expected += 12u;
    check_that((text.length == expected) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text.bytes, .other = s_expected, .bytes = expected) == 0),
               "unpacked: a match longer than its offset repeats, and one reaches into the block before");
    tables_text_freed(&text);

    // the capture: a copy out of the latencies' buffer, a copy of other bytes, the archive as a block, a block of
    // the latencies' buffer, then a last copy out of it
    const unsigned char first[] = "\nOPERATION SETS\n    int_pipe = {";
    const unsigned char middle[] = "no table here";
    const unsigned char last[] = "A,B};\n";
    embed_word at = 0u;
    at = record_put(s_capture, at, 0x2000ULL, 0x1000ULL, first, EMBED_SIZEOF(first) - 1u);
    at = record_put(s_capture, at, 0x3000ULL, 0x4000ULL, middle, EMBED_SIZEOF(middle) - 1u);
    at = record_put(s_capture, at, 0x5000ULL, 0x5000ULL, s_archive, archive);
    at = record_put(s_capture, at, 0x1000ULL, 0x1000ULL, first, EMBED_SIZEOF(first) - 1u);
    at = record_put(s_capture, at, 0x2100ULL, 0x1000ULL, last, EMBED_SIZEOF(last) - 1u);
    embed_word read_at = 0u;
    TablesRecord record;
    unsigned int records = 0u;
    while (tables_record_read(s_capture, at, &read_at, &record))
    {
        records += 1u;
        if (records == 1u)
        {
            check_that(
                (record.to == 0x2000ULL) && (record.from == 0x1000ULL) && (record.size == EMBED_SIZEOF(first) - 1u) &&
                    (EMBED_CALL(memor.cmp, MemoriaCfg, .src = record.bytes, .other = first, .bytes = record.size) == 0),
                "records: the first record's addresses and bytes");
        }
    }
    check_that((records == 5u) && (read_at == at), "records: five records read to the capture's end");

    TablesText instructions = {EMBED_NULL, 0u, 0u};
    TablesText latencies = {EMBED_NULL, 0u, 0u};
    check_that(tables_funnelled(s_capture, at, &instructions, &latencies) == 2u, "tables: both tables found");
    check_that((instructions.length == expected) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = instructions.bytes,
                                                                .other = s_expected, .bytes = expected) == 0),
               "tables: the instruction set is the archive unpacked");
    const char *const want = "\nOPERATION SETS\n    int_pipe = {A,B};\n";
    check_that(
        (latencies.length ==
         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = want, .cap = PLATFORM_TEXT_TO_TERMINATOR)) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = latencies.bytes, .other = want, .bytes = latencies.length) == 0),
        "tables: the latencies are the copies out of their buffer, which begins with a line end, its block "
        "passed over");
    tables_text_freed(&instructions);
    tables_text_freed(&latencies);

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "tables_funnel_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
