// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_internal.h: the state of the skeleton editor, which its six files share. The reads of the store are
// in skeleton_editor.c, the drag is in skeleton_editor_drag.c, and the read of the text and the tree are in
// skeleton_editor_tree.c. The mode and the play are in skeleton_editor_play.c, and the Dopesheet is in
// skeleton_editor_sheet.c. The edits of its keys are in skeleton_editor_keys.c
#ifndef CLI_SKELETON_EDITOR_INTERNAL_H
#define CLI_SKELETON_EDITOR_INTERNAL_H
#include "skeleton_editor.h"

// The editor on show. It holds the key of the view on show, and the whole path of its file. The path names its sheet
// in the store of the servers. It holds the head of the sheet that it last read, with puts of 0 where it read none.
// Then it holds the count of every put at that read.
//
// Then come the frame on show and its bones, and the tool and the axes that the main toolbar picks. Then come the rows
// of the tree and their count.
//
// Last come the mode, the active animation, the frame on show from its first frame, the way of the play, and the loop.
// The time of the next frame of the play follows.
//
// The Dopesheet ends the record: its rows and their count, and its keys and their count. Then come the whole names of
// the expanded records and their count. The first row on show follows, then the serial of the text at
// the last read of the rows.
//
// The selection ends the record: the lines of the statements of its keys, sorted, and their count. Then the
// selection at the start of a box and its count. Then the row of the last press on a key or a name. Last come
// whether a box holds, and its corners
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
    unsigned int mode;
    CliSheetSpan span;
    unsigned int at;
    int playing;
    int loop;
    unsigned long long due_ms;
    CliSkeletonSheetRow sheet[CLI_SKELETON_EDITOR_SHEET_ROWS];
    unsigned int sheet_rows;
    CliSkeletonSheetKey keys[CLI_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int key_count;
    char expanded[CLI_SKELETON_EDITOR_EXPANDED][REDDO2D_CHAIN_BYTES];
    unsigned int expansions;
    unsigned int sheet_first;
    unsigned long long serial;
    unsigned int selection[CLI_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int selections;
    unsigned int base[CLI_SKELETON_EDITOR_SHEET_KEYS];
    unsigned int bases;
    unsigned int anchor;
    int boxing;
    float box[4];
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
// The frame on show and its bones read from the store. In animate mode it is the frame of the active animation, and
// else the frame of the setup pose. None where the sheet has no such frame (skeleton_editor.c)
void skeleton_editor_frame_read(void);
// The active animation found again by its name in a new sheet, at the same frame where it has one. None where the
// sheet has no animation of the name (skeleton_editor_play.c)
void skeleton_editor_span_found(void);
// The play moved on by the frames that are due at the time `now_ms`. 1 where the frame on show changed
// (skeleton_editor_play.c)
int skeleton_editor_advanced(unsigned long long now_ms);
// The rows of the Dopesheet of the active animation read again from the text of the view on show. None where no
// animation is active (skeleton_editor_sheet.c)
void skeleton_editor_sheet_read(void);
// The rows of the Dopesheet read again where the text of the view on show changed since their last read. 1 where this
// call read them again (skeleton_editor_sheet.c)
int skeleton_editor_sheet_followed(void);
// the place in the animations of `skeleton` of the active animation, REDDO2D_NONE where the text has none of its name
// (skeleton_editor_sheet.c)
unsigned int skeleton_editor_animation_found(const Reddo2dSkeleton *skeleton);
// 1 where the selection holds the key whose statement is at `line` from 1, else 0 (skeleton_editor_keys.c)
int skeleton_editor_key_selected(unsigned int line);
// the drag of the keys and the box of the Dopesheet ended (skeleton_editor_keys.c)
void skeleton_editor_keys_released(void);

#endif
