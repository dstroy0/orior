// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_range_check.c: the rows of theory/noise_catalog/NoiseCatalog/Range.lean on the C of kcr_core.h and kcr_range.c.
// The Lean states that the decoder gives back every list of decisions, for any chance of a 0 from 32 to 65,504 that
// the decisions before it decide. These rows run kcr_code over fixed lists of chances, the two ends of the span
// among them. They count the carries that reach a run of 0xFF bytes. Thus the rows show that the path runs.
//
//     utils/test/includes/codecs/kcr/kcr_range_check.sh
#include "../../../../../includes/codecs/kcr/kcr_internal.h"
#include "../../../../../includes/platform/platform.h"

#define CHECK_DECISIONS 65536u
#define CHECK_BYTES (CHECK_DECISIONS + 64u)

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

static unsigned int s_zero[CHECK_DECISIONS];
static unsigned char s_bit[CHECK_DECISIONS];
static unsigned char s_bytes[CHECK_BYTES];

typedef struct
{
    unsigned long long stored;
    unsigned long long carries;
    unsigned long long longest_run;
    int back;
    // the bytes of the same encode over no bytes, which counts them alone
    unsigned long long counted;
} CheckRound;

// the bytes of the encode of the first `count` decisions over no bytes
static unsigned long long check_counted(unsigned int count)
{
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, 0, 0ULL);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)kcr_code(&range, s_zero[at], s_bit[at], KCR_ROLE_ENCODE);
    }
    return kcr_range_finish(&range);
}

// The encode of the first `count` decisions, then their decode. A carry counts where the window passes 2^32 while a
// run of 0xFF bytes waits behind the cache. The same encode over no bytes then counts its bytes
static CheckRound check_round(unsigned int count)
{
    CheckRound round = {0ULL, 0ULL, 0ULL, 1, 0ULL};
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, CHECK_BYTES);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned long long before = range.cache_size;
        (void)kcr_code(&range, s_zero[at], s_bit[at], KCR_ROLE_ENCODE);
        round.longest_run = (range.cache_size > round.longest_run) ? range.cache_size : round.longest_run;
        round.carries += (((range.low >> 32) != 0ULL) && (before > 1ULL)) ? 1ULL : 0ULL;
    }
    round.stored = kcr_range_finish(&range);
    round.back = (range.overflow == 0);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, round.stored);
    for (unsigned int at = 0u; round.back && (at < count); at += 1u)
    {
        round.back = (kcr_code(&range, s_zero[at], 0u, KCR_ROLE_DECODE) == (unsigned int)s_bit[at]);
    }
    round.counted = check_counted(count);
    return round;
}

static unsigned long long s_state = 0x2545F4914F6CDD1DULL;

static unsigned int check_next(void)
{
    s_state = (s_state * 6364136223846793005ULL) + 1442695040888963407ULL;
    return (unsigned int)(s_state >> 33u);
}

int program_main(int count, char **words)
{
    (void)words;
    if (count != 1)
    {
        return 2;
    }
    // Range.lean's rows: twelve decisions at 60,000, and six at even odds
    static const unsigned char skewed[12] = {0u, 0u, 1u, 0u, 0u, 0u, 1u, 1u, 0u, 0u, 0u, 0u};
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        s_zero[at] = 60000u;
        s_bit[at] = skewed[at];
    }
    check_line("rows", "twelve decisions at 60,000 decode back", check_round(12u).back);
    static const unsigned char even[6] = {1u, 0u, 1u, 1u, 0u, 1u};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        s_zero[at] = KCR_PROB_HALF;
        s_bit[at] = even[at];
    }
    check_line("rows", "six decisions at even odds decode back", check_round(6u).back);

    // decode_encode at the ends of the span: every decision the unlikely one, at 32 and at 65,504
    for (unsigned int at = 0u; at < 4096u; at += 1u)
    {
        s_zero[at] = KCR_PROB_MIN;
        s_bit[at] = 0u;
    }
    check_line("ends", "4,096 zeros at the chance 32 decode back", check_round(4096u).back);
    for (unsigned int at = 0u; at < 4096u; at += 1u)
    {
        s_zero[at] = KCR_PROB_MAX;
        s_bit[at] = 1u;
    }
    check_line("ends", "4,096 ones at the chance 65,504 decode back", check_round(4096u).back);

    // shift_core: walks of chances and decisions, the unlikely decision often, until carries meet runs of 0xFF
    unsigned long long carries = 0ULL;
    unsigned long long longest = 0ULL;
    int every = 1;
    int counts = 1;
    for (unsigned int walk = 0u; walk < 64u; walk += 1u)
    {
        for (unsigned int at = 0u; at < CHECK_DECISIONS; at += 1u)
        {
            const unsigned int draw = check_next();
            const unsigned int pick = draw % 4u;
            s_zero[at] =
                (pick == 0u) ? KCR_PROB_MIN : ((pick == 1u) ? KCR_PROB_MAX : (KCR_PROB_MIN + ((draw >> 2) % 65473u)));
            s_bit[at] = (unsigned char)(((draw >> 20) % 8u) != 0u ? (s_zero[at] > KCR_PROB_HALF) : ((draw >> 23) & 1u));
        }
        const CheckRound round = check_round(CHECK_DECISIONS);
        every = every && round.back;
        counts = counts && (round.counted == round.stored);
        carries += round.carries;
        longest = (round.longest_run > longest) ? round.longest_run : longest;
    }
    check_line("walks", "64 walks of 65,536 decisions with chances from 32 to 65,504 decode back", every);
    check_line("carries", "the walks carry into a run of 0xFF bytes", carries > 0ULL);
    check_line("count", "each walk over no bytes counts the bytes that it stores", counts);

    // lead_zero: an encode that keeps its first byte shows it is 0
    int leads = 1;
    for (unsigned int walk = 0u; walk < 16u; walk += 1u)
    {
        KcrRange range;
        kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, CHECK_BYTES);
        range.lead = 0;
        for (unsigned int at = 0u; at < 4096u; at += 1u)
        {
            const unsigned int draw = check_next();
            (void)kcr_code(&range, KCR_PROB_MIN + (draw % 65473u), (draw >> 20) & 1u, KCR_ROLE_ENCODE);
        }
        leads = leads && (kcr_range_finish(&range) > 0ULL) && (s_bytes[0] == 0u);
    }
    check_line("lead", "the first byte of 16 encodes is 0", leads);

    // dropZeros: the stored bytes never end on 0, and a decode reads 0 past them
    for (unsigned int at = 0u; at < 64u; at += 1u)
    {
        s_zero[at] = KCR_PROB_MAX;
        s_bit[at] = 0u;
    }
    const CheckRound quiet = check_round(64u);
    check_line("zeros", "64 likely decisions store no byte that ends on 0, and decode back",
               quiet.back && ((quiet.stored == 0ULL) || (s_bytes[quiet.stored - 1ULL] != 0u)));
    check_line("zeros", "64 likely decisions over no bytes count the bytes that they store",
               quiet.counted == quiet.stored);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  carries into a run: ");
    mmgr_line_decimal(out, carries, 1u);
    mmgr_line_put(out, ", the longest run of 0xFF: ");
    mmgr_line_decimal(out, longest - 1ULL, 1u);
    mmgr_line_put(out, ", the bytes of the 64 likely decisions: ");
    mmgr_line_decimal(out, quiet.stored, 1u);
    mmgr_line_ch(out, '\n');
    mmgr_line_put(out, "  kcr_range_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
