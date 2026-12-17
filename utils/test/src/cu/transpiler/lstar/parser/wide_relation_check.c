// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// wide_relation_check.c: the wide relations checked against what the teacher reads of them (wide_relation.h)
//
// Each relation has its name, in its order. The pair holds the case's first word low and its second word high. The
// host's answer of each relation has 64 bits, and goes past the top of a word. One question of a wide form reads the
// low word or the high word. The pair starts at an even register, and the store of a half stores the register of that
// half.
//
// The load, the store and the parameter are relations of the frame in two words. The load reads the case's words 2 and
// 3, the store stores the pair, and the parameter reads the address of the cases. A half question records the word of
// its half. The store also records the high word in the second word of the record.
//
// A wide seed takes the register of the pair at each place of the tuple, and a field of no place stays open. The
// product added to the pair has the pair as a fourth place. The turn case reads apart in the low word, whichever word
// of the pair a source reads.
//
//     wide_relation_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/wide_relation.h"

#include "cellularum_laboro/cellularum_laboro.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static const char *const s_named[] = {"product", "product_add", "load", "store", "parameter"};
    int named = (WIDE_RELATION_COUNT == 5u);
    for (unsigned int relation = 0u; named && (relation < WIDE_RELATION_COUNT); relation += 1u)
    {
        named = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_wide_text[relation], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = s_named[relation], .ci = EMBED_FALSE);
    }
    check_that(named, "the five relations are named in their order");
    check_that(!wide_frame(WIDE_PRODUCT) && !wide_frame(WIDE_PRODUCT_ADD) && wide_frame(WIDE_LOAD) &&
                   wide_frame(WIDE_STORE) && wide_frame(WIDE_PARAMETER) && !wide_frame(WIDE_RELATION_COUNT),
               "the load, the store and the parameter are the frame's, and the two products are not");
    const unsigned int words[WIDE_CASE_WORDS] = {3u, 5u, 7u, 11u};
    const unsigned long long address = 0x00007f0012345600ULL;
    unsigned long long read = 0ULL;
    check_that((WIDE_LOAD_OFFSET == (2u * 4u)) && wide_answer(WIDE_LOAD, words, address, &read) &&
                   (read == 0x0000000b00000007ULL),
               "the load reads the case's words 2 and 3 as a pair, at the offset of word 2");
    check_that(wide_answer(WIDE_STORE, words, address, &read) && (read == 0x0000000500000003ULL),
               "the store stores the case's pair");
    check_that(wide_answer(WIDE_PARAMETER, words, address, &read) && (read == address),
               "the parameter reads the address of the cases");
    check_that((wide_recorded(WIDE_LOAD, words, 0x0000000b00000007ULL, WIDE_LOW) == 7ULL) &&
                   (wide_recorded(WIDE_LOAD, words, 0x0000000b00000007ULL, WIDE_HIGH) == 11ULL),
               "a half question of a register form records the word of its half, and 0 in the second word");
    check_that((wide_recorded(WIDE_STORE, words, 0x0000000500000003ULL, WIDE_LOW) == 0x0000000500000003ULL) &&
                   (wide_recorded(WIDE_STORE, words, 0x0000000500000003ULL, WIDE_HIGH) == 0x0000000500000005ULL),
               "a half question of the store records the word of its half, and the high word in the second word");
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = WIDE_READS, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                          .other = "wide.", .ci = EMBED_FALSE),
               "a wide relation's name in the answers starts with wide.");
    const unsigned int small[WIDE_CASE_WORDS] = {3u, 5u, 0u, 0u};
    const unsigned int top[WIDE_CASE_WORDS] = {0xffffffffu, 0xffffffffu, 0u, 0u};
    check_that(wide_pair(small) == 0x0000000500000003ULL, "the pair holds the first word low and the second high");
    unsigned long long answered = 0ULL;
    check_that(wide_answer(WIDE_PRODUCT, small, 0ULL, &answered) && (answered == 15ULL),
               "the product of two small words is their product");
    check_that(wide_answer(WIDE_PRODUCT, top, 0ULL, &answered) && (answered == 0xfffffffe00000001ULL),
               "the product of the two largest words reaches past the top of a word");
    check_that(wide_answer(WIDE_PRODUCT_ADD, small, 0ULL, &answered) && (answered == 0x0000000500000012ULL),
               "the product added to the pair adds the pair's two words in their places");
    check_that(wide_answer(WIDE_PRODUCT_ADD, top, 0ULL, &answered) && (answered == 0xfffffffe00000000ULL),
               "and it goes past the top of the pair as 64 bits do");
    check_that(!wide_answer(WIDE_RELATION_COUNT, small, 0ULL, &answered), "and no relation past the five answers");
    check_that((wide_half(0x0000000500000012ULL, WIDE_LOW) == 0x12u) &&
                   (wide_half(0x0000000500000012ULL, WIDE_HIGH) == 5u),
               "a question reads the low word or the high word of the answer");
    check_that(((WIDE_LOW_REGISTER % 2u) == 0u) && (WIDE_HIGH_REGISTER == (WIDE_LOW_REGISTER + 1u)),
               "the pair starts at an even register, and its high word is the next one");
    check_that((wide_half_register(WIDE_LOW) == WIDE_LOW_REGISTER) &&
                   (wide_half_register(WIDE_HIGH) == WIDE_HIGH_REGISTER),
               "the store of a half stores the register that holds it");
    check_that((wide_place_register(WIDE_PLACE_FIRST) == WIDE_LOW_REGISTER) &&
                   (wide_place_register(WIDE_PLACE_SECOND) == WIDE_HIGH_REGISTER) &&
                   (wide_place_register(WIDE_PLACE_ANSWER) == WIDE_LOW_REGISTER),
               "a wide seed reads the first word low and the second high, and writes the low register of the pair");
    check_that((wide_place_register(WIDE_PLACE_ADDED) == WIDE_REGISTER_OPEN) &&
                   (wide_place_register(0xffffffffu) == WIDE_REGISTER_OPEN),
               "a field of no place of the tuple stays open, and the seed holds no register at the added pair");
    check_that((WIDE_PLACE_ADDED == (WIDE_PLACE_ANSWER + 1u)) && (wide_last_place(WIDE_PRODUCT) == WIDE_PLACE_ANSWER) &&
                   (wide_last_place(WIDE_PRODUCT_ADD) == WIDE_PLACE_ADDED),
               "the product has three places, and the product added to the pair has the pair as a fourth");
    check_that(wide_read_as(WIDE_PRODUCT_ADD, small, 5u, 5u, &answered) && (answered == 0x000000050000001cULL) &&
                   wide_read_as(WIDE_PRODUCT, small, 3u, 3u, &answered) && (answered == 9ULL),
               "a form that reads one word twice multiplies it by itself, and adds the case's own pair");
    int apart = 1;
    const unsigned int turn[WIDE_CASE_WORDS] = {WIDE_TURN_FIRST, WIDE_TURN_SECOND, 0u, 0u};
    for (unsigned int relation = 0u; relation < WIDE_RELATION_COUNT; relation += 1u)
    {
        if (wide_frame(relation))
        {
            continue;
        }
        unsigned long long reading[4] = {0ULL, 0ULL, 0ULL, (unsigned long long)turn[0]};
        apart = apart && wide_answer(relation, turn, 0ULL, &reading[0]) &&
                wide_read_as(relation, turn, turn[1], turn[1], &reading[1]) &&
                wide_read_as(relation, turn, turn[0], turn[0], &reading[2]);
        for (unsigned int each = 0u; each < 4u; each += 1u)
        {
            for (unsigned int other = each + 1u; other < 4u; other += 1u)
            {
                apart = apart && (wide_half(reading[each], WIDE_LOW) != wide_half(reading[other], WIDE_LOW));
            }
        }
    }
    check_that(apart, "the turn case reads its answer, each word read twice and the first word apart in the low word");
    unsigned int cased[WIDE_CASE_WORDS] = {3u, 5u, 0u, 0u};
    wide_case_words(cased);
    check_that((cased[0] == 3u) && (cased[1] == 5u) && (cased[2] == ~5u) && (cased[3] == ~3u),
               "a wide frame case holds the second word inverted, then the first inverted, past its pair");
    check_that((wide_frame_place_address(WIDE_LOAD) == 0u) && (wide_frame_place_offset(WIDE_LOAD) == 1u) &&
                   (wide_frame_place_destination(WIDE_LOAD) == 2u) &&
                   (wide_frame_place_register(WIDE_LOAD) == WIDE_PLACE_NONE),
               "the load reads through its address at 0, its offset at 1, and writes the pair at 2");
    check_that((wide_frame_place_offset(WIDE_STORE) == 0u) && (wide_frame_place_register(WIDE_STORE) == 1u) &&
                   (wide_frame_place_address(WIDE_STORE) == 2u) &&
                   (wide_frame_place_destination(WIDE_STORE) == WIDE_PLACE_NONE),
               "the store has its offset at 0, the pair that it stores at 1, and its address at 2");
    check_that((wide_frame_place_offset(WIDE_PARAMETER) == 0u) && (wide_frame_place_destination(WIDE_PARAMETER) == 1u) &&
                   (wide_frame_place_address(WIDE_PARAMETER) == WIDE_PLACE_NONE) &&
                   (wide_frame_place_register(WIDE_PARAMETER) == WIDE_PLACE_NONE),
               "the parameter has its offset in the constant bank at 0, and writes the pair at 1");
    check_that((wide_frame_place_address(WIDE_PRODUCT) == WIDE_PLACE_NONE) &&
                   (wide_frame_place_offset(WIDE_PRODUCT_ADD) == WIDE_PLACE_NONE) &&
                   (wide_frame_place_destination(WIDE_RELATION_COUNT) == WIDE_PLACE_NONE),
               "a product, and no relation, has no place of the frame");
    check_that((wide_last_place(WIDE_LOAD) == 2u) && (wide_last_place(WIDE_STORE) == 2u) &&
                   (wide_last_place(WIDE_PARAMETER) == 1u),
               "the load and the store have three places, and the parameter two");
    unsigned int turned[WIDE_CASE_WORDS] = {WIDE_TURN_FIRST, WIDE_TURN_SECOND, 0u, 0u};
    wide_case_words(turned);
    int frame_apart = 1;
    for (unsigned int relation = WIDE_LOAD; relation <= WIDE_STORE; relation += 1u)
    {
        unsigned long long host = 0ULL;
        frame_apart = frame_apart && wide_answer(relation, turned, 0ULL, &host) &&
                      (wide_recorded(relation, turned, host, WIDE_LOW) != (unsigned long long)turned[0]);
    }
    check_that(frame_apart, "the turn case of the load and of the store records apart from what the kernel leaves");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "wide_relation_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
