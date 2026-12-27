// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tokens.c: the tokens of an instruction's text. They are spaces, a token taken, digits, and the high half. Also an
// operand's type and the operand taken, an instruction read, and two forms the same.
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "sass_machine_internal.h"

static int sass_is_space(char character)
{
    return (character == ' ') || (character == '\t');
}

// `length` characters of `text` copied into `token`, with the spaces at either end cut and the whole limited below
// SASS_MACHINE_TOKEN characters
static void sass_token_take(char *token, const char *text, embed_word length)
{
    const embed_word lead = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = SASS_SPACES);
    text += lead;
    length -= lead;
    while ((length != 0u) && sass_is_space(text[length - 1u]))
    {
        length -= 1u;
    }
    const embed_word copied = (length < (SASS_MACHINE_TOKEN - 1u)) ? length : (SASS_MACHINE_TOKEN - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = token, .src = text, .bytes = copied);
    token[copied] = '\0';
}

// 1 where every character of `text` from `at` is a digit, and there is one
static int sass_all_digits(const char *text, embed_word at)
{
    const embed_word first = at;
    // Explicit cast reads the byte as its code point
    while (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]))
    {
        at += 1u;
    }
    return (at != first) && (text[at] == '\0');
}

// 1 where `text` ends in the .hi that a ruleset writes for the second register of a 64-bit pair. A ruleset names a
// register by its number alone, and the pair that starts at R14 has no other way to name R15 (sass.krs)
int sass_high_half(const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (length > 3u) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text + length - 3u,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".hi", .ci = EMBED_FALSE));
}

// what type of thing `text` is, with any mark already cut off it
static unsigned int sass_operand_type(const char *text)
{
    if (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ') !=
        EMBED_NULL)
    {
        return SASS_OPERAND_UNKNOWN;
    }
    // the second register of a pair is a register, and takes the class of the one that its name comes from
    if (sass_high_half(text))
    {
        char stem[SASS_MACHINE_TOKEN];
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR) - 3u;
        const embed_word copied = (length < (SASS_MACHINE_TOKEN - 1u)) ? length : (SASS_MACHINE_TOKEN - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stem, .src = text, .bytes = copied);
        stem[copied] = '\0';
        return sass_operand_type(stem);
    }
    if ((text[0] == 'R') && ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "RZ", .ci = EMBED_FALSE)) ||
                             sass_all_digits(text, 1u)))
    {
        return SASS_OPERAND_REGISTER;
    }
    if ((text[0] == 'P') && ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "PT", .ci = EMBED_FALSE)) ||
                             sass_all_digits(text, 1u)))
    {
        return SASS_OPERAND_PREDICATE;
    }
    // URZ is to the uniform registers what RZ is to the numbered ones, and reads the same way
    if ((text[0] == 'U') && (text[1] == 'R') &&
        ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "URZ",
                     .ci = EMBED_FALSE)) ||
         sass_all_digits(text, 2u)))
    {
        return SASS_OPERAND_UNIFORM;
    }
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "SR_",
                   .ci = EMBED_FALSE))
    {
        return SASS_OPERAND_SYSTEM;
    }
    if ((text[0] == 'c') && (text[1] == '['))
    {
        return SASS_OPERAND_CONSTANT;
    }
    // an address, and an address that names the uniform register that its memory descriptor comes from. It is
    // `desc[URn]` where bit 101 of the instruction is on, as the disassembler prints it. It is `term[URn]` where that
    // bit is clear and the field still holds the register
    if ((text[0] == '[') ||
        (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "desc[",
                    .ci = EMBED_FALSE)) ||
        (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "term[",
                    .ci = EMBED_FALSE)))
    {
        return SASS_OPERAND_ADDRESS;
    }
    if (text[0] == '`')
    {
        return SASS_OPERAND_LABEL;
    }
    if ((text[0] == '0') && (text[1] == 'x'))
    {
        return SASS_OPERAND_IMMEDIATE;
    }
    // a number, with its sign where it carries one. A listing prints these in hex, and a ruleset writes them in
    // decimal. A negative decimal is a number, the same as a negative hex. A read of the digits from index 0 would
    // put the sign among them, and leave -1 as nothing that the reader knows
    if (((text[0] == '-') && (text[1] == '0') && (text[2] == 'x')) || sass_all_digits(text, 0u) ||
        ((text[0] == '-') && sass_all_digits(text, 1u)))
    {
        return SASS_OPERAND_IMMEDIATE;
    }
    return SASS_OPERAND_UNKNOWN;
}

// the operand at `place` of `parts` taken from `text`: its mark cut off the front, .reuse off the end, and its type
// read. A minus before a number is the number's sign and no mark
static void sass_operand_take(SassInstructionParts *parts, unsigned int place, const char *text, embed_word length)
{
    char token[SASS_MACHINE_TOKEN];
    sass_token_take(token, text, length);
    const embed_word token_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = token, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((token_length > 6u) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = token + token_length - 6u,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".reuse", .ci = EMBED_FALSE)))
    {
        token[token_length - 6u] = '\0';
    }
    unsigned int mark = (token[0] == '-')   ? SASS_MARK_NEGATE
                        : (token[0] == '~') ? SASS_MARK_INVERT
                        : (token[0] == '!') ? SASS_MARK_NOT
                                            : SASS_MARK_NONE;
    const unsigned int marked = sass_operand_type(token + ((mark == SASS_MARK_NONE) ? 0u : 1u));
    // a minus before a number is the number's own sign, and the operand retains it
    mark = ((mark == SASS_MARK_NEGATE) && (marked == SASS_OPERAND_IMMEDIATE)) ? SASS_MARK_NONE : mark;
    parts->mark[place] = mark;
    parts->type[place] = (mark == SASS_MARK_NONE) ? sass_operand_type(token) : marked;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = parts->operand[place], .src = token + ((mark == SASS_MARK_NONE) ? 0u : 1u),
               .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = token + ((mark == SASS_MARK_NONE) ? 0u : 1u),
                                   .cap = PLATFORM_TEXT_TO_TERMINATOR) +
                        1u);
}

void sass_instruction_read(const char *text, SassInstructionParts *parts)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = parts, .bytes = EMBED_SIZEOF(*parts), .val = 0);
    text +=
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = SASS_SPACES);
    if (*text == '@')
    {
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = SASS_SPACES);
        sass_token_take(parts->guard, text, length);
        text += length;
        text += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = SASS_SPACES);
    }
    const embed_word operation_length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text,
                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = SASS_SPACES);
    sass_token_take(parts->operation, text, operation_length);
    text += operation_length;
    // the operands, split at each comma outside brackets
    int depth = 0;
    const char *start = text;
    for (const char *walk = text;; walk += 1)
    {
        const char character = *walk;
        depth += ((character == '[') || (character == '(')) ? 1 : 0;
        depth -= ((character == ']') || (character == ')')) ? 1 : 0;
        if ((character == '\0') || ((character == ',') && (depth == 0)))
        {
            const embed_word length = (embed_word)(walk - start);
            if ((parts->operands < SASS_MACHINE_OPERANDS) &&
                (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = start, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = SASS_SPACES) < length))
            {
                sass_operand_take(parts, parts->operands, start, length);
                parts->operands += 1u;
            }
            start = walk + 1;
        }
        if (character == '\0')
        {
            break;
        }
    }
}

// 1 where the two hold the same operation, and the same type and mark at every operand. They must also hold the same
// text at every operand that the assembler cannot turn into a number. A system register has a name and no count. Two
// instructions that name different ones are two forms, each with the encoding that the probe saw it with
int sass_form_same(const SassForm *form, const SassInstructionParts *parts)
{
    int same = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = form->operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = parts->operation, .ci = EMBED_FALSE)) &&
               (form->operands == parts->operands);
    int by_text = 0;
    for (unsigned int place = 0u; same && (place < form->operands); place += 1u)
    {
        same = (form->type[place] == parts->type[place]) && (form->mark[place] == parts->mark[place]);
        by_text = by_text || (form->type[place] == SASS_OPERAND_SYSTEM) || (form->type[place] == SASS_OPERAND_UNKNOWN);
    }
    if (same && by_text)
    {
        SassInstructionParts seen;
        sass_instruction_read(form->text, &seen);
        for (unsigned int place = 0u; same && (place < form->operands); place += 1u)
        {
            same = ((form->type[place] != SASS_OPERAND_SYSTEM) && (form->type[place] != SASS_OPERAND_UNKNOWN)) ||
                   (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = seen.operand[place],
                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = parts->operand[place], .ci = EMBED_FALSE));
        }
    }
    return same;
}
