// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_turn_test.c: the check of the turn and the scale of the instances of a world. An `image_angle` gives its
// cosine and its sine at the write. A sum that leaves 16.16 takes whole turns off. A write of a scale keeps its value.
// The digest holds the turns only where the game can turn an instance, and the turn of a row moves with its row
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the game of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dGame s_game;
static Reddo2dWorld s_world;

// The game of the turns: a hero near the end of the range of 16.16 turns on by 10 degrees at a press of Right. A press
// of Down destroys it, and the row of the other instance then comes first
static const char s_text[] = "game turn\n"
                             "atlas a a.atlas\n"
                             "object hero sprite_index a.hero image_angle 32767\n"
                             "object still sprite_index a.hero\n"
                             "instance hero 20 20\n"
                             "instance still 40 20\n"
                             "key.Right.pressed hero.image_angle.add(10)\n"
                             "key.Left.pressed hero.image_xscale.set(2.5)\n"
                             "key.Left.pressed hero.image_yscale.set(-0.5)\n"
                             "key.Down.pressed hero.destroy\n";

// The game of one instance with a quarter turn, and the same game with a turn of 0. Then a game whose rule alone turns
// an instance
static const char s_quarter_text[] = "game quarter\natlas a a.atlas\nobject hero sprite_index a.hero image_angle 90\n"
                                     "instance hero 20 20\n";
static const char s_flat_text[] = "game quarter\natlas a a.atlas\nobject hero sprite_index a.hero image_angle 0\n"
                                  "instance hero 20 20\n";
static const char s_ruled_text[] = "game quarter\natlas a a.atlas\nobject hero sprite_index a.hero\n"
                                   "instance hero 20 20\nkey.Right.pressed hero.image_angle.set(deg -90)\n";

// the sprite of the check, whose box goes 1 pixel left, 4 up and 3 right of its origin
static const Reddo2dSprite s_sprites[1] = {
    {"a.hero", 1u, 0, REDDO2D_FIXED(-1), REDDO2D_FIXED(-4), REDDO2D_FIXED(3), REDDO2D_FIXED(0), NULL, NULL, NULL}};

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the text read into the game of the check, and the world begun from it: the answer
static unsigned int begun(const char *text)
{
    Reddo2dGameCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length_of(text),
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > sizeof(s_cell)))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    const unsigned int answer = EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text),
                                           .game = &s_game, .owner = g_view_owner, .line_out = &line);
    return (answer != REDDO2D_READ)
               ? answer
               : EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                            .sprites = s_sprites, .sprites_count = 1u, .room_width = 400u, .room_height = 80u);
}

// one step of the world with a press of the key `key`
static void pressed(const char *key)
{
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = key, .down = 1u);
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_world, .name = key, .down = 0u);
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

// whether the row `row` has the turn `angle`, with the cosine `cosine` and the sine `sine`, each in 16.16
static int turn_is(unsigned int row, embed_i32 angle, embed_i32 cosine, embed_i32 sine)
{
    return (row != REDDO2D_NONE) && (s_world.image_angle[row] == angle) && (s_world.turn_cosine[row] == cosine) &&
           (s_world.turn_sine[row] == sine);
}

static void turns_checked(void)
{
    cli_check(begun(s_text) == REDDO2D_READ, "the world of the turns begins");
    cli_check(turn_is(row_of("still"), 0, REDDO2D_FIXED(1), 0),
              "an instance with no `image_angle` has a cosine of 1 and a sine of 0");
    cli_check(s_world.turns == 1u, "a game with an `image_angle` can turn an instance");
    pressed("Right");
    cli_check(s_world.image_angle[row_of("hero")] == REDDO2D_FIXED(17),
              "a turn of 32777 degrees leaves 16.16, and it loses 91 whole turns");
    pressed("Left");
    cli_check((s_world.image_xscale[row_of("hero")] == ((REDDO2D_FIXED(5)) / 2)) &&
                  (s_world.image_yscale[row_of("hero")] == -32768),
              "a write of a scale keeps its value");
    pressed("Down");
    cli_check((s_world.count == 1u) && (row_of("still") == 0u) && turn_is(0u, 0, REDDO2D_FIXED(1), 0),
              "the turn of a row moves with its row");
}

static void digests_checked(void)
{
    unsigned char quarter[REDDO2D_DIGEST_BYTES];
    unsigned char flat[REDDO2D_DIGEST_BYTES];
    cli_check((begun(s_quarter_text) == REDDO2D_READ) && turn_is(0u, REDDO2D_FIXED(90), 0, REDDO2D_FIXED(1)),
              "a turn of 90 degrees has a cosine of 0 and a sine of 1");
    cli_check(s_world.turns == 1u, "a game with a turn of 90 can turn an instance");
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_world, .digest_out = quarter);
    cli_check((begun(s_flat_text) == REDDO2D_READ) && (s_world.turns == 0u),
              "a game with a turn of 0 and no rule of `image_angle` turns no instance");
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_world, .digest_out = flat);
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = quarter, .other = flat, .bytes = REDDO2D_DIGEST_BYTES) != 0,
              "the digest holds the turns of a game that turns an instance");
    cli_check((begun(s_ruled_text) == REDDO2D_READ) && (s_world.turns == 1u),
              "a game whose rule writes `image_angle` can turn an instance");
    pressed("Right");
    cli_check(turn_is(0u, REDDO2D_FIXED(-90), 0, REDDO2D_FIXED(-1)),
              "a rule writes the turn in degrees, with its cosine and its sine");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    turns_checked();
    digests_checked();
    return cli_on_check();
}
