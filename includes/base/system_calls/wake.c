// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// wake.c: the wakes on every system. A thread sleeps on a word's address through embed_word_wait until the word moves,
// and embed_word_wake wakes it (the files of the platform)
#include "system_calls.h"

typedef struct
{
    Wake *wake;
    embed_atomic_word_value seen;
    unsigned long long milliseconds;
} ThreadsSleepCtx;

// a sleep of `milliseconds` on the wake's word, ended early where the word moves off `seen`: 1 where it moved
static int wake_sleep(const ThreadsSleepCtx *args)
{
    // the word's wait takes nanoseconds, and a sleep past what they count sleeps with no end
    return EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &args->wake->generation, .old_value = args->seen,
                      .nanoseconds = (args->milliseconds < (EMBED_WAIT_INFINITE / 1000000ULL))
                                         ? (embed_u64)args->milliseconds * 1000000ULL
                                         : EMBED_WAIT_INFINITE);
}

int system_calls_wake_wait_for(const WakeCtx *args)
{
    return EMBED_CALL(
        wake_sleep, ThreadsSleepCtx, .wake = args->wake,
        .seen = EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &args->wake->generation),
        .milliseconds = args->milliseconds_u64);
}

int system_calls_wake_wait_seen_for(const WakeCtx *args)
{
    return EMBED_CALL(wake_sleep, ThreadsSleepCtx, .wake = args->wake, .seen = args->seen,
                      .milliseconds = args->milliseconds_u64);
}

unsigned int system_calls_wake_read(const WakeCtx *args)
{
    return (unsigned int)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                    .word = &args->wake->generation);
}

void system_calls_wake_wait_seen(const WakeCtx *args)
{
    // The word's wait compares the word with seen before it sleeps. Thus a wake that lands first ends it at once. The
    // sleep ends only when the word moves, and thus no timer checks it again.
    while (!EMBED_CALL(wake_sleep, ThreadsSleepCtx, .wake = args->wake, .seen = args->seen,
                       .milliseconds = EMBED_WAIT_INFINITE))
    {
        // a sleep that ends with the word still at seen sleeps again
    }
}

void system_calls_wake_all(const WakeCtx *args)
{
    (void)EMBED_CALL(embed_atomic_word_table.fetch_add, EmbedAtomicWordFetchAddCfg, .word = &args->wake->generation,
                     .value = 1u);
    EMBED_CALL(embed_word_wake, EmbedWordWakeCfg, .word = &args->wake->generation);
}
