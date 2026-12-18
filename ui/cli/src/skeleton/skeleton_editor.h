// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor.h: the skeleton editor of reddo2d, the model of the view over the text of a .skeleton. Its views and
// its tools are those of Spine. The tab stays a view of the text, and each edit of the editor writes that text.
//
// A tab opens as a skeleton under the key of its view, and the editor shows the tab on display. The servers bake the
// sheet of each text once, and keep it in their store (sheets.h). The editor owns no cell of the sheet. It reads the
// setup pose, its frame and its bones from the store by the puts of the head that it last read.
//
// The viewport shows the frame of the setup pose and its bones. A place of the viewport is in the units of the pose,
// from the top left of the frame. One unit is a pixel of the frame.
//
// The main toolbar picks the tool, Rotate, Translate, Scale or Shear, and the axes, Local, Parent or World. A press on
// a bone selects it. A drag of the bone moves it by the tool in the axes, and the statement of the bone takes its new
// values. The writes of one drag undo as one step (skeleton_editor.c, skeleton_editor_drag.c).
//
// The tree shows the bones as a hierarchy, with their slots and attachments, then the skins, the constraints, the
// events and the animations (reddo2d/tree.h). Each new sheet reads the text of the view again for the tree. A text
// that does not read keeps the tree of the last text that did (skeleton_editor_tree.c)
#ifndef CLI_SKELETON_EDITOR_H
#define CLI_SKELETON_EDITOR_H
#include "../../../../includes/reddo2d/tree.h"
#include "../preview/preview.h"
#include "../servers/sheets.h"

typedef struct CliSkeletonEditorCfg CliSkeletonEditorCfg;

// the tabs open as a skeleton at most
#define CLI_SKELETON_EDITOR_TABS 16u
// The rows of the tree at most: its groups, and the most records of each kind that a skeleton holds. Then the deepest
// depth that a row shows
#define CLI_SKELETON_EDITOR_TREE_ROWS                                                                                  \
    (REDDO2D_TREE_GROUPS + REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_ATTACHMENTS + REDDO2D_SKINS + REDDO2D_CONSTRAINTS + \
     REDDO2D_EVENTS + REDDO2D_ANIMATIONS)
#define CLI_SKELETON_EDITOR_TREE_DEEPEST 16u

// A row of the tree: its kind, one of REDDO2D_TREE_*, its depth from 0, and the line of its statement from 1. A group
// with no records has the line 0. Last comes the name that the row shows
typedef struct
{
    unsigned int kind;
    unsigned int depth;
    unsigned int line;
    char name[REDDO2D_CHAIN_BYTES];
} CliSkeletonTreeRow;

// What the editor shows: the key of the view on show, the head of the sheet, the frame of the setup pose, and its
// bones. Then the tool and the axes of the main toolbar. Last, the rows of the tree and their count. The head has puts
// of 0 before the first bake of the text
typedef struct
{
    const char *key;
    const CliSheetHead *head;
    const CliSheetFrame *frame;
    const Reddo2dBakeBone *bones;
    unsigned int tool;
    unsigned int axes;
    const CliSkeletonTreeRow *tree;
    unsigned int rows;
} CliSkeletonEditorShown;

// The tab under the view `key` opened as a skeleton. 1, or 0 where CLI_SKELETON_EDITOR_TABS tabs are open as one
int cli_skeleton_editor_opened(const CliSkeletonEditorCfg *args);
// the tab under the view `key` back to its text
void cli_skeleton_editor_closed(const CliSkeletonEditorCfg *args);
// whether the tab under the view `key` is open as a skeleton
int cli_skeleton_editor_is_open(const CliSkeletonEditorCfg *args);
// The editor set to the view `key` of the file at `path` from the top of the tree `root`. A new file forgets the head
// and the drag of the last one
void cli_skeleton_editor_shown(const CliSkeletonEditorCfg *args);
// The step: a new sheet of the file reads its head, the frame of its setup pose and its bones. 1 where they changed
int cli_skeleton_editor_step(const CliSkeletonEditorCfg *args);
// what the viewport shows, into `shown_out`
void cli_skeleton_editor_view(const CliSkeletonEditorCfg *args);
// the tool `tool` and the axes `axes` picked
void cli_skeleton_editor_picked(const CliSkeletonEditorCfg *args);
// The line of the statement of the bone nearest the place `x`, `y`, from 1. 0 where no bone is inside `grip` units of
// the place
unsigned long long cli_skeleton_editor_press(const CliSkeletonEditorCfg *args);
// The drag of the bone whose statement is at `line`, from 0, begun at the place `x`, `y`. The drag reads the text of
// the view, and poses its setup as the bake does. 1, or 0 where the text does not read or no bone has its statement
// at `line`
int cli_skeleton_editor_grabbed(const CliSkeletonEditorCfg *args);
// The bone of the drag moved to the place `x`, `y`, with `grip` units the reach of a press. Its statement takes its
// new values as one replace. The first replace of a drag begins a step of undo, and each later one joins it. 1 where
// the text changed
int cli_skeleton_editor_dragged(const CliSkeletonEditorCfg *args);
// the drag ended
void cli_skeleton_editor_released(const CliSkeletonEditorCfg *args);
// The `width` pixels of the row `y` of the page `page` of the sheet from the pixel `x`, copied into `out`. 1, or 0
// where the store holds no such page, or the row passes the page
int cli_skeleton_editor_row(const CliPreviewImageCfg *args);

struct CliSkeletonEditorCfg
{
    const char *key;
    const char *root;
    const char *path;
    unsigned long long line;
    float x;
    float y;
    float grip;
    unsigned int tool;
    unsigned int axes;
    CliSkeletonEditorShown *shown_out;
};

typedef struct
{
    int (*opened)(const CliSkeletonEditorCfg *args);
    void (*closed)(const CliSkeletonEditorCfg *args);
    int (*is_open)(const CliSkeletonEditorCfg *args);
    void (*shown)(const CliSkeletonEditorCfg *args);
    int (*step)(const CliSkeletonEditorCfg *args);
    void (*view)(const CliSkeletonEditorCfg *args);
    void (*picked)(const CliSkeletonEditorCfg *args);
    unsigned long long (*press)(const CliSkeletonEditorCfg *args);
    int (*grabbed)(const CliSkeletonEditorCfg *args);
    int (*dragged)(const CliSkeletonEditorCfg *args);
    void (*released)(const CliSkeletonEditorCfg *args);
    int (*row)(const CliPreviewImageCfg *args);
} CliSkeletonEditorNs;
EMBED_TABLE_LAYOUT(CliSkeletonEditorNs, opened, closed, is_open, shown, step, view, picked, press, grabbed, dragged,
                   released, row);
EMBED_TABLE_STORAGE CliSkeletonEditorNs cli_skeleton_editor EMBED_UNUSED = {
    .opened = cli_skeleton_editor_opened,
    .closed = cli_skeleton_editor_closed,
    .is_open = cli_skeleton_editor_is_open,
    .shown = cli_skeleton_editor_shown,
    .step = cli_skeleton_editor_step,
    .view = cli_skeleton_editor_view,
    .picked = cli_skeleton_editor_picked,
    .press = cli_skeleton_editor_press,
    .grabbed = cli_skeleton_editor_grabbed,
    .dragged = cli_skeleton_editor_dragged,
    .released = cli_skeleton_editor_released,
    .row = cli_skeleton_editor_row,
};

#endif
