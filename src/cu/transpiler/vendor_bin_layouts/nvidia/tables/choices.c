// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// choices.c: the choices of a list of the REGISTERS part of the vendor's tables, read from the text of one line
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "read.h"

// the characters of a name of a choice with no quotes, which can hold a dot, `PF1.5`
#define TABLES_CHOICE_CHARACTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_."

// the bits that a value holds
#define TABLES_CHOICE_BITS 64u

static const char *tables_choices_past_spaces(const char *at)
{
    return at + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
}

// The number at `text` into `*value`: decimal, hexadecimal after `0x`, or binary after `0b` with a `_` between its
// bits, `0b00_0`. The return is the place past it. It is EMBED_NULL where `text` holds no number, or more bits than a
// value holds
static const char *tables_choices_number(const char *text, unsigned long long *value)
{
    if ((text[0] == '0') && (text[1] == 'b'))
    {
        const embed_word length = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + 2,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "01_");
        unsigned long long read = 0ULL;
        unsigned int bits = 0u;
        // each bit is a step of the value, the high bit first, and a `_` parts the bits
        for (embed_word at = 0u; at < length; at += 1u)
        {
            const char bit = text[2u + at];
            if (bit != '_')
            {
                read = (read << 1u) | (unsigned long long)(bit - '0');
                bits += 1u;
            }
        }
        if ((bits == 0u) || (bits > TABLES_CHOICE_BITS))
        {
            return EMBED_NULL;
        }
        *value = read;
        return text + 2u + length;
    }
    const char *end = EMBED_NULL;
    *value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = text, .end = &end, .base = 0);
    return (end == text) ? EMBED_NULL : end;
}

// The range at `text`, `(<first>..<last>)`, into `*first` and `*last`. The return is the place past its `)`. It is
// EMBED_NULL where `text` holds no range, or where `last` lies below `first`
static const char *tables_choices_range(const char *text, unsigned long long *first, unsigned long long *last)
{
    if (text[0] != '(')
    {
        return EMBED_NULL;
    }
    const char *at = tables_choices_number(text + 1, first);
    if ((at == EMBED_NULL) || (at[0] != '.') || (at[1] != '.'))
    {
        return EMBED_NULL;
    }
    at = tables_choices_number(at + 2, last);
    return ((at == EMBED_NULL) || (*at != ')') || (*last < *first)) ? EMBED_NULL : (at + 1);
}

// One choice of the list `open->list` with the value `value`. Its name is the `length` bytes at `name`, and `index` in
// decimal after them where `indexed` is 1. The call counts it into `set->choices`. Where `fill` is 1, it also writes
// it into `set->choice`. 1, or 0 where the name is empty or passes its bound
static int tables_choice_put(TablesSet *set, const TablesChoicesOpen *open, const char *name, embed_word length,
                             int indexed, unsigned long long index, unsigned long long value, int fill)
{
    TablesChoice choice;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &choice, .bytes = EMBED_SIZEOF(choice), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = choice.list, .src = open->list, .bytes = EMBED_SIZEOF(choice.list));
    VerbaLinea line = mmgr_line_over(choice.name, EMBED_SIZEOF(choice.name));
    (void)mmgr_line_put_n(&line, name, length);
    if (indexed)
    {
        mmgr_line_decimal(&line, index, 1u);
    }
    if (mmgr_line_finish(&line) == 0u)
    {
        return 0;
    }
    choice.value = value;
    if (fill)
    {
        set->choice[set->choices] = choice;
    }
    set->choices += 1u;
    return 1;
}

int tables_choices_given(TablesSet *set, const char *text, TablesChoicesOpen *open, int fill, int *more)
{
    const char *at = tables_choices_past_spaces(text);
    for (;;)
    {
        if ((*at == '\0') || (*at == ';'))
        {
            *more = (*at == '\0');
            return 1;
        }
        if (*at == ',')
        {
            at = tables_choices_past_spaces(at + 1);
            continue;
        }
        const char *name = at;
        embed_word length = 0u;
        const char *after = EMBED_NULL;
        if (*at == '"')
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
            if (close == EMBED_NULL)
            {
                return 0;
            }
            name = at + 1;
            // the quote that closes the name lies past the one that opens it
            length = (embed_word)(close - name);
            after = close + 1;
        }
        else
        {
            length = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = TABLES_CHOICE_CHARACTERS);
            if (length == 0u)
            {
                return 0;
            }
            after = at + length;
        }
        // `SR(0..255)` names a choice for each index of the range, `SR0` to `SR255`
        unsigned long long first = 0ULL;
        unsigned long long last = 0ULL;
        const int indexed = (*after == '(');
        after = indexed ? tables_choices_range(after, &first, &last) : after;
        if (after == EMBED_NULL)
        {
            return 0;
        }
        // a star before the equals sign marks nothing that the reader keeps
        after = tables_choices_past_spaces(after);
        after = tables_choices_past_spaces(after + ((*after == '*') ? 1 : 0));
        // a choice with no value takes the value after the choice before it, and the first choice takes 0
        unsigned long long value = open->next;
        if (*after == '=')
        {
            const char *const given = tables_choices_past_spaces(after + 1);
            unsigned long long least = 0ULL;
            unsigned long long most = 0ULL;
            // `=(24..27)` gives a value to each index of the range, and so it needs a range of the same count
            const int ranged = (*given == '(');
            after = ranged ? tables_choices_range(given, &least, &most) : tables_choices_number(given, &least);
            if ((after == EMBED_NULL) || (ranged && (!indexed || ((most - least) != (last - first)))))
            {
                return 0;
            }
            value = least;
        }
        const unsigned long long count = indexed ? ((last - first) + 1ULL) : 1ULL;
        for (unsigned long long each = 0ULL; each < count; each += 1ULL)
        {
            if (!tables_choice_put(set, open, name, length, indexed, first + each, value + each, fill))
            {
                return 0;
            }
        }
        open->next = value + count;
        at = tables_choices_past_spaces(after);
        if ((*at != ',') && (*at != ';') && (*at != '\0'))
        {
            return 0;
        }
    }
}
