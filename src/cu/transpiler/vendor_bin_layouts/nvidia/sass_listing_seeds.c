// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sass_listing_seeds.c: the instructions that a listing of the NVIDIA compiler writes, one of each operation. They are
// the seeds whose relation a discover pass queries (khw_write --seeds). The listing prints the two 64-bit words of each
// instruction as `0x<low>` and `0x<high>`, each in a block comment. The first instruction seen of each operation key,
// bits 0 to 11 of the low word, goes out as `<low> <high>` in hex, one a line. With `--modifiers`, an instruction is
// one of its operation and of the bits of its high word from 72 to 104. Those are the bits below those of the scheduler
// and above those of the fourth register.
//
// Thus each modifier that the compiler wrote is a seed of its own.
//
// The program reads the memory operand of each load and store off its text. That is the register and the offset of its
// bracket, and its other registers. Over every instruction of one operation key, it learns the run of bits that holds
// each of them (sass_listing_seeds/memory_operands.c). A seed of a class with a learned address run carries the runs on
// its line. The line is `<low> <high> <L|S> <address first> <address bits> <offset first> <offset bits> <named low>
// <named high> <qualifier low> <qualifier high>`. The named bits are the bits of every run that the program learned.
// The teacher points the seed at the kernel's own addresses through them, and keeps every other bit as the compiler
// wrote it.
//
// The qualifier bits tell apart the operations that the listing names under one key, as LDG.E and LDG.E.CONSTANT
// (sass_listing_seeds/qualifiers.c). The teacher keeps a seed with such bits as a form of its own.
//
// With `--table`, the seeds that the vendor's instruction set gives follow those of the listing (tables/seed.h). Each
// carries the mark T after its two words: `<low> <high> T`. Which instructions to query is the choice here,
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
#include "sass_listing_seeds/sass_listing_seeds_internal.h"
#include "tables/read.h"
#include "tables/seed.h"

// The pool of the program. It holds the listing, the vendor's instruction set and the classes of the set. The classes
// of the largest set, sm_90's, do not fit in the pool of 64 MB that a program gets by default
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the operation key, the low word's bits 0 to 11
#define SEED_KEY_BITS 12u
// a word of the listing, 0x and 16 hex digits in a block comment: its mark, its digits and its end
#define SEED_WORD_MARK "/* 0x"
#define SEED_WORD_MARK_BYTES 5u
#define SEED_WORD_DIGITS 16u
#define SEED_WORD_END " */"
#define SEED_WORD_END_BYTES 3u

// The operation and the memory operand of the instruction whose low word the listing prints at `word`, into
// `operation` and `operands`. Its text lies on the line of that word, after the address in its block comment and
// before its `;`. `line_from` is where the walk searched from, and the line begins at its last newline before `word`.
// The return is 1, or 0 where the text passes SEED_TEXT bytes. A line with no such text gives no operation and no
// operand
static int seed_text_read(const char *line_from, const char *word, char *operation, SeedOperands *operands)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = operands, .bytes = EMBED_SIZEOF(*operands), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = operation, .bytes = SEED_OPERATION, .val = 0);
    const embed_word region = (embed_word)(word - line_from);
    const char *const newline =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line_from, .cap = region, .byte = '\n');
    const char *const line = (newline != EMBED_NULL) ? (newline + 1) : line_from;
    const char *const address_end =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = (embed_word)(word - line), .other = "*/",
                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (address_end == EMBED_NULL)
    {
        return 1;
    }
    const char *const from = address_end + 2;
    const char *const to =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = from, .cap = (embed_word)(word - from), .byte = ';');
    if (to == EMBED_NULL)
    {
        return 1;
    }
    char text[SEED_TEXT];
    const embed_word length = (embed_word)(to - from);
    if (length >= EMBED_SIZEOF(text))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = from, .bytes = length);
    text[length] = '\0';
    (void)seed_operation_read(text, operation);
    (void)seed_operands_read(text, operands);
    return 1;
}

// The instructions of the listing `text`, `size` bytes, each a pair of words, the low word first. A word is 0x and 16
// hex digits in a block comment, and the call steps over any other mark. The return is their count. Where `seed` is not
// EMBED_NULL, the call also writes each into `seed`. A seed holds its key, its modifiers where `modifiers` is 1, its
// place, and the memory operand of its text. `*long_texts` counts the texts past SEED_TEXT bytes, which give no operand
static unsigned int seed_instructions_walked(const unsigned char *text, unsigned long long size, int modifiers,
                                             Seed *seed, unsigned int *long_texts)
{
    // Explicit cast reads the bytes of the listing as the text that the finder reads. The bytes do not change
    const char *at = (const char *)text;
    const char *const end = at + size;
    unsigned long long words[2] = {0ULL, 0ULL};
    unsigned int held = 0u;
    unsigned int count = 0u;
    SeedOperands operands;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &operands, .bytes = EMBED_SIZEOF(operands), .val = 0);
    char operation[SEED_OPERATION];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = operation, .bytes = EMBED_SIZEOF(operation), .val = 0);
    *long_texts = 0u;
    while (at < end)
    {
        const char *const line_from = at;
        const char *const found =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at, .cap = (embed_word)(end - at), .other = SEED_WORD_MARK,
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        // a mark with no room after it for its digits and its end holds no word
        if ((found == EMBED_NULL) ||
            ((embed_word)(end - found) < (SEED_WORD_MARK_BYTES + SEED_WORD_DIGITS + SEED_WORD_END_BYTES)))
        {
            break;
        }
        at = found + SEED_WORD_MARK_BYTES;
        const char *stop = EMBED_NULL;
        const unsigned long long value =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &stop, .base = 16);
        if ((stop == EMBED_NULL) || ((embed_word)(stop - at) != SEED_WORD_DIGITS) ||
            !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = stop, .cap = SEED_WORD_END_BYTES, .other = SEED_WORD_END,
                        .ci = EMBED_FALSE))
        {
            continue;
        }
        // the text of an instruction is on the line of its low word
        if ((seed != EMBED_NULL) && (held == 0u) && !seed_text_read(line_from, found, operation, &operands))
        {
            *long_texts += 1u;
        }
        words[held] = value;
        held += 1u;
        if (held == 2u)
        {
            if (seed != EMBED_NULL)
            {
                const unsigned long long width = SEED_MODIFIER_LAST - SEED_MODIFIER_FIRST + 1u;
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &seed[count], .bytes = EMBED_SIZEOF(seed[count]), .val = 0);
                seed[count].key = words[0] & ((1ULL << SEED_KEY_BITS) - 1ULL);
                seed[count].modifiers =
                    modifiers ? ((words[1] >> SEED_MODIFIER_FIRST) & ((1ULL << width) - 1ULL)) : 0ULL;
                seed[count].low = words[0];
                seed[count].high = words[1];
                seed[count].place = count;
                seed[count].operands = operands;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = seed[count].operation, .src = operation,
                           .bytes = SEED_OPERATION);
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
    Seed *const spare = (Seed *)platform_cell_cleared(count, EMBED_SIZEOF(Seed), platform_place_g_program_owner,
                                                      PLATFORM_TIER_TEMPORARY);
    if (spare == EMBED_NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = seed, .bytes = EMBED_SIZEOF(Seed), .scratch = spare, .count = count,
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

// The seed `one` of the listing on the standard output. A load or a store whose class has a learned address run goes
// out with its runs. The line is `<low> <high> <L|S> <address first> <address bits> <offset first> <offset bits>
// <named low> <named high> <qualifier low> <qualifier high>`. The words and the masks are in hex, and the runs in
// decimal. An offset of 0 bits is no run of the class, and a qualifier mask of 0 tells no operation apart. Any other
// seed goes out as
// `<low> <high>`
static void seed_listing_line_written(const Seed *one)
{
    if ((one->operands.access == '\0') || (one->fields.address.bits == 0u))
    {
        seed_written(one->low, one->high);
        return;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_hex(output_line, one->low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, one->high, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_ch(output_line, one->operands.access);
    const unsigned int runs[4] = {one->fields.address.first, one->fields.address.bits, one->fields.offset.first,
                                  one->fields.offset.bits};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, runs[at], 1u);
    }
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, one->fields.named_low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, one->fields.named_high, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, one->fields.qualifier_low, 16u);
    mmgr_line_put(output_line, " ");
    mmgr_line_hex(output_line, one->fields.qualifier_high, 16u);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The seeds of the listing at `path`, one of each operation, on the standard output in the order of the listing. The
// return is 1, or 0 where the listing did not read or the pool cannot meet the seeds
static int seed_listing_written(const char *path, int modifiers)
{
    const unsigned char *text = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!qry_member_file_blob(path, &text, &size))
    {
        seed_said(path, " did not open", "");
        return 0;
    }
    unsigned int long_texts = 0u;
    const unsigned int count = seed_instructions_walked(text, size, modifiers, EMBED_NULL, &long_texts);
    Seed *const seed = (Seed *)platform_cell_cleared((count != 0u) ? count : 1u, EMBED_SIZEOF(Seed),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (seed == EMBED_NULL)
    {
        seed_said("no memory for the seeds", "", "");
        return 0;
    }
    (void)seed_instructions_walked(text, size, modifiers, seed, &long_texts);
    if (long_texts != 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior_sass_listing_seeds: ");
        mmgr_line_decimal(output_line, long_texts, 1u);
        mmgr_line_put(output_line, " instruction texts pass the bound of the reader and give no memory operand");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // The sort is stable. Thus the first of each kind is the first that the listing wrote
    int sorted = seed_sorted(seed, count, seed_kind_order);
    // the instructions of one operation key lie together now, and the call learns the runs of their class over them all
    for (unsigned int first = 0u; sorted && (first < count);)
    {
        unsigned int last = first + 1u;
        while ((last < count) && (seed[last].key == seed[first].key))
        {
            last += 1u;
        }
        seed_fields_learned(&seed[first], last - first);
        sorted = seed_qualifiers_learned(&seed[first], last - first);
        first = last;
    }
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
        seed_listing_line_written(&seed[at]);
    }
    platform_cell_released(seed, platform_place_g_program_owner);
    if (!sorted)
    {
        seed_said("no memory for the seeds", "", "");
    }
    return sorted;
}

// The seeds of the vendor's instruction set at `path` on the standard output (tables/seed.h). Each goes out as
// `<low> <high> T` in hex. The mark T tells the teacher to put the seed into the wide frame round as it is. The return
// is 1, or 0 where the set did not read or gives no seed
static int seed_table_written(const char *path)
{
    const unsigned char *text = EMBED_NULL;
    unsigned long long size = 0ULL;
    TablesSet set = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                     EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    // a file that the process holds in one cell has a size that an embed_word counts
    if (!qry_member_file_blob(path, &text, &size) || !tables_set_read(&set, text, (embed_word)size) ||
        (set.count == 0u))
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
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_hex(output_line, low, 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_hex(output_line, high, 16u);
        mmgr_line_put(output_line, " T\n");
        platform_line_out_ended();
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
    const char *table = EMBED_NULL;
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
    return ((table == EMBED_NULL) || seed_table_written(table)) ? 0 : 1;
}
