// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_internal.h: the state of the skeleton editor, which its three files share. The reads of the store are
// in skeleton_editor.c, the drag is in skeleton_editor_drag.c, and the read of the text and the tree are in
// skeleton_editor_tree.c
#ifndef CLI_SKELETON_EDITOR_INTERNAL_H
#define CLI_SKELETON_EDITOR_INTERNAL_H
#include "skeleton_editor.h"

// The editor on show. It holds the key of the view on show, and the whole path of its file. The path names its sheet
// in the store of the servers. It holds the head of the sheet that it last read, with puts of 0 where it read none.
// Then it holds the count of every put at that read.
//
// Then come the frame of the setup pose and its bones, and the tool and the axes that the main toolbar picks. Last come
// the rows of the tree and their count
typedef struct
{
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    CliSheetHead head;
    unsigned long long count;
    CliSheetFrame frame;
    Reddo2dBakeBone bones[REDDO2D_BONES];
    unsigned int tool;
    unsigned int axes;
    CliSkeletonTreeRow tree[CLI_SKELETON_EDITOR_TREE_ROWS];
    unsigned int rows;
} SkeletonEditor;

extern SkeletonEditor g_skeleton_editor;

// A read of the text of a view: `length` bytes of `text`, and the use of the skeleton that it holds, with its context
typedef struct
{
    const char *text;
    unsigned long long length;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    void *context;
} SkeletonEditorRead;

// The skeleton of the text read into tables of a temporary cell, given to the use, and given back. 1 where the text
// reads, else 0 (skeleton_editor_tree.c)
int skeleton_editor_read(const SkeletonEditorRead *args);
// the rows of the tree read again from the text of the view on show (skeleton_editor_tree.c)
void skeleton_editor_tree_read(void);

#endif
