// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// claim_test.c: the claim's check. A slide runs from its number to the next over one slide on the ease curve. The
// claim made runs its number to one. A rest in the band of an edge reveals the part of the edge, and a pass through
// it does not. The part stays a short time after the pointer leaves, and then goes.
//
// The part of one edge waits for the part of another to go. The ghost of the controls shows as the pointer slows in
// their corner. The slats grow from the point of rest
#include "../../../../../includes/window/claim.h"
#include "../cli/cli_check.h"
#include "test_clock.h"

static int adjacent(int one, int other)
{
    const int apart = one - other;
    return (apart < (FIXED_ONE / 50)) && (apart > -(FIXED_ONE / 50));
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check((EMBED_CALL(autohide_share.ease, AutohideShareCfg, .share = 0) == 0) &&
                  (EMBED_CALL(autohide_share.ease, AutohideShareCfg, .share = FIXED_ONE) == FIXED_ONE),
              "the ease curve runs from 0 to 1");
    cli_check((EMBED_CALL(autohide_share.ease, AutohideShareCfg, .share = FIXED_ONE / 2) > (7 * FIXED_ONE / 10)) &&
                  (EMBED_CALL(autohide_share.ease, AutohideShareCfg, .share = FIXED_ONE / 2) < (9 * FIXED_ONE / 10)),
              "the ease curve is past the middle halfway along");
    Slide slide = {0, 0, 0ULL};
    g_test_clock_ms = 1000ULL;
    EMBED_CALL(autohide_target.slide_to, AutohideTargetCfg, .slide_out = &slide, .to = FIXED_ONE, .delay_ms = 0ULL,
               .time_ms = clock_milliseconds());
    cli_check(adjacent(EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &slide, .time_ms = 1000ULL), 0),
              "a slide begun is at its start");
    cli_check(EMBED_CALL(autohide_slide.slide_running, AutohideSlideCfg, .slide = &slide, .time_ms = 1100ULL) &&
                  (EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &slide, .time_ms = 1100ULL) >
                   (FIXED_ONE / 5)) &&
                  (EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &slide, .time_ms = 1100ULL) <
                   (4 * FIXED_ONE / 5)),
              "a third of the way through, a slide is between its ends");
    cli_check(adjacent(EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &slide, .time_ms = 1300ULL),
                       FIXED_ONE) &&
                  !EMBED_CALL(autohide_slide.slide_running, AutohideSlideCfg, .slide = &slide, .time_ms = 1300ULL),
              "a slide ends at its end");
    g_test_clock_ms = 1150ULL;
    EMBED_CALL(autohide_target.slide_to, AutohideTargetCfg, .slide_out = &slide, .to = 0, .delay_ms = 0ULL,
               .time_ms = clock_milliseconds());
    cli_check(EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &slide, .time_ms = 1150ULL) >
                  (3 * FIXED_ONE / 10),
              "a slide sent back begins where it is");
    g_test_clock_ms = 2000ULL;
    EMBED_CALL(autohide_target.slide_to, AutohideTargetCfg, .slide_out = &slide, .to = FIXED_ONE,
               .delay_ms = AUTOHIDE_ANIMATION_MS, .time_ms = clock_milliseconds());
    cli_check(adjacent(EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &slide, .time_ms = 2200ULL), 0) &&
                  EMBED_CALL(autohide_slide.slide_running, AutohideSlideCfg, .slide = &slide, .time_ms = 2200ULL),
              "a slide delayed waits before it runs");
    cli_check(
        adjacent(EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &slide, .time_ms = 2600ULL), FIXED_ONE),
        "a slide delayed ends a delay and a slide after it begins");

    Autohide claim;
    EMBED_CALL(autohide_still_table.init, AutohideStillCfg, .claim = &claim, .now_ms = clock_milliseconds());
    AutohideNumbers numbers;
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 0ULL, .numbers = &numbers);
    cli_check(!claim.autohidden && adjacent(numbers.claim, 0) && adjacent(numbers.grown_top, FIXED_ONE) &&
                  adjacent(numbers.controls_alpha, FIXED_ONE),
              "a claim made does not hold, its slats whole and the controls whole");
    g_test_clock_ms = 0ULL;
    cli_check(EMBED_CALL(autohide.next_deadline_ms, AutohideCfg, .autohide_read = &claim,
                         .time_ms = clock_milliseconds()) == 0ULL,
              "a claim at rest wants no clock");
    g_test_clock_ms = 1000ULL;
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &claim, .on = 1, .now_ms = clock_milliseconds());
    g_test_clock_ms = 1100ULL;
    cli_check(claim.autohidden &&
                  EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim, .time_ms = 1100ULL) &&
                  (EMBED_CALL(autohide.next_deadline_ms, AutohideCfg, .autohide_read = &claim,
                              .time_ms = clock_milliseconds()) != 0ULL),
              "the claim made slides and wants the clock");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 1300ULL, .numbers = &numbers);
    cli_check(adjacent(numbers.claim, FIXED_ONE) &&
                  !EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim, .time_ms = 1300ULL),
              "a slide later the claim holds whole");

    // the zones of a 1000 by 800 window at scale 1 with controls 106 wide: the band is three gaps, twenty-four
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 500, .y = 10) == AUTOHIDE_TOP,
              "the head's band is the top");
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 950, .y = 10) == AUTOHIDE_CONTROLS,
              "the corner past the controls' width is theirs");
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 500, .y = 790) == AUTOHIDE_BOTTOM,
              "the foot's band is the bottom");
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 10, .y = 400) == AUTOHIDE_LEFT,
              "the left's band is the left");
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 990, .y = 400) == AUTOHIDE_RIGHT,
              "the right's band is the right");
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 500, .y = 400) == AUTOHIDE_NONE,
              "the middle is no edge's");

    // a rest in the top band reveals the bar; a pass through does not
    g_test_clock_ms = 2000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 10, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    cli_check((claim.show_deadline_ms == 2000ULL + AUTOHIDE_SHOW_DELAY_MS) && (claim.show_zone == AUTOHIDE_TOP),
              "a pointer in the top band begins its rest");
    g_test_clock_ms = 2100ULL;
    cli_check(!EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_NONE),
              "before the rest is up nothing shows");
    g_test_clock_ms = 2300ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_TOP),
              "the rest up reveals the top");
    cli_check(claim.pulled_top == 500, "the top's slat is pulled from where the pointer rested");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 2300ULL, .numbers = &numbers);
    cli_check(adjacent(numbers.reveal_top, 0) && adjacent(numbers.grown_top, 0),
              "the reveal begins at 0 and the slat ungrown");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 2450ULL, .numbers = &numbers);
    cli_check((numbers.reveal_top > (3 * FIXED_ONE / 10)) && adjacent(numbers.grown_top, numbers.reveal_top) &&
                  (numbers.inset_top == numbers.reveal_top) && (numbers.reveal_tabs == 0),
              "the slat grows with the reveal and the work gives way with it, both at one place, and the tabs row, a "
              "claim of its own, stays away");
    // the lag: the reveal read again the lag behind trails it mid-slide. Past the slide's end the slide runs the lag
    // out, then the lagged number is the reveal's
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 2450ULL, .numbers = &numbers);
    cli_check((numbers.lag_top < numbers.reveal_top) && (numbers.lag_top >= 0),
              "mid-slide the lagged reveal trails the reveal");
    cli_check(numbers.lag_top == EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &claim.reveal_top,
                                            .time_ms = 2450ULL - AUTOHIDE_LAG_MS),
              "the lagged number is the slide's number the lag behind");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 2320ULL, .numbers = &numbers);
    cli_check(numbers.lag_top == 0, "within the lag of the slide's start the lagged number is the start's");
    cli_check(EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim, .time_ms = 2620ULL) &&
                  !EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim,
                              .time_ms = 2300ULL + AUTOHIDE_ANIMATION_MS + AUTOHIDE_LAG_MS),
              "a bead's slide runs the lag past its end and no longer");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 2620ULL, .numbers = &numbers);
    cli_check((numbers.reveal_top == FIXED_ONE) &&
                  (numbers.lag_top == EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &claim.reveal_top,
                                                 .time_ms = 2620ULL - AUTOHIDE_LAG_MS)),
              "in the lag past the end the reveal is whole, its lagged number catching up");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 2900ULL, .numbers = &numbers);
    cli_check(adjacent(numbers.reveal_top, FIXED_ONE) && adjacent(numbers.inset_top, FIXED_ONE) &&
                  adjacent(numbers.reveal_down, FIXED_ONE) && adjacent(numbers.reveal_tabs, 0),
              "as the reveal ends the capacity is taken and the controls are whole, the tabs row still away");
    cli_check((numbers.lag_top == numbers.reveal_top) && (numbers.lag_down == numbers.reveal_down),
              "at rest the lagged numbers are the reveals'");

    // the pointer leaves the part: a linger, then the part goes
    g_test_clock_ms = 3000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 400, .zone = AUTOHIDE_NONE,
               .over_parts = 0, .now_ms = clock_milliseconds());
    cli_check(claim.hide_deadline_ms == 3000ULL + AUTOHIDE_HIDE_DELAY_MS, "the pointer off the part begins the linger");
    g_test_clock_ms = 3100ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 30, .zone = AUTOHIDE_TOP,
               .over_parts = 1, .now_ms = clock_milliseconds());
    cli_check(claim.hide_deadline_ms == 0ULL, "the pointer back over the part ends the linger");
    g_test_clock_ms = 3200ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 400, .zone = AUTOHIDE_NONE,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 3700ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_NONE),
              "the linger up takes the part back");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 3700ULL, .numbers = &numbers);
    cli_check(adjacent(numbers.grown_top, FIXED_ONE) && (numbers.reveal_top > (9 * FIXED_ONE / 10)),
              "a part going goes as it grew");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 4100ULL, .numbers = &numbers);
    cli_check(adjacent(numbers.reveal_top, 0) && adjacent(numbers.grown_top, 0), "a slide later the part is away");

    // a pass through the band: the pointer moves fast across it
    g_test_clock_ms = 5000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 60, .zone = AUTOHIDE_NONE,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 5010ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 20, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 5020ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 2, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    cli_check(claim.show_deadline_ms == 5020ULL + AUTOHIDE_SHOW_DELAY_MS,
              "a pointer passing fast has its rest begun again at each move");
    g_test_clock_ms = 5030ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 1, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 5100ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 1, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    cli_check(claim.show_deadline_ms == 5030ULL + AUTOHIDE_SHOW_DELAY_MS,
              "a pointer slowed retains its rest from the move it slowed at");

    // another edge's part waits for the displayed one to go
    g_test_clock_ms = 5400ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_TOP),
              "the rest up reveals the top again");
    g_test_clock_ms = 6000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 790, .zone = AUTOHIDE_BOTTOM,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 6300ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_NONE) && (claim.waiting == AUTOHIDE_BOTTOM),
              "a rest at the foot sends the top away and waits");
    g_test_clock_ms = 6300ULL + AUTOHIDE_ANIMATION_MS;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_BOTTOM),
              "a slide later the foot's part comes");
    cli_check(claim.pulled_bottom == 500, "the foot's slat is pulled from the rest");

    // the controls come the whole way down as the pointer slows in their corner
    g_test_clock_ms = 7000ULL;
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &claim, .on = 0, .now_ms = clock_milliseconds());
    cli_check(!claim.autohidden && (claim.displayed == AUTOHIDE_NONE), "the claim let go takes every part back");
    g_test_clock_ms = 7000ULL;
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &claim, .on = 1, .now_ms = clock_milliseconds());
    g_test_clock_ms = 7900ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 600, .y = 300, .zone = AUTOHIDE_NONE,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 8000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 950, .y = 10, .zone = AUTOHIDE_CONTROLS,
               .over_parts = 0, .now_ms = clock_milliseconds());
    cli_check((claim.preview_deadline_ms == 8000ULL + (2ULL * AUTOHIDE_TRAIL_WINDOW_MS)),
              "a pointer come fast into the controls' corner waits to settle");
    g_test_clock_ms = 8020ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 950, .y = 10, .zone = AUTOHIDE_CONTROLS,
               .over_parts = 0, .now_ms = clock_milliseconds());
    cli_check((claim.displayed == AUTOHIDE_CONTROLS),
              "a pointer slow in the controls' corner brings the controls at once, with no ghost");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 8120ULL, .numbers = &numbers);
    cli_check((numbers.reveal_down > 0) && (numbers.reveal_down < FIXED_ONE), "the controls slide down in one motion");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 8020ULL + AUTOHIDE_ANIMATION_MS,
               .numbers = &numbers);
    cli_check(adjacent(numbers.reveal_down, FIXED_ONE) && adjacent(numbers.controls_alpha, FIXED_ONE) &&
                  adjacent(numbers.reveal_top, 0),
              "the controls come the whole way down alone, the bar staying away");
    g_test_clock_ms = 9000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 10, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 9300ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_TOP),
              "the bar comes under the controls without waiting for them to go");
    EMBED_CALL(autohide_still_table.leave, AutohideStillCfg, .claim = &claim, .now_ms = clock_milliseconds());
    cli_check((claim.show_deadline_ms == 0ULL) && (claim.zone_now == AUTOHIDE_NONE),
              "the pointer gone out of the window leaves nothing waiting on its rest");
    g_test_clock_ms = 10000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 2, .y = 300, .zone = AUTOHIDE_LEFT,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 10016ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 4, .y = 301, .zone = AUTOHIDE_LEFT,
               .over_parts = 0, .now_ms = clock_milliseconds());
    cli_check(claim.show_deadline_ms == 10000ULL + AUTOHIDE_SHOW_DELAY_MS,
              "a resting hand's tremor in the band retains the rest going");
    EMBED_CALL(autohide_still_table.leave, AutohideStillCfg, .claim = &claim, .now_ms = clock_milliseconds());
    cli_check((claim.show_deadline_ms == 10000ULL + AUTOHIDE_SHOW_DELAY_MS) && (claim.show_zone == AUTOHIDE_LEFT),
              "a pointer gone out of the window through an edge's band retains that edge's rest");
    g_test_clock_ms = 10300ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.waiting == AUTOHIDE_LEFT),
              "the rest retained past the edge sends the bar away first");
    g_test_clock_ms = 10300ULL + AUTOHIDE_ANIMATION_MS;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_LEFT),
              "a slide later the edge's part comes");

    // less motion asked for: a slide is at once where it is bound, a part's rest still counted before it comes
    EMBED_CALL(autohide_still_table.init, AutohideStillCfg, .claim = &claim, .now_ms = clock_milliseconds());
    EMBED_CALL(autohide_still_table.still, AutohideStillCfg, .claim = &claim, .still = 1,
               .now_ms = clock_milliseconds());
    g_test_clock_ms = 10000ULL;
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &claim, .on = 1, .now_ms = clock_milliseconds());
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 10000ULL, .numbers = &numbers);
    cli_check((numbers.claim == FIXED_ONE) &&
                  !EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim, .time_ms = 10000ULL),
              "less motion asked for, the claim is whole at once");
    g_test_clock_ms = 10100ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 10, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 10100ULL + AUTOHIDE_SHOW_DELAY_MS;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_TOP),
              "the pointer's rest still reveals the bar");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 10100ULL + AUTOHIDE_SHOW_DELAY_MS,
               .numbers = &numbers);
    cli_check((numbers.reveal_top == FIXED_ONE) && (numbers.inset_top == FIXED_ONE) &&
                  !EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim,
                              .time_ms = 10100ULL + AUTOHIDE_SHOW_DELAY_MS),
              "and the bar and its capacity are there at once");
    cli_check((numbers.lag_top == numbers.reveal_top), "less motion asked for, no lag");
    g_test_clock_ms = 11000ULL;
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &claim, .on = 0, .now_ms = clock_milliseconds());
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 11000ULL, .numbers = &numbers);
    cli_check((numbers.claim == 0) && (numbers.reveal_top == 0) &&
                  !EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim, .time_ms = 11000ULL),
              "let go, every part is back at once");
    EMBED_CALL(autohide_still_table.still, AutohideStillCfg, .claim = &claim, .still = 0,
               .now_ms = clock_milliseconds());
    g_test_clock_ms = 12000ULL;
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &claim, .on = 1, .now_ms = clock_milliseconds());
    cli_check(EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim, .time_ms = 12100ULL),
              "no longer asked for, the slides run");
    EMBED_CALL(autohide_still_table.still, AutohideStillCfg, .claim = &claim, .still = 1,
               .now_ms = clock_milliseconds());
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 12100ULL, .numbers = &numbers);
    cli_check((numbers.claim == FIXED_ONE) &&
                  !EMBED_CALL(autohide.moving, AutohideCfg, .autohide_read = &claim, .time_ms = 12100ULL),
              "asked for while a slide runs, it ends where it was bound");

    // a menu open holds the claim: the part displayed is while the pointer works in the menu, and no part comes
    g_test_clock_ms = 13000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 10, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 13400ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_TOP),
              "the rest up reveals the top before the menu");
    g_test_clock_ms = 13500ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 400, .zone = AUTOHIDE_NONE,
               .over_parts = 0, .menu_open = 1, .now_ms = clock_milliseconds());
    g_test_clock_ms = 14100ULL;
    cli_check(!EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .menu_open = 1,
                          .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_TOP),
              "the linger up with a menu open leaves the part located");
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 790, .zone = AUTOHIDE_BOTTOM,
               .over_parts = 0, .menu_open = 1, .now_ms = clock_milliseconds());
    cli_check(claim.show_deadline_ms == 0ULL, "a rest in a band with a menu open brings no part");
    g_test_clock_ms = 14700ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_NONE),
              "the menu closed, the linger takes the part back");

    // The tabs row is a claim of its own inside the work. Its zone is the band under the band of the head, a tabs row
    // deep. A rest there brings the row on its own reveal, and no bar
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 500, .y = 40) == AUTOHIDE_TABS,
              "the band under the head's is the tabs row's");
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 500, .y = 60) == AUTOHIDE_NONE,
              "below a tabs row's depth is no zone");
    cli_check((EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                          .controls_width = 106, .x = 500, .y = 80, .work_top = 70) == AUTOHIDE_TABS) &&
                  (EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                              .controls_width = 106, .x = 500, .y = 40, .work_top = 70) == AUTOHIDE_NONE),
              "the tabs' band moves down with the work's inside top as the bar comes out");
    g_test_clock_ms = 15000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 40, .zone = AUTOHIDE_TABS,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 15400ULL;
    cli_check(EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &claim, .time_ms = clock_milliseconds()) &&
                  (claim.displayed == AUTOHIDE_TABS),
              "the rest in the tabs' band reveals the tabs row");
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 16000ULL, .numbers = &numbers);
    cli_check(adjacent(numbers.reveal_tabs, FIXED_ONE) && adjacent(numbers.reveal_top, 0) &&
                  adjacent(numbers.inset_top, 0) && adjacent(numbers.reveal_down, 0),
              "a slide later the tabs row's reveal is whole and the bar, its inset and the controls stay away");
    // the ease out curve runs from 0 to one and rises
    cli_check((EMBED_CALL(autohide_share.ease_out, AutohideShareCfg, .share = 0) == 0) &&
                  (EMBED_CALL(autohide_share.ease_out, AutohideShareCfg, .share = FIXED_ONE) == FIXED_ONE) &&
                  (EMBED_CALL(autohide_share.ease_out, AutohideShareCfg, .share = FIXED_ONE / 4) <
                   EMBED_CALL(autohide_share.ease_out, AutohideShareCfg, .share = FIXED_ONE / 2)) &&
                  (EMBED_CALL(autohide_share.ease_out, AutohideShareCfg, .share = FIXED_ONE / 2) < FIXED_ONE),
              "the ease out curve runs from 0 to one and rises");
    // The slide of a bead ends the lag past its length. Its lagged number starts with the slide, and trails it on the
    // way. It reaches one as the slide ends
    Slide bead = {0, 0, 0ULL};
    g_test_clock_ms = 20000ULL;
    EMBED_CALL(autohide_target.slide_to, AutohideTargetCfg, .slide_out = &bead, .to = FIXED_ONE, .delay_ms = 0ULL,
               .time_ms = clock_milliseconds());
    const unsigned long long bead_end = EMBED_CALL(autohide_slide.slide_end_ms, AutohideSlideCfg, .slide = &bead,
                                                   .time_ms = 20000ULL, .curve = CURVE_BEAD);
    cli_check(bead_end == 20000ULL + AUTOHIDE_ANIMATION_MS + AUTOHIDE_LAG_MS,
              "a bead's slide ends the lag past its length");
    cli_check(EMBED_CALL(autohide_slide.slide_end_ms, AutohideSlideCfg, .slide = &bead, .time_ms = bead_end + 1ULL,
                         .curve = CURVE_BEAD) == 0ULL,
              "and past its end it runs no more");
    cli_check(adjacent(EMBED_CALL(autohide_slide.lag_at, AutohideSlideCfg, .slide = &bead, .time_ms = 20000ULL,
                                  .curve = CURVE_BEAD),
                       0),
              "the lagged number starts where the slide starts");
    cli_check(EMBED_CALL(autohide_slide.lag_at, AutohideSlideCfg, .slide = &bead, .time_ms = 20150ULL,
                         .curve = CURVE_BEAD) < EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &bead,
                                                           .time_ms = 20150ULL, .curve = CURVE_BEAD),
              "and trails the slide on the way");
    cli_check(adjacent(EMBED_CALL(autohide_slide.lag_at, AutohideSlideCfg, .slide = &bead, .time_ms = bead_end,
                                  .curve = CURVE_BEAD),
                       FIXED_ONE),
              "and reaches one as the bead's slide ends");
    // a press in the bar's band shows the bar at once: no rest, its reveal whole with no slide
    g_test_clock_ms = 30000ULL;
    EMBED_CALL(autohide_pointer.show_now, AutohidePointerCfg, .claim = &claim, .x = 500, .y = 10, .zone = AUTOHIDE_TOP,
               .over_parts = 0, .now_ms = clock_milliseconds());
    EMBED_CALL(autohide_state.numbers, AutohideStateCfg, .claim = &claim, .time_ms = 30000ULL, .numbers = &numbers);
    cli_check((claim.displayed == AUTOHIDE_TOP) && adjacent(numbers.reveal_top, FIXED_ONE),
              "a press in the bar's band shows the bar at once, its reveal whole with no slide");
    // a curve's table runs from 0 to one, a straight curve read half way is half, and a claim at rest ends no slide
    int table[EASE_STEPS + 1u];
    EMBED_CALL(autohide_table.ease_table_init, AutohideTableCfg, .table = table, .x1 = 0.0, .y1 = 0.0, .x2 = 1.0,
               .y2 = 1.0);
    cli_check((table[0] == 0) && (table[EASE_STEPS] == FIXED_ONE), "a curve's table runs from 0 to one");
    cli_check(EMBED_CALL(autohide_share.ease_table_read, AutohideShareCfg, .table_read = table, .share = 0) == 0,
              "a table read at the start is 0");
    cli_check(EMBED_CALL(autohide_share.ease_table_read, AutohideShareCfg, .table_read = table, .share = FIXED_ONE) ==
                  FIXED_ONE,
              "a table read at the end is one");
    cli_check(adjacent(EMBED_CALL(autohide_share.ease_table_read, AutohideShareCfg, .table_read = table,
                                  .share = FIXED_ONE / 2),
                       FIXED_ONE / 2),
              "a straight curve read half way is half");
    Autohide rested;
    EMBED_CALL(autohide_still_table.init, AutohideStillCfg, .claim = &rested, .now_ms = 40000ULL);
    cli_check(EMBED_CALL(autohide.animation_end_ms, AutohideCfg, .autohide_read = &rested, .time_ms = 40100ULL) ==
                  40100ULL,
              "a claim at rest ends no slide: the time asked is given back");
    // a work of one view has no tabs row, and the band under the head's is then no zone
    cli_check(EMBED_CALL(autohide_width.zone, AutohideWidthCfg, .width = 1000u, .height = 800u, .scale = 100,
                         .controls_width = 106, .x = 500, .y = 40, .single_view = 1) == AUTOHIDE_NONE,
              "a single view's band under the head's is no zone");
    // The controls come down in their corner. The pointer goes down onto their lower half, which is in the band of the
    // tabs row, and rests there. The controls stay
    Autohide corner;
    g_test_clock_ms = 50000ULL;
    EMBED_CALL(autohide_still_table.init, AutohideStillCfg, .claim = &corner, .now_ms = clock_milliseconds());
    EMBED_CALL(autohide_on.set, AutohideOnCfg, .claim = &corner, .on = 1, .now_ms = clock_milliseconds());
    g_test_clock_ms = 51000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &corner, .x = 980, .y = 6, .zone = AUTOHIDE_CONTROLS,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 51400ULL;
    (void)EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &corner, .time_ms = clock_milliseconds());
    cli_check(corner.displayed == AUTOHIDE_CONTROLS, "a rest in the corner brings the controls");
    g_test_clock_ms = 52000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &corner, .x = 940, .y = 40, .zone = AUTOHIDE_TABS,
               .over_parts = 1, .now_ms = clock_milliseconds());
    g_test_clock_ms = 53000ULL;
    (void)EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &corner, .time_ms = clock_milliseconds());
    cli_check(corner.displayed == AUTOHIDE_CONTROLS,
              "a rest on the controls in the tabs row's band keeps the controls");
    g_test_clock_ms = 54000ULL;
    EMBED_CALL(autohide_pointer.move, AutohidePointerCfg, .claim = &corner, .x = 500, .y = 40, .zone = AUTOHIDE_TABS,
               .over_parts = 0, .now_ms = clock_milliseconds());
    g_test_clock_ms = 54400ULL;
    (void)EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &corner, .time_ms = clock_milliseconds());
    g_test_clock_ms = 54400ULL + AUTOHIDE_ANIMATION_MS;
    (void)EMBED_CALL(autohide_state.step, AutohideStateCfg, .claim = &corner, .time_ms = clock_milliseconds());
    cli_check(corner.displayed == AUTOHIDE_TABS,
              "off the controls, a rest in the tabs row's band brings the row once the controls go");
    return cli_on_check();
}
