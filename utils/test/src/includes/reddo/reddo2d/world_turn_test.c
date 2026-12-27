// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_turn_test.c: the check of the turn and the scale of the instances of a world. An `image_angle` gives its
// cosine and its sine at the write. A sum that leaves 16.16 takes whole turns off. A write of a scale keeps its value.
// The digest holds the turns only where the game can turn an instance, and the turn of a row moves with its row.
//
// The box of a mask takes the scale and then the turn, and it holds each turned corner, against numbers worked out by
// hand. A mask with a scale of 0 touches nothing, and a turn does not change a mass.
//
// A place from `self` takes both scales of `self` and then its turn, and the new instance takes the three. An impulse
// turns as the instance turns, and the root motion goes along the turn at the scale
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

// The game of the boxes: an instance of each scale and turn at one place. The thin one has no width, and the line has
// no width and a turn. Each counts its touches of the plain one, as the wide one does
static const char s_boxes_text[] = "game boxes\n"
                                   "atlas a a.atlas\n"
                                   "object plain sprite_index a.hero\n"
                                   "object mirror sprite_index a.hero image_xscale -1\n"
                                   "object wide sprite_index a.hero image_xscale 2\n"
                                   "object post sprite_index a.hero image_xscale 2 image_angle 90\n"
                                   "object thin sprite_index a.hero image_xscale 0\n"
                                   "object slant sprite_index a.hero image_angle 45\n"
                                   "object line sprite_index a.hero image_xscale 0 image_angle 45\n"
                                   "variable line touches 0\n"
                                   "variable thin touches 0\n"
                                   "variable wide touches 0\n"
                                   "instance plain 20 20\n"
                                   "instance mirror 20 20\n"
                                   "instance wide 20 20\n"
                                   "instance post 20 20\n"
                                   "instance thin 20 20\n"
                                   "instance slant 20 20\n"
                                   "instance line 20 20\n"
                                   "collision.line.plain self.touches.add(1)\n"
                                   "collision.thin.plain self.touches.add(1)\n"
                                   "collision.wide.plain self.touches.add(1)\n";

// The game of the ways. A post that is two times as wide and turns up makes an instance 3 pixels across. A hanger that
// is upside down makes one 3 pixels down. A ball that turns up takes an impulse across. A walker that is two times as
// wide and turns up walks by its root motion
static const char s_ways_text[] = "game ways\n"
                                  "atlas a a.atlas\n"
                                  "object post sprite_index a.hero image_xscale 2 image_angle 90\n"
                                  "object hanger sprite_index a.hero image_yscale -1\n"
                                  "object ball sprite_index a.hero image_angle 90\n"
                                  "object walker sprite_index a.walk root_motion true image_xscale 2 image_angle 90\n"
                                  "object one sprite_index a.hero\n"
                                  "object two sprite_index a.hero\n"
                                  "object still sprite_index a.hero\n"
                                  "instance post 20 20\n"
                                  "instance hanger 20 20\n"
                                  "instance ball 60 40\n"
                                  "instance walker 100 40\n"
                                  "create.post instance.create(one relative px 3 0)\n"
                                  "create.post instance.create(still px 5 6)\n"
                                  "create.hanger instance.create(two relative px 0 3)\n"
                                  "step.ball physics_apply_impulse(px 5 0)\n";

// The game of the masses. The ball and the tall one take an impulse as they come, and then another scale
static const char s_masses_text[] = "game masses\n"
                                    "atlas a a.atlas\n"
                                    "object ball sprite_index a.hero\n"
                                    "object tall sprite_index a.hero\n"
                                    "instance ball 20 20\n"
                                    "instance tall 60 20\n"
                                    "create.ball physics_apply_impulse(px 1 0)\n"
                                    "create.tall physics_apply_impulse(px 1 0)\n"
                                    "key.Right.pressed ball.image_xscale.set(2)\n"
                                    "key.Right.pressed tall.image_yscale.set(-3)\n";

// the root of each frame of the walk and of the next frame: each frame moves the root 4 pixels across
static const embed_i32 s_walk_roots[2][2] = {{0, REDDO2D_FIXED(4)}, {REDDO2D_FIXED(4), REDDO2D_FIXED(8)}};

// The sprites of the check, in the order of their names. The box of the hero goes 1 pixel left, 4 up and 3 right of its
// origin. The walk has the same box, 2 frames and a root motion, and it moves one frame in each step
static const Reddo2dSprite s_sprites[2] = {{"a.hero", 1u, 0, REDDO2D_FIXED(-1), REDDO2D_FIXED(-4), REDDO2D_FIXED(3),
                                            REDDO2D_FIXED(0), EMBED_NULL, EMBED_NULL, EMBED_NULL},
                                           {"a.walk", 2u, REDDO2D_FIXED(1), REDDO2D_FIXED(-1), REDDO2D_FIXED(-4),
                                            REDDO2D_FIXED(3), REDDO2D_FIXED(0), s_walk_roots, EMBED_NULL, EMBED_NULL}};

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
        (EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = s_cell, .game = &s_game);
    const unsigned int answer = EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length_of(text),
                                           .game = &s_game, .owner = g_view_owner, .line_out = &line);
    return (answer != REDDO2D_READ)
               ? answer
               : EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_world, .game = &s_game,
                            .sprites = s_sprites, .sprites_count = 2u, .room_width = 400u, .room_height = 80u);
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

// Two instances with values on their own lines. The rule of the create multiplies a value that the object gives
static const char s_placed_text[] = "game placed\n"
                                    "atlas a a.atlas\n"
                                    "object hero sprite_index a.hero image_xscale 3\n"
                                    "object still sprite_index a.hero\n"
                                    "instance hero 20 20 image_angle 90 image_yscale -2 image_alpha 0.5 depth 9\n"
                                    "instance still 40 20 image_xscale 2 visible false image_speed 0.5\n"
                                    "create.hero self.image_xscale.multiply(2)\n";

static void placed_checked(void)
{
    cli_check(begun(s_placed_text) == REDDO2D_READ, "the world of two instances with keys begins");
    const unsigned int hero = row_of("hero");
    const unsigned int still = row_of("still");
    cli_check(turn_is(hero, REDDO2D_FIXED(90), 0, REDDO2D_FIXED(1)) &&
                  (s_world.image_yscale[hero] == REDDO2D_FIXED(-2)) &&
                  (s_world.image_alpha[hero] == REDDO2D_FIXED(1) / 2) && (s_world.depth[hero] == REDDO2D_FIXED(9)),
              "an instance begins with the values of its line");
    cli_check(s_world.image_xscale[hero] == REDDO2D_FIXED(6),
              "the create of an instance runs after its values, and a value with no key is that of the object");
    cli_check((s_world.image_xscale[still] == REDDO2D_FIXED(2)) && turn_is(still, 0, REDDO2D_FIXED(1), 0) &&
                  ((s_world.flags[still] & REDDO2D_VISIBLE) == 0u) && ((s_world.flags[hero] & REDDO2D_VISIBLE) != 0u) &&
                  (s_world.image_speed[still] == REDDO2D_FIXED(1) / 2),
              "each instance has the values of its own line");
    cli_check(s_world.turns != 0u, "a turn of an instance line turns the draw on");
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

// whether the box of the mask of the first `object` has the edges given from its place, each in 16.16
static int box_is(const char *object, embed_i32 left, embed_i32 top, embed_i32 right, embed_i32 bottom)
{
    const unsigned int row = row_of(object);
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    const embed_i32 x = s_world.x[row];
    const embed_i32 y = s_world.y[row];
    PhysicsBox box = {0, 0, 0, 0, 0u};
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = &s_world, .row = row, .x = x, .y = y,
               .box_out = &box);
    return ((box.left - x) == left) && ((box.top - y) == top) && ((box.right - x) == right) &&
           ((box.bottom - y) == bottom);
}

// the mass of the body of the first `object`, in 16.16
static embed_i32 mass_of(const char *object)
{
    return EMBED_CALL(reddo2d_world.value, Reddo2dWorldCfg, .world_read = &s_world, .row = row_of(object),
                      .variable = REDDO2D_VARIABLE_PHY_MASS);
}

static void boxes_checked(void)
{
    cli_check(begun(s_boxes_text) == REDDO2D_READ, "the world of the boxes begins");
    cli_check(box_is("plain", REDDO2D_FIXED(-1), REDDO2D_FIXED(-4), REDDO2D_FIXED(3), 0),
              "a box with no scale and no turn is the box of the mask");
    cli_check(box_is("mirror", REDDO2D_FIXED(-3), REDDO2D_FIXED(-4), REDDO2D_FIXED(1), 0),
              "a scale of -1 mirrors the box across its origin");
    cli_check(box_is("wide", REDDO2D_FIXED(-2), REDDO2D_FIXED(-4), REDDO2D_FIXED(6), 0),
              "a scale of 2 across gives the box two times its width");
    cli_check(box_is("post", REDDO2D_FIXED(-4), REDDO2D_FIXED(-6), 0, REDDO2D_FIXED(2)),
              "a scale goes before the turn, and the box holds each turned corner");
    // the cosine and the sine of 45 degrees are 46341 in 16.16, and the corners take them times -5 to 3 and -7 to 1
    cli_check(box_is("slant", -231705, -324387, 139023, 46341), "a turn of 45 degrees gives the least box that holds "
                                                                "the mask");
    cli_check(box_is("thin", 0, REDDO2D_FIXED(-4), 0, 0), "a scale of 0 gives a box with no width");
    cli_check((mass_of("plain") == REDDO2D_FIXED(8)) && (mass_of("slant") == REDDO2D_FIXED(8)) &&
                  (mass_of("post") == REDDO2D_FIXED(16)),
              "a scale changes the mass of a body, and a turn does not");
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    cli_check((s_world.variable[0][row_of("thin")] == 0) && (s_world.variable[0][row_of("wide")] == REDDO2D_FIXED(1)),
              "a mask with no width touches nothing");
    cli_check(box_is("line", 0, REDDO2D_FIXED(-4), 0, 0) && (s_world.variable[0][row_of("line")] == 0),
              "a mask with a scale of 0 has no area at a turn too, and it touches nothing");
}

// whether the first `object` is at `x`, `y` in whole pixels
static int place_is(const char *object, int x, int y)
{
    const unsigned int row = row_of(object);
    return (row != REDDO2D_NONE) && (s_world.x[row] == REDDO2D_FIXED(x)) && (s_world.y[row] == REDDO2D_FIXED(y));
}

static void ways_checked(void)
{
    cli_check(begun(s_ways_text) == REDDO2D_READ, "the world of the ways begins");
    const unsigned int one = row_of("one");
    cli_check(place_is("one", 20, 14), "a place from self takes the scale of self and then its turn");
    cli_check(turn_is(one, REDDO2D_FIXED(90), 0, REDDO2D_FIXED(1)) && (s_world.image_xscale[one] == REDDO2D_FIXED(2)) &&
                  (s_world.image_yscale[one] == REDDO2D_FIXED(1)),
              "the new instance takes the scales and the turn of self");
    cli_check(place_is("two", 20, 17) && (s_world.image_yscale[row_of("two")] == REDDO2D_FIXED(-1)),
              "a place from self takes the scale of self down");
    cli_check(place_is("still", 5, 6) && turn_is(row_of("still"), 0, REDDO2D_FIXED(1), 0) &&
                  (s_world.image_xscale[row_of("still")] == REDDO2D_FIXED(1)),
              "an instance at a place of the room takes no scale and no turn of self");
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world);
    const unsigned int ball = row_of("ball");
    // the mass of the ball is 8, and 5 over it is 40960 in 16.16
    cli_check((s_world.hspeed[ball] == 0) && (s_world.vspeed[ball] == -40960),
              "an impulse across goes up on an instance that turns up");
    cli_check(place_is("walker", 100, 32), "the root motion goes along the turn at the scale");
}

static void masses_checked(void)
{
    cli_check(begun(s_masses_text) == REDDO2D_READ, "the world of the masses begins");
    cli_check((s_world.hspeed[row_of("ball")] != 0) && (mass_of("ball") == REDDO2D_FIXED(8)),
              "an impulse moves a ball, and its mass stays");
    pressed("Right");
    cli_check((mass_of("ball") == REDDO2D_FIXED(16)) && (mass_of("tall") == REDDO2D_FIXED(24)),
              "a write of a scale after an impulse changes the mass");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    turns_checked();
    placed_checked();
    digests_checked();
    boxes_checked();
    ways_checked();
    masses_checked();
    return cli_on_check();
}
