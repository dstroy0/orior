// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef LJPEG_H
#define LJPEG_H

#include "../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // Decodes one lossless JPEG image (ITU-T T.81 Annex H, Huffman coding, SOF3) from SOI to EOI. The samples come
    // out row by row, the components of a sample side by side in frame order. A sample of 8 bits or fewer takes one
    // byte, a wider one two bytes, low byte first. Returns the bytes written, or ENGINE_BYTES_ERROR
    long long ljpeg_decode(const EngineBytesRequest *request);

    // the deviations from T.81 that a container's own specification defines for its writers
    typedef struct
    {
        // the extra bits after difference category 16: 0 under T.81 (Table H.2). 16 where a DNG file's DNGVersion
        // is under 1.1.0.0: the DNG specification (1.7.1.0, Compatibility Issue 2) says those writers stored that
        // difference like any other
        unsigned int category_16_bits;
    } LjpegRules;

    // ljpeg_decode under the container's rules, and on ENGINE_BYTES_ERROR the reason in words, so that a reader can
    // say why a chunk failed
    long long ljpeg_decode_rules(const EngineBytesRequest *request, const LjpegRules *rules, const char **reason);

    // The recipe of a stream (`in`) that ljpeg_decode_rules read into `samples`, written to `out`. It holds the
    // bytes outside the entropy-coded segments as they are, and each segment's bytes. It also holds each code that
    // differs from the code that a T.81 encoder writes. From the samples and the recipe, ljpeg_replay gives the stream
    // again, byte for byte. A container keeps the recipe and lets its bridge give the stream back. Returns the
    // recipe's bytes, or ENGINE_BYTES_ERROR
    long long ljpeg_record(const EngineBytesRequest *request, const unsigned char *samples,
                           unsigned long long samples_bytes, const LjpegRules *rules, const char **reason);

    // The stream that ljpeg_record took the recipe (`in`) from, written to `out` from the samples. Returns its bytes,
    // or ENGINE_BYTES_ERROR. A recipe or samples changed since the record give another stream, and thus the caller
    // checks the stream against the CRC that its container recorded
    long long ljpeg_replay(const EngineBytesRequest *request, const unsigned char *samples,
                           unsigned long long samples_bytes, const char **reason);

#ifdef __cplusplus
}
#endif

#endif
