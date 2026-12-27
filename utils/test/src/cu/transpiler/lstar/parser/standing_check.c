// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// standing_check.c: one form takes the place of the encodings that answer as it does. Thus the working set holds one
// form for each answer. The turns of the bits of a form outside its operands do not fill the set.
//
// Two forms answer alike where they have one relation, one read order and one signedness. A frame form must also have
// the same reading, and a wide form the same wide relation.
//
// A form with its runs takes the place of an encoding with no runs that answers alike. The two differ only in bits of
// the turned range outside the placed runs. An encoding that differs inside a placed run stays alone. So does an
// encoding that differs in the key or in the word of the scheduler, or that answers another relation.
//
// Two forms with the same runs that answer alike are one form. The same runs at other places make two forms.
//
// The folded set keeps the oldest of the forms that one form takes the place of, in their order.
//
// A bit inside a qualifier run of either form tells two encodings apart, as bit 79 tells LDG.E.CONSTANT from LDG.E.
// A form with a qualifier run is apart from the same runs without it. The kept qualifier runs go in the order of
// their first bits, and a run inside one gives way to it.
//
// The turns keep the address run of a frame form as they keep a qualifier run. A discovered form holds no run that
// the turns read, and it takes the place of nothing.
//
//     standing_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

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

// an add form classified: the destination at bits 16 to 23, the first source at 24 to 31, the second at 32 to 39
static KhwAnswered add_form(unsigned long long low, unsigned long long high)
{
    KhwAnswered form;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = EMBED_SIZEOF(form), .val = 0);
    form.low = low;
    form.high = high;
    form.anchor = (unsigned int)LADDER_ADD;
    form.frame = (unsigned int)FRAME_RELATION_COUNT;
    form.phase = KHW_PHASE_CLASSIFIED;
    form.runs = 3u;
    form.first[0] = 16u;
    form.last[0] = 23u;
    form.place[0] = 2u;
    form.type[0] = KHW_TYPE_REGISTER;
    form.first[1] = 24u;
    form.last[1] = 31u;
    form.place[1] = 0u;
    form.type[1] = KHW_TYPE_REGISTER;
    form.first[2] = 32u;
    form.last[2] = 39u;
    form.place[2] = 1u;
    form.type[2] = KHW_TYPE_REGISTER;
    return form;
}

// an encoding that the discovery found and no turn reached yet, which answers add
static KhwAnswered add_found(unsigned long long low, unsigned long long high)
{
    KhwAnswered form;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &form, .bytes = EMBED_SIZEOF(form), .val = 0);
    form.low = low;
    form.high = high;
    form.anchor = (unsigned int)LADDER_ADD;
    form.frame = (unsigned int)FRAME_RELATION_COUNT;
    form.phase = KHW_PHASE_DISCOVERED;
    return form;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const KhwAnswered add = add_form(0x0000000700077210ULL, 0x004fca0007ffe0ffULL);
    KhwAnswered other = add;
    check_that(khw_answers_alike(&add, &other), "alike: a form answers alike with itself");
    other.swapped = 1;
    check_that(!khw_answers_alike(&add, &other), "alike: read swapped answers apart");
    other = add;
    other.signed_read = 1;
    check_that(!khw_answers_alike(&add, &other), "alike: read signed answers apart");
    other = add;
    other.anchor = (unsigned int)LADDER_TAKE;
    check_that(!khw_answers_alike(&add, &other), "alike: another relation answers apart");
    KhwAnswered number = add_found(0x0000001000057802ULL, 0x000fca0000000f00ULL);
    number.anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    number.frame = (unsigned int)FRAME_NUMBER;
    number.reading = 0x10ULL;
    KhwAnswered number_other = number;
    check_that(khw_answers_alike(&number, &number_other), "alike: a frame form answers alike with its reading");
    number_other.reading = 0x20ULL;
    check_that(!khw_answers_alike(&number, &number_other), "alike: a frame form read another constant answers apart");
    KhwAnswered product = add_found(0x00000006060672a5ULL, 0x000fe400078e0006ULL);
    product.anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    product.frame = (unsigned int)FRAME_RELATION_COUNT;
    product.wide = (unsigned int)WIDE_PRODUCT;
    KhwAnswered product_add = product;
    product_add.wide = (unsigned int)WIDE_PRODUCT_ADD;
    check_that(khw_answers_alike(&product, &product) && !khw_answers_alike(&product, &product_add),
               "alike: a wide form answers apart from a form of another wide relation");
    KhwAnswered none = product;
    none.wide = (unsigned int)WIDE_RELATION_COUNT;
    check_that(!khw_answers_alike(&product, &none), "alike: a wide form answers apart from a form of no relation");

    // bit 40 lies in the turned range outside the placed runs; bit 20 inside the destination; bit 3 in the key; bit
    // 110 in the scheduler's word
    const KhwAnswered turned_outside = add_found(add.low ^ (1ULL << 40u), add.high);
    const KhwAnswered turned_inside = add_found(add.low ^ (1ULL << 20u), add.high);
    const KhwAnswered turned_key = add_found(add.low ^ (1ULL << 3u), add.high);
    const KhwAnswered turned_scheduler = add_found(add.low, add.high ^ (1ULL << (110u - 64u)));
    const KhwAnswered turned_twice = add_found(add.low ^ (1ULL << 40u) ^ (1ULL << 44u), add.high);
    check_that(khw_form_is_for(&add, &turned_outside), "turned: a bit outside the placed runs is the form's");
    check_that(khw_form_is_for(&add, &turned_twice), "turned: two bits outside the placed runs are the form's");
    check_that(!khw_form_is_for(&add, &turned_inside), "turned: a bit inside a placed run is alone");
    check_that(!khw_form_is_for(&add, &turned_key), "turned: a bit of the key is alone");
    check_that(!khw_form_is_for(&add, &turned_scheduler), "turned: a bit of the scheduler's word is alone");
    KhwAnswered turned_take = turned_outside;
    turned_take.anchor = (unsigned int)LADDER_TAKE;
    check_that(!khw_form_is_for(&add, &turned_take), "turned: an encoding answering another relation is alone");
    check_that(!khw_form_is_for(&turned_outside, &turned_twice), "turned: a form carrying no runs is for nothing");

    const KhwAnswered add_again = add_form(add.low ^ (1ULL << 40u), add.high);
    check_that(khw_form_is_for(&add, &add_again), "runs: the same runs answering alike are one form");
    KhwAnswered add_placed_apart = add_again;
    add_placed_apart.place[1] = 1u;
    add_placed_apart.place[2] = 0u;
    check_that(!khw_form_is_for(&add, &add_placed_apart), "runs: the same runs placed apart are two forms");
    KhwAnswered add_wider = add_again;
    add_wider.last[2] = 40u;
    check_that(!khw_form_is_for(&add, &add_wider), "runs: a run of another width is another form");
    KhwAnswered add_fewer = add_again;
    add_fewer.runs = 2u;
    check_that(!khw_form_is_for(&add, &add_fewer), "runs: fewer runs are another form");

    KhwAnswered set[6];
    set[0] = add;
    set[1] = turned_outside;
    set[2] = number;
    set[3] = add_again;
    set[4] = turned_twice;
    set[5] = add_placed_apart;
    const unsigned int folded = khw_forms_folded(set, 6u);
    check_that(folded == 3u, "folded: three of six are");
    check_that((set[0].low == add.low) && (set[0].runs == 3u), "folded: the oldest add is first");
    check_that(set[1].frame == (unsigned int)FRAME_NUMBER, "folded: the number form is second");
    check_that((folded == 3u) && (set[2].place[1] == 1u), "folded: the add placed apart is third");
    check_that(khw_form_was_for(set, folded, &turned_twice), "folded: the set is for a turn of its add");
    KhwAnswered take = add_found(add.low ^ (1ULL << 40u), add.high);
    take.anchor = (unsigned int)LADDER_TAKE;
    check_that(!khw_form_was_for(set, folded, &take), "folded: the set is for no take");

    // a qualifier run tells an encoding apart from the form, as bit 79 tells LDG.E.CONSTANT from LDG.E
    KhwAnswered qualified_found = turned_outside;
    qualified_found.runs = 1u;
    qualified_found.first[0] = 40u;
    qualified_found.last[0] = 40u;
    qualified_found.place[0] = KHW_PLACE_NONE;
    qualified_found.type[0] = KHW_TYPE_QUALIFIER;
    check_that(!khw_form_is_for(&add, &qualified_found),
               "qualifier: a bit inside a qualifier run of the newer encoding is alone");
    KhwAnswered add_qualified = add;
    khw_qualifier_address_kept(&qualified_found, &add_qualified);
    check_that(!khw_form_is_for(&add_qualified, &turned_outside),
               "qualifier: a bit inside a qualifier run of the form is alone");
    check_that(khw_form_is_for(&add_qualified, &turned_twice) == 0,
               "qualifier: two bits with one inside a qualifier run are alone");
    KhwAnswered add_qualified_again = add_qualified;
    add_qualified_again.low ^= 1ULL << 44u;
    check_that(khw_form_is_for(&add_qualified, &add_qualified_again),
               "qualifier: the same runs with the same qualifier run answering alike are one form");
    check_that(!khw_form_is_for(&add, &add_qualified),
               "qualifier: a form with a qualifier run is apart from the form without it");
    check_that((add_qualified.runs == 4u) && (add_qualified.first[3] == 40u) &&
                   (add_qualified.type[3] == KHW_TYPE_QUALIFIER) && (add_qualified.first[2] == 32u),
               "qualifier: the kept qualifier run goes after the runs before its bit");
    KhwAnswered inside = add;
    KhwAnswered qualified_inside = qualified_found;
    qualified_inside.first[0] = 28u;
    qualified_inside.last[0] = 28u;
    inside.runs = 3u;
    inside.first[1] = 28u;
    inside.last[1] = 28u;
    khw_qualifier_address_kept(&qualified_inside, &inside);
    check_that((inside.runs == 3u) && (inside.first[1] == 28u) && (inside.type[1] == KHW_TYPE_QUALIFIER) &&
                   (inside.first[2] == 32u),
               "qualifier: a run inside the qualifier run gives way to it");
    // a discovered seed holds its qualifier runs alone: it holds no operand run yet, and the widening fold applies
    KhwAnswered seed_qualified = turned_twice;
    seed_qualified.runs = 1u;
    seed_qualified.first[0] = 79u;
    seed_qualified.last[0] = 79u;
    seed_qualified.place[0] = KHW_PLACE_NONE;
    seed_qualified.type[0] = KHW_TYPE_QUALIFIER;
    check_that(khw_form_is_for(&add, &seed_qualified),
               "qualifier: a seed with qualifier runs alone, turned outside the placed runs, is the form's");
    KhwAnswered seed_turned = seed_qualified;
    seed_turned.high ^= 1ULL << (79u - 64u);
    check_that(!khw_form_is_for(&add, &seed_turned), "qualifier: a seed turned inside its own qualifier run is alone");
    check_that(!khw_form_is_for(&seed_qualified, &turned_outside),
               "qualifier: a form with qualifier runs alone carries no runs, and is for nothing");
    KhwAnswered masked = add;
    khw_qualifiers_masked(&masked, 0ULL, (1ULL << 9u) | (1ULL << 15u) | (1ULL << 16u));
    check_that((masked.runs == 5u) && (masked.first[3] == 73u) && (masked.last[3] == 73u) && (masked.first[4] == 79u) &&
                   (masked.last[4] == 80u) && (masked.type[4] == KHW_TYPE_QUALIFIER) &&
                   (masked.place[4] == KHW_PLACE_NONE),
               "qualifier: the masks give one qualifier run for each run of bits that they hold");

    // the address run of a frame form, from the listing, stays through the turns as a qualifier run stays
    KhwAnswered addressed = add;
    addressed.runs = 1u;
    addressed.first[0] = 24u;
    addressed.last[0] = 31u;
    addressed.place[0] = 0u;
    addressed.type[0] = KHW_TYPE_ADDRESS;
    KhwAnswered rebuilt = add;
    rebuilt.first[1] = 25u;
    rebuilt.last[1] = 27u;
    khw_qualifier_address_kept(&addressed, &rebuilt);
    check_that((rebuilt.runs == 3u) && (rebuilt.first[1] == 24u) && (rebuilt.last[1] == 31u) &&
                   (rebuilt.type[1] == KHW_TYPE_ADDRESS) && (rebuilt.place[1] == 0u) && (rebuilt.first[2] == 32u),
               "address: the turns keep the address run, and a turned run inside it gives way to it");
    KhwAnswered kept_once = rebuilt;
    khw_qualifier_address_kept(&addressed, &kept_once);
    check_that(kept_once.runs == 3u, "address: an address run that the form holds already stays once");
    KhwAnswered found_addressed = add_found(add.low, add.high);
    found_addressed.runs = 1u;
    found_addressed.first[0] = 24u;
    found_addressed.last[0] = 31u;
    found_addressed.place[0] = 0u;
    found_addressed.type[0] = KHW_TYPE_ADDRESS;
    check_that(!khw_form_is_for(&found_addressed, &turned_outside),
               "address: a discovered form with its address alone takes the place of nothing");

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "standing_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
