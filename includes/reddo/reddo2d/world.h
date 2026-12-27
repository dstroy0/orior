// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world.h: the world of a game, the instances of its objects as GameMaker runs them. The world keeps a table for each
// variable of an instance, at REDDO2D_INSTANCES rows, each number in 16.16.
//
// A step runs the systems in one order. The alarms come first, then the keys and the pads, and the step events. Then
// come the motion and the frames of the sprites, with their root motion. Then come the pushes of the pushboxes, the
// walls, the collisions, the tiles, and the events of the room and the view. Then the blend of each changed sprite
// starts, and each ragdoll moves toward its pose. Last, the step removes the instances that went, goes to the next
// room where a rule names one, and moves the view.
//
// A room is a map of the game, in the order of its `map` lines. Its size and its solid tiles are those of the map.
// Each object of its object layers whose type names an object comes as an instance. A move to another room ends
// each instance with no destroy event, as GameMaker ends the instances of a room that does not persist.
//
// The world reads the game and its maps, and it reads nothing else. The caller gives the sprites, the finished
// maps, the keys and the pads. The same inputs give the same steps, and the digest of a step shows it. The record of a
// world is the caller's, and the world takes no memory of its own (world.c, world_ragdoll.c)
#ifndef REDDO2D_WORLD_H
#define REDDO2D_WORLD_H
#include "../physics/physics.h"
#include "embed_dispatch_layout.h"
#include "game.h"
#include "live.h"
#include "map.h"
#include "pad.h"
#include "transform.h"

typedef struct Reddo2dWorldCfg Reddo2dWorldCfg;

// The keys that the events of a game can name, and the pairs of a collision in one step. Then the kinds of the
// events of an object. They are create, destroy, step and the eight alarms. Then they are the end of an animation,
// outside the room, outside the view, a tile, and the draw of the GUI
#define REDDO2D_KEYS 64u
#define REDDO2D_PAIRS 8192u
#define REDDO2D_WORLD_KINDS 16u
// the kind of the draw of the GUI among the runs of an object, the last of them
#define REDDO2D_WORLD_DRAW_GUI                                                                                         \
    (REDDO2D_EVENT_DRAW_GUI - REDDO2D_EVENT_ANIMATION_END + REDDO2D_EVENT_ALARM + REDDO2D_ALARMS)
_Static_assert(REDDO2D_WORLD_DRAW_GUI == (REDDO2D_WORLD_KINDS - 1u), "the draw of the GUI must be the last kind");

// the bytes of a digest of a world
#define REDDO2D_DIGEST_BYTES 32u

// The steps of the blend of the live limbs of an instance after a change of its sprite. The limbs go from the pose of
// the last sprite to the pose of the new sprite in these steps, 50 ms at 60 steps a second
#define REDDO2D_BLEND_TICKS 3

// The ragdolls that the instances of a world hold at once. Then the reach of an impulse from the place of `other`, in
// which a point takes the whole impulse. A point past it takes half
#define REDDO2D_RAGDOLLS 16u
#define REDDO2D_IMPULSE_REACH REDDO2D_FIXED(12)
_Static_assert(REDDO2D_LIVE_POINTS == PHYSICS_POINTS, "a ragdoll of the world must hold each point of a rig");
_Static_assert(REDDO2D_RAGDOLLS <= 32u, "the ragdolls in use must fit the bits of a word");
_Static_assert(REDDO2D_LIVE_REACHES == PHYSICS_REACHES, "a ragdoll of the world must take each reach of a rig");

// The bits of the flags of an instance: it is in the world, it draws, and the solid tiles stop it
#define REDDO2D_ALIVE 1u
#define REDDO2D_VISIBLE 2u
#define REDDO2D_SOLID 4u
// the bit of an instance that the bottom of a solid tile stopped in its last step
#define REDDO2D_LANDED 8u
// The bits of an instance that is not active, as Unity has them. The first is on where its own `active_self` is false.
// The second is on where that bit is on in the instance or in one above it. The third is on while its create event
// waits for the first time that the instance is active. Such an instance stays in the world. It runs no event, it does
// not move, it touches nothing, and it does not draw
#define REDDO2D_INACTIVE_SELF 16u
#define REDDO2D_INACTIVE 32u
#define REDDO2D_UNCREATED 64u
// whether an instance with the flags `flags_` is in the world and active
#define REDDO2D_ACTIVE(flags_) (((flags_) & (REDDO2D_ALIVE | REDDO2D_INACTIVE)) == REDDO2D_ALIVE)

// A sprite of a game as the caller gives it: its name, `<atlas>.<region>`, and the count of its frames. Then the
// frames that one step moves at an image speed of 1, in 16.16. Then the box of its first frame from its origin, in
// 16.16, without its right and bottom edges. Last, the root motion: for each frame, the place across of its root and
// of the root of the next frame, in 16.16. It is EMBED_NULL where the sprite has none.
//
// Then come the live limbs of the sprite, EMBED_NULL for a sprite of pixels. Last is the place of each frame among the
// frames of its live limbs. The caller gives the sprites in the order of their names
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int frames;
    embed_i32 speed;
    embed_i32 left;
    embed_i32 top;
    embed_i32 right;
    embed_i32 bottom;
    const embed_i32 (*root)[2];
    const Reddo2dLive *live;
    const unsigned int *live_frame;
} Reddo2dSprite;

// The first rule of a run of rules and the rule after its last, empty where both are the same
typedef struct
{
    unsigned short first;
    unsigned short end;
} Reddo2dRun;

_Static_assert(REDDO2D_EVENTS <= 65535u, "the place of a rule must fit a run");

// A world. It holds its game, its sprites, its maps, and the tiles of its room, EMBED_NULL where none. Then its
// instances, a table for each variable, with the count of the instances and the serial of the next. An instance also
// keeps its place, its sprite and its image index before the step. The blend of its live limbs keeps the sprite and the
// image index that it starts from, and the steps left. An instance that the game places at its start keeps the place of
// its placement for an editor, and REDDO2D_NONE stands for each other instance.
//
// The turn of the sprite of an instance is in degrees in 16.16. Its cosine and its sine are in 16.16 too, and the
// write of the turn works out the two.
//
// The strength and the damping of the ragdoll of an instance come next. Then come its
// angle and its spin, and its inverse mass and inverse inertia, as includes/reddo/physics gives them. Last is the place
// of its ragdoll, REDDO2D_NONE for none.
//
// The ragdolls follow, a bit for each ragdoll in use, and a bit for each ragdoll with a strength of 0. Then come a bit
// for each ragdoll that faces back across at the last step, and a bit for each that is upside down. Then come the live
// limbs that each one has its points from, and the inertia of its pose at the last step. A ragdoll whose sprite
// has other live limbs starts again at the pose of its sprite. Each ragdoll then keeps the place of each reach that an
// action sets for the next step, with a bit for each. Then come the place of each planted foot and a bit for each.
//
// Then the view, with its place and its size before the step, the room and the step. The sounds that the step plays
// come next, in their order, REDDO2D_SOUNDS_PLAYED at most. Last are the keys, and what the world works out once from
// its game. That is the objects that each object descends from, and the rules of each kind of each object. `turns` is 1
// where the game can turn an instance, and the digest then holds the turns.
//
// Then come the parents of the instances. `nested` is 1 where the game can give an instance a parent. The pass over
// the parents then runs, and the digest holds these tables. `parent` is the row of the parent, REDDO2D_NONE for none,
// and `children` is the count of the rows whose parent a row is. The skew of a row follows, in degrees in 16.16. Then
// come the cosine and the sine of its turn plus its skew, the way of the image down.
//
// `local` is the Transform of a row inside its parent, and `passed` is that of each row in the room at the last pass
// (transform.h, world_tree.c). Last are the tables that one pass needs
typedef struct
{
    const Reddo2dGame *game;
    const Reddo2dSprite *sprites;
    unsigned int sprites_count;
    const Reddo2dMap *const *maps;
    const PhysicsTiles *tiles;
    unsigned int count;
    unsigned int serial;
    unsigned int refused;
    unsigned int object[REDDO2D_INSTANCES];
    unsigned int id[REDDO2D_INSTANCES];
    unsigned int placement[REDDO2D_INSTANCES];
    unsigned int flags[REDDO2D_INSTANCES];
    embed_i32 x[REDDO2D_INSTANCES];
    embed_i32 y[REDDO2D_INSTANCES];
    embed_i32 xprevious[REDDO2D_INSTANCES];
    embed_i32 yprevious[REDDO2D_INSTANCES];
    embed_i32 hspeed[REDDO2D_INSTANCES];
    embed_i32 vspeed[REDDO2D_INSTANCES];
    embed_i32 gravity[REDDO2D_INSTANCES];
    embed_i32 gravity_direction[REDDO2D_INSTANCES];
    embed_i32 gravity_x[REDDO2D_INSTANCES];
    embed_i32 gravity_y[REDDO2D_INSTANCES];
    embed_i32 friction[REDDO2D_INSTANCES];
    unsigned int sprite[REDDO2D_INSTANCES];
    unsigned int mask[REDDO2D_INSTANCES]; // NOSONAR
    embed_i32 image_index[REDDO2D_INSTANCES];
    unsigned int sprite_previous[REDDO2D_INSTANCES];
    embed_i32 image_index_previous[REDDO2D_INSTANCES];
    unsigned int blend_sprite[REDDO2D_INSTANCES];
    embed_i32 blend_index[REDDO2D_INSTANCES];
    embed_i32 blend_ticks[REDDO2D_INSTANCES];
    embed_i32 image_speed[REDDO2D_INSTANCES];
    embed_i32 image_xscale[REDDO2D_INSTANCES];
    embed_i32 image_yscale[REDDO2D_INSTANCES];
    embed_i32 image_angle[REDDO2D_INSTANCES];
    embed_i32 turn_cosine[REDDO2D_INSTANCES];
    embed_i32 turn_sine[REDDO2D_INSTANCES];
    embed_i32 image_alpha[REDDO2D_INSTANCES];
    embed_i32 depth[REDDO2D_INSTANCES];
    embed_i32 strength[REDDO2D_INSTANCES];
    embed_i32 damping[REDDO2D_INSTANCES];
    embed_i32 phy_rotation[REDDO2D_INSTANCES];
    embed_i32 phy_angular_velocity[REDDO2D_INSTANCES];
    embed_i32 inverse_mass[REDDO2D_INSTANCES];
    embed_i32 inverse_inertia[REDDO2D_INSTANCES];
    unsigned int ragdoll[REDDO2D_INSTANCES];
    PhysicsRagdoll ragdolls[REDDO2D_RAGDOLLS];
    embed_u32 ragdolls_used;
    embed_u32 ragdolls_limp;
    embed_u32 ragdolls_across;
    embed_u32 ragdolls_down;
    const Reddo2dLive *ragdoll_live[REDDO2D_RAGDOLLS];
    embed_i64 ragdoll_inertia[REDDO2D_RAGDOLLS];
    embed_i32 reach_place[REDDO2D_RAGDOLLS][REDDO2D_LIVE_REACHES][2];
    embed_u32 reaches_set[REDDO2D_RAGDOLLS];
    embed_i32 plant_place[REDDO2D_RAGDOLLS][REDDO2D_LIVE_REACHES][2];
    embed_u32 reaches_planted[REDDO2D_RAGDOLLS];
    embed_i32 alarm[REDDO2D_ALARMS][REDDO2D_INSTANCES];
    embed_i32 variable[REDDO2D_VARIABLES][REDDO2D_INSTANCES];
    embed_i32 view_x;
    embed_i32 view_y;
    embed_i32 view_xprevious;
    embed_i32 view_yprevious;
    embed_i32 view_width;
    embed_i32 view_height;
    embed_i32 view_wprevious;
    embed_i32 view_hprevious;
    embed_i32 layer_x[REDDO2D_MAP_LAYERS];
    embed_i32 layer_y[REDDO2D_MAP_LAYERS];
    embed_i32 layer_xprevious[REDDO2D_MAP_LAYERS];
    embed_i32 layer_yprevious[REDDO2D_MAP_LAYERS];
    embed_i32 layer_hspeed[REDDO2D_MAP_LAYERS];
    embed_i32 layer_vspeed[REDDO2D_MAP_LAYERS];
    unsigned int view_follow;
    embed_i32 room_width;
    embed_i32 room_height;
    unsigned int room;
    unsigned int room_next;
    unsigned int ended;
    unsigned long long step;
    unsigned int sounds_played;
    unsigned int sound_played[REDDO2D_SOUNDS_PLAYED];
    unsigned int keys;
    char key[REDDO2D_KEYS][REDDO2D_CHAIN_BYTES];
    embed_u64 key_down;
    embed_u64 key_pressed;
    embed_u64 key_released;
    unsigned int number[REDDO2D_OBJECTS];
    embed_u32 kin[REDDO2D_OBJECTS][REDDO2D_OBJECTS / 32u];
    Reddo2dRun runs[REDDO2D_OBJECTS][REDDO2D_WORLD_KINDS];
    unsigned int object_sprite[REDDO2D_OBJECTS];
    unsigned int object_mask[REDDO2D_OBJECTS];
    unsigned int rule_sprite[REDDO2D_EVENTS];
    unsigned int rule_key[REDDO2D_EVENTS];
    unsigned int rule_flag[REDDO2D_EVENTS];
    unsigned int rule_layer[REDDO2D_EVENTS];
    embed_u32 touched[REDDO2D_INSTANCES];
    PhysicsBox boxes[REDDO2D_INSTANCES];
    PhysicsBox boxes_spare[REDDO2D_INSTANCES];
    PhysicsPair pairs[REDDO2D_PAIRS];
    unsigned int turns;
    unsigned int nested;
    unsigned int parent[REDDO2D_INSTANCES];
    unsigned int children[REDDO2D_INSTANCES];
    embed_i32 image_shear[REDDO2D_INSTANCES];
    embed_i32 rise_cosine[REDDO2D_INSTANCES];
    embed_i32 rise_sine[REDDO2D_INSTANCES];
    embed_i32 local[REDDO2D_TRANSFORM_VALUES][REDDO2D_INSTANCES];
    embed_i32 passed[REDDO2D_TRANSFORM_VALUES][REDDO2D_INSTANCES];
    unsigned int tree_rows[REDDO2D_INSTANCES];
    unsigned char tree_done[REDDO2D_INSTANCES];
} Reddo2dWorld;

// The world `world` begun from `game` and its `sprites_count` sprites `sprites`. The world works out what it needs
// from the game once. Its first room is the first of `maps`, the finished maps of the game in its order, which the
// caller keeps while the world lasts. With no maps, the room has the tiles `tiles`, EMBED_NULL for none, and is
// `room_width` by `room_height` pixels. Both at 0 give the size of the view.
//
// Then each instance of the start comes with its create event, and then each object of the first room. Last, the
// create event of the game runs. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_TABLE_FULL for more keys than REDDO2D_KEYS.
// - REDDO2D_NAME_UNKNOWN for an object of a map whose type names no object.
// - REDDO2D_RANGE for a map past 32767 pixels across or down, or an object of an isometric map that stands past 16.16.
//
// The line of the object of a refusal in its map goes into `line_out`, where it is not EMBED_NULL
unsigned int reddo2d_world_begun(const Reddo2dWorldCfg *args);
// The key `name` down where `down` is 1, else up. The next step sees the press or the release
void reddo2d_world_keyed(const Reddo2dWorldCfg *args);
// One step of `world`, with the pads `pads`, EMBED_NULL where none. The answer is 1 where the game ended, else 0
unsigned int reddo2d_world_stepped(const Reddo2dWorldCfg *args);
// An instance of `object` at `x` and `y` in 16.16, with its create event. The answer is its row, or REDDO2D_NONE
// where the table of instances is full, which `refused` counts
unsigned int reddo2d_world_created(const Reddo2dWorldCfg *args);
// The digest of `world_read`, from the instances, the view, the room, the ragdolls and the step, into `digest_out`. The
// turns of the instances join it where the game can turn an instance. The size of the view joins it where a rule
// changes that size
void reddo2d_world_digest(const Reddo2dWorldCfg *args);
// Whether each condition of the rule `rule` holds in `world_read` for the row `row` as `self`, REDDO2D_NONE for no
// instance. The answer is 1 where they hold, else 0. The call changes nothing, as the draw of the GUI reads it
unsigned int reddo2d_world_held(const Reddo2dWorldCfg *args);
// the value of the variable `variable` of the row `row` of `world_read`, in 16.16
embed_i32 reddo2d_world_value(const Reddo2dWorldCfg *args);
// The value of the action of the rule `rule` into `value_out`, from its source with the row `row` as `self`. The
// answer is 1, or 0 where its source names no instance in the world. The call changes nothing
unsigned int reddo2d_world_sourced(const Reddo2dWorldCfg *args);
// The box of the mask of the row `row` of `world_read` at the place `x`, `y` in 16.16, into `box_out`, as the
// collisions take it. The mask takes its scale and then its turn, and the box holds each turned corner
void reddo2d_world_boxed(const Reddo2dWorldCfg *args);
// Each ragdoll of `world` at the pose of its instance, at rest, with the limits of its joints. The call steps nothing.
// Thus the editor of a game draws the bodies of a world that does not step
void reddo2d_world_posed(const Reddo2dWorldCfg *args);
// The value `value` in 16.16 put into the variable `variable` of the row `row`, as an editor of a game that plays does.
// A new place is a jump: the place before the step goes along, and no frame draws the way. The ragdoll of the row and
// its planted feet go along whole, and each point keeps its speed. A row past the instances changes nothing
void reddo2d_world_put(const Reddo2dWorldCfg *args);

struct Reddo2dWorldCfg
{
    Reddo2dWorld *world;
    const Reddo2dWorld *world_read;
    const Reddo2dGame *game;
    const Reddo2dSprite *sprites;
    unsigned int sprites_count;
    const Reddo2dMap *const *maps;
    const PhysicsTiles *tiles;
    unsigned int room_width;
    unsigned int room_height;
    const char *name;
    unsigned int down;
    const Reddo2dPads *pads;
    unsigned int object;
    embed_i32 x;
    embed_i32 y;
    unsigned char *digest_out;
    unsigned int *line_out;
    unsigned int rule;
    unsigned int row;
    unsigned int variable;
    embed_i32 value;
    embed_i32 *value_out;
    PhysicsBox *box_out;
};

typedef struct
{
    unsigned int (*begun)(const Reddo2dWorldCfg *args);
    void (*keyed)(const Reddo2dWorldCfg *args);
    unsigned int (*stepped)(const Reddo2dWorldCfg *args);
    unsigned int (*created)(const Reddo2dWorldCfg *args);
    void (*digest)(const Reddo2dWorldCfg *args);
    unsigned int (*held)(const Reddo2dWorldCfg *args);
    embed_i32 (*value)(const Reddo2dWorldCfg *args);
    unsigned int (*sourced)(const Reddo2dWorldCfg *args);
    void (*boxed)(const Reddo2dWorldCfg *args);
    void (*posed)(const Reddo2dWorldCfg *args);
    void (*put)(const Reddo2dWorldCfg *args);
} Reddo2dWorldNs;
EMBED_TABLE_LAYOUT(Reddo2dWorldNs, begun, keyed, stepped, created, digest, held, value, sourced, boxed, posed, put);
EMBED_TABLE_STORAGE Reddo2dWorldNs reddo2d_world EMBED_UNUSED = {
    .begun = reddo2d_world_begun,
    .keyed = reddo2d_world_keyed,
    .stepped = reddo2d_world_stepped,
    .created = reddo2d_world_created,
    .digest = reddo2d_world_digest,
    .held = reddo2d_world_held,
    .value = reddo2d_world_value,
    .sourced = reddo2d_world_sourced,
    .boxed = reddo2d_world_boxed,
    .posed = reddo2d_world_posed,
    .put = reddo2d_world_put,
};

#endif
