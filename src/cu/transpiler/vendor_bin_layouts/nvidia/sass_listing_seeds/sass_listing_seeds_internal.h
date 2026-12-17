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
    // `named_low` and `named_high` hold every bit of those runs
    typedef struct
    {
        SeedRun address;
        SeedRun offset;
        SeedRun registers[SEED_OPERANDS];
        unsigned long long named_low;
        unsigned long long named_high;
    } SeedFields;

    // An instruction of the listing: its operation key, its modifiers, its two words and its place in the listing. Its
    // memory operand from its text, and the runs that its class holds them in
    typedef struct
    {
        unsigned long long key;
        unsigned long long modifiers;
        unsigned long long low;
        unsigned long long high;
        unsigned int place;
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
#ifdef __cplusplus
}
#endif
#endif
