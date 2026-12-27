// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "cycle_shared.h"

static_assert((EMBED_SIZEOF(EngineProgramBlock) % 8u) == 0u, "cycle: the block is 64-bit words");
static_assert(EMBED_SIZEOF(EngineSignum) == 32u, "cycle: the block's signature is four words");

// every C lane opens with this: the launch that the kernel takes, and the lane that a program defines. The field
// launch.places is the words that a thread stores in shared memory. They are the file of a program, where its language
// arranges the file there. The resident kernel that runs the lanes is not in this prelude. Each language writes it
// after the lane, from its own ruleset (program_unit)
static const char s_prelude[] = R"CYCLE(
typedef unsigned int u32;
typedef unsigned long long u64;
typedef signed char s8;

struct CycleHot
{
    u64 next_lane;
    u64 launch_start;
    u64 finished;
    u64 checkins;
};

struct CycleCompiledLaunch
{
    const u32 *in[3];
    const u32 *index;
    const u32 *tables;
    u32 *out;
    u32 *error;
    u64 bodies[3];
    u64 count;
    CycleHot *hot;
    u64 *block;
    u64 ttl;
    u64 checkin_every;
    u64 launch_number;
    u64 places;
};

extern "C" __device__ void cycle_lane(const CycleCompiledLaunch *launch, u64 lane);
)CYCLE";

const char *cycle_prelude(void)
{
    return s_prelude;
}
