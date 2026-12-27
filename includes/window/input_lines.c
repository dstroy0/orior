// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// input_lines.c: the read and the write of the inputs of input_lines.h
#include "input_lines.h"
#include "../text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

void input_line_put(const InputLineCfg *args)
{
    VerbaLinea *const line = args->put;
    mmgr_line_put(line, (args->type == INPUT_LINE_TEXT) ? "text " : "key ");
    // the bytes up to each backslash and each line break go whole, and then the two bytes that write it
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        const unsigned long long plain =
            EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text + at, .at = 0ULL,
                       .size = args->size - at, .set = "\\\n");
        (void)mmgr_line_put_n(line, args->text + at, plain);
        at += plain;
        if (at < args->size)
        {
            mmgr_line_put(line, (args->text[at] == '\n') ? "\\n" : "\\\\");
            at += 1ULL;
        }
    }
    mmgr_line_ch(line, '\n');
}

// `size` bytes of the line `text` into `out`, with each backslash gone and the byte that it wrote in place. The bytes
// that the call wrote. `out` has a byte for each byte of the line, and one more
static unsigned long long line_bytes_read(const char *text, unsigned long long size, char *out)
{
    unsigned long long length = 0ULL;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long plain = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                    .text = text + at, .at = 0ULL, .size = size - at, .set = "\\");
        memor.cpy(&(MemoriaCfg){.dst = out + length, .src = text + at, .bytes = plain});
        length += plain;
        at += plain;
        if (at < size)
        {
            // a backslash at the end of the line stands for itself
            const char byte = (at + 1ULL < size) ? text[at + 1ULL] : '\\';
            out[length] = (byte == 'n') ? '\n' : byte;
            length += 1ULL;
            at += 2ULL;
        }
    }
    out[length] = '\0';
    return length;
}

unsigned long long input_line_read(const InputLineCfg *args)
{
    const unsigned long long length = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text,
                                                 .at = 0ULL, .size = args->size, .set = "\n");
    const int typed = cellul.starts(&(CatenaFinitaCfg){.src = args->text, .other = "text ", .cap = length});
    const int keyed = cellul.starts(&(CatenaFinitaCfg){.src = args->text, .other = "key ", .cap = length});
    const unsigned long long before = typed ? (EMBED_SIZEOF("text ") - 1u) : (EMBED_SIZEOF("key ") - 1u);
    *args->line = (InputLine){INPUT_LINE_NONE, 0ULL};
    if ((typed || keyed) && ((length - before) < args->capacity))
    {
        args->line->type = typed ? INPUT_LINE_TEXT : INPUT_LINE_KEY;
        args->line->length = line_bytes_read(args->text + before, length - before, args->out);
    }
    return length + 1ULL;
}
