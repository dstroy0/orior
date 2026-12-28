// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-001
//
// The filter of Bloom (1970) is the theorem of the sift in the field of databases, with its floor from a measurement.
//
//   Usage:  examples/0_experimental/necessary_conditions/build_necessary_conditions.sh bloom_is_the_sift_theorem
//
// The program reads no corpus. A filter puts some bits of a table for each member, and it asks for the same bits later.
// Those bits are a necessary condition of a member. The filter thus never says that a member is absent, for any hash.
// The hash changes only how many other items pass. The cascade of anchors has the same property: no choice of anchors
// loses a true place, and the choice changes how many false ones stay.
//
// The part of the other items that pass comes from a measurement and not from the formula alone. It comes from items
// with one long prefix, and from items with nothing in common.
//
// The first hash and the step always differ in their lowest bit. The constant between them is odd, the prime is odd,
// and both read the same bytes. Two records whose last digits differ only in the lowest bit thus have one middle place,
// as the two changes cancel. The members with one prefix have few different middle places.
//
// The formula has the collisions among the members in it. Members with one long prefix put fewer different bits in the
// table than it expects, and members with nothing in common put nearly as many. The program counts the bits of both.
#include "base/arith/arith.h"
#include "platform/platform.h"

#define BLOOM_BITS 4096u
#define BLOOM_WORD_BITS 64u
#define BLOOM_HASHES 3u
#define BLOOM_MEMBERS 300u
#define BLOOM_ABSENT 6000u
#define BLOOM_FAMILIES 3u
#define BLOOM_ITEM 32u
#define BLOOM_ITEMS_SEED 0xB100u
#define BLOOM_MEMBERS_SEED 0x77u

// the hash FNV-1a in 64 bits, and what turns one family of hashes into another
#define BLOOM_OFFSET 0xCBF29CE484222325ULL
#define BLOOM_PRIME 0x100000001B3ULL
#define BLOOM_OTHER 0x9E3779B97F4A7C15ULL

typedef struct
{
    unsigned long long words[BLOOM_BITS / BLOOM_WORD_BITS];
} BloomTable;

// an item as text, and its bytes
typedef struct
{
    char text[BLOOM_ITEM];
    unsigned int length;
} BloomItem;

// the table is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static unsigned long long bloom_hashed(const BloomItem *item, unsigned long long seed)
{
    unsigned long long value = BLOOM_OFFSET ^ seed;
    for (unsigned int at = 0u; at < item->length; at += 1u)
    {
        // Explicit cast of one byte of the text
        value = (value ^ (unsigned char)item->text[at]) * BLOOM_PRIME;
    }
    return value;
}

// The bits of an item: one hash plus a count of steps of another. A sum past 64 bits wraps, and the count of the bits
// divides 2 to the 64. The place thus stays the same
static void bloom_places(const BloomItem *item, unsigned long long seed, unsigned int places[BLOOM_HASHES])
{
    const unsigned long long first = bloom_hashed(item, seed);
    const unsigned long long step = bloom_hashed(item, seed ^ BLOOM_OTHER);
    for (unsigned int hash = 0u; hash < BLOOM_HASHES; hash += 1u)
    {
        // Explicit cast of a place in the table
        places[hash] = (unsigned int)((first + (hash * ((step != 0ULL) ? step : 1ULL))) % BLOOM_BITS);
    }
}

static int bloom_contains(const BloomTable *table, const BloomItem *item, unsigned long long seed)
{
    unsigned int places[BLOOM_HASHES];
    int all = 1;
    bloom_places(item, seed, places);
    for (unsigned int hash = 0u; hash < BLOOM_HASHES; hash += 1u)
    {
        all = all &&
              (((table->words[places[hash] / BLOOM_WORD_BITS] >> (places[hash] % BLOOM_WORD_BITS)) & 1ULL) != 0ULL);
    }
    return all;
}

// an item with the prefix that all of its kind have
static BloomItem bloom_record(unsigned int number)
{
    BloomItem item;
    VerbaLinea words = mmgr_line_over(item.text, BLOOM_ITEM);
    mmgr_line_put(&words, "session-user-record-");
    mmgr_line_decimal(&words, number, 4u);
    // Explicit cast of a length below BLOOM_ITEM
    item.length = (unsigned int)mmgr_line_finish(&words);
    return item;
}

// an item from the next state of a linear generator, with nothing in common with the others
static BloomItem bloom_spread(unsigned int *state)
{
    BloomItem item;
    VerbaLinea words = mmgr_line_over(item.text, BLOOM_ITEM);
    *state = ((1103515245u * *state) + 12345u) & 0x7FFFFFFFu;
    mmgr_line_hex(&words, *state, 8u);
    mmgr_line_ch(&words, '-');
    // Explicit cast: the product wraps in 32 bits
    mmgr_line_hex(&words, (unsigned int)(*state * 2654435761u), 8u);
    item.length = (unsigned int)mmgr_line_finish(&words);
    return item;
}

// the table of the members with one prefix, or of as many members with nothing in common where `spread` is 1
static void bloom_made(unsigned long long seed, int spread, BloomTable *table)
{
    unsigned int state = BLOOM_MEMBERS_SEED;
    *table = (BloomTable){{0ULL}};
    for (unsigned int member = 0u; member < BLOOM_MEMBERS; member += 1u)
    {
        const BloomItem item = spread ? bloom_spread(&state) : bloom_record(member);
        unsigned int places[BLOOM_HASHES];
        bloom_places(&item, seed, places);
        for (unsigned int hash = 0u; hash < BLOOM_HASHES; hash += 1u)
        {
            table->words[places[hash] / BLOOM_WORD_BITS] |= 1ULL << (places[hash] % BLOOM_WORD_BITS);
        }
    }
}

static unsigned int bloom_bits_set(const BloomTable *table)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < (BLOOM_BITS / BLOOM_WORD_BITS); at += 1u)
    {
        for (unsigned long long left = table->words[at]; left != 0ULL; left &= left - 1ULL)
        {
            count += 1u;
        }
    }
    return count;
}

// the part of the items that are not members and that the filter lets through
static double bloom_records_passed(const BloomTable *table, unsigned long long seed)
{
    unsigned int passed = 0u;
    for (unsigned int at = 0u; at < BLOOM_ABSENT; at += 1u)
    {
        const BloomItem item = bloom_record(BLOOM_MEMBERS + at);
        passed += bloom_contains(table, &item, seed) ? 1u : 0u;
    }
    return (double)passed / (double)BLOOM_ABSENT;
}

static double bloom_spread_passed(const BloomTable *table, unsigned long long seed)
{
    unsigned int state = BLOOM_ITEMS_SEED;
    unsigned int passed = 0u;
    for (unsigned int at = 0u; at < BLOOM_ABSENT; at += 1u)
    {
        const BloomItem item = bloom_spread(&state);
        passed += bloom_contains(table, &item, seed) ? 1u : 0u;
    }
    return (double)passed / (double)BLOOM_ABSENT;
}

// the part of the bits that hashes with no pattern put in the table, with their collisions counted
static double bloom_full(void)
{
    const double empty = arith_exp((double)(BLOOM_HASHES * BLOOM_MEMBERS) * arith_log1p(-1.0 / (double)BLOOM_BITS));
    return 1.0 - empty;
}

// the formula of a textbook, for hashes that are even and independent
static double bloom_formula(void)
{
    const double full = bloom_full();
    return full * full * full;
}

static void bloom_cell_put(VerbaLinea *line, double number, unsigned int columns)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_fixed(&words, number, 4u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

static void bloom_count_put(VerbaLinea *line, unsigned int count, unsigned int columns)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_decimal(&words, count, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

// how many different middle places the members with one prefix have
static unsigned int bloom_middles(unsigned long long seed)
{
    BloomTable middles = {{0ULL}};
    for (unsigned int member = 0u; member < BLOOM_MEMBERS; member += 1u)
    {
        const BloomItem item = bloom_record(member);
        unsigned int places[BLOOM_HASHES];
        bloom_places(&item, seed, places);
        middles.words[places[1] / BLOOM_WORD_BITS] |= 1ULL << (places[1] % BLOOM_WORD_BITS);
    }
    return bloom_bits_set(&middles);
}

// the bits of the two kinds of members beside the count that the formula expects, for each family of hashes
static void bloom_fill_put(VerbaLinea *line)
{
    mmgr_line_put(line, "\n\n  distinct bits set in the table, and the count that the formula expects\n"
                        "  hash seed  shared prefix  no shared prefix  expected  middle places (shared prefix)\n");
    for (unsigned int family = 0u; family < BLOOM_FAMILIES; family += 1u)
    {
        BloomTable table;
        mmgr_line_put(line, "  ");
        bloom_count_put(line, family, 11u);
        bloom_made(family, 0, &table);
        bloom_count_put(line, bloom_bits_set(&table), 15u);
        bloom_made(family, 1, &table);
        bloom_count_put(line, bloom_bits_set(&table), 18u);
        // Explicit cast of a count of bits, to the nearest one
        bloom_count_put(line, (unsigned int)((bloom_full() * (double)BLOOM_BITS) + 0.5), 10u);
        bloom_count_put(line, bloom_middles(family), 0u);
        mmgr_line_ch(line, '\n');
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    BloomTable table;
    double records = 0.0;
    double spread = 0.0;
    unsigned int above = 0u;
    mmgr_line_put(line, "  the Bloom filter is the sift theorem in the field of databases\n  declared inputs: bits=");
    mmgr_line_decimal(line, BLOOM_BITS, 1u);
    mmgr_line_put(line, " hashes=");
    mmgr_line_decimal(line, BLOOM_HASHES, 1u);
    mmgr_line_put(line, " count=");
    mmgr_line_decimal(line, BLOOM_MEMBERS, 1u);
    mmgr_line_put(line, " absent-queried=");
    mmgr_line_decimal(line, BLOOM_ABSENT, 1u);
    mmgr_line_put(line, "\n\n  theorem: no member is ever reported absent, and it holds for every hash family\n"
                        "  hash seed  members absent?  false-pos (structured) false-pos (uniform)\n");
    for (unsigned int family = 0u; family < BLOOM_FAMILIES; family += 1u)
    {
        unsigned int lost = 0u;
        bloom_made(family, 0, &table);
        for (unsigned int member = 0u; member < BLOOM_MEMBERS; member += 1u)
        {
            const BloomItem item = bloom_record(member);
            lost += bloom_contains(&table, &item, family) ? 0u : 1u;
        }
        const double records_here = bloom_records_passed(&table, family);
        const double spread_here = bloom_spread_passed(&table, family);
        records = (family == 0u) ? records_here : records;
        spread = (family == 0u) ? spread_here : spread;
        above += ((records_here > bloom_formula()) ? 1u : 0u) + ((spread_here > bloom_formula()) ? 1u : 0u);
        mmgr_line_put(line, "  ");
        bloom_count_put(line, family, 11u);
        bloom_count_put(line, lost, 17u);
        bloom_cell_put(line, records_here, 19u);
        bloom_cell_put(line, spread_here, 0u);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  every 'members absent' count is zero: that is PFN=0, the soundness, and it does not\n"
                        "  depend on the seed. the two false-positive columns move with the seed: that is the\n"
                        "  cost, and it is the only thing the rule changes -- exactly the anchor cascade, where\n"
                        "  correctness cannot turn on the rule and the rule moves only how many false survive.\n\n"
                        "  measurement: the drawn false-positive rate against the formula\n"
                        "  formula (uniform-hash prediction): ");
    bloom_cell_put(line, bloom_formula(), 0u);
    mmgr_line_put(line, "\n  measured, uniform items:           ");
    bloom_cell_put(line, spread, 0u);
    mmgr_line_put(line, "\n  measured, structured items:        ");
    bloom_cell_put(line, records, 0u);
    mmgr_line_put(line, "\n  rates of the table above the formula: ");
    bloom_count_put(line, above, 0u);
    mmgr_line_put(line, " of ");
    bloom_count_put(line, 2u * BLOOM_FAMILIES, 0u);
    bloom_fill_put(line);
    mmgr_line_put(line, "\n  the two measured lines are those of seed 0. the formula has the collisions among the\n"
                        "  insertions in it, and it expects items with no pattern. the first hash and the step\n"
                        "  always differ in their lowest bit. two records whose last digits differ only in that\n"
                        "  bit then share the middle place, as the two changes cancel. the members share few\n"
                        "  middle places, and the table has fewer bits set than the formula expects. members\n"
                        "  with no shared prefix set nearly as many as it expects. fewer bits set give the\n"
                        "  uniform items a lower rate. structured items share middle places with the members\n"
                        "  and with each other. they pass in groups, and their rate moves more from seed to\n"
                        "  seed. the floor is the rate itself -- a filter that saves space cannot drive its\n"
                        "  false positives to zero.\n");
    return 0;
}
