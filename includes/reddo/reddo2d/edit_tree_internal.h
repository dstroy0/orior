// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_internal.h: the new names of the things of a skeleton, which Rename and Duplicate of the tree share
// (edit_tree_names.c)
#ifndef REDDO2D_EDIT_TREE_INTERNAL_H
#define REDDO2D_EDIT_TREE_INTERNAL_H

#include "edit_internal.h"
#include "edit_tree.h"

// the bytes of ` path ` with the quotes of its name
#define TREE_PATH_BYTES (REDDO2D_CHAIN_BYTES + 16u)
// the changes of a line: one for each of its words, and one for a `path` after the last word
#define TREE_PARTS (REDDO2D_WORDS + 1u)

// How the text of a change goes: as it is, as a name, or as a name after a blank. A name with a blank takes quotes
#define TREE_PART_TEXT 0u
#define TREE_PART_NAME 1u
#define TREE_PART_ADDED 2u

// a change of a line: the bytes of the line that go, the text in their place, and how that text goes
typedef struct
{
    const char *from;
    const char *to;
    const char *put;
    unsigned int how;
} TreePart;

// The changes of the line on show in the order of the line. `own` is the kind of the thing that the
// statement or the key is about, 0 where that thing has no new name. `place` is the place of its record. `held` is 1
// for a key of `deform` or of `sequence` whose attachment has a new name. Last come the texts of a new chain and of a
// new `path`
typedef struct
{
    TreePart part[TREE_PARTS];
    unsigned int count;
    unsigned int own;
    unsigned int place;
    int held;
    char chain[REDDO2D_CHAIN_BYTES];
    char path[TREE_PATH_BYTES];
} TreeLine;

// The new names. First come the arguments of the edit and those of the shared text calls. Then come the new chains of
// the bones, the slots and the constraints. The new names of the other things follow, NULL for one that stays.
//
// `path` is the new name of an attachment under a placeholder, which its key `path` holds. `slot_named` is 1 for a
// `slot` with an attachment that takes a new name. `keeps` is 1 where each image stays. Then come the line on show, the
// byte of the text that `out` has, whether a change began, and whether each chain fits. Last is the piece of the run on
// show.
//
// `copies` is 1 while a copy of a block goes into that piece, as the lines of its source come before the piece. `own`
// is the arguments with the text of the lines on show.
//
// `moved` has the whole new chain of each bone and then of each `slot` that goes to the bone `parent` of the arguments,
// NULL for one that stays. `bone_put` writes the statement of such a bone, NULL where its values stay
typedef struct TreeNames
{
    const Reddo2dEditTreeCfg *args;
    Reddo2dEditCfg edit;
    char bone[REDDO2D_BONES][REDDO2D_CHAIN_BYTES];
    char slot[REDDO2D_SLOTS][REDDO2D_CHAIN_BYTES];
    char constraint[REDDO2D_CONSTRAINTS][REDDO2D_CHAIN_BYTES];
    const char *event[REDDO2D_EVENTS];
    const char *skin[REDDO2D_SKINS];
    const char *animation[REDDO2D_ANIMATIONS];
    const char *attachment[REDDO2D_ATTACHMENTS];
    const char *path[REDDO2D_ATTACHMENTS];
    unsigned char slot_named[REDDO2D_SLOTS];
    int keeps;
    TreeLine line;
    unsigned int put;
    int begun;
    int fits;
    Reddo2dSkeletonPiece piece;
    int copies;
    Reddo2dEditTreeCfg own;
    const char *moved[REDDO2D_BONES + REDDO2D_SLOTS];
    void (*bone_put)(struct TreeNames *names, StatementLine line, unsigned int bone);
} TreeNames;

// The piece `piece` of the run ended at the end of `out` and put after those of `args`. 1, or 0 with no room for it. An
// edit with no list of pieces takes none
int tree_piece_ended(const Reddo2dEditTreeCfg *args, Reddo2dSkeletonPiece *piece);

// The names of the edit `args` with no new one, on the temporary tier of its owner. NULL where the pool has no cell
TreeNames *tree_names_begun(const Reddo2dEditTreeCfg *args);
// 1 where the names `one` and `other` are the same
int tree_names_same(const char *one, const char *other);
// the bytes of the name `name`
size_t tree_names_length(const char *name);
// The place of the longest front of `name` that names a thing of a kind of `kinds`, a bit for each kind. `whole` is 1
// where the front can be the name itself. The length of the front goes into `length_out`. REDDO2D_NONE for none
unsigned int tree_names_front(const Reddo2dSkeleton *skeleton, const char *name, unsigned int kinds, int whole,
                              size_t *length_out);
// The name of the node `node` of the tree. That of a bone, a `slot` or a constraint is the part of its chain after the
// bone that it is under. NULL where the node is not in its table (edit_tree_offers.c). The next five are there too
const char *tree_names_own(const Reddo2dSkeleton *skeleton, unsigned int node);
// 1 where the attachment `one` is in the skin `default`
int tree_names_plain(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *one);
// 1 where the attachment `one` shows an image of the art, which its `path` names
int tree_names_imaged(const Reddo2dAttachment *one);
// 1 where the attachment `attachment` has a name of its own in its `path`
int tree_names_pathed(const Reddo2dSkeleton *skeleton, unsigned int attachment);
// the `slot` of the bone `bone` that has the name of the bone, REDDO2D_NONE for none
unsigned int tree_names_slot_same(const Reddo2dSkeleton *skeleton, unsigned int bone);
// an attachment of the `slot` `slot` that has the name of the `slot`, REDDO2D_NONE for none
unsigned int tree_names_attachment_same(const Reddo2dSkeleton *skeleton, unsigned int slot);
// `front`, a dot and `link` into `chain`, or `link` alone where `front` is NULL. 1, or 0 where it is too long
int tree_names_chain_put(const char *front, const char *link, char *chain);
// The changes of the line `line` of the number `number` into `names`. `animated` is 1 for a line of an animation
void tree_names_taken(TreeNames *names, StatementLine line, unsigned int number, int animated);
// the line `line` onto `out` with the changes of the line on show
void tree_names_line_put(const TreeNames *names, StatementLine line);
// The run opened at the byte `at` of the line `line`. The text since the last change goes onto `out`, and the change
// takes the text up to the byte `to`, where the line `next` starts
void tree_names_opened(TreeNames *names, unsigned int at, unsigned int line, unsigned int to, unsigned int next);
// The new name of the thing at `place`, a REDDO2D_SKELETON_PLACE, NULL where it stays
const char *tree_names_new(const TreeNames *names, unsigned int place);
// The name of the thing `at` of the kind `kind` after the edit. That is its new name, or its own name where it stays
const char *tree_names_after(const TreeNames *names, unsigned int kind, unsigned int at);
// the same for the attachment `at`
const char *tree_names_attachment_after(const TreeNames *names, unsigned int at);
// Whether the skeleton with the new names reads. No two things have one name, and each `slot`, bone and attachment
// finds its parent. With `copies` at 1, each new name is that of a copy, and its source stays. The tables then have
// room for the copies too. 0 too where the pool has no cell
int tree_names_read(const TreeNames *names, int copies);

// The chains of the bones, the slots and the constraints after the edit. `links` has a pointer for each of them to its
// new last part, NULL for one that stays. 1, or 0 where a chain is too long
int tree_names_chained(TreeNames *names, const char *const *links);
// The new names of `names` put into each statement that has an old one, as the pieces of one change. 1, or 0 where the
// names after it do not read, or where nothing changes
int tree_names_renamed(TreeNames *names);

// Lines of a text from `line` to `last`, from 1, that an edit needs. The bytes from `at` to before `end` of the text of
// the spans are those lines, each with its line end
typedef struct
{
    unsigned int line;
    unsigned int last;
    unsigned int at;
    unsigned int end;
} TreeSpan;

// the spans of an edit in the order of the text, with their count and their text
typedef struct
{
    TreeSpan *span;
    unsigned int count;
    char *text;
} TreeSpans;

// The spans that touch joined into one. The next call reads the lines of each span through `lines` of `args` into a
// temporary cell of the owner, which the caller gives back. 1, or 0 where a line does not read or the pool has no cell
// (edit_tree_spans.c)
void tree_spans_joined(TreeSpans *spans);
int tree_spans_read(const Reddo2dEditTreeCfg *args, TreeSpans *spans);

// A walk of the lines that new names change, with its context. `keyed` is 1 for a key whose lines the walk takes.
// `walked` does the lines of one span, and `animated` is 1 where the span starts inside of an animation. With `copies`,
// the walk takes the whole block of an animation with a new name, and each line of a key of `deform`
typedef struct
{
    TreeNames *names;
    void *context;
    int (*keyed)(const void *context, const Reddo2dKey *key);
    void (*walked)(void *context, TreeSpan span, int animated);
    int copies;
} TreeNamesWalk;

// The walk `walk` of the lines that the caller gives, or of the whole text where the caller gives that. 1, or 0 where a
// line does not read or the pool has no cell (edit_tree_spans.c)
int tree_names_walked(const TreeNamesWalk *walk);

#endif
