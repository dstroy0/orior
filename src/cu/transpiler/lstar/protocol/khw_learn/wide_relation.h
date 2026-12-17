// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// wide_relation.h: the wide relations: what the host computes in 64 bits for a case. The teacher reads each wide form
// in two questions, the low word and the high word, and the check that checks them reads them here.
#ifndef WIDE_RELATION_H
#define WIDE_RELATION_H

#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the wide relations and their names, in the order that the program reads the candidates. The first survivor is that
// of the form. The two products compute from the words. The load, the store and the parameter are relations of the
// frame in two words
#define WIDE_RELATIONS(relation_)                                                                                      \
    relation_(PRODUCT, "product") relation_(PRODUCT_ADD, "product_add") relation_(LOAD, "load")                        \
        relation_(STORE, "store") relation_(PARAMETER, "parameter")

#define WIDE_NAMED(name_, text_) WIDE_##name_,

    typedef enum
    {
        WIDE_RELATIONS(WIDE_NAMED) WIDE_RELATION_COUNT
    } WideRelation;

#undef WIDE_NAMED

#define WIDE_TEXT(name_, text_) text_,

    static const char *const s_wide_text[] = {WIDE_RELATIONS(WIDE_TEXT)};

#undef WIDE_TEXT

// the name that a wide relation has in the answers and the working set, beside those of the ladder and the frame
#define WIDE_READS "wide."

// the two words of a 64-bit answer. One question of a wide form reads one of them
#define WIDE_LOW 0u
#define WIDE_HIGH 1u

// the kernel as the part accepted it, with no wide arrangement
#define WIDE_NONE 2u

// the words of a case that a wide question reads: the pair, then the words 2 and 3 that the load reads as a pair. The
// load reads them at word 2, the byte offset 8
#define WIDE_CASE_WORDS 4u
#define WIDE_LOAD_WORD 2u
#define WIDE_LOAD_OFFSET (WIDE_LOAD_WORD * 4u)

// The units that the second setting of a wide offset run adds to its seeded value. A 64-bit access must be at an
// address that is a multiple of 8, and the part refuses a question that moves it off one. Thus the turns put no such
// bit in an offset run, and one unit of the run is at least 8 bytes. A store at the record then stays inside the
// record of its own thread
#define WIDE_OFFSET_STEP 1u

// the pair of registers that the wide arrangement of the kernel holds the case in. The first word is in the low
// register, and the second word is in the high register. The pair starts at an even register, as the part needs for a
// 64-bit operand
#define WIDE_LOW_REGISTER KERNEL_BLOB_WIDE_REGISTER
#define WIDE_HIGH_REGISTER (WIDE_LOW_REGISTER + 1u)

// the places of the tuple of a form: the first word, the second word and the answer
#define WIDE_PLACE_FIRST 0u
#define WIDE_PLACE_SECOND 1u
#define WIDE_PLACE_ANSWER 2u

// the place of the pair that `product_add` adds, after the answer. A seed holds no register there
#define WIDE_PLACE_ADDED 3u

// a register field of a wide seed that no place of the tuple holds
#define WIDE_REGISTER_OPEN 0xffffffffu

// The turn case of a wide form. The low word of its answer is apart from three other readings. Two are the answers
// where a source reads the first word twice or the second word twice. The third is the first word, which the low
// register of the pair holds before the form writes it
#define WIDE_TURN_FIRST 0x00030007u
#define WIDE_TURN_SECOND 0x0005000bu

    // The register that a wide seed holds at the place `place` of the tuple. The first word is in the low register,
    // and the second word is in the high register. The answer goes to the low register of the pair. Any other place
    // is WIDE_REGISTER_OPEN
    static inline unsigned int wide_place_register(unsigned int place)
    {
        return ((place == WIDE_PLACE_FIRST) || (place == WIDE_PLACE_ANSWER)) ? WIDE_LOW_REGISTER
               : (place == WIDE_PLACE_SECOND)                                ? WIDE_HIGH_REGISTER
                                                                             : WIDE_REGISTER_OPEN;
    }

    // the case's two words `word` as the pair holds them, the first word low
    static inline unsigned long long wide_pair(const unsigned int *word)
    {
        return (unsigned long long)word[0] | ((unsigned long long)word[1] << 32u);
    }

// the place of a tuple that a relation does not have
#define WIDE_PLACE_NONE 0xffffffffu

    // The last place of the tuple of `relation`. It is the answer of a product, or the added pair of `product_add`. The
    // load and the store have three places, and the parameter has two
    static inline unsigned int wide_last_place(unsigned int relation)
    {
        return (relation == WIDE_PRODUCT_ADD) ? WIDE_PLACE_ADDED : (relation == WIDE_PARAMETER) ? 1u : WIDE_PLACE_ANSWER;
    }

    // The tuple places of each relation of the frame in two words:
    //
    // - the address that a load reads through, or that a store writes through
    // - the offset of a load or a store, or the offset of the parameter in the constant bank
    // - the destination, the pair that a load or the parameter writes
    // - the register, the pair that a store stores
    //
    // WIDE_PLACE_NONE where the relation has none
    static inline unsigned int wide_frame_place_address(unsigned int relation)
    {
        return (relation == WIDE_LOAD) ? 0u : (relation == WIDE_STORE) ? 2u : WIDE_PLACE_NONE;
    }

    static inline unsigned int wide_frame_place_offset(unsigned int relation)
    {
        return (relation == WIDE_LOAD) ? 1u : ((relation == WIDE_STORE) || (relation == WIDE_PARAMETER)) ? 0u
                                                                                                          : WIDE_PLACE_NONE;
    }

    static inline unsigned int wide_frame_place_destination(unsigned int relation)
    {
        return (relation == WIDE_LOAD) ? 2u : (relation == WIDE_PARAMETER) ? 1u : WIDE_PLACE_NONE;
    }

    static inline unsigned int wide_frame_place_register(unsigned int relation)
    {
        return (relation == WIDE_STORE) ? 1u : WIDE_PLACE_NONE;
    }

    // The words 2 and 3 of a case of a wide frame question, written into `word` from its words 0 and 1. Word 2 is the
    // second word inverted, and word 3 is the first word inverted. On a case whose two words differ, the pair that the
    // load reads is apart from the pair of the case. It is also apart from the reversed pair
    static inline void wide_case_words(unsigned int *word)
    {
        word[2] = ~word[1];
        word[3] = ~word[0];
    }

    // The answer of the host for `relation` where the form reads the words `left` and `right`, in 64 bits:
    //
    // - the product of the two words, `product`
    // - the product of the two words added to the pair of the case `word`, `product_add`. The sum goes past the top of
    //   64 bits as the part's sum does
    //
    // The return is 1, or 0 where the relation is none of the two
    static inline int wide_read_as(unsigned int relation, const unsigned int *word, unsigned int left,
                                   unsigned int right, unsigned long long *answered)
    {
        const unsigned long long product = (unsigned long long)left * (unsigned long long)right;
        switch (relation)
        {
        case WIDE_PRODUCT:
            *answered = product;
            return 1;
        case WIDE_PRODUCT_ADD:
            *answered = product + wide_pair(word);
            return 1;
        default:
            return 0;
        }
    }

    // 1 where `relation` is a relation of the frame in two words: the load, the store or the parameter
    static inline int wide_frame(unsigned int relation)
    {
        return (relation == WIDE_LOAD) || (relation == WIDE_STORE) || (relation == WIDE_PARAMETER);
    }

    // The answer of the host for `relation` to the case of words `word`, in 64 bits. `word` holds WIDE_CASE_WORDS
    // words, and `address` is the address of the cases that the launch passes the kernel:
    //
    // - the two products as wide_read_as computes them from the case's two words
    // - the load: the case's words 2 and 3 as a pair, the word 2 low
    // - the store: the case's pair, which the form stores
    // - the parameter: the address of the cases, the first parameter of the launch
    //
    // The return is 1, or 0 where the relation is none of the five
    static inline int wide_answer(unsigned int relation, const unsigned int *word, unsigned long long address,
                                  unsigned long long *answered)
    {
        switch (relation)
        {
        case WIDE_LOAD:
            *answered = wide_pair(&word[2]);
            return 1;
        case WIDE_STORE:
            *answered = wide_pair(word);
            return 1;
        case WIDE_PARAMETER:
            *answered = address;
            return 1;
        default:
            return wide_read_as(relation, word, word[0], word[1], answered);
        }
    }

    // the word `half` of the 64-bit answer `answered`, WIDE_LOW or WIDE_HIGH
    static inline unsigned int wide_half(unsigned long long answered, unsigned int half)
    {
        // each word is 32 bits after the mask or the shift, and an unsigned int holds it with no loss
        return (unsigned int)((half == WIDE_LOW) ? (answered & 0xffffffffULL) : (answered >> 32u));
    }

    // the register that the store after the probe stores for the word `half` of the answer
    static inline unsigned int wide_half_register(unsigned int half)
    {
        return (half == WIDE_LOW) ? WIDE_LOW_REGISTER : WIDE_HIGH_REGISTER;
    }

    // The record that the question of the word `half` leaves, where the form of `relation` answers `answered` to the
    // case of words `word`. The first word of the record is the word of the half. The second word is 0, as the kernel
    // stores it before the probe place. The store writes the record's two words at the probe place. Thus its second
    // word is the high word of the case's pair
    static inline unsigned long long wide_recorded(unsigned int relation, const unsigned int *word,
                                                   unsigned long long answered, unsigned int half)
    {
        const unsigned long long second = (relation == WIDE_STORE) ? (unsigned long long)word[1] : 0ULL;
        return (unsigned long long)wide_half(answered, half) | (second << 32u);
    }

#ifdef __cplusplus
}
#endif

#endif
