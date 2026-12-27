// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_pbkdf2.c
 * @brief The rate of one BIP-39 seed derivation on one thread, and the search that the rate reaches.
 *
 * @note A derivation is PBKDF2-HMAC-SHA512 at 2048 iterations: 2048 HMACs, each two SHA-512 compressions after
 *       the key, thus about 4096 compressions. A search over the unknown words of a mnemonic repeats this step once
 *       per candidate that passes the checksum.
 * @note This bench only times. The script bench_pbkdf2.sh runs the vector check of includes/codecs/pbkdf2
 *       first. Where any published vector fails, the script does not run this bench. A rate from a primitive
 *       that fails a vector is a number about nothing.
 * @note THIS MEASURES, AND DOES NOT RECOVER. It derives seeds from a fixed public mnemonic with one letter changed per
 *       trial. It uses no wordlist and no address, and makes no network access.
 */
#include "../../includes/codecs/pbkdf2/pbkdf2.h"
#include "../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#include "cellularum_laboro/cellularum_laboro.h"

/** @brief Iterations of PBKDF2 in BIP-39. */
#define BIP39_ITERATIONS 2048u

/** @brief Bytes of a BIP-39 seed. */
#define BIP39_SEED_BYTES 64u

/** @brief Derivations to time. */
#define TRIALS 2000u

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    // The all-zero-entropy mnemonic of the BIP-39 vectors, with no passphrase.
    static const char base[] = "abandon abandon abandon abandon abandon abandon abandon abandon "
                               "abandon abandon abandon about";
    static const char salt[] = "mnemonic";

    char password[EMBED_SIZEOF(base)];
    unsigned char seed[BIP39_SEED_BYTES];
    unsigned char fold = 0u;

    const unsigned long long began = platform_clock_ns();
    for (unsigned trial = 0u; trial < TRIALS; trial += 1u)
    {
        // A different first letter each trial. Thus nothing can move out of the loop, and the work is identical to a
        // real candidate.
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = password, .src = base, .bytes = EMBED_SIZEOF(base));
        password[0] = (char)('a' + (trial % 26u));
        if (!pbkdf2_hmac_sha512(
                password, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = password, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                salt, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = salt, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                BIP39_ITERATIONS, seed, EMBED_SIZEOF(seed)))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  the derivation refused its arguments");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            return 1;
        }
        fold ^= seed[trial % EMBED_SIZEOF(seed)];
    }
    const unsigned long long ended = platform_clock_ns();

    const double seconds = (double)(ended - began) / 1.0e9;
    const double rate = (seconds > 0.0) ? ((double)TRIALS / seconds) : 0.0;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  RATE of the library derivation, one thread. A search repeats this step.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal(output_line, TRIALS, 1u);
        mmgr_line_put(output_line, " derivations in ");
        mmgr_line_fixed(output_line, (double)(seconds), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s -> ");
        mmgr_line_fixed(output_line, (double)(rate), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " seeds/sec (about ");
        mmgr_line_fixed(output_line, (double)(rate * 4096.0), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " SHA-512 compressions/sec)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // The fold depends on every seed. Its print keeps the compiler from a removal of the loop.
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  fold ");
        mmgr_line_hex(output_line, fold, 2u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    if (rate <= 0.0)
    {
        return 1;
    }
    // THE WALL, IN THE SAME UNITS. The candidate counts are the checksum-valid candidates per count of unknown words.
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  At this one-thread rate, a search covers, by checksum-valid candidate:");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "      1 unknown word    ~128        instant");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "      2 unknown words   ~2.6e5      ");
        mmgr_line_fixed(output_line, (double)(2.6e5 / rate), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "      3 unknown words   ~5e8        ");
        mmgr_line_fixed(output_line, (double)(5.0e8 / rate), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "      4 unknown words   ~1.1e12     ");
        mmgr_line_fixed(output_line, (double)((1.1e12 / rate) / 86400.0), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " days");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "     12 unknown words    2^128      ");
        mmgr_line_exponent(output_line, (double)((3.4e38 / rate) / (86400.0 * 365.0)), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " years (the wall)");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n  A faster arm moves the first rows. It does not move the last one.\n");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}
