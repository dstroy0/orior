// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_code_test.c: the use of a field by hand, then the code of a made voice. The voice gets loud, it goes up by a
// fifth, and it stops. A louder copy of the recording must have the same code
#include "base/arith/arith.h"
#include "compute/instrument/sound_code/sound_code.h"
#include "platform/platform.h"

#define TEST_PLACE platform_place_g_program_owner
#define TEST_RATE 8000u
#define TEST_COUNT 16000u
#define TEST_TURN 6.283185307179586
#define TEST_HARMONICS 8u

static struct
{
    unsigned int checks;
    unsigned int failed;
} s_test;

static double s_voice[TEST_COUNT];
static double s_loud[TEST_COUNT];

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

static void test_check(int holds, const char *label)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, label);
    mmgr_line_ch(line, '\n');
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

static void test_use(void)
{
    // four frames in each state of two bits, and a third bit that is always 0
    unsigned char field[8u * 3u];
    unsigned int room[16];
    SoundCodeUse use;
    for (unsigned int frame = 0u; frame < 8u; frame += 1u)
    {
        // Explicit casts of single bits
        field[frame * 3u] = (unsigned char)(frame & 1u);
        field[(frame * 3u) + 1u] = (unsigned char)((frame >> 1u) & 1u);
        field[(frame * 3u) + 2u] = 0u;
    }
    sound_code_use(field, 8u, 3u, 2u, room, &use);
    test_check((use.states == 4u) && (use.entropy == 2.0) && (use.from_even == 0.0), "an even use of two bits");
    sound_code_use(field, 8u, 3u, 3u, room, &use);
    test_check((use.states == 4u) && (use.entropy == 2.0) && (use.from_even == 0.5), "a bit that never changes");
}

// Two seconds. The voice is at 120 Hz, then at 180 Hz, and the last quarter is a weak noise with no voice
static void test_voiced(void)
{
    unsigned int state = 1u;
    double phase = 0.0;
    for (unsigned int at = 0u; at < TEST_COUNT; at += 1u)
    {
        const int spoken = at < ((TEST_COUNT / 4u) * 3u);
        const double pitch = (at < (TEST_COUNT / 2u)) ? 120.0 : 180.0;
        phase += (TEST_TURN * pitch) / (double)TEST_RATE;
        state = (state * 1103515245u) + 12345u;
        const double noise = (((double)(state >> 16u) / 65536.0) - 0.5) * 0.002;
        double sum = 0.0;
        for (unsigned int one = 1u; one <= TEST_HARMONICS; one += 1u)
        {
            sum += arith_sin(phase * (double)one) / (double)one;
        }
        const double rise = 0.05 + ((0.2 * (double)at) / (double)TEST_COUNT);
        s_voice[at] = (spoken ? (sum * rise) : 0.0) + noise;
        s_loud[at] = 4.0 * s_voice[at];
    }
}

static void test_code(void)
{
    SoundCode code;
    SoundCode loud;
    unsigned int set[SOUND_CODE_SEGMENT] = {0u};
    int even = 1;
    unsigned int same = 0u;
    unsigned int high = 0u;
    unsigned int low = 0u;
    unsigned int quiet = 0u;
    const SoundCodeAnswer first = sound_code_made(s_voice, TEST_COUNT, TEST_RATE, EMBED_NULL, TEST_PLACE, &code);
    const SoundCodeAnswer second = sound_code_made(s_loud, TEST_COUNT, TEST_RATE, EMBED_NULL, TEST_PLACE, &loud);
    // a window of 256 samples, and a hop of 80
    test_check((first == SOUND_CODE_MADE) && (code.frames == (1u + ((TEST_COUNT - 256u) / 80u))),
               "the count of frames");
    for (unsigned int frame = 0u; (first == SOUND_CODE_MADE) && (frame < code.frames); frame += 1u)
    {
        const unsigned char *const bits = &code.segment[frame * SOUND_CODE_SEGMENT];
        const unsigned char *const sound = &code.prosody[frame * SOUND_CODE_PROSODY];
        for (unsigned int bit = 0u; bit < SOUND_CODE_SEGMENT; bit += 1u)
        {
            set[bit] += bits[bit];
        }
        for (unsigned int bit = 0u; bit < SOUND_CODE_PROSODY; bit += 1u)
        {
            same += ((second == SOUND_CODE_MADE) && (sound[bit] == loud.prosody[(frame * SOUND_CODE_PROSODY) + bit]))
                        ? 1u
                        : 0u;
        }
        // the second bit is the pitch, and the fourth is the voice
        low += (frame < 90u) ? sound[1] : 0u;
        high += ((frame >= 105u) && (frame < 145u)) ? sound[1] : 0u;
        quiet += (frame >= 152u) ? (unsigned int)(sound[0] + sound[3]) : 0u;
    }
    for (unsigned int bit = 0u; bit < SOUND_CODE_SEGMENT; bit += 1u)
    {
        even = even && (set[bit] == (code.frames / 2u));
    }
    test_check(even, "each segment bit is 1 on one half of the frames");
    test_check(same == (code.frames * SOUND_CODE_PROSODY), "a louder copy has the same prosody");
    test_check((high == 40u) && (low == 0u), "the pitch is above its median after the step up, and not before");
    test_check(quiet == 0u, "the frames with no voice are neither loud nor voiced");
    test_check(sound_code_made(s_voice, 200u, TEST_RATE, EMBED_NULL, TEST_PLACE, &loud) == SOUND_CODE_SHORT,
               "a recording shorter than a window has no code");
    sound_code_released(&code);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_use();
    test_voiced();
    test_code();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  sound_code: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
