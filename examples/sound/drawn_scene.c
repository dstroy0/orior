// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// drawn_scene.c: the draws of a scene and the two orders of its values
#include "drawn_scene.h"

#include "memoria_operor/memoria_operor.h"

void drawn_scene_turned(ZetaTwister *twister, int *values, unsigned int count)
{
    for (unsigned int at = count; at > 1u; at -= 1u)
    {
        const unsigned int other = twister_below(twister, at);
        const int held = values[at - 1u];
        values[at - 1u] = values[other];
        values[other] = held;
    }
}

void drawn_scene_shuffled(const int *values, unsigned int count, unsigned int seed, int *shuffled)
{
    ZetaTwister twister;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = values, .bytes = (embed_word)count * EMBED_SIZEOF(int));
    twister_seed(&twister, seed);
    drawn_scene_turned(&twister, shuffled, count);
}

void drawn_scene(unsigned int period, unsigned int cycles, unsigned int swing, embed_u32 seed, int *values)
{
    const unsigned int half = cycles / 2u;
    int members[DRAWN_SCENE_CYCLES];
    ZetaTwister twister;
    twister_seed(&twister, seed);
    for (unsigned int phase = 0u; phase < period; phase += 1u)
    {
        for (unsigned int at = 0u; at < half; at += 1u)
        {
            // Explicit cast of a draw below the swing
            members[at] = 1 + (int)twister_below(&twister, swing);
            members[half + at] = -members[at];
        }
        if ((cycles % 2u) != 0u)
        {
            members[cycles - 1u] = 0;
        }
        drawn_scene_turned(&twister, members, cycles);
        for (unsigned int at = 0u; at < cycles; at += 1u)
        {
            values[phase + (at * period)] = members[at];
        }
    }
}
