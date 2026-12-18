// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// parquet_read_check.c: the parquet reader against a file of known values. The check writes the file itself, in the
// Thrift compact protocol, with one row group of two leaves and 208 rows.
//
// The leaf `word` is an optional BYTE_ARRAY. A dictionary page holds three entries, and two V1 pages give their
// indices, with two nulls among the definition levels. The leaf `count` is a required INT32. A dictionary page holds
// three entries, and one V2 page gives their indices. Each leaf decodes to far more bytes than its chunk holds.
//
// The values and the lengths must equal the entries that the indices name, and each must fill one cell at its count.
// A copy of the file with an index past the dictionary must not read.
//
//     utils/test/includes/formats/parquet/parquet_read_check.sh
#include "../../../../../includes/formats/parquet/parquet_internal.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_FILE_BYTES 4096u
#define CHECK_ROWS 208u
#define CHECK_PATH_BYTES 512u

// the word entries, and the indices that the two pages of `word` give, a null as CHECK_NULL
#define CHECK_NULL 3u
static const char *const s_words[3] = {"alpha", "be", "gamma-long-value"};
static const unsigned int s_word_first[8] = {0u, CHECK_NULL, 1u, 2u, 2u, CHECK_NULL, 0u, 1u};

// the count entries, and the indices of the first eight rows. The 200 rows after them take entry 1
static const unsigned long long s_counts[3] = {7ULL, 1000000ULL, 0x7FFFFFFFULL};
static const unsigned int s_count_first[8] = {0u, 1u, 2u, 0u, 1u, 2u, 0u, 1u};

// the page bodies. The definition levels of a V1 page come first, four bytes of length and then their hybrid run.
// The values follow, a byte of bit width and then the hybrid run of the indices
static const unsigned char s_word_dictionary[] = {5u,  0u,  0u,  0u,  'a', 'l', 'p', 'h', 'a', 2u,  0u,  0u,
                                                  0u,  'b', 'e', 16u, 0u,  0u,  0u,  'g', 'a', 'm', 'm', 'a',
                                                  '-', 'l', 'o', 'n', 'g', '-', 'v', 'a', 'l', 'u', 'e'};
static const unsigned char s_word_page_first[] = {2u, 0u, 0u, 0u, 0x03u, 0xDDu, 2u, 0x03u, 0xA4u, 0x04u};
static const unsigned char s_word_page_second[] = {3u, 0u, 0u, 0u, 0x90u, 0x03u, 0x01u, 2u, 0x90u, 0x03u, 0x02u};
static const unsigned char s_count_dictionary[] = {7u, 0u, 0u, 0u, 0x40u, 0x42u, 0x0Fu, 0u, 0xFFu, 0xFFu, 0xFFu, 0x7Fu};
static const unsigned char s_count_page[] = {2u, 0x03u, 0x24u, 0x49u, 0x90u, 0x03u, 0x01u};

static unsigned char s_file[CHECK_FILE_BYTES];
static unsigned long long s_at;
static unsigned char s_expected[CHECK_FILE_BYTES];
static unsigned char s_lengths[CHECK_FILE_BYTES];
static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static void put_byte(unsigned int byte)
{
    // each byte of the file is below 256
    s_file[s_at] = (unsigned char)byte;
    s_at += 1ULL;
}

static void put_bytes(const void *bytes, unsigned long long count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file + s_at, .src = bytes, .bytes = (size_t)count);
    s_at += count;
}

// an unsigned varint, seven bits a byte, low first
static void put_varint(unsigned long long value)
{
    unsigned long long rest = value;
    while (rest >= 0x80ULL)
    {
        put_byte((unsigned int)((rest & 0x7FULL) | 0x80ULL));
        rest >>= 7u;
    }
    put_byte((unsigned int)rest);
}

// a field header: the change of the field id from the last one, and the type. Each struct below counts its ids up
// from 1 in steps of at most 15
static void put_field(long long *last, long long id, unsigned int type)
{
    // the change is 1 through 15 at each field below
    put_byte(((unsigned int)(id - *last) << 4u) | type);
    *last = id;
}

// an i32 or i64 field, its value zigzag. Each value below is 0 or more, and its zigzag is twice it
static void put_number(long long *last, long long id, unsigned int type, unsigned long long value)
{
    put_field(last, id, type);
    put_varint(value * 2ULL);
}

static void put_binary(long long *last, long long id, const char *text)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    put_field(last, id, PARQUET_THRIFT_BINARY);
    put_varint(length);
    put_bytes(text, length);
}

// a list header of fewer than 15 elements
static void put_list(long long *last, long long id, unsigned int count, unsigned int element)
{
    put_field(last, id, PARQUET_THRIFT_LIST);
    put_byte((count << 4u) | element);
}

// a page header and its body. The kind is 7 for a dictionary page, 5 for a V1 page and 8 for a V2 page
static void put_page(long long kind, const unsigned char *body, unsigned long long bytes, unsigned long long values)
{
    long long last = 0LL;
    put_number(&last, 1LL, PARQUET_THRIFT_I32, (kind == 7LL) ? 2ULL : ((kind == 5LL) ? 0ULL : 3ULL));
    put_number(&last, 2LL, PARQUET_THRIFT_I32, bytes);
    put_number(&last, 3LL, PARQUET_THRIFT_I32, bytes);
    put_field(&last, kind, PARQUET_THRIFT_STRUCT);
    long long inner = 0LL;
    put_number(&inner, 1LL, PARQUET_THRIFT_I32, values);
    if (kind == 7LL)
    {
        put_number(&inner, 2LL, PARQUET_THRIFT_I32, 0ULL);
    }
    else if (kind == 5LL)
    {
        put_number(&inner, 2LL, PARQUET_THRIFT_I32, 8ULL);
        put_number(&inner, 3LL, PARQUET_THRIFT_I32, 3ULL);
        put_number(&inner, 4LL, PARQUET_THRIFT_I32, 3ULL);
    }
    else
    {
        put_number(&inner, 2LL, PARQUET_THRIFT_I32, 0ULL);
        put_number(&inner, 3LL, PARQUET_THRIFT_I32, values);
        put_number(&inner, 4LL, PARQUET_THRIFT_I32, 8ULL);
        put_number(&inner, 5LL, PARQUET_THRIFT_I32, 0ULL);
        put_number(&inner, 6LL, PARQUET_THRIFT_I32, 0ULL);
        put_field(&inner, 7LL, PARQUET_THRIFT_FALSE);
    }
    put_byte(PARQUET_THRIFT_STOP);
    put_byte(PARQUET_THRIFT_STOP);
    put_bytes(body, bytes);
}

// where each chunk starts, where its data pages start, and its bytes
typedef struct
{
    unsigned long long first;
    unsigned long long data;
    unsigned long long bytes;
} CheckChunk;

// one ColumnChunk and its ColumnMetaData
static void put_chunk(const CheckChunk *chunk, const char *name, unsigned long long physical)
{
    long long last = 0LL;
    put_number(&last, 2LL, PARQUET_THRIFT_I64, chunk->first);
    put_field(&last, 3LL, PARQUET_THRIFT_STRUCT);
    long long inner = 0LL;
    put_number(&inner, 1LL, PARQUET_THRIFT_I32, physical);
    put_list(&inner, 2LL, 3u, PARQUET_THRIFT_I32);
    put_varint(0ULL);
    put_varint(6ULL);
    put_varint(16ULL);
    put_list(&inner, 3LL, 1u, PARQUET_THRIFT_BINARY);
    put_varint(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    put_bytes(name, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    put_number(&inner, 4LL, PARQUET_THRIFT_I32, 0ULL);
    put_number(&inner, 5LL, PARQUET_THRIFT_I64, CHECK_ROWS);
    put_number(&inner, 6LL, PARQUET_THRIFT_I64, chunk->bytes);
    put_number(&inner, 7LL, PARQUET_THRIFT_I64, chunk->bytes);
    put_number(&inner, 9LL, PARQUET_THRIFT_I64, chunk->data);
    put_number(&inner, 11LL, PARQUET_THRIFT_I64, chunk->first);
    put_byte(PARQUET_THRIFT_STOP);
    put_byte(PARQUET_THRIFT_STOP);
}

// the whole file. Where `spoiled` is 1, the last index of `count` names entry 3, past its dictionary
static void put_file(unsigned int spoiled)
{
    s_at = 0ULL;
    put_bytes(PARQUET_MAGIC, PARQUET_MAGIC_BYTES);
    CheckChunk word = {s_at, 0ULL, 0ULL};
    put_page(7LL, s_word_dictionary, sizeof(s_word_dictionary), 3ULL);
    word.data = s_at;
    put_page(5LL, s_word_page_first, sizeof(s_word_page_first), 8ULL);
    put_page(5LL, s_word_page_second, sizeof(s_word_page_second), 200ULL);
    word.bytes = s_at - word.first;
    CheckChunk count = {s_at, 0ULL, 0ULL};
    put_page(7LL, s_count_dictionary, sizeof(s_count_dictionary), 3ULL);
    count.data = s_at;
    put_page(8LL, s_count_page, sizeof(s_count_page), CHECK_ROWS);
    s_file[s_at - 1ULL] = (spoiled != 0u) ? 0x03u : s_file[s_at - 1ULL];
    count.bytes = s_at - count.first;
    const unsigned long long footer = s_at;
    long long last = 0LL;
    put_number(&last, 1LL, PARQUET_THRIFT_I32, 1ULL);
    put_list(&last, 2LL, 3u, PARQUET_THRIFT_STRUCT);
    long long root = 0LL;
    put_binary(&root, 4LL, "schema");
    put_number(&root, 5LL, PARQUET_THRIFT_I32, 2ULL);
    put_byte(PARQUET_THRIFT_STOP);
    long long leaf = 0LL;
    put_number(&leaf, 1LL, PARQUET_THRIFT_I32, PARQUET_BYTE_ARRAY);
    put_number(&leaf, 3LL, PARQUET_THRIFT_I32, 1ULL);
    put_binary(&leaf, 4LL, "word");
    put_byte(PARQUET_THRIFT_STOP);
    leaf = 0LL;
    put_number(&leaf, 1LL, PARQUET_THRIFT_I32, PARQUET_INT32);
    put_number(&leaf, 3LL, PARQUET_THRIFT_I32, 0ULL);
    put_binary(&leaf, 4LL, "count");
    put_byte(PARQUET_THRIFT_STOP);
    put_number(&last, 3LL, PARQUET_THRIFT_I64, CHECK_ROWS);
    put_list(&last, 4LL, 1u, PARQUET_THRIFT_STRUCT);
    long long group = 0LL;
    put_list(&group, 1LL, 2u, PARQUET_THRIFT_STRUCT);
    put_chunk(&word, "word", PARQUET_BYTE_ARRAY);
    put_chunk(&count, "count", PARQUET_INT32);
    put_number(&group, 3LL, PARQUET_THRIFT_I64, CHECK_ROWS);
    put_byte(PARQUET_THRIFT_STOP);
    put_byte(PARQUET_THRIFT_STOP);
    const unsigned long long footer_bytes = s_at - footer;
    for (unsigned int place = 0u; place < 4u; place += 1u)
    {
        put_byte((unsigned int)((footer_bytes >> (8u * place)) & 0xFFULL));
    }
    put_bytes(PARQUET_MAGIC, PARQUET_MAGIC_BYTES);
}

static long long check_read(const EngineFileRange *range)
{
    unsigned long long got = 0ULL;
    return platform_file_read_at(range->path, range->offset, range->out, range->bytes, &got) ? (long long)got : -1LL;
}

static long long check_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? (long long)bytes : -1LL;
}

// an uncompressed body, its bytes as they are
static long long check_raw(const EngineBytesRequest *request)
{
    if (request->in_bytes > request->out_capacity)
    {
        return ENGINE_BYTES_ERROR;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->out, .src = request->in, .bytes = (size_t)request->in_bytes);
    return (long long)request->in_bytes;
}

static EngineIngestTools s_tools;

static unsigned int check_written(const char *folder, const char *name, char *path)
{
    VerbaLinea line = mmgr_line_over(path, CHECK_PATH_BYTES);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".parquet");
    (void)mmgr_line_finish(&line);
    return platform_file_written(path, s_file, s_at) ? 1u : 0u;
}

// four bytes little-endian at `into`
static void check_little(unsigned char *into, unsigned long long value)
{
    for (unsigned int place = 0u; place < 4u; place += 1u)
    {
        into[place] = (unsigned char)((value >> (8u * place)) & 0xFFULL);
    }
}

// the bytes of the word values, their lengths and the count of present values, from the indices
static unsigned long long check_words(unsigned long long *length_bytes)
{
    unsigned long long at = 0ULL;
    unsigned long long lengths = 0ULL;
    for (unsigned int row = 0u; row < CHECK_ROWS; row += 1u)
    {
        const unsigned int entry = (row < 8u) ? s_word_first[row] : 2u;
        if (entry != CHECK_NULL)
        {
            const size_t length =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_words[entry], .cap = PLATFORM_TEXT_TO_TERMINATOR);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_expected + at, .src = s_words[entry], .bytes = length);
            at += length;
            check_little(s_lengths + lengths, length);
            lengths += 4ULL;
        }
    }
    *length_bytes = lengths;
    return at;
}

static void check_word(const char *path, const ParquetFooter *footer)
{
    ParquetColumn column;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const int read = parquet_column_read(&s_tools, path, footer, 0u, 0u, &column, &error);
    check_line("word", "the column reads", read);
    if (!read)
    {
        return;
    }
    unsigned long long length_bytes = 0ULL;
    const unsigned long long value_bytes = check_words(&length_bytes);
    check_line("word", "the rows, the levels and the present values count 208, 208 and 206",
               (column.rows == CHECK_ROWS) && (column.levels == CHECK_ROWS) && (column.present == 206ULL));
    unsigned int defined = 1u;
    for (unsigned int row = 0u; row < CHECK_ROWS; row += 1u)
    {
        const unsigned int expected = ((row < 8u) && (s_word_first[row] == CHECK_NULL)) ? 0u : 1u;
        defined = defined && (column.definition[row] == expected) && (column.repetition[row] == 0u);
    }
    check_line("word", "each definition level is 0 at a null and 1 elsewhere, and each repetition level is 0", defined);
    check_line("word", "the values are the entries that the indices name, past the bytes of the chunk",
               (column.values.count == value_bytes) &&
                   (value_bytes > footer->row_group[0].chunk[0].uncompressed_bytes) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = column.values.bytes, .other = s_expected,
                               .bytes = (size_t)value_bytes) == 0));
    check_line("word", "the lengths are four bytes little-endian for each present value",
               (column.lengths.count == length_bytes) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = column.lengths.bytes, .other = s_lengths,
                               .bytes = (size_t)length_bytes) == 0));
    check_line("word", "the values and the lengths each fill one cell at their count",
               (column.values.room == column.values.count) && (column.lengths.room == column.lengths.count));
    parquet_column_release(&column);
}

static void check_count(const char *path, const ParquetFooter *footer)
{
    ParquetColumn column;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const int read = parquet_column_read(&s_tools, path, footer, 0u, 1u, &column, &error);
    check_line("count", "the column reads", read);
    if (!read)
    {
        return;
    }
    for (unsigned int row = 0u; row < CHECK_ROWS; row += 1u)
    {
        check_little(s_expected + (4u * row), s_counts[(row < 8u) ? s_count_first[row] : 1u]);
    }
    const unsigned long long value_bytes = 4ULL * CHECK_ROWS;
    check_line("count", "the rows and the present values count 208 each",
               (column.rows == CHECK_ROWS) && (column.present == CHECK_ROWS));
    check_line("count", "the values are the entries that the indices name, past the bytes of the chunk",
               (column.values.count == value_bytes) &&
                   (value_bytes > footer->row_group[0].chunk[1].uncompressed_bytes) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = column.values.bytes, .other = s_expected,
                               .bytes = (size_t)value_bytes) == 0));
    check_line("count", "the values fill one cell at their count, and a fixed width keeps no lengths",
               (column.values.room == column.values.count) && (column.lengths.count == 0ULL) &&
                   (column.lengths.bytes == NULL));
    parquet_column_release(&column);
}

static void check_members(const char *path)
{
    char **names = NULL;
    const unsigned int count = parquet_members(&s_tools, path, &names);
    const char *const expected[3] = {"footer", "0/word", "0/count"};
    int named = (count == 3u) && (names != NULL) && (names[3] == NULL);
    for (unsigned int at = 0u; named && (at < 3u); at += 1u)
    {
        named = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = names[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = expected[at], .ci = EMBED_FALSE);
    }
    check_line("members", "the footer, then each leaf of the row group", named);
    for (unsigned int at = 0u; (names != NULL) && (at < count); at += 1u)
    {
        platform_cell_released(names[at], platform_place_g_program_owner);
    }
    platform_cell_released(names, platform_place_g_program_owner);
}

static void check_spoiled(const char *folder)
{
    char path[CHECK_PATH_BYTES];
    put_file(1u);
    check_line("spoiled", "the file writes", check_written(folder, "spoiled", path) != 0u);
    ParquetFooter *const footer = (ParquetFooter *)platform_cell_taken(sizeof(ParquetFooter),
                                                                       platform_place_g_program_owner,
                                                                       PLATFORM_TIER_TEMPORARY);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const int described = (footer != NULL) && parquet_footer_read(&s_tools, path, footer, &error);
    ParquetColumn column;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &column, .bytes = sizeof(column), .val = 0);
    const int read = described && parquet_column_read(&s_tools, path, footer, 0u, 1u, &column, &error);
    check_line("spoiled", "an index past the dictionary does not read, and the column holds no cell",
               described && !read && (column.values.bytes == NULL) && (column.definition == NULL));
    platform_cell_released(footer, platform_place_g_program_owner);
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: parquet_read_check <folder>\n");
        platform_line_out_ended();
        return 2;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_tools, .bytes = sizeof(s_tools), .val = 0);
    s_tools.read = check_read;
    s_tools.size = check_size;
    s_tools.decode[ENGINE_CODEC_RAW] = check_raw;
    char path[CHECK_PATH_BYTES];
    put_file(0u);
    check_line("file", "the file writes", check_written(words[1], "dictionary", path) != 0u);
    ParquetFooter *const footer = (ParquetFooter *)platform_cell_taken(sizeof(ParquetFooter),
                                                                       platform_place_g_program_owner,
                                                                       PLATFORM_TIER_TEMPORARY);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const int described = (footer != NULL) && parquet_footer_read(&s_tools, path, footer, &error);
    check_line("file", "the footer names two leaves and one row group of 208 rows",
               described && (footer->leaf_count == 2u) && (footer->row_group_count == 1u) &&
                   (footer->row_group[0].rows == CHECK_ROWS) && (footer->leaf[0].definition_max == 1u));
    if (described)
    {
        check_word(path, footer);
        check_count(path, footer);
        check_members(path);
    }
    platform_cell_released(footer, platform_place_g_program_owner);
    check_spoiled(words[1]);
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  parquet_read_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
