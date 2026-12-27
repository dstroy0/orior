// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// demo_test.c: the check of the two fighters of the demo, examples/reddo2d/demo.game, played without a window. The
// check makes the play of the demo and begins its world. Then it gives the keys of each round of the check and steps
// the world. After each step it reads the pushboxes of the two fighters. Two pushboxes must not stay over each other
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../../../includes/reddo/reddo2d/play.h"
#include "../../../ui/cli/cli_check.h"

// the path of the demo from the folder that the check runs in, build/reddo2d_test
#define DEMO_PATH "../../examples/reddo2d/demo.game"

// the width of the pushbox of a fighter in pixels, as the demo gives it
#define DEMO_PUSHBOX 24

// the overlap of two pushboxes in 16.16 that the check allows after a step, a little over the rest of the pushes
#define DEMO_OVER_ALLOWED REDDO2D_FIXED(1)

// the steps one after another at most that two pushboxes may stay over each other by more than DEMO_OVER_ALLOWED
#define DEMO_OVER_STEPS 4u

// the width in 16.16 of the wall of solid tiles at each side of the stage of the demo, stage.tmx
#define DEMO_WALL REDDO2D_FIXED(16)

// A key of a round: the step of the round that it goes down or up at, its name, and 1 where it goes down
typedef struct
{
    unsigned int step;
    const char *name;
    unsigned int down;
} DemoKey;

static Reddo2dPlay s_play;
static Reddo2dWorld s_world;
// the steps of the last round where a fighter, or a point of its ragdoll, was past a wall of the stage
static unsigned int s_past_walls;

// The keys of the replay of the demo window, the round that the harness plays (harness_reddo2d.py)
static const DemoKey s_replay[] = {
    {10u, "D", 1u},     {60u, "D", 0u},     {70u, "F", 1u},  {71u, "F", 0u},  {90u, "U", 1u},  {100u, "H", 1u},
    {101u, "H", 0u},    {130u, "U", 0u},    {140u, "G", 1u}, {141u, "G", 0u}, {180u, "R", 1u}, {181u, "R", 0u},
    {230u, "W", 1u},    {238u, "H", 1u},    {239u, "H", 0u}, {246u, "W", 0u}, {300u, "T", 1u}, {301u, "T", 0u},
    {330u, "Left", 1u}, {360u, "Left", 0u}, {362u, "K", 1u}, {363u, "K", 0u}, {420u, "S", 1u}, {425u, "G", 1u},
    {426u, "G", 0u},    {460u, "S", 0u},    {520u, "E", 1u}, {521u, "E", 0u}, {600u, "J", 1u}, {601u, "J", 0u},
};

// The two fighters walk into each other and hold their walk
static const DemoKey s_walks[] = {{10u, "D", 1u}, {10u, "Left", 1u}, {300u, "D", 0u}, {300u, "Left", 0u}};

// The two fighters walk into each other. Then player 2 jumps toward player 1 again and again, and lands over it
static const DemoKey s_jumps[] = {
    {10u, "D", 1u},   {10u, "Left", 1u}, {90u, "Up", 1u},  {91u, "Up", 0u},  {150u, "Up", 1u}, {151u, "Up", 0u},
    {210u, "Up", 1u}, {211u, "Up", 0u},  {270u, "Up", 1u}, {271u, "Up", 0u}, {330u, "D", 0u},  {330u, "Left", 0u},
};

// The two fighters walk into each other. Then each dashes and dodges into the other
static const DemoKey s_dashes[] = {
    {10u, "D", 1u},  {10u, "Left", 1u}, {80u, "R", 1u},  {81u, "R", 0u},  {140u, "I", 1u}, {141u, "I", 0u},
    {200u, "E", 1u}, {201u, "E", 0u},   {260u, "P", 1u}, {261u, "P", 0u}, {320u, "D", 0u}, {320u, "Left", 0u},
};

// The two fighters hold their walk into each other, and each throws each attack at the other in turn
static const DemoKey s_exchanges[] = {
    {10u, "D", 1u},  {10u, "Left", 1u},  {60u, "F", 1u},   {61u, "F", 0u},   {75u, "J", 1u},  {76u, "J", 0u},
    {100u, "G", 1u}, {101u, "G", 0u},    {130u, "K", 1u},  {131u, "K", 0u},  {170u, "H", 1u}, {171u, "H", 0u},
    {200u, "L", 1u}, {201u, "L", 0u},    {240u, "R", 1u},  {241u, "R", 0u},  {290u, "I", 1u}, {291u, "I", 0u},
    {340u, "T", 1u}, {341u, "T", 0u},    {390u, "O", 1u},  {391u, "O", 0u},  {440u, "W", 1u}, {441u, "W", 0u},
    {450u, "H", 1u}, {451u, "H", 0u},    {500u, "Up", 1u}, {501u, "Up", 0u}, {510u, "L", 1u}, {511u, "L", 0u},
    {600u, "D", 0u}, {600u, "Left", 0u},
};

// Player 1 walks player 2 back to the right wall and hits it there with each attack, again and again
static const DemoKey s_corner_right[] = {
    {10u, "D", 1u},  {40u, "F", 1u},  {41u, "F", 0u},  {80u, "G", 1u},  {81u, "G", 0u},  {130u, "H", 1u},
    {131u, "H", 0u}, {180u, "R", 1u}, {181u, "R", 0u}, {240u, "T", 1u}, {241u, "T", 0u}, {300u, "G", 1u},
    {301u, "G", 0u}, {350u, "R", 1u}, {351u, "R", 0u}, {410u, "T", 1u}, {411u, "T", 0u}, {470u, "H", 1u},
    {471u, "H", 0u}, {520u, "R", 1u}, {521u, "R", 0u}, {580u, "T", 1u}, {581u, "T", 0u}, {640u, "G", 1u},
    {641u, "G", 0u}, {700u, "R", 1u}, {701u, "R", 0u}, {760u, "T", 1u}, {761u, "T", 0u}, {900u, "D", 0u},
};

// Player 2 walks player 1 back to the left wall and hits it there with each attack, again and again
static const DemoKey s_corner_left[] = {
    {10u, "Left", 1u}, {40u, "J", 1u},  {41u, "J", 0u},  {80u, "K", 1u},  {81u, "K", 0u},  {130u, "L", 1u},
    {131u, "L", 0u},   {180u, "I", 1u}, {181u, "I", 0u}, {240u, "O", 1u}, {241u, "O", 0u}, {300u, "K", 1u},
    {301u, "K", 0u},   {350u, "I", 1u}, {351u, "I", 0u}, {410u, "O", 1u}, {411u, "O", 0u}, {470u, "L", 1u},
    {471u, "L", 0u},   {520u, "I", 1u}, {521u, "I", 0u}, {580u, "O", 1u}, {581u, "O", 0u}, {640u, "K", 1u},
    {641u, "K", 0u},   {700u, "I", 1u}, {701u, "I", 0u}, {760u, "O", 1u}, {761u, "O", 0u}, {900u, "Left", 0u},
};

// the first row of the world whose object is `object`, REDDO2D_NONE where none
static unsigned int row_of(const char *object)
{
    const unsigned int index =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_play.game, .name = object));
    for (unsigned int row = 0u; row < s_world.count; row += 1u)
    {
        if (s_world.object[row] == index)
        {
            return row;
        }
    }
    return REDDO2D_NONE;
}

// the world of the demo begun again: the answer
static unsigned int world_begun(void)
{
    return EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_play.game,
                      .sprites = s_play.scene.sprites, .sprites_count = s_play.scene.sprites_count,
                      .maps = (s_play.game.count.maps != 0u) ? s_play.map_list : EMBED_NULL);
}

// The overlap in 16.16 of the pushboxes of the rows `one` and `other` across, where their masks overlap down, else 0
static embed_i32 over_of(unsigned int one, unsigned int other)
{
    PhysicsBox first;
    PhysicsBox second;
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = &s_world, .x = s_world.x[one], .y = s_world.y[one],
               .row = one, .box_out = &first);
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = &s_world, .x = s_world.x[other],
               .y = s_world.y[other], .row = other, .box_out = &second);
    const embed_i32 apart = s_world.x[one] - s_world.x[other];
    const embed_i32 across = REDDO2D_FIXED(DEMO_PUSHBOX) - ((apart < 0) ? -apart : apart);
    const int down = (first.top < second.bottom) && (second.top < first.bottom);
    return (down && (across > 0)) ? across : 0;
}

// The line of the step `step` written: the place, the speed and the flags of each fighter, and their overlap
static void step_said(unsigned int step, unsigned int one, unsigned int other, embed_i32 over)
{
    char text[512];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "    step ");
    mmgr_line_decimal(&line, step, 1u);
    const unsigned int rows[2] = {one, other};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const unsigned int row = rows[at];
        mmgr_line_put(&line, (at == 0u) ? " p1 x " : " p2 x ");
        mmgr_line_decimal_signed(&line, s_world.x[row] / 256);
        mmgr_line_put(&line, " y ");
        mmgr_line_decimal_signed(&line, s_world.y[row] / 256);
        mmgr_line_put(&line, " hs ");
        mmgr_line_decimal_signed(&line, s_world.hspeed[row] / 256);
        mmgr_line_put(&line, " vs ");
        mmgr_line_decimal_signed(&line, s_world.vspeed[row] / 256);
        mmgr_line_put(&line, " f ");
        mmgr_line_decimal(&line, s_world.flags[row], 1u);
        mmgr_line_put(&line, " s ");
        mmgr_line_decimal(&line, s_world.sprite[row], 1u);
    }
    mmgr_line_put(&line, " over ");
    mmgr_line_decimal_signed(&line, over / 256);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = line.out,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// The place in 16.16 across of the row `row` or of a point of its ragdoll that is past a wall of the stage, else 0
static embed_i32 past_wall_of(unsigned int row)
{
    const embed_i32 high = s_world.room_width - DEMO_WALL;
    embed_i32 past = ((s_world.x[row] < DEMO_WALL) || (s_world.x[row] > high)) ? s_world.x[row] : 0;
    const unsigned int at = s_world.ragdoll[row];
    const unsigned int points =
        ((at != REDDO2D_NONE) && (s_world.ragdoll_live[at] != EMBED_NULL)) ? s_world.ragdolls[at].count : 0u;
    for (unsigned int point = 0u; (past == 0) && (point < points); point += 1u)
    {
        const embed_i32 x = s_world.ragdolls[at].x[point];
        past = ((x < DEMO_WALL) || (x > high)) ? x : 0;
    }
    return past;
}

// The line of the step `step` where the place `x` in 16.16 of the row `row` or of its ragdoll is past a wall
static void past_said(unsigned int step, unsigned int row, embed_i32 x)
{
    char text[256];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "    step ");
    mmgr_line_decimal(&line, step, 1u);
    mmgr_line_put(&line, " row ");
    mmgr_line_decimal(&line, row, 1u);
    mmgr_line_put(&line, " x ");
    mmgr_line_decimal_signed(&line, s_world.x[row] / 256);
    mmgr_line_put(&line, " past the wall at ");
    mmgr_line_decimal_signed(&line, x / 256);
    mmgr_line_put(&line, " strength ");
    mmgr_line_decimal_signed(&line, s_world.strength[row]);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = line.out,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// The round of `keys`, `count` of them, played for `steps` steps from the start of the demo. The answer is the most
// steps one after another that the two pushboxes stayed over each other by more than DEMO_OVER_ALLOWED. The steps
// where a fighter goes past a wall go into s_past_walls
static unsigned int round_played(const DemoKey *keys, unsigned int count, unsigned int steps)
{
    if (world_begun() != REDDO2D_READ)
    {
        return steps;
    }
    const unsigned int one = row_of("fighter.p1");
    const unsigned int other = row_of("fighter.p2");
    unsigned int next = 0u;
    unsigned int run = 0u;
    unsigned int most = 0u;
    for (unsigned int step = 0u; step < steps; step += 1u)
    {
        while ((next < count) && (keys[next].step == step))
        {
            EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = keys[next].name,
                       .down = keys[next].down);
            next += 1u;
        }
        (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
        const embed_i32 over = over_of(one, other);
        run = (over > DEMO_OVER_ALLOWED) ? (run + 1u) : 0u;
        most = (run > most) ? run : most;
        if (over > DEMO_OVER_ALLOWED)
        {
            step_said(step, one, other, over);
        }
        const unsigned int rows[2] = {one, other};
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            const embed_i32 past = past_wall_of(rows[at]);
            s_past_walls += (past != 0) ? 1u : 0u;
            if ((past != 0) && (s_past_walls <= 8u))
            {
                past_said(step, rows[at], past);
            }
        }
    }
    return most;
}

// The play of the demo made. A refusal is a failed check that names the file, the line and the reason
static unsigned int demo_made(void)
{
    const unsigned int made = EMBED_CALL(reddo2d_play.made, Reddo2dPlayCfg, .play = &s_play, .path = DEMO_PATH,
                                         .owner = g_view_owner, .scale = 1u);
    char text[REDDO2D_MAP_PATH_BYTES + 256u];
    VerbaLinea said = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&said, "the play of the demo reads");
    if (made != REDDO2D_READ)
    {
        mmgr_line_put(&said, ", not ");
        mmgr_line_put(&said, s_play.path);
        mmgr_line_ch(&said, ':');
        mmgr_line_decimal(&said, s_play.line, 1u);
        mmgr_line_put(&said, ": ");
        mmgr_line_put(&said, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = made, .game = 1u));
    }
    (void)mmgr_line_finish(&said);
    cli_check(made == REDDO2D_READ, text);
    return made;
}

static void rounds_checked(void)
{
    if (demo_made() != REDDO2D_READ)
    {
        return;
    }
    cli_check(world_begun() == REDDO2D_READ, "the world of the demo begins");
    cli_check(round_played(s_replay, EMBED_SIZEOF(s_replay) / EMBED_SIZEOF(s_replay[0]), 640u) <= DEMO_OVER_STEPS,
              "in the replay of the demo window, the pushboxes of the fighters do not stay over each other");
    cli_check(round_played(s_walks, EMBED_SIZEOF(s_walks) / EMBED_SIZEOF(s_walks[0]), 360u) <= DEMO_OVER_STEPS,
              "two fighters that walk into each other do not stay over each other");
    cli_check(round_played(s_jumps, EMBED_SIZEOF(s_jumps) / EMBED_SIZEOF(s_jumps[0]), 400u) <= DEMO_OVER_STEPS,
              "a fighter that jumps onto the other does not stay over it");
    cli_check(round_played(s_dashes, EMBED_SIZEOF(s_dashes) / EMBED_SIZEOF(s_dashes[0]), 400u) <= DEMO_OVER_STEPS,
              "a fighter that dashes or dodges into the other does not stay over it");
    cli_check(round_played(s_exchanges, EMBED_SIZEOF(s_exchanges) / EMBED_SIZEOF(s_exchanges[0]), 700u) <=
                  DEMO_OVER_STEPS,
              "two fighters that trade each attack at close range do not stay over each other");
    s_past_walls = 0u;
    (void)round_played(s_corner_right, EMBED_SIZEOF(s_corner_right) / EMBED_SIZEOF(s_corner_right[0]), 1000u);
    cli_check(s_past_walls == 0u, "a fighter hit again and again at the right wall stays inside the walls");
    s_past_walls = 0u;
    (void)round_played(s_corner_left, EMBED_SIZEOF(s_corner_left) / EMBED_SIZEOF(s_corner_left[0]), 1000u);
    cli_check(s_past_walls == 0u, "a fighter hit again and again at the left wall stays inside the walls");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    rounds_checked();
    return cli_on_check();
}
