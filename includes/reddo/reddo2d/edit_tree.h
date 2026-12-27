// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree.h: the edits of the selected nodes of the tree of Spine, any count of them and of any type. Each edit is
// one run of the text. Delete is in edit_tree_delete.c, Rename is in edit_tree_rename.c, and Duplicate is in
// edit_tree_duplicate.c. Set Parent is in edit_tree_parent.c. The options that some nodes have a use for are in
// edit_tree_offers.c, and the nodes of Find and replace are in edit_tree_find.c
#ifndef REDDO2D_EDIT_TREE_H
#define REDDO2D_EDIT_TREE_H

#include "edit.h"

typedef struct Reddo2dEditTreeCfg Reddo2dEditTreeCfg;

// The kinds of a node that no name of the table of names gives, after the kinds of skeleton.h. The rows of the tree
// have kinds of their own (tree.h). The index of an
// attachment is its place in the table of attachments. A placeholder is each attachment of one name in one `slot`, and
// its index is the place of one of them
#define REDDO2D_NODE_ATTACHMENT 7u
#define REDDO2D_NODE_PLACEHOLDER 8u
// The `path` of an attachment with an image, for Rename and for Find and replace alone. Its index is that of the
// attachment, and its name is the `path`
#define REDDO2D_NODE_PATH 9u

// The types of nodes that Find and replace looks at, and their count. The first nine stand in the order of the filters
// of the tree
#define REDDO2D_FIND_BONES 0u
#define REDDO2D_FIND_SLOTS 1u
#define REDDO2D_FIND_PLACEHOLDERS 2u
#define REDDO2D_FIND_REGION 3u
#define REDDO2D_FIND_MESH 4u
#define REDDO2D_FIND_BOUNDINGBOX 5u
#define REDDO2D_FIND_CLIPPING 6u
#define REDDO2D_FIND_PATH 7u
#define REDDO2D_FIND_POINT 8u
#define REDDO2D_FIND_CONSTRAINTS 9u
#define REDDO2D_FIND_EVENTS 10u
#define REDDO2D_FIND_SKINS 11u
#define REDDO2D_FIND_ANIMATIONS 12u
#define REDDO2D_FIND_TYPES 13u
#define REDDO2D_FIND_ALL ((1u << REDDO2D_FIND_TYPES) - 1u)

// The option of Delete of a skin that deletes the skin placeholders that no other skin fills. Without it, each of them
// stays as a statement `placeholder`
#define REDDO2D_DELETE_PLACEHOLDERS 1u

// The option of Delete of a placeholder that keeps the attachment of the skin `skin`, as Keep current attachment of
// Spine. Each other attachment of the placeholder goes. The caller then puts the one that stays into the skin
// `default` (edit.h, attachment_parented)
#define REDDO2D_DELETE_KEEP 256u

// The option of Rename that keeps the image of a region or a mesh of the skin `default`. Its `path` takes the old name
// where it has none. Without the option, the statement loses its `path`, and the new name gives the image
#define REDDO2D_RENAME_KEEP_PATH 2u

// The options of Duplicate besides REDDO2D_DUPLICATE_KEYS (edit.h), which copies the keys of the constraints and those
// of `deform` and `sequence` of the attachments. Constraints copies each constraint whose bones all take a copy. Bones
// copies the bones and the target of a constraint
#define REDDO2D_DUPLICATE_CONSTRAINTS 16u
#define REDDO2D_DUPLICATE_BONES 32u

// The options of Rename that rename what has the same name. With the first, the `slot` of a bone with the name of the
// bone takes the new name too. With the second, the attachment of a renamed `slot` with the name of the `slot` does
#define REDDO2D_RENAME_SLOT 64u
#define REDDO2D_RENAME_ATTACHMENT 128u

// What a delete takes away besides the nodes that it names, for the message of the editor
typedef struct
{
    unsigned int constraints;
    unsigned int linked_meshes;
    unsigned int attachment_keys;
} Reddo2dEditTreeGone;

// Delete of Spine for the `nodes` nodes at `nodes_read`, each a REDDO2D_SKELETON_PLACE. What names them goes too:
// - the bones, the slots and the attachments under a bone, and the attachments of a `slot`
// - a constraint whose target goes, and one whose last bone goes. Another constraint loses the bone from its `bones`
// - the linked meshes of a mesh
// - each key of what goes, and each `time` that has no key after that
// - the names in the skins, in the `slot` records and in the clips
// - the weights of a bone, which go to the other bones of each vertex. The deform keys follow the new weights
//
// The keys of the draw order keep the order of the slots that stay. An animation whose `start` is past its last key
// loses its `start`.
//
// The change goes onto `out` as one run of the `length` bytes at `text`. The first line goes into `places_out`, and
// then the line after the last, 0 for the end of the text. `pose_read` is the setup pose in the world, and `gone_out`
// can be EMBED_NULL. The pieces of the run go into `pieces_out`, EMBED_NULL for none, in the order
// of the text. With them a caller writes the lines that change alone. 1, or 0 where the nodes give no change, where
// they name the skin `default`, where `out` is full or where the pool of `owner` has no cell
//
// Where `lines` is not EMBED_NULL, it gives the lines that the records name, with `context`, and no text comes. The run
// then has the pieces alone, with no line between them, and `places_out` has no use
int reddo2d_edit_tree_deleted(const Reddo2dEditTreeCfg *args);
// Rename of Spine for the `nodes` nodes at `nodes_read`, each with its new name at `names_read`. The name of a bone, a
// `slot` or a constraint is the part of its chain after the bone that it is under. Each statement and each key that
// names one of the nodes takes the new name, and so does each chain under it. Two nodes can take each other's names.
//
// A placeholder takes its new name in each skin, and the attachments in the skins keep their images. An attachment of
// the skin `default` takes its name as a placeholder does. A region or a mesh of another skin has a name of its own as
// in Spine, and its `path` holds that name.
//
// A bone, a `slot` and a constraint do not take the word of a timeline, as a key of the parent would then name them.
//
// The change goes onto `out` and into `places_out` as that of Delete does. 1, or 0 where a name is empty, has a blank,
// a bracket, a comma or a quote, or is the name of another thing. 0 too where a thing gets another parent by its name,
// and where a node is the skin `default`. The last two are no change, and no room in `out` or in the pool of `owner`
//
// Where `lines` is not EMBED_NULL, it gives the lines that can have an old name, as for Delete
int reddo2d_edit_tree_renamed(const Reddo2dEditTreeCfg *args);
// Clean Up of Spine: each key that changes no pose deleted from the animations of `skeleton_read` with a bit in
// `animations_read` (dopesheet_clean.c). The change goes onto `out` and into `places_out` as that of Delete does, and
// the lines come as for Delete. 1, or 0 where each key stays. 0 too where `out` or the pool of `owner` is full
int reddo2d_edit_tree_cleaned(const Reddo2dEditTreeCfg *args);
// Whether Rename of the `nodes` nodes at `nodes_read` to the names at `names_read` can go, for each node alone. The
// answer goes into its byte of `fits_out`, 1 or 0. It is 0 where no statement takes the name, and where another thing
// has the name after the rename. 1, or 0 where the pool of `owner` has no cell
int reddo2d_edit_tree_judged(const Reddo2dEditTreeCfg *args);
// The nodes that Find and replace of Spine looks at, of the types of `types`, a bit for each REDDO2D_FIND_*. With
// `paths`, they are the paths of the attachments with an image. With `unused`, no key has the node, and an attachment
// is not in the setup pose. `skin` takes the nodes of one skin alone, REDDO2D_NONE for each.
//
// The nodes go into `nodes_out` as far as `room` goes. The answer is the count of all of them
unsigned int reddo2d_edit_tree_listed(const Reddo2dEditTreeCfg *args);
// Duplicate of Spine for the `nodes` nodes at `nodes_read`. A copy takes the name of its source and the first number
// from 2 that no thing has. The name of the copy of each node goes into its row of `names_out`. The row is empty for a
// node under another node that takes a copy.
//
// - A bone takes the bones, the slots and the attachments under it with it, and each of their keys.
// - The weights, the clips and the constraints of the copies use the new bones and the new slots. A constraint keeps
//   its bones where one of them takes no copy.
// - The new bones and constraints are in the skins of their sources.
// - An attachment takes its copy in its own skin, and a placeholder takes one in each skin. The images stay.
// - The new slots draw right over their sources, and in each key of the draw order too.
//
// With `folder_read`, the path of a folder with its last slash, a copy of a record in the folder takes no number. It
// stands in the folder `folder_made` under its own name (tree_folder.h).
//
// The change goes onto `out` and into `places_out` as that of Delete does. 1, or 0 where a node
// is a skin or a bone with no parent, or where a name is too long. 0 too where the new text does not read, and
// where `out` or the pool of `owner` is full. Where `lines` is not EMBED_NULL, it gives the lines that take copies, as
// for Delete
int reddo2d_edit_tree_duplicated(const Reddo2dEditTreeCfg *args);
// Set Parent of Spine for the bones and the slots of the `nodes` nodes at `nodes_read`, which go under the bone
// `parent`. A bone keeps its place in the world, as the pose `poses` gives it with no constraint. What stands under the
// chain of a node goes with it, and each statement that names one of them takes the new chain. A chain takes a number
// where another thing has it. The new chain of each node goes into its row of `names_out`. The row is empty for a node
// that stays, as it has this parent, or as it stands under another node of the edit.
//
// A bone stands after its parent in the text. `ordered` moves the statements of the nodes that stand before the new
// parent past it, and each child bone goes with its parent. `parented` is the edit after it, and each statement keeps
// its line there.
//
// Each change goes onto `out` and into `places_out` as that of Delete does, and `lines` gives the lines. 1, or 0 for no
// change. It is 0 too for a root, for a parent under a node, and where a chain is too long (edit_tree_parent.c)
int reddo2d_edit_tree_ordered(const Reddo2dEditTreeCfg *args);
int reddo2d_edit_tree_parented(const Reddo2dEditTreeCfg *args);
// Create of Spine with selected attachments, for the slots of the `nodes` nodes at `nodes_read`. They take the chains
// under a new bone of the bone `parent`. The statement of that bone comes with the edit after this one
// (reddo2d_edit_bone.named). The bone takes the last link of the `slot` `lead`, with a number where another thing has
// the chain. The new chain of each node goes into its row of `names_out`, and that of the bone into the row after them.
//
// The change goes onto `out` and into `places_out` as that of Delete does, and `lines` gives the lines. 1, or 0 where
// the bones are at their bound, a chain is too long, or `lead` is not among the nodes (edit_slots.c)
int reddo2d_edit_tree_boned(const Reddo2dEditTreeCfg *args);
// The name that Rename takes for the first node at `nodes_read`, as the tree shows it, or EMBED_NULL for no such node
const char *reddo2d_edit_tree_named(const Reddo2dEditTreeCfg *args);
// The options of Delete, Rename and Duplicate that the `nodes` nodes at `nodes_read` have a use for. An option that
// needs another one is an offer only while `options` has the other one. Delete of a placeholder offers to keep the
// attachment of the skin `skin`, where that skin has one and is not `default`. The answer is 0 where a node is not in
// its table
unsigned int reddo2d_edit_tree_offered(const Reddo2dEditTreeCfg *args);

struct Reddo2dEditTreeCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dPose *pose_read;
    Reddo2dPose *poses;
    unsigned int parent;
    unsigned int lead;
    const char *text;
    unsigned int length;
    int (*lines)(const Reddo2dSkeletonLinesCfg *args);
    const void *context;
    const unsigned int *nodes_read;
    const unsigned char *keys_read;
    const unsigned long long *animations_read;
    const char *const *names_read;
    char (*names_out)[REDDO2D_CHAIN_BYTES];
    unsigned int nodes;
    unsigned int options;
    VerbaLinea *out;
    unsigned int *places_out;
    PlatformArray *pieces_out;
    Reddo2dEditTreeGone *gone_out;
    unsigned char *fits_out;
    unsigned int types;
    int paths;
    int unused;
    unsigned int skin;
    unsigned int *nodes_out;
    unsigned int room;
    const char *folder_read;
    const char *folder_made;
    const CellOwner *owner;
};

typedef struct
{
    int (*deleted)(const Reddo2dEditTreeCfg *args);
    int (*cleaned)(const Reddo2dEditTreeCfg *args);
    int (*renamed)(const Reddo2dEditTreeCfg *args);
    int (*duplicated)(const Reddo2dEditTreeCfg *args);
    int (*ordered)(const Reddo2dEditTreeCfg *args);
    int (*parented)(const Reddo2dEditTreeCfg *args);
    int (*boned)(const Reddo2dEditTreeCfg *args);
    const char *(*named)(const Reddo2dEditTreeCfg *args);
    unsigned int (*offered)(const Reddo2dEditTreeCfg *args);
    int (*judged)(const Reddo2dEditTreeCfg *args);
    unsigned int (*listed)(const Reddo2dEditTreeCfg *args);
} Reddo2dEditTreeNs;
EMBED_TABLE_LAYOUT(Reddo2dEditTreeNs, deleted, cleaned, renamed, duplicated, ordered, parented, boned, named, offered,
                   judged, listed);
EMBED_TABLE_STORAGE Reddo2dEditTreeNs reddo2d_edit_tree EMBED_UNUSED = {
    .deleted = reddo2d_edit_tree_deleted,
    .cleaned = reddo2d_edit_tree_cleaned,
    .renamed = reddo2d_edit_tree_renamed,
    .duplicated = reddo2d_edit_tree_duplicated,
    .ordered = reddo2d_edit_tree_ordered,
    .parented = reddo2d_edit_tree_parented,
    .boned = reddo2d_edit_tree_boned,
    .named = reddo2d_edit_tree_named,
    .offered = reddo2d_edit_tree_offered,
    .judged = reddo2d_edit_tree_judged,
    .listed = reddo2d_edit_tree_listed,
};

#endif
