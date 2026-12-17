// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// x25519.h: X25519 as RFC 7748 states it (section 5). The key exchange of SSH's curve25519-sha256 takes it. It shares
// the field of Ed25519, and its code is in ed25519.c
#ifndef X25519_H
#define X25519_H

#ifdef __cplusplus
extern "C"
{
#endif

#define X25519_BYTES 32u

    // The u-coordinate `point` times the scalar `scalar` into `out`, each 32 bytes, low byte first. The call clamps the
    // scalar as section 5 states
    void x25519(unsigned char out[X25519_BYTES], const unsigned char scalar[X25519_BYTES],
                const unsigned char point[X25519_BYTES]);

    // the public key of the secret `scalar`: the scalar times the base point, whose u-coordinate is 9
    void x25519_public_of(unsigned char out[X25519_BYTES], const unsigned char scalar[X25519_BYTES]);

#ifdef __cplusplus
}
#endif

#endif
