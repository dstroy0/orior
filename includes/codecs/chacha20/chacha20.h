// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chacha20.h: ChaCha20 and Poly1305 as RFC 8439 states them (sections 2.3, 2.4 and 2.5). The cipher of SSH's
// chacha20-poly1305@openssh.com takes both
#ifndef CHACHA20_H
#define CHACHA20_H

#ifdef __cplusplus
extern "C"
{
#endif

// the bytes of a key, of a nonce, of a block, and of a tag of Poly1305
#define CHACHA20_KEY_BYTES 32u
#define CHACHA20_NONCE_BYTES 12u
#define CHACHA20_BLOCK_BYTES 64u
#define POLY1305_TAG_BYTES 16u

    // the block of `key`, `counter` and `nonce` into `block` (section 2.3)
    void chacha20_block(const unsigned char key[CHACHA20_KEY_BYTES], unsigned int counter,
                        const unsigned char nonce[CHACHA20_NONCE_BYTES], unsigned char block[CHACHA20_BLOCK_BYTES]);

    // The `bytes` bytes of `in` into `out`, each byte XORed with the key stream from the block `counter` on (section
    // 2.4). `in` and `out` may be the same bytes
    void chacha20_xored(const unsigned char key[CHACHA20_KEY_BYTES], unsigned int counter,
                        const unsigned char nonce[CHACHA20_NONCE_BYTES], const unsigned char *in, unsigned char *out,
                        unsigned long long bytes);

    // the tag of the `bytes` bytes of `message` with the one-time key `key` into `tag` (section 2.5)
    void poly1305(const unsigned char key[CHACHA20_KEY_BYTES], const unsigned char *message, unsigned long long bytes,
                  unsigned char tag[POLY1305_TAG_BYTES]);

#ifdef __cplusplus
}
#endif

#endif
