// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_lifting_check.c: the rows of theory/noise_catalog/NoiseCatalog/Tower.lean on the C of tower_lifting.h and
// tower_host.c. The Lean proves the inverse of the forward for every line of two values or more. These rows hold the
// model to the C, so that a change to either side shows here. Each line length up to CHECK_LENGTH also lifts and
// lowers a fixed walk of values on the C.
//
//     utils/test/includes/codecs/tower/tower_lifting_check.sh
#include "../../../../../includes/codecs/tower/tower_lifting.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_LENGTH 257u

static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

// one more than the line, since a line of one value reads the place past it
static int s_line[CHECK_LENGTH + 1u];
static int s_lifted[CHECK_LENGTH + 1u];

// the forward of the first `length` values of s_line into s_lifted, and 1 where the inverse gives them back
static int check_round(unsigned long long length)
{
    for (unsigned long long along = 0ULL; along < length; along += 1ULL)
    {
        s_lifted[along] = (int)tower_forward_at(s_line, 0ULL, 1ULL, length, along);
    }
    int back = 1;
    for (unsigned long long along = 0ULL; back && (along < length); along += 1ULL)
    {
        back = (tower_inverse_at(s_lifted, 0ULL, 1ULL, length, along) == (long long)s_line[along]);
    }
    return back;
}

// the floors that tower_floors plans for a line of `length` along the last axis
static unsigned int check_floors(unsigned long long length)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 1ULL, length};
    TowerFloors floors;
    tower_floors(extent, &floors);
    return floors.count;
}

int program_main(int count, char **words)
{
    (void)words;
    if (count != 1)
    {
        return 2;
    }
    // floorShift_one and floorShift_two: the floor of the quotient toward minus infinity, for either sign
    check_line("floor shift", "-7 by 1 is -4, -7 by 2 is -2, 7 by 1 is 3, -8 by 2 is -2",
               (tower_floor_shift(-7LL, 1u) == -4LL) && (tower_floor_shift(-7LL, 2u) == -2LL) &&
                   (tower_floor_shift(7LL, 1u) == 3LL) && (tower_floor_shift(-8LL, 2u) == -2LL));

    // Tower.lean's row: the high at 1 is 7 less the floor of 7 / 2, and the low at 0 is 3 plus the floor of 10 / 4
    static const int row[5] = {3, 7, 4, 9, 5};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_line, .src = row, .bytes = EMBED_SIZEOF(row));
    const int round = check_round(5ULL);
    check_line("forward", "the line 3, 7, 4, 9, 5 lifts to the lows 5, 6, 8 and the highs 4, 5",
               (s_lifted[0] == 5) && (s_lifted[1] == 6) && (s_lifted[2] == 8) && (s_lifted[3] == 4) &&
                   (s_lifted[4] == 5));
    check_line("inverse", "the inverse gives 3, 7, 4, 9, 5 back", round);

    // forward_reads_past_one: the line of one value reads the place past it. Each caller skips an extent below 2
    s_line[0] = 0;
    s_line[1] = 100;
    const long long past = tower_forward_at(s_line, 0ULL, 1ULL, 1ULL, 0ULL);
    s_line[1] = 0;
    check_line("one value", "with 100 past the line the forward gives 50, and with 0 past it 0",
               (past == 50LL) && (tower_forward_at(s_line, 0ULL, 1ULL, 1ULL, 0ULL) == 0LL));

    // inverse_forward on the C: each length from 2 up, over a fixed walk of values from -2^16 to 2^16 - 1
    unsigned long long state = 0x2545F4914F6CDD1DULL;
    int every = 1;
    for (unsigned long long length = 2ULL; length <= CHECK_LENGTH; length += 1ULL)
    {
        for (unsigned long long at = 0ULL; at < length; at += 1ULL)
        {
            state = (state * 6364136223846793005ULL) + 1442695040888963407ULL;
            s_line[at] = (int)(state >> 47u) - 65536;
        }
        every = every && check_round(length);
    }
    check_line("inverse", "each length from 2 to 257 gives its line back", every);

    // floors_le: an extent of at most 2^k reaches 1 within k floors
    check_line("floors", "extents 1, 2, 5, 1024 and 1025 take 0, 1, 3, 10 and 11 floors",
               (check_floors(1ULL) == 0u) && (check_floors(2ULL) == 1u) && (check_floors(5ULL) == 3u) &&
                   (check_floors(1024ULL) == 10u) && (check_floors(1025ULL) == 11u));
    check_line("floors", "an extent of 2^63 takes 63 floors, inside TOWER_FLOORS_MAX",
               (check_floors(1ULL << 63u) == 63u) && (63u < TOWER_FLOORS_MAX));

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  tower_lifting_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
