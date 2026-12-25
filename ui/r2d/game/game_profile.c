// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_profile.c: the calls of game_profile.h, with the steps that only they take
#include "game_profile.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// the nanoseconds of the last digit of a time, a hundredth of a millisecond, and the count of them in a millisecond
#define GAME_PROFILE_DIGIT_NS 10000ULL

#define GAME_PROFILE_DIGITS 100ULL

// `value` of the row `row` as text into the GAME_PROFILE_NUMBER_BYTES of `text`: a time in milliseconds, or a count
void game_profile_number(unsigned int row, unsigned long long value, char *text)
{
    VerbaLinea line = mmgr_line_over(text, GAME_PROFILE_NUMBER_BYTES);
    if (row < REDDO2D_PROFILE_TIMES)
    {
        const unsigned long long digits = value / GAME_PROFILE_DIGIT_NS;
        mmgr_line_decimal(&line, digits / GAME_PROFILE_DIGITS, 1u);
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, digits % GAME_PROFILE_DIGITS, 2u);
    }
    else
    {
        mmgr_line_decimal(&line, value, 1u);
    }
    (void)mmgr_line_finish(&line);
}

unsigned long long game_profile_value(const GameProfileRing *ring, unsigned int row, unsigned int at)
{
    const unsigned int place = (ring->next + R2D_GAME_EDITOR_SAMPLES - ring->count + at) % R2D_GAME_EDITOR_SAMPLES;
    const Reddo2dProfile *const frame = &ring->frame[place];
    return (row < REDDO2D_PROFILE_TIMES) ? frame->ns[row] : frame->count[row - REDDO2D_PROFILE_TIMES];
}

unsigned long long game_profile_most(const GameProfileRing *ring, unsigned int row)
{
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < ring->count; at += 1u)
    {
        const unsigned long long value = game_profile_value(ring, row, at);
        most = (value > most) ? value : most;
    }
    return most;
}
