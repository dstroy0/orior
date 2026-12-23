// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// base64.c: the decode and the encode of base64. A table of the decode gives the digit of each byte. It has a code for
// a blank, for the pad, and for a byte that base64 does not hold. Each byte is a step of the decode, and the bits of
// the digits make the bytes. Each group of three bytes is a step of the encode, and it gives four digits
#include "base64.h"

// the codes of the table that are not digits: a blank, the pad `=`, and a byte that base64 does not hold
#define BASE64_BLANK 0xfeu
#define BASE64_PAD 0xfdu
#define BASE64_BAD 0xffu

// the digit of each byte of base64, or the code of a byte that is not a digit
static const unsigned char s_base64[256] = {
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xfeu, 0xfeu, 0xffu, 0xfeu, 0xfeu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xfeu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0x3eu, 0xffu, 0xffu, 0xffu, 0x3fu,
    0x34u, 0x35u, 0x36u, 0x37u, 0x38u, 0x39u, 0x3au, 0x3bu, 0x3cu, 0x3du, 0xffu, 0xffu, 0xffu, 0xfdu, 0xffu, 0xffu,
    0xffu, 0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u, 0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu,
    0x0fu, 0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x18u, 0x19u, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu, 0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x28u,
    0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu, 0x30u, 0x31u, 0x32u, 0x33u, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
};

// the byte of each digit of base64, for the encode
static const char s_digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

unsigned long long base64_decode_bound(unsigned long long in_bytes)
{
    return ((in_bytes / 4ULL) * 3ULL) + 3ULL;
}

long long base64_decode(const EngineBytesRequest *request)
{
    unsigned int bits = 0u;
    unsigned int waiting = 0u;
    unsigned int ended = 0u;
    unsigned long long made = 0ULL;
    for (unsigned long long at = 0ULL; at < request->in_bytes; at += 1ULL)
    {
        const unsigned int code = s_base64[request->in[at]];
        ended = (code == BASE64_PAD) ? 1u : ended;
        if ((code == BASE64_BAD) || ((ended == 1u) && (code < 64u)))
        {
            return ENGINE_BYTES_ERROR;
        }
        if (code >= 64u)
        {
            continue;
        }
        // the bits that wait for a byte are 13 at most
        bits = ((bits << 6u) | code) & 0x3fffu;
        waiting += 6u;
        if (waiting >= 8u)
        {
            if (made == request->out_capacity)
            {
                return ENGINE_BYTES_ERROR;
            }
            waiting -= 8u;
            // Explicit cast keeps the low 8 bits, which the mask holds
            request->out[made] = (unsigned char)((bits >> waiting) & 0xffu);
            made += 1ULL;
        }
    }
    // a count of a cell is far below the top of a long long
    return (long long)made;
}

unsigned long long base64_encode_bound(unsigned long long in_bytes)
{
    return ((in_bytes + 2ULL) / 3ULL) * 4ULL;
}

long long base64_encode(const EngineBytesRequest *request)
{
    const unsigned long long made = base64_encode_bound(request->in_bytes);
    if (made > request->out_capacity)
    {
        return ENGINE_BYTES_ERROR;
    }
    unsigned char *out = request->out;
    for (unsigned long long at = 0ULL; at < request->in_bytes; at += 3ULL)
    {
        const unsigned long long left = request->in_bytes - at;
        const unsigned int second = (left > 1ULL) ? request->in[at + 1ULL] : 0u;
        const unsigned int third = (left > 2ULL) ? request->in[at + 2ULL] : 0u;
        const unsigned int bits = ((unsigned int)request->in[at] << 16u) | (second << 8u) | third;
        // Explicit casts put the digits of the table, which are ASCII, as bytes
        out[0] = (unsigned char)s_digits[(bits >> 18u) & 63u];
        out[1] = (unsigned char)s_digits[(bits >> 12u) & 63u];
        out[2] = (left > 1ULL) ? (unsigned char)s_digits[(bits >> 6u) & 63u] : (unsigned char)'=';
        out[3] = (left > 2ULL) ? (unsigned char)s_digits[bits & 63u] : (unsigned char)'=';
        out += 4;
    }
    // a count of a cell is far below the top of a long long
    return (long long)made;
}
