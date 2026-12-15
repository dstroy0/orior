// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sass_listing_seeds.c: the instructions that a listing of the NVIDIA compiler writes, one of each operation. They are
// the seeds whose relation a discover pass queries (khw_write --seeds). The listing prints the two 64-bit words of each
// instruction as `0x<low>` and `0x<high>`, each in a block comment. The first instruction seen of each operation key,
// bits 0 to 11 of the low word, goes out as `<low> <high>` in hex, one a line. With `--modifiers`, an instruction is
// one of its operation and of the bits of its high word from 72 to 104. Those are the bits below those of the scheduler
// and above those of the fourth register.
//
// Thus each modifier that the compiler wrote is a seed of its own. With `--table`, the seeds that the vendor's
// instruction set gives follow those of the listing (tables/seed.h). Which instructions to query is the choice here,
// and no fact of the part. A form enters the machine file only where the part answers for it (P8, Q17).
//
// The program reads the listing once into one cell, counts its instructions, then takes one cell of seeds at that
// count. It fills the cell, sorts it once by operation and keeps the first of each, in the order of the listing.
//
//     orior_sass_listing_seeds <listing.sass> [--modifiers] [--table <instructions.txt>]
//
// Exit 0 with the seeds on the standard output. Exit 1 where the listing or the instruction set did not read, or where
// the set gives no seed. Exit 2 where the words are not these
#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tables/read.h"
#include "tables/seed.h"

// The pool of the program. It holds the listing, the vendor's instruction set and the classes of the set. The classes
// of the largest set, sm_90's, do not fit in the pool of 64 MB that a program gets by default
const unsigned long long g_program_pool_bytes = 1ULL << 28u;

// the operation key, the low word's bits 0 to 11
#define SEED_KEY_BITS 12u
// the modifiers an instruction carries past its fourth register field and below the scheduler's word: the high word's
// bits 72 to 104, bits 8 to 40 of the word
#define SEED_MODIFIER_FIRST 8u
#define SEED_MODIFIER_LAST 40u
// a word of the listing, 0x and 16 hex digits in a block comment: its mark, its digits and its end
#define SEED_WORD_MARK "/* 0x"
#define SEED_WORD_MARK_BYTES 5u
#define SEED_WORD_DIGITS 16u
#define SEED_WORD_END " */"
#define SEED_WORD_END_BYTES 3u

// an instruction of the listing: what distinguishes it from the others, its two words, and its place in the listing
typedef struct
{
    unsigned long long key;
    unsigned long long modifiers;
    unsigned long long low;
    unsigned long long high;
    unsigned int place;
} Seed;

// The instructions of the listing `text`, `size` bytes, each a pair of words, the low word first. A word is 0x and 16
// hex digits in a block comment, and the call steps over any other mark. The return is their count. Where `seed` is not
// NULL, the call also writes each into `seed` with its key, its modifiers where `modifiers` is 1, and its place
static unsigned int seed_instructions_walked(const unsigned char *text, unsigned long long size, int modifiers,
                                             Seed *seed)
{
    // Explicit cast reads the bytes of the listing as the text that the finder reads. The bytes do not change
    const char *at = (const char *)text;
    const char *const end = at + size;
    unsigned long long words[2] = {0ULL, 0ULL};
    unsigned int held = 0u;
    unsigned int count = 0u;
    while (at < end)
    {
        const char *const found =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at, .cap = (size_t)(end - at), .other = SEED_WORD_MARK,
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        // a mark with no room after it for its digits and its end holds no word
        if ((found == NULL) ||
            ((size_t)(end - found) < (SEED_WORD_MARK_BYTES + SEED_WORD_DIGITS + SEED_WORD_END_BYTES)))
        {
            break;
        }
        at = found + SEED_WORD_MARK_BYTES;
        const char *stop = NULL;
        const unsigned long long value =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &stop, .base = 16);
        if ((stop == NULL) || ((size_t)(stop - at) != SEED_WORD_DIGITS) ||
            !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = stop, .cap = SEED_WORD_END_BYTES, .other = SEED_WORD_END,
                        .ci = EMBED_FALSE))
        {
            continue;
        }
        words[held] = value;
        held += 1u;
        if (held == 2u)
        {
            if (seed != NULL)
            {
                const unsigned long long width = SEED_MODIFIER_LAST - SEED_MODIFIER_FIRST + 1u;
                seed[count] = (Seed){words[0] & ((1ULL << SEED_KEY_BITS) - 1ULL),
                                     modifiers ? ((words[1] >> SEED_MODIFIER_FIRST) & ((1ULL << width) - 1ULL)) : 0ULL,
                                     words[0], words[1], count};
            }
            count += 1u;
            held = 0u;
        }
    }
    return count;
}

// the order of two seeds by their key, then by their modifiers. Seeds of one key and one modifier are equal
static int seed_kind_order(const void *left, const void *right)
{
    const Seed *const one = (const Seed *)left;
    const Seed *const other = (const Seed *)right;
    if (one->key != other->key)
    {
        return (one->key < other->key) ? -1 : 1;
    }
    if (one->modifiers != other->modifiers)
    {
        return (one->modifiers < other->modifiers) ? -1 : 1;
    }
    return 0;
}

// the order of two seeds by their place in the listing
static int seed_place_order(const void *left, const void *right)
{
    const unsigned int one = ((const Seed *)left)->place;
    const unsigned int other = ((const Seed *)right)->place;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The `count` seeds at `seed` put in the order of `order`, stable, through a spare cell of the temporary tier
// (nvidia_read.c's tables_sorted). 1, or 0 where the pool cannot meet the spare
static int seed_sorted(Seed *seed, unsigned int count, int (*order)(const void *left, const void *right))
{
    if (count < 2u)
    {
        return 1;
    }
    Seed *const spare =
        (Seed *)platform_cell_cleared(count, sizeof(Seed), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (spare == NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = seed, .bytes = sizeof(Seed), .scratch = spare, .count = count,
                     .order = order);
    platform_cell_released(spare, platform_place_g_program_owner);
    return 1;
}

// the line `orior_sass_listing_seeds: <first><second><third>` on the standard output
static void seed_said(const char *first, const char *second, const char *third)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "orior_sass_listing_seeds: ");
    mmgr_line_put(output_line, first);
    mmgr_line_put(output_line, second);
    mmgr_line_put(output_line, third);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// the seed `low` `high` on the standard output, `<low> <high>` in hex
static void seed_written(unsigned long long low, unsigned long long high)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_hex(output_line, low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, high, 16u);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The seeds of the listing at `path`, one of each operation, on the standard output in the order of the listing. The
// return is 1, or 0 where the listing did not read or the pool cannot meet the seeds
static int seed_listing_written(const char *path, int modifiers)
{
    const unsigned char *text = NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_file_blob(path, &text, &size))
    {
        seed_said(path, " did not open", "");
        return 0;
    }
    const unsigned int count = seed_instructions_walked(text, size, modifiers, NULL);
    Seed *const seed = (Seed *)platform_cell_cleared((count != 0u) ? count : 1u, sizeof(Seed),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (seed == NULL)
    {
        seed_said("no memory for the seeds", "", "");
        return 0;
    }
    (void)seed_instructions_walked(text, size, modifiers, seed);
    // The sort is stable. Thus the first of each kind is the first that the listing wrote
    int sorted = seed_sorted(seed, count, seed_kind_order);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; sorted && (at < count); at += 1u)
    {
        if ((kept == 0u) || (seed_kind_order(&seed[kept - 1u], &seed[at]) != 0))
        {
            seed[kept] = seed[at];
            kept += 1u;
        }
    }
    sorted = sorted && seed_sorted(seed, kept, seed_place_order);
    for (unsigned int at = 0u; sorted && (at < kept); at += 1u)
    {
        seed_written(seed[at].low, seed[at].high);
    }
    platform_cell_released(seed, platform_place_g_program_owner);
    if (!sorted)
    {
        seed_said("no memory for the seeds", "", "");
    }
    return sorted;
}

// The seeds of the vendor's instruction set at `path` on the standard output (tables/seed.h). The return is 1, or 0
// where the set did not read or gives no seed
static int seed_table_written(const char *path)
{
    const unsigned char *text = NULL;
    unsigned long long size = 0ULL;
    TablesSet set = {NULL, 0u, 0u, NULL, 0u, NULL, 0u, {0}, NULL, 0u, NULL, 0u, NULL, 0u};
    // a file that the process holds in one cell has a size that a size_t counts
    if (!qry_member_file_blob(path, &text, &size) || !tables_set_read(&set, text, (size_t)size) || (set.count == 0u))
    {
        seed_said(path, " contains no instruction set", "");
        // the line of the text that passed a bound, where the reader refused the text
        if (set.refused[0] != '\0')
        {
            seed_said(path, ": ", set.refused);
        }
        tables_set_freed(&set);
        return 0;
    }
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    const char *failed = "";
    const int seeded = tables_wide_parameter_seeded(&set, &low, &high, &failed);
    if (seeded)
    {
        seed_written(low, high);
    }
    else
    {
        seed_said(TABLES_SEED_PARAMETER_CLASS, ": ", failed);
    }
    tables_set_freed(&set);
    return seeded;
}

int program_main(int count, char **word)
{
    int modifiers = 0;
    const char *table = NULL;
    int known = (count >= 2);
    // the words after the listing: `--modifiers`, and `--table` with the path after it
    int at = 2;
    while (known && (at < count))
    {
        const int table_named = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at],
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--table", .ci = EMBED_FALSE);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "--modifiers", .ci = EMBED_FALSE))
        {
            modifiers = 1;
            at += 1;
        }
        else if (table_named && (at + 1 < count))
        {
            table = word[at + 1];
            at += 2;
        }
        else
        {
            known = 0;
        }
    }
    if (!known)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line,
                      "orior_sass_listing_seeds <listing.sass> [--modifiers] [--table <instructions.txt>]");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 2;
    }
    if (!seed_listing_written(word[1], modifiers))
    {
        return 1;
    }
    return ((table == NULL) || seed_table_written(table)) ? 0 : 1;
}
