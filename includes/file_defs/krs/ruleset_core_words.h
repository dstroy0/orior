// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ruleset_core_words.h: the reader's types, words and texts cut at their parameters (ruleset_core.h includes the parts
// in order)
#ifndef RULESET_CORE_WORDS_H
#define RULESET_CORE_WORDS_H

// The .krs reader after the file opens, word for word the reader of the host (target_parse.cu and target_rulesets.cu).
// It reads the lines of the file against the schema. They go into the written form of each bank, fixed register and
// form, and into the lines of each construct. It also finds the scratch that each form takes (ruleset_scratch).
//
// A string that the host stored is a span of the file or of the texts that the reader writes. A list is a span of one
// list that the reader appends to.
//
// The device runs it in one thread (codegen_reader.cu), because the reader reads each line against each line before
// it. The memory belongs to the caller, sized from the file (ruleset_core_capacities), and no read goes past it. Where
// the host had an error, the read ends with the reason, and the caller writes the reason of the host from it

#include "../../compute/transpiler/transpiler_machine_ir_types/transpiler_machine_ir_types_calls.h"
#include "../../compute/transpiler/transpiler_schema_forms/transpiler_schema_forms_calls.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// what one argument of a construct's line is, as PseudoOperandType gives it
#define RULESET_CORE_TEXT 0u
#define RULESET_CORE_PARAMETER 1u
#define RULESET_CORE_SCRATCH 2u

// How the file gave a form, stored in form_given. A ruleset gives each form of its schema in one of three ways, and
// each way is deliberate. A blank form cannot pass.
//
//   - form <name> <parameter>... = <text>   the language writes this, and the text is how.
//   - nop <name> <parameter>...             the language needs no instruction here, or has no such thing at all.
//   - err <name> <parameter>...             the operation is an error on this language.
//
// A nop writes nothing, and the lane goes on without it. An err writes nothing and breaks the lane. The writer refuses
// a program that needs one, and does not write it with a hole in it.
// A `form` with nothing after the equals is not a third way. It is a file that does not say which of these it is, and
// the read ends on it
#define RULESET_CORE_NOT_GIVEN 0u
#define RULESET_CORE_GIVEN 1u
#define RULESET_CORE_GIVEN_NOP 2u
#define RULESET_CORE_GIVEN_ERR 3u

// how a read ended: read, or the reason the host gave, by the line it was on where it was on one
enum RulesetCoreEnd
{
    RULESET_CORE_OK = 0,
    RULESET_CORE_NOT_KRS = 1,
    RULESET_CORE_NOT_ONE_WORD = 2,
    RULESET_CORE_BANK_WRONG = 3,
    RULESET_CORE_REGISTER_WRONG = 4,
    RULESET_CORE_FORM_WRONG = 5,
    RULESET_CORE_CONSTRUCT_WRONG = 6,
    RULESET_CORE_NO_TYPE = 7,
    RULESET_CORE_NO_LINES = 8,
    RULESET_CORE_LINE_FORM = 9,
    RULESET_CORE_SCRATCH_WORD = 10,
    RULESET_CORE_NO_END = 11,
    RULESET_CORE_BANK_MISSING = 12,
    RULESET_CORE_REGISTER_MISSING = 13,
    RULESET_CORE_UNNAMED = 15
};

// a string as the reader stores it: where its characters begin, and how many
struct RulesetCoreSpan
{
    unsigned int first;
    unsigned int length;
};

// the schema as the reader takes it: each name's characters in `characters`, and each form's count of parameters
struct RulesetCoreSchema
{
    const unsigned char *characters;
    const RulesetCoreSpan *forms;
    const unsigned int *form_parameters;
    unsigned int form_count;
    const RulesetCoreSpan *banks;
    unsigned int bank_count;
    const RulesetCoreSpan *fixed;
    unsigned int fixed_count;
};

// an InstrTemplate: its pieces, spans of the texts the reader wrote, and its placeholders, one fewer than its pieces
struct RulesetCoreTemplate
{
    unsigned int piece_first;
    unsigned int piece_count;
    unsigned int placeholder_first;
};

// a PseudoOperand, its text a span of the file
struct RulesetCoreArgument
{
    unsigned int type;
    unsigned int placeholder;
    unsigned int number;
    RulesetCoreSpan text;
};

// a PseudoLine, its arguments a span of the reader's arguments
struct RulesetCoreLine
{
    unsigned int form;
    unsigned int argument_first;
    unsigned int argument_count;
};

// a Pseudo: its lines, a span of the lines of the reader. The span holds the lines of one construct, because the reader
// reads one at a time
struct RulesetCoreConstruct
{
    unsigned int line_first;
    unsigned int line_count;
};

// a read: the schema and the file, the capacities that the caller sized, and what the reader writes. Then how it ended:
// the end and the line that it ended on. Then the bank, register or form that it names, and the word of the file that
// it names
struct RulesetCoreRead
{
    RulesetCoreSchema schema;
    const unsigned char *text;
    unsigned int text_length;
    unsigned int character_capacity;
    unsigned int piece_capacity;
    unsigned int word_capacity;
    unsigned char *characters;
    unsigned int character_count;
    RulesetCoreSpan *pieces;
    unsigned int piece_count;
    unsigned int *placeholders;
    unsigned int placeholder_count;
    RulesetCoreSpan *words;
    unsigned int word_count;
    RulesetCoreTemplate *banks;
    RulesetCoreSpan *fixed;
    RulesetCoreTemplate *forms;
    RulesetCoreConstruct *constructs;
    RulesetCoreLine *lines;
    unsigned int line_count;
    RulesetCoreArgument *arguments;
    unsigned int argument_count;
    unsigned char *bank_given;
    unsigned char *fixed_given;
    unsigned char *form_given;
    RulesetCoreSpan name;
    RulesetCoreSpan toolchain;
    RulesetCoreSpan header;
    RulesetCoreSpan shared;
    RulesetCoreSpan write_ports;
    RulesetCoreSpan scalars;
    RulesetCoreSpan part;
    unsigned int building;
    RulesetCoreSpan *building_parameters;
    unsigned int building_parameter_count;
    unsigned int end;
    unsigned int line;
    unsigned int at;
    RulesetCoreSpan word;
};

// the parameter a bank's written form takes, the register's number
#define RULESET_CORE_BANK_PARAMETER "n"

// a placeholder past this names fixed register `placeholder - RULESET_CORE_FIXED_PLACE` of the schema, until the read
// folds it into the register's text (ruleset_core_fixed_folded)
#define RULESET_CORE_FIXED_PLACE 0x40000000u

// a placeholder from this to RULESET_CORE_FIXED_PLACE names scratch register `number` of bank `bank`, which the write
// takes. The bank is in the bits from 16, and the number in the 16 below
#define RULESET_CORE_SCRATCH_PLACE 0x20000000u
#define RULESET_CORE_SCRATCH_PLACEHOLDER(bank_, number_) (RULESET_CORE_SCRATCH_PLACE + ((bank_) << 16u) + (number_))
#define RULESET_CORE_SCRATCH_BANK(placeholder_) (((placeholder_) - RULESET_CORE_SCRATCH_PLACE) >> 16u)
#define RULESET_CORE_SCRATCH_NUMBER(placeholder_) (((placeholder_) - RULESET_CORE_SCRATCH_PLACE) & 0xffffu)
#define RULESET_CORE_IS_SCRATCH(placeholder_)                                                                          \
    (((placeholder_) >= RULESET_CORE_SCRATCH_PLACE) && ((placeholder_) < RULESET_CORE_FIXED_PLACE))

// 1 where the `length` characters at `left` are the `other` characters at `right`: the same count, and each the same
CODEGEN_CORE int ruleset_core_equal(const unsigned char *left, unsigned int length, const unsigned char *right,
                                    unsigned int other)
{
    return (length == other) &&
           ((length == 0u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = length) == 0));
}

// 1 where the file's span `word` is the text `literal`
CODEGEN_CORE int ruleset_core_is(const RulesetCoreRead *read, RulesetCoreSpan word, const char *literal)
{
    // Explicit cast takes the length of a literal of the schema, which an unsigned int counts
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = literal, .cap = ~(embed_word)0);
    return ruleset_core_equal(&read->text[word.first], word.length, (const unsigned char *)literal, length);
}

// the place of `character` in the span `within` of the file from `from` on, or its length where it is not there. This
// is the first such place
CODEGEN_CORE unsigned int ruleset_core_find_character(const RulesetCoreRead *read, RulesetCoreSpan within,
                                                      unsigned char character, unsigned int from)
{
    if (from >= within.length)
    {
        return within.length;
    }
    // Explicit casts read the found byte as a place in the span, which an unsigned int counts
    const unsigned char *const start = &read->text[within.first + from];
    const void *const found =
        EMBED_CALL(memor.chr, MemoriaCfg, .src = start, .bytes = within.length - from, .val = character);
    return (found != EMBED_NULL) ? (from + (unsigned int)((const unsigned char *)found - start)) : within.length;
}

// the file's span `word` from `at`, `length` characters long, cut at the end of `word`
CODEGEN_CORE RulesetCoreSpan ruleset_core_part(RulesetCoreSpan word, unsigned int at, unsigned int length)
{
    const unsigned int part_length = (length < (word.length - at)) ? length : (word.length - at);
    const RulesetCoreSpan part = {word.first + at, part_length};
    return part;
}

// the place of the file's span `word` among `count` names of the schema, or `count` where it is none of them
CODEGEN_CORE unsigned int ruleset_core_find(const RulesetCoreRead *read, const RulesetCoreSpan *names,
                                            unsigned int count, RulesetCoreSpan word)
{
    unsigned int found = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found = ruleset_core_equal(&read->text[word.first], word.length, &read->schema.characters[names[at].first],
                                   names[at].length)
                    ? at
                    : found;
    }
    return found;
}

// the words of the file's span `head`, split at its spaces, into the reader's words; their count returned
CODEGEN_CORE unsigned int ruleset_core_words(RulesetCoreRead *read, RulesetCoreSpan head)
{
    read->word_count = 0u;
    unsigned int at = 0u;
    while (at < head.length)
    {
        const unsigned int end = ruleset_core_find_character(read, head, (unsigned char)' ', at);
        if (end > at)
        {
            const RulesetCoreSpan word = {head.first + at, end - at};
            read->words[read->word_count] = word;
            read->word_count += 1u;
        }
        at = end + 1u;
    }
    return read->word_count;
}

// a piece begun after the pieces written, empty
CODEGEN_CORE void ruleset_core_piece(RulesetCoreRead *read)
{
    const RulesetCoreSpan piece = {read->character_count, 0u};
    read->pieces[read->piece_count] = piece;
    read->piece_count += 1u;
}

// `character` written onto the last piece, which the characters written end with
CODEGEN_CORE void ruleset_core_character(RulesetCoreRead *read, unsigned char character)
{
    read->characters[read->character_count] = character;
    read->character_count += 1u;
    read->pieces[read->piece_count - 1u].length += 1u;
}

// the span `inner` of the file, read as a scratch register, `bank:digits`. The bank, one of the banks of the schema,
// goes by its place into `bank`. The number, five digits at max and below 65536, goes into `number`. 1 where it is
// one, else 0
CODEGEN_CORE int ruleset_core_scratch_word(const RulesetCoreRead *read, RulesetCoreSpan inner, unsigned int *bank,
                                           unsigned int *number)
{
    const unsigned int colon = ruleset_core_find_character(read, inner, (unsigned char)':', 0u);
    if ((colon == 0u) || (colon == inner.length) || ((inner.length - colon - 1u) == 0u) ||
        ((inner.length - colon - 1u) > 5u))
    {
        return 0;
    }
    *bank = read->schema.bank_count;
    for (unsigned int named = 0u; named < read->schema.bank_count; named += 1u)
    {
        *bank = ruleset_core_equal(&read->text[inner.first], colon,
                                   &read->schema.characters[read->schema.banks[named].first],
                                   read->schema.banks[named].length)
                    ? named
                    : *bank;
    }
    // every byte past the colon a digit, and the number they write. Explicit cast reads the bytes of the file as text
    const unsigned int digits = inner.length - colon - 1u;
    const int counted =
        (*bank != read->schema.bank_count) &&
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = (const char *)&read->text[inner.first + colon + 1u],
                    .cap = digits, .other = "0123456789") == digits);
    unsigned int value = 0u;
    for (unsigned int at = colon + 1u; counted && (at < inner.length); at += 1u)
    {
        value = (value * 10u) + (unsigned int)(read->text[inner.first + at] - '0');
    }
    *number = value;
    return counted && (value < 0x10000u);
}

// the span `text` of the file, cut at its parameters into `form`. The escapes \t, \n and \\ are a tab, the end of a
// line and a backslash. The text {p} is the argument of parameter p, where p is one of the `count` `parameters`. Each
// is a span of `parameter_characters`.
//
// With `fixed_places`, the text {r} is a fixed register r of the schema, with its placeholder marked past
// RULESET_CORE_FIXED_PLACE. The text {b:n} is scratch register n of bank b of the schema, which the write takes
// (RULESET_CORE_SCRATCH_PLACEHOLDER). 0 where a backslash begins no escape that the format knows
CODEGEN_CORE int ruleset_core_split(RulesetCoreRead *read, RulesetCoreSpan text,
                                    const unsigned char *parameter_characters, const RulesetCoreSpan *parameters,
                                    unsigned int count, int fixed_places, RulesetCoreTemplate *form)
{
    form->piece_first = read->piece_count;
    form->placeholder_first = read->placeholder_count;
    ruleset_core_piece(read);
    unsigned int at = 0u;
    while (at < text.length)
    {
        const unsigned char character = read->text[text.first + at];
        const unsigned char next = ((at + 1u) < text.length) ? read->text[text.first + at + 1u] : (unsigned char)'\0';
        const unsigned int close =
            (character == '{') ? ruleset_core_find_character(read, text, (unsigned char)'}', at + 1u) : text.length;
        unsigned int place = count;
        for (unsigned int parameter = 0u; (close != text.length) && (parameter < count); parameter += 1u)
        {
            place = ruleset_core_equal(&read->text[text.first + at + 1u], close - (at + 1u),
                                       &parameter_characters[parameters[parameter].first], parameters[parameter].length)
                        ? parameter
                        : place;
        }
        for (unsigned int fixed = 0u;
             fixed_places && (close != text.length) && (place == count) && (fixed < read->schema.fixed_count);
             fixed += 1u)
        {
            place = ruleset_core_equal(&read->text[text.first + at + 1u], close - (at + 1u),
                                       &read->schema.characters[read->schema.fixed[fixed].first],
                                       read->schema.fixed[fixed].length)
                        ? (RULESET_CORE_FIXED_PLACE + fixed)
                        : place;
        }
        unsigned int scratch_bank = 0u;
        unsigned int scratch_number = 0u;
        const RulesetCoreSpan inner = {text.first + at + 1u, close - (at + 1u)};
        if (fixed_places && (close != text.length) && (place == count) &&
            ruleset_core_scratch_word(read, inner, &scratch_bank, &scratch_number))
        {
            place = RULESET_CORE_SCRATCH_PLACEHOLDER(scratch_bank, scratch_number);
        }
        if ((character == '\\') && (next != 't') && (next != 'n') && (next != '\\'))
        {
            form->piece_count = read->piece_count - form->piece_first;
            return 0;
        }
        if (character == '\\')
        {
            ruleset_core_character(read, (next == 't') ? (unsigned char)'\t'
                                                       : ((next == 'n') ? (unsigned char)'\n' : (unsigned char)'\\'));
            at += 2u;
        }
        else if (place != count)
        {
            read->placeholders[read->placeholder_count] = place;
            read->placeholder_count += 1u;
            ruleset_core_piece(read);
            at = close + 1u;
        }
        else
        {
            ruleset_core_character(read, character);
            at += 1u;
        }
    }
    form->piece_count = read->piece_count - form->piece_first;
    return 1;
}

#endif
