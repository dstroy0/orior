// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_tokens_check.c: the rows of theory/noise_catalog/NoiseCatalog/Bytes.lean on the C of kcr_bytes.c. The Lean
// proves that each parse of an input into tokens that fit comes back as the input. These rows check that the priced
// parse gives such tokens. They also code parses drawn at random, and decode damaged codes. The functions are static
// there, and so this file takes kcr_bytes.c whole.
//
//     utils/test/includes/codecs/kcr/kcr_tokens_check.sh
#include "../../../../../includes/codecs/kcr/kcr_bytes.c"

#define CHECK_MOST 200000u
#define CHECK_KINDS 6u
#define CHECK_GUARD 64u
#define CHECK_GUARD_BYTE 0xA5u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0x9E3779B97F4A7C15ULL;
static unsigned char s_in[CHECK_MOST];
static unsigned char s_code[(2u * CHECK_MOST) + 4096u];
static unsigned char s_again[(2u * CHECK_MOST) + 4096u];
static unsigned char s_back[CHECK_MOST + CHECK_GUARD];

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

// `count` bytes of one of six kinds into s_in. The first three are noise, two values and one run. Then come a period,
// a page that repeats at the reach of the window, and a slow walk
static void check_input(unsigned int kind, unsigned int count)
{
    unsigned char walk = 128u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long word = check_next();
        walk = (unsigned char)(walk + (unsigned int)(word % 3ULL) - 1u);
        const unsigned char noise = (unsigned char)(word >> 32u);
        s_in[at] = (kind == 0u)   ? noise
                   : (kind == 1u) ? (unsigned char)(noise & 1u)
                   : (kind == 2u) ? (unsigned char)7u
                   : (kind == 3u) ? (unsigned char)((at % 5u) * 40u + (((word >> 40u) % 97ULL) == 0ULL ? 1u : 0u))
                   : (kind == 4u) ? ((at >= KCR_BYTES_WINDOW) ? s_in[at - KCR_BYTES_WINDOW] : noise)
                                  : walk;
    }
}

// Fits of Bytes.lean: whether the encoder may take `token` at `at` of `count` bytes in `state`
static int check_fits(const KcrBytesState *state, unsigned long long at, unsigned long long count,
                      const KcrBytesToken *token)
{
    const unsigned long long length = token->length;
    const unsigned long long distance = token->distance;
    if ((at + length) > count)
    {
        return 0;
    }
    if (token->kind == KCR_BYTES_LITERAL)
    {
        return (length == 1ULL) && (distance == 0ULL);
    }
    const int kind =
        ((token->kind < KCR_BYTES_REPEATS) && (length >= 2ULL) && (distance == state->repeats[token->kind])) ||
        ((token->kind == KCR_BYTES_NEW) && (length >= 3ULL));
    int fits = kind && (length <= 65535ULL) && (distance >= 1ULL) && (distance <= at) && (distance <= 65536ULL);
    for (unsigned long long step = 0ULL; fits && (step < length); step += 1ULL)
    {
        fits = (s_in[at + step] == s_in[at + step - distance]);
    }
    return fits;
}

// whether the `length` bytes at `code` decode to the `count` bytes of s_in
static int check_back(const unsigned char *code, unsigned long long length, unsigned long long count)
{
    int same = kcr_bytes_decode(code, length, s_back, count);
    for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
    {
        same = (s_back[at] == s_in[at]);
    }
    return same;
}

// The priced parse of `count` bytes, as kcr_bytes_encode_in runs it, with each token checked by check_fits. The code
// must equal the one of kcr_bytes_encode, keep within kcr_bytes_bound and decode back
static int check_parse(unsigned int count, unsigned char *work)
{
    KcrBytesMatcher matcher;
    KcrBytesNode *nodes = EMBED_NULL;
    KcrBytesToken *tokens = EMBED_NULL;
    kcr_bytes_matched(s_in, count, work, &matcher, &nodes, &tokens);
    KcrBytesModel *const model = (KcrBytesModel *)(void *)work;
    kcr_bytes_model_reset(model);
    KcrBytesParse parse = {&matcher, model, nodes, 0ULL, 0ULL, {0u}};
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_code, EMBED_SIZEOF(s_code));
    KcrBytesState state = {0u, {0u, 0u, 0u, 0u}};
    unsigned long long at = 0ULL;
    int fits = 1;
    while (fits && (at < count))
    {
        const unsigned long long token_count = kcr_bytes_part_parsed(&parse, at, &state, tokens);
        fits = (token_count != 0ULL) && (token_count <= KCR_BYTES_SPAN);
        for (unsigned long long token = 0ULL; fits && (token < token_count); token += 1ULL)
        {
            fits = check_fits(&state, at, count, &tokens[token]);
            const unsigned int before = (at != 0ULL) ? s_in[at - 1ULL] : 0u;
            kcr_bytes_token_coded(&range, model, &state, before, s_in[at], &tokens[token]);
            at += tokens[token].length;
        }
        for (unsigned long long place = matcher.found; fits && (place < at); place += 1ULL)
        {
            kcr_bytes_found(&matcher, place);
        }
    }
    const unsigned long long length = kcr_range_finish(&range);
    const unsigned long long whole = kcr_bytes_encode(s_in, count, s_again, EMBED_SIZEOF(s_again));
    int same = fits && (length == whole) && (length <= kcr_bytes_bound(count));
    for (unsigned long long byte = 0ULL; same && (byte < length); byte += 1ULL)
    {
        same = (s_code[byte] == s_again[byte]);
    }
    return same && check_back(s_code, length, count);
}

// A token drawn at random among those that fit at `at`. Where the bytes agree it is a repeat or a new distance, cut to
// a random length. Elsewhere it is a literal
static KcrBytesToken check_drawn(const KcrBytesState *state, unsigned long long at, unsigned long long count)
{
    const KcrBytesToken literal = {1u, KCR_BYTES_LITERAL, 0u};
    const unsigned int kind = (unsigned int)(check_next() % 6ULL);
    if ((kind == KCR_BYTES_LITERAL) || (at == 0ULL))
    {
        return literal;
    }
    const unsigned long long reach = (at < KCR_BYTES_WINDOW) ? at : KCR_BYTES_WINDOW;
    const unsigned long long near = (reach < 8ULL) ? reach : 8ULL;
    const unsigned long long drawn = 1ULL + (check_next() % ((check_next() & 1ULL) ? near : reach));
    const unsigned long long distance = (kind == KCR_BYTES_NEW) ? drawn : state->repeats[kind];
    if ((distance == 0ULL) || (distance > at))
    {
        return literal;
    }
    unsigned long long agreed = 0ULL;
    while (((at + agreed) < count) && (agreed < 65535ULL) && (s_in[at + agreed] == s_in[at + agreed - distance]))
    {
        agreed += 1ULL;
    }
    const unsigned long long least = (kind == KCR_BYTES_NEW) ? 3ULL : 2ULL;
    if (agreed < least)
    {
        return literal;
    }
    const unsigned long long length = least + (check_next() % ((agreed - least) + 1ULL));
    return (KcrBytesToken){(unsigned int)length, kind, (unsigned int)distance};
}

// a parse drawn at random over `count` bytes, coded and decoded (bytes_restore); `matches` counts its matches
static int check_random_parse(unsigned int count, unsigned char *work, unsigned long long *matches)
{
    KcrBytesModel *const model = (KcrBytesModel *)(void *)work;
    kcr_bytes_model_reset(model);
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_code, EMBED_SIZEOF(s_code));
    KcrBytesState state = {0u, {0u, 0u, 0u, 0u}};
    unsigned long long at = 0ULL;
    int fits = 1;
    while (fits && (at < count))
    {
        const KcrBytesToken token = check_drawn(&state, at, count);
        fits = check_fits(&state, at, count, &token);
        *matches += (token.kind != KCR_BYTES_LITERAL) ? 1ULL : 0ULL;
        const unsigned int before = (at != 0ULL) ? s_in[at - 1ULL] : 0u;
        kcr_bytes_token_coded(&range, model, &state, before, s_in[at], &token);
        at += token.length;
    }
    const unsigned long long length = kcr_range_finish(&range);
    return fits && (length <= EMBED_SIZEOF(s_code)) && check_back(s_code, length, count);
}

// Damaged codes (damaged_stops): noise, a code with one byte changed, and a code cut short. Each decode must return,
// and leave the guard past its count alone. `refused` and `taken` count the two ends
static int check_damaged(unsigned int *refused, unsigned int *taken)
{
    int holds = 1;
    for (unsigned int round = 0u; holds && (round < 6000u); round += 1u)
    {
        const unsigned int count = 1u + (unsigned int)(check_next() % 600ULL);
        check_input(round % CHECK_KINDS, count);
        unsigned long long length = kcr_bytes_encode(s_in, count, s_code, EMBED_SIZEOF(s_code));
        const unsigned int harm = (unsigned int)(check_next() % 3ULL);
        for (unsigned long long at = 0ULL; (harm == 0u) && (at < length); at += 1ULL)
        {
            s_code[at] = (unsigned char)check_next();
        }
        if ((harm == 1u) && (length != 0ULL))
        {
            s_code[check_next() % length] ^= (unsigned char)(1u + (check_next() % 255ULL));
        }
        length = (harm == 2u) ? (check_next() % (length + 1ULL)) : length;
        for (unsigned int at = 0u; at < CHECK_GUARD; at += 1u)
        {
            s_back[count + at] = CHECK_GUARD_BYTE;
        }
        const int ok = kcr_bytes_decode(s_code, length, s_back, count);
        *taken += (ok == 1) ? 1u : 0u;
        *refused += (ok == 0) ? 1u : 0u;
        for (unsigned int at = 0u; holds && (at < CHECK_GUARD); at += 1u)
        {
            holds = (s_back[count + at] == CHECK_GUARD_BYTE);
        }
        holds = holds && ((ok == 0) || (ok == 1));
    }
    return holds;
}

// each number from 1 to 2^17 - 1 through a range of its own part, in codes of 4,096 numbers (number_follow)
static int check_numbers(KcrBytesModel *model)
{
    int holds = 1;
    for (unsigned long long from = 1ULL; holds && (from < (1ULL << 17u)); from += 4096ULL)
    {
        KcrRange range;
        kcr_bytes_model_reset(model);
        kcr_range_start(&range, KCR_ROLE_ENCODE, s_code, EMBED_SIZEOF(s_code));
        for (unsigned long long value = from; (value < (from + 4096ULL)) && (value < (1ULL << 17u)); value += 1ULL)
        {
            (void)kcr_bytes_number(&range, model->length_unary, model->length_low, value);
        }
        const unsigned long long length = kcr_range_finish(&range);
        kcr_bytes_model_reset(model);
        kcr_range_start(&range, KCR_ROLE_DECODE, s_code, length);
        for (unsigned long long value = from; holds && (value < (from + 4096ULL)) && (value < (1ULL << 17u));
             value += 1ULL)
        {
            holds = (kcr_bytes_number(&range, model->length_unary, model->length_low, 0ULL) == value);
        }
    }
    return holds;
}

// whether the state `from` moves to `to` by a token of `kind` at `distance`
static int check_moved(KcrBytesState from, unsigned int kind, unsigned int distance, KcrBytesState to)
{
    kcr_bytes_moved(&from, kind, distance);
    int same = (from.kinds == to.kinds);
    for (unsigned int slot = 0u; same && (slot < KCR_BYTES_REPEATS); slot += 1u)
    {
        same = (from.repeats[slot] == to.repeats[slot]);
    }
    return same;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    unsigned char *const work = (unsigned char *)platform_cell_taken(
        (embed_word)kcr_bytes_work_bytes(CHECK_MOST), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (work == EMBED_NULL)
    {
        check_line("work", "the pool gives the coder's work", 0);
        return 1;
    }
    KcrBytesModel *const model = (KcrBytesModel *)(void *)work;

    check_line("moved", "the state after each kind of token is the Lean's",
               check_moved((KcrBytesState){0u, {1u, 2u, 3u, 4u}}, 4u, 9u, (KcrBytesState){1u, {9u, 1u, 2u, 3u}}) &&
                   check_moved((KcrBytesState){1u, {1u, 2u, 3u, 4u}}, 0u, 1u, (KcrBytesState){3u, {1u, 2u, 3u, 4u}}) &&
                   check_moved((KcrBytesState){3u, {1u, 2u, 3u, 4u}}, 1u, 2u, (KcrBytesState){3u, {2u, 1u, 3u, 4u}}) &&
                   check_moved((KcrBytesState){3u, {1u, 2u, 3u, 4u}}, 2u, 3u, (KcrBytesState){3u, {3u, 1u, 2u, 4u}}) &&
                   check_moved((KcrBytesState){3u, {1u, 2u, 3u, 4u}}, 3u, 4u, (KcrBytesState){3u, {4u, 1u, 2u, 3u}}) &&
                   check_moved((KcrBytesState){3u, {1u, 2u, 3u, 4u}}, 5u, 0u, (KcrBytesState){2u, {1u, 2u, 3u, 4u}}));
    check_line("number", "each number from 1 to 131,071 comes back", check_numbers(model));

    static const char *const names[CHECK_KINDS] = {
        "noise: each token of the priced parse fits, and the code comes back",
        "two values: each token of the priced parse fits, and the code comes back",
        "one run past 65,535 bytes: each token of the priced parse fits, and the code comes back",
        "a period with faults: each token of the priced parse fits, and the code comes back",
        "a page repeated 65,536 bytes on: each token of the priced parse fits, and the code comes back",
        "a slow walk: each token of the priced parse fits, and the code comes back"};
    for (unsigned int kind = 0u; kind < CHECK_KINDS; kind += 1u)
    {
        check_input(kind, CHECK_MOST);
        check_line("parse", names[kind], check_parse(CHECK_MOST, work));
    }
    int small = 1;
    for (unsigned int count = 1u; small && (count <= 600u); count += 1u)
    {
        check_input(count % CHECK_KINDS, count);
        small = check_parse(count, work);
    }
    check_line("parse", "each count from 1 to 600: each token fits, and the code comes back", small);

    unsigned long long matches = 0ULL;
    int drawn = 1;
    for (unsigned int round = 0u; drawn && (round < 600u); round += 1u)
    {
        const unsigned int count = 1u + (unsigned int)(check_next() % 5000ULL);
        check_input(round % CHECK_KINDS, count);
        drawn = check_random_parse(count, work, &matches);
    }
    for (unsigned int kind = 0u; drawn && (kind < CHECK_KINDS); kind += 1u)
    {
        check_input(kind, CHECK_MOST);
        drawn = check_random_parse(CHECK_MOST, work, &matches);
    }
    check_line("drawn", "606 parses drawn at random come back as their inputs", drawn && (matches > 10000ULL));

    unsigned int refused = 0u;
    unsigned int taken = 0u;
    const int damaged = check_damaged(&refused, &taken);
    check_line("damaged", "6,000 damaged codes each stop, inside their count, with some refused and some taken",
               damaged && (refused != 0u) && (taken != 0u) && ((refused + taken) == 6000u));
    platform_cell_released(work, platform_place_g_program_owner);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  kcr_tokens_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed; ");
    mmgr_line_decimal(out, matches, 1u);
    mmgr_line_put(out, " matches drawn, ");
    mmgr_line_decimal(out, refused, 1u);
    mmgr_line_put(out, " damaged codes refused\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
