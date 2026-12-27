// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// shift_agreement_reserve_bytes against sums worked by hand from the layout. They are the six cells of the
// words and the volumes, and the cells of the root and negation tables. Each holds its payload rounded up to the grain
// of 8 bytes, and 16 bytes of header and owner word. The test is host arithmetic and touches no device.
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/shift_agreement/shift_agreement.h"

typedef struct
{
    unsigned int checks;
    unsigned int failures;
} AgreementTestResults;

static void agreement_test_check(AgreementTestResults *results, int passed, const char *what)
{
    results->checks += 1u;
    if (passed == 0)
    {
        results->failures += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    AgreementTestResults results = {0u, 0u};

    // padded 128 x 512 x 512, 2^25 elements, 65536 words: the words 524304 bytes each, the volumes 2^27 + 16 each,
    // 537919584 bytes; the root tables 2 x 528 and 2 x 2064 bytes, the negation 1153 entries in 4632, 9816 bytes
    const unsigned int frame[3] = {64u, 256u, 256u};
    agreement_test_check(&results, shift_agreement_reserve_bytes(3u, frame) == 537929400ULL,
                         "64 x 256 x 256 takes 537919584 bytes of words and volumes and 9816 of tables");

    // padded 1: the words 24 bytes each, the volumes 24 bytes each, 144 bytes; no root tables, the negation 24
    const unsigned int point[1] = {1u};
    agreement_test_check(&results, shift_agreement_reserve_bytes(1u, point) == 168ULL,
                         "one voxel takes 144 bytes of words and volumes and 24 of tables");

    // padded 2^23 and 1: the words 524304 bytes each, the volumes 2^25 + 16 each, 135266400 bytes; the root tables
    // 2 x (2^25 + 16) bytes, the negation 1 + 2^23 + 1 entries in 33554456, 100663352 bytes
    const unsigned int longest[2] = {1u << 22u, 1u};
    agreement_test_check(&results, shift_agreement_reserve_bytes(2u, longest) == 235929752ULL,
                         "the longest axis takes 135266400 bytes of words and volumes and 100663352 of tables");

    const unsigned int empty[1] = {0u};
    const unsigned int over_limit[1] = {(1u << 22u) + 1u};
    const unsigned int at_prime[2] = {32768u, 32768u};
    const unsigned int over_limit_total[2] = {40000u, 20000u};
    const unsigned int nine[9] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    agreement_test_check(&results, shift_agreement_reserve_bytes(0u, frame) == 0ULL, "no axes errors");
    agreement_test_check(&results, shift_agreement_reserve_bytes(9u, nine) == 0ULL, "nine axes errors");
    agreement_test_check(&results, shift_agreement_reserve_bytes(1u, EMBED_NULL) == 0ULL, "no extents errors");
    agreement_test_check(&results, shift_agreement_reserve_bytes(1u, empty) == 0ULL, "an extent of 0 errors");
    agreement_test_check(&results, shift_agreement_reserve_bytes(1u, over_limit) == 0ULL, "an extent past 2^22 errors");
    agreement_test_check(&results, shift_agreement_reserve_bytes(2u, at_prime) == 0ULL,
                         "2^30 voxels, past the prime, errors");
    agreement_test_check(&results, shift_agreement_reserve_bytes(2u, over_limit_total) == 0ULL,
                         "a padded total of 2^17 x 2^16, past 2^31 - 1, errors");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  shift_agreement reserve test: ");
        mmgr_line_decimal(output_line, results.checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, results.failures, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (results.failures == 0u) ? 0 : 1;
}
