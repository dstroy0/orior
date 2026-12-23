// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_yaml_internal.h: the scans that the sources of Unity share. Those are the read of a text (unity_yaml.c), the
// values of its scalars (unity_yaml_scalar.c) and the read of a texture (unity_texture.c). They alone include this
#ifndef REDDO2D_UNITY_YAML_INTERNAL_H
#define REDDO2D_UNITY_YAML_INTERNAL_H
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"
#include "unity_yaml.h"

// the count of the byte `byte` in the `length` bytes at `text`, each found by a jump to it
unsigned int yaml_bytes_counted(const char *text, unsigned int length, char byte);
// The word `word` as a whole number of 64 bits with a sign into `value`. The answer is REDDO2D_READ or REDDO2D_NUMBER
unsigned int yaml_whole_read(StatementWord word, embed_i64 *value);

// the bytes from `at` to `end` of `text` that `set` holds
EMBED_INLINE unsigned int yaml_spanned(const char *text, unsigned int at, unsigned int end, const char *set)
{
    // a span lies inside the text
    return (at < end)
               ? (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = end - at, .other = set)
               : 0u;
}

// whether the terminated `front` of `front_length` bytes begins the bytes from `at` to `end` of `text`
EMBED_INLINE int yaml_begins(const char *text, unsigned int at, unsigned int end, const char *front,
                             unsigned int front_length)
{
    return ((end - at) >= front_length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + at, .other = front, .bytes = front_length) == 0);
}

#endif
