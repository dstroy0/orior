// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// cuda_miner_context.cu: the buffers of one miner on the device, the front that all nonces share, and the report
#include "cuda_miner_device.h"

/** @brief Rotates right on the host, matching the device's funnel shift. */
static embed_u32 host_rotate_right(embed_u32 value, unsigned distance)
{
    return (value >> distance) | (value << (32u - distance));
}

/**
 * @brief Computes the part of the first block that is the same for every nonce.
 *
 * @param[in,out] parameters The launch parameters. This function fills their shared fields [BORROWS].
 * @note Runs once per launch, and not once per thread. Without it, every thread computes these three
 *       rounds and two schedule words identically. At fifteen hundred threads per SM, that is the
 *       same work across the whole device.
 * @note The nonce is message word three. Thus rounds zero through two read only words that no
 *       nonce touches. Schedule words sixteen and seventeen draw on none of it either. Word eighteen
 *       is the first that does.
 */
void miner_shared_front(CudaScanParameters *parameters)
{
    embed_u32 schedule[SHARED_SCHEDULE];

    schedule[0] = parameters->merkle_root_tail;
    schedule[1] = parameters->ntime;
    schedule[2] = parameters->nbits;
    schedule[3] = 0u; // The nonce, which no shared quantity depends on.
    schedule[4] = 0x80000000u;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000280u;

    for (unsigned slot = 16u; slot < SHARED_SCHEDULE; slot += 1u)
    {
        const embed_u32 back_fifteen = schedule[slot - 15u];
        const embed_u32 back_two = schedule[slot - 2u];
        const embed_u32 low =
            host_rotate_right(back_fifteen, 7u) ^ host_rotate_right(back_fifteen, 18u) ^ (back_fifteen >> 3u);
        const embed_u32 high = host_rotate_right(back_two, 17u) ^ host_rotate_right(back_two, 19u) ^ (back_two >> 10u);
        schedule[slot] = high + schedule[slot - 7u] + low + schedule[slot - 16u];
    }
    parameters->shared_schedule[0] = schedule[16];
    parameters->shared_schedule[1] = schedule[17];

    embed_u32 state_a = parameters->midstate[0];
    embed_u32 state_b = parameters->midstate[1];
    embed_u32 state_c = parameters->midstate[2];
    embed_u32 state_d = parameters->midstate[3];
    embed_u32 state_e = parameters->midstate[4];
    embed_u32 state_f = parameters->midstate[5];
    embed_u32 state_g = parameters->midstate[6];
    embed_u32 state_h = parameters->midstate[7];

    for (unsigned round = 0u; round < SHARED_ROUNDS; round += 1u)
    {
        const embed_u32 mix_high =
            host_rotate_right(state_e, 6u) ^ host_rotate_right(state_e, 11u) ^ host_rotate_right(state_e, 25u);
        const embed_u32 choose = state_g ^ (state_e & (state_f ^ state_g));
        const embed_u32 carry_one = state_h + mix_high + choose + s_round_constant[round] + schedule[round];
        const embed_u32 mix_low =
            host_rotate_right(state_a, 2u) ^ host_rotate_right(state_a, 13u) ^ host_rotate_right(state_a, 22u);
        const embed_u32 majority = (state_a & state_b) | (state_c & (state_a ^ state_b));

        state_h = state_g;
        state_g = state_f;
        state_f = state_e;
        state_e = state_d + carry_one;
        state_d = state_c;
        state_c = state_b;
        state_b = state_a;
        state_a = carry_one + mix_low + majority;
    }

    parameters->shared_state[0] = state_a;
    parameters->shared_state[1] = state_b;
    parameters->shared_state[2] = state_c;
    parameters->shared_state[3] = state_d;
    parameters->shared_state[4] = state_e;
    parameters->shared_state[5] = state_f;
    parameters->shared_state[6] = state_g;
    parameters->shared_state[7] = state_h;
}

CudaMinerContext *cuda_miner_create(embed_u32 found_limit)
{
    // The context lasts from its create to its destroy, which the caller holds past any call, on the persistent tier.
    // Explicit cast reads the cleared cell as the context, each of whose fields starts at zero or EMBED_NULL
    CudaMinerContext *const context = (CudaMinerContext *)platform_cell_cleared(
        1ULL, EMBED_SIZEOF(CudaMinerContext), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (context == nullptr)
    {
        return nullptr;
    }

    context->found_limit = found_limit;
    if (!platform_device_room_taken(EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, 1,
                                    (void **)&context->found_count))
    {
        platform_cell_released(context, platform_place_g_program_owner);
        return nullptr;
    }
    if (!platform_device_room_taken(found_limit * EMBED_SIZEOF(embed_u32), platform_place_g_program_owner, 1,
                                    (void **)&context->found_nonces))
    {
        platform_device_given(context->found_count, platform_place_g_program_owner);
        platform_cell_released(context, platform_place_g_program_owner);
        return nullptr;
    }
    if (!platform_device_room_taken(EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, 1,
                                    (void **)&context->anchor_survivors))
    {
        platform_device_given(context->found_nonces, platform_place_g_program_owner);
        platform_device_given(context->found_count, platform_place_g_program_owner);
        platform_cell_released(context, platform_place_g_program_owner);
        return nullptr;
    }
    return context;
}

void cuda_miner_destroy(CudaMinerContext *context)
{
    if (context == nullptr)
    {
        return;
    }
    platform_device_given(context->anchor_survivors, platform_place_g_program_owner);
    platform_device_given(context->found_nonces, platform_place_g_program_owner);
    platform_device_given(context->found_count, platform_place_g_program_owner);
    platform_cell_released(context, platform_place_g_program_owner);
}

unsigned long long cuda_miner_anchor_survivors(const CudaMinerContext *context)
{
    return (context != nullptr) ? context->last_anchor_survivors : 0ULL;
}

int cuda_miner_device_report(char *text, embed_word text_size)
{
    int device_count = 0;

    if ((!platform_device_counted(&device_count)) || (device_count == 0))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, text_size);
            mmgr_line_put(&buffer_line, "no CUDA device");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }

    PlatformDeviceFacts facts;
    if (!platform_device_facts_read(&facts))
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, text_size);
            mmgr_line_put(&buffer_line, "no CUDA device");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }

    {
        VerbaLinea buffer_line = mmgr_line_over(text, text_size);
        mmgr_line_put(&buffer_line, "compute ");
        mmgr_line_decimal(&buffer_line, facts.major, 1u);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_decimal(&buffer_line, facts.minor, 1u);
        mmgr_line_put(&buffer_line, ", ");
        mmgr_line_decimal(&buffer_line, facts.processors, 1u);
        mmgr_line_put(&buffer_line, " SMs");
        (void)mmgr_line_finish(&buffer_line);
    }
    return (int)facts.processors;
}
