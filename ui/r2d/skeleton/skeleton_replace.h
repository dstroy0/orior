// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_replace.h: the matches of Find and replace in a skeleton, their new names, and the run of the replace. The
// calls hold no state (skeleton_replace.c)
#ifndef R2D_SKELETON_REPLACE_H
#define R2D_SKELETON_REPLACE_H
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_key_put.h"
#include "skeleton_run.h"

// The options of Find and replace, each the place of its bit, and their count. In order they are `Match case`,
// `First occurence`, `Regular expression`, `Unused`, `Missing images` and `Show folders`. With the last one off, a find
// looks at the name of a record after its folders, and the folders stay
#define R2D_SKELETON_REPLACE_CASE 0u
#define R2D_SKELETON_REPLACE_FIRST 1u
#define R2D_SKELETON_REPLACE_REGEX 2u
#define R2D_SKELETON_REPLACE_UNUSED 3u
#define R2D_SKELETON_REPLACE_MISSING 4u
#define R2D_SKELETON_REPLACE_FOLDERS 5u
#define R2D_SKELETON_REPLACE_OPTIONS 6u
// its scopes, and their count: Entire project, Tree selection and Current skin
#define R2D_SKELETON_REPLACE_PROJECT 0u
#define R2D_SKELETON_REPLACE_SELECTION 1u
#define R2D_SKELETON_REPLACE_SKIN 2u
#define R2D_SKELETON_REPLACE_SCOPES 3u
// the matches that the pane has room for
#define R2D_SKELETON_REPLACE_ROWS 14u
// the nodes of a list at most: an attachment of a skin comes with its placeholder
#define R2D_SKELETON_REPLACE_NODES                                                                                     \
    (REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS + REDDO2D_EVENTS + REDDO2D_SKINS + REDDO2D_ANIMATIONS +       \
     (2u * REDDO2D_ATTACHMENTS))
// the words of a bit for each of them
#define R2D_SKELETON_REPLACE_WORDS ((R2D_SKELETON_REPLACE_NODES + 63u) / 64u)

// A match of Find and replace: its name, and the name after the replace. Then come whether its check is on, whether the
// replace changes the name, and whether the new name can go
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    char made[REDDO2D_CHAIN_BYTES];
    int on;
    int changes;
    int fits;
} R2dSkeletonReplaceRow;

// What the pane of Find and replace asks for: its two texts, the bits of its options and its scope. Then come whether
// it looks at the paths of the images, and the bits of its types (edit_tree.h)
typedef struct
{
    char find[R2D_SKELETON_FIELD_LONG];
    char with[R2D_SKELETON_FIELD_LONG];
    unsigned int options;
    unsigned int scope;
    int paths;
    unsigned int types;
} R2dSkeletonReplaceSettings;

// What a find gives. First comes 1 where the pattern does not read. Then come the node of each match with their count,
// and the count of those with a check. Last come the first match on show, and the matches on show with their count
typedef struct
{
    int wrong;
    unsigned int node[R2D_SKELETON_REPLACE_NODES];
    unsigned int count;
    unsigned int checked;
    unsigned int first;
    R2dSkeletonReplaceRow row[R2D_SKELETON_REPLACE_ROWS];
    unsigned int rows;
} R2dSkeletonReplaceMatches;

// A find, and with `puts` at 1 its replace. `off` has a bit for each match with no check, and `missing` one for each
// attachment whose image the art does not have. `refused` is 1 where the last replace did not go. `nodes` has the
// `count` nodes of the selection, sorted, and `skin` is the active skin, REDDO2D_NONE for none
typedef struct
{
    R2dSkeletonRun run;
    const R2dSkeletonReplaceSettings *settings;
    const unsigned long long *off;
    const unsigned long long *missing;
    int refused;
    int puts;
    const unsigned int *nodes;
    unsigned int count;
    unsigned int skin;
    R2dSkeletonReplaceMatches *matches;
} R2dSkeletonReplaceRead;

// 1 where the match `match` has its check on in `off`
int r2d_skeleton_replace_on(const unsigned long long *off, unsigned int match);
// The matches of a R2dSkeletonReplaceRead in `skeleton`, and the run of its replace, for skeleton_run.h
void r2d_skeleton_replace_read(const Reddo2dSkeleton *skeleton, void *context);
// The nodes of `matches` with a check into `nodes_out`, with their count as the answer. The path of an attachment is
// the node of the attachment
unsigned int r2d_skeleton_replace_nodes(const R2dSkeletonReplaceMatches *matches, const unsigned long long *off,
                                        unsigned int *nodes_out);

#endif
