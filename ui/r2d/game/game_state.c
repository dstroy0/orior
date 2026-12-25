// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_state.c: the calls of game_state.h, with the steps that only they take
#include "game_state.h"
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

// the bytes of a line of a row: its word, its states and its identity, each with a blank or a line end after it
#define STATE_ROW_BYTES 32ULL

// the bytes of the other lines together, whose numbers are 35 at most
#define STATE_HEAD_BYTES 2048ULL

// the hex digits of an identity of 64 bits at most
#define STATE_DIGITS 16u

unsigned long long game_state_room(const R2dSceneStateCfg *args)
{
    (void)args;
    return STATE_HEAD_BYTES +
           ((unsigned long long)EMBED_CALL(r2d_game_tree.states, R2dGameTreeCfg, .at = 0u) * STATE_ROW_BYTES);
}

// a blank and the number `value` onto `out`
void game_state_put(VerbaLinea *out, double value)
{
    mmgr_line_put(out, " ");
    statement_value_put(out, value);
}

// the line of Grid and Snap onto `out`: its switches but that of the panel, and its values
void game_state_snap_put(VerbaLinea *out)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    mmgr_line_put(out, STATE_SNAP);
    for (unsigned int at = 0u; at < R2D_SNAP_OPEN; at += 1u)
    {
        game_state_put(out, (double)snap.on[at]);
    }
    for (unsigned int at = 0u; at < R2D_SNAP_VALUES; at += 1u)
    {
        game_state_put(out, snap.value[at]);
    }
    mmgr_line_put(out, "\n");
}

// The `count` numbers after the first word of `words` into `value`. 1, or 0 where the line has another count or a word
// that is no number
int game_state_numbers(const StatementWord *words, unsigned int words_count, double *value, unsigned int count)
{
    int reads = words_count == (count + 1u);
    for (unsigned int at = 0u; reads && (at < count); at += 1u)
    {
        reads = statement_number(words[at + 1u], &value[at]) == REDDO2D_READ;
    }
    return reads;
}

// the switches and the values of Grid and Snap put back
void game_state_snap_read(const double *value)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    for (unsigned int at = 0u; at < R2D_SNAP_OPEN; at += 1u)
    {
        if ((value[at] > 0.0) != (snap.on[at] != 0))
        {
            EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = at);
        }
    }
    for (unsigned int at = 0u; at < R2D_SNAP_VALUES; at += 1u)
    {
        EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = at, .value = value[R2D_SNAP_OPEN + at]);
    }
}

// the tool, and Center and Global, put back
void game_state_tool_read(const double *value)
{
    if ((value[0] >= 0.0) && (value[0] < (double)R2D_SCENE_TOOLS))
    {
        // the number is one of the six tools, as tested
        EMBED_CALL(r2d_scene_tool.used, R2dSceneToolCfg, .tool = (unsigned int)value[0]);
    }
    if ((value[1] > 0.0) != (EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u) != 0))
    {
        EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    }
    if ((value[2] > 0.0) != (EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u) != 0))
    {
        EMBED_CALL(r2d_scene_tool.globalizing, R2dSceneToolCfg, .tool = 0u);
    }
}

// The line of a row into `state`. 1, or 0 where its states or its identity do not read
int game_state_row_read(StatementLine line, R2dGameTreeState *state)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    double bits = 0.0;
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count != 3u) ||
        (statement_number(words[1], &bits) != REDDO2D_READ) || (bits < 0.0) ||
        (bits > (double)R2D_GAME_TREE_STATE_BITS) || (words[2].length > STATE_DIGITS))
    {
        return 0;
    }
    unsigned long long end = 0ULL;
    // the number of the states is a few bits, as tested
    *state = (R2dGameTreeState){.id = EMBED_CALL(text_at_size.hex, TextAtSizeCfg, .text = words[2].text, .at = 0ULL,
                                                 .size = words[2].length, .end = &end),
                                .bits = (unsigned int)bits};
    return end == words[2].length;
}
