// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compression.h: the crystal's code. The context coder (kcr_codec.h) codes the coefficients of the engine's tower on
// the host, and the stream of a crystal is its bytes
#ifndef COMPRESSION_H
#define COMPRESSION_H

#include "../../base/error_frame/error_frame.h"
// the chunk of a crystal's stream that the seal hashes as one leaf
#include "../../file_defs/kcr/kcr.h"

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

    // The large floors of many planes on a device in one launch, in three steps, one slot to each plane. The fill
    // crosses one plane's floors into the pool of the device. One launch runs the jobs of many filled slots. The empty
    // crosses each slot's answers out. A slot is a host record of `slot_bytes` that the caller holds from its fill to
    // its give. Its cells in the pool of the device are on the persistent tier, and so slots go back in any order
    typedef struct
    {
        // 1 where the floors cross into the slot, 2 where the pool of the device lacks the room, or 0 where a crossing
        // fails. A slot that does not answer 1 holds no cell
        int (*filled)(const struct KcrFloorsJobRequest *request, void *slot);
        // 1 where the one launch of the jobs of the `count` filled slots ran, else 0. The call does not wait for it
        int (*ran)(void *const *slots, unsigned int count);
        // The answers of a slot after its launch: the bytes, the lengths and the overflows of an encode, or the
        // values of a decode. 1, or 0 where a crossing fails
        int (*emptied)(const struct KcrFloorsJobRequest *request, void *slot);
        // the `count` values of the slot's plane into `values`: 1, or 0 where a crossing fails
        int (*values_read)(void *slot, int *values, unsigned long long count);
        // the cells of a slot back to the pool of the device
        void (*given)(void *slot);
        unsigned long long slot_bytes;
    } CompressionFloorsSlots;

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
        // 1 counts the bytes of the code and writes none. `chunks` and `bits` take the stream's counts, and `cells`,
        // `offsets` and `stream` stay as they are. The host then codes the large floors
        unsigned int counted;
    } CompressionContextEncodeRequest;

    long compression_context_encode(const CompressionContextEncodeRequest *request);

    // A run of `length` bytes as a stream, as compression_context_encode puts its code. The limbs, least byte first,
    // go into `cells`, and the answers take the stream as the encode's request does. A crystal of another form than
    // the tower (kcr.h) puts its bytes thus. 1, or 0 with the error set
    int compression_stream_given(const unsigned char *bytes, unsigned long long length, CompressionCells *cells,
                                 unsigned long long *chunks, unsigned long long *bits,
                                 const unsigned long long **offsets, const unsigned int **stream, EngineError *error);

    // the first `length` bytes of a stream back out of its limbs, least byte first, into `bytes`
    void compression_stream_taken(const unsigned int *stream, unsigned long long length, unsigned char *bytes);

// The bytes of one block of the byte form (kcr.h). The byte coder codes each block alone, with a model and a matcher
// of its own. Thus workers code the blocks at once. The size is part of the form, and a change to it changes every
// stream of the form
#define COMPRESSION_BYTES_BLOCK (1ULL << 21u)

    // The byte form of `count` bytes at `in`, in blocks of COMPRESSION_BYTES_BLOCK, into `out` of `capacity` bytes.
    // The lengths of the codes of the blocks but the last come first, as LEB128 numbers. Then the codes follow in
    // order. The workers of a ticket ring code the blocks at once. The answer is the bytes of the form, or ~0 with
    // the error set. `capacity` takes compression_bytes_bound(count) at least, or with 0 for `out` the form writes no
    // byte and the answer is the bytes of the form
    unsigned long long compression_bytes_encode(const unsigned char *in, unsigned long long count, unsigned char *out,
                                                unsigned long long capacity, EngineError *error);

    // the most bytes that the byte form of `count` bytes takes
    unsigned long long compression_bytes_bound(unsigned long long count);

    // The `count` bytes into `out` from the `length` bytes of their byte form, the blocks decoded at once. 1, or 0 with
    // the error set
    int compression_bytes_decode(const unsigned char *code, unsigned long long length, unsigned char *out,
                                 unsigned long long count, EngineError *error);

    // One input of the byte form that a caller codes beside its other work (compression_bytes_begun). `out` takes
    // compression_bytes_bound(count) bytes at least. The end puts the bytes of the form in `length`, as
    // compression_bytes_encode answers them
    typedef struct
    {
        const unsigned char *in;
        unsigned long long count;
        unsigned char *out;
        unsigned long long length;
    } CompressionBytesInput;

    // the state of the byte form of a set of inputs while its workers code
    typedef struct
    {
        void *state;
    } CompressionBytesPending;

    // The byte form of each of `count` inputs begun on the workers of a ticket ring. The caller runs its other work,
    // then calls compression_bytes_ended. The workers take no cell, and the caller may take and give back cells
    // meanwhile. `inputs` stays the caller's until the end. 1, or 0 with the error set and nothing pending
    int compression_bytes_begun(CompressionBytesInput *inputs, unsigned int count, CompressionBytesPending *pending,
                                EngineError *error);

    // The end of compression_bytes_begun: the wait for its workers, then the form of each input in its `out` and
    // `length`. Its cell goes back. 1, or 0 with the error set
    int compression_bytes_ended(CompressionBytesPending *pending, EngineError *error);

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

    // A code whose large floors wait in the slots of a device. The begin of the code codes the heads on the host and
    // fills a slot for each plane. The caller then runs the slots of many codes in one launch, and the end of each
    // code empties its slots. Its host cells are on the persistent tier, since they last from the begin to the
    // release across the temporary cells of other codes. The caller releases each pending code that began
    typedef struct
    {
        void *state;
    } CompressionPending;

    // The encode of the request up to its large floors, which wait in slots of `slots`. The answer is 0, or
    // COMPRESSION_ERROR with the error set. The answer is 1 where the code cannot wait in slots. That is, the pool of
    // the device lacks the room, the lattice has no large floor, or a head passes its room. The pending code then holds
    // nothing, and the caller codes the lattice with compression_context_encode. The caller may give its coefficients
    // back after the call
    long compression_context_encode_begun(const CompressionContextEncodeRequest *request,
                                          const CompressionFloorsSlots *slots, CompressionPending *pending);

    // The encode's end after the launch of its slots: the floors' bytes out, and the stream into the request's cells,
    // as compression_context_encode gives it. A floor past its room codes again on the host from the slot's values. 0,
    // or COMPRESSION_ERROR with the error set. The request's coefficients may be 0
    long compression_context_encode_ended(const CompressionContextEncodeRequest *request, CompressionPending *pending);

    // The decode of the request up to its large floors. The heads decode into the request's coefficients, which cross
    // into slots of `slots` with each floor's bytes. The answer is 0, or COMPRESSION_ERROR with the error set. The
    // answer is 1 where the pool of the device lacks the room or the lattice has no large floor. The pending code then
    // holds nothing, and the caller decodes the lattice with compression_context_decode. The caller may give its
    // coefficients back after the call
    long compression_context_decode_begun(const CompressionContextDecodeRequest *request,
                                          const CompressionFloorsSlots *slots, CompressionPending *pending);

    // The decode's end after the launch of its slots: every value into the request's coefficients. 0, or
    // COMPRESSION_ERROR with the error set
    long compression_context_decode_ended(const CompressionContextDecodeRequest *request, CompressionPending *pending);

    // The slots of the pending code into `slots` from `at`, at most `capacity` in all. The answer is the count after
    // them
    unsigned int compression_pending_slots(const CompressionPending *pending, void **slots, unsigned int at,
                                           unsigned int capacity);

    // the slots and the host cells of the pending code back, in any order. A pending code with no state does nothing
    void compression_pending_released(CompressionPending *pending);

    // The extent of one of the `planes` that lie along t, each a tower of its own. 0 where the planes do not split t
    // evenly
    int compression_plane_extent(const unsigned long long extent[4], unsigned int planes, unsigned long long plane[4]);

    // gives back the host cells of `cells`, and leaves them empty for a later encode
    void compression_cells_release(CompressionCells *cells);

#ifdef __cplusplus
}
#endif

#endif
