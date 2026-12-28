// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_replace.c: the calls of game_replace.h, with the steps that only they take
#include "game_replace.h"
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

int game_replace_sent(const GameReplaceCfg *args)
{
    const GameReplace *const replace = args->replace;
    (void)EMBED_CALL(r2d_text.whole, R2dTextCfg, .key = args->key, .each = args->each, .context = args->context);
    if (!replace->ready)
    {
        return 0;
    }
    return EMBED_CALL(r2d_text.replaced, R2dTextCfg, .key = args->key, .text = replace->put, .length = replace->length,
                      .from = {replace->from_line, replace->from_column}, .to = {replace->to_line, replace->to_column},
                      .drag = args->drag);
}
