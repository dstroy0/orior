// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chacha20.c: ChaCha20 and Poly1305 as RFC 8439 states them. The quarter round, the state and the block are section
// 2.1 to 2.3. Poly1305 keeps its accumulator in five limbs of 26 bits, and each product fits a 64-bit word
#include "chacha20.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(8 == 8, "chacha20: a byte contains 8 bits");
_Static_assert(0xFFFFFFFFu >= 0xFFFFFFFFu, "chacha20: an unsigned int represents a 32-bit word");

// the words of the state, and the double rounds of a block
#define CHACHA20_WORDS 16u
#define CHACHA20_DOUBLE_ROUNDS 10u
// the low 26 bits of a limb of Poly1305
#define POLY1305_LIMB 0x3ffffffu

// `word` rotated left by `count`, 0 < count < 32, limited to 32 bits
static unsigned int chacha20_rotate(unsigned int word, unsigned int count)
{
    return ((word << count) | (word >> (32u - count))) & 0xFFFFFFFFu;
}

// the quarter round of the words `a`, `b`, `c` and `d` of `state` (section 2.1)
static void chacha20_quarter(unsigned int state[CHACHA20_WORDS], unsigned int a, unsigned int b, unsigned int c,
                             unsigned int d)
{
    state[a] = (state[a] + state[b]) & 0xFFFFFFFFu;
    state[d] = chacha20_rotate(state[d] ^ state[a], 16u);
    state[c] = (state[c] + state[d]) & 0xFFFFFFFFu;
    state[b] = chacha20_rotate(state[b] ^ state[c], 12u);
    state[a] = (state[a] + state[b]) & 0xFFFFFFFFu;
    state[d] = chacha20_rotate(state[d] ^ state[a], 8u);
    state[c] = (state[c] + state[d]) & 0xFFFFFFFFu;
    state[b] = chacha20_rotate(state[b] ^ state[c], 7u);
}

void chacha20_block(const unsigned char key[CHACHA20_KEY_BYTES], unsigned int counter,
                    const unsigned char nonce[CHACHA20_NONCE_BYTES], unsigned char block[CHACHA20_BLOCK_BYTES])
{
    // the constants "expand 32-byte k", then the key, the counter and the nonce (section 2.3)
    unsigned int start[CHACHA20_WORDS] = {0x61707865u, 0x3320646eu, 0x79622d32u, 0x6b206574u};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        start[4u + at] =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[4u * at], .width = MMGR_ENDIAN_32);
    }
    start[12] = counter;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        start[13u + at] =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &nonce[4u * at], .width = MMGR_ENDIAN_32);
    }
    unsigned int state[CHACHA20_WORDS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state, .src = start, .bytes = EMBED_SIZEOF(state));
    for (unsigned int round = 0u; round < CHACHA20_DOUBLE_ROUNDS; round += 1u)
    {
        chacha20_quarter(state, 0u, 4u, 8u, 12u);
        chacha20_quarter(state, 1u, 5u, 9u, 13u);
        chacha20_quarter(state, 2u, 6u, 10u, 14u);
        chacha20_quarter(state, 3u, 7u, 11u, 15u);
        chacha20_quarter(state, 0u, 5u, 10u, 15u);
        chacha20_quarter(state, 1u, 6u, 11u, 12u);
        chacha20_quarter(state, 2u, 7u, 8u, 13u);
        chacha20_quarter(state, 3u, 4u, 9u, 14u);
    }
    for (unsigned int at = 0u; at < CHACHA20_WORDS; at += 1u)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &block[4u * at],
                         .val = (state[at] + start[at]) & 0xFFFFFFFFu, .width = MMGR_ENDIAN_32);
    }
}

void chacha20_xored(const unsigned char key[CHACHA20_KEY_BYTES], unsigned int counter,
                    const unsigned char nonce[CHACHA20_NONCE_BYTES], const unsigned char *in, unsigned char *out,
                    unsigned long long bytes)
{
    unsigned char block[CHACHA20_BLOCK_BYTES];
    unsigned int next = counter;
    for (unsigned long long at = 0ULL; at < bytes; at += CHACHA20_BLOCK_BYTES)
    {
        chacha20_block(key, next, nonce, block);
        next = (next + 1u) & 0xFFFFFFFFu;
        const unsigned long long left = bytes - at;
        const unsigned long long size = (left < CHACHA20_BLOCK_BYTES) ? left : CHACHA20_BLOCK_BYTES;
        for (unsigned long long one = 0ULL; one < size; one += 1ULL)
        {
            out[at + one] = (unsigned char)(in[at + one] ^ block[one]);
        }
    }
}

void poly1305(const unsigned char key[CHACHA20_KEY_BYTES], const unsigned char *message, unsigned long long bytes,
              unsigned char tag[POLY1305_TAG_BYTES])
{
    // r clamped as section 2.5 states, in five limbs of 26 bits, and each limb above the first times 5
    const unsigned long long r0 =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[0], .width = MMGR_ENDIAN_32) & 0x3ffffffu;
    const unsigned long long r1 =
        ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[3], .width = MMGR_ENDIAN_32) >> 2) &
        0x3ffff03u;
    const unsigned long long r2 =
        ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[6], .width = MMGR_ENDIAN_32) >> 4) &
        0x3ffc0ffu;
    const unsigned long long r3 =
        ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[9], .width = MMGR_ENDIAN_32) >> 6) &
        0x3f03fffu;
    const unsigned long long r4 =
        ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[12], .width = MMGR_ENDIAN_32) >> 8) &
        0x00fffffu;
    const unsigned long long s1 = r1 * 5ULL;
    const unsigned long long s2 = r2 * 5ULL;
    const unsigned long long s3 = r3 * 5ULL;
    const unsigned long long s4 = r4 * 5ULL;
    unsigned long long h0 = 0ULL;
    unsigned long long h1 = 0ULL;
    unsigned long long h2 = 0ULL;
    unsigned long long h3 = 0ULL;
    unsigned long long h4 = 0ULL;
    for (unsigned long long at = 0ULL; at < bytes; at += 16ULL)
    {
        // a block of 16 bytes and its high bit, or the last part and its one byte, then zeros
        unsigned char block[17] = {0};
        const unsigned long long left = bytes - at;
        const unsigned long long size = (left < 16ULL) ? left : 16ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block, .src = &message[at], .bytes = size);
        block[size] = 1u;
        const unsigned long long high = (size == 16ULL) ? (1ULL << 24u) : 0ULL;
        h0 += (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[0], .width = MMGR_ENDIAN_32) &
              POLY1305_LIMB;
        h1 +=
            ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[3], .width = MMGR_ENDIAN_32) >> 2) &
            POLY1305_LIMB;
        h2 +=
            ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[6], .width = MMGR_ENDIAN_32) >> 4) &
            POLY1305_LIMB;
        h3 +=
            ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[9], .width = MMGR_ENDIAN_32) >> 6) &
            POLY1305_LIMB;
        h4 += ((unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &block[12], .width = MMGR_ENDIAN_32) >>
               8) |
              high;
        // the product of h and r, folded mod 2^130 - 5
        const unsigned long long d0 = (h0 * r0) + (h1 * s4) + (h2 * s3) + (h3 * s2) + (h4 * s1);
        unsigned long long d1 = (h0 * r1) + (h1 * r0) + (h2 * s4) + (h3 * s3) + (h4 * s2);
        unsigned long long d2 = (h0 * r2) + (h1 * r1) + (h2 * r0) + (h3 * s4) + (h4 * s3);
        unsigned long long d3 = (h0 * r3) + (h1 * r2) + (h2 * r1) + (h3 * r0) + (h4 * s4);
        unsigned long long d4 = (h0 * r4) + (h1 * r3) + (h2 * r2) + (h3 * r1) + (h4 * r0);
        h0 = d0 & POLY1305_LIMB;
        d1 += d0 >> 26;
        h1 = d1 & POLY1305_LIMB;
        d2 += d1 >> 26;
        h2 = d2 & POLY1305_LIMB;
        d3 += d2 >> 26;
        h3 = d3 & POLY1305_LIMB;
        d4 += d3 >> 26;
        h4 = d4 & POLY1305_LIMB;
        h0 += (d4 >> 26) * 5ULL;
        h1 += h0 >> 26;
        h0 &= POLY1305_LIMB;
    }
    // h carried whole, then h - p, kept where it does not borrow
    h2 += h1 >> 26;
    h1 &= POLY1305_LIMB;
    h3 += h2 >> 26;
    h2 &= POLY1305_LIMB;
    h4 += h3 >> 26;
    h3 &= POLY1305_LIMB;
    h0 += (h4 >> 26) * 5ULL;
    h4 &= POLY1305_LIMB;
    h1 += h0 >> 26;
    h0 &= POLY1305_LIMB;
    unsigned long long g0 = h0 + 5ULL;
    unsigned long long g1 = h1 + (g0 >> 26);
    g0 &= POLY1305_LIMB;
    unsigned long long g2 = h2 + (g1 >> 26);
    g1 &= POLY1305_LIMB;
    unsigned long long g3 = h3 + (g2 >> 26);
    g2 &= POLY1305_LIMB;
    const unsigned long long g4 = h4 + (g3 >> 26);
    g3 &= POLY1305_LIMB;
    // g4 reaches 2^26 where h is p or past it, and then g is h - p
    const unsigned long long g_mask = ((g4 >> 26) != 0ULL) ? ~0ULL : 0ULL;
    h0 = (h0 & ~g_mask) | (g0 & g_mask);
    h1 = (h1 & ~g_mask) | (g1 & g_mask);
    h2 = (h2 & ~g_mask) | (g2 & g_mask);
    h3 = (h3 & ~g_mask) | (g3 & g_mask);
    h4 = (h4 & ~g_mask) | (g4 & POLY1305_LIMB & g_mask);
    // h as four words of 32 bits, then the second half of the key added, mod 2^128
    const unsigned long long w0 = (h0 | (h1 << 26)) & 0xFFFFFFFFULL;
    const unsigned long long w1 = ((h1 >> 6) | (h2 << 20)) & 0xFFFFFFFFULL;
    const unsigned long long w2 = ((h2 >> 12) | (h3 << 14)) & 0xFFFFFFFFULL;
    const unsigned long long w3 = ((h3 >> 18) | (h4 << 8)) & 0xFFFFFFFFULL;
    unsigned long long sum =
        w0 + (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[16], .width = MMGR_ENDIAN_32);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &tag[0], .val = (unsigned int)(sum & 0xFFFFFFFFULL),
                     .width = MMGR_ENDIAN_32);
    sum = w1 + (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[20], .width = MMGR_ENDIAN_32) +
          (sum >> 32);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &tag[4], .val = (unsigned int)(sum & 0xFFFFFFFFULL),
                     .width = MMGR_ENDIAN_32);
    sum = w2 + (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[24], .width = MMGR_ENDIAN_32) +
          (sum >> 32);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &tag[8], .val = (unsigned int)(sum & 0xFFFFFFFFULL),
                     .width = MMGR_ENDIAN_32);
    sum = w3 + (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &key[28], .width = MMGR_ENDIAN_32) +
          (sum >> 32);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &tag[12], .val = (unsigned int)(sum & 0xFFFFFFFFULL),
                     .width = MMGR_ENDIAN_32);
}
