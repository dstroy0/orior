// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The two tables of the pair modes that grow through a run (concept_product.h, identity_internal.h). The product of a
// pair goes in put by put, over random cases. A plain table beside it takes each case by a linear search, and the two
// must agree after each put. One product then serves pair after pair, as the decoder uses it. The record of the
// queries gives back each key, from the rows of the .ksc and from the queries stored after them
#include "../../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "concept_product.h"
#include "identity/identity_internal.h"
#include "memoria_operor/memoria_operor.h"

// the operands of the cases, the cases of a put, the puts of a pair and the pairs
#define TEST_OPERANDS 8u
#define TEST_CASES 96u
#define TEST_PUTS 40u
#define TEST_PAIRS 5u

// the rows of a whole product: each wide, each word and each flag of the cases
#define TEST_WHOLE (TEST_OPERANDS * (TEST_OPERANDS * 2u) * 2u)

// the rows that the .ksc gives, and the queries that the run stores after them
#define TEST_SORTED 200u
#define TEST_STORED 300u

static unsigned int s_checks;
static unsigned int s_failed;

static void test_checked(int holds, const char *what)
{
    s_checks += 1u;
    s_failed += holds ? 0u : 1u;
    if (!holds)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  FAILED: ");
        mmgr_line_put(output_line, what);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// the next number of a fixed sequence
static unsigned long long test_random(void)
{
    static unsigned long long s_state = 0x9e3779b97f4a7c15ULL;
    s_state ^= s_state << 13u;
    s_state ^= s_state >> 7u;
    s_state ^= s_state << 17u;
    return s_state;
}

// the plain table: each key once in the order it came, with its marks
struct PlainProduct
{
    ConceptRow row[TEST_WHOLE];
    unsigned int count;
};

static int test_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .cap = CONCEPT_ROW_BYTES, .other = other,
                      .ci = EMBED_FALSE);
}

// the place of `key` in `plain`, or its count where it holds none
static unsigned int plain_place(const PlainProduct *plain, const char *key)
{
    unsigned int at = 0u;
    while ((at < plain->count) && !test_same(plain->row[at].key, key))
    {
        at += 1u;
    }
    return at;
}

// one case put into `plain`, where each of its values is one of the cases'
static void plain_put(PlainProduct *plain, const ConceptCased *cased, const unsigned long long *read, int alike)
{
    if (!concept_type_held(&cased->type[CONCEPT_VALUE_WIDE], read[0]) ||
        !concept_type_held(&cased->type[CONCEPT_VALUE_WORD], read[1]) ||
        !concept_type_held(&cased->type[CONCEPT_VALUE_FLAG], read[2]))
    {
        return;
    }
    char key[CONCEPT_ROW_BYTES];
    VerbaLinea line = mmgr_line_over(key, EMBED_SIZEOF(key));
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        mmgr_line_hex(&line, read[at], 1u);
        mmgr_line_ch(&line, ',');
    }
    (void)mmgr_line_finish(&line);
    const unsigned int place = plain_place(plain, key);
    if (place == plain->count)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = plain->row[place].key, .src = key, .bytes = EMBED_SIZEOF(key));
        plain->row[place].value = 0u;
        plain->count += 1u;
    }
    plain->row[place].value |= alike ? CONCEPT_ALIKE : CONCEPT_APART;
}

// 1 where `product` holds the rows of `plain`, each once with its marks, in the order of their keys
static int products_agree(const ConceptProduct *product, const PlainProduct *plain)
{
    int agree = (product->rows.count == plain->count) && (product->mixed == 0);
    unsigned long long signal = 0ULL;
    ConceptRow before;
    before.key[0] = '\0';
    for (unsigned long long at = 0ULL; agree && (at < product->rows.count); at += 1ULL)
    {
        const ConceptRow row = concept_row_at(product, at);
        const unsigned int place = plain_place(plain, row.key);
        agree = (place < plain->count) && (plain->row[place].value == row.value) &&
                (concept_key_order(before.key, row.key) < 0);
        signal += (row.value != (CONCEPT_ALIKE | CONCEPT_APART)) ? 1ULL : 0ULL;
        before = row;
    }
    return agree && (concept_signal(product) == signal);
}

// the values that a put reads, by the read's place: the two words of a wide, a word and a flag
struct TestPut
{
    unsigned long long low[TEST_WHOLE];
    unsigned long long high[TEST_WHOLE];
    unsigned long long word[TEST_WHOLE];
    unsigned long long flag[TEST_WHOLE];
    unsigned long long from[TEST_WHOLE];
    unsigned long long to[TEST_WHOLE];
};

// case `at` of `put` made of a wide, a word and a flag, and put into `plain`
static void case_made(TestPut *put, unsigned int at, const unsigned long long *read, const ConceptCased *cased,
                      PlainProduct *plain)
{
    const int alike = (test_random() & 3ULL) != 0ULL;
    put->low[at] = read[0] & 0xffffffffULL;
    put->high[at] = read[0] >> 32u;
    put->word[at] = read[1];
    put->flag[at] = read[2];
    put->from[at] = test_random();
    put->to[at] = put->from[at] + (alike ? 0ULL : 1ULL);
    plain_put(plain, cased, read, alike);
}

// The puts of one pair into `product` and beside it into a plain table. Then one put of every combination of the
// cases, and the product is whole. The identity of the product goes into `identity`
static void pair_checked(ConceptProduct *product, const unsigned long long *operands, const ConceptCased *cased,
                         char *identity)
{
    static PlainProduct s_plain;
    static TestPut s_put;
    s_plain.count = 0u;
    ConceptReads reads;
    static const char *const s_names[4] = {"R2", "R7", "R2.hi", "P0"};
    unsigned long long *const values[4] = {s_put.low, s_put.word, s_put.high, s_put.flag};
    reads.count = 4u;
    for (unsigned int at = 0u; at < reads.count; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(reads.read[at].name.text, EMBED_SIZEOF(reads.read[at].name.text));
        mmgr_line_put(&line, s_names[at]);
        (void)mmgr_line_finish(&line);
        reads.read[at].values = values[at];
    }
    int agree = 1;
    for (unsigned int put = 0u; put < TEST_PUTS; put += 1u)
    {
        // a put of no case is a put too
        const unsigned int cases = (put == 3u) ? 0u : (1u + (unsigned int)(test_random() % TEST_CASES));
        for (unsigned int at = 0u; at < cases; at += 1u)
        {
            const unsigned long long operand = operands[test_random() % TEST_OPERANDS];
            // one case in eight reads a wide that is no value of the cases, and the product takes no row of it
            const unsigned long long wide = ((test_random() & 7ULL) == 0ULL) ? (test_random() | 1ULL) : operand;
            const unsigned long long word = operands[test_random() % TEST_OPERANDS];
            const unsigned long long read[3] = {
                wide, ((test_random() & 1ULL) != 0ULL) ? (word >> 32u) : (word & 0xffffffffULL), test_random() & 1ULL};
            case_made(&s_put, at, read, cased, &s_plain);
        }
        for (unsigned int at = 0u; at < reads.count; at += 1u)
        {
            reads.read[at].count = cases;
        }
        concept_product_made(&reads, s_put.from, s_put.to, cases, cased, product);
        agree = agree && products_agree(product, &s_plain);
    }
    test_checked(agree, "the product agrees with the plain table after each put");
    unsigned int cases = 0u;
    const ConceptType *const wides = &cased->type[CONCEPT_VALUE_WIDE];
    const ConceptType *const words = &cased->type[CONCEPT_VALUE_WORD];
    for (unsigned int at = 0u; at < TEST_WHOLE; at += 1u)
    {
        const unsigned long long read[3] = {wides->value[(at / 2u) % wides->count],
                                            words->value[(at / (2u * wides->count)) % words->count], at & 1u};
        case_made(&s_put, at, read, cased, &s_plain);
        cases += 1u;
    }
    for (unsigned int at = 0u; at < reads.count; at += 1u)
    {
        reads.read[at].count = cases;
    }
    concept_product_made(&reads, s_put.from, s_put.to, cases, cased, product);
    test_checked(products_agree(product, &s_plain), "the whole product agrees with the plain table");
    test_checked((s_plain.count == TEST_WHOLE) && concept_whole(product, cased), "every combination makes it whole");
    test_checked(concept_identity(product, cased, identity) && (identity[0] != '\0'), "a whole product has a name");
    // the same rows put again change no row
    concept_product_made(&reads, s_put.from, s_put.to, cases, cased, product);
    char again[CONCEPT_IDENTITY_BYTES];
    test_checked(concept_identity(product, cased, again) && test_same(identity, again),
                 "the same put again keeps the name");
}

static void products_checked(void)
{
    // the low and the high word of each operand are values of their own
    unsigned long long operands[TEST_OPERANDS];
    for (unsigned int at = 0u; at < TEST_OPERANDS; at += 1u)
    {
        operands[at] = ((0x80000000ULL + (17ULL * at)) << 32u) | (0x100ULL + (29ULL * at));
    }
    static ConceptCased s_cased;
    concept_cased_ended(&s_cased);
    concept_values(operands, TEST_OPERANDS, &s_cased);
    ConceptProduct product;
    concept_product_begun(&product);
    char names[TEST_PAIRS][CONCEPT_IDENTITY_BYTES];
    for (unsigned int pair = 0u; pair < TEST_PAIRS; pair += 1u)
    {
        concept_product_reset(&product);
        test_checked((product.rows.count == 0ULL) && !concept_whole(&product, &s_cased),
                     "the product is empty for the next pair");
        pair_checked(&product, operands, &s_cased, names[pair]);
    }
    int apart = 1;
    for (unsigned int pair = 1u; pair < TEST_PAIRS; pair += 1u)
    {
        apart = apart && !test_same(names[pair - 1u], names[pair]);
    }
    test_checked(apart, "pairs of other answers have other names");
    concept_product_ended(&product);
}

// the key of number `number` at `row`, with the number as its word
static void recorded_made(QueryRecorded *row, unsigned int number)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = row, .bytes = EMBED_SIZEOF(*row), .val = 0u);
    VerbaLinea line = mmgr_line_over(row->key, EMBED_SIZEOF(row->key));
    mmgr_line_hex(&line, number, 8u);
    mmgr_line_put(&line, " 4 1 1");
    (void)mmgr_line_finish(&line);
    row->word = number;
}

// 1 where `record` gives the key of number `number` back with its row at `place`
static int recorded_held(const QueryRecords *record, unsigned int number, unsigned long long place)
{
    QueryRecorded wanted;
    recorded_made(&wanted, number);
    QueryRecorded found;
    unsigned long long found_place = 0ULL;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = wanted.key, .cap = EMBED_SIZEOF(wanted.key));
    return query_recorded(record, wanted.key, length, &found, &found_place) && (found_place == place) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &found, .other = &wanted, .bytes = EMBED_SIZEOF(found)) == 0);
}

static void record_checked(void)
{
    // the rows of the .ksc have the even numbers in their order, and the queries stored after have odd numbers
    QueryRecords record;
    record.sorted = TEST_SORTED;
    record.records = (QueryRecorded *)platform_cell_cleared(TEST_SORTED, EMBED_SIZEOF(QueryRecorded),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    platform_array_begun(&record.stored, EMBED_SIZEOF(QueryRecorded), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
    test_checked(record.records != EMBED_NULL, "the pool gives the rows of the record");
    if (record.records == EMBED_NULL)
    {
        return;
    }
    for (unsigned int at = 0u; at < TEST_SORTED; at += 1u)
    {
        recorded_made(&record.records[at], 2u * at);
    }
    int stored = 1;
    int absent = 1;
    for (unsigned int at = 0u; at < TEST_STORED; at += 1u)
    {
        // a number that the record does not hold yet, then the same one after its store
        const unsigned int number = 1u + (2u * ((at * 7u) % TEST_STORED));
        absent = absent && !recorded_held(&record, number, 0ULL);
        QueryRecorded row;
        recorded_made(&row, number);
        stored = stored && platform_array_appended(&record.stored, &row) &&
                 recorded_held(&record, number, (unsigned long long)TEST_SORTED + at);
    }
    test_checked(absent, "a query that nothing stored is absent");
    test_checked(stored, "a query is there as soon as the run stores it");
    int sorted = 1;
    for (unsigned int at = 0u; at < TEST_SORTED; at += 1u)
    {
        sorted = sorted && recorded_held(&record, 2u * at, at);
    }
    test_checked(sorted, "each row of the .ksc is at its place");
    // a key that begins a longer key is a key of its own
    QueryRecorded found;
    unsigned long long place = 0ULL;
    test_checked(!query_recorded(&record, "00000001", 8u, &found, &place) &&
                     !query_recorded(&record, "00000002", 8u, &found, &place),
                 "the start of a key is no key");
    platform_array_ended(&record.stored);
    platform_cell_released(record.records, platform_place_g_program_owner);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    products_checked();
    record_checked();
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "concept product test: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
