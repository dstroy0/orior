// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compression.h: the crystal's code. The context coder (kcr_codec.h) codes the coefficients of the engine's tower on
// the host, and the stream of a crystal is its bytes
#ifndef COMPRESSION_H
#define COMPRESSION_H

#include "../../engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define COMPRESSION_ERROR (-1L)

// The bits of one chunk of the crystal's stream, the span that the seal hashes as one leaf. The last chunk is shorter
#define COMPRESSION_CONTEXT_CHUNK_BITS KREP_CRYSTAL_CHUNK_BITS

    // A job that codes one plane's large floors on a device (kcr_strip.h). 0 where it codes them, 1 where the device
    // lacks the room and the host must code them, or COMPRESSION_ERROR with the error set
    struct KcrFloorsJobRequest;
    typedef long (*CompressionFloorsJob)(const struct KcrFloorsJobRequest *request);

    // the job of the device in compression_floors.cu, which a program with a device links
    long compression_floors_job(const struct KcrFloorsJobRequest *request);

    // The host cells of an encode's answer, which the caller owns. The offsets and the stream stay readable until the
    // next encode into the same cells. The cells grow and never shrink until compression_cells_release. Two threads
    // that encode at once each hold cells of their own
    typedef struct
    {
        unsigned long long *offsets;
        unsigned int *stream;
        unsigned long long offsets_room;
        unsigned long long stream_room;
    } CompressionCells;

    // The crystal's code on the host, in compression_context.c. It codes the coefficients of a lattice of `extent`,
    // lifted over every floor of the engine's tower, with the model mixed. The encode writes each value back as it
    // reads it, unchanged. The offsets and the stream go into the caller's `cells`. Each chunk is
    // COMPRESSION_CONTEXT_CHUNK_BITS of the stream. The code is C and needs no device.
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
        CompressionCells *cells;
        // 1 codes the lattice as one root band, with no floor lifted. The caller then lifts nothing and lowers nothing
        unsigned int flat;
        // Where not 0, a lattice of `extent` that the decode already has. Its value at each index joins the contexts of
        // the value at that index
        const int *previous;
        // Where not 0, the job that codes each plane's large floors on a device. The host codes the heads
        CompressionFloorsJob floors;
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
        // 1 codes the lattice as one root band, with no floor lifted. The caller then lifts nothing and lowers nothing
        unsigned int flat;
        // Where not 0, a lattice of `extent` that the decode already has. Its value at each index joins the contexts of
        // the value at that index
        const int *previous;
        // Where not 0, the job that codes each plane's large floors on a device. The host codes the heads
        CompressionFloorsJob floors;
    } CompressionContextDecodeRequest;

    long compression_context_decode(const CompressionContextDecodeRequest *request);

    // The extent of one of the `planes` that lie along t, each a tower of its own. 0 where the planes do not split t
    // evenly
    int compression_plane_extent(const unsigned long long extent[4], unsigned int planes, unsigned long long plane[4]);

    // gives back the host cells of `cells`, and leaves them empty for a later encode
    void compression_cells_release(CompressionCells *cells);

#ifdef __cplusplus
}
#endif

#endif
