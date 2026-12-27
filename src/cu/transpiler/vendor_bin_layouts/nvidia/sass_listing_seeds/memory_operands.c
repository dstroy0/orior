// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// memory_operands.c: the memory operand of an instruction, read off the text of the compiler's listing. Also the runs
// of bits that a memory class holds its operands in, learned over its instructions (sass_listing_seeds_internal.h)
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "sass_listing_seeds_internal.h"

// the values of an instruction's text that a run of its class can hold. They are its address and its offset. From
// SEED_VALUE_REGISTER on, they are its register operands in the order of the text
#define SEED_VALUE_ADDRESS 0u
#define SEED_VALUE_OFFSET 1u
#define SEED_VALUE_REGISTER 2u
// the bits of the two words of an instruction
#define SEED_WORD_BITS 128u
// the largest offset that the reader keeps, so that its negative and its bit count fit a long long
#define SEED_OFFSET_MAX (1ULL << 62u)

// The register at `text`: `R<n>` or `RZ`. The return is 1 with its number in `*number` and `*after` past it. It is 0
// where the text is neither, or its number passes SEED_REGISTER_ZERO
static int seed_register_read(const char *text, unsigned int *number, const char **after)
{
    if (text[0] != 'R')
    {
        return 0;
    }
    if (text[1] == 'Z')
    {
        *number = SEED_REGISTER_ZERO;
        *after = &text[2];
        return 1;
    }
    // Explicit cast reads the byte as its code point
    if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[1]))
    {
        return 0;
    }
    const unsigned long long read = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &text[1], .end = after);
    if (read > SEED_REGISTER_ZERO)
    {
        return 0;
    }
    // the number is at max SEED_REGISTER_ZERO, which an unsigned int holds
    *number = (unsigned int)read;
    return 1;
}

// The bracket at `text`: `[R<n>]` or `[RZ]`. It can have `.64` after the register, and `+0x<hex>` or `+-0x<hex>`
// before the `]` (kernel_read.c's msq_address_read). The return is 1 with the register and the offset in `operands`,
// and `*after` past the `]`. It is 0 for any other form
static int seed_bracket_read(const char *text, SeedOperands *operands, const char **after)
{
    const char *at = EMBED_NULL;
    if ((text[0] != '[') || !seed_register_read(&text[1], &operands->address, &at))
    {
        return 0;
    }
    at += EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".64",
                     .ci = EMBED_FALSE)
              ? 3
              : 0;
    operands->offset = 0LL;
    if (at[0] == '+')
    {
        const int negative = (at[1] == '-');
        const char *const hex = at + 1 + negative;
        if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = hex, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0x",
                        .ci = EMBED_FALSE))
        {
            return 0;
        }
        const char *end = EMBED_NULL;
        const unsigned long long read =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = hex + 2, .end = &end, .base = 16u);
        if ((end == hex + 2) || (read > SEED_OFFSET_MAX))
        {
            return 0;
        }
        // the offset is at max SEED_OFFSET_MAX, which a long long holds with its sign
        operands->offset = negative ? -(long long)read : (long long)read;
        at = end;
    }
    if (at[0] != ']')
    {
        return 0;
    }
    *after = at + 1;
    return 1;
}

// 1 where only spaces lie between `text` and the comma, the `;` or the end that closes its operand
static int seed_operand_ended(const char *text)
{
    const embed_word spaces =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    return (text[spaces] == ',') || (text[spaces] == ';') || (text[spaces] == '\0');
}

// The place of the operation of the instruction text `text`, past its spaces and its guard. Its count of bytes goes
// into `*length`
static embed_word seed_operation_at(const char *text, embed_word *length)
{
    embed_word at =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
    // a guard, `@P0` or `@!P0`, is no operand
    if (text[at] == '@')
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = " \t");
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = " \t");
    }
    *length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = " \t;");
    return at;
}

int seed_operation_read(const char *text, char *operation)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = operation, .bytes = SEED_OPERATION, .val = 0);
    embed_word length = 0u;
    const embed_word at = seed_operation_at(text, &length);
    if ((length == 0u) || (length >= SEED_OPERATION))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = operation, .src = &text[at], .bytes = length);
    return 1;
}

int seed_operands_read(const char *text, SeedOperands *operands)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = operands, .bytes = EMBED_SIZEOF(*operands), .val = 0);
    embed_word operation = 0u;
    embed_word at = seed_operation_at(text, &operation);
    const int load = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = &text[at], .cap = operation, .other = "LD",
                                .ci = EMBED_FALSE);
    const int store = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = &text[at], .cap = operation, .other = "ST",
                                 .ci = EMBED_FALSE);
    if (!load && !store)
    {
        return 0;
    }
    at += operation;
    int addressed = 0;
    int read = 1;
    // each operand, past the comma and the spaces before it
    while (read)
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = " \t,");
        if ((text[at] == '\0') || (text[at] == ';'))
        {
            break;
        }
        const char *after = EMBED_NULL;
        unsigned int number = 0u;
        if (text[at] == '[')
        {
            // a second bracket is a form that the reader does not read
            read = !addressed && seed_bracket_read(&text[at], operands, &after) && seed_operand_ended(after);
            addressed = 1;
        }
        else if (text[at] == 'R')
        {
            read = seed_register_read(&text[at], &number, &after) && seed_operand_ended(after) &&
                   (operands->register_count < SEED_OPERANDS);
            if (read)
            {
                operands->registers[operands->register_count] = number;
                operands->register_count += 1u;
            }
        }
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = ",;");
    }
    if (!read || !addressed)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = operands, .bytes = EMBED_SIZEOF(*operands), .val = 0);
        return 0;
    }
    operands->access = load ? 'L' : 'S';
    return 1;
}

// the bits `first` to `last` of the instruction `low` and `high` make (khw_machine_write.c's khw_run_read)
static unsigned long long seed_run_read(unsigned long long low, unsigned long long high, unsigned int first,
                                        unsigned int last)
{
    unsigned long long value = 0ULL;
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        const unsigned long long word = (bit < 64u) ? low : high;
        value |= ((word >> (bit % 64u)) & 1ULL) << (bit - first);
    }
    return value;
}

// The value of `operands` that `which` names, into `*value`. The return is 1, or 0 where the reader gave no operand or
// the text names no such register operand
static int seed_value(const SeedOperands *operands, unsigned int which, long long *value)
{
    if (operands->access == '\0')
    {
        return 0;
    }
    if (which == SEED_VALUE_ADDRESS)
    {
        *value = (long long)operands->address;
        return 1;
    }
    if (which == SEED_VALUE_OFFSET)
    {
        *value = operands->offset;
        return 1;
    }
    const unsigned int place = which - SEED_VALUE_REGISTER;
    if (place >= operands->register_count)
    {
        return 0;
    }
    *value = (long long)operands->registers[place];
    return 1;
}

// 1 where each of the `count` instructions at `seed` that names the value `which` holds it in the `bits` bits from
// `first`
static int seed_run_holds(const Seed *seed, unsigned int count, unsigned int which, unsigned int first,
                          unsigned int bits)
{
    const unsigned long long field_mask = (bits == 64u) ? ~0ULL : ((1ULL << bits) - 1ULL);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        long long value = 0LL;
        // Explicit cast keeps the two's complement bits of a negative offset
        if (seed_value(&seed[at].operands, which, &value) &&
            (seed_run_read(seed[at].low, seed[at].high, first, first + bits - 1u) !=
             ((unsigned long long)value & field_mask)))
        {
            return 0;
        }
    }
    return 1;
}

// The run that holds the value `which` in the `count` instructions at `seed`. Its count of bits is the count that the
// largest value needs, and one more for a sign where a value is negative. Its first bit is the single place in the two
// words where every instruction that names the value holds it. An offset run then grows while every instruction holds
// the sign of its offset in the next bit. A run of no bits is a value that no instruction names but 0, or one that no
// place or two places hold
static SeedRun seed_run_found(const Seed *seed, unsigned int count, unsigned int which)
{
    SeedRun run = {0u, 0u};
    unsigned long long largest = 0ULL;
    int negative = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        long long value = 0LL;
        if (seed_value(&seed[at].operands, which, &value))
        {
            // Explicit cast reads the size of the value, which SEED_OFFSET_MAX bounds
            const unsigned long long size = (value < 0LL) ? (unsigned long long)(-value) : (unsigned long long)value;
            largest = (size > largest) ? size : largest;
            negative = negative || (value < 0LL);
        }
    }
    unsigned int bits = negative ? 1u : 0u;
    // each bit of the largest value is a step of its count
    for (unsigned long long rest = largest; rest != 0ULL; rest >>= 1u)
    {
        bits += 1u;
    }
    if (largest == 0ULL)
    {
        return run;
    }
    unsigned int found = 0u;
    unsigned int first = 0u;
    for (unsigned int place = 0u; ((place + bits) <= SEED_WORD_BITS) && (found < 2u); place += 1u)
    {
        if (seed_run_holds(seed, count, which, place, bits))
        {
            found += 1u;
            first = place;
        }
    }
    if (found != 1u)
    {
        return run;
    }
    // the field of a negative offset ends where its sign does
    while ((which == SEED_VALUE_OFFSET) && ((first + bits) < SEED_WORD_BITS) && (bits < 64u))
    {
        int signed_on = 1;
        for (unsigned int at = 0u; signed_on && (at < count); at += 1u)
        {
            long long value = 0LL;
            signed_on = !seed_value(&seed[at].operands, which, &value) ||
                        (seed_run_read(seed[at].low, seed[at].high, first + bits, first + bits) ==
                         ((value < 0LL) ? 1ULL : 0ULL));
        }
        if (!signed_on)
        {
            break;
        }
        bits += 1u;
    }
    run.first = first;
    run.bits = bits;
    return run;
}

// the bits of `run` added to the named bits of `fields`
static void seed_run_named(SeedFields *fields, const SeedRun *run)
{
    for (unsigned int bit = run->first; bit < (run->first + run->bits); bit += 1u)
    {
        unsigned long long *const word = (bit < 64u) ? &fields->named_low : &fields->named_high;
        *word |= 1ULL << (bit % 64u);
    }
}

void seed_fields_learned(Seed *seed, unsigned int count)
{
    SeedFields fields;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &fields, .bytes = EMBED_SIZEOF(fields), .val = 0);
    fields.address = seed_run_found(seed, count, SEED_VALUE_ADDRESS);
    fields.offset = seed_run_found(seed, count, SEED_VALUE_OFFSET);
    seed_run_named(&fields, &fields.address);
    seed_run_named(&fields, &fields.offset);
    for (unsigned int place = 0u; place < SEED_OPERANDS; place += 1u)
    {
        fields.registers[place] = seed_run_found(seed, count, SEED_VALUE_REGISTER + place);
        seed_run_named(&fields, &fields.registers[place]);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        seed[at].fields = fields;
    }
}
