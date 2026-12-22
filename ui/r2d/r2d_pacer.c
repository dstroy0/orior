// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_pacer.c: the pacer of r2d, on a thread of its own. It wakes the window at each refresh while a part moves, an
// animation plays or a game plays. Else it wakes the window at the next deadline of the chrome. The window gives it the
// next wake in one word at the end of each frame
#include "r2d.h"

// The word of the pacer for a wake at each refresh: the chrome moves or an animation plays. A word past it is a wait
// of its value less R2D_PACER_DELAYED milliseconds. The longest wait is R2D_PACER_LONGEST_MS, and the window then
// reads its deadlines again
#define R2D_PACER_REFRESH 1u
#define R2D_PACER_DELAYED 2u
#define R2D_PACER_LONGEST_MS 1000ULL
// the pause of the pacer where the system has no refresh to wait for
#define R2D_PAUSE_MS 16ULL

embed_atomic_word_value r2d_chrome_paced(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned long long playing = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    const int moving = r2d->game && EMBED_CALL(r2d_game_editor.moving, R2dGameEditorCfg, .key = NULL);
    if (r2d->chrome.autohide_moving || r2d->chrome.buttons_moving || (playing != 0ULL) || moving)
    {
        return R2D_PACER_REFRESH;
    }
    const unsigned long long now_ms = clock_milliseconds();
    unsigned long long deadlines[GUI_CHROME_WAKES];
    EMBED_CALL(gui_chrome.deadlines, GuiChromeCfg, .chrome_read = &r2d->chrome, .buttons_more_read = NULL,
               .deadlines_out = deadlines, .time_ms = now_ms);
    // the end of the rest of a tip is a deadline beside those of the chrome
    unsigned long long next_ms = EMBED_CALL(window_tip_read.deadline_ms, TipReadCfg, .tip_read = &r2d->tip);
    // the next frame of Preferences, while its window is open
    const unsigned long long preferences_ms = r2d_preferences_deadline_ms(args);
    next_ms =
        ((preferences_ms != 0ULL) && ((next_ms == 0ULL) || (preferences_ms < next_ms))) ? preferences_ms : next_ms;
    // the end of the rest on a row of a menu
    const unsigned long long rest_ms = menus_rest_due();
    next_ms = ((rest_ms != 0ULL) && ((next_ms == 0ULL) || (rest_ms < next_ms))) ? rest_ms : next_ms;
    for (unsigned int at = 0u; at < GUI_CHROME_WAKES; at += 1u)
    {
        if ((deadlines[at] != 0ULL) && ((next_ms == 0ULL) || (deadlines[at] < next_ms)))
        {
            next_ms = deadlines[at];
        }
    }
    if (next_ms == 0ULL)
    {
        return R2D_PACER_STILL;
    }
    // a deadline that passed waits the least, 1 millisecond
    const unsigned long long wait_ms = (next_ms > now_ms) ? (next_ms - now_ms) : 1ULL;
    return (embed_atomic_word_value)(((wait_ms < R2D_PACER_LONGEST_MS) ? wait_ms : R2D_PACER_LONGEST_MS) +
                                     R2D_PACER_DELAYED);
}

void r2d_paced(void *context)
{
    // Explicit cast reads the context as the state that the start gave
    R2d *const r2d = (R2d *)context;
    for (;;)
    {
        const embed_atomic_word_value paced =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->paced);
        if (paced == R2D_PACER_ENDED)
        {
            return;
        }
        if (paced == R2D_PACER_STILL)
        {
            (void)embed_word_wait(
                &(EmbedWordWaitCfg){.word = &r2d->paced, .old_value = paced, .nanoseconds = EMBED_WAIT_INFINITE});
            continue;
        }
        if (paced == R2D_PACER_REFRESH)
        {
            if (system_refresh_wait() == 0)
            {
                platform_paused(R2D_PAUSE_MS);
            }
            EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
            continue;
        }
        // A wait for the deadline, which a new word ends first. Where the word is the same at the end, the deadline
        // came: the word goes still and the window wakes. The wait is no longer than R2D_PACER_LONGEST_MS, far inside
        // the nanoseconds of a word
        (void)embed_word_wait(
            &(EmbedWordWaitCfg){.word = &r2d->paced,
                                .old_value = paced,
                                .nanoseconds = (embed_word)(paced - R2D_PACER_DELAYED) * (embed_word)1000000u});
        embed_atomic_word_value expected = paced;
        if (EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &r2d->paced,
                       .expected = &expected, .value = R2D_PACER_STILL))
        {
            EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
        }
    }
}

void r2d_pace_told(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const embed_atomic_word_value next = r2d_chrome_paced(args);
    const embed_atomic_word_value was =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->paced);
    if ((was != R2D_PACER_ENDED) && (was != next))
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->paced, .value = next);
        embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->paced});
    }
}
