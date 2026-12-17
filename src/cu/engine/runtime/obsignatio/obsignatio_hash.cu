// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// obsignatio_hash.cu: the hash, the chunks and their kernel, and the walks of the levels and of a stream of bits. It
// uses no part of tessera, and so arto's device links it alone
#include "../../../../../includes/platform/platform_device.h"
#include "../../../../../includes/codecs/obsignatio/obsignatio_internal.h"

extern "C" long obsignatio_signum(const ObsignatioSignumRequest *request)
{
    return obsignatio_host_signum(request);
}
#if (defined(__CUDACC__))
__device__ void obsignatio_chunk_span(const unsigned char *bytes, unsigned long long messages,
                                      unsigned long long length, unsigned long long stride, unsigned long long chunks,
                                      ObsignatioKey key, unsigned int mode, unsigned int *chaining,
                                      unsigned char *signa, unsigned long long first, unsigned long long jump)
{
    for (unsigned long long index = first; index < (messages * chunks); index += jump)
    {
        const unsigned long long message = index / chunks;
        const unsigned long long chunk = index % chunks;
        const unsigned long long start = chunk << OBSIGNATIO_CHUNK_SHIFT;
        const unsigned long long remain = length - start;
        // the take is at max one chunk's 1024 bytes. It fits an unsigned int
        const unsigned int take = (remain < OBSIGNATIO_CHUNK_BYTES) ? (unsigned int)remain : OBSIGNATIO_CHUNK_BYTES;
        const ObsignatioSource source = {&bytes[message * stride], NULL, 0ULL, 0ULL, length};
        ObsignatioNode node;
        obsignatio_chunk(key.words, mode, &source, start, take, chunk, &node);
        if (chunks == 1ULL)
        {
            obsignatio_root(&node, &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
        }
        else
        {
            obsignatio_chaining(&node, &chaining[index * OBSIGNATIO_CHAINING_WORDS]);
        }
    }
}

PLATFORM_DEVICE_KERNEL(obsignatio_chunk_kernel, const unsigned char *bytes, unsigned long long messages,
                       unsigned long long length, unsigned long long stride, unsigned long long chunks,
                       ObsignatioKey key, unsigned int mode, unsigned int *chaining, unsigned char *signa)
#if defined(__CUDACC__)
{
    obsignatio_chunk_span(bytes, messages, length, stride, chunks, key, mode, chaining, signa,
                          ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x,
                          (unsigned long long)gridDim.x * blockDim.x);
}
#endif

__device__ void obsignatio_level_span(const unsigned int *from, unsigned long long messages, unsigned long long width,
                                      ObsignatioKey key, unsigned int mode, unsigned int *to, unsigned char *signa,
                                      unsigned long long first, unsigned long long jump)
{
    const unsigned long long half = (width + 1ULL) / 2ULL;
    for (unsigned long long index = first; index < (messages * half); index += jump)
    {
        const unsigned long long message = index / half;
        const unsigned long long pair = index % half;
        const unsigned int *const left = &from[((message * width) + (2ULL * pair)) * OBSIGNATIO_CHAINING_WORDS];
        unsigned int *const out = &to[index * OBSIGNATIO_CHAINING_WORDS];
        if (((2ULL * pair) + 1ULL) < width)
        {
            ObsignatioNode node;
            obsignatio_parent(key.words, mode, left, left + OBSIGNATIO_CHAINING_WORDS, &node);
            if (width == 2ULL)
            {
                obsignatio_root(&node, &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
            }
            else
            {
                obsignatio_chaining(&node, out);
            }
        }
        else
        {
            for (unsigned int word = 0u; word < OBSIGNATIO_CHAINING_WORDS; word += 1u)
            {
                out[word] = left[word];
            }
        }
    }
}

__device__ void obsignatio_bits_check_span(const unsigned long long *offsets, unsigned long long messages,
                                           unsigned long long bits, unsigned int *broken, unsigned long long first,
                                           unsigned long long jump)
{
    for (unsigned long long message = first; message < messages; message += jump)
    {
        const unsigned long long end = ((message + 1ULL) < messages) ? offsets[message + 1ULL] : bits;
        if ((offsets[message] > end) || (end > bits))
        {
            atomicOr(broken, 1u);
        }
    }
}

__device__ void obsignatio_bits_span(const unsigned int *limbs, const unsigned long long *offsets,
                                     unsigned long long messages, unsigned long long bits, ObsignatioKey key,
                                     unsigned int mode, unsigned char *signa, unsigned long long first,
                                     unsigned long long jump)
{
    for (unsigned long long message = first; message < messages; message += jump)
    {
        const unsigned long long end = ((message + 1ULL) < messages) ? offsets[message + 1ULL] : bits;
        const unsigned long long length = end - offsets[message];
        const ObsignatioSource source = {NULL, limbs, offsets[message], length,
                                         OBSIGNATIO_LENGTH_BYTES + ((length + 7ULL) / 8ULL)};
        obsignatio_digest(key.words, mode, &source, &signa[message * OBSIGNATIO_SIGNUM_BYTES], OBSIGNATIO_SIGNUM_BYTES);
    }
}
#endif
