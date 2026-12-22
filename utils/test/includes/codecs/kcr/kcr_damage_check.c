// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_damage_check.c: the rows of theory/noise_catalog/NoiseCatalog/Damage.lean on the C of the range decoder. This
// file writes bitD of the Lean again from its text, over numbers of 64 bits. The decoder of the C must equal it after
// each decision, over bytes that no encoder wrote. Bytes past the last place that a decode takes must change nothing.
//
//     utils/test/includes/codecs/kcr/kcr_damage_check.sh
#include "../../../../../includes/codecs/kcr/kcr_internal.h"
#include "../../../../../includes/platform/platform.h"

#define CHECK_DECISIONS 4096u
#define CHECK_BYTES 8192u
#define CHECK_STREAMS 4000u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0xD1B54A32D192ED03ULL;
static unsigned char s_bytes[CHECK_BYTES];
static unsigned int s_zero[CHECK_DECISIONS];
static unsigned char s_bit[CHECK_DECISIONS];

// what the streams of a run showed
typedef struct
{
    int equal;
    int steady;
    int places;
    int below;
    int whole;
    unsigned long long above;
    unsigned long long dropped;
    unsigned long long past;
} CheckSeen;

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

// dig of Range.lean: the byte at `at`, or 0 past the `length` bytes
static unsigned long long check_dig(unsigned long long length, unsigned long long at)
{
    return (at < length) ? (unsigned long long)s_bytes[at] : 0ULL;
}

// One stream of `length` bytes over `count` decisions: the C beside the Lean, then the C again over other bytes past
// the last place
static void check_stream(unsigned long long length, unsigned int count, CheckSeen *seen)
{
    const unsigned long long word = 1ULL << 32u;
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    unsigned long long code = 0ULL;
    unsigned long long span = 0xFFFFFFFFULL;
    unsigned long long place = 0ULL;
    int full = 1;
    for (; place < 4ULL; place += 1ULL)
    {
        full = full && (check_dig(length, place) == 255ULL);
        code = ((code * 256ULL) % word) + check_dig(length, place);
    }
    seen->equal = seen->equal && (range.code == code) && (range.range == span) && (range.at == place);
    seen->below = seen->below && ((code < span) == (full == 0));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long before = place;
        const unsigned long long bound = (span / 65536ULL) * (unsigned long long)s_zero[at];
        const unsigned int bit = (code < bound) ? 0u : 1u;
        code -= (bit != 0u) ? bound : 0ULL;
        span = (bit != 0u) ? (span - bound) : bound;
        for (unsigned int turn = 0u; (turn < 2u) && (span < (1ULL << 24u)); turn += 1u)
        {
            seen->dropped += ((code * 256ULL) >= word) ? 1ULL : 0ULL;
            code = ((code * 256ULL) % word) + check_dig(length, place);
            span = (span * 256ULL) % word;
            place += 1ULL;
        }
        s_bit[at] = (unsigned char)kcr_code(&range, s_zero[at], 0u, KCR_ROLE_DECODE);
        seen->equal = seen->equal && ((unsigned int)s_bit[at] == bit) && (range.code == code) &&
                      (range.range == span) && (range.at == place);
        seen->steady = seen->steady && (range.range >= (1u << 24u));
        seen->places = seen->places && (range.at <= (before + 2ULL));
        seen->below = seen->below && ((full != 0) || (range.code < range.range));
        seen->above += (range.code >= range.range) ? 1ULL : 0ULL;
    }
    seen->places = seen->places && (range.at <= (4ULL + (2ULL * (unsigned long long)count)));
    seen->past += (range.at > length) ? 1ULL : 0ULL;
    // a decode past the end reads 0. Thus the bytes from the end on change too
    for (unsigned long long at = (range.at < length) ? range.at : length; at < CHECK_BYTES; at += 1ULL)
    {
        s_bytes[at] = (unsigned char)(s_bytes[at] ^ (1u + (unsigned int)(check_next() % 255ULL)));
    }
    KcrRange again;
    kcr_range_start(&again, KCR_ROLE_DECODE, s_bytes, length);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        seen->whole = seen->whole && (kcr_code(&again, s_zero[at], 0u, KCR_ROLE_DECODE) == s_bit[at]);
    }
    seen->whole = seen->whole && (again.at == range.at) && (again.code == range.code);
}

// The streams of the walk: random bytes, runs of 255 and of 0, and streams that end before the decode does
static void check_streams(CheckSeen *seen)
{
    for (unsigned int stream = 0u; stream < CHECK_STREAMS; stream += 1u)
    {
        const unsigned int kind = stream % 4u;
        for (unsigned int at = 0u; at < CHECK_BYTES; at += 1u)
        {
            const unsigned long long drawn = check_next();
            const unsigned char byte = (unsigned char)(drawn >> 32u);
            s_bytes[at] = ((kind == 1u) && ((at < 4u) || ((drawn & 7ULL) != 0ULL))) ? (unsigned char)255u
                          : ((kind == 2u) && ((drawn & 7ULL) != 0ULL))              ? (unsigned char)0u
                                                                                    : byte;
        }
        for (unsigned int at = 0u; at < CHECK_DECISIONS; at += 1u)
        {
            const unsigned long long drawn = check_next();
            const unsigned int side = (unsigned int)(drawn & 3ULL);
            s_zero[at] =
                (side == 0u) ? 32u : ((side == 1u) ? 65504u : (32u + (unsigned int)((drawn >> 8u) % 65473ULL)));
        }
        const unsigned long long length = (kind == 3u) ? (check_next() % 64ULL) : CHECK_BYTES;
        check_stream(length, (unsigned int)(check_next() % CHECK_DECISIONS), seen);
    }
}

// full_row and empty_row of Damage.lean
static int check_rows(void)
{
    static const unsigned int rows[5][3] = {{4294967295u, 4294967295u, 4u},
                                            {553639935u, 553639680u, 5u},
                                            {83877887u, 83812352u, 6u},
                                            {41926655u, 25149440u, 7u},
                                            {4024434432u, 4024434688u, 9u}};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_bytes[at] = 255u;
    }
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, 8ULL);
    int same = 1;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        same = same && (range.code == rows[at][0]) && (range.range == rows[at][1]) && (range.at == rows[at][2]);
        (void)kcr_code(&range, 65504u, 0u, KCR_ROLE_DECODE);
    }
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, 0ULL);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        same = same && (kcr_code(&range, 32u, 0u, KCR_ROLE_DECODE) == 0u);
    }
    return same;
}

// encode_below of Damage.lean: whether no encode of the walk opens with four bytes of 255. Half of them code the
// decision 1 alone, which goes to the top of the range
static int check_encodes(void)
{
    int holds = 1;
    for (unsigned int round = 0u; round < 20000u; round += 1u)
    {
        KcrRange range;
        kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, CHECK_BYTES);
        const unsigned int count = 1u + (unsigned int)(check_next() % 64ULL);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned long long drawn = check_next();
            const unsigned int bit = ((round & 1u) != 0u) ? 1u : (unsigned int)(drawn & 1ULL);
            (void)kcr_code(&range, 32u + (unsigned int)((drawn >> 8u) % 65473ULL), bit, KCR_ROLE_ENCODE);
        }
        const unsigned long long length = kcr_range_finish(&range);
        holds = holds && !((check_dig(length, 0ULL) == 255ULL) && (check_dig(length, 1ULL) == 255ULL) &&
                           (check_dig(length, 2ULL) == 255ULL) && (check_dig(length, 3ULL) == 255ULL));
    }
    return holds;
}

static void check_count(const char *name, unsigned long long count)
{
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "        ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, " ");
    mmgr_line_decimal(out, count, 1u);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_line("rows", "eight bytes of 255, and no byte, decode as the Lean's rows", check_rows());
    CheckSeen seen = {1, 1, 1, 1, 1, 0ULL, 0ULL, 0ULL};
    check_streams(&seen);
    check_line("equal", "the code, the range and the place equal the Lean's after each decision", seen.equal);
    check_line("steady", "the range stays at 2^24 or more", seen.steady);
    check_line("places", "a decision takes two bytes at most, and a stream four more", seen.places);
    check_line("below", "the code stays below the range, but after four bytes of 255", seen.below);
    check_line("before", "other bytes past the last place or the end change no decision", seen.whole);
    check_line("reached", "the streams reach a code at the range, a dropped bit and the end of the bytes",
               (seen.above != 0ULL) && (seen.dropped != 0ULL) && (seen.past != 0ULL));
    check_line("encodes", "no encode of 20,000 opens with four bytes of 255", check_encodes());
    check_count("decisions with the code at the range or past it:", seen.above);
    check_count("shifts that dropped a bit of the code:", seen.dropped);
    check_count("streams read past their end:", seen.past);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  kcr_damage_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
