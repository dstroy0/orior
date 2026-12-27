// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose.h: the pose of a skeleton at one time, as the runtimes of Spine give it. The setup puts the values of the file
// on each bone, `slot` and constraint. An animation then puts the values of its keys at a time, through their curves.
// Last, the world gives each bone its matrix from its parent, and then applies the constraints in their order.
//
// A bone holds its local values, which the setup and the keys put. The world copies them to the applied values, and
// its matrix comes from those. A constraint changes the applied values, and the bones under it take their matrices
// again. The pose holds no cell: its tables are at the bounds of a skeleton (pose.c, pose_animation.c,
// pose_constraint.c, pose_path.c, pose_physics.c, pose_skin.c, pose_slider.c, pose_track.c).
//
// The skin of the pose chooses its skin bones and its skin constraints, as in Spine. A bone or a constraint that is not
// active moves nothing. A `slot` of a bone that is not active shows no attachment after the world
//
// A physics constraint keeps its state from one pose to the next in a Reddo2dPhysics, apart from the pose. A track
// entry plays one animation from its start, and steps the pose and its physics by the time since the step before
#ifndef REDDO2D_POSE_H
#define REDDO2D_POSE_H
#include "../physics/physics.h"
#include "skeleton.h"

typedef struct Reddo2dPoseCfg Reddo2dPoseCfg;

// the words of the bits of the active bones and of the active constraints, a bit for each
#define REDDO2D_POSE_BONE_WORDS (REDDO2D_BONES / 64u)
#define REDDO2D_POSE_CONSTRAINT_WORDS ((REDDO2D_CONSTRAINTS + 63u) / 64u)

// the values of a bone that its matrix comes from, its length along its axis x, and its inherit
typedef struct
{
    float x;
    float y;
    float rotation;
    float scale_x;
    float scale_y;
    float shear_x;
    float shear_y;
    float length;
    unsigned int inherit;
} Reddo2dPoseValues;

// A bone of a pose: its local values and its applied values, then its matrix and its place in the world
typedef struct
{
    Reddo2dPoseValues local;
    Reddo2dPoseValues applied;
    float a;
    float b;
    float c;
    float d;
    float world_x;
    float world_y;
} Reddo2dPoseBone;

// A `slot` of a pose: its tint in red, green, blue and alpha from 0 to 1, its dark color, and whether it has one. Then
// its attachment in the table of the skeleton, REDDO2D_NONE for none. Then comes the deform key of its mesh in the
// table of keys, REDDO2D_NONE for none. The share of the way to the next key follows.
//
// The numbers that an editor holds for its attachment come next, in the order of the attachment. They take the place
// of its own numbers and of the deform key, and are EMBED_NULL for none. Last is the image of the sequence of its
// attachment, REDDO2D_NONE for that of the setup pose
typedef struct
{
    float color[4];
    float dark[3];
    unsigned int has_dark;
    unsigned int attachment;
    unsigned int deform_key;
    float deform_share;
    const float *numbers;
    unsigned int sequence;
} Reddo2dPoseSlot;

// what a slider can change in a pose beside its bones: the `slot` records, the draw order and the values of the
// constraints
typedef struct
{
    Reddo2dPoseSlot slots[REDDO2D_SLOTS];
    unsigned int order[REDDO2D_SLOTS];
    float constraint[REDDO2D_CONSTRAINTS][REDDO2D_CONSTRAINT_VALUES];
} Reddo2dPoseUnslid;

// The modes of the physics of a world, the words of Physics of Spine. With `none`, a physics constraint moves nothing.
// With `reset`, each physics constraint comes to rest, then takes an update. With `update`, its springs step by the
// time since the update before. With `pose`, its bone takes the offsets of the last update, and no spring steps
#define REDDO2D_PHYSICS_NONE 0u
#define REDDO2D_PHYSICS_RESET 1u
#define REDDO2D_PHYSICS_UPDATE 2u
#define REDDO2D_PHYSICS_POSE 3u

// The state of one physics constraint from one update to the next, as PhysicsConstraint of Spine keeps it. It holds
// its clock and its springs of x, y, turn and scale. Then come the place of its bone at the update before, its place
// after that update, and the tip of the bone after it. Then come the time of the update before, and whether the next
// update starts from rest.
//
// `limited` is 1 where the last update had a move past the limit. `failed` is 1 from the time that a spring left the
// range of its numbers, up to the next reset
typedef struct
{
    PhysicsClock clock;
    PhysicsSpring x;
    PhysicsSpring y;
    PhysicsSpring rotate;
    PhysicsSpring scale;
    float ux;
    float uy;
    float cx;
    float cy;
    float tx;
    float ty;
    double last_time;
    unsigned int reset;
    unsigned int limited;
    unsigned int failed;
} Reddo2dPhysicsConstraint;

// the state of each physics constraint of a skeleton, in the order of the table of constraints
typedef struct
{
    Reddo2dPhysicsConstraint constraints[REDDO2D_CONSTRAINTS];
} Reddo2dPhysics;

// A track entry, as AnimationState of Spine plays one animation. It holds the animation and the time of the
// animation where the play starts. Then come the time since the start and the time of the animation at the step
// before. Then comes whether the play loops: a loop goes from the start to the end, then from 0 back to the start.
// Last is the count of the steps of the physics that the calls of `forwarded` took
typedef struct
{
    unsigned int animation;
    double start;
    double track_time;
    double last;
    unsigned int loop;
    unsigned int steps;
} Reddo2dTrackEntry;

// A pose of `skeleton` in its skin `skin`, REDDO2D_NONE for the default skin alone. The skins of the pose follow, the
// one whose attachments win first, and their count. It holds the place of the root, its bones and its `slot` records,
// and the draw order as the `slot` at each place. Then come the values of each constraint, in the row of
// Reddo2dConstraint, which the keys of a mix change. The constraints follow in the order of their `order`, which the
// setup sorts once.
//
// Then come a bit for each bone and a bit for each constraint, 1 where it is active in the skin. The setup finds them.
// Then comes the count of the matrices of bones that the last world worked out. A bone that a constraint moves counts
// again, and so does each bone under it.
//
// A slider changes the `slot` records, the draw order and the values of the constraints in the world. `slid` is 1 after
// such a world. The three tables of `unslid` are those of before it, and the next world begins with them again
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    unsigned int skin;
    unsigned int skins[REDDO2D_SKINS];
    unsigned int skins_count;
    float x;
    float y;
    Reddo2dPoseBone bones[REDDO2D_BONES];
    Reddo2dPoseSlot slots[REDDO2D_SLOTS];
    unsigned int order[REDDO2D_SLOTS];
    float constraint[REDDO2D_CONSTRAINTS][REDDO2D_CONSTRAINT_VALUES];
    unsigned int constraints[REDDO2D_CONSTRAINTS];
    Reddo2dPhysics *physics;
    unsigned int physics_mode;
    double time;
    unsigned long long bones_active[REDDO2D_POSE_BONE_WORDS];
    unsigned long long constraints_active[REDDO2D_POSE_CONSTRAINT_WORDS];
    unsigned int transforms;
    unsigned int slid;
    Reddo2dPoseUnslid unslid;
} Reddo2dPose;
_Static_assert((REDDO2D_BONES % 64u) == 0u, "pose.h: the bits of the bones fill whole words");

// The setup pose of `skeleton_read` in the skin `skin` put on `pose`, at the place `x`, `y`. A `slot` finds its
// attachment in the skin first, then in the skin `default`. The skin chooses the active bones and constraints. With
// `every_bone` each bone is active, as in Spine with Hide viewport skin bones off.
//
// The `pins` skins at `pins_read` are the pinned skins of Spine, the top one first. A `slot` finds its attachment in
// the skin `skin` first where the pins do not have it, then in each pin from the top. The bones and the constraints of
// each of these skins are active
void reddo2d_pose_setup(const Reddo2dPoseCfg *args);
// The bits of the bones and the constraints of `skeleton_read` that are active in the skin `skin`, as the setup pose
// finds them. They go into `bones_out`, REDDO2D_POSE_BONE_WORDS words, and `constraints_out`,
// REDDO2D_POSE_CONSTRAINT_WORDS words. `every_bone` makes each bone active, and `pins_read` has the pinned skins
// (pose_skin.c)
void reddo2d_pose_active(const Reddo2dPoseCfg *args);
// The keys of the animation `animation` at the time `time` in seconds put on `pose`. A timeline before its first key
// leaves the pose as it is. A time past the last key holds the last key. With `stepped`, each key holds up to the next
// one, as Stepped of the Playback view of Spine shows an animation
void reddo2d_pose_animated(const Reddo2dPoseCfg *args);
// The matrix of each bone of `pose`, and then the constraints of its skeleton in their order. A physics constraint
// takes its state from `physics`, by the mode `physics_mode` at the time `time` in seconds. With no `physics`, a
// physics constraint moves nothing
void reddo2d_pose_world(const Reddo2dPoseCfg *args);
// The local values that give the bone `bone` of `pose` its matrix after the world, into `values_out`. They hold what
// the constraints did, against the parent as the world left it. A value that no constraint changed is that of the pose
void reddo2d_pose_constrained(const Reddo2dPoseCfg *args);
// The value of the curve of the key `key_read` at `percent`, from 0 to 1 of the step to the next key. A key with a
// bezier of its own gives `percent`, as each of its values takes its own curve through reddo2d_pose_bezier
float reddo2d_pose_curved(const Reddo2dPoseCfg *args);
// The value at the time `time` of a bezier of Spine 4 from the time `start` to the time `stop`. The value goes from
// `from` to `to`, through the four handles at `handles_read`: cx1, cy1, cx2 and cy2
float reddo2d_pose_bezier(const Reddo2dPoseCfg *args);
// The world places of the vertices of the attachment of the `slot` `slot` of `pose_read`, after the world. The
// attachment is a mesh, a path, a `boundingbox` or a clip. Each vertex puts x and y into `positions_out`, which has
// room for `room` numbers. A linked mesh takes the vertices of its parent. The answer is the count of the vertices, or
// 0 where the attachment has none or the room is too small
unsigned int reddo2d_pose_vertices(const Reddo2dPoseCfg *args);
// The deform of the `slot` `slot` of `pose_read` added onto the numbers of its attachment at `positions_out`, in the
// order of the attachment. That is x and y of each vertex. A vertex with weights gives the count of its bones, then x,
// y and the weight of each bone. `room` is the count of the numbers. A linked mesh takes the numbers of its parent. The
// answer is 1, or 0 where the attachment has no vertices or the room is too small (pose_mesh.c)
int reddo2d_pose_deformed(const Reddo2dPoseCfg *args);
// The box of the regions and the meshes of `pose_read` in the world into the four numbers at `box_out`: left, top,
// right and bottom. The vertices of a mesh go through `positions_out`, which has room for `room` numbers. A mesh with
// more vertices is not in the box. The answer is 1, or 0 where nothing has a size (pose_box.c)
int reddo2d_pose_boxed(const Reddo2dPoseCfg *args);

struct Reddo2dPoseCfg
{
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dPose *pose;
    const Reddo2dPose *pose_read;
    unsigned int skin;
    const unsigned int *pins_read;
    unsigned int pins;
    float x;
    float y;
    unsigned int animation;
    double time;
    const Reddo2dKey *key_read;
    float percent;
    unsigned int slot;
    unsigned int bone;
    Reddo2dPoseValues *values_out;
    float *positions_out;
    unsigned int room;
    float *box_out;
    Reddo2dPhysics *physics;
    Reddo2dPhysics *physics_out;
    unsigned int physics_mode;
    Reddo2dTrackEntry *track;
    double start;
    unsigned int start_given;
    unsigned int loop;
    unsigned int stepped;
    double stop;
    float from;
    float to;
    const float *handles_read;
    unsigned int every_bone;
    unsigned long long *bones_out;
    unsigned long long *constraints_out;
    unsigned int constraint;
};

// A sequence of `images` images, `passed` seconds after its key. `amounts_read` has the values of the key at the
// places REDDO2D_SEQUENCE_*
typedef struct
{
    const double *amounts_read;
    double passed;
    unsigned int images;
} Reddo2dSequenceCfg;
// The index of a key there that goes on as the sequence does. The next one is the place of the image on show, from 0
// (pose_sequence.c)
unsigned int reddo2d_pose_sequence_index(const Reddo2dSequenceCfg *args);
unsigned int reddo2d_pose_sequence_image(const Reddo2dSequenceCfg *args);
typedef struct
{
    unsigned int (*index)(const Reddo2dSequenceCfg *args);
    unsigned int (*image)(const Reddo2dSequenceCfg *args);
} Reddo2dSequenceNs;
EMBED_TABLE_LAYOUT(Reddo2dSequenceNs, index, image);
EMBED_TABLE_STORAGE Reddo2dSequenceNs reddo2d_sequence EMBED_UNUSED = {
    .index = reddo2d_pose_sequence_index,
    .image = reddo2d_pose_sequence_image,
};

typedef struct
{
    void (*setup)(const Reddo2dPoseCfg *args);
    void (*animated)(const Reddo2dPoseCfg *args);
    void (*world)(const Reddo2dPoseCfg *args);
    float (*curved)(const Reddo2dPoseCfg *args);
    float (*bezier)(const Reddo2dPoseCfg *args);
    unsigned int (*vertices)(const Reddo2dPoseCfg *args);
    int (*deformed)(const Reddo2dPoseCfg *args);
    void (*active)(const Reddo2dPoseCfg *args);
    int (*boxed)(const Reddo2dPoseCfg *args);
    void (*constrained)(const Reddo2dPoseCfg *args);
} Reddo2dPoseNs;
EMBED_TABLE_LAYOUT(Reddo2dPoseNs, setup, animated, world, curved, bezier, vertices, deformed, active, boxed,
                   constrained);
EMBED_TABLE_STORAGE Reddo2dPoseNs reddo2d_pose EMBED_UNUSED = {
    .setup = reddo2d_pose_setup,
    .animated = reddo2d_pose_animated,
    .world = reddo2d_pose_world,
    .curved = reddo2d_pose_curved,
    .bezier = reddo2d_pose_bezier,
    .vertices = reddo2d_pose_vertices,
    .deformed = reddo2d_pose_deformed,
    .active = reddo2d_pose_active,
    .boxed = reddo2d_pose_boxed,
    .constrained = reddo2d_pose_constrained,
};

// The position handle of the path constraint `constraint` of `pose_read`, after the world (pose_path.c). The place of
// its position on the path goes into `positions_out`, x and y. For an open path, four places follow it: one length
// before the start, the start, the end, and one length past it. The answer is one of the three
#define REDDO2D_PATH_NONE 0u
#define REDDO2D_PATH_CLOSED 1u
#define REDDO2D_PATH_OPEN 2u
#define REDDO2D_PATH_PLACES 10u
unsigned int reddo2d_pose_path_handle(const Reddo2dPoseCfg *args);
// The position of the constraint on its path that is nearest to `x`, `y` in the world, into `positions_out`. It is a
// share of the length or a length, as the mode of the position gives it. 1, or 0 with no path
int reddo2d_pose_path_nearest(const Reddo2dPoseCfg *args);

typedef struct
{
    unsigned int (*handle)(const Reddo2dPoseCfg *args);
    int (*nearest)(const Reddo2dPoseCfg *args);
} Reddo2dPathNs;
EMBED_TABLE_LAYOUT(Reddo2dPathNs, handle, nearest);
EMBED_TABLE_STORAGE Reddo2dPathNs reddo2d_path EMBED_UNUSED = {
    .handle = reddo2d_pose_path_handle,
    .nearest = reddo2d_pose_path_nearest,
};

// The play of the animation `animation` of `skeleton_read` begun on `track`, with `loop`. The play starts at
// `start` where `start_given` is 1, else at the start of the animation in the file. Each physics constraint of
// `physics` comes to rest
void reddo2d_track_begun(const Reddo2dPoseCfg *args);
// The play of `track` moved to the time `time` in seconds since its start. A time below the time of the step
// before takes that time, as the time of a play only grows. Then `pose` takes the setup pose `pose_read`, the keys of
// the animation at its time, and the world, with the physics of `physics` in the mode `update`. A reset key that the
// step passes brings its constraint to rest. The answer is the time of the animation
double reddo2d_track_stepped(const Reddo2dPoseCfg *args);
// The play of `track` moved to the time `time` as Spine fast forwards its physics. The physics steps from the start of
// the play at the highest FPS of the physics constraints. Thus the pose at a time is the same for each count of the
// calls before it. The pose between two steps takes a copy of the state, and the state stays at the step before. The
// answer is that of `stepped`. One play takes the calls of one of the two alone.
//
// The physics at `time` goes into `physics_out` where it is not EMBED_NULL
double reddo2d_track_forwarded(const Reddo2dPoseCfg *args);
// The constraints of the reset keys of the animation `animation` after the second `start` up to the second `stop`, each
// brought to rest in `physics` at the time `time`. A `stop` before `start` goes past the end and on from 0
void reddo2d_track_resets(const Reddo2dPoseCfg *args);

typedef struct
{
    void (*begun)(const Reddo2dPoseCfg *args);
    double (*stepped)(const Reddo2dPoseCfg *args);
    double (*forwarded)(const Reddo2dPoseCfg *args);
    void (*resets)(const Reddo2dPoseCfg *args);
} Reddo2dTrackNs;
EMBED_TABLE_LAYOUT(Reddo2dTrackNs, begun, stepped, forwarded, resets);
EMBED_TABLE_STORAGE Reddo2dTrackNs reddo2d_track EMBED_UNUSED = {
    .begun = reddo2d_track_begun,
    .stepped = reddo2d_track_stepped,
    .forwarded = reddo2d_track_forwarded,
    .resets = reddo2d_track_resets,
};

#endif
