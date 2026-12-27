// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef TESSERA_TEXT_H
#define TESSERA_TEXT_H

#include "tessera.h"
#include "verba_scribo/verba_linea.h"

#ifdef __cplusplus
extern "C"
{
#endif

    int tessera_text_staged(VerbaLinea *line, const char *text);

    // Writes `count` bytes as two lower-case hex digits each, the first byte first.
    void tessera_bytes_hex(VerbaLinea *line, const unsigned char *bytes, unsigned int count);

    // Gives the count of lower-case hex digits at the start of `text`, `cap` at most.
    embed_word tessera_hex_span(const char *text, embed_word cap);

    // Gives the value of the first `digits` hex digits of `text`. The count is 16 at most, and the caller checks the
    // digits with tessera_hex_span first.
    unsigned long long tessera_hex_value(const char *text, unsigned int digits);

    // Reads `count` bytes from two lower-case hex digits each into `bytes`. It gives 1, or 0 and writes nothing where
    // the text has fewer digits.
    int tessera_hex_bytes(const char *text, unsigned char *bytes, unsigned int count);

#ifdef __cplusplus
}
#endif

#endif
