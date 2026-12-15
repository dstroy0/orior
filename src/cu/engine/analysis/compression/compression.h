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
    // encode. Each chunk is COMPRESSION_CONTEXT_CHUNK_BITS of the stream. The code is C and needs no device
    typedef struct
    {
        int *coefficients;
        unsigned long long extent[4];
        unsigned long long *chunks;
        unsigned long long *bits;
        const unsigned long long **offsets;
        const unsigned int **stream;
        EngineError *error;
    } CompressionContextEncodeRequest;

    long compression_context_encode(const CompressionContextEncodeRequest *request);

    // The decode of compression_context_encode: the `bits` of `stream`, limbs least byte first, back to the
    // coefficients of `extent` in `coefficients` on the host
    typedef struct
    {
        const unsigned int *stream;
        unsigned long long bits;
        unsigned long long extent[4];
        int *coefficients;
        EngineError *error;
    } CompressionContextDecodeRequest;

    long compression_context_decode(const CompressionContextDecodeRequest *request);

    // gives back the host cells of the last encode's answer
    void compression_context_release(void);

#ifdef __cplusplus
}
#endif

#endif
