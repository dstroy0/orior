// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slide_test.c: the check of Smooth scrolling. The rows of a list start where they stood, go nearer with each
// frame, and end at their places
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_slide.h"
#include "../cli/cli_check.h"

// the pixels of a row of the check
#define SLIDE_TEST_ROW 20

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static R2dSkeletonSlide s_slide;

// The pixels from the top of the first row to the top of the list now. They are below 0 where rows before the first
// row show
static int placed(void)
{
    const R2dSkeletonSlidePlace place =
        EMBED_CALL(r2d_skeleton_slide.place, R2dSkeletonSlideCfg, .slide_read = &s_slide, .row = SLIDE_TEST_ROW);
    cli_check((place.up >= 0) && (place.up < SLIDE_TEST_ROW), "the row at the top has a part on show");
    return (place.steps * SLIDE_TEST_ROW) + place.up;
}

static void scrolled(long long rows, unsigned long long now_ms)
{
    EMBED_CALL(r2d_skeleton_slide.moved, R2dSkeletonSlideCfg, .slide = &s_slide, .rows = rows, .row = SLIDE_TEST_ROW,
               .now_ms = now_ms);
}

static int stepped(unsigned long long now_ms)
{
    return EMBED_CALL(r2d_skeleton_slide.stepped, R2dSkeletonSlideCfg, .slide = &s_slide, .now_ms = now_ms);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check((placed() == 0) && !stepped(5ULL), "a list with no scroll stands still");
    scrolled(0LL, 1000ULL);
    cli_check(!stepped(1000ULL), "a scroll of no row has no slide");
    scrolled(3LL, 1000ULL);
    cli_check(placed() == -60, "after a scroll of three rows down, the rows start where they stood");
    int nearer = 1;
    int last = -60;
    unsigned long long now = 1000ULL;
    while (s_slide.moving && (now < 3000ULL))
    {
        now += 16ULL;
        const int step = stepped(now);
        const int place = placed();
        nearer = nearer && step && (place >= last) && (place <= 0);
        last = place;
    }
    cli_check(nearer && (now > 1200ULL) && (now < 1600ULL), "each frame brings the rows nearer to their places");
    cli_check((placed() == 0) && !stepped(now + 16ULL), "the last frame puts the rows at their places");
    scrolled(-2LL, 4000ULL);
    cli_check(placed() == 40, "after a scroll up, the rows also start where they stood");
    scrolled(-2LL, 4000ULL);
    cli_check(placed() == 80, "a second scroll goes on from where the rows stand");
    return cli_on_check();
}
