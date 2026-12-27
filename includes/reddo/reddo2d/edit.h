// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit.h: the transform tools of the setup mode of Spine on one bone of a skeleton. A press on the bone begins a drag.
// The drag takes the matrix of the bone and of its parent from a pose of the setup (pose.h). It also takes the values
// of the statement of the bone. Each move of the pointer then gives the new values of the bone.
//
// The Pose tool of Spine turns a chain of bones until the tip of its last bone reaches the pointer (edit_chain.c).
// The Create tool makes a bone, and the length tool drags the tip of one (edit_bone.c).
//
// The vertices of a path, a `boundingbox` and a clip move as the editor of Spine moves them. A path also takes a new
// knot between two knots, and gives one up. The lines of `vertices` of the attachment then take the new vertices
// (edit_vertex.c, edit_knot.c, edit_vertex_write.c).
//
// The tools are Rotate, Translate, Scale and Shear of Spine. Rotate and Shear follow the turn of the pointer round the
// origin of the bone. Translate follows the move of the pointer. Scale follows the stretch of the pointer from the
// origin, along the axes of the bone. A place is in the units of the pose, as its world gives them.
//
// The statement of the bone then takes the new values in place. Each key that the statement gives keeps its place, and
// a key that it leaves out goes at its end (edit.c)
#ifndef REDDO2D_EDIT_H
#define REDDO2D_EDIT_H
#include "../../graphics/raster/raster.h"
#include "pose.h"
#include "verba_scribo/verba_linea.h"

typedef struct Reddo2dEditCfg Reddo2dEditCfg;
// a mesh in an edit (edit_mesh.h)
typedef struct Reddo2dEditMesh Reddo2dEditMesh;
// the settings of Trace (edit_mesh.h)
typedef struct Reddo2dEditTrace Reddo2dEditTrace;

// the checks of Inherit of Spine for a bone
#define REDDO2D_EDIT_ROTATION 1u
#define REDDO2D_EDIT_SCALE 2u
#define REDDO2D_EDIT_REFLECTION 4u

// The option of Set Parent of Spine for an attachment: a region takes the transform of the region that goes
#define REDDO2D_PARENT_TRANSFORM 1u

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

// The most vertices of an attachment that the vertex tools take, and the most weights and numbers of their vertices.
// The words of the bits of the selected vertices follow, one bit for each vertex
#define REDDO2D_EDIT_VERTICES REDDO2D_PATH_VERTICES
#define REDDO2D_EDIT_WEIGHTS (REDDO2D_EDIT_VERTICES * REDDO2D_VERTEX_BONES)
#define REDDO2D_EDIT_NUMBERS (REDDO2D_EDIT_VERTICES + (3u * REDDO2D_EDIT_WEIGHTS))
#define REDDO2D_EDIT_VERTEX_WORDS (REDDO2D_EDIT_VERTICES / 64u)
_Static_assert((REDDO2D_EDIT_VERTICES % 64u) == 0u, "edit.h: the bits of the selected vertices fill whole words");
// The keys of a move of the handle of a knot. Alt of Spine moves the handle alone, with no move of the handle on the
// other side of the knot. Shift of Spine keeps the angle of the handle, and its length alone changes
#define REDDO2D_EDIT_ALONE 1u
#define REDDO2D_EDIT_ANGLE 2u

// The options of Duplicate of Spine for a skin, a bit for each: Linked meshes, Inherit deform, Duplicate keys and
// Rename attachments. Inherit deform acts with Linked meshes alone
#define REDDO2D_DUPLICATE_LINKED 1u
#define REDDO2D_DUPLICATE_INHERIT 2u
#define REDDO2D_DUPLICATE_KEYS 4u
#define REDDO2D_DUPLICATE_RENAME 8u

// The options of Split of Spine for a bone, a bit for each: Nested and Fibonacci. Then the most bones of a split
#define REDDO2D_SPLIT_NESTED 1u
#define REDDO2D_SPLIT_FIBONACCI 2u
#define REDDO2D_SPLITS 32u

// The options of Compensation of Spine, a bit for each: Images and Bones. With the last one, Images takes the
// attachment `attachment` alone
#define REDDO2D_COMPENSATE_IMAGES 1u
#define REDDO2D_COMPENSATE_BONES 2u
#define REDDO2D_COMPENSATE_ALONE 4u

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

// A copied transform: the name of its bone or of its `slot`, its values, and its matrix in the world
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    Reddo2dPoseValues local;
    Reddo2dEditMatrix world;
} Reddo2dEditTransform;

// The vertices of the attachment of a `slot`, the place of the attachment and its type. Then come the count of the
// vertices, whether they have weights, and the count of their numbers and of their weights. Then come whether a path
// closes and whether its speed is constant, and whether its block gives `lengths`.
// The numbers of the vertices follow, in the order of the attachment (skeleton.h), and the bone of each weight. Then
// come the world place of each vertex, x and y, in the pose of the take. Last are the lines of `bind` with their count:
// the bone of each, and its matrix at the bind
typedef struct
{
    unsigned int slot;
    unsigned int attachment;
    unsigned int type;
    unsigned int vertices;
    unsigned int weighted;
    unsigned int numbers;
    unsigned int weights;
    unsigned int closed;
    unsigned int constant;
    unsigned int lengths;
    float number[REDDO2D_EDIT_NUMBERS];
    unsigned int bone[REDDO2D_EDIT_WEIGHTS];
    float world[2u * REDDO2D_EDIT_VERTICES];
    unsigned int binds;
    unsigned int bind_bone[REDDO2D_BOUND_BONES];
    float bind[REDDO2D_BOUND_BONES][REDDO2D_BIND_NUMBERS];
} Reddo2dEditVertices;

// The soft selection of the Mesh Tools of Spine. Its size is a radius in the world, 0 for none. Its feather is the
// share of the size, from 0 to 1, where the share of a vertex goes down to 0. The first `hull` vertices stay, 0 for
// none. Each vertex of the bits `out` stays too, EMBED_NULL for none
typedef struct
{
    float size;
    float feather;
    unsigned int hull;
    const unsigned long long *out;
} Reddo2dEditSoft;

// A drag of the selected vertices of an attachment. It holds a bit for each selected vertex, the place of the press,
// and the vertices at the press. Where `origin_given` is 1, Rotate and Scale go round `origin` in place of the
// centroid. `share` has the part of the change that each vertex takes: 1 for a selected vertex, and the share of the
// soft selection for another
typedef struct
{
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    float share[REDDO2D_EDIT_VERTICES];
    float from_x;
    float from_y;
    unsigned int origin_given;
    float origin[2];
    Reddo2dEditVertices press;
} Reddo2dEditVertexDrag;

// The change of an attachment in a run of changes. First comes its place in the table. Then come its transform on the
// bone of its `slot` at the press, and its new transform. Last come the bits of the values that change
typedef struct
{
    unsigned int attachment;
    Reddo2dPoseValues from;
    Reddo2dPoseValues to;
    unsigned int changed;
} Reddo2dEditItem;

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
// counts where the press is more than `grip` from the origin along that axis. Each new value keeps two places after
// the point, and a scale keeps three. The answer holds the bit of each value that the move changes
unsigned int reddo2d_edit_moved(const Reddo2dEditCfg *args);
// The numbers of the toolbar of Spine for the tool `tool` in the axes `axes`, two into `transform_out`. `drag` is a
// drag of the bone of `pose_read` at its begin, with any tool. The answer is the count of the numbers, 1 for Rotate and
// else 2.
//
// Rotate gives the rotation of the statement, and in the axes World the angle of the axis x from 0 to 360. Translate
// gives the place from the parent, in the axes of the parent or of the bone, or from the origin of the world. Scale and
// Shear give the values of the statement. In the axes World, Scale gives the length of each axis of the bone in the
// world. A number put is the scale of the statement in each of the axes
unsigned int reddo2d_edit_values_read(const Reddo2dEditCfg *args);
// The number `x` put as the first number that values_read gives, or as the second where `options` is 1. The new values
// of the bone go into `values_out`. The answer holds the bit of each value that changes
unsigned int reddo2d_edit_values_put(const Reddo2dEditCfg *args);
// The drag of the region `attachment` of the skeleton of `pose_read` begun into `drag`, as `begun` does for a bone. The
// parent of the region is the bone of its `slot`. The moves, the numbers of the toolbar and the write are those of a
// bone, and a region has no shear. 1, or 0 for an attachment that is no region (edit_region.c)
int reddo2d_edit_region_begun(const Reddo2dEditCfg *args);
// The same drag for the transform `values_read` on the bone `bone` of `pose_read`, as an attachment with vertices has
// one in the editor (edit_region.c)
void reddo2d_edit_region_placed(const Reddo2dEditCfg *args);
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
// The vertices of the attachment of the `slot` `slot` of `pose_read` into `vertices_out`, with their world places in
// the pose. 1, or 0 where the attachment is no path, `boundingbox` or clip, or passes the bounds (edit_vertex.c)
int reddo2d_edit_vertices_taken(const Reddo2dEditCfg *args);
// The vertex of `vertices_read` nearest the place `x`, `y`, REDDO2D_NONE where no vertex is inside `grip` of the place
// (edit_vertex.c)
unsigned int reddo2d_edit_vertex_found(const Reddo2dEditCfg *args);
// The drag of the vertices of the `slot` `slot` of `pose_read` begun into `vertex_drag`, at the place `x`, `y`. The
// bits of `vertex_picks` name the selected vertices. Where `places_read` is not EMBED_NULL, it is the origin of Rotate
// and Scale. `soft_read` is the soft selection, EMBED_NULL for none. 1, or 0 where the take refuses (edit_vertex.c)
int reddo2d_edit_vertices_begun(const Reddo2dEditCfg *args);
// The move of `vertex_drag_read` to the place `x`, `y`, with the new vertices into `vertices_out`. The bones of
// `pose_read` take the move back into the numbers of each vertex, and the bits of `keep` name the keys of the move.
//
// A selected vertex moves with the pointer, and a selected knot carries its two handles. A moved handle turns the
// handle on the other side of its knot, where the selection and `keep` hold neither that handle nor Alt.
// A handle moves along its own line where `keep` holds Shift (edit_vertex.c)
void reddo2d_edit_vertices_moved(const Reddo2dEditCfg *args);
// The tool `tool` on the vertices of `vertex_drag_read`, from its press to the place `x`, `y`, with the new vertices
// into `vertices_out`. It takes the selected vertices, or each vertex where the drag selects none. Rotate and Scale go
// round the origin of the drag, or round the centroid of them where the drag has none.
//
// Scale stretches along the axes of the bone of the `slot`. An axis along which the press is within `grip` of the
// origin keeps its scale. With REDDO2D_EDIT_ANGLE in `keep`, Rotate turns by steps of 15 degrees. Shear changes
// nothing (edit_vertex_tool.c)
void reddo2d_edit_vertices_transformed(const Reddo2dEditCfg *args);
// The centroid of the vertices that a tool takes, two numbers into `transform_out`. `places_read` has the places of the
// `count` vertices of an attachment of the type `options`, and the bits of `vertex_picks` name the selected ones. The
// answer is the count of the vertices that the tool takes (edit_vertex_tool.c)
unsigned int reddo2d_edit_vertices_centered(const Reddo2dEditCfg *args);
// The share of each of the `count` vertices at `places_read` in the soft selection `soft_read`, into `shares_out`. The
// attachment is of the type `options`, and the bits of `vertex_picks` name the selected vertices. A selected vertex has
// the share 1, and another has the share of its way to the nearest selected one.
//
// A knot of a path gives its share to its handles, and the three keep the selection where it has one of them. With no
// selection each share is 0 (edit_vertex_tool.c)
void reddo2d_edit_vertices_softened(const Reddo2dEditCfg *args);
// A bit into `picks_out` for each vertex of `vertices_read` that stands off its place in the setup pose of
// `skeleton_read`, on one of its bones at least. The bits fill REDDO2D_EDIT_VERTEX_WORDS words (edit_vertex.c)
void reddo2d_edit_vertices_deformed(const Reddo2dEditCfg *args);
// A new knot on the path of `vertices_read` at the place on its curves nearest `x`, `y`, into `vertices_out`. The knot
// splits its curve, and the curve keeps its shape. The new knot takes the bones and the weights of the nearer knot of
// its curve. A polygon takes one new vertex on its nearest edge in the same way.
// Where `sources_out` is not EMBED_NULL, it takes the place in `vertices_read` of each vertex of `vertices_out`,
// REDDO2D_NONE for a new one. 1, or 0 where no curve or edge is inside `grip` of the place, or the vertices are at
// their bound (edit_knot.c)
int reddo2d_edit_knot_inserted(const Reddo2dEditCfg *args);
// The vertex `vertex` of `vertices_read` deleted into `vertices_out`. A vertex of a path takes its knot and both its
// handles with it. `sources_out` is that of a new knot. 1, or 0 where a path has two knots or a polygon
// has three vertices (edit_knot.c)
int reddo2d_edit_vertex_deleted(const Reddo2dEditCfg *args);
// A new knot after the last knot of the path of `vertices_read`, at the place `x`, `y`, into `vertices_out`. Its two
// handles lie on it. A polygon takes one vertex. Its numbers take the place into the axes of the bone of the `slot` in
// `pose_read`. The two sets can be one. 1, or 0 where the vertices have weights or are at their bound (edit_knot_new.c)
int reddo2d_edit_knot_appended(const Reddo2dEditCfg *args);
// The handles of the knot `vertex` of the path of `vertices_read` pulled into `vertices_out`. The handle after the knot
// goes to the place `x`, `y`, and the handle before it to the place across the knot. The vertex `vertex` of a polygon
// goes to the place itself. The two sets can be one. 1, or 0 where `vertex` is no knot or the vertices have weights
int reddo2d_edit_knot_pulled(const Reddo2dEditCfg *args);
// The block of the attachment of `vertices_read` in the `length` bytes at `text`, onto `out` with the new vertices.
// The block begins at the line `line`, from 1, and ends at its `end`. The count of its lines goes into `lines_out`.
//
// The lines of `vertices` give way to new lines at the place of the first of them, with the bones of `skeleton_read`.
// An attachment with no body takes one with an `end`. A path gives its `lengths` where its block gave them or its speed
// is not constant. The statement takes the value `value_word` for the key `key_word` where that is not EMBED_NULL. 1,
// or 0 where the block has no `end` or `out` is full (edit_vertex_write.c)
int reddo2d_edit_vertices_written(const Reddo2dEditCfg *args);
// The block of the path, the `boundingbox` or the clip `attachment` of `skeleton_read` with its vertices
// `vertices_read`, and its deform keys. The vertices before the edit are `vertices_from_read`. Each vertex keeps its
// offsets in a key, and `sources_read` gives its place before the edit. A new vertex has no offset, as in Spine. Where
// `sources_read` is EMBED_NULL, all the vertices are new and the keys go. `pose_read` is the setup pose.
//
// The change goes onto `out` as one run of the text, with its lines into `places_out` as skin_duplicated gives them.
// The line of the attachment in the new text goes into `lines_out`. `key_word` and `value_word` are those of
// vertices_written. 1, or 0 where `out` is full (edit_vertex_keys.c)
int reddo2d_edit_vertices_carried(const Reddo2dEditCfg *args);
// The statement of an attachment, the `length` bytes at `text`, onto `out` with the value `value_word` for the key
// `key_word`. A key that the statement leaves out goes at its end. 1, or 0 where the text is no statement of an
// attachment or `out` is full (edit_keyed.c)
int reddo2d_edit_attachment_keyed(const Reddo2dEditCfg *args);
// The statement of a bone, a `slot` or a constraint, the `length` bytes at `text`, onto `out` with the value
// `value_word` for the key `key_word`. A key that the statement leaves out goes at its end. A `value_word` of
// EMBED_NULL takes the key and its value out. 1, or 0 where the text has no chain or `out` is full (edit_keyed.c)
int reddo2d_edit_keyed(const Reddo2dEditCfg *args);
// Add to Skin of Spine. The skin statement, the `length` bytes at `text`, goes onto `out` with the chain `value_word`
// at the end of its list `key_word`: `bones`, `ik`, `transform`, `path` or `physics`. 1, or 0 where the text is no
// skin statement, the list names the chain, or `out` is full (edit_keyed.c)
int reddo2d_edit_skin_linked(const Reddo2dEditCfg *args);
// The skin statement, the `length` bytes at `text`, onto `out` with no chain `value_word` in its list `key_word`.
// A list with no other chain goes out with its key. 1, or 0 where the list does not name the chain or `out` is full
// (edit_keyed.c)
int reddo2d_edit_skin_unlinked(const Reddo2dEditCfg *args);
// The block of a new skin of `skeleton_read` onto `out`, as New Skin of Spine makes it. The line from 1 before which it
// goes goes into `lines_out`, 0 for the end of the text. 1, or 0 where no name is free or `out` is full
// (edit_skin.c)
int reddo2d_edit_skin_made(const Reddo2dEditCfg *args);
// Duplicate of Spine for the skin `skin` of `skeleton_read`, with the bits of REDDO2D_DUPLICATE_* in `options`. The
// `length` bytes at `text` are the text of the read. The change goes onto `out` as one run of the text.
//
// The run takes the place of the lines between the two lines from 1 that go into `places_out`. Each is 0 for the end of
// the text. The line of the new skin statement in the new text goes into `lines_out`. The name of the new skin goes
// into `name_out` of REDDO2D_CHAIN_BYTES. 1, or 0 where the skins are at their bound, no name is free, a new image is
// too long, or `out` is full (edit_duplicate.c)
int reddo2d_edit_skin_duplicated(const Reddo2dEditCfg *args);
// The `placeholder` statement of a new skin placeholder of the `slot` `slot` onto `out`. The line from 1 before which
// it goes goes into `lines_out`, the line after the statement of the `slot`. 1, or 0 where the `slot` is past the
// table, no name is free, the chain is too long or `out` is full (edit_skin.c)
int reddo2d_edit_placeholder_made(const Reddo2dEditCfg *args);
// Set Parent of Spine for the attachment `attachment` of `skeleton_read`. It moves into the skin `skin` as the
// attachment `value_word` of the `slot` `slot`, and the attachment there goes. The `length` bytes at `text` are the
// text of the read. The change goes onto `out` as one run of the text, with its lines into `places_out` as
// skin_duplicated gives them. With REDDO2D_PARENT_TRANSFORM in `options`, a region takes the place, the rotation and
// the scale of the region that goes, in place of its own.
//
// The line of the attachment in the new text goes into `lines_out`. 1, or 0 with nothing to use in `out`. That is for
// an attachment at its new place, a place past a table, a chain that is too long, or a full `out`. A parent of a linked
// mesh does not go for another attachment.
//
// A mesh goes to a new `slot` alone, and so does a linked mesh. The key `slot` of a linked mesh then names the `slot`
// of its mesh (edit_parent.c)
int reddo2d_edit_attachment_parented(const Reddo2dEditCfg *args);
// New Skin Placeholder of Spine for the attachment `attachment` of `skeleton_read`. It moves into the skin `skin` under
// the name of a new placeholder of its `slot`. The rest is as for attachment_parented (edit_skin.c)
int reddo2d_edit_placeholder_parented(const Reddo2dEditCfg *args);
// `New Bounding Box`, `New Clipping`, `New Path` and `New Point` of Spine for the `slot` `slot` of `skeleton_read`, or
// for the bone `bone` where `slot` is REDDO2D_NONE. `options` is the type of the attachment, a REDDO2D_ATTACHMENT_*
// value. The bone takes a new `slot`, the last in the draw order. The `slot` shows the new attachment, which has no
// vertices, from the skin `default`.
//
// For `New Linked Mesh` the type is REDDO2D_ATTACHMENT_LINKEDMESH, and `attachment` is the mesh of the `slot`, or a
// linked mesh of it. The linked mesh then goes after the mesh in its skin. The `length` bytes at `text` are the text of
// the read. The change goes onto `out` as one run of the text, with its lines into `places_out` as skin_duplicated
// gives them.
//
// The line of the attachment in the new text goes into `lines_out`. 1, or 0 for another type, where `slot` or `bone` is
// past its table, no name is free, a chain is too long or `out` is full (edit_attachment.c)
int reddo2d_edit_attachment_made(const Reddo2dEditCfg *args);

// A region attachment for each of the `count` images whose names are in `words_read`, as Spine makes them from the
// images of the tree. The `slot` `slot` of `skeleton_read` takes them and shows the first one. Where `slot` is
// REDDO2D_NONE, the bone `bone` takes a new `slot` for each. A region at `attachment` gives its transform to the new
// ones. With `pose_read`, an image of a bone takes the place `x`, `y` in the world, and else the origin of the bone.
//
// The `length` bytes at `text` are the text of the read. The change goes onto `out` as one run of the text, with its
// lines into `places_out` as skin_duplicated gives them. The line of the first attachment in the new text goes into
// `lines_out`. 1, or 0 where a place is past its table, the tables are at their bounds, a name is too long or `out` is
// full (edit_image.c)
int reddo2d_edit_image_made(const Reddo2dEditCfg *args);
typedef struct
{
    int (*made)(const Reddo2dEditCfg *args);
} Reddo2dEditImageNs;
EMBED_TABLE_LAYOUT(Reddo2dEditImageNs, made);
EMBED_TABLE_STORAGE Reddo2dEditImageNs reddo2d_edit_image EMBED_UNUSED = {
    .made = reddo2d_edit_image_made,
};

// A drop of the skin `skin` on the skin `skin_to`, as Spine 4.3 has it. Each attachment of the first that the second
// does not have goes to the end of the block of the second. `attachment` names one attachment that goes alone,
// REDDO2D_NONE for all of them. The options, the run and its lines are those of skin_duplicated.
//
// The line of the statement of `skin_to` in the new text goes into `lines_out`. 1, or 0 where no attachment goes, where
// the two skins are the same, a new image is too long, or `out` is full (edit_duplicate.c)
int reddo2d_edit_skin_merged(const Reddo2dEditCfg *args);
typedef struct
{
    int (*merged)(const Reddo2dEditCfg *args);
} Reddo2dEditSkinNs;
EMBED_TABLE_LAYOUT(Reddo2dEditSkinNs, merged);
EMBED_TABLE_STORAGE Reddo2dEditSkinNs reddo2d_edit_skin EMBED_UNUSED = {
    .merged = reddo2d_edit_skin_merged,
};

// Compensation of Spine for the bones whose bits are in `vertex_picks`, by the bits `options`. Each has its new values
// at its place in `values_read`, which has room for REDDO2D_BONES. `poses` has two poses, and the first holds the
// skeleton with its old values. The second takes the new values, and those of each child bone with Bones.
//
// `changed_out` has the bits of the values of each of REDDO2D_BONES that change, and takes those of the child bones
// too. The answer is `options`, or 0 where no changed bone has a matrix with an inverse (edit_compensate.c)
unsigned int reddo2d_edit_compensation_posed(const Reddo2dEditCfg *args);
// The statements of that Compensation onto `out`, each as a piece in `pieces_out`. `poses`, `vertex_picks` and
// `changed_read` are those of the call before, and `options` has the bits of the user. `vertices_out` is room for the
// vertices of an attachment. `lines` gives the lines of each statement, and those of the body of an attachment with
// vertices.
//
// The `count` attachments of `items_read` take their own change first, in the order of the table. An attachment with
// vertices moves them, and a mesh takes the rotation and the scale in its statement too.
//
// Where `bones` is not EMBED_NULL, it has the bone that each `slot` has in the first pose. An attachment then goes from
// that bone to the bone of its `slot` in the second pose. An attachment that stays on a bone with no change keeps its
// statement then.
//
// The pieces take the same lines for each value of the bones. The first line goes into `lines_out`. 1, or 0 where a
// statement does not read or `out` is full (edit_compensate.c)
int reddo2d_edit_compensation_written(const Reddo2dEditCfg *args);
// The vertices of the attachment `attachment` after that Compensation into `vertices_out`, for a deform in animate
// mode. The other fields are those of the call before. A linked mesh takes the change that `items_read` has for its
// parent. 1, or 0 where its `slot` does not show it, it has no vertices, or nothing changes it (edit_compensate.c)
int reddo2d_edit_compensation_deformed(const Reddo2dEditCfg *args);

// The statement of a new bone of the Create tool onto `out`, with its origin at the place `x`, `y` in `pose_read`. Its
// parent is the bone `bone` of `skeleton_read`, or REDDO2D_NONE for the first bone of a skeleton. The statement goes
// after the last bone under the parent. The `length` bytes at `text` are the text of the read.
//
// The line that it goes before goes into both of `places_out`, 0 for the end of the text. Its own line goes into
// `lines_out`. 1, or 0 where the bones are at their bound, no name is free, the matrix of the parent has no inverse or
// `out` is full (edit_bone.c)
int reddo2d_edit_bone_made(const Reddo2dEditCfg *args);
// A new bone with the chain `name_read` after the bones under the bone `bone` of `skeleton_read`, with no transform of
// its own. The slots with a chain under it go to it. `lines` gives the line before the new one, and the two go onto
// `out` and into `pieces_out`. The line of the new bone goes into `lines_out`. 1, or 0 where the bones are at their
// bound or `out` is full (edit_slots.c)
int reddo2d_edit_bone_named(const Reddo2dEditCfg *args);
// The statement of a new `slot` on the bone `bone` of `skeleton_read` onto `out`, the last one in the draw order. Its
// name is `value_word`, or a number after it. The line that it goes before goes into both of `places_out`, 0 for the
// end of the text, and its own line into `lines_out`. 1, or 0 where no name is free or `out` is full
// (edit_attachment.c)
int reddo2d_edit_bone_slot_made(const Reddo2dEditCfg *args);
// Split of Spine for the bones of `skeleton_read` whose bits are in `vertex_picks`. Each of them with a length becomes
// `count` bones along its axis x, and keeps its child bones and its slots. `options` has the bits of REDDO2D_SPLIT_*.
// `poses` is one pose, which takes the place of each bone with no constraint.
//
// The change goes onto `out` as one run of the `length` bytes at `text`. The first line goes into `places_out`, and
// then the line after the last, 0 for the end of the text. The new line of the bone `bone` goes into `lines_out`. The
// bits of the same bones in the new table go into `picks_out`, which is 0 before the call.
//
// 1, or 0 with no bone to split, a `count` past the bounds, a chain that is too long or a full `out`. A parent whose
// matrix has no inverse gives 0 too (edit_bone_split.c)
int reddo2d_edit_bone_split(const Reddo2dEditCfg *args);
// the most bones that each bone in `vertex_picks` can become with the options `options`. 1 where no name fits, and 0
// where none of them has a length (edit_bone_split.c)
unsigned int reddo2d_edit_bone_splits(const Reddo2dEditCfg *args);
// The drag of the Create tool on the bone `bone` of `poses`, one pose that takes the values. The origin goes to the
// place `places_read`, and the axis x points at the place `x`, `y`, with the length up to it. The bone has the values
// `values_read` at the press, and its new values go into `values_out`.
//
// A place inside `grip` of the press gives a length of 0 and keeps the rotation. The answer has the bits of the values
// (edit_bone.c)
unsigned int reddo2d_edit_bone_drawn(const Reddo2dEditCfg *args);
// The paste of the transform `copy_read` onto the bone or the attachment whose drag is `drag_read`, in the axes
// `axes`. Local gives it the copied values, and World puts it at the copied place in the world. The length and the
// inherit of a bone stay.
//
// The new values go into `values_out`, and the answer has the bits of those that change. A parent whose matrix has no
// inverse takes no paste in World (edit_transform.c)
unsigned int reddo2d_edit_transform_pasted(const Reddo2dEditCfg *args);
// The vertices at the press of `vertex_drag_read` into `vertices_out`, each at its world place in `places_read`, x and
// y. The pose is `pose_read` (edit_transform.c)
void reddo2d_edit_transform_vertices(const Reddo2dEditCfg *args);
// The drag of the tip of the bone `bone` of `poses` from the place `places_read` to `x`, `y`. The pose has the values
// at the press and takes the new ones. Each bone whose bit is in `vertex_picks` takes the same change of its length.
// With REDDO2D_EDIT_ALONE in `keep`, each child bone of them moves along the axis x by the change of its parent.
//
// The bits of the values that change go into `changed_out`, for each of REDDO2D_BONES. 1, or 0 where the matrix of the
// bone has no inverse (edit_bone.c)
int reddo2d_edit_bone_stretched(const Reddo2dEditCfg *args);
// The move of the drag `drag` given to another bone, whose own drag at the same press is `drag_read`. In the axes Local
// or Parent each bone takes the same amount along its own axes, and in World the same way in the world. Rotate and
// Shear turn each round its own origin, and an axis that Scale keeps on the first bone keeps on each.
//
// `grip` and `keep` are those of the move. The new values go into `values_out`, and the answer has the bits of those
// that the move changes (edit_bone.c)
unsigned int reddo2d_edit_bone_followed(const Reddo2dEditCfg *args);
// The ways of X and Y that the tool of `drag_read` counts along in its axes, each of the length 1, as four numbers into
// `transform_out`. 1, or 0 where an axis has no length (edit_bone.c)
int reddo2d_edit_bone_axed(const Reddo2dEditCfg *args);
// The statements of the bones of `skeleton_read` whose bits are in `vertex_picks` onto `out`, each with a new value for
// the key `key_word`. The value of the bone at the place `n` is the word `n` of `words_read`, EMBED_NULL to take the
// key out. The run and `places_out` are those of `reddo2d_edit_bone_written`. 1, or 0 with no bone named or a full
// `out` (edit_bone.c)
int reddo2d_edit_bone_keyed(const Reddo2dEditCfg *args);
// The checks of Inherit of Spine, bits of REDDO2D_EDIT_*, for the code `options` of `inherit` (edit_bone.c)
unsigned int reddo2d_edit_bone_checks(const Reddo2dEditCfg *args);
// The code of `inherit` for the checks `options`. Reflection can be off only while Rotation is on and Scale is off
// (edit_bone.c)
unsigned int reddo2d_edit_bone_coded(const Reddo2dEditCfg *args);
// the word of `inherit` for the checks `options`, EMBED_NULL for its default (edit_bone.c)
const char *reddo2d_edit_bone_inherited(const Reddo2dEditCfg *args);
// The statements of the bones of `pose_read` that `changed_read` names onto `out`, each with its values of the pose. It
// is one run of the `length` bytes at `text`, from the first of them to the last. The first line goes into
// `places_out`, and then the line after the last, 0 for the end of the text. 1, or 0 with no bone named or a full `out`
// (edit_bone.c)
int reddo2d_edit_bone_written(const Reddo2dEditCfg *args);

struct Reddo2dEditCfg
{
    const Reddo2dPose *pose_read;
    unsigned int bone;
    unsigned int parent;
    unsigned int tool;
    unsigned int axes;
    float x;
    float y;
    float grip;
    Reddo2dEditDrag *drag;
    const Reddo2dEditDrag *drag_read;
    const unsigned int *bones;
    unsigned int count;
    Reddo2dEditChain *chain;
    const Reddo2dEditChain *chain_read;
    Reddo2dPoseValues *values_out;
    const Reddo2dPoseValues *values_read;
    unsigned int changed;
    unsigned int *changed_out;
    const unsigned int *changed_read;
    const Reddo2dEditItem *items_read;
    const Reddo2dEditTransform *copy_read;
    Reddo2dPose *poses;
    const char *text;
    unsigned int length;
    // the lines of the text for an edit with no text, and the pieces of the change (edit_tree.h)
    int (*lines)(const Reddo2dSkeletonLinesCfg *args);
    const void *context;
    PlatformArray *pieces_out;
    VerbaLinea *out;
    const Reddo2dSkeleton *skeleton_read;
    unsigned int slot;
    unsigned int kind;
    unsigned int target;
    unsigned int constraint;
    // the constraint at each place of a new order
    const unsigned int *order_read;
    unsigned int vertex;
    unsigned int keep;
    unsigned int line;
    unsigned int *lines_out;
    const unsigned long long *vertex_picks;
    Reddo2dEditVertices *vertices_out;
    const Reddo2dEditVertices *vertices_read;
    const Reddo2dEditVertices *vertices_from_read;
    // the place that each vertex had before an edit, REDDO2D_NONE for a new one
    unsigned int *sources_out;
    const unsigned int *sources_read;
    Reddo2dEditVertexDrag *vertex_drag;
    const Reddo2dEditVertexDrag *vertex_drag_read;
    const char *key_word;
    const char *value_word;
    const char *const *words_read;
    unsigned int skin;
    unsigned int skin_to;
    unsigned int attachment;
    unsigned int options;
    unsigned int *places_out;
    char *name_out;
    const char *name_read;
    float image_width;
    float image_height;
    const Reddo2dEditMesh *mesh_read;
    const Reddo2dEditMesh *mesh_from_read;
    Reddo2dEditMesh *mesh_out;
    const float *places_read;
    const Reddo2dEditSoft *soft_read;
    float *shares_out;
    float *transform_out;
    const float *transform_read;
    unsigned int vertex_to;
    unsigned int edge;
    unsigned long long *picks_out;
    const Raster *image_read;
    const Reddo2dEditTrace *trace_read;
    const Reddo2dSequence *sequence_read;
    const CellOwner *owner;
};

typedef struct
{
    void (*begun)(const Reddo2dEditCfg *args);
    unsigned int (*moved)(const Reddo2dEditCfg *args);
    int (*written)(const Reddo2dEditCfg *args);
    void (*chain_begun)(const Reddo2dEditCfg *args);
    unsigned int (*chain_moved)(const Reddo2dEditCfg *args);
    int (*vertices_taken)(const Reddo2dEditCfg *args);
    unsigned int (*vertex_found)(const Reddo2dEditCfg *args);
    int (*vertices_begun)(const Reddo2dEditCfg *args);
    void (*vertices_moved)(const Reddo2dEditCfg *args);
    int (*knot_inserted)(const Reddo2dEditCfg *args);
    int (*vertex_deleted)(const Reddo2dEditCfg *args);
    int (*knot_appended)(const Reddo2dEditCfg *args);
    int (*knot_pulled)(const Reddo2dEditCfg *args);
    int (*vertices_written)(const Reddo2dEditCfg *args);
    int (*attachment_keyed)(const Reddo2dEditCfg *args);
    int (*skin_made)(const Reddo2dEditCfg *args);
    int (*placeholder_made)(const Reddo2dEditCfg *args);
    int (*keyed)(const Reddo2dEditCfg *args);
    int (*skin_linked)(const Reddo2dEditCfg *args);
    int (*skin_unlinked)(const Reddo2dEditCfg *args);
    int (*skin_duplicated)(const Reddo2dEditCfg *args);
    int (*attachment_parented)(const Reddo2dEditCfg *args);
    int (*placeholder_parented)(const Reddo2dEditCfg *args);
    int (*attachment_made)(const Reddo2dEditCfg *args);
} Reddo2dEditNs;
EMBED_TABLE_LAYOUT(Reddo2dEditNs, begun, moved, written, chain_begun, chain_moved, vertices_taken, vertex_found,
                   vertices_begun, vertices_moved, knot_inserted, vertex_deleted, knot_appended, knot_pulled,
                   vertices_written, attachment_keyed, skin_made, placeholder_made, keyed, skin_linked, skin_unlinked,
                   skin_duplicated, attachment_parented, placeholder_parented, attachment_made);
EMBED_TABLE_STORAGE Reddo2dEditNs reddo2d_edit EMBED_UNUSED = {
    .begun = reddo2d_edit_begun,
    .moved = reddo2d_edit_moved,
    .written = reddo2d_edit_written,
    .chain_begun = reddo2d_edit_chain_begun,
    .chain_moved = reddo2d_edit_chain_moved,
    .vertices_taken = reddo2d_edit_vertices_taken,
    .vertex_found = reddo2d_edit_vertex_found,
    .vertices_begun = reddo2d_edit_vertices_begun,
    .vertices_moved = reddo2d_edit_vertices_moved,
    .knot_inserted = reddo2d_edit_knot_inserted,
    .vertex_deleted = reddo2d_edit_vertex_deleted,
    .knot_appended = reddo2d_edit_knot_appended,
    .knot_pulled = reddo2d_edit_knot_pulled,
    .vertices_written = reddo2d_edit_vertices_written,
    .attachment_keyed = reddo2d_edit_attachment_keyed,
    .skin_made = reddo2d_edit_skin_made,
    .placeholder_made = reddo2d_edit_placeholder_made,
    .keyed = reddo2d_edit_keyed,
    .skin_linked = reddo2d_edit_skin_linked,
    .skin_unlinked = reddo2d_edit_skin_unlinked,
    .skin_duplicated = reddo2d_edit_skin_duplicated,
    .attachment_parented = reddo2d_edit_attachment_parented,
    .placeholder_parented = reddo2d_edit_placeholder_parented,
    .attachment_made = reddo2d_edit_attachment_made,
};

// the numbers of the tools in the toolbar
typedef struct
{
    unsigned int (*read)(const Reddo2dEditCfg *args);
    unsigned int (*put)(const Reddo2dEditCfg *args);
} Reddo2dEditValuesNs;
EMBED_TABLE_LAYOUT(Reddo2dEditValuesNs, read, put);
EMBED_TABLE_STORAGE Reddo2dEditValuesNs reddo2d_edit_values EMBED_UNUSED = {
    .read = reddo2d_edit_values_read,
    .put = reddo2d_edit_values_put,
};

// Compensation of Spine
typedef struct
{
    unsigned int (*posed)(const Reddo2dEditCfg *args);
    int (*written)(const Reddo2dEditCfg *args);
    int (*deformed)(const Reddo2dEditCfg *args);
} Reddo2dEditCompensationNs;
EMBED_TABLE_LAYOUT(Reddo2dEditCompensationNs, posed, written, deformed);
EMBED_TABLE_STORAGE Reddo2dEditCompensationNs reddo2d_edit_compensation EMBED_UNUSED = {
    .posed = reddo2d_edit_compensation_posed,
    .written = reddo2d_edit_compensation_written,
    .deformed = reddo2d_edit_compensation_deformed,
};

// The statement `key_word` of the head of the `length` bytes at `text`, `images` or `audio`, with the name `value_word`
// onto `out`. It goes in the place of the lines from `lines_out[0]` up to `lines_out[1]`, from 1. An empty name takes
// the statement out. The answer is 1, or 0 where the text stays as it is and where `out` is full (edit_head.c)
int reddo2d_edit_head_put(const Reddo2dEditCfg *args);
typedef struct
{
    int (*put)(const Reddo2dEditCfg *args);
} Reddo2dEditHeadNs;
EMBED_TABLE_LAYOUT(Reddo2dEditHeadNs, put);
EMBED_TABLE_STORAGE Reddo2dEditHeadNs reddo2d_edit_head EMBED_UNUSED = {
    .put = reddo2d_edit_head_put,
};

// The statement of a new event onto `out`, as New Event of Spine. Its name is `event`, or `event` and the first number
// from 2 that no other thing has. With an audio file in `value_word`, the event has that audio path, and it takes the
// path with no end as its name. The line that it goes before goes into `lines_out`, from 1, and 0 for the end of the
// text. The answer is 1, or 0 where `out` is full (edit_event.c)
int reddo2d_edit_event_made(const Reddo2dEditCfg *args);
// New Event of Spine
typedef struct
{
    int (*made)(const Reddo2dEditCfg *args);
} Reddo2dEditEventNs;
EMBED_TABLE_LAYOUT(Reddo2dEditEventNs, made);
EMBED_TABLE_STORAGE Reddo2dEditEventNs reddo2d_edit_event EMBED_UNUSED = {
    .made = reddo2d_edit_event_made,
};

// The block of a new animation onto `out`, as New Animation of Spine. Its name is `animation`, or `animation` and the
// first number from 2 that no other thing has. It goes at the end of the text, and thus `lines_out` takes 0. The answer
// is 1, or 0 where `out` is full (edit_animation.c)
int reddo2d_edit_animation_made(const Reddo2dEditCfg *args);
// New Animation of Spine
typedef struct
{
    int (*made)(const Reddo2dEditCfg *args);
} Reddo2dEditAnimationNs;
EMBED_TABLE_LAYOUT(Reddo2dEditAnimationNs, made);
EMBED_TABLE_STORAGE Reddo2dEditAnimationNs reddo2d_edit_animation EMBED_UNUSED = {
    .made = reddo2d_edit_animation_made,
};

// The sequence `sequence_read` given to the attachment `attachment` of `skeleton_read`, a region with no shapes, a
// mesh or a linked mesh. A count of 0 takes the sequence out, and each of its keys goes too. `value_word` is the new
// path, and EMBED_NULL keeps the path. The `length` bytes at `text` are the text of the skeleton, and the cells come
// from `owner`.
//
// The change goes onto `out` as one run of the text. The first line goes into `places_out`, and then the line after
// the last, 0 for the end of the text. 1, or 0 where the attachment takes no such sequence or a room is full
// (edit_sequence.c)
int reddo2d_edit_sequence_put(const Reddo2dEditCfg *args);
typedef struct
{
    int (*put)(const Reddo2dEditCfg *args);
} Reddo2dEditSequenceNs;
EMBED_TABLE_LAYOUT(Reddo2dEditSequenceNs, put);
EMBED_TABLE_STORAGE Reddo2dEditSequenceNs reddo2d_edit_sequence EMBED_UNUSED = {
    .put = reddo2d_edit_sequence_put,
};

// Whether a constraint of the kind `kind`, REDDO2D_CONSTRAINT_*, takes the `count` bones at `bones` and the target
// `target`. The target of a path constraint is a `slot`, and a physics constraint has none (edit_constraint.c). The
// next two are in that file too
int reddo2d_edit_constraint_allowed(const Reddo2dEditCfg *args);
// The statement of a new constraint of the same onto `out`. Its name is the word of its kind, or that word and the
// first number from 2 that no other thing has. The line that it goes before goes into `lines_out`, from 1, and 0 for
// the end of the text. 1, or 0 where the constraint does not take them or `out` is full
int reddo2d_edit_constraint_made(const Reddo2dEditCfg *args);
// The statement at `text`, `length` bytes, of the constraint `constraint` onto `out`, with the same as its bones and
// its target. 1, or 0 where the constraint does not take them or `out` is full
int reddo2d_edit_constraint_named(const Reddo2dEditCfg *args);
// The order `order_read` as the keys `order` of the constraints of the `length` bytes at `text`. The change goes onto
// `out` as one run of the text. The first line goes into `places_out`, and then the line after the last. 1, or 0 where
// each constraint has its place now, `order_read` does not hold each one once or `out` is full
int reddo2d_edit_constraint_ordered(const Reddo2dEditCfg *args);

typedef struct
{
    int (*allowed)(const Reddo2dEditCfg *args);
    int (*made)(const Reddo2dEditCfg *args);
    int (*named)(const Reddo2dEditCfg *args);
    int (*ordered)(const Reddo2dEditCfg *args);
} Reddo2dEditConstraintNs;
EMBED_TABLE_LAYOUT(Reddo2dEditConstraintNs, allowed, made, named, ordered);
EMBED_TABLE_STORAGE Reddo2dEditConstraintNs reddo2d_edit_constraint EMBED_UNUSED = {
    .allowed = reddo2d_edit_constraint_allowed,
    .made = reddo2d_edit_constraint_made,
    .named = reddo2d_edit_constraint_named,
    .ordered = reddo2d_edit_constraint_ordered,
};

// the paste of a transform and of vertices
typedef struct
{
    unsigned int (*pasted)(const Reddo2dEditCfg *args);
    void (*vertices)(const Reddo2dEditCfg *args);
} Reddo2dEditTransformNs;
EMBED_TABLE_LAYOUT(Reddo2dEditTransformNs, pasted, vertices);
EMBED_TABLE_STORAGE Reddo2dEditTransformNs reddo2d_edit_transform EMBED_UNUSED = {
    .pasted = reddo2d_edit_transform_pasted,
    .vertices = reddo2d_edit_transform_vertices,
};

// the Create tool and the length tool on the bones
typedef struct
{
    int (*made)(const Reddo2dEditCfg *args);
    int (*named)(const Reddo2dEditCfg *args);
    int (*slot_made)(const Reddo2dEditCfg *args);
    int (*split)(const Reddo2dEditCfg *args);
    unsigned int (*splits)(const Reddo2dEditCfg *args);
    unsigned int (*drawn)(const Reddo2dEditCfg *args);
    int (*stretched)(const Reddo2dEditCfg *args);
    unsigned int (*followed)(const Reddo2dEditCfg *args);
    int (*axed)(const Reddo2dEditCfg *args);
    int (*written)(const Reddo2dEditCfg *args);
    int (*keyed)(const Reddo2dEditCfg *args);
    unsigned int (*checks)(const Reddo2dEditCfg *args);
    unsigned int (*coded)(const Reddo2dEditCfg *args);
    const char *(*inherited)(const Reddo2dEditCfg *args);
} Reddo2dEditBoneNs;
EMBED_TABLE_LAYOUT(Reddo2dEditBoneNs, made, named, slot_made, split, splits, drawn, stretched, followed, axed, written,
                   keyed, checks, coded, inherited);
EMBED_TABLE_STORAGE Reddo2dEditBoneNs reddo2d_edit_bone EMBED_UNUSED = {
    .made = reddo2d_edit_bone_made,
    .named = reddo2d_edit_bone_named,
    .slot_made = reddo2d_edit_bone_slot_made,
    .split = reddo2d_edit_bone_split,
    .splits = reddo2d_edit_bone_splits,
    .drawn = reddo2d_edit_bone_drawn,
    .stretched = reddo2d_edit_bone_stretched,
    .followed = reddo2d_edit_bone_followed,
    .axed = reddo2d_edit_bone_axed,
    .written = reddo2d_edit_bone_written,
    .keyed = reddo2d_edit_bone_keyed,
    .checks = reddo2d_edit_bone_checks,
    .coded = reddo2d_edit_bone_coded,
    .inherited = reddo2d_edit_bone_inherited,
};

// Bone Order Up of Spine for `keep` 0, and Bone Order Down for 1. Each bone whose bit is in `vertex_picks` draws one
// place later or earlier, and it stays after its parent. The bones under a bone go up with it where they must. A bone
// with no place to go stays.
//
// The change goes onto `out` as one run of the `length` bytes at `text`. The first line goes into `places_out`, and
// then the line after the last. The bits of the same bones at their new places go into `picks_out`, and the new line of
// the bone `bone` into `lines_out`. 1, or 0 where no bone moves or `out` is full (edit_bone_order.c)
int reddo2d_edit_bones_stepped(const Reddo2dEditCfg *args);

typedef struct
{
    int (*stepped)(const Reddo2dEditCfg *args);
} Reddo2dEditBonesNs;
EMBED_TABLE_LAYOUT(Reddo2dEditBonesNs, stepped);
EMBED_TABLE_STORAGE Reddo2dEditBonesNs reddo2d_edit_bones EMBED_UNUSED = {
    .stepped = reddo2d_edit_bones_stepped,
};

// The statements of the slots of `skeleton_read` whose bits are in `vertex_picks` onto `out`, each with a new value for
// the key `key_word`, as `reddo2d_edit_bone_keyed` does it for bones (edit_bone.c)
int reddo2d_edit_slots_keyed(const Reddo2dEditCfg *args);
// The draw order `order_read` given to the setup pose of `skeleton_read`, the `slot` at each place. The `slot`
// statements take their new order on the same lines, and each key of the draw order keeps its order. `lines` gives the
// lines from the first `slot` that moves to the last one. The change goes onto `out` and into `pieces_out`, and the
// first line that changes into `lines_out`. 1, or 0 where the order is not new, does not hold each `slot` once, or has
// no room (dopesheet_order.c)
int reddo2d_edit_slots_ordered(const Reddo2dEditCfg *args);

typedef struct
{
    int (*keyed)(const Reddo2dEditCfg *args);
    int (*ordered)(const Reddo2dEditCfg *args);
} Reddo2dEditSlotsNs;
EMBED_TABLE_LAYOUT(Reddo2dEditSlotsNs, keyed, ordered);
EMBED_TABLE_STORAGE Reddo2dEditSlotsNs reddo2d_edit_slots EMBED_UNUSED = {
    .keyed = reddo2d_edit_slots_keyed,
    .ordered = reddo2d_edit_slots_ordered,
};

// the tools of the toolbar on a region
typedef struct
{
    int (*begun)(const Reddo2dEditCfg *args);
    void (*placed)(const Reddo2dEditCfg *args);
} Reddo2dEditRegionNs;
EMBED_TABLE_LAYOUT(Reddo2dEditRegionNs, begun, placed);
EMBED_TABLE_STORAGE Reddo2dEditRegionNs reddo2d_edit_region EMBED_UNUSED = {
    .begun = reddo2d_edit_region_begun,
    .placed = reddo2d_edit_region_placed,
};

// the tools of the toolbar on the vertices of an attachment
typedef struct
{
    void (*transformed)(const Reddo2dEditCfg *args);
    unsigned int (*centered)(const Reddo2dEditCfg *args);
    void (*softened)(const Reddo2dEditCfg *args);
    void (*deformed)(const Reddo2dEditCfg *args);
    int (*carried)(const Reddo2dEditCfg *args);
} Reddo2dEditVerticesNs;
EMBED_TABLE_LAYOUT(Reddo2dEditVerticesNs, transformed, centered, softened, deformed, carried);
EMBED_TABLE_STORAGE Reddo2dEditVerticesNs reddo2d_edit_vertices EMBED_UNUSED = {
    .transformed = reddo2d_edit_vertices_transformed,
    .centered = reddo2d_edit_vertices_centered,
    .softened = reddo2d_edit_vertices_softened,
    .deformed = reddo2d_edit_vertices_deformed,
    .carried = reddo2d_edit_vertices_carried,
};

#endif
