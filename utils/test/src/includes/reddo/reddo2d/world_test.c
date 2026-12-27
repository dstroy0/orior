// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_test.c: the check of the world of a game. The instances of the start come with their create events. An alarm
// runs its event at 0, a key that stays down moves an instance, and the frames of a sprite run its end. A collision
// takes a value off one instance and destroys the other. Then an event of the game makes a new one, and the view
// follows the hero inside the room. A button of a pad runs its event.
//
// The `image_xscale` of `self` mirrors a make from its place. A value comes from a variable of `self` or of the first
// instance of an object, and a multiply takes the product. A button of one pad runs on that pad alone.
//
// Two worlds with the same keys give the same digest at each step, and a world with other keys does not. The solid
// tiles of a room stop a solid instance and its speed. A walker pushes a stander through their pushboxes, at half its
// speed, and an instance with no pushbox walks through them.
//
// The root motion of a sprite moves an instance across. It moves between the frames and past the end of the loop, and
// a scale of -1 turns the move round. The world keeps the sounds that each step plays. Last, a make comes at the end of
// a limb, or at the contact of a collision
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/world.h"
#include "../../../ui/cli/cli_check.h"

// the cells of the tables of the games of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static double s_cell_walls[CHECK_CELL_DOUBLES];
static double s_cell_grown[CHECK_CELL_DOUBLES];
static double s_cell_pushes[CHECK_CELL_DOUBLES];
static double s_cell_roots[CHECK_CELL_DOUBLES];
static double s_cell_sounds[CHECK_CELL_DOUBLES];
static double s_cell_places[CHECK_CELL_DOUBLES];
static Reddo2dGame s_game;
static Reddo2dGame s_game_walls;
static Reddo2dGame s_game_grown;
static Reddo2dGame s_game_pushes;
static Reddo2dGame s_game_roots;
static Reddo2dGame s_game_sounds;
static Reddo2dGame s_game_places;

// The worlds of the check: the world of the hero, its twin, and another with other keys. The worlds of the walls, the
// grown grammar, the pushes, the root motion, the sounds and the places follow
static Reddo2dWorld s_world;
static Reddo2dWorld s_twin;
static Reddo2dWorld s_other;
static Reddo2dWorld s_walls;
static Reddo2dWorld s_grown;
static Reddo2dWorld s_pushes;
static Reddo2dWorld s_roots;
static Reddo2dWorld s_sounds;
static Reddo2dWorld s_places;

// the game of the hero
static const char s_text[] = "game check\n"
                             "view 100 80\n"
                             "speed 10\n"
                             "atlas a a.atlas\n"
                             "object actor\n"
                             "object actor.hero sprite_index a.hero\n"
                             "object rock sprite_index a.rock\n"
                             "variable actor.hero health 3\n"
                             "instance actor.hero 20 20\n"
                             "instance rock 60 20\n"
                             "create.actor.hero self.alarm.0.set(3)\n"
                             "alarm.0.actor.hero self.hspeed.set(px 2)\n"
                             "key.Right.down actor.hero.x.add(px 1)\n"
                             "collision.actor.hero.rock self.health.add(-1)\n"
                             "collision.actor.hero.rock other.destroy\n"
                             "step.actor.hero self.health.below(3) self.vspeed.set(1)\n"
                             "animation_end.actor.hero self.image_speed.set(0)\n"
                             "create view.follow(actor.hero)\n"
                             "step rock.number.below(1) instance.create(rock px 90 20)\n"
                             "pad.a.pressed actor.hero.y.set(px 5)\n";

// The game of the grown grammar: a fighter that faces left makes a punch from its place. It reads the place of a foe,
// halves its power each step, and moves on a press of the second pad alone
static const char s_grown_text[] = "game grown\n"
                                   "atlas a a.atlas\n"
                                   "object fighter sprite_index a.hero image_xscale -1\n"
                                   "object punch sprite_index a.rock\n"
                                   "object foe sprite_index a.rock\n"
                                   "variable fighter power 4\n"
                                   "variable fighter seen 0\n"
                                   "instance fighter 40 20\n"
                                   "instance foe 200 20\n"
                                   "create.fighter instance.create(punch relative px 10 -2)\n"
                                   "step.fighter self.seen.set(foe.x)\n"
                                   "step.fighter self.power.multiply(0.5)\n"
                                   "step.fighter self.power.below(self.seen) self.vspeed.set(self.power)\n"
                                   "pad.1.a.pressed fighter.x.add(px 3)\n";

// the game of the walls: a solid box that moves right into a wall
static const char s_walls_text[] = "game walls\n"
                                   "atlas a a.atlas\n"
                                   "object box sprite_index a.rock solid true hspeed 3\n"
                                   "instance box 20 20\n";

// The game of the pushes: a walker walks right into a stander, and their pushboxes push. A ghost with no pushbox walks
// left through both
static const char s_pushes_text[] = "game pushes\n"
                                    "atlas a a.atlas\n"
                                    "object walker sprite_index a.rock pushbox 8 hspeed 2\n"
                                    "object stander sprite_index a.rock pushbox 8\n"
                                    "object ghost sprite_index a.rock hspeed -2\n"
                                    "instance walker 20 20\n"
                                    "instance stander 40 20\n"
                                    "instance ghost 60 20\n";

// The game of the root motion: a strider and a mirror walk by their root motion, one to each side. A slider plays the
// same walk with no root motion, and it stays. A press of Right changes the sprite of the slider
static const char s_roots_text[] = "game roots\n"
                                   "atlas a a.atlas\n"
                                   "object strider sprite_index a.walk root_motion true\n"
                                   "object mirror sprite_index a.walk root_motion true image_xscale -1\n"
                                   "object slider sprite_index a.walk\n"
                                   "instance strider 100 20\n"
                                   "instance mirror 100 20\n"
                                   "instance slider 100 20\n"
                                   "key.Right.pressed slider.sprite_index.set(a.hero)\n";

// the root of each frame of the walk and of the next frame: the planted foot goes back 3 pixels each frame
static const embed_i32 s_walk_roots[4][2] = {{0, REDDO2D_FIXED(3)},
                                             {REDDO2D_FIXED(3), REDDO2D_FIXED(6)},
                                             {REDDO2D_FIXED(6), REDDO2D_FIXED(9)},
                                             {REDDO2D_FIXED(9), REDDO2D_FIXED(12)}};

// The sprites of the games, in the order of their names: a hero of 4 frames and a rock of 1, each 8 pixels across.
// Last is a walk of 4 frames with its root motion
static const Reddo2dSprite s_sprites[3] = {
    {"a.hero", 4u, REDDO2D_FIXED(1) / 2, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4), REDDO2D_FIXED(4),
     EMBED_NULL},
    {"a.rock", 1u, 0, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4), REDDO2D_FIXED(4), EMBED_NULL},
    {"a.walk", 4u, REDDO2D_FIXED(1) / 2, REDDO2D_FIXED(-4), REDDO2D_FIXED(-4), REDDO2D_FIXED(4), REDDO2D_FIXED(4),
     s_walk_roots},
};

// a grid of 8 by 8 tiles of 16 pixels with a wall at column 3, by rows and by columns
static unsigned char s_grid[64];
static unsigned char s_grid_down[64];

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

// the world begun from the game of the hero in a room of 400 by 80 pixels: the answer
static unsigned int begun(Reddo2dWorld *world)
{
    return EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = world, .game = &s_game, .sprites = s_sprites,
                      .sprites_count = 2u, .room_width = 400u, .room_height = 80u);
}

// `steps` steps of the world, with the key `Right` down where `down` is 1
static void stepped(Reddo2dWorld *world, unsigned int steps, unsigned int down)
{
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = world, .name = "Right", .down = down);
    for (unsigned int at = 0u; at < steps; at += 1u)
    {
        (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = world);
    }
}

// the first row of the world whose object is `object`, REDDO2D_NONE where none
static unsigned int row_of(const Reddo2dWorld *world, const char *object)
{
    const unsigned int index =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = world->game, .name = object));
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        if (world->object[row] == index)
        {
            return row;
        }
    }
    return REDDO2D_NONE;
}

static void start_checked(void)
{
    cli_check(read_of(s_text, &s_game, s_cell, EMBED_SIZEOF(s_cell)) == REDDO2D_READ, "the game of the hero reads");
    cli_check(begun(&s_world) == REDDO2D_READ, "the world begins");
    const unsigned int hero = row_of(&s_world, "actor.hero");
    cli_check((s_world.count == 2u) && (hero == 0u) && (s_world.x[hero] == REDDO2D_FIXED(20)) &&
                  (s_world.alarm[0][hero] == 3) && (s_world.variable[0][hero] == REDDO2D_FIXED(3)) &&
                  (s_world.sprite[hero] == 0u),
              "the instances of the start come with their values and their create events");
    cli_check((s_world.keys == 1u) && (s_world.view_follow == s_world.object[hero]),
              "the world finds the keys of its rules, and the create event of the game runs");
}

static void steps_checked(void)
{
    stepped(&s_world, 2u, 0u);
    const unsigned int hero = row_of(&s_world, "actor.hero");
    cli_check((s_world.alarm[0][hero] == 1) && (s_world.hspeed[hero] == 0), "an alarm counts down each step");
    stepped(&s_world, 1u, 0u);
    cli_check((s_world.alarm[0][hero] == -1) && (s_world.hspeed[hero] == REDDO2D_FIXED(2)) &&
                  (s_world.x[hero] == REDDO2D_FIXED(22)),
              "an alarm that comes to 0 runs its event before the motion of the step");
    stepped(&s_world, 1u, 1u);
    cli_check(s_world.x[hero] == REDDO2D_FIXED(25), "a key held moves an instance, and the motion adds its speed");
    cli_check((s_world.image_index[hero] == REDDO2D_FIXED(2)) && (s_world.image_speed[hero] == REDDO2D_FIXED(1)),
              "the frame of a sprite moves by the image speed times the speed of the sprite");
    stepped(&s_world, 16u, 1u);
    cli_check(s_world.image_speed[hero] == 0, "the frames of a sprite that pass its end run the end of the animation");
    const unsigned int rock = row_of(&s_world, "rock");
    cli_check((s_world.variable[0][hero] == REDDO2D_FIXED(2)) && (s_world.vspeed[hero] == REDDO2D_FIXED(1)),
              "a collision takes a value off the hero, and its step event sees the value");
    cli_check((s_world.count == 2u) && (rock == 1u) && (s_world.x[rock] == REDDO2D_FIXED(90)) &&
                  (s_world.id[rock] == 2u),
              "the collision destroys the rock, and the step of the game makes a new one after the rows that stay");
    cli_check(s_world.view_x == (s_world.x[hero] - REDDO2D_FIXED(50)), "the view keeps the hero in its middle");
    Reddo2dPads pads;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pads, .val = 0, .bytes = EMBED_SIZEOF(pads));
    pads.pads[1].pressed = 1u << GAMEPAD_SOUTH;
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_world, .pads = &pads);
    cli_check(s_world.y[hero] == REDDO2D_FIXED(6), "a press of a button of any pad runs its event");
}

static void digests_checked(void)
{
    (void)begun(&s_world);
    (void)begun(&s_twin);
    (void)begun(&s_other);
    unsigned int same = 1u;
    unsigned int other = 0u;
    for (unsigned int step = 0u; step < 30u; step += 1u)
    {
        unsigned char one[REDDO2D_DIGEST_BYTES];
        unsigned char two[REDDO2D_DIGEST_BYTES];
        unsigned char three[REDDO2D_DIGEST_BYTES];
        stepped(&s_world, 1u, step % 3u == 0u);
        stepped(&s_twin, 1u, step % 3u == 0u);
        stepped(&s_other, 1u, step % 4u == 0u);
        EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_world, .digest_out = one);
        EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_twin, .digest_out = two);
        EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_other, .digest_out = three);
        same &=
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = two, .bytes = REDDO2D_DIGEST_BYTES) == 0) ? 1u : 0u;
        other |= (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = three, .bytes = REDDO2D_DIGEST_BYTES) != 0)
                     ? 1u
                     : 0u;
    }
    cli_check(same == 1u, "two worlds with the same keys give the same digest at each step");
    cli_check(other == 1u, "a world with other keys gives another digest");
}

static void grown_checked(void)
{
    cli_check(read_of(s_grown_text, &s_game_grown, s_cell_grown, EMBED_SIZEOF(s_cell_grown)) == REDDO2D_READ,
              "the game of the grown grammar reads");
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_grown, .game = &s_game_grown,
                         .sprites = s_sprites, .sprites_count = 2u, .room_width = 400u,
                         .room_height = 80u) == REDDO2D_READ,
              "the world of the grown grammar begins");
    const unsigned int fighter = row_of(&s_grown, "fighter");
    const unsigned int punch = row_of(&s_grown, "punch");
    cli_check((punch != REDDO2D_NONE) && (s_grown.x[punch] == REDDO2D_FIXED(30)) &&
                  (s_grown.y[punch] == REDDO2D_FIXED(18)) && (s_grown.image_xscale[punch] == REDDO2D_FIXED(-1)),
              "the `image_xscale` of `self` mirrors a relative make, and the new instance takes that `image_xscale`");
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_grown);
    cli_check((s_grown.variable[1][fighter] == REDDO2D_FIXED(200)) &&
                  (s_grown.variable[0][fighter] == REDDO2D_FIXED(2)),
              "a value comes from the first instance of an object, and a multiply takes the product");
    cli_check(s_grown.vspeed[fighter] == REDDO2D_FIXED(2), "a condition and an action take values of `self`");
    Reddo2dPads pads;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &pads, .val = 0, .bytes = EMBED_SIZEOF(pads));
    pads.pads[0].pressed = 1u << GAMEPAD_SOUTH;
    const embed_i32 x = s_grown.x[fighter];
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_grown, .pads = &pads);
    cli_check(s_grown.x[fighter] == x, "a press of another pad does not run the event of one pad");
    pads.pads[0].pressed = 0u;
    pads.pads[1].pressed = 1u << GAMEPAD_SOUTH;
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_grown, .pads = &pads);
    cli_check(s_grown.x[fighter] == (x + REDDO2D_FIXED(3)), "a press of its pad runs the event of one pad");
}

static void walls_checked(void)
{
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_grid[(at * 8u) + 3u] = 1u;
        s_grid_down[24u + at] = 1u;
    }
    const PhysicsTiles tiles = {.solid = s_grid,
                                .solid_down = s_grid_down,
                                .columns = 8u,
                                .rows = 8u,
                                .width = REDDO2D_FIXED(16),
                                .height = REDDO2D_FIXED(16)};
    cli_check(read_of(s_walls_text, &s_game_walls, s_cell_walls, EMBED_SIZEOF(s_cell_walls)) == REDDO2D_READ,
              "the game of the walls reads");
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_walls, .game = &s_game_walls,
                         .sprites = s_sprites, .sprites_count = 2u, .tiles = &tiles) == REDDO2D_READ,
              "the world of the walls begins");
    for (unsigned int step = 0u; step < 20u; step += 1u)
    {
        (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_walls);
    }
    cli_check((s_walls.x[0] == REDDO2D_FIXED(44)) && (s_walls.hspeed[0] == 0),
              "a solid instance stops at the edge of a solid tile, and its speed across stops");
}

static void pushes_checked(void)
{
    cli_check(read_of(s_pushes_text, &s_game_pushes, s_cell_pushes, EMBED_SIZEOF(s_cell_pushes)) == REDDO2D_READ,
              "the game of the pushes reads");
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_pushes, .game = &s_game_pushes,
                         .sprites = s_sprites, .sprites_count = 2u, .room_width = 400u,
                         .room_height = 80u) == REDDO2D_READ,
              "the world of the pushes begins");
    const unsigned int walker = row_of(&s_pushes, "walker");
    const unsigned int stander = row_of(&s_pushes, "stander");
    const unsigned int ghost = row_of(&s_pushes, "ghost");
    for (unsigned int step = 0u; step < 19u; step += 1u)
    {
        (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_pushes);
    }
    const embed_i32 walked = s_pushes.x[walker];
    const embed_i32 stood = s_pushes.x[stander];
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_pushes);
    const embed_i32 gap = s_pushes.x[stander] - s_pushes.x[walker];
    cli_check((s_pushes.x[stander] > REDDO2D_FIXED(40)) && (gap <= REDDO2D_FIXED(8)) && (gap >= (REDDO2D_FIXED(8) - 3)),
              "a walker pushes a stander, and their pushboxes rest with less than 4/65536 of a pixel over");
    const embed_i32 walker_moved = s_pushes.x[walker] - walked;
    const embed_i32 stander_moved = s_pushes.x[stander] - stood;
    cli_check((walker_moved - stander_moved <= 1) && (stander_moved - walker_moved <= 1) &&
                  (walker_moved >= (REDDO2D_FIXED(1) - 1)) && (walker_moved <= REDDO2D_FIXED(1)),
              "in each step of a push, the walker and the stander each move by half the speed of the walker");
    cli_check(s_pushes.x[ghost] == REDDO2D_FIXED(20), "an instance with no pushbox walks through the pushboxes");
}

static void roots_checked(void)
{
    cli_check(read_of(s_roots_text, &s_game_roots, s_cell_roots, EMBED_SIZEOF(s_cell_roots)) == REDDO2D_READ,
              "the game of the root motion reads");
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_roots, .game = &s_game_roots,
                         .sprites = s_sprites, .sprites_count = 3u, .room_width = 400u,
                         .room_height = 80u) == REDDO2D_READ,
              "the world of the root motion begins");
    const unsigned int strider = row_of(&s_roots, "strider");
    const unsigned int mirror = row_of(&s_roots, "mirror");
    const unsigned int slider = row_of(&s_roots, "slider");
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_roots);
    cli_check((s_roots.x[strider] == (REDDO2D_FIXED(101) + (REDDO2D_FIXED(1) / 2))) &&
                  (s_roots.x[mirror] == (REDDO2D_FIXED(98) + (REDDO2D_FIXED(1) / 2))) &&
                  (s_roots.x[slider] == REDDO2D_FIXED(100)),
              "half a frame moves by half the root of the frame, and a scale of -1 moves the other way");
    for (unsigned int step = 0u; step < 8u; step += 1u)
    {
        (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_roots);
    }
    cli_check((s_roots.x[strider] == (REDDO2D_FIXED(113) + (REDDO2D_FIXED(1) / 2))) &&
                  (s_roots.image_index[strider] == (REDDO2D_FIXED(1) / 2)),
              "a frame past the end of the loop adds the root of the whole loop");
    const embed_i32 index = s_roots.image_index[slider];
    cli_check((s_roots.blend_ticks[slider] == 0) && (s_roots.sprite_previous[slider] == 2u) &&
                  (s_roots.image_index_previous[slider] == (index - (REDDO2D_FIXED(1) / 2))),
              "an instance keeps its sprite and its image index before the step, and no blend runs");
    stepped(&s_roots, 1u, 1u);
    cli_check((s_roots.sprite[slider] == 0u) && (s_roots.blend_sprite[slider] == 2u) &&
                  (s_roots.blend_index[slider] == index) && (s_roots.blend_ticks[slider] == REDDO2D_BLEND_TICKS),
              "a change of the sprite starts a blend from the sprite and the image index before the step");
    stepped(&s_roots, 1u, 1u);
    const embed_i32 left = s_roots.blend_ticks[slider];
    stepped(&s_roots, REDDO2D_BLEND_TICKS, 1u);
    cli_check((left == (REDDO2D_BLEND_TICKS - 1)) && (s_roots.blend_ticks[slider] == 0) &&
                  (s_roots.blend_sprite[slider] == 2u),
              "a blend goes one step on in each step, to 0");
}

// A game with two sounds, which plays both as the key `Right` goes down
static const char s_sounds_text[] = "game sounds\n"
                                    "view 32 24\n"
                                    "sound hit hit.wav\n"
                                    "sound clash clash.wav\n"
                                    "key.Right.pressed audio_play_sound(clash)\n"
                                    "key.Right.pressed audio_play_sound(hit)\n";

// The world keeps the sounds that a step plays, in their order, and the next step starts with none. A sound that the
// game does not name, and two sounds in one action, each stop the read
static void sounds_checked(void)
{
    cli_check(read_of(s_sounds_text, &s_game_sounds, s_cell_sounds, EMBED_SIZEOF(s_cell_sounds)) == REDDO2D_READ,
              "a game with sounds reads");
    cli_check((EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_sounds, .game = &s_game_sounds,
                          .sprites = s_sprites, .sprites_count = 2u) == REDDO2D_READ) &&
                  (s_sounds.sounds_played == 0u),
              "the world begins with no sound");
    stepped(&s_sounds, 1u, 1u);
    cli_check((s_sounds.sounds_played == 2u) && (s_sounds.sound_played[0] == 1u) && (s_sounds.sound_played[1] == 0u),
              "a step keeps the sounds that it plays, in their order");
    stepped(&s_sounds, 1u, 1u);
    cli_check(s_sounds.sounds_played == 0u, "the next step starts with no sound");
    cli_check(read_of("game sounds\nview 32 24\nsound hit hit.wav\nstep audio_play_sound(gone)\n", &s_game_sounds,
                      s_cell_sounds, EMBED_SIZEOF(s_cell_sounds)) == REDDO2D_NAME_UNKNOWN,
              "a sound that the game does not name stops the read");
    cli_check(read_of("game sounds\nview 32 24\nsound hit hit.wav\nstep audio_play_sound(hit hit)\n", &s_game_sounds,
                      s_cell_sounds, EMBED_SIZEOF(s_cell_sounds)) == REDDO2D_WORD_COUNT,
              "an action with two sounds stops the read");
}

// The game of the places: a hero that faces left makes a flash at the end of a limb that it does not have. A rock
// overlaps it, and their collision makes a spark at the contact
static const char s_places_text[] = "game places\n"
                                    "atlas a a.atlas\n"
                                    "object hero sprite_index a.rock image_xscale -1\n"
                                    "object rock sprite_index a.rock\n"
                                    "object flash sprite_index a.rock\n"
                                    "object spark sprite_index a.rock\n"
                                    "instance hero 20 20\n"
                                    "instance rock 26 22\n"
                                    "create.hero instance.create(flash bone raze.target.arm.front)\n"
                                    "collision.hero.rock instance.create(spark contact)\n";

// A make at a limb that `self` does not have comes at the place of `self`, and it faces as `self` does. A make at the
// contact comes at the middle of the overlap of the two masks. A contact outside a collision, and a bone with no
// instance, each stop the read
static void places_checked(void)
{
    cli_check(read_of(s_places_text, &s_game_places, s_cell_places, EMBED_SIZEOF(s_cell_places)) == REDDO2D_READ,
              "a game with places at a bone and at a contact reads");
    cli_check(EMBED_CALL(reddo2d_world.begun, Reddo2dWorldCfg, .world = &s_places, .game = &s_game_places,
                         .sprites = s_sprites, .sprites_count = 2u, .room_width = 400u,
                         .room_height = 80u) == REDDO2D_READ,
              "the world of the places begins");
    const unsigned int flash = row_of(&s_places, "flash");
    cli_check((flash != REDDO2D_NONE) && (s_places.x[flash] == REDDO2D_FIXED(20)) &&
                  (s_places.y[flash] == REDDO2D_FIXED(20)) && (s_places.image_xscale[flash] == REDDO2D_FIXED(-1)),
              "a make at a limb that self does not have comes at self, facing as self faces");
    (void)EMBED_CALL(reddo2d_world.stepped, Reddo2dWorldCfg, .world = &s_places);
    const unsigned int spark = row_of(&s_places, "spark");
    cli_check((spark != REDDO2D_NONE) && (s_places.x[spark] == REDDO2D_FIXED(23)) &&
                  (s_places.y[spark] == REDDO2D_FIXED(21)),
              "a make at the contact comes at the middle of the overlap of the two masks");
    cli_check(read_of("game places\nobject spark\nstep instance.create(spark contact)\n", &s_game_places, s_cell_places,
                      EMBED_SIZEOF(s_cell_places)) == REDDO2D_UNKNOWN,
              "a contact outside a collision stops the read");
    cli_check(read_of("game places\nobject spark\nstep instance.create(spark bone raze.target.arm.front)\n",
                      &s_game_places, s_cell_places, EMBED_SIZEOF(s_cell_places)) == REDDO2D_UNKNOWN,
              "a bone in an event with no instance stops the read");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    start_checked();
    steps_checked();
    digests_checked();
    grown_checked();
    walls_checked();
    pushes_checked();
    roots_checked();
    sounds_checked();
    places_checked();
    return cli_on_check();
}
