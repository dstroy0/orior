// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank_form_check.c: the rows of theory/noise_catalog/NoiseCatalog/RankForm.lean on the C of entry_listing.c. The Lean
// proves that the rank form restores each lane at any width. These rows hold its model to the C. They cover the turn of
// a float, the passes of the sort, the search, the side of the square, and the read of the table. The functions are
// static there, and so this file takes entry_listing.c whole.
//
//     utils/test/includes/compute/entry/rank_form_check.sh
#include "../../../../../includes/compute/entry/entry_listing.c"

#define CHECK_KEYS 1024u
#define CHECK_SQUARE 1024u
#define CHECK_SIGN_32 0x80000000ULL
#define CHECK_SIGN_64 0x8000000000000000ULL

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0x9E3779B97F4A7C15ULL;
static unsigned long long s_keys[CHECK_KEYS];
static unsigned long long s_oracle[CHECK_KEYS];
static unsigned long long s_spare[CHECK_KEYS];
static unsigned long long s_counts[65537];
static unsigned short s_words[4u * CHECK_SQUARE];
static unsigned short s_lanes[4u * CHECK_KEYS];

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

// a fixed walk of 64-bit words (xorshift64), the same on every run
static unsigned long long check_next(void)
{
    s_walk ^= s_walk << 13u;
    s_walk ^= s_walk >> 7u;
    s_walk ^= s_walk << 17u;
    return s_walk;
}

// Whether the float of the word `v` lies below that of `w`, from the sign and the size alone. The Lean's
// key_negative, key_positive and key_signs give this order
static int check_float_below(unsigned long long v, unsigned long long w, unsigned long long sign)
{
    const int v_negative = (v & sign) != 0ULL;
    const int w_negative = (w & sign) != 0ULL;
    return (v_negative != w_negative) ? v_negative : (v_negative ? (v > w) : (v < w));
}

// the turn of a float and its order over a walk of words, at one width
static int check_turns(unsigned long long sign)
{
    const unsigned long long width = (sign << 1u) - 1ULL;
    int holds = 1;
    for (unsigned int at = 0u; at < 65536u; at += 1u)
    {
        const unsigned long long v = check_next() & width;
        const unsigned long long w = check_next() & width;
        const unsigned long long v_key = entry_rank_key(v, sign, 1);
        const unsigned long long w_key = entry_rank_key(w, sign, 1);
        holds = holds && (v_key <= width) && (entry_rank_word(v_key, sign, 1) == v);
        holds = holds && (entry_rank_key(entry_rank_word(v, sign, 1), sign, 1) == v);
        holds = holds && ((v_key < w_key) == check_float_below(v, w, sign));
        holds = holds && (entry_rank_key(v, sign, 0) == v) && (entry_rank_word(v, sign, 0) == v);
    }
    return holds;
}

// The passes against an insertion sort of the same keys, many of them equal. Then the search of each distinct key,
// and the table's steps through entry_rank_keys
static int check_sorts(unsigned int planes, int *searched, int *stepped, EngineError *error)
{
    const unsigned long long width = (planes == 4u) ? ~0ULL : ((1ULL << (16u * planes)) - 1ULL);
    for (unsigned int at = 0u; at < CHECK_KEYS; at += 1u)
    {
        // a quarter of the keys repeats an earlier key
        const unsigned long long draw = check_next();
        s_keys[at] = ((at != 0u) && ((draw & 3ULL) == 0ULL)) ? s_keys[(draw >> 2u) % at] : (check_next() & width);
        unsigned int place = at;
        while ((place > 0u) && (s_oracle[place - 1u] > s_keys[at]))
        {
            s_oracle[place] = s_oracle[place - 1u];
            place -= 1u;
        }
        s_oracle[place] = s_keys[at];
    }
    entry_rank_sorted(s_keys, s_spare, s_counts, CHECK_KEYS, planes);
    int sorted = 1;
    unsigned long long distinct = 0ULL;
    for (unsigned int at = 0u; at < CHECK_KEYS; at += 1u)
    {
        sorted = sorted && (s_keys[at] == s_oracle[at]);
        if ((at == 0u) || (s_oracle[at] != s_oracle[distinct - 1ULL]))
        {
            s_oracle[distinct] = s_oracle[at];
            distinct += 1ULL;
        }
    }
    *searched = (distinct < CHECK_KEYS);
    for (unsigned long long at = 0ULL; at < distinct; at += 1ULL)
    {
        *searched = *searched && (entry_rank_of(s_oracle, distinct, s_oracle[at]) == at);
    }
    const unsigned long long side = entry_rank_side(distinct);
    const unsigned long long square = side * side;
    *stepped = (square <= CHECK_SQUARE);
    for (unsigned long long at = 0ULL; *stepped && (at < square); at += 1ULL)
    {
        const unsigned long long before = (at == 0ULL) ? 0ULL : s_oracle[at - 1ULL];
        const unsigned long long step = (at < distinct) ? (s_oracle[at] - before) : 0ULL;
        for (unsigned int plane = 0u; plane < planes; plane += 1u)
        {
            s_words[(plane * square) + at] = (unsigned short)((step >> (16u * (planes - 1u - plane))) & 0xFFFFULL);
        }
    }
    *stepped = *stepped && entry_rank_keys(s_words, distinct, planes, s_keys, error);
    for (unsigned long long at = 0ULL; *stepped && (at < distinct); at += 1ULL)
    {
        *stepped = (s_keys[at] == s_oracle[at]);
    }
    return sorted;
}

// whether the read takes a table of two 32-bit values from the four words of its square
static int check_table(unsigned long long first, unsigned long long second, unsigned long long third,
                       unsigned long long fourth)
{
    const unsigned long long steps[4] = {first, second, third, fourth};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_words[at] = (unsigned short)(steps[at] >> 16u);
        s_words[4u + at] = (unsigned short)(steps[at] & 0xFFFFULL);
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    return entry_rank_keys(s_words, 2ULL, 2u, s_keys, &error);
}

// entry_ranks_keyed over 1,024 floats of 32 bits, -0 and 0 among them: its keys rise, and each sample's rank gives the
// sample's lanes back
static int check_keyed(EngineError *error)
{
    for (unsigned int at = 0u; at < CHECK_KEYS; at += 1u)
    {
        const unsigned long long draw = check_next();
        const unsigned long long word = (at == 0u) ? CHECK_SIGN_32 : ((at == 1u) ? 0ULL : ((draw % 97ULL) << 25u));
        s_lanes[at] = (unsigned short)(word >> 16u);
        s_lanes[CHECK_KEYS + at] = (unsigned short)(word & 0xFFFFULL);
    }
    const unsigned long long extent[4] = {2ULL, 1ULL, 32ULL, 32ULL};
    EntryRankKeys keys;
    int holds = entry_ranks_keyed(s_lanes, extent, KREP_PARENT_ELEMENT(4u, ENGINE_ELEMENT_FLOAT), &keys, error) &&
                (keys.keys != EMBED_NULL);
    for (unsigned long long at = 1ULL; holds && (at < keys.count); at += 1ULL)
    {
        holds = keys.keys[at - 1ULL] < keys.keys[at];
    }
    for (unsigned int at = 0u; holds && (at < CHECK_KEYS); at += 1u)
    {
        const unsigned long long word = entry_rank_lanes_key(s_lanes, at, CHECK_KEYS, 2u);
        const unsigned long long rank = entry_rank_of(keys.keys, keys.count, entry_rank_key(word, CHECK_SIGN_32, 1));
        holds = (rank < keys.count) && (entry_rank_word(keys.keys[rank], CHECK_SIGN_32, 1) == word);
    }
    entry_ranks_released(&keys);
    return holds;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);

    // float_rows: -1, -0, 0 and 1
    check_line("key", "the keys of -1, -0, 0 and 1 are the Lean's",
               (entry_rank_key(0xBF800000ULL, CHECK_SIGN_32, 1) == 0x407FFFFFULL) &&
                   (entry_rank_key(0x80000000ULL, CHECK_SIGN_32, 1) == 0x7FFFFFFFULL) &&
                   (entry_rank_key(0ULL, CHECK_SIGN_32, 1) == 0x80000000ULL) &&
                   (entry_rank_key(0x3F800000ULL, CHECK_SIGN_32, 1) == 0xBF800000ULL));
    check_line("key", "65,536 pairs of 32-bit words turn, turn back, and order as floats", check_turns(CHECK_SIGN_32));
    check_line("key", "65,536 pairs of 64-bit words turn, turn back, and order as floats", check_turns(CHECK_SIGN_64));

    // joined: the high plane first
    s_lanes[0] = 0x0123u;
    s_lanes[1] = 0x4567u;
    s_lanes[2] = 0x89ABu;
    s_lanes[3] = 0xCDEFu;
    check_line("lanes", "four planes join with the high plane first",
               entry_rank_lanes_key(s_lanes, 0ULL, 1ULL, 4u) == 0x0123456789ABCDEFULL);

    // side_rows, side_holds, side_least and side_most
    int sides = (entry_rank_side(1ULL) == 1ULL) && (entry_rank_side(2ULL) == 2ULL) && (entry_rank_side(4ULL) == 2ULL) &&
                (entry_rank_side(5ULL) == 3ULL) && (entry_rank_side(9ULL) == 3ULL) && (entry_rank_side(10ULL) == 4ULL);
    for (unsigned long long ranks = 1ULL; ranks <= KREP_RANKS_MOST; ranks += 1ULL)
    {
        const unsigned long long side = entry_rank_side(ranks);
        sides = sides && ((side * side) >= ranks) && (((side - 1ULL) * (side - 1ULL)) < ranks) && (side <= 256ULL);
    }
    check_line("side", "the side is the least whose square holds each count to 65,536", sides);

    int searched = 0;
    int stepped = 0;
    check_line("sort", "1,024 keys of 32 bits, with repeats, sort as an insertion sorts them",
               check_sorts(2u, &searched, &stepped, &error));
    check_line("search", "each distinct key of 32 bits has its own place as its rank", searched);
    check_line("table", "the steps of the 32-bit keys read back", stepped);
    check_line("sort", "1,024 keys of 64 bits, with repeats, sort as an insertion sorts them",
               check_sorts(4u, &searched, &stepped, &error));
    check_line("search", "each distinct key of 64 bits has its own place as its rank", searched);
    check_line("table", "the steps of the 64-bit keys read back", stepped);

    // table_refused
    check_line("table", "the read refuses a step of 0", check_table(7ULL, 0ULL, 0ULL, 0ULL) == 0);
    check_line("table", "the read refuses a step past the width", check_table(7ULL, 0xFFFFFFF9ULL, 0ULL, 0ULL) == 0);
    check_line("table", "the read refuses a word past the table", check_table(7ULL, 2ULL, 0ULL, 1ULL) == 0);
    check_line("table", "the read takes a step that ends at the width",
               check_table(7ULL, 0xFFFFFFF8ULL, 0ULL, 0ULL) && (s_keys[1] == 0xFFFFFFFFULL));

    check_line("keyed", "entry_ranks_keyed gives keys that rise and restore 1,024 floats", check_keyed(&error));

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  rank_form_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
