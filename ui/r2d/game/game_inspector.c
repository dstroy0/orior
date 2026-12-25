// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector.c: the calls of game_inspector.h, with the steps that only they take
#include "game_inspector.h"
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

// The UTF-16 units of the `bytes` bytes of UTF-8 at `text`. Each first byte of a character is one unit. A character of
// four bytes takes two units, and the three bytes that follow its first byte mark it
unsigned long long game_inspector_units(const char *text, unsigned long long bytes)
{
    unsigned long long units = 0ULL;
    unsigned long long at = 0ULL;
    while (at < bytes)
    {
        const unsigned long long firsts =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = bytes - at, .other = s_follows,
                       .other_cap = sizeof(s_follows) - 1u);
        units += firsts;
        at += firsts;
        const unsigned long long follows = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = bytes - at,
                                                      .other = s_follows, .other_cap = sizeof(s_follows) - 1u);
        units += (follows == 3ULL) ? 1ULL : 0ULL;
        at += follows;
    }
    return units;
}

// The bytes of the head of the section of the line that begins at `at` of the `length` bytes at `text`. They are the
// first word of the line, and its second word too where `named` is not 0. The gaps between the words stay
unsigned int game_inspector_head_bytes(const char *text, unsigned long long length, unsigned int at, int named)
{
    const char *const line = text + at;
    const unsigned long long room = length - at;
    unsigned long long bytes = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = room,
                                          .other = s_inspector_gaps, .other_cap = sizeof(s_inspector_gaps) - 1u);
    if (named)
    {
        bytes += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line + bytes, .cap = room - bytes,
                            .other = s_inspector_gaps, .other_cap = 2u);
        bytes += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line + bytes, .cap = room - bytes,
                            .other = s_inspector_gaps, .other_cap = sizeof(s_inspector_gaps) - 1u);
    }
    // a line is inside the text of a game, whose length is an unsigned int
    return (unsigned int)bytes;
}
