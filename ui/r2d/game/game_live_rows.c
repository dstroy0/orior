// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_live_rows.c: the calls of game_live_rows.h, with the steps that only they take
#include "game_live_rows.h"
#include "base/arith/arith.h"
#include "base/system_calls/command_line_base.h"
#include "base/system_calls/command_line_base_calls.h"
#include "base/system_calls/query_internal.h"
#include "graphics/compositor/compositor.h"
#include "graphics/compositor/compositor_internal.h"
#include "program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "text/messages/messages.h"
#include "text/text.h"
#include "window/image.h"
#include "window/input_event.h"
#include "../console.h"
#include "../r2d_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// whether the row `row` takes a truth
int game_live_truth(unsigned int row)
{
    return (row == (LIVE_PLACES + REDDO2D_PLACEMENT_VISIBLE)) || (row == (LIVE_PLACES + REDDO2D_PLACEMENT_ACTIVE));
}

embed_i32 game_live_between(embed_i32 share, embed_i32 before, embed_i32 after)
{
    // the share is below 65536, and thus the place lies between two numbers of 32 bits
    return before + (embed_i32)((((embed_i64)after - before) * share) / REDDO2D_FIXED(1));
}
