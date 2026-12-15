// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// compression.h: the crystal's code. The context coder (kcr_codec.h) codes the coefficients of the engine's tower on the
// host, and the stream of a crystal is its bytes
#ifndef COMPRESSION_H
#define COMPRESSION_H

#include "../../engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define COMPRESSION_ERROR (-1L)

// The bits of one chunk of the crystal's stream, the span that the seal hashes as one leaf. The last chunk is shorter
#define COMPRESSION_CONTEXT_CHUNK_BITS 32768ULL

    // The crystal's code on the host, in compression_context.c. It codes the coefficients of a lattice of `extent`,
    // lifted over every floor of the engine's tower, with the model mixed. The encode writes each value back as it
    // reads it, unchanged. The offsets and the stream go into the host cells that compression keeps until its next
    // encode. Each chunk is COMPRESSION_CONTEXT_CHUNK_BITS of the stream. The code is C and needs no device.
    //
    // `planes` is the planes of 16-bit words of the parent's element, which lie along t. Each plane is a tower of its
    // own, of extent[0] / planes along t, and the stream codes them in turn. A word's high plane and its low plane
    // are no neighbors, and a lift across them costs bytes
    typedef struct
    {
        int *coefficients;
        unsigned long long extent[4];
        unsigned long long *chunks;
        unsigned long long *bits;
        const unsigned long long **offsets;
        const unsigned int **stream;
        EngineError *error;
        unsigned int planes;
    } CompressionContextEncodeRequest;

    long compression_context_encode(const CompressionContextEncodeRequest *request);

    // The decode of compression_context_encode: the `bits` of `stream`, limbs least byte first, back to the
    // coefficients of `extent` in `coefficients` on the host. Each of the `planes` is a tower of its own
    typedef struct
    {
        const unsigned int *stream;
        unsigned long long bits;
        unsigned long long extent[4];
        int *coefficients;
        EngineError *error;
        unsigned int planes;
    } CompressionContextDecodeRequest;

    long compression_context_decode(const CompressionContextDecodeRequest *request);

    // The extent of one of the `planes` that lie along t, each a tower of its own. 0 where the planes do not split t
    // evenly
    int compression_plane_extent(const unsigned long long extent[4], unsigned int planes, unsigned long long plane[4]);

    // gives back the host cells of the last encode's answer
    void compression_context_release(void);

#ifdef __cplusplus
}
#endif

#endif
