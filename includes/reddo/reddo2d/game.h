// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game.h: a game of reddo2d as its read gives it (game_format.md). A game holds its head, its atlases and its maps,
// its objects and their variables, the instances of its start, and its events as rules. It also holds its lights and
// the blend styles of their light, and the keys of its tilemaps. Each record has a fixed size, with its names inline.
// The read counts the lines first, and the caller takes one cell for the tables at that count. Then the read fills the
// tables, sorts the names once, and sorts the rules once by their event (game.c)
#ifndef REDDO2D_GAME_H
#define REDDO2D_GAME_H
#include "../../platform/platform_pool.h"
#include "chain.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dGameCfg Reddo2dGameCfg;

// The variables of an object with those of its parents, the conditions of a rule, and the bytes of a path
#define REDDO2D_VARIABLES 8u
#define REDDO2D_CONDITIONS 4u
#define REDDO2D_PATH_BYTES 256u

// The kinds of a name of a game: an object, an atlas, a map, `self` or `other`, a sound, and a light. The place of a
// name holds its kind in the top 8 bits and its index below them
#define REDDO2D_GAME_OBJECT 1u
#define REDDO2D_GAME_ATLAS 2u
#define REDDO2D_GAME_MAP 3u
#define REDDO2D_GAME_TARGET 4u
#define REDDO2D_GAME_SOUND 5u
#define REDDO2D_GAME_LIGHT 6u
#define REDDO2D_GAME_PLACE(kind_, index_) (((kind_) << 24u) | (index_))
#define REDDO2D_GAME_KIND(place_) ((place_) >> 24u)
#define REDDO2D_GAME_INDEX(place_) ((place_) & 0xffffffu)

// The values of an object, each in 16.16. A truth is 0 or REDDO2D_FIXED(1)
#define REDDO2D_OBJECT_DEPTH 0u
#define REDDO2D_OBJECT_VISIBLE 1u
#define REDDO2D_OBJECT_SOLID 2u
#define REDDO2D_OBJECT_IMAGE_SPEED 3u
#define REDDO2D_OBJECT_IMAGE_XSCALE 4u
#define REDDO2D_OBJECT_IMAGE_YSCALE 5u
#define REDDO2D_OBJECT_IMAGE_ALPHA 6u
#define REDDO2D_OBJECT_HSPEED 7u
#define REDDO2D_OBJECT_VSPEED 8u
#define REDDO2D_OBJECT_GRAVITY 9u
#define REDDO2D_OBJECT_GRAVITY_DIRECTION 10u
#define REDDO2D_OBJECT_FRICTION 11u
// the width of the box that pushes other instances away, centered on the place of the instance, 0 for none
#define REDDO2D_OBJECT_PUSHBOX 12u
// a truth: the root motion of the frames of the sprite moves the instance across, as it moves in Spine
#define REDDO2D_OBJECT_ROOT_MOTION 13u
// A truth: the live limbs of the sprite are an active ragdoll. Then comes the strength of its drives, the share of the
// gap that a drive closes in one step. Then comes their damping, a share of the critical damping. The physics
// constraint of Spine has these names. Last comes the share of the strength that each joint keeps from the joint above
// it
#define REDDO2D_OBJECT_RAGDOLL 14u
#define REDDO2D_OBJECT_STRENGTH 15u
#define REDDO2D_OBJECT_DAMPING 16u
#define REDDO2D_OBJECT_FALLOFF 17u
// the mass of each square pixel of the body, as the density of a fixture of GameMaker gives it. A ragdoll takes the
// mass of each bone from it by the length of the bone
#define REDDO2D_OBJECT_DENSITY 18u
// the most density of an object, which keeps the mass of a bone of 1024 pixels inside 16.16
#define REDDO2D_DENSITY_MOST 16
// The contacts of a ragdoll with the tiles and the floor. The static friction and the dynamic friction are each a
// share of the depth of a contact. The restitution is the share of a speed into a contact that comes back. Last comes
// the slack, the radians that a joint bends past the range of the frames of its skeleton
#define REDDO2D_OBJECT_STATIC_FRICTION 19u
#define REDDO2D_OBJECT_DYNAMIC_FRICTION 20u
#define REDDO2D_OBJECT_RESTITUTION 21u
#define REDDO2D_OBJECT_SLACK 22u
// The place of the light of the object from the place of an instance, across and down. Then the source of the shape
// that casts a shadow, a code of REDDO2D_CASTER_*. Then the casting option, a code of REDDO2D_CASTING_*. Last comes the
// alpha cutoff, from 0 to 1. A pixel of the sprite of the caster below it does not keep the shadow off
#define REDDO2D_OBJECT_LIGHT_X 23u
#define REDDO2D_OBJECT_LIGHT_Y 24u
#define REDDO2D_OBJECT_SHADOW_CASTER 25u
#define REDDO2D_OBJECT_CASTING_OPTION 26u
#define REDDO2D_OBJECT_ALPHA_CUTOFF 27u
// The trim edge of a caster, the pixels that its shape goes in before it casts, as Unity's Trim Edge does. Then its
// composite group, a whole number. The casters of one group above 0 cast the outline of their union, as the casters
// under a Composite Shadow Caster 2D of Unity do. A group of 0 is no group
#define REDDO2D_OBJECT_TRIM_EDGE 28u
#define REDDO2D_OBJECT_COMPOSITE 29u
// the most composite group of a caster, which a value in 16.16 holds
#define REDDO2D_COMPOSITE_MOST 32767
// The material of the sprite, a code of REDDO2D_MATERIAL_*. Then the tint of the sprite: the bits 0x00rrggbb of a
// color, outside the 16.16 of the other values. The tint is not in 16.16, and the read of the values leaves it out
#define REDDO2D_OBJECT_MATERIAL 30u
#define REDDO2D_OBJECT_IMAGE_BLEND 31u
// the turn of the sprite in degrees, as GameMaker turns: 90 is up
#define REDDO2D_OBJECT_IMAGE_ANGLE 32u
// whether an instance of the object comes active
#define REDDO2D_OBJECT_ACTIVE 33u
#define REDDO2D_OBJECT_VALUES 34u
// the words of the bits that say which values the line of an object gives
#define REDDO2D_GIVEN_WORDS ((REDDO2D_OBJECT_VALUES + 31u) / 32u)

// The materials of a sprite, as Unity has them for 2D. A lit sprite takes the light of the lights. An unlit sprite
// shows its own color
#define REDDO2D_MATERIAL_LIT 0u
#define REDDO2D_MATERIAL_UNLIT 1u

// The rendering layers that a light lights and that a sprite is on, from 0 to 31, as the rendering layers of Unity.
// A light or a sprite that names none is on the first, the Default layer
#define REDDO2D_RENDERING_LAYERS 32u
#define REDDO2D_RENDERING_DEFAULT 1u

// The sources of the shape of a caster, in the order of Unity's casting sources. None gives no shape. The shape editor
// gives the points of the `caster_point` lines of the object, else the box of its mask. The sprite renderer gives the
// outline of the first frame of the mask.
//
// The 2D collider gives the box of the mask. An instance with a ragdoll of live limbs gives the box of each body of
// its ragdoll instead. The sprite skin gives the box of the points of the bones of the live limbs. Unity takes the
// bounds of the bones of a Sprite Skin the same way. A sprite with no live limbs gives the box of the mask
#define REDDO2D_CASTER_NONE 0u
#define REDDO2D_CASTER_SHAPE_EDITOR 1u
#define REDDO2D_CASTER_SPRITE_RENDERER 2u
#define REDDO2D_CASTER_COLLIDER_2D 3u
#define REDDO2D_CASTER_SPRITE_SKIN 4u

// The casting options of a caster, in the order of Unity's. Self shadow alone casts no shadow, and the sprite takes
// its own shadow. Cast shadow casts, and the sprite keeps the shadow off. Cast and self shadow casts, and the sprite
// takes its own shadow. None casts no shadow, and the sprite still keeps the shadow off
#define REDDO2D_CASTING_SELF 0u
#define REDDO2D_CASTING_CAST 1u
#define REDDO2D_CASTING_CAST_AND_SELF 2u
#define REDDO2D_CASTING_NONE 3u

// the layers of the world each at its bit: the layers that a light lights, or that a caster shadows, where a game
// names none
#define REDDO2D_LAYERS_ALL                                                                                             \
    ((1u << REDDO2D_LAYER_FAR) | (1u << REDDO2D_LAYER_NEAR) | (1u << REDDO2D_LAYER_INSTANCES) |                        \
     (1u << REDDO2D_LAYER_FRONT))

// The kinds of a light, as Unity has them: a global light, a spot, a freeform polygon, a sprite, and the mesh of a
// Light2DProvider
#define REDDO2D_LIGHT_GLOBAL 0u
#define REDDO2D_LIGHT_SPOT 1u
#define REDDO2D_LIGHT_FREEFORM 2u
#define REDDO2D_LIGHT_SPRITE 3u
#define REDDO2D_LIGHT_MESH 4u
#define REDDO2D_LIGHT_KINDS 5u

// the layers of the room, from REDDO2D_LAYER_FAR to REDDO2D_LAYER_FRONT
#define REDDO2D_ROOM_LAYERS 4u

// The word of each kind of a light at its REDDO2D_LIGHT_* code. Then the word of each layer of the room at its
// REDDO2D_LAYER_* code. A light lights those layers, and a caster shadows them (game_light.c)
static const char *const reddo2d_light_kinds[REDDO2D_LIGHT_KINDS] = {"global", "spot", "freeform", "sprite", "mesh"};
static const char *const reddo2d_room_layers[REDDO2D_ROOM_LAYERS] = {"far", "near", "instances", "front"};

// The values of a light, each in 16.16. A code of a table holds its code, and a truth is 0 or REDDO2D_FIXED(1):
// - the alpha of its color, its intensity, its blend style, its order, and how it joins the lights before it.
// - the inner and the outer radius of a spot, its inner and its outer angle in degrees, and the turn that it faces.
// - the width of the band of a freeform light, and the strength of the falloff, from 0 to 1.
// - a truth for its shadows, their strength, their softness, and the falloff of their edge.
// - the strength of its light in empty space, and the share of that light that the casters block.
// - the normal mode, a code of REDDO2D_NORMALS_*, and the height of the light over the plane in pixels.
// - the length of a shadow in pixels, 0 to the end of the light, and the angle of every shadow in degrees.
// - a truth that the line gives that angle, and the side and the back softness as shares of the softness.
// - the alpha of a shadow, a share of its strength.
// Last are its color, the color of the light in its shadow, and the color of its light in empty space. Each is the bits
// 0x00rrggbb outside the 16.16 of the other values
#define REDDO2D_LIGHT_ALPHA 0u
#define REDDO2D_LIGHT_INTENSITY 1u
#define REDDO2D_LIGHT_BLEND_STYLE 2u
#define REDDO2D_LIGHT_ORDER 3u
#define REDDO2D_LIGHT_OVERLAP 4u
#define REDDO2D_LIGHT_INNER_RADIUS 5u
#define REDDO2D_LIGHT_OUTER_RADIUS 6u
#define REDDO2D_LIGHT_INNER_ANGLE 7u
#define REDDO2D_LIGHT_OUTER_ANGLE 8u
#define REDDO2D_LIGHT_DIRECTION 9u
#define REDDO2D_LIGHT_FALLOFF 10u
#define REDDO2D_LIGHT_FALLOFF_STRENGTH 11u
#define REDDO2D_LIGHT_SHADOWS 12u
#define REDDO2D_LIGHT_SHADOW_STRENGTH 13u
#define REDDO2D_LIGHT_SHADOW_SOFTNESS 14u
#define REDDO2D_LIGHT_SHADOW_FALLOFF 15u
#define REDDO2D_LIGHT_VOLUME 16u
#define REDDO2D_LIGHT_VOLUME_SHADOW 17u
#define REDDO2D_LIGHT_NORMALS 18u
#define REDDO2D_LIGHT_NORMAL_DISTANCE 19u
#define REDDO2D_LIGHT_SHADOW_LENGTH 20u
#define REDDO2D_LIGHT_SHADOW_ANGLE 21u
#define REDDO2D_LIGHT_SHADOW_AIMED 22u
#define REDDO2D_LIGHT_SHADOW_SIDE_SOFTNESS 23u
#define REDDO2D_LIGHT_SHADOW_BACK_SOFTNESS 24u
#define REDDO2D_LIGHT_SHADOW_ALPHA 25u
#define REDDO2D_LIGHT_COLOR 26u
#define REDDO2D_LIGHT_SHADOW_COLOR 27u
#define REDDO2D_LIGHT_VOLUME_COLOR 28u
#define REDDO2D_LIGHT_VALUES 29u

// the number keys of a light at most that name a variable of the object that carries the light
#define REDDO2D_LIGHT_BINDS 4u

// how a light joins the lights before it: it adds its light, or it blends over them by its share
#define REDDO2D_OVERLAP_ADDITIVE 0u
#define REDDO2D_OVERLAP_ALPHA_BLEND 1u

// the normal modes of a light: no normal map, and the two qualities of Unity, which draw the same pixels here
#define REDDO2D_NORMALS_DISABLED 0u
#define REDDO2D_NORMALS_FAST 1u
#define REDDO2D_NORMALS_ACCURATE 2u

// the channels of the mask of a blend style, in the order that the compositor counts them
#define REDDO2D_CHANNEL_NONE 0u
#define REDDO2D_CHANNEL_RED 1u
#define REDDO2D_CHANNEL_GREEN 2u
#define REDDO2D_CHANNEL_BLUE 3u
#define REDDO2D_CHANNEL_ALPHA 4u

// The variables that the world keeps, then the count of the instances of an object. The alarms go from
// REDDO2D_VARIABLE_ALARM, and the variables of an object from REDDO2D_VARIABLE_OWN, each by its place
#define REDDO2D_VARIABLE_X 0u
#define REDDO2D_VARIABLE_Y 1u
#define REDDO2D_VARIABLE_HSPEED 2u
#define REDDO2D_VARIABLE_VSPEED 3u
#define REDDO2D_VARIABLE_SPEED 4u
#define REDDO2D_VARIABLE_DIRECTION 5u
#define REDDO2D_VARIABLE_GRAVITY 6u
#define REDDO2D_VARIABLE_GRAVITY_DIRECTION 7u
#define REDDO2D_VARIABLE_FRICTION 8u
#define REDDO2D_VARIABLE_IMAGE_INDEX 9u
#define REDDO2D_VARIABLE_IMAGE_SPEED 10u
#define REDDO2D_VARIABLE_IMAGE_XSCALE 11u
#define REDDO2D_VARIABLE_IMAGE_YSCALE 12u
#define REDDO2D_VARIABLE_IMAGE_ALPHA 13u
#define REDDO2D_VARIABLE_DEPTH 14u
#define REDDO2D_VARIABLE_VISIBLE 15u
#define REDDO2D_VARIABLE_SPRITE_INDEX 16u
#define REDDO2D_VARIABLE_MASK_INDEX 17u
#define REDDO2D_VARIABLE_NUMBER 18u
#define REDDO2D_VARIABLE_STRENGTH 19u
#define REDDO2D_VARIABLE_DAMPING 20u
// the mass of the body, which a write does not change, then its angle in degrees and its spin in degrees for each step
#define REDDO2D_VARIABLE_PHY_MASS 21u
#define REDDO2D_VARIABLE_PHY_ROTATION 22u
#define REDDO2D_VARIABLE_PHY_ANGULAR_VELOCITY 23u
// the turn of the sprite in degrees, as GameMaker turns: 90 is up
#define REDDO2D_VARIABLE_IMAGE_ANGLE 24u
// The place, the scales and the turn of the instance inside its parent, in the order of the values of a Transform. An
// instance with no parent has its values of the room in them
#define REDDO2D_VARIABLE_LOCAL_X 25u
#define REDDO2D_VARIABLE_LOCAL_Y 26u
#define REDDO2D_VARIABLE_LOCAL_XSCALE 27u
#define REDDO2D_VARIABLE_LOCAL_YSCALE 28u
#define REDDO2D_VARIABLE_LOCAL_ANGLE 29u
// whether the variable `variable_` is one of an instance inside its parent
#define REDDO2D_VARIABLE_OF_PARENT(variable_)                                                                          \
    (((variable_) >= REDDO2D_VARIABLE_LOCAL_X) && ((variable_) <= REDDO2D_VARIABLE_LOCAL_ANGLE))
// Whether the instance itself is active, as `activeSelf` of Unity is. An instance below one that is not active is not
// active either, and it keeps its own value here
#define REDDO2D_VARIABLE_ACTIVE 30u
// the codes below the alarms that no variable has are free for a variable that the world keeps
#define REDDO2D_VARIABLE_ALARM 32u
#define REDDO2D_VARIABLE_OWN 40u
#define REDDO2D_ALARMS 8u
_Static_assert((REDDO2D_VARIABLE_ALARM + REDDO2D_ALARMS) == REDDO2D_VARIABLE_OWN,
               "the variables of an object must come after the alarms");

// The events of a rule, in the order that the world runs them in a step
#define REDDO2D_EVENT_CREATE 0u
#define REDDO2D_EVENT_DESTROY 1u
#define REDDO2D_EVENT_STEP 2u
#define REDDO2D_EVENT_ALARM 3u
#define REDDO2D_EVENT_COLLISION 4u
#define REDDO2D_EVENT_KEY 5u
#define REDDO2D_EVENT_PAD 6u
#define REDDO2D_EVENT_ANIMATION_END 7u
#define REDDO2D_EVENT_OUTSIDE_ROOM 8u
#define REDDO2D_EVENT_OUTSIDE_VIEW 9u
// an instance over a tile of the room whose flag the rule names, in the step after the collisions
#define REDDO2D_EVENT_TILE 10u
// the draw over the game in each frame, which reads the world and changes nothing in it
#define REDDO2D_EVENT_DRAW_GUI 11u

// The state of a key or a button that an event of `key` or `pad` takes
#define REDDO2D_PRESSED 0u
#define REDDO2D_RELEASED 1u
#define REDDO2D_DOWN 2u

// The verbs of an action or a condition
#define REDDO2D_VERB_SET 0u
#define REDDO2D_VERB_ADD 1u
#define REDDO2D_VERB_BELOW 2u
#define REDDO2D_VERB_ABOVE 3u
#define REDDO2D_VERB_EQUAL 4u
#define REDDO2D_VERB_DESTROY 5u
#define REDDO2D_VERB_INSTANCE_CREATE 6u
#define REDDO2D_VERB_VIEW_FOLLOW 7u
#define REDDO2D_VERB_VIEW_SET 8u
#define REDDO2D_VERB_ROOM_GOTO 9u
#define REDDO2D_VERB_GAME_END 10u
#define REDDO2D_VERB_LAYER_SET 11u
#define REDDO2D_VERB_LAYER_ADD 12u
#define REDDO2D_VERB_DRAW_TEXT 13u
#define REDDO2D_VERB_DRAW_HEALTHBAR 14u
// the verb that multiplies a variable by its value, which moves an instance as `set` and `add` do
#define REDDO2D_VERB_MULTIPLY 15u
// The verb that adds a speed across and down to each point of the ragdoll of `self`, as GameMaker applies an impulse.
// The speed across turns to the side that `other` faces in a collision, else to the side that `self` faces
#define REDDO2D_VERB_PHYSICS_APPLY_IMPULSE 16u
// The verb that puts the target bone of an `ik` of the sprite of `self` at a place of the room for one step. GameMaker
// sets the state of a bone in the same way. A relative place goes from the place of `self`, across to the side it faces
#define REDDO2D_VERB_SKELETON_BONE_STATE_SET 17u
// the verb that plays a sound of the game once, as GameMaker plays one
#define REDDO2D_VERB_AUDIO_PLAY_SOUND 18u
// the verb that gives an instance a parent or takes it out of its parent, as SetParent of Unity does
#define REDDO2D_VERB_PARENT_SET 19u
// The verbs that set the size of the view and that add to it, as GameMaker sets the size of a camera. A smaller view
// shows larger pixels
#define REDDO2D_VERB_VIEW_SIZE_SET 20u
#define REDDO2D_VERB_VIEW_SIZE_ADD 21u
// the most pixels of a side of a view, for the statement `view` and for a rule
#define REDDO2D_VIEW_MOST 4096

// whether the verb `verb` is an action of the game, which names no instance
#define REDDO2D_VERB_OF_GAME(verb_)                                                                                    \
    (((verb_) >= REDDO2D_VERB_INSTANCE_CREATE) && ((verb_) != REDDO2D_VERB_MULTIPLY) &&                                \
     ((verb_) != REDDO2D_VERB_PARENT_SET))

// Where the value of an action or a condition comes from. It is a number of its line, or a variable of `self` or of
// `other`. It is also a variable of the first instance of an object, in the order of the rows of the world
#define REDDO2D_SOURCE_NUMBER 0u
#define REDDO2D_SOURCE_SELF 1u
#define REDDO2D_SOURCE_OTHER 2u
#define REDDO2D_SOURCE_OBJECT 3u

// Where an instance that an action makes comes. It comes at a place of the room, or at a place from `self`. It can also
// come at the end of the limb of an `ik` of `self` that its target bone names. In a collision, it can come at the
// middle of the overlap of the masks of `self` and `other`. It can also come as a child, at a place inside `self`
#define REDDO2D_PLACE_ROOM 0u
#define REDDO2D_PLACE_RELATIVE 1u
#define REDDO2D_PLACE_BONE 2u
#define REDDO2D_PLACE_CONTACT 3u
#define REDDO2D_PLACE_CHILD 4u

// Who an action moves: the instance of the event, the other instance of a collision, each instance of an object, or
// no instance
#define REDDO2D_TARGET_SELF 0u
#define REDDO2D_TARGET_OTHER 1u
#define REDDO2D_TARGET_OBJECT 2u
#define REDDO2D_TARGET_GAME 3u

// An object: its chain, its sprite, its mask and its light, empty where none. Then the place of its light in the table
// of lights and the place of its parent, REDDO2D_NONE where none. Then its values, each its own or its parent's, and a
// bit for each value that its own line gives.
//
// Then come the bits of the layers that its caster shadows, and the bits of its rendering layers, each its own or its
// parent's. Then come the first of the points of its shape in the table of caster points and their count, its own or
// its parent's.
//
// Then the places of its variables in the table of variables, those of its parents first. Then, for each key of its
// light that names a variable, that variable of the object as a code of REDDO2D_VARIABLE_*. Last, its line and the
// place of its line in the text
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char sprite[REDDO2D_CHAIN_BYTES];
    char mask[REDDO2D_CHAIN_BYTES]; // NOSONAR
    char light[REDDO2D_CHAIN_BYTES];
    unsigned int lamp;
    unsigned int parent;
    embed_i32 value[REDDO2D_OBJECT_VALUES];
    unsigned int given[REDDO2D_GIVEN_WORDS];
    unsigned int caster_layers;
    unsigned int rendering;
    unsigned int caster_first;
    unsigned int caster_points;
    unsigned int variables;
    unsigned int variable[REDDO2D_VARIABLES];
    unsigned int light_variable[REDDO2D_LIGHT_BINDS];
    unsigned int line;
    unsigned int at;
} Reddo2dObject;

// A variable of an object: the place of its object, its name, and its value in 16.16. Then its line, and the place
// of its line in the text
typedef struct
{
    unsigned int object;
    char name[REDDO2D_CHAIN_BYTES];
    embed_i32 value;
    unsigned int line;
    unsigned int at;
} Reddo2dVariable;

// The values of an instance at the start of the game, each at its place in Reddo2dPlacement
#define REDDO2D_PLACEMENT_DEPTH 0u
#define REDDO2D_PLACEMENT_VISIBLE 1u
#define REDDO2D_PLACEMENT_IMAGE_SPEED 2u
#define REDDO2D_PLACEMENT_IMAGE_XSCALE 3u
#define REDDO2D_PLACEMENT_IMAGE_YSCALE 4u
#define REDDO2D_PLACEMENT_IMAGE_ANGLE 5u
#define REDDO2D_PLACEMENT_IMAGE_ALPHA 6u
#define REDDO2D_PLACEMENT_ACTIVE 7u
#define REDDO2D_PLACEMENT_VALUES 8u
// The keys of the line of an instance: its values, then its name and its parent
#define REDDO2D_PLACEMENT_NAME 8u
#define REDDO2D_PLACEMENT_PARENT 9u
#define REDDO2D_PLACEMENT_KEYS 10u

// An instance at the start of the game: the place of its object, and its place in 16.16. Then its values in 16.16,
// and a bit for each key that its line gives. After the read, each other value is that of the object.
//
// Then comes its name, empty where its line gives none. Then comes the place of its parent among the instances of the
// start, REDDO2D_NONE where it has none. A parent stands before its children. The place and the values of an instance
// with a parent are local, inside the Transform of the parent (transform.h). Last come its line, and the place of its
// line in the text
typedef struct
{
    unsigned int object;
    embed_i32 x;
    embed_i32 y;
    embed_i32 value[REDDO2D_PLACEMENT_VALUES];
    unsigned int given;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int parent;
    unsigned int line;
    unsigned int at;
} Reddo2dPlacement;

// A light: its name and its kind. Then the bits of the layers that it lights and of its rendering layers, and the
// sprite of a sprite light. The cookie of a spot, a freeform or a mesh light names a sprite too, or it is empty. Then
// its values, and the points of a freeform or a mesh light. They are the `points` light points from `point_first`.
//
// Then come the `binds` keys that name a variable, in the order of the values. Each has its place among the values and
// the name of its variable. The value of such a key keeps its default. Last, its line and the place of its line in
// the text
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int kind;
    unsigned int layers;
    unsigned int rendering;
    char sprite[REDDO2D_CHAIN_BYTES];
    char cookie[REDDO2D_CHAIN_BYTES];
    embed_i32 value[REDDO2D_LIGHT_VALUES];
    unsigned int point_first;
    unsigned int points;
    unsigned int binds;
    unsigned int bound_key[REDDO2D_LIGHT_BINDS];
    char bound[REDDO2D_LIGHT_BINDS][REDDO2D_CHAIN_BYTES];
    unsigned int line;
    unsigned int at;
} Reddo2dLight;

// A point of a freeform light as its line gives it. The record holds the place of its light and its own place across
// and down from the place of the light, in 16.16. Then it holds its line and the place of that line in the text. After
// the sort of the names, the read reads that line again for its light. Then the points sort by their light, each in
// the order of the file. The points of the square of a light with no points come after them
typedef struct
{
    unsigned int light;
    embed_i32 x;
    embed_i32 y;
    unsigned int line;
    unsigned int at;
} Reddo2dLightPoint;

// A point of the shape of a shape caster. The record holds the place of its object and its own place from the place of
// an instance, in 16.16. Then it holds its line and the place of that line in the text. After the sort of the names,
// the read reads that line again for its object. Then the points sort by their object, each in the order of the file
typedef struct
{
    unsigned int object;
    embed_i32 x;
    embed_i32 y;
    unsigned int line;
    unsigned int at;
} Reddo2dCasterPoint;

// The values of a `tilemap`, each in 16.16, with the names of the Tilemap and the Tilemap Renderer of Unity:
// - the rate of its animations, a multiple of the rate of the map file.
// - the anchor of a tile in its cell, from the left and from the bottom, 0.5 for the middle.
// - its sort order, a code of REDDO2D_SORT_*, and its material, a code of REDDO2D_MATERIAL_*.
// - how the draw finds the bounds of its tiles, a code of REDDO2D_CHUNK_CULLING_*. Then those bounds, the pixels past a
//   cell across and down that the draw still shows a tile for. They count for REDDO2D_CHUNK_CULLING_MANUAL alone
#define REDDO2D_TILEMAP_ANIMATION_FRAME_RATE 0u
#define REDDO2D_TILEMAP_TILE_ANCHOR_X 1u
#define REDDO2D_TILEMAP_TILE_ANCHOR_Y 2u
#define REDDO2D_TILEMAP_SORT_ORDER 3u
#define REDDO2D_TILEMAP_MATERIAL 4u
#define REDDO2D_TILEMAP_DETECT_CHUNK_CULLING_BOUNDS 5u
#define REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_X 6u
#define REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_Y 7u
#define REDDO2D_TILEMAP_VALUES 8u

// the sort orders of a tilemap, in the order of Unity's: the corner of the map whose tiles draw first
#define REDDO2D_SORT_BOTTOM_LEFT 0u
#define REDDO2D_SORT_BOTTOM_RIGHT 1u
#define REDDO2D_SORT_TOP_LEFT 2u
#define REDDO2D_SORT_TOP_RIGHT 3u

// how the draw finds the bounds of the tiles of a tilemap: from their size, or from the two keys of the bounds
#define REDDO2D_CHUNK_CULLING_AUTO 0u
#define REDDO2D_CHUNK_CULLING_MANUAL 1u

// A `tilemap`: the place of its map among the maps of the game, and the name of its layer. Then come its values, each
// that its line gives or its default, and the bits of its rendering layers. Then comes the bit of each value that its
// line gives. Last, its line and the place of its line in the text
typedef struct
{
    unsigned int map;
    char layer[REDDO2D_CHAIN_BYTES];
    embed_i32 value[REDDO2D_TILEMAP_VALUES];
    embed_u32 rendering;
    unsigned int given;
    unsigned int line;
    unsigned int at;
} Reddo2dTilemap;

// A blend style: the factor of the light that multiplies the color and the factor that adds to it, each in 16.16. Then
// the channel of the mask, a code of REDDO2D_CHANNEL_*, and 1 where the mask is 1 less its channel
typedef struct
{
    embed_i32 multiplicative;
    embed_i32 additive;
    unsigned int channel;
    unsigned int inverted;
} Reddo2dStyle;

// How the view fills the window, as the Crop Frame of the Pixel Perfect Camera of Unity. The codes go in the order of
// the words of the statement `crop_frame`
#define REDDO2D_CROP_NONE 0u
#define REDDO2D_CROP_PILLARBOX 1u
#define REDDO2D_CROP_LETTERBOX 2u
#define REDDO2D_CROP_WINDOWBOX 3u
#define REDDO2D_CROP_STRETCH_FILL 4u

// The Grid Snapping of that camera, then its Filter Mode. The codes go in the order of the words of their statements
#define REDDO2D_SNAPPING_NONE 0u
#define REDDO2D_SNAPPING_PIXEL 1u
#define REDDO2D_SNAPPING_UPSCALE 2u
#define REDDO2D_FILTER_RETRO_AA 0u
#define REDDO2D_FILTER_POINT 1u

// The head statements that an editor finds by their place. Each blend style is at its index. Then come the HDR
// emulation scale and the light render scale. Then come the crop, the snap and the filter of the camera. Last is the
// statement `game`
#define REDDO2D_HEAD_HDR REDDO2D_STYLES
#define REDDO2D_HEAD_LIGHT_SCALE (REDDO2D_STYLES + 1u)
#define REDDO2D_HEAD_CROP (REDDO2D_STYLES + 2u)
#define REDDO2D_HEAD_SNAPPING (REDDO2D_STYLES + 3u)
#define REDDO2D_HEAD_FILTER (REDDO2D_STYLES + 4u)
#define REDDO2D_HEAD_GAME (REDDO2D_STYLES + 5u)
#define REDDO2D_HEADS (REDDO2D_STYLES + 6u)

// the line of a head statement from 1, 0 where no line gives it, and the place of its line in the text
typedef struct
{
    unsigned int line;
    unsigned int at;
} Reddo2dHeadPlace;

// An atlas, a map or a sound: its name, its path from the folder of the game, and its line
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char path[REDDO2D_PATH_BYTES];
    unsigned int line;
} Reddo2dGameFile;

// An action or a condition: who it moves and the object of REDDO2D_TARGET_OBJECT, its verb, and its variable. Then its
// values in 16.16, the unit of its values, and the name that it takes, a sprite. For an action of the game, `object`
// is the object or the map that it names. An action of a layer takes the name of the layer, and hspeed or vspeed.
//
// The first value can come from a variable. Then `source` says whose variable it is, with the object of
// REDDO2D_SOURCE_OBJECT and the code of the variable. The second value of an impulse can also come from a variable,
// and `second_source`, `second_object` and `second_variable` say which. `place` says where a new instance comes. A
// place at a bone takes the bone as its name.
//
// A `parent.set` takes its parent from its source, and REDDO2D_SOURCE_NUMBER is no parent. Its place is
// REDDO2D_PLACE_CHILD where the instance keeps its local values, else REDDO2D_PLACE_ROOM.
//
// A text takes the word that it draws as its name, and REDDO2D_NONE as its variable. A text of a variable takes its
// name, and its source gives the variable. Its values are its place in the view, in whole pixels. A health bar takes
// its amount as its first value or from its source. Its corners in the view are `box`, in whole pixels
typedef struct
{
    unsigned int target;
    unsigned int object;
    unsigned int verb;
    unsigned int variable;
    embed_i32 value[2];
    unsigned int unit;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int source;
    unsigned int source_object;
    unsigned int source_variable;
    unsigned int second_source;
    unsigned int second_object;
    unsigned int second_variable;
    unsigned int place;
    embed_i32 box[4];
} Reddo2dAction;

// A rule: one line of an event. It holds the event and its object, REDDO2D_NONE for an event of the game. Then come
// the other object of a collision, and the alarm or the button. Then the state of a key or a button, and the name of a
// key or of the flag of a tile. The pad of an event of a pad comes next, REDDO2D_NONE for any pad.
//
// Then comes the object of a line of an event of the game, whose instances run it, REDDO2D_NONE where none. Last are
// its conditions, its action, its line, and the place of its line in the text
typedef struct
{
    unsigned int event;
    unsigned int object;
    unsigned int other;
    unsigned int detail;
    unsigned int state;
    char key[REDDO2D_CHAIN_BYTES];
    unsigned int pad;
    unsigned int subject;
    unsigned int conditions;
    Reddo2dAction condition[REDDO2D_CONDITIONS];
    Reddo2dAction action;
    unsigned int line;
    unsigned int at;
} Reddo2dRule;

// The counts of the tables of a game
typedef struct
{
    unsigned int objects;
    unsigned int variables;
    unsigned int placements;
    unsigned int atlases;
    unsigned int maps;
    unsigned int sounds;
    unsigned int rules;
    unsigned int names;
    unsigned int lights;
    unsigned int light_points;
    unsigned int caster_points;
    unsigned int tilemaps;
} Reddo2dGameCounts;

// A game as the read gives it: its name and its head, then its tables, each with its count, at the room of `room`.
// The head holds the path of the font of its texts, empty where none, with its size in pixels and its line. Then it
// holds the blend styles of its lights, with a bit for each style that a line gives. Then it holds the HDR emulation
// scale and the light render scale, each in 16.16, 0 where no line gives it. Then it holds the crop, the snap and the
// filter of its camera, each a code of REDDO2D_CROP_*, REDDO2D_SNAPPING_* or REDDO2D_FILTER_*. Then it holds the place
// of each head statement, at its REDDO2D_HEAD_* code.
//
// `view_sized` is 1 where a rule changes the size of the view. The names are in the order of their bytes. The rules go
// by their event, their object, their other object, their detail, their state and their key. Inside that, they keep the
// order of the file
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int view_width;
    unsigned int view_height;
    unsigned int speed;
    char font[REDDO2D_PATH_BYTES];
    unsigned int font_size;
    unsigned int font_line;
    Reddo2dStyle style[REDDO2D_STYLES];
    unsigned int styles_given;
    embed_i32 hdr_scale;
    embed_i32 light_scale;
    unsigned int crop_frame;
    unsigned int grid_snapping;
    unsigned int filter_mode;
    Reddo2dHeadPlace head[REDDO2D_HEADS];
    unsigned int view_sized;
    Reddo2dGameCounts room;
    Reddo2dGameCounts count;
    Reddo2dObject *objects;
    Reddo2dVariable *variables;
    Reddo2dPlacement *placements;
    Reddo2dGameFile *atlases;
    Reddo2dGameFile *maps;
    Reddo2dGameFile *sounds;
    Reddo2dRule *rules;
    Reddo2dNameKey *names;
    Reddo2dLight *lights;
    Reddo2dLightPoint *light_points;
    Reddo2dCasterPoint *caster_points;
    Reddo2dTilemap *tilemaps;
} Reddo2dGame;

// A key of a statement of a game. `key` is the word of the key, or the name of a word that the statement holds by its
// place. `at` and `length` are the place and the bytes of its value in the text, and `at` is REDDO2D_NONE where the
// line gives no value. For a key that the line writes before its value, `from` is the place of that word. `keyed` is 1
// for such a key, and 0 for a word by its place or a word that stands alone. `spaced` is 1 for a key whose value is a
// text, which can have blanks in quotes
typedef struct
{
    const char *key;
    unsigned int at;
    unsigned int length;
    unsigned int from;
    unsigned int keyed;
    unsigned int spaced;
} Reddo2dGameKey;

// the keys of one statement at most: the words by their place, then each row of its table of keys
#define REDDO2D_GAME_KEYS 72u

// The room of each table of the `length` bytes at `text` into `counts_out`. The answer is REDDO2D_READ,
// REDDO2D_NOT_TEXT for a text with a 0 byte, or REDDO2D_TOO_LARGE for a text past its bound
unsigned int reddo2d_game_counted(const Reddo2dGameCfg *args);
// The bytes of a cell that holds each table of `counts`, each at the alignment of a double
unsigned long long reddo2d_game_bytes(const Reddo2dGameCfg *args);
// The tables of `game` laid in the cell at `cell` of the bytes of `counts`, each at the room of `counts`
void reddo2d_game_laid(const Reddo2dGameCfg *args);
// The `length` bytes at `text` read into `game`, whose tables are laid. The sorts take their cells from `owner`. The
// answer is REDDO2D_READ, or a refusal of game_format.md with its line in `line_out`. A refusal leaves each count 0
unsigned int reddo2d_game_read(const Reddo2dGameCfg *args);
// The `length` bytes at `text` read whole as reddo2d_game_read reads them, into tables in a temporary cell from `owner`
// that the call gives back before it returns. The answer is REDDO2D_READ, REDDO2D_NO_CELL where the pool has no cell,
// or a refusal of game_format.md with its line in `line_out`, 0 where it names no line
unsigned int reddo2d_game_checked(const Reddo2dGameCfg *args);
// The place of the thing that `name` names in `game_read`, REDDO2D_NONE where none
unsigned int reddo2d_game_found(const Reddo2dGameCfg *args);
// The keys of the statement on the line that begins at `at` of the `length` bytes at `text`, into `keys_out`, which
// holds REDDO2D_GAME_KEYS, and their count into `keys_count_out`. The words by their place come first, then each row of
// the table of keys of the statement, in the order of the table (game_keys.c). The answer is REDDO2D_READ, or a
// refusal of game_format.md for a line that is not a statement or whose keys do not read
unsigned int reddo2d_game_keys(const Reddo2dGameCfg *args);

struct Reddo2dGameCfg
{
    const char *text;
    unsigned int length;
    Reddo2dGameCounts *counts_out;
    const Reddo2dGameCounts *counts;
    void *cell;
    Reddo2dGame *game;
    const Reddo2dGame *game_read;
    const CellOwner *owner;
    unsigned int *line_out;
    const char *name;
    unsigned int at;
    Reddo2dGameKey *keys_out;
    unsigned int *keys_count_out;
};

typedef struct
{
    unsigned int (*counted)(const Reddo2dGameCfg *args);
    unsigned long long (*bytes)(const Reddo2dGameCfg *args);
    void (*laid)(const Reddo2dGameCfg *args);
    unsigned int (*read)(const Reddo2dGameCfg *args);
    unsigned int (*found)(const Reddo2dGameCfg *args);
    unsigned int (*checked)(const Reddo2dGameCfg *args);
    unsigned int (*keys)(const Reddo2dGameCfg *args);
} Reddo2dGameNs;
EMBED_TABLE_LAYOUT(Reddo2dGameNs, counted, bytes, laid, read, found, checked, keys);
EMBED_TABLE_STORAGE Reddo2dGameNs reddo2d_game EMBED_UNUSED = {
    .counted = reddo2d_game_counted,
    .bytes = reddo2d_game_bytes,
    .laid = reddo2d_game_laid,
    .read = reddo2d_game_read,
    .found = reddo2d_game_found,
    .checked = reddo2d_game_checked,
    .keys = reddo2d_game_keys,
};

#endif
