// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit.h: the transform tools of the setup mode of Spine on one bone of a skeleton. A press on the bone begins a drag.
// The drag takes the matrix of the bone and of its parent from a pose of the setup (pose.h). It also takes the values
// of the statement of the bone. Each move of the pointer then gives the new values of the bone.
//
// The Pose tool of Spine turns a chain of bones until the tip of its last bone reaches the pointer (edit_chain.c).
//
// The tools are Rotate, Translate, Scale and Shear of Spine. Rotate and Shear follow the turn of the pointer round the
// origin of the bone. Translate follows the move of the pointer. Scale follows the stretch of the pointer from the
// origin, along the axes Local, Parent or World. A place is in the units of the pose, as its world gives them.
//
// The statement of the bone then takes the new values in place. Each key that the statement gives keeps its place, and
// a key that it leaves out goes at its end (edit.c)
#ifndef REDDO2D_EDIT_H
#define REDDO2D_EDIT_H
#include "pose.h"
#include "verba_scribo/verba_linea.h"

typedef struct Reddo2dEditCfg Reddo2dEditCfg;

// the transform tools of Spine
#define REDDO2D_TOOL_ROTATE 0u
#define REDDO2D_TOOL_TRANSLATE 1u
#define REDDO2D_TOOL_SCALE 2u
#define REDDO2D_TOOL_SHEAR 3u
#define REDDO2D_TOOLS 4u
// the axes of the tools of Spine
#define REDDO2D_AXES_LOCAL 0u
#define REDDO2D_AXES_PARENT 1u
#define REDDO2D_AXES_WORLD 2u
#define REDDO2D_AXES 3u

// The bit of each value of a bone that a move changes, by its place in the values of a bone (skeleton.h)
#define REDDO2D_EDIT_BIT(value_) (1u << (value_))

// a matrix of the world and its place: the four numbers a, b, c and d, then x and y
typedef struct
{
    float a;
    float b;
    float c;
    float d;
    float x;
    float y;
} Reddo2dEditMatrix;

// A drag of one bone. It holds the tool and the axes, the matrix of the parent as the bone reads it, and the matrix of
// the bone. Then come the values of the statement of the bone, and whether the bone is a root. Then come the place of
// the press and the place of the last move. Last come the turn of the pointer round the origin since the press, in
// degrees, and whether Shear takes the axis x of the bone
typedef struct
{
    unsigned int tool;
    unsigned int axes;
    Reddo2dEditMatrix parent;
    Reddo2dEditMatrix world;
    Reddo2dPoseValues local;
    unsigned int root;
    float from_x;
    float from_y;
    float last_x;
    float last_y;
    float turned;
    unsigned int shear_x;
} Reddo2dEditDrag;

// A drag of the Pose tool of Spine on a chain of bones, each an ancestor of the next. It holds the count of the bones
// and their places in the table of the skeleton, the first bone first. Then, for each bone, come the matrix of its
// parent, its own matrix, the values of its statement, and whether it is a root. Last comes the tip of the last bone
typedef struct
{
    unsigned int count;
    unsigned int bones[REDDO2D_BONES];
    Reddo2dEditMatrix parent[REDDO2D_BONES];
    Reddo2dEditMatrix world[REDDO2D_BONES];
    Reddo2dPoseValues local[REDDO2D_BONES];
    unsigned int root[REDDO2D_BONES];
    float tip_x;
    float tip_y;
} Reddo2dEditChain;

// The drag of the bone `bone` of `pose_read` begun into `drag`, with the tool `tool` and the axes `axes`, at the place
// `x`, `y`. The pose holds its setup and its world
void reddo2d_edit_begun(const Reddo2dEditCfg *args);
// The move of `drag` to the place `x`, `y`, with the new values of the bone into `values_out`. A stretch along an axis
// counts where the press is more than `grip` from the origin along that axis. The answer holds the bit of each value
// that the move changes
unsigned int reddo2d_edit_moved(const Reddo2dEditCfg *args);
// The drag of the Pose tool on the `count` bones at `bones` of `pose_read` begun into `chain`, the first bone first.
// Each bone is an ancestor of the next, and a count past REDDO2D_BONES takes the first REDDO2D_BONES. The tip of the
// last bone lies at its length along its axis x, or one unit along it where it has no length (edit_chain.c)
void reddo2d_edit_chain_begun(const Reddo2dEditCfg *args);
// The move of `chain_read` to the place `x`, `y`. Each bone of the chain turns, the last first, until the tip of the
// last bone reaches the place or the turns end. The new values of each bone go into `values_out`, one for each bone in
// the order of the chain. The answer is the bit of the turn, the one value that changes (edit_chain.c)
unsigned int reddo2d_edit_chain_moved(const Reddo2dEditCfg *args);
// The statement of a bone, the `length` bytes at `text`, onto `out` with the values of `values_read` that the bits of
// `changed` name. 1, or 0 where the text is no statement of a bone or `out` is full
int reddo2d_edit_written(const Reddo2dEditCfg *args);

struct Reddo2dEditCfg
{
    const Reddo2dPose *pose_read;
    unsigned int bone;
    unsigned int tool;
    unsigned int axes;
    float x;
    float y;
    float grip;
    Reddo2dEditDrag *drag;
    const unsigned int *bones;
    unsigned int count;
    Reddo2dEditChain *chain;
    const Reddo2dEditChain *chain_read;
    Reddo2dPoseValues *values_out;
    const Reddo2dPoseValues *values_read;
    unsigned int changed;
    const char *text;
    unsigned int length;
    VerbaLinea *out;
};

typedef struct
{
    void (*begun)(const Reddo2dEditCfg *args);
    unsigned int (*moved)(const Reddo2dEditCfg *args);
    int (*written)(const Reddo2dEditCfg *args);
    void (*chain_begun)(const Reddo2dEditCfg *args);
    unsigned int (*chain_moved)(const Reddo2dEditCfg *args);
} Reddo2dEditNs;
EMBED_TABLE_LAYOUT(Reddo2dEditNs, begun, moved, written, chain_begun, chain_moved);
EMBED_TABLE_STORAGE Reddo2dEditNs reddo2d_edit EMBED_UNUSED = {
    .begun = reddo2d_edit_begun,
    .moved = reddo2d_edit_moved,
    .written = reddo2d_edit_written,
    .chain_begun = reddo2d_edit_chain_begun,
    .chain_moved = reddo2d_edit_chain_moved,
};

#endif
