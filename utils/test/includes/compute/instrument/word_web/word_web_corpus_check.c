// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// word_web_corpus_check.c: the word web of one file of rows, written as the table that word_web.py writes.
//
//     word_web_corpus_check <rows> <table>
//
// A line of <rows> holds a context id, the concept ids, and the form. Tabs split the three, and spaces split the ids
// (word_web_corpus_check.sh writes them from the Salishan extraction). The table that this writes must equal the table
// of word_web.py byte for byte, which word_web_corpus_check.sh tests with cmp
#include "../../../../../../includes/compute/instrument/word_web/word_web_corpus.h"
#include "../../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_PLACE platform_place_g_program_owner

// The largest language (2013_Nater) makes 2,470,016 pairs before the count, and the pairs and the room of their sort
// take 79,040,512 bytes
static const unsigned long long s_pool_bytes = 1ULL << 30u;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return s_pool_bytes;
}

static const char *const s_type_names[WORD_WEB_TYPES] = {"concept", "context", "shape"};

// a decimal at `at` up to a byte that is no digit, its place past it into `next`
static unsigned int check_decimal(const unsigned char *bytes, unsigned long long size, unsigned long long at,
                                  unsigned long long *next)
{
    unsigned int value = 0u;
    while ((at < size) && (bytes[at] >= '0') && (bytes[at] <= '9'))
    {
        value = (value * 10u) + (unsigned int)(bytes[at] - '0');
        at += 1ULL;
    }
    *next = at;
    return value;
}

static unsigned long long check_put(unsigned char *out, unsigned long long at, const unsigned char *bytes,
                                    unsigned long long count)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + at, .src = bytes, .bytes = (embed_word)count);
    return at + count;
}

static unsigned long long check_put_text(unsigned char *out, unsigned long long at, const char *text)
{
    unsigned long long count = 0ULL;
    while (text[count] != '\0')
    {
        count += 1ULL;
    }
    return check_put(out, at, (const unsigned char *)text, count);
}

static unsigned long long check_put_decimal(unsigned char *out, unsigned long long at, unsigned long long value)
{
    unsigned char digits[20];
    unsigned int count = 0u;
    do
    {
        digits[count] = (unsigned char)('0' + (value % 10ULL));
        value /= 10ULL;
        count += 1u;
    } while (value != 0ULL);
    while (count > 0u)
    {
        count -= 1u;
        out[at] = digits[count];
        at += 1ULL;
    }
    return at;
}

// The rows of the file into `rows` and their concept ids into `concepts`, each with room for the file's lines and
// numbers. The count of the rows
static unsigned int check_rows(const unsigned char *bytes, unsigned long long size, WordWebRow *rows,
                               unsigned int *concepts)
{
    unsigned int count = 0u;
    unsigned int concept_count = 0u;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        WordWebRow *const row = &rows[count];
        row->context = check_decimal(bytes, size, at, &at);
        at += 1ULL;
        row->concept_at = concept_count;
        row->concept_count = 0u;
        while ((at < size) && (bytes[at] != '\t'))
        {
            concepts[concept_count] = check_decimal(bytes, size, at, &at);
            concept_count += 1u;
            row->concept_count += 1u;
            at += ((at < size) && (bytes[at] == ' ')) ? 1ULL : 0ULL;
        }
        at += 1ULL;
        row->form = bytes + at;
        while ((at < size) && (bytes[at] != '\n'))
        {
            at += 1ULL;
        }
        row->length = (unsigned int)((bytes + at) - row->form);
        at += 1ULL;
        count += 1u;
    }
    return count;
}

int program_main(int argc, char **argv)
{
    if ((argc != 3) || !platform_open(s_pool_bytes))
    {
        return 2;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(argv[1], &size);
    if (bytes == EMBED_NULL)
    {
        return 2;
    }
    unsigned long long lines = 0ULL;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        lines += (bytes[at] == '\n') ? 1ULL : 0ULL;
    }
    // the corpus gives the size, which can pass the room of a region: the persistent tier
    WordWebRow *const rows =
        (WordWebRow *)platform_cell_cleared(lines, EMBED_SIZEOF(WordWebRow), CHECK_PLACE, PLATFORM_TIER_PERSISTENT);
    // a file of `size` bytes holds no more than `size` numbers
    unsigned int *const concepts =
        (unsigned int *)platform_cell_cleared(size, EMBED_SIZEOF(unsigned int), CHECK_PLACE, PLATFORM_TIER_PERSISTENT);
    if ((rows == EMBED_NULL) || (concepts == EMBED_NULL))
    {
        return 2;
    }
    const unsigned int count = check_rows(bytes, size, rows, concepts);
    WordWeb web;
    if (!word_web_joined(&(WordWebCfg){.rows = rows,
                                       .row_count = count,
                                       .concepts = concepts,
                                       .unit = WORD_WEB_UNIT_UTF8,
                                       .place = CHECK_PLACE,
                                       .web = &web}))
    {
        return 1;
    }
    // A line of the table holds two forms, a type, a count and four separators. A form is no longer than the file
    unsigned long long room = 64ULL;
    for (unsigned long long edge = 0ULL; edge < web.edge_count; edge += 1ULL)
    {
        room += web.forms[web.edges[edge].first].length + web.forms[web.edges[edge].second].length + 40ULL;
    }
    // the corpus gives the size, which can pass the room of a region: the persistent tier
    unsigned char *const out = (unsigned char *)platform_cell_taken(room, CHECK_PLACE, PLATFORM_TIER_PERSISTENT);
    if (out == EMBED_NULL)
    {
        return 2;
    }
    unsigned long long put = check_put_text(out, 0ULL, "first\tsecond\ttype\tseen\n");
    for (unsigned long long edge = 0ULL; edge < web.edge_count; edge += 1ULL)
    {
        const WordWebEdge *const one = &web.edges[edge];
        put = check_put(out, put, web.forms[one->first].text, web.forms[one->first].length);
        put = check_put_text(out, put, "\t");
        put = check_put(out, put, web.forms[one->second].text, web.forms[one->second].length);
        put = check_put_text(out, put, "\t");
        put = check_put_text(out, put, s_type_names[one->type]);
        put = check_put_text(out, put, "\t");
        put = check_put_decimal(out, put, one->seen);
        put = check_put_text(out, put, "\n");
    }
    const int written = platform_file_written(argv[2], out, put);
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  forms ");
    mmgr_line_decimal(line, web.form_count, 1u);
    for (unsigned int type = 0u; type < WORD_WEB_TYPES; type += 1u)
    {
        mmgr_line_put(line, " ");
        mmgr_line_put(line, s_type_names[type]);
        mmgr_line_put(line, " ");
        mmgr_line_decimal(line, web.seen[type], 1u);
    }
    mmgr_line_ch(line, '\n');
    platform_line_out_ended();
    word_web_released(&web);
    platform_cell_released(out, CHECK_PLACE);
    platform_cell_released(concepts, CHECK_PLACE);
    platform_cell_released(rows, CHECK_PLACE);
    platform_file_unmapped(bytes, size);
    return written ? 0 : 1;
}
