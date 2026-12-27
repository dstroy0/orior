// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree.h: the tree of a skeleton as Spine's tree shows it, made from a skeleton that the read gives (skeleton.h).
//
// Each root bone comes first, in the order of the file. Under a bone come its slots, then its child bones.
//
// Under a `slot` come its attachments in the skin `default`. Its skin placeholders follow, as Spine shows them. First
// comes one for each `placeholder` statement of the `slot`. Then comes one for each other name that another skin gives
// an attachment of the `slot`. The attachment of the active skin stands under its placeholder.
//
// With `every_skin`, the attachment of each skin but `default` stands there, in the order of the file. `skins_read`
// then has a bit for each skin that shows, and the active skin always does. It is EMBED_NULL for each skin.
//
// Then come the groups Constraints, Draw Order, Skins, Events and Animations, each with its records under it, in the
// order of the file. Last come the groups Images and Audio with the files of their folders (media_files.h). The bones
// and the constraints of the active skin stand under it. A row of a record keeps the line of its statement. A group
// keeps the line of its first record, 0 where it has none. A placeholder keeps the line of its statement, or of its
// first attachment.
//
// The constraints, the skins, the events and the animations stand in the folders of their names (tree_folder.h). A
// folder stands at its first record with each of its records under it. The constraints keep the order in which they
// apply, and thus a folder shows once for each run of its constraints. A row of a folder has the line 0
#ifndef REDDO2D_TREE_H
#define REDDO2D_TREE_H
#include "media_files.h"
#include "skeleton.h"

// the kinds of a row of the tree
#define REDDO2D_TREE_BONE 0u
#define REDDO2D_TREE_SLOT 1u
#define REDDO2D_TREE_ATTACHMENT 2u
#define REDDO2D_TREE_GROUP 3u
#define REDDO2D_TREE_SKIN 4u
#define REDDO2D_TREE_CONSTRAINT 5u
#define REDDO2D_TREE_EVENT 6u
#define REDDO2D_TREE_ANIMATION 7u
#define REDDO2D_TREE_PLACEHOLDER 8u
// the active skin under a placeholder that it has no attachment for, with the place of the placeholder
#define REDDO2D_TREE_VACANT 9u
// a `slot` under Draw Order
#define REDDO2D_TREE_DRAWN 10u
// a file under Images, and a file under Audio, with its place in the list of its node
#define REDDO2D_TREE_IMAGE 11u
#define REDDO2D_TREE_SOUND 12u
// a folder of slots, of constraints, skins, events or animations, with the place of its first record
#define REDDO2D_TREE_FOLDER 13u
#define REDDO2D_TREE_KINDS 14u

// The places of the groups. Each of the first four is the kind of its records less REDDO2D_TREE_SKIN. Draw Order
// stands after Constraints, and has a row for each `slot`, that in front first
#define REDDO2D_TREE_SKINS 0u
#define REDDO2D_TREE_CONSTRAINTS 1u
#define REDDO2D_TREE_EVENTS 2u
#define REDDO2D_TREE_ANIMATIONS 3u
#define REDDO2D_TREE_DRAW_ORDER 4u
#define REDDO2D_TREE_IMAGES 5u
#define REDDO2D_TREE_AUDIO 6u
#define REDDO2D_TREE_GROUPS 7u

typedef struct Reddo2dTreeCfg Reddo2dTreeCfg;

// A row of the tree: its kind, the place of its record in the table of its kind, its depth from 0, and its line. A
// group holds its place among the groups, and a placeholder holds the place of its first attachment.
//
// A folder has the kind of its records too, and the bytes of their names that are its path, with the last slash. Both
// are 0 for each other row
typedef struct
{
    unsigned int kind;
    unsigned int place;
    unsigned int depth;
    unsigned int line;
    unsigned int records;
    unsigned int path;
} Reddo2dTreeRow;

// the most rows of the tree of `skeleton_read` with the active skin `active` and the opened skins `opened`, the room
// that `rows_out` takes
unsigned int reddo2d_tree_counted(const Reddo2dTreeCfg *args);
// The rows of the tree of `skeleton_read` into `rows_out`, at most `room` of them. The answer is the count of rows. A
// depth past `deepest` is `deepest`. The active skin is the skin at the place `active` less 1, and 0 gives none. Each
// bit of `opened` opens the skin at its place, as a press on an open node of Spine does. An open skin shows its bones
// and its constraints.
//
// A bone whose bit in `bones_shown` is 0 shows no row, nor do the bones under it. A constraint whose bit in
// `constraints_shown` is 0 shows no row in the group Constraints. An EMBED_NULL for either shows each record. The rows
// under a skin stay.
//
// `order_read` has the `slot` at each place of the draw order, 0 for the back, and lays the rows of Draw Order. A
// EMBED_NULL gives the order of the file. Its folders are of the kind REDDO2D_TREE_DRAWN, and a folder shows once for
// each run of its slots. With `slot_folders` at 1 the slots under a bone stand in their folders too, of the kind
// REDDO2D_TREE_SLOT. A folder then shows under each bone that has a `slot` in it.
//
//
//
// `images_read` and `audio_read` are the files under Images and under Audio, EMBED_NULL for none. The name of a row of
// a file comes from them too
unsigned int reddo2d_tree_rows(const Reddo2dTreeCfg *args);
// The name that the row `row` shows. A bone and a `slot` show the last link of their chain. A group shows its title
// as Spine names it. Each other record shows its name with its folders. The path of a folder is the first `path` bytes
// of the answer
const char *reddo2d_tree_name(const Reddo2dTreeCfg *args);
// The kind of the row `row` as a word: bone, slot, attachment, group, skin, constraint, event, animation, placeholder,
// image, audio or folder
const char *reddo2d_tree_kind(const Reddo2dTreeCfg *args);

struct Reddo2dTreeCfg
{
    const Reddo2dSkeleton *skeleton_read;
    Reddo2dTreeRow *rows_out;
    unsigned int room;
    unsigned int deepest;
    const Reddo2dTreeRow *row;
    unsigned int active;
    unsigned long long opened;
    const unsigned long long *bones_shown;
    const unsigned long long *constraints_shown;
    unsigned int every_skin;
    const unsigned long long *skins_read;
    const Reddo2dMediaFiles *images_read;
    const Reddo2dMediaFiles *audio_read;
    const unsigned int *order_read;
    unsigned int slot_folders;
};

_Static_assert(REDDO2D_SKINS <= 64u, "a word holds a bit for each skin that the tree opens");

typedef struct
{
    unsigned int (*counted)(const Reddo2dTreeCfg *args);
    unsigned int (*rows)(const Reddo2dTreeCfg *args);
    const char *(*name)(const Reddo2dTreeCfg *args);
    const char *(*kind)(const Reddo2dTreeCfg *args);
} Reddo2dTreeNs;
EMBED_TABLE_LAYOUT(Reddo2dTreeNs, counted, rows, name, kind);
EMBED_TABLE_STORAGE Reddo2dTreeNs reddo2d_tree EMBED_UNUSED = {
    .counted = reddo2d_tree_counted,
    .rows = reddo2d_tree_rows,
    .name = reddo2d_tree_name,
    .kind = reddo2d_tree_kind,
};

#endif
