// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_data_test.c: the check of the data of a layer of tiles in the text of its file. The encode of base64 gives the
// texts of RFC 4648, and the decode gives their bytes again
#include "../../../../../../includes/codecs/base64/base64.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of the output of an encode in the check
#define ENCODE_BYTES 16u

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 8192u);
}

// Whether the bytes of the terminated `text` encode to the terminated `expected` into an output of its exact size.
// The decode must then give the bytes of `text`, and an output one byte smaller must be an error
static int encodes(const char *text, const char *expected)
{
    unsigned char out[ENCODE_BYTES] = {0u};
    unsigned char back[ENCODE_BYTES] = {0u};
    const unsigned int bytes = length_of(text);
    const unsigned int length = length_of(expected);
    // Explicit cast reads the text as its bytes
    const EngineBytesRequest encode = {
        .in = (const unsigned char *)text, .in_bytes = bytes, .out = out, .out_capacity = length};
    const EngineBytesRequest decode = {.in = out, .in_bytes = length, .out = back, .out_capacity = sizeof(back)};
    EngineBytesRequest small = encode;
    small.out_capacity = length - 1u;
    return (base64_encode_bound(bytes) == length) && (base64_encode(&encode) == (long long)length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = out, .other = expected, .bytes = length) == 0) &&
           (base64_decode(&decode) == (long long)bytes) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = back, .other = text, .bytes = bytes) == 0) &&
           (base64_encode(&small) == ENGINE_BYTES_ERROR);
}

static void encode_checked(void)
{
    cli_check(encodes("f", "Zg==") && encodes("fo", "Zm8=") && encodes("foo", "Zm9v") && encodes("foob", "Zm9vYg==") &&
                  encodes("foobar", "Zm9vYmFy"),
              "the encode of base64 gives the texts of RFC 4648 with their pads, and no text into too small an output");
    static const unsigned char high[3] = {0xfbu, 0xffu, 0xbfu};
    unsigned char out[4] = {0u};
    cli_check((base64_encode(&(EngineBytesRequest){
                   .in = high, .in_bytes = sizeof(high), .out = out, .out_capacity = sizeof(out)}) == 4) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = out, .other = "+/+/", .bytes = sizeof(out)) == 0),
              "the encode of base64 gives the digits + and / for high bytes");
    cli_check(
        (base64_encode_bound(0ULL) == 0ULL) && (base64_encode_bound(16ULL) == 24ULL) &&
            (base64_encode(&(EngineBytesRequest){.in = high, .in_bytes = 0ULL, .out = out, .out_capacity = 0ULL}) == 0),
        "no byte gives no byte of base64, and 16 bytes give 24");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    encode_checked();
    return cli_on_check();
}
