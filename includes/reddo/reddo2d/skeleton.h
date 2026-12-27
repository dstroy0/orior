// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton.h: the read of a `.skeleton` file, the grammar of the art of reddo2d (skeleton_format.md). The words are the
// words of the Spine JSON format, and a dot chain is the hierarchy. The parent of a bone is the bone of the longest
// front of its chain. A category of a font program finds its parent in the same way.
//
// A first pass counts the records of the text. The caller takes one cell at the bytes of those counts, and the lay of
// the cell gives each table its place. The read fills the tables in two walks of the lines. The first walk takes the
// statements that declare a name, then the read sorts the names once. The second walk takes the keys of the
// animations, whose chains name the things of the first walk.
//
// Each record holds its values in a row of doubles, with a bit of `given` for each value that the file gives. A value
// that a record does not give takes the default of Spine (skeleton.c, skeleton_rules.c, skeleton_statement.c,
// skeleton_attachment.c, skeleton_resolve.c, skeleton_animation.c)
#ifndef REDDO2D_SKELETON_H
#define REDDO2D_SKELETON_H
#include "../../platform/platform.h"
#include "chain.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct Reddo2dSkeletonCfg Reddo2dSkeletonCfg;

// A read of the lines from `first` to `last` of the text, counted from 1, onto `out`. A line end follows each line but
// the last
typedef struct
{
    const void *context;
    unsigned int first;
    unsigned int last;
    VerbaLinea *out;
} Reddo2dSkeletonLinesCfg;

// A piece of an edit of a text: the lines that change, with none that stays. `line` is its first line from 1 in the
// text before the edit, and `out` lines go out there. The `bytes` bytes from `from` on in the text of the edit come in
typedef struct
{
    unsigned int line;
    unsigned int out;
    embed_word from;
    embed_word bytes;
} Reddo2dSkeletonPiece;

// What the pieces of an edit do. They take records away, they add records, or they give records other names. The last
// one puts the lines of a piece into another order, and no line comes new or goes
#define REDDO2D_PIECES_GO 0u
#define REDDO2D_PIECES_COME 1u
#define REDDO2D_PIECES_RENAME 2u
#define REDDO2D_PIECES_ORDER 3u

// The kind of a name of the table of names, in the top byte of its place, and the place of its record below that
#define REDDO2D_SKELETON_BONE 1u
#define REDDO2D_SKELETON_SLOT 2u
#define REDDO2D_SKELETON_CONSTRAINT 3u
#define REDDO2D_SKELETON_EVENT 4u
#define REDDO2D_SKELETON_SKIN 5u
#define REDDO2D_SKELETON_ANIMATION 6u
#define REDDO2D_SKELETON_PLACE(kind_, index_) (((kind_) << 24u) | (index_))
#define REDDO2D_SKELETON_KIND(place_) ((place_) >> 24u)
#define REDDO2D_SKELETON_INDEX(place_) ((place_) & 0xffffffu)
// The place that a key of all the physics constraints with a global value has as its target, one for each timeline
// `timeline_`. No name of the table of names has the kind REDDO2D_SKELETON_EVERY
#define REDDO2D_SKELETON_EVERY 10u
#define REDDO2D_SKELETON_GLOBAL(timeline_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVERY, (timeline_))

// The scopes of the table of names. Two things of one scope do not share a name, and two of different scopes can. The
// bones and the `slot` records share the scope of the chains. Each kind of constraint has a scope, and so do the
// events, the skins and the animations, in the order of the kinds above. REDDO2D_SCOPE_BIT is the bit of a scope
#define REDDO2D_SCOPE_CHAIN 0u
#define REDDO2D_SCOPE_CONSTRAINT(kind_) (1u + (kind_))
#define REDDO2D_SCOPE_EVENT 6u
#define REDDO2D_SCOPE_SKIN 7u
#define REDDO2D_SCOPE_ANIMATION 8u
#define REDDO2D_SCOPES 9u
#define REDDO2D_SCOPE_BIT(scope_) (1u << (scope_))
#define REDDO2D_SCOPE_CONSTRAINTS 0x3eu
// the bits of the scopes that a name of the kind `kind` can have
EMBED_INLINE unsigned int skeleton_kind_scopes(unsigned int kind)
{
    if (kind <= REDDO2D_SKELETON_CONSTRAINT)
    {
        return (kind == REDDO2D_SKELETON_CONSTRAINT) ? REDDO2D_SCOPE_CONSTRAINTS
                                                     : REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN);
    }
    return REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_EVENT + (kind - REDDO2D_SKELETON_EVENT));
}

// The values of a bone. `inherit` is a code of REDDO2D_INHERIT_*, and `color` is 0xRRGGBBAA
#define REDDO2D_BONE_X 0u
#define REDDO2D_BONE_Y 1u
#define REDDO2D_BONE_ROTATION 2u
#define REDDO2D_BONE_SCALE_X 3u
#define REDDO2D_BONE_SCALE_Y 4u
#define REDDO2D_BONE_SHEAR_X 5u
#define REDDO2D_BONE_SHEAR_Y 6u
#define REDDO2D_BONE_LENGTH 7u
#define REDDO2D_BONE_INHERIT 8u
#define REDDO2D_BONE_SKIN 9u
#define REDDO2D_BONE_COLOR 10u
#define REDDO2D_BONE_VISIBLE 11u
#define REDDO2D_BONE_NAME 12u
#define REDDO2D_BONE_SELECT 13u
#define REDDO2D_BONE_VALUES 14u

// the codes of `inherit`, in the order of their words in skeleton_format.md
#define REDDO2D_INHERIT_NORMAL 0u
#define REDDO2D_INHERIT_ONLY_TRANSLATION 1u
#define REDDO2D_INHERIT_NO_ROTATION_OR_REFLECTION 2u
#define REDDO2D_INHERIT_NO_SCALE 3u
#define REDDO2D_INHERIT_NO_SCALE_OR_REFLECTION 4u

// The values of a `slot`. `color` is 0xRRGGBBAA, `dark` is 0xRRGGBB, and `blend` is a code of REDDO2D_BLEND_*
#define REDDO2D_SLOT_COLOR 0u
#define REDDO2D_SLOT_DARK 1u
#define REDDO2D_SLOT_BLEND 2u
#define REDDO2D_SLOT_VISIBLE 3u
#define REDDO2D_SLOT_VALUES 4u

#define REDDO2D_BLEND_NORMAL 0u
#define REDDO2D_BLEND_ADDITIVE 1u
#define REDDO2D_BLEND_MULTIPLY 2u
#define REDDO2D_BLEND_SCREEN 3u

// The kinds of a constraint. Each kind holds `order` and `skin` first
#define REDDO2D_CONSTRAINT_IK 0u
#define REDDO2D_CONSTRAINT_TRANSFORM 1u
#define REDDO2D_CONSTRAINT_PATH 2u
#define REDDO2D_CONSTRAINT_PHYSICS 3u
#define REDDO2D_CONSTRAINT_SLIDER 4u
#define REDDO2D_CONSTRAINT_KINDS 5u
#define REDDO2D_CONSTRAINT_ORDER 0u
#define REDDO2D_CONSTRAINT_SKIN 1u

// the values of an `ik`
#define REDDO2D_IK_MIX 2u
#define REDDO2D_IK_SOFTNESS 3u
#define REDDO2D_IK_BEND_POSITIVE 4u
#define REDDO2D_IK_COMPRESS 5u
#define REDDO2D_IK_STRETCH 6u
#define REDDO2D_IK_UNIFORM 7u
#define REDDO2D_IK_SCALE_Y 8u

// the values of a `transform`
#define REDDO2D_TRANSFORM_ROTATION 2u
#define REDDO2D_TRANSFORM_X 3u
#define REDDO2D_TRANSFORM_Y 4u
#define REDDO2D_TRANSFORM_SCALE_X 5u
#define REDDO2D_TRANSFORM_SCALE_Y 6u
#define REDDO2D_TRANSFORM_SHEAR_Y 7u
#define REDDO2D_TRANSFORM_MIX_ROTATE 8u
#define REDDO2D_TRANSFORM_MIX_X 9u
#define REDDO2D_TRANSFORM_MIX_Y 10u
#define REDDO2D_TRANSFORM_MIX_SCALE_X 11u
#define REDDO2D_TRANSFORM_MIX_SCALE_Y 12u
#define REDDO2D_TRANSFORM_MIX_SHEAR_Y 13u
#define REDDO2D_TRANSFORM_LOCAL 14u
#define REDDO2D_TRANSFORM_RELATIVE 15u
#define REDDO2D_TRANSFORM_LOCAL_TARGET 16u
#define REDDO2D_TRANSFORM_CLAMP 17u

// The values of a `path`. The modes are codes in the order of their words in skeleton_format.md
#define REDDO2D_PATH_POSITION_MODE 2u
#define REDDO2D_PATH_SPACING_MODE 3u
#define REDDO2D_PATH_ROTATE_MODE 4u
#define REDDO2D_PATH_ROTATION 5u
#define REDDO2D_PATH_POSITION 6u
#define REDDO2D_PATH_SPACING 7u
#define REDDO2D_PATH_MIX_ROTATE 8u
#define REDDO2D_PATH_MIX_X 9u
#define REDDO2D_PATH_MIX_Y 10u

// The values of a `physics`. The seven values from REDDO2D_PHYSICS_INERTIA_GLOBAL are whether each of the seven from
// REDDO2D_PHYSICS_INERTIA takes the value of the whole skeleton
#define REDDO2D_PHYSICS_X 2u
#define REDDO2D_PHYSICS_Y 3u
#define REDDO2D_PHYSICS_ROTATE 4u
#define REDDO2D_PHYSICS_SCALE_X 5u
#define REDDO2D_PHYSICS_SHEAR_X 6u
#define REDDO2D_PHYSICS_LIMIT 7u
#define REDDO2D_PHYSICS_FPS 8u
#define REDDO2D_PHYSICS_INERTIA 9u
#define REDDO2D_PHYSICS_STRENGTH 10u
#define REDDO2D_PHYSICS_DAMPING 11u
#define REDDO2D_PHYSICS_MASS 12u
#define REDDO2D_PHYSICS_WIND 13u
#define REDDO2D_PHYSICS_GRAVITY 14u
#define REDDO2D_PHYSICS_MIX 15u
#define REDDO2D_PHYSICS_INERTIA_GLOBAL 16u
#define REDDO2D_PHYSICS_SCALE_Y 23u
#define REDDO2D_CONSTRAINT_VALUES 24u
// What the scale of a bone across does to its scale down, for an ik that stretches and for a physics constraint. The
// scale down stays, or it takes the same factor. The last one divides it by the factor, and the area then stays. An ik
// with `uniform` and no `scaleY` has the second one
#define REDDO2D_SCALE_NONE 0u
#define REDDO2D_SCALE_UNIFORM 1u
#define REDDO2D_SCALE_VOLUME 2u

// The values of a `slider`. Its target is the animation that it applies, at the second REDDO2D_SLIDER_TIME. A slider
// with a bone takes the time from a property of that bone. The value REDDO2D_SLIDER_FROM of the property gives the
// second REDDO2D_SLIDER_TO, and each unit past it gives REDDO2D_SLIDER_SCALE seconds. REDDO2D_SLIDER_MAX is the last
// second of the range, which the editor alone reads. The codes of the property stand in the order of their words in
// skeleton_format.md
#define REDDO2D_SLIDER_TIME 2u
#define REDDO2D_SLIDER_MIX 3u
#define REDDO2D_SLIDER_LOOP 4u
#define REDDO2D_SLIDER_ADDITIVE 5u
#define REDDO2D_SLIDER_LOCAL 6u
#define REDDO2D_SLIDER_PROPERTY 7u
#define REDDO2D_SLIDER_FROM 8u
#define REDDO2D_SLIDER_TO 9u
#define REDDO2D_SLIDER_SCALE 10u
#define REDDO2D_SLIDER_MAX 11u
#define REDDO2D_PROPERTY_ROTATE 0u
#define REDDO2D_PROPERTY_X 1u
#define REDDO2D_PROPERTY_Y 2u
#define REDDO2D_PROPERTY_SCALE_X 3u
#define REDDO2D_PROPERTY_SCALE_Y 4u
#define REDDO2D_PROPERTY_SHEAR_Y 5u

// The types of an attachment, and its values. `color` is 0xRRGGBBAA. `hull` is the count of the vertices of the hull
// of a mesh, and `timelines` is whether a linked mesh takes the deform keys of its parent. A skin placeholder of a
// `placeholder` statement is an attachment of the type PLACEHOLDER with no skin, which nothing draws
#define REDDO2D_ATTACHMENT_REGION 0u
#define REDDO2D_ATTACHMENT_BOUNDINGBOX 1u
#define REDDO2D_ATTACHMENT_POINT 2u
#define REDDO2D_ATTACHMENT_CLIPPING 3u
#define REDDO2D_ATTACHMENT_MESH 4u
#define REDDO2D_ATTACHMENT_LINKEDMESH 5u
#define REDDO2D_ATTACHMENT_PATH 6u
#define REDDO2D_ATTACHMENT_PLACEHOLDER 7u
#define REDDO2D_ATTACHMENT_X 0u
#define REDDO2D_ATTACHMENT_Y 1u
#define REDDO2D_ATTACHMENT_ROTATION 2u
#define REDDO2D_ATTACHMENT_SCALE_X 3u
#define REDDO2D_ATTACHMENT_SCALE_Y 4u
#define REDDO2D_ATTACHMENT_WIDTH 5u
#define REDDO2D_ATTACHMENT_HEIGHT 6u
#define REDDO2D_ATTACHMENT_COLOR 7u
#define REDDO2D_ATTACHMENT_HULL 8u
#define REDDO2D_ATTACHMENT_TIMELINES 9u
#define REDDO2D_ATTACHMENT_CLOSED 10u
#define REDDO2D_ATTACHMENT_CONSTANT_SPEED 11u
#define REDDO2D_ATTACHMENT_WIREFRAME 12u
// The sequence of a region, a mesh or a linked mesh. It has the count of its images, the number of the first of them,
// and the digits of a number. Last is the place of the image of the setup pose. An attachment with no count has no
// sequence
#define REDDO2D_ATTACHMENT_SEQUENCE_COUNT 13u
#define REDDO2D_ATTACHMENT_SEQUENCE_START 14u
#define REDDO2D_ATTACHMENT_SEQUENCE_DIGITS 15u
#define REDDO2D_ATTACHMENT_SEQUENCE_SETUP 16u
// whether an export takes the attachment, as `Export` of Spine
#define REDDO2D_ATTACHMENT_EXPORT 17u
// Whether a clip keeps the outside of its polygon, and whether it cuts with the convex hull of its polygon. The outside
// is always that of the hull
#define REDDO2D_ATTACHMENT_INVERSE 18u
#define REDDO2D_ATTACHMENT_CONVEX 19u
#define REDDO2D_ATTACHMENT_VALUES 20u

// the most vertices of a path: three for each of 256 knots
#define REDDO2D_PATH_VERTICES 768u
// the most bones of one vertex with weights: a vertex with weights takes four words for each bone, in REDDO2D_WORDS
#define REDDO2D_VERTEX_BONES 7u
// the most bones that one attachment is bound to, a bit for each in one word
#define REDDO2D_BOUND_BONES 64u
// The numbers of a line of `bind`. They are the matrix a, b, c and d of the bone in the world at the bind, and then its
// place x and y
#define REDDO2D_BIND_NUMBERS 6u

// The texts of a linked mesh: the name of its parent, and the name of the skin of its parent. Last is the chain of the
// `slot` of its parent, for a parent in another `slot`
#define REDDO2D_LINKED_PARENT 0u
#define REDDO2D_LINKED_SKIN 1u
#define REDDO2D_LINKED_SLOT 2u
#define REDDO2D_LINKED_TEXTS 3u

// The kinds of a shape, and the numbers that each takes, in the order of their words in skeleton_format.md
#define REDDO2D_SHAPE_LINE 0u
#define REDDO2D_SHAPE_QUAD 1u
#define REDDO2D_SHAPE_CUBIC 2u
#define REDDO2D_SHAPE_DOT 3u
#define REDDO2D_SHAPE_RECT 4u
#define REDDO2D_SHAPE_CIRCLE 5u
#define REDDO2D_SHAPE_ELLIPSE 6u
#define REDDO2D_SHAPE_PATH 7u
#define REDDO2D_SHAPE_NUMBERS 8u

// The timelines of a key. The values of a key are at most REDDO2D_KEY_VALUES
#define REDDO2D_TIMELINE_ROTATE 0u
#define REDDO2D_TIMELINE_TRANSLATE 1u
#define REDDO2D_TIMELINE_TRANSLATE_X 2u
#define REDDO2D_TIMELINE_TRANSLATE_Y 3u
#define REDDO2D_TIMELINE_SCALE 4u
#define REDDO2D_TIMELINE_SCALE_X 5u
#define REDDO2D_TIMELINE_SCALE_Y 6u
#define REDDO2D_TIMELINE_SHEAR 7u
#define REDDO2D_TIMELINE_SHEAR_X 8u
#define REDDO2D_TIMELINE_SHEAR_Y 9u
#define REDDO2D_TIMELINE_INHERIT 10u
#define REDDO2D_TIMELINE_ATTACHMENT 11u
#define REDDO2D_TIMELINE_RGBA 12u
#define REDDO2D_TIMELINE_RGB 13u
#define REDDO2D_TIMELINE_ALPHA 14u
#define REDDO2D_TIMELINE_RGBA2 15u
#define REDDO2D_TIMELINE_RGB2 16u
#define REDDO2D_TIMELINE_DRAWORDER 17u
#define REDDO2D_TIMELINE_MIX 18u
#define REDDO2D_TIMELINE_POSITION 19u
#define REDDO2D_TIMELINE_SPACING 20u
#define REDDO2D_TIMELINE_INERTIA 21u
#define REDDO2D_TIMELINE_STRENGTH 22u
#define REDDO2D_TIMELINE_DAMPING 23u
#define REDDO2D_TIMELINE_MASS 24u
#define REDDO2D_TIMELINE_WIND 25u
#define REDDO2D_TIMELINE_GRAVITY 26u
#define REDDO2D_TIMELINE_RESET 27u
#define REDDO2D_TIMELINE_TIME 28u
#define REDDO2D_TIMELINE_DEFORM 29u
#define REDDO2D_TIMELINE_SEQUENCE 30u
#define REDDO2D_TIMELINE_EVENT 31u
#define REDDO2D_TIMELINE_FOLDER 32u
#define REDDO2D_TIMELINES 33u
#define REDDO2D_KEY_VALUES 6u
// whether a key of the timeline `line_` names an attachment of a skin
#define REDDO2D_TIMELINE_ATTACHED(line_)                                                                               \
    (((line_) == REDDO2D_TIMELINE_DEFORM) || ((line_) == REDDO2D_TIMELINE_SEQUENCE))

// The values of a deform key. The first is the place of its first offset among the values of the vertices of its
// mesh. Then come the place of its offsets in the table of numbers, and their count
#define REDDO2D_DEFORM_OFFSET 0u
#define REDDO2D_DEFORM_FIRST 1u
#define REDDO2D_DEFORM_COUNT 2u

// The values of a key of a folder of the draw order: the count of its slots, then the set of them. A word of the set
// has a bit for each of REDDO2D_FOLDER_BITS slots, and a double holds it whole
#define REDDO2D_FOLDER_COUNT 0u
#define REDDO2D_FOLDER_SET 1u
#define REDDO2D_FOLDER_WORDS 5u
#define REDDO2D_FOLDER_BITS 52u

// The values of a sequence key: its mode, the place of its first image, and the seconds of each image. Then the
// modes, in the order of Spine
#define REDDO2D_SEQUENCE_MODE 0u
#define REDDO2D_SEQUENCE_INDEX 1u
#define REDDO2D_SEQUENCE_DELAY 2u
#define REDDO2D_SEQUENCE_HOLD 0u
#define REDDO2D_SEQUENCE_ONCE 1u
#define REDDO2D_SEQUENCE_LOOP 2u
#define REDDO2D_SEQUENCE_PINGPONG 3u
#define REDDO2D_SEQUENCE_ONCE_REVERSE 4u
#define REDDO2D_SEQUENCE_LOOP_REVERSE 5u
#define REDDO2D_SEQUENCE_PINGPONG_REVERSE 6u

// The curves of a key. A key has a curve for each of its values that changes from key to key, as in Spine. These are
// REDDO2D_CURVES at most: the seven channels of a color and a dark color
#define REDDO2D_CURVE_LINEAR 0u
#define REDDO2D_CURVE_STEPPED 1u
#define REDDO2D_CURVE_BEZIER 2u
#define REDDO2D_CURVES 7u

// the directions of a tag
#define REDDO2D_TAG_FORWARD 0u
#define REDDO2D_TAG_REVERSE 1u
#define REDDO2D_TAG_PINGPONG 2u

// The values of an event, and of a key of an event. Then the texts of an event: its string and its audio. Each text
// is a place in the table of strings, with its length after it
#define REDDO2D_EVENT_INT 0u
#define REDDO2D_EVENT_FLOAT 1u
#define REDDO2D_EVENT_VOLUME 2u
#define REDDO2D_EVENT_BALANCE 3u
#define REDDO2D_EVENT_VALUES 4u
#define REDDO2D_EVENT_STRING 0u
#define REDDO2D_EVENT_AUDIO 1u

// A bone: its chain, its icon, the place of its parent, REDDO2D_NONE for a root, its given values, and its line
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char icon[REDDO2D_CHAIN_BYTES];
    unsigned int parent;
    unsigned int given;
    unsigned int line;
    double value[REDDO2D_BONE_VALUES];
} Reddo2dBone;

// A `slot`: its chain, and the name of the attachment of the setup pose, empty for none. Then the place of its bone,
// its given values, and its line
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char attachment[REDDO2D_CHAIN_BYTES];
    unsigned int bone;
    unsigned int given;
    unsigned int line;
    double value[REDDO2D_SLOT_VALUES];
} Reddo2dSlot;

// A skin: its name, the places of the names that its keys give in the table of links, and its line. Then comes
// 1 where an export takes it, as `Export` of Spine. Last is the line of its `end`
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int first_link;
    unsigned int links;
    unsigned int line;
    unsigned int exported;
    unsigned int end_line;
} Reddo2dSkin;

// A map of a transform constraint: a property of the target and a property of its bones, each one of
// REDDO2D_PROPERTY_*. The value `from_offset` of the first gives `offset` of the second, and each unit past it gives
// `scale`. With `clamp`, the second stays between `offset` and `max`
typedef struct
{
    unsigned int from;
    unsigned int to;
    float from_offset;
    float offset;
    float max;
    float scale;
} Reddo2dTransformMap;

// the count of the properties, and the most maps of a constraint, one for each pair of them
#define REDDO2D_PROPERTIES 6u
#define REDDO2D_TRANSFORM_MAPS (REDDO2D_PROPERTIES * REDDO2D_PROPERTIES)

// A constraint: its kind, its chain, and the chain of its target with the place of the target. Then its bones in the
// table of links, its given values, and its line. The target of a slider is an animation, and its bone, where it has
// one, is the bone that it reads. Last come the maps of a transform and their count. With none, each property maps to
// itself
typedef struct
{
    unsigned int kind;
    char name[REDDO2D_CHAIN_BYTES];
    char target_name[REDDO2D_CHAIN_BYTES];
    unsigned int target;
    unsigned int first_link;
    unsigned int links;
    unsigned int given;
    unsigned int line;
    double value[REDDO2D_CONSTRAINT_VALUES];
    unsigned int maps;
    Reddo2dTransformMap map[REDDO2D_TRANSFORM_MAPS];
} Reddo2dConstraint;

// An attachment: its type, its name in the `slot`, the image that `path` names, or for a clip the `slot` where it
// ends. Then the places of its `slot` and its skin, its shapes, and its x and y in the table of numbers. Last come its
// given values, its line, and the last line of its body. The chain of the file is the chain of the `slot`, a dot, and
// the name. A placeholder has the skin REDDO2D_NONE, and so the sort puts it after each attachment of a skin.
//
// A mesh holds its vertices in the numbers, as x and y of each. A vertex with weights holds the count of its bones,
// then x, y and the weight for each bone. The bones of the weights are in the table of links, one for each weight.
// `uvs`, `triangles` and `edges` are numbers too, and `vertices` is the count of the vertices. A linked mesh holds the
// place of its parent mesh. Its texts hold the name of its parent and the name of the skin of its parent.
//
// `binds` is the count of the bones that the attachment is bound to, in the order of the bones list of Spine. Each has
// REDDO2D_BIND_NUMBERS numbers, and a link of its own
typedef struct
{
    unsigned int type;
    char name[REDDO2D_CHAIN_BYTES];
    char path[REDDO2D_CHAIN_BYTES];
    unsigned int slot;
    unsigned int skin;
    unsigned int end_slot;
    unsigned int first_shape;
    unsigned int shapes;
    unsigned int first_number;
    unsigned int numbers;
    unsigned int first_uv;
    unsigned int uvs;
    unsigned int first_triangle;
    unsigned int triangles;
    unsigned int first_edge;
    unsigned int edges;
    unsigned int first_link;
    unsigned int links;
    unsigned int first_bind;
    unsigned int first_bind_link;
    unsigned int binds;
    unsigned int first_length;
    unsigned int lengths;
    unsigned int vertices;
    unsigned int weighted;
    unsigned int parent;
    unsigned int text[2u * REDDO2D_LINKED_TEXTS];
    unsigned int given;
    unsigned int line;
    unsigned int end_line;
    double value[REDDO2D_ATTACHMENT_VALUES];
} Reddo2dAttachment;

// A shape: its kind, its numbers, its color 0xRRGGBBAA, and the width of its pen, 0 for a fill. A `path` holds the
// place and the length of its data in the table of strings. Last comes its line
typedef struct
{
    unsigned int kind;
    float number[REDDO2D_SHAPE_NUMBERS];
    unsigned int color;
    float stroke;
    unsigned int data;
    unsigned int data_length;
    unsigned int line;
} Reddo2dShape;

// An event: its name, its values, its texts, and its line
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    double value[REDDO2D_EVENT_VALUES];
    unsigned int text[4];
    unsigned int line;
} Reddo2dEvent;

// An animation: its name, its keys in the table of keys, the time of its last key, its start, and its line. Then the
// bytes of its block in the text, which the read alone uses and leaves at 0, and the line of its `end`. Then comes 1
// for an animation that lies over other animations, as the checkbox `Layered` of Spine says it. Last is 1 where an
// export takes it, as `Export` of Spine
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int first_key;
    unsigned int keys;
    double duration;
    double start;
    unsigned int line;
    unsigned int from;
    unsigned int to;
    unsigned int end_line;
    unsigned int layered;
    unsigned int exported;
} Reddo2dAnimation;

// A key. It holds the place of its bone, `slot`, constraint or event in the table of names, and its timeline. Then come
// its time, its curve, the four numbers of a bezier, its values, and its line. `name` is the attachment of an
// attachment key. The curve and the bezier are those of its `time`.
//
// `owned` is 1 where the statement of the key gives a curve of its own, and `own` is that curve. A bezier of its own
// has four handles for each curve of the key: cx1, cy1, cx2 and cy2. Each cx is a time in seconds, and each cy a
// value in the unit of its curve, as the JSON of Spine 4 gives them.
//
// The states of the handles of the key end the record, each 1 where its statement gives it. `automatic` is 1 where
// the handles take their angle from the keys before and after the key. `separate` is 1 where a move of one handle of
// the key leaves the other handle of the key where it is.
//
// For an event key and a key of the mixes of a constraint, `given` has a bit for each value that the key gives. It
// takes each other value from its event or its constraint. Its `text` holds the place and the length of its string, 0
// for none. `name` is the mesh of a deform key, and its values are REDDO2D_DEFORM_*. `name` is the attachment of a
// sequence key, and its values are REDDO2D_SEQUENCE_*. `skin` is the place of the skin of that attachment, 0 for each
// other key.
//
// A key of a folder of the draw order has the timeline REDDO2D_TIMELINE_FOLDER. `name` has its slots in their order,
// one byte for the place of each, and no end. Its values are REDDO2D_FOLDER_*, and `target` is the first of its slots
// in the setup pose
typedef struct
{
    unsigned int target;
    unsigned int timeline;
    double time;
    unsigned int curve;
    float bezier[4];
    double value[REDDO2D_KEY_VALUES];
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int skin;
    unsigned int given;
    unsigned int text[2];
    unsigned int line;
    unsigned int owned;
    unsigned int own;
    float handles[REDDO2D_CURVES][4];
    unsigned int automatic;
    unsigned int separate;
} Reddo2dKey;

// a tag of frames: its name, its first and last frame, and its direction
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int from;
    unsigned int to;
    unsigned int direction;
    unsigned int line;
} Reddo2dTag;

// The values of a PSD file of the skeleton. First are the scale and the padding of its images. Then come the truths of
// Trim whitespace and of the hidden layers. Last are those of the delete of images that an import leaves over, and of
// Replace attachments
#define REDDO2D_PSD_FILE_SCALE 0u
#define REDDO2D_PSD_FILE_PAD 1u
#define REDDO2D_PSD_FILE_TRIM 2u
#define REDDO2D_PSD_FILE_HIDDEN 3u
#define REDDO2D_PSD_FILE_DELETE 4u
#define REDDO2D_PSD_FILE_REPLACE 5u
#define REDDO2D_PSD_FILE_VALUES 6u
// the bounds of a scale and of a padding of an import, and the PSD files of a skeleton at most
#define REDDO2D_PSD_SCALE_LEAST 0.01f
#define REDDO2D_PSD_SCALE_MOST 64.0f
#define REDDO2D_PSD_PAD_MOST 4096.0f
#define REDDO2D_PSDS 16u

// a PSD file that gave images to the skeleton: its path from the folder of the skeleton, and the settings of its import
typedef struct
{
    char path[REDDO2D_CHAIN_BYTES];
    double value[REDDO2D_PSD_FILE_VALUES];
    unsigned int line;
} Reddo2dPsd;

// The counts of the records of a text, which the first pass gives. Each is the room of its table, at or above the count
// that the read fills. `names` is the room of the table of names, and `strings` the bytes of the table of strings
typedef struct
{
    unsigned int bones;
    unsigned int slots;
    unsigned int skins;
    unsigned int constraints;
    unsigned int attachments;
    unsigned int shapes;
    unsigned int numbers;
    unsigned int links;
    unsigned int events;
    unsigned int animations;
    unsigned int keys;
    unsigned int tags;
    unsigned int psds;
    unsigned int names;
    unsigned int strings;
} Reddo2dSkeletonCounts;

// A skeleton as the read gives it. It holds its name and its head. Then come its tables, each with its count, at the
// room of `room`. The names are in the order of their bytes, and the attachments are in the order of skin, `slot` and
// name. `strings` has the bytes of each `path` data and of each text of a record. A place in it is 1 or more, and a
// record with the place 0 gives no text there.
//
// `across` is 1 where a linked mesh can have its parent in another `slot`
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char images[REDDO2D_CHAIN_BYTES];
    char audio[REDDO2D_CHAIN_BYTES]; // NOSONAR
    double x;
    double y;
    double width;
    double height;
    double fps;
    double reference_scale;
    Reddo2dSkeletonCounts room;
    Reddo2dSkeletonCounts count;
    Reddo2dBone *bones;
    Reddo2dSlot *slots;
    Reddo2dSkin *skins;
    Reddo2dConstraint *constraints;
    Reddo2dAttachment *attachments;
    Reddo2dShape *shapes;
    float *numbers;
    unsigned int *links;
    Reddo2dEvent *events;
    Reddo2dAnimation *animations;
    Reddo2dKey *keys;
    Reddo2dTag *tags;
    Reddo2dPsd *psds;
    Reddo2dNameKey *names;
    char *strings;
    unsigned int across;
} Reddo2dSkeleton;

// The room of each table of the `length` bytes at `text` into `counts_out`. The answer is REDDO2D_READ,
// REDDO2D_NOT_TEXT for a text with a 0 byte, or REDDO2D_TOO_LARGE for a text or a count past its bound
unsigned int reddo2d_skeleton_counted(const Reddo2dSkeletonCfg *args);
// The bytes of a cell that holds each table of `counts`, each at the alignment of a double
unsigned long long reddo2d_skeleton_bytes(const Reddo2dSkeletonCfg *args);
// The tables of `skeleton` laid in the cell at `cell` of the bytes of `counts`, each at the room of `counts`
void reddo2d_skeleton_laid(const Reddo2dSkeletonCfg *args);
// The `length` bytes at `text` read into `skeleton`, which the lay gave its tables. The sorts take cells from `owner`,
// and the read gives each back. The answer is REDDO2D_READ, or a refusal of skeleton_format.md at the line in
// `line_out`. The line is 0 for a refusal that names no line. A refusal leaves the counts of the tables at 0
unsigned int reddo2d_skeleton_read(const Reddo2dSkeletonCfg *args);
// The keys of the `length` bytes at `text` read into `skeleton`, which the lay gave its tables. The text has statements
// of keys alone, with the lines under them and with no `time`. Each key is at the time 0 and linear, in the order of
// the text. The names and the other records are those of `skeleton_read`, and `skeleton` borrows its tables. The answer
// is REDDO2D_READ, or a refusal of skeleton_format.md
unsigned int reddo2d_skeleton_keyed(const Reddo2dSkeletonCfg *args);
// The change of a run of lines of the text of `skeleton` put into its tables, with no read of another line. The
// `lines_count` lines from the line `line` on go out, and the `length` bytes at `text` come in. The records of the
// lines that go out leave their tables, and those of the lines that come in take their places. The answer is
// REDDO2D_READ. Else the caller reads the whole text again, and the tables stay as they were. With REDDO2D_NO_CELL
// alone they can be no whole skeleton.
//
// The run takes bones, `slot` records, constraints, events and tags, each line with one of them. A record can come new,
// go, or change its name. The records that stay can change their order. A run can also be one whole skin or one whole
// animation that comes in or goes out. The run is no read where another record holds one that goes (skeleton_put.c)
unsigned int reddo2d_skeleton_put(const Reddo2dSkeletonCfg *args);
// The same for a run of lines inside of an animation, with the keys and the `time` statements there. `lines` reads the
// lines of the text after the change, with `context`. The run takes the lines beside it up to whole blocks of `time`,
// and
// reads no other line of the text. The text after the change reads as a skeleton.
//
// The answer is that of reddo2d_skeleton_put, and REDDO2D_UNKNOWN for a run that no animation has (skeleton_put_keys.c)
unsigned int reddo2d_skeleton_keys_put(const Reddo2dSkeletonCfg *args);
// The `pieces_count` pieces at `pieces_read` of one edit put into the tables of `skeleton`, in the order of the text.
// Their lines are in `text`, and `way` is what they do. The text after the edit reads as a skeleton. With
// REDDO2D_PIECES_RENAME, each record that comes in is the record of its line, and it keeps its place under its new
// name.
//
// The answer is REDDO2D_READ. Else the skeleton is not whole, and only a read of the whole text makes it so
// (skeleton_put_pieces.c)
unsigned int reddo2d_skeleton_pieces_put(const Reddo2dSkeletonCfg *args);
// A copy of `skeleton_read` laid in the cell `cell` as `skeleton`. The cell has the bytes that reddo2d_skeleton_bytes
// gives for the counts of `skeleton_read`, and the tables of the copy have no more room. With `counts`, the cell and
// the tables have the room of those, each at the count of `skeleton_read` or more
void reddo2d_skeleton_copied(const Reddo2dSkeletonCfg *args);
// The place in the table of names of the thing that `name` names, REDDO2D_NONE where none has it. `scopes` has the bits
// of the scopes that the search looks in, from the first scope on, and 0 looks in each
unsigned int reddo2d_skeleton_found(const Reddo2dSkeletonCfg *args);
// Whether the value of the timeline `timeline` is global in the constraint `constraint` of `skeleton_read`. That is a
// value of a physics constraint with its key of `Global`, and one key then holds it for each such constraint
// (skeleton_curve.c)
int reddo2d_skeleton_global(const Reddo2dSkeletonCfg *args);
// The place that a key of the timeline `timeline` of the constraint `constraint` has as its target. That is
// REDDO2D_SKELETON_GLOBAL for a global value, and the constraint itself for another one (skeleton_curve.c)
unsigned int reddo2d_skeleton_keyed_place(const Reddo2dSkeletonCfg *args);
// The attachment of `skeleton_read` in the skin `skin` and the `slot` `slot` whose name is `name`, by a binary search,
// REDDO2D_NONE where none has it
unsigned int reddo2d_skeleton_attachment(const Reddo2dSkeletonCfg *args);
// The verb of the timeline `timeline`, as a key of the timeline names it. It is "event" for the timeline of events
const char *reddo2d_skeleton_timeline(const Reddo2dSkeletonCfg *args);
// The count of the curves of the key `key_read` of `skeleton_read`, REDDO2D_CURVES at most. The value of each curve at
// the key goes into `values_out` where it is not EMBED_NULL, which holds REDDO2D_CURVES. A channel of a color goes from
// 0 to 1. A deform key gives 0, or 1 where `end` is 1 and the key ends the step before it
unsigned int reddo2d_skeleton_curves(const Reddo2dSkeletonCfg *args);
// The value of each curve of the timeline of the key `key_read` at rest into `values_out`, in the units of the key.
// That is the setup pose of the record where `setup` is 1, and the default of Spine where it is 0. A key of a bone
// is an offset from the setup pose, and a key of a scale a share of it. Thus the setup pose of a bone is 0, and 1 for
// a scale. A curve with no value at rest gives 0
void reddo2d_skeleton_rested(const Reddo2dSkeletonCfg *args);

struct Reddo2dSkeletonCfg
{
    const char *text;
    unsigned int length;
    Reddo2dSkeletonCounts *counts_out;
    const Reddo2dSkeletonCounts *counts;
    void *cell;
    Reddo2dSkeleton *skeleton;
    const Reddo2dSkeleton *skeleton_read;
    const CellOwner *owner;
    unsigned int *line_out;
    unsigned int line;
    unsigned int lines_count;
    const Reddo2dSkeletonPiece *pieces_read;
    unsigned int pieces_count;
    unsigned int way;
    const char *name;
    unsigned int scopes;
    unsigned int constraint;
    unsigned int skin;
    unsigned int slot;
    unsigned int timeline;
    const Reddo2dKey *key_read;
    float *values_out;
    int end;
    int setup;
    int (*lines)(const Reddo2dSkeletonLinesCfg *args);
    const void *context;
};

typedef struct
{
    unsigned int (*counted)(const Reddo2dSkeletonCfg *args);
    unsigned long long (*bytes)(const Reddo2dSkeletonCfg *args);
    void (*laid)(const Reddo2dSkeletonCfg *args);
    unsigned int (*read)(const Reddo2dSkeletonCfg *args);
    unsigned int (*keyed)(const Reddo2dSkeletonCfg *args);
    unsigned int (*put)(const Reddo2dSkeletonCfg *args);
    unsigned int (*keys_put)(const Reddo2dSkeletonCfg *args);
    unsigned int (*pieces_put)(const Reddo2dSkeletonCfg *args);
    void (*copied)(const Reddo2dSkeletonCfg *args);
    unsigned int (*found)(const Reddo2dSkeletonCfg *args);
    unsigned int (*attachment)(const Reddo2dSkeletonCfg *args);
    const char *(*timeline)(const Reddo2dSkeletonCfg *args);
    unsigned int (*curves)(const Reddo2dSkeletonCfg *args);
    void (*rested)(const Reddo2dSkeletonCfg *args);
    int (*global)(const Reddo2dSkeletonCfg *args);
    unsigned int (*keyed_place)(const Reddo2dSkeletonCfg *args);
} Reddo2dSkeletonNs;
EMBED_TABLE_LAYOUT(Reddo2dSkeletonNs, counted, bytes, laid, read, keyed, put, keys_put, pieces_put, copied, found,
                   attachment, timeline, curves, rested, global, keyed_place);
EMBED_TABLE_STORAGE Reddo2dSkeletonNs reddo2d_skeleton EMBED_UNUSED = {
    .counted = reddo2d_skeleton_counted,
    .bytes = reddo2d_skeleton_bytes,
    .laid = reddo2d_skeleton_laid,
    .read = reddo2d_skeleton_read,
    .keyed = reddo2d_skeleton_keyed,
    .put = reddo2d_skeleton_put,
    .keys_put = reddo2d_skeleton_keys_put,
    .pieces_put = reddo2d_skeleton_pieces_put,
    .copied = reddo2d_skeleton_copied,
    .found = reddo2d_skeleton_found,
    .attachment = reddo2d_skeleton_attachment,
    .timeline = reddo2d_skeleton_timeline,
    .curves = reddo2d_skeleton_curves,
    .rested = reddo2d_skeleton_rested,
    .global = reddo2d_skeleton_global,
    .keyed_place = reddo2d_skeleton_keyed_place,
};

#endif
