// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_state.c: the state of the Scene as a text (game_state.h). The lines go through the grammar of the statements of
// a game (includes/reddo/reddo2d/statement.h). The read counts the lines of the rows first. It then takes one temporary
// cell at that count, as the tree takes the states of its rows (game_tree.c)
#include "game_state.h"
#include "game_camera.h"
#include "game_options.h"
#include "game_snap.h"
#include "game_tool.h"
#include "game_tree.h"

#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the first words of the lines
#define STATE_TOOL "tool"
#define STATE_CAMERA "camera"
#define STATE_SNAP "snap"
#define STATE_OPTIONS "options"
#define STATE_EYES "eyes"
#define STATE_ROW "row"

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
static void state_put(VerbaLinea *out, double value)
{
    mmgr_line_put(out, " ");
    statement_value_put(out, value);
}

// the line of Grid and Snap onto `out`: its switches but that of the panel, and its values
static void state_snap_put(VerbaLinea *out)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    mmgr_line_put(out, STATE_SNAP);
    for (unsigned int at = 0u; at < R2D_SNAP_OPEN; at += 1u)
    {
        state_put(out, (double)snap.on[at]);
    }
    for (unsigned int at = 0u; at < R2D_SNAP_VALUES; at += 1u)
    {
        state_put(out, snap.value[at]);
    }
    mmgr_line_put(out, "\n");
}

void game_state_written(const R2dSceneStateCfg *args)
{
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, STATE_TOOL);
    state_put(out, (double)EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u));
    state_put(out, (double)EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u));
    state_put(out, (double)EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u));
    mmgr_line_put(out, "\n");
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (game_camera_place(&(GameCameraCfg){.x_out = &x, .y_out = &y, .zoom_out = &zoom}))
    {
        // a place of a room in 16.16 has 32 bits, which a double holds
        mmgr_line_put(out, STATE_CAMERA);
        state_put(out, (double)x);
        state_put(out, (double)y);
        state_put(out, (double)zoom);
        mmgr_line_put(out, "\n");
    }
    state_snap_put(out);
    mmgr_line_put(out, STATE_OPTIONS);
    for (unsigned int at = 0u; at < R2D_OPTIONS; at += 1u)
    {
        state_put(out, (double)EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = at));
    }
    mmgr_line_put(out, "\n");
    R2dGameTreeEyes eyes;
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    mmgr_line_put(out, STATE_EYES);
    state_put(out, (double)eyes.opened);
    mmgr_line_put(out, "\n");
    R2dGameTreeState state;
    for (unsigned int row = 0u; EMBED_CALL(r2d_game_tree.state, R2dGameTreeCfg, .at = row, .state_out = &state) != 0;
         row += 1u)
    {
        if (state.bits != 0u)
        {
            mmgr_line_put(out, STATE_ROW " ");
            mmgr_line_decimal(out, state.bits, 1u);
            mmgr_line_put(out, " ");
            mmgr_line_hex(out, state.id, 1u);
            mmgr_line_put(out, "\n");
        }
    }
}

// The `count` numbers after the first word of `words` into `value`. 1, or 0 where the line has another count or a word
// that is no number
static int state_numbers(const StatementWord *words, unsigned int words_count, double *value, unsigned int count)
{
    int reads = words_count == (count + 1u);
    for (unsigned int at = 0u; reads && (at < count); at += 1u)
    {
        reads = statement_number(words[at + 1u], &value[at]) == REDDO2D_READ;
    }
    return reads;
}

// the switches and the values of Grid and Snap put back
static void state_snap_read(const double *value)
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
static void state_tool_read(const double *value)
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

// A line of the state that is no row, put back. A line of another word or of other numbers changes nothing
static void state_line_read(StatementLine line)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    double value[R2D_SNAP_OPEN + R2D_SNAP_VALUES] = {0.0};
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count == 0u))
    {
        return;
    }
    if (statement_word_is(words[0], STATE_TOOL) && state_numbers(words, count, value, 3u))
    {
        state_tool_read(value);
    }
    else if (statement_word_is(words[0], STATE_CAMERA) && state_numbers(words, count, value, 3u))
    {
        game_camera_placed(&(GameCameraCfg){.place = value});
    }
    else if (statement_word_is(words[0], STATE_SNAP) &&
             state_numbers(words, count, value, R2D_SNAP_OPEN + R2D_SNAP_VALUES))
    {
        state_snap_read(value);
    }
    else if (statement_word_is(words[0], STATE_OPTIONS) && (count <= (R2D_OPTIONS + 1u)) &&
             state_numbers(words, count, value, count - 1u))
    {
        // a line with fewer numbers leaves each switch past them as it is
        for (unsigned int at = 0u; at < (count - 1u); at += 1u)
        {
            if ((value[at] > 0.0) != (EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = at) != 0))
            {
                game_options_switched(&(R2dSceneOptionsCfg){.at = at});
            }
        }
    }
    else if (statement_word_is(words[0], STATE_EYES) && state_numbers(words, count, value, 1u))
    {
        R2dGameTreeEyes eyes;
        EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
        if ((value[0] > 0.0) != (eyes.opened != 0u))
        {
            EMBED_CALL(r2d_game_tree.opened, R2dGameTreeCfg, .at = 0u);
        }
    }
}

// The line of a row into `state`. 1, or 0 where its states or its identity do not read
static int state_row_read(StatementLine line, R2dGameTreeState *state)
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

void game_state_read(const R2dSceneStateCfg *args)
{
    unsigned int rows = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = line.next;
        if (statement_begins(line, STATE_ROW))
        {
            rows += 1u;
        }
        else
        {
            state_line_read(line);
        }
    }
    R2dGameTreeState *const states =
        (rows != 0u)
            ? g_platform_guard->temporary_buf_alloc((size_t)rows * sizeof(R2dGameTreeState), g_game_editor_owner)
            : NULL;
    if (states == NULL)
    {
        return;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = line.next;
        count += (statement_begins(line, STATE_ROW) && state_row_read(line, &states[count])) ? 1u : 0u;
    }
    EMBED_CALL(r2d_game_tree.stated, R2dGameTreeCfg, .states = states, .count = count);
    g_platform_guard->buf_release(states, g_game_editor_owner);
}
