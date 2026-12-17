// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sass_listing_seeds_internal.h: the instructions of a listing as the seed program keeps them, and the memory operands
// that it reads off their text. The program learns from them where each memory class holds its address and its
// offset. It matches the register and the offset of the text against the bits of the encoding. It does this over every
// instruction of the class in the listing
#ifndef SASS_LISTING_SEEDS_INTERNAL_H
#define SASS_LISTING_SEEDS_INTERNAL_H
#ifdef __cplusplus
extern "C"
{
#endif
// the most register operands outside the bracket that the reader keeps of one text
#define SEED_OPERANDS 4u
// the room for the text of one instruction, its terminator included
#define SEED_TEXT 192u
// the number that the text names RZ by, the last register
#define SEED_REGISTER_ZERO 255u
// the room for the operation of one instruction, as `LDG.E.CONSTANT`, its terminator included
#define SEED_OPERATION 48u
// the modifiers an instruction carries past its fourth register field and below the scheduler's word: the high word's
// bits 72 to 104, bits 8 to 40 of the word
#define SEED_MODIFIER_FIRST 8u
#define SEED_MODIFIER_LAST 40u

    // The memory operand of one instruction, read off its text. `access` is 'L' for a load or 'S' for a store, and
    // '\0' where the text names no address that the reader reads. `address` is the register of the bracket, and
    // `offset` the number that the bracket adds to it. `registers` holds the register operands outside the bracket, in
    // the order of the text
    typedef struct
    {
        char access;
        unsigned int address;
        long long offset;
        unsigned int registers[SEED_OPERANDS];
        unsigned int register_count;
    } SeedOperands;

    // a run of bits of the two words of an instruction, bit 0 the first of the low word: its first bit and its count.
    // A count of 0 is a run that the program did not learn
    typedef struct
    {
        unsigned int first;
        unsigned int bits;
    } SeedRun;

    // The runs of one memory class, learned over its instructions: the address, the offset and each register operand.
    // `named_low` and `named_high` hold every bit of those runs. `qualifier_low` and `qualifier_high` hold the bits
    // that tell the operations of the class apart (seed_qualifiers_learned)
    typedef struct
    {
        SeedRun address;
        SeedRun offset;
        SeedRun registers[SEED_OPERANDS];
        unsigned long long named_low;
        unsigned long long named_high;
        unsigned long long qualifier_low;
        unsigned long long qualifier_high;
    } SeedFields;

    // An instruction of the listing: its operation key, its modifiers, its two words and its place in the listing. Its
    // operation and memory operand from its text, and the runs that its class holds them in. An empty `operation` is
    // a text that the reader read no operation from
    typedef struct
    {
        unsigned long long key;
        unsigned long long modifiers;
        unsigned long long low;
        unsigned long long high;
        unsigned int place;
        char operation[SEED_OPERATION];
        SeedOperands operands;
        SeedFields fields;
    } Seed;

    // The memory operand of the instruction text `text`, into `operands`. The text is the operation and its operands,
    // as `LDG.E R5, [R6.64+0x8]`, with a guard `@P0` before them where the listing prints one. The bracket is
    // `[R<n>]` or `[RZ]`, with `.64` and an offset `+0x<hex>` or `+-0x<hex>` where the text prints them. The return is
    // 1, or 0 with `access` '\0'. That is where the operation is no load or store, or the text holds no such bracket.
    // It is also where the text names more than SEED_OPERANDS registers outside the bracket
    int seed_operands_read(const char *text, SeedOperands *operands);

    // The runs of the memory class of the `count` instructions at `seed`, learned and written into the `fields` of
    // each. Each instruction has the same operation key. The call learns a run where exactly one place in the two
    // words holds the value of every instruction that names it
    void seed_fields_learned(Seed *seed, unsigned int count);

    // The operation of the instruction text `text` into `operation`, which has room for SEED_OPERATION bytes. That is
    // its first word after a guard, as `LDG.E.CONSTANT`. The return is 1, or 0 with `operation` empty. That is where
    // the text holds no word, or its word does not fit the room
    int seed_operation_read(const char *text, char *operation);

    // The qualifier bits of the `count` instructions at `seed`, learned and written into the `fields` of each. Each
    // instruction has the same operation key, and its `fields` hold the named bits of its class. A qualifier bit is a
    // modifier bit outside the named bits. Every instruction of one operation holds it alike, and two operations hold
    // it apart. An instruction with no operation tells no bit.
    //
    // The call sorts the instructions by operation, then puts them back in the order of their modifiers and their
    // place. The return is 1, or 0 where the pool cannot meet the spare of the sort
    int seed_qualifiers_learned(Seed *seed, unsigned int count);
#ifdef __cplusplus
}
#endif
#endif
