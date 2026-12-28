// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_text.c: the walk over the lines and the words, each step a run that MMgr finds
#include "crystal_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"

#define TEXT_SPACE " \t\n\r\v\f"

static embed_word text_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

// how many bytes from `at` on are white space, and how many are not
static unsigned int text_space(const char *text, unsigned long long length)
{
    // Explicit cast of a run inside a line
    return (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = (embed_word)length,
                                    .other = TEXT_SPACE, .other_cap = EMBED_SIZEOF(TEXT_SPACE));
}

static unsigned int text_solid(const char *text, unsigned long long length)
{
    // Explicit cast of a run inside a line
    return (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = (embed_word)length,
                                    .other = TEXT_SPACE, .other_cap = EMBED_SIZEOF(TEXT_SPACE));
}

int crystal_line(const char *text, unsigned long long size, unsigned long long *at, CrystalText *line)
{
    if (*at >= size)
    {
        return 0;
    }
    const char *const start = &text[*at];
    const unsigned long long left = size - *at;
    const char *const end =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = start, .cap = (embed_word)left, .byte = '\n');
    // Explicit casts of a distance inside the text
    const unsigned int length = (end != EMBED_NULL) ? (unsigned int)(end - start) : (unsigned int)left;
    const unsigned int before = (length == 0u) ? 0u : text_space(start, length);
    const unsigned int after =
        (before == length) ? 0u
                           : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = start, .cap = length,
                                                      .other = TEXT_SPACE, .other_cap = EMBED_SIZEOF(TEXT_SPACE));
    *line = (CrystalText){.text = &start[before], .length = length - before - after};
    *at += (unsigned long long)length + 1ULL;
    return 1;
}

int crystal_word(const CrystalText *line, unsigned int *at, CrystalText *word)
{
    if (*at < line->length)
    {
        *at += text_space(&line->text[*at], line->length - *at);
    }
    if (*at >= line->length)
    {
        return 0;
    }
    *word = (CrystalText){.text = &line->text[*at], .length = text_solid(&line->text[*at], line->length - *at)};
    *at += word->length;
    return 1;
}

int crystal_word_after(const char *text, unsigned long long size, const char *name, CrystalText *word)
{
    const embed_word name_length = text_length(name);
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const char *const found =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &text[at], .cap = (embed_word)(size - at), .other = name,
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR);
        if (found == EMBED_NULL)
        {
            return 0;
        }
        // Explicit cast of a distance inside the text
        const unsigned long long after = (unsigned long long)(found - text) + name_length;
        const unsigned int space = (after < size) ? text_space(&text[after], size - after) : 0u;
        const unsigned long long start = after + space;
        if ((space != 0u) && (start < size))
        {
            *word = (CrystalText){.text = &text[start], .length = text_solid(&text[start], size - start)};
            return 1;
        }
        at = after;
    }
    return 0;
}

static int text_starts(const CrystalText *part, const char *wanted, embed_word length, embed_bool folded)
{
    return (part->length >= length) && (EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = part->text, .cap = length,
                                                   .other = wanted, .other_cap = length, .ci = folded) >= length);
}

int crystal_starts(const CrystalText *part, const char *wanted)
{
    return text_starts(part, wanted, text_length(wanted), EMBED_FALSE);
}

int crystal_same(const CrystalText *part, const char *wanted)
{
    const embed_word length = text_length(wanted);
    return (part->length == length) && text_starts(part, wanted, length, EMBED_FALSE);
}

int crystal_same_folded(const CrystalText *part, const char *wanted)
{
    const embed_word length = text_length(wanted);
    return (part->length == length) && text_starts(part, wanted, length, EMBED_TRUE);
}
