// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_body_test.c: the check of the bodies of the instances of a world, against numbers worked out by hand. A box of
// 8 by 8 pixels at a density of 2 has a mass of 128, which `phy_mass` reads. An impulse of 128 at its center gives it a
// speed of 1 and no spin. An impulse from two variables gives the speed of each.
//
// An impulse of 128 across, 4 pixels above the center, also turns the box. The inertia of the box is 128 * 128 / 12,
// and the spin is 512 over it, 0.375 radians in each step. Last, a density past its bound and a unit before a variable
// stop the read
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the cells of the tables of the games of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)

// the spin of the turned box, 0.375 radians in 16.16, and the reach of the check about it
#define CHECK_SPIN 24576
#define CHECK_SPIN_NEAR 64

static double s_cell[CHECK_CELL_DOUBLES];
static double s_cell_refused[CHECK_CELL_DOUBLES];
static Reddo2dGame s_game;
static Reddo2dGame s_game_refused;
static Reddo2dWorld s_world;

// The game of the bodies. A rock takes an impulse at its center in each step, and it keeps its mass. A stone takes an
// impulse from its variables. A wheel takes an impulse from a hit above its center
static const char s_text[] = "game bodies\n"
                             "atlas a a.atlas\n"
                             "object rock sprite_index a.rock mask_index a.rock density 2\n"
                             "object stone sprite_index a.rock mask_index a.rock density 2\n"
                             "object wheel sprite_index a.rock mask_index a.rock density 2\n"
                             "object hit sprite_index a.rock mask_index a.rock\n"
                             "variable rock weight 0\n"
                             "variable stone knock 128\n"
                             "variable stone lift -256\n"
                             "instance rock 100 40\n"
                             "instance stone 200 40\n"
                             "instance wheel 300 40\n"
                             "instance hit 300 36\n"
                             "step.rock physics_apply_impulse(px 128 0)\n"
                             "step.rock self.weight.set(self.phy_mass)\n"
                             "step.stone physics_apply_impulse(self.knock self.lift)\n"
                             "collision.wheel.hit physics_apply_impulse(px 128 0)\n";

// the sprite of the game: a rock of 1 frame, 8 pixels across and down, with its origin in its middle
static const Reddo2dSprite s_sprites[1] = {
    {"a.rock", 1u, 0, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4), REDDO2D_FIXED(4), EMBED_NULL, EMBED_NULL,
     EMBED_NULL},
};

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the text read into `game` with its tables in `cell` of `bytes`: the answer
static unsigned int read_of(const char *text, Reddo2dGame *game, double *cell, unsigned long long bytes)
{
    Reddo2dGameCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length_of(text),
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > bytes))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = cell, .game = game);
    return EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text), .game = game,
                      .owner = g_view_owner, .line_out = &line);
}

// the first row of the world whose object is `object`, REDDO2D_NONE where none
static unsigned int row_of(const char *object)
{
    const unsigned int index =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_game, .name = object));
    for (unsigned int row = 0u; row < s_world.count; row += 1u)
    {
        if (s_world.object[row] == index)
        {
            return row;
        }
    }
    return REDDO2D_NONE;
}

static void bodies_checked(void)
{
    cli_check(read_of(s_text, &s_game, s_cell, EMBED_SIZEOF(s_cell)) == REDDO2D_READ, "the game of the bodies reads");
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game, .sprites = s_sprites,
                         .sprites_count = 1u, .room_width = 400u, .room_height = 80u) == REDDO2D_READ,
              "the world of the bodies begins");
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    const unsigned int rock = row_of("rock");
    const unsigned int stone = row_of("stone");
    const unsigned int wheel = row_of("wheel");
    cli_check((rock != REDDO2D_NONE) && (s_world.variable[0][rock] == REDDO2D_FIXED(128)),
              "a box of 8 by 8 pixels at a density of 2 has a mass of 128");
    cli_check((s_world.hspeed[rock] == REDDO2D_FIXED(1)) && (s_world.vspeed[rock] == 0) &&
                  (s_world.phy_angular_velocity[rock] == 0) && (s_world.x[rock] == REDDO2D_FIXED(101)),
              "an impulse of 128 at the center gives a speed of 1 and no spin");
    cli_check((stone != REDDO2D_NONE) && (s_world.hspeed[stone] == REDDO2D_FIXED(1)) &&
                  (s_world.vspeed[stone] == REDDO2D_FIXED(-2)),
              "an impulse from two variables gives the speed of each");
    const embed_i32 spin = (wheel != REDDO2D_NONE) ? s_world.phy_angular_velocity[wheel] : 0;
    cli_check((s_world.hspeed[wheel] == REDDO2D_FIXED(1)) && (spin >= (CHECK_SPIN - CHECK_SPIN_NEAR)) &&
                  (spin <= (CHECK_SPIN + CHECK_SPIN_NEAR)),
              "an impulse 4 pixels above the center turns the box by 0.375 radians in each step");
    cli_check(read_of("game refused\nobject rock density 17\n", &s_game_refused, s_cell_refused,
                      EMBED_SIZEOF(s_cell_refused)) == REDDO2D_RANGE,
              "a density past REDDO2D_DENSITY_MOST stops the read");
    cli_check(read_of("game refused\nobject rock\nvariable rock knock 1\nstep.rock physics_apply_impulse(px self.knock "
                      "0)\n",
                      &s_game_refused, s_cell_refused, EMBED_SIZEOF(s_cell_refused)) == REDDO2D_UNKNOWN,
              "a unit before a value from a variable stops the read");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    bodies_checked();
    return cli_on_check();
}
