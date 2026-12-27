// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_row.h: a row of the tree of the skeleton editor, and how it comes from the skeleton. Each call reads
// what its caller gives and holds no state. The editor adds what comes from the user: the selection, the open rows, the
// key buttons and the visibility dots (skeleton_tree_row.c)
#ifndef R2D_SKELETON_TREE_ROW_H
#define R2D_SKELETON_TREE_ROW_H
#include "../../../includes/reddo/reddo2d/tree.h"
#include "../../../includes/reddo/reddo2d/warning.h"
#include "skeleton_media.h"

typedef struct R2dSkeletonTreeRowCfg R2dSkeletonTreeRowCfg;

// the deepest depth of a row
#define R2D_SKELETON_EDITOR_TREE_DEEPEST 16u

// The visibility dot of a skin in the tree. A row has no dot, or the dot of a skin that is not active, or the dot of
// the active skin
#define R2D_SKELETON_TREE_DOT_NONE 0u
#define R2D_SKELETON_TREE_DOT_OFF 1u
#define R2D_SKELETON_TREE_DOT_ON 2u
#define R2D_SKELETON_TREE_DOT_SKIN 3u

// The property `Export` of a node: a node that has none, then off and on
#define R2D_SKELETON_EXPORT_NONE 0u
#define R2D_SKELETON_EXPORT_OFF 1u
#define R2D_SKELETON_EXPORT_ON 2u

// Mesh of an attachment: an attachment with no Mesh, a region of an image, a mesh, and a linked mesh
#define R2D_SKELETON_MESH_NONE 0u
#define R2D_SKELETON_MESH_OFF 1u
#define R2D_SKELETON_MESH_ON 2u
#define R2D_SKELETON_MESH_LINKED 3u

// The filters of the tree, as Spine names the types of its nodes, and their count. Then come the bits of all of them,
// and those of the attachments
#define R2D_SKELETON_TREE_FILTER_BONES 0u
#define R2D_SKELETON_TREE_FILTER_SLOTS 1u
#define R2D_SKELETON_TREE_FILTER_PLACEHOLDERS 2u
#define R2D_SKELETON_TREE_FILTER_REGION 3u
#define R2D_SKELETON_TREE_FILTER_MESH 4u
#define R2D_SKELETON_TREE_FILTER_BOUNDINGBOX 5u
#define R2D_SKELETON_TREE_FILTER_CLIPPING 6u
#define R2D_SKELETON_TREE_FILTER_PATH 7u
#define R2D_SKELETON_TREE_FILTER_POINT 8u
#define R2D_SKELETON_TREE_FILTERS 9u
#define R2D_SKELETON_TREE_FILTER_ALL ((1u << R2D_SKELETON_TREE_FILTERS) - 1u)
#define R2D_SKELETON_TREE_FILTER_ATTACHMENTS (R2D_SKELETON_TREE_FILTER_ALL & ~7u)

// A row of the tree: its kind, one of REDDO2D_TREE_*, its depth from 0, and the line of its statement from 1. A group
// with no records has the line 0. The state of the key button follows, one of
// R2D_SKELETON_EDITOR_KEY_*. A path has the button of its deform, and a `slot` has that of the attachment that it
// shows. It is R2D_SKELETON_EDITOR_KEY_OFF outside animate mode and for each other row.
//
// An attachment has a paperclip icon at the left of its button, one of R2D_SKELETON_TREE_CLIP_*.
//
// The button at its right comes next, one of R2D_SKELETON_TREE_DOT_*. A skin and an animation show a dot. A bone or a
// constraint with `skin true` shows the skin icon. Then comes 1 where a press on the skin icon picked the row. Last
// come the name that the row shows and the name of its skin. The skin is empty but for an attachment under a
// placeholder with Show all skin attachments on.
//
// The count of the bytes at the start of the name that the row leaves out stands before the name. With Hide skin names
// on, that is the name of the active skin and its slash, and an ellipsis draws there. It is 0 for each other row.
//
// The Mesh of an attachment comes after the line, one of R2D_SKELETON_MESH_*, then 1 for a mesh with Wireframe on. Then
// comes 1 for a linked mesh with Inherit timelines on.
//
// A bone and a `slot` of the hierarchy have a visibility dot for the viewport, R2D_SKELETON_TREE_DOT_ON or
// R2D_SKELETON_TREE_DOT_OFF. It is R2D_SKELETON_TREE_DOT_NONE for each other row.
//
// The identity of the row comes first in the record. `parent` is 1 where the row has rows under it, and `closed` is 1
// where its arrow hides them. `selected` is 1 for a row of the selection.
// `taken` is 1 where the selection keeps the row by its identity, as it does a row that is no bone and no constraint.
// `layered` is 1 for an animation with its checkbox on.
//
// `exports` is the property `Export` of a skin, of an attachment or of an animation, one of
// R2D_SKELETON_EXPORT_*.
// `matched` is 1 where the text of the search matches the name of the row.
//
// `filter` is the type of the node for the filters, R2D_SKELETON_TREE_FILTER_*, or R2D_SKELETON_TREE_FILTERS for a row
// that no filter takes out. `out` is 1 where a filter takes the row out. `indent` is the depth with no row that is out,
// and `leads` is 1 where a row under it can show.
//
// `records` is the kind of the records of a folder or of a group, REDDO2D_NONE for each other row. A record in a folder
// leaves the path of the folder out of its name, as the rows over it show the path. `elided` is 1 where an ellipsis
// takes the place of the bytes that the name leaves out. `pathed` is 1 for a `slot` that shows the path of its folder
// in a dimmer color there.
//
//
// Last in the record are the annotations of a bone or a `slot`, and their count. Each is the place of a constraint,
// with R2D_SKELETON_NOTE_TARGET where the row is its target. A row shows the first R2D_SKELETON_NOTES of them
#define R2D_SKELETON_NOTES 4u
#define R2D_SKELETON_NOTE_TARGET 0x80000000u
typedef struct
{
    unsigned long long id;
    unsigned int parent;
    unsigned int closed;
    unsigned int kind;
    unsigned int depth;
    unsigned int matched;
    unsigned int filter;
    unsigned int out;
    unsigned int indent;
    unsigned int leads;
    unsigned int line;
    unsigned int mesh;
    unsigned int wireframe;
    unsigned int inherits;
    unsigned int key_state;
    unsigned int clip;
    unsigned int viewport;
    unsigned int dot;
    unsigned int picked;
    unsigned int selected;
    unsigned int taken;
    unsigned int layered;
    unsigned int exports;
    // a bit for each type of node that the row belongs to or uses, in the order of R2D_SKELETON_RELATED_*
    unsigned int related;
    unsigned int hidden;
    unsigned int elided;
    unsigned int pathed;
    unsigned int records;
    // the place of the bone of the row, REDDO2D_NONE for a row of another kind
    unsigned int bone;
    char name[REDDO2D_CHAIN_BYTES];
    char skin[REDDO2D_CHAIN_BYTES];
    unsigned int note_count;
    unsigned int notes[R2D_SKELETON_NOTES];
    // 1 where the row has a warning (warning.h), and 1 for a constraint that moves nothing. The skins on show do not
    // have such a one, or each of its mixes is 0 in the setup pose
    unsigned int warned;
    unsigned int inactive;
    // The kind of a constraint, REDDO2D_NONE for a row of another kind. Then comes the bone that gives its icon the
    // color, REDDO2D_NONE for none
    unsigned int constraint;
    unsigned int constraint_bone;
    // for a file under Images or Audio, 1 where the skeleton does not use it and 2 where it does, else 0. Then 1 for a
    // file in the selection
    unsigned int media;
    unsigned int media_lit;
    // 1 for an image that an import of a PSD file wrote
    unsigned int media_psd;
} R2dSkeletonTreeRow;

// The row `row_read` with what the row `from` of the tree of `skeleton_read` shows. That is its kind, its place in the
// tree, its name, its icons, its annotations and its warning. Each other field stays as it is
R2dSkeletonTreeRow r2d_skeleton_tree_row_made(const R2dSkeletonTreeRowCfg *args);
// 1 where a deform key takes an attachment of the type `type`
int r2d_skeleton_tree_row_deforms(const R2dSkeletonTreeRowCfg *args);
// The attachment that has the deform keys of the row `from`, REDDO2D_NONE for a row that takes no deform. The viewport
// shows an attachment of the skin `plain` or `active`, and a deform takes such a one alone
unsigned int r2d_skeleton_tree_row_shape(const R2dSkeletonTreeRowCfg *args);

struct R2dSkeletonTreeRowCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dWarnings *warnings_read;
    // a bit for each constraint that the skins on show have, EMBED_NULL for all of them
    const unsigned long long *constraints_read;
    const Reddo2dTreeRow *from;
    const R2dSkeletonTreeRow *row_read;
    // 1 where the row is under a skin, and 1 while Show all skin attachments is on
    int in_skin;
    int every_skin;
    // 1 where a `slot` shows the path of its folder
    int pathed;
    // the places of the skin `default` and of the active skin, REDDO2D_NONE for none
    unsigned int plain;
    unsigned int active;
    // the names that the start of a name leaves out, empty for none
    const char *hidden_skin;
    const char *hidden_skeleton;
    unsigned int type;
    // the files under Images and Audio
    const R2dSkeletonMediaShown *media_read;
};

typedef struct
{
    R2dSkeletonTreeRow (*made)(const R2dSkeletonTreeRowCfg *args);
    int (*deforms)(const R2dSkeletonTreeRowCfg *args);
    unsigned int (*shape)(const R2dSkeletonTreeRowCfg *args);
} R2dSkeletonTreeRowNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeRowNs, made, deforms, shape);
EMBED_TABLE_STORAGE R2dSkeletonTreeRowNs r2d_skeleton_tree_row EMBED_UNUSED = {
    .made = r2d_skeleton_tree_row_made,
    .deforms = r2d_skeleton_tree_row_deforms,
    .shape = r2d_skeleton_tree_row_shape,
};

#endif
