// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bits_test.c: the check of the sets of records as bits, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_bits.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static void sets_checked(void)
{
    const unsigned long long bits[2] = {0ULL, (1ULL << 63u) | 2ULL};
    const unsigned long long none[2] = {0ULL, 0ULL};
    cli_check(EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = bits, .words = 2u, .at = 127u) &&
                  !EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = bits, .words = 2u, .at = 64u) &&
                  !EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = bits, .words = 2u, .at = 129u),
              "a set has its own records alone, and none past its words");
    cli_check(
        (EMBED_CALL(r2d_skeleton_bits.lowest, R2dSkeletonBitsCfg, .bits_read = bits, .words = 2u) == 65u) &&
            (EMBED_CALL(r2d_skeleton_bits.lowest, R2dSkeletonBitsCfg, .bits_read = none, .words = 2u) == 0xffffffffu),
        "the lowest record of a set, and none of an empty one");
    cli_check(EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = bits, .words = 2u) &&
                  !EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = none, .words = 2u),
              "an empty set has no record");
    const unsigned long long one[2] = {0ULL, 1ULL << 63u};
    const unsigned long long apart[2] = {1ULL, 1ULL};
    cli_check(EMBED_CALL(r2d_skeleton_bits.single, R2dSkeletonBitsCfg, .bits_read = one, .words = 2u) &&
                  !EMBED_CALL(r2d_skeleton_bits.single, R2dSkeletonBitsCfg, .bits_read = bits, .words = 2u) &&
                  !EMBED_CALL(r2d_skeleton_bits.single, R2dSkeletonBitsCfg, .bits_read = apart, .words = 2u) &&
                  !EMBED_CALL(r2d_skeleton_bits.single, R2dSkeletonBitsCfg, .bits_read = none, .words = 2u),
              "a set of two records or of none has no single record");
}

static void changes_checked(void)
{
    unsigned long long bits[2] = {5ULL, 0ULL};
    const unsigned int places[3] = {70u, 0u, 500u};
    EMBED_CALL(r2d_skeleton_bits.moved, R2dSkeletonBitsCfg, .bits = bits, .words = 2u, .places_read = places,
               .count = 3u);
    cli_check((bits[0] == 0ULL) && (bits[1] == (1ULL << 6u)),
              "a record goes to its new number, and one with no number goes out of the set");
    unsigned long long changed[2] = {7ULL, 8ULL};
    unsigned long long keying[2] = {2ULL, 8ULL};
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = changed, .keying = keying, .words = 2u,
               .written = 1);
    cli_check((changed[0] == 5ULL) && (changed[1] == 0ULL) && (keying[0] == 0ULL) && (keying[1] == 0ULL),
              "a change with a key leaves the changes");
    keying[0] = 4ULL;
    EMBED_CALL(r2d_skeleton_bits.keyed, R2dSkeletonBitsCfg, .bits = changed, .keying = keying, .words = 2u,
               .written = 0);
    cli_check((changed[0] == 5ULL) && (keying[0] == 0ULL), "a change stays where no key goes into the text");
}

static void alike_checked(void)
{
    const unsigned long long marks[2] = {5ULL, 1ULL};
    unsigned long long picks[2] = {~0ULL, ~0ULL};
    EMBED_CALL(r2d_skeleton_bits.alike, R2dSkeletonBitsCfg, .bits_read = marks, .words = 2u, .at = 2u, .count = 66u,
               .bits = picks);
    cli_check((picks[0] == 5ULL) && (picks[1] == 1ULL), "a record of the set gives the set");
    EMBED_CALL(r2d_skeleton_bits.alike, R2dSkeletonBitsCfg, .bits_read = marks, .words = 2u, .at = 1u, .count = 66u,
               .bits = picks);
    cli_check((picks[0] == ~5ULL) && (picks[1] == 2ULL), "a record out of the set gives the others under the count");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    sets_checked();
    changes_checked();
    alike_checked();
    return cli_on_check();
}
