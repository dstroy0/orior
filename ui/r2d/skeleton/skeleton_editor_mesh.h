// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh.h: the calls of the skeleton editor (skeleton_editor.h) for meshes, paths, vertices and weights
#ifndef R2D_SKELETON_EDITOR_MESH_H
#define R2D_SKELETON_EDITOR_MESH_H
#include "skeleton_editor_tree.h"
#include "skeleton_shown.h"

// The answer on the pane of the image resize for the view `key`: Yes for `at` 1, and No for 0. Yes scales the texture
// coordinates of the mesh. Its statement takes the new size of the image with each answer, as one step of undo. The
// line of the statement from 1, or 0 where the pane does not show (skeleton_editor.c)
unsigned int r2d_skeleton_resize_answered(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*answered)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonResizeNs;
EMBED_TABLE_LAYOUT(R2dSkeletonResizeNs, answered);
EMBED_TABLE_STORAGE R2dSkeletonResizeNs r2d_skeleton_resize EMBED_UNUSED = {
    .answered = r2d_skeleton_resize_answered,
};

// Mesh of Spine for the picked attachment of the view `key`, in setup mode. A region of an image becomes a mesh, and a
// mesh becomes a region, as one step of undo. The line of the attachment from 1, or 0 where the text does not change
// (skeleton_editor.c)
unsigned int r2d_skeleton_mesh_turned(const R2dSkeletonEditorCfg *args);
// Edit Mesh of Spine turned on or off for the picked mesh. It goes on with the Modify tool and no selected vertex
// (skeleton_editor.c)
void r2d_skeleton_mesh_edited(const R2dSkeletonEditorCfg *args);
// The word `at` of Edit Mesh pressed, from R2D_SKELETON_MESH_MODIFY on. A tool becomes the tool, and an option turns.
// New begins a new hull, and closes it where it is on. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_picked(const R2dSkeletonEditorCfg *args);
// the next tool of Edit Mesh, as the right press of Spine gives it. New ends
void r2d_skeleton_mesh_switched(const R2dSkeletonEditorCfg *args);
// A press in Edit Mesh at `x`, `y` in the units of the pose, with `at` presses in a row. `adds` is 1 for Ctrl, and
// `keep` has REDDO2D_EDIT_ANGLE for Shift. The answer is a R2D_SKELETON_PATH_* value
unsigned int r2d_skeleton_mesh_pressed(const R2dSkeletonEditorCfg *args);
// the selected vertices of Edit Mesh deleted. 1 where the text changed
int r2d_skeleton_mesh_deleted(const R2dSkeletonEditorCfg *args);
// Reset of the properties of a mesh: its vertices go where their UVs lie on the image, with no weights and no deform
// keys. 1 where the text changed
int r2d_skeleton_mesh_reset(const R2dSkeletonEditorCfg *args);
// Freeze of the properties of a mesh: its rotation goes to 0 and its scale to 1, and its vertices stay. 1 where the
// text changed (skeleton_editor.c)
int r2d_skeleton_mesh_frozen(const R2dSkeletonEditorCfg *args);
// Wireframe of the picked mesh turned. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_wired(const R2dSkeletonEditorCfg *args);
// `New Linked Mesh` of Spine for the picked mesh or linked mesh of the view `key`, as one step of undo. The linked mesh
// is the selection. The line of its statement from 1, or 0 where the text does not change
// (skeleton_editor.c)
unsigned int r2d_skeleton_mesh_linked(const R2dSkeletonEditorCfg *args);
// Inherit timelines of the picked linked mesh turned. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_inherited(const R2dSkeletonEditorCfg *args);
// A press on the part `at` of the settings of Trace: a setting, or R2D_SKELETON_TRACE_REFRESH. A press on a setting
// begins its drag at the share `place`, from 0 to 1. 1 where the text changed (skeleton_editor.c)
int r2d_skeleton_mesh_traced(const R2dSkeletonEditorCfg *args);
// The setting of the drag moved to the share `place`, and the hull made again. 1 where the text changed
// (skeleton_editor.c)
int r2d_skeleton_mesh_valued(const R2dSkeletonEditorCfg *args);

typedef struct
{
    unsigned int (*turned)(const R2dSkeletonEditorCfg *args);
    void (*edited)(const R2dSkeletonEditorCfg *args);
    int (*picked)(const R2dSkeletonEditorCfg *args);
    void (*switched)(const R2dSkeletonEditorCfg *args);
    unsigned int (*pressed)(const R2dSkeletonEditorCfg *args);
    int (*deleted)(const R2dSkeletonEditorCfg *args);
    int (*reset)(const R2dSkeletonEditorCfg *args);
    int (*frozen)(const R2dSkeletonEditorCfg *args);
    int (*wired)(const R2dSkeletonEditorCfg *args);
    int (*traced)(const R2dSkeletonEditorCfg *args);
    int (*valued)(const R2dSkeletonEditorCfg *args);
    unsigned int (*linked)(const R2dSkeletonEditorCfg *args);
    int (*inherited)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonMeshNs;
EMBED_TABLE_LAYOUT(R2dSkeletonMeshNs, turned, edited, picked, switched, pressed, deleted, reset, frozen, wired, traced,
                   valued, linked, inherited);
EMBED_TABLE_STORAGE R2dSkeletonMeshNs r2d_skeleton_mesh EMBED_UNUSED = {
    .turned = r2d_skeleton_mesh_turned,
    .edited = r2d_skeleton_mesh_edited,
    .picked = r2d_skeleton_mesh_picked,
    .switched = r2d_skeleton_mesh_switched,
    .pressed = r2d_skeleton_mesh_pressed,
    .deleted = r2d_skeleton_mesh_deleted,
    .reset = r2d_skeleton_mesh_reset,
    .frozen = r2d_skeleton_mesh_frozen,
    .wired = r2d_skeleton_mesh_wired,
    .traced = r2d_skeleton_mesh_traced,
    .valued = r2d_skeleton_mesh_valued,
    .linked = r2d_skeleton_mesh_linked,
    .inherited = r2d_skeleton_mesh_inherited,
};

typedef struct
{
    unsigned long long (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*shaped)(const R2dSkeletonEditorCfg *args);
    int (*keyed)(const R2dSkeletonEditorCfg *args);
    int (*tooled)(const R2dSkeletonEditorCfg *args);
    int (*emptied)(const R2dSkeletonEditorCfg *args);
    unsigned long long (*imaged)(const R2dSkeletonEditorCfg *args);
    int (*alike)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonVerticesNs;
EMBED_TABLE_LAYOUT(R2dSkeletonVerticesNs, pressed, shaped, keyed, tooled, emptied, imaged, alike);
EMBED_TABLE_STORAGE R2dSkeletonVerticesNs r2d_skeleton_vertices EMBED_UNUSED = {
    .pressed = r2d_skeleton_vertices_pressed,
    .shaped = r2d_skeleton_vertices_shaped,
    .keyed = r2d_skeleton_vertices_keyed,
    .tooled = r2d_skeleton_vertices_tooled,
    .emptied = r2d_skeleton_vertices_emptied,
    .imaged = r2d_skeleton_vertices_imaged,
    .alike = r2d_skeleton_vertices_alike,
};

// The tools of Edit Path of Spine. New makes the path again from new knots. Create puts a knot on a curve, and Delete
// deletes a knot
#define R2D_SKELETON_PATH_NEW 0u
#define R2D_SKELETON_PATH_CREATE 1u
#define R2D_SKELETON_PATH_DELETE 2u
#define R2D_SKELETON_PATH_TOOLS 3u

// The answers of a press in Edit Path. The press takes no vertex and no curve, it selects a vertex, or it changes the
// text. A press that the tool refuses does nothing
#define R2D_SKELETON_PATH_PASSED 0u
#define R2D_SKELETON_PATH_PICKED 1u
#define R2D_SKELETON_PATH_EDITED 2u
#define R2D_SKELETON_PATH_REFUSED 3u

// Edit Path of Spine turned on or off. It goes on only in setup mode, with a path as the selection, and with the
// Create tool (skeleton_editor.c)
void r2d_skeleton_paths_turned(const R2dSkeletonEditorCfg *args);
// The tool `at` of R2D_SKELETON_PATH_* picked in the view `key`. New deletes each vertex of the path, and its first
// knot stays in the editor until the second
void r2d_skeleton_paths_picked(const R2dSkeletonEditorCfg *args);
// The tool of Edit Path changed from Create to Delete, or from Delete to Create, as the right press of Spine does. New
// goes to Create
void r2d_skeleton_paths_switched(const R2dSkeletonEditorCfg *args);
// A press in Edit Path at `x`, `y` in the units of the pose, with `at` presses in a row. The answer is a
// R2D_SKELETON_PATH_* value.
//
// A press on a vertex selects it, and with Ctrl in `adds` it goes into the selection or out of it. The Delete tool, or
// a double press, deletes the knot of the vertex. The Create tool puts a knot on a curve inside `grip` of the press,
// and begins its drag. The New tool puts a knot after the last, and a drag pulls its handles. A press of New on the
// first knot closes the path
unsigned int r2d_skeleton_paths_pressed(const R2dSkeletonEditorCfg *args);
// `New Bounding Box`, `New Clipping`, `New Path` or `New Point` of Spine for the picked bone or `slot` of the view
// `key`, as one step of undo. `at` is the type of the attachment, a REDDO2D_ATTACHMENT_* value. A new outline is the
// selection, and its edit turns on with the New tool. The line of its statement from 1, or 0 where the text does not
// change (skeleton_editor.c)
unsigned int r2d_skeleton_paths_made(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*turned)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    void (*switched)(const R2dSkeletonEditorCfg *args);
    unsigned int (*pressed)(const R2dSkeletonEditorCfg *args);
    unsigned int (*made)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonPathsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonPathsNs, turned, picked, switched, pressed, made);
EMBED_TABLE_STORAGE R2dSkeletonPathsNs r2d_skeleton_paths EMBED_UNUSED = {
    .turned = r2d_skeleton_paths_turned,
    .picked = r2d_skeleton_paths_picked,
    .switched = r2d_skeleton_paths_switched,
    .pressed = r2d_skeleton_paths_pressed,
    .made = r2d_skeleton_paths_made,
};

// the check `at` of Mesh Tools turned, and its slider `at` put at the share `place` of its way (skeleton_editor.c)
void r2d_skeleton_soft_checked(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_soft_slid(const R2dSkeletonEditorCfg *args);

typedef struct
{
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*slid)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonSoftNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSoftNs, checked, slid);
EMBED_TABLE_STORAGE R2dSkeletonSoftNs r2d_skeleton_soft EMBED_UNUSED = {
    .checked = r2d_skeleton_soft_checked,
    .slid = r2d_skeleton_soft_slid,
};

// The action `at` of R2D_SKELETON_WEIGHTS_* on the selection of the view `key`. Bind turns its mode, and Prune and Weld
// show their options. The answer of this call and of the others that answer an int is 1 where the text changed
int r2d_skeleton_weights_acted(const R2dSkeletonEditorCfg *args);
// The option `at` of the open options. For Weld it is one of REDDO2D_WELD_*, and a press on an attachment then gives
// the weights. For Prune, 0 prunes and 1 closes the options
int r2d_skeleton_weights_opted(const R2dSkeletonEditorCfg *args);
// The slider `at` put at the share `place`, from 0 to 1. Weight gives that weight to the selected bones on the selected
// vertices in the view `key`, and 1 where the text changed
int r2d_skeleton_weights_slid(const R2dSkeletonEditorCfg *args);
// The bone `at` of the list picked alone, or turned in the picks with `adds`, and its lock turned. With `flips`, the
// release of a press on a picked bone leaves that bone alone, or takes it out where it is alone
void r2d_skeleton_weights_picked(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_locked(const R2dSkeletonEditorCfg *args);
// the selected bones of the list moved to the place `handle` with the bone `at`
int r2d_skeleton_weights_ordered(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_scrolled(const R2dSkeletonEditorCfg *args);
// The press of Bind or Weld on the statement at the line `line` from 1, a bone or an attachment on show
int r2d_skeleton_weights_pressed(const R2dSkeletonEditorCfg *args);
// the mode `at` of the tool, one of R2D_SKELETON_WEIGHTS_DIRECT to _REPLACE, and the check at the bit `at` turned
void r2d_skeleton_weights_moded(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_checked(const R2dSkeletonEditorCfg *args);
// Alt down where `flips` is 1: 1 where the pane shows the opposite brush, or its own again
int r2d_skeleton_weights_flipped(const R2dSkeletonEditorCfg *args);
// each vertex with a weight on a selected bone of the list as the selection
void r2d_skeleton_weights_boned(const R2dSkeletonEditorCfg *args);
// A press of the tool at `x`, `y`, with `adds` for Ctrl and `flips` for the opposite brush. REDDO2D_EDIT_ANGLE in
// `keep` is Shift: the press takes an edge loop, and a move of Direct gives a smaller part of the weight. Then come a
// move of it to `x`, `y` in the view `key`, one of STAYS, WRITES and BOXES, and its release. The release answers 1
// where a stroke, a vertex or a bone of the list took the press
void r2d_skeleton_weights_begun(const R2dSkeletonEditorCfg *args);
unsigned int r2d_skeleton_weights_stroked(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_weights_clicked(const R2dSkeletonEditorCfg *args);
// while the tool is on: the selected vertices out of the selection, 1 where there was one, and each vertex into it
int r2d_skeleton_weights_emptied(const R2dSkeletonEditorCfg *args);
void r2d_skeleton_weights_all(const R2dSkeletonEditorCfg *args);
// The weights of the selected vertices copied, or the selected bones of the list where the tool has no vertex. With
// `every`, a list with no selected bone gives each bone. 1 where there is a copy.
//
// Then the paste into the view `key`: the copied weights on as many selected vertices, or the copied bones bound to the
// attachment. 0 where there is no paste, 2 where the text changed, else 1
int r2d_skeleton_weights_copied(const R2dSkeletonEditorCfg *args);
int r2d_skeleton_weights_pasted(const R2dSkeletonEditorCfg *args);

// the Weights pane and the Weights tool
typedef struct
{
    int (*acted)(const R2dSkeletonEditorCfg *args);
    int (*opted)(const R2dSkeletonEditorCfg *args);
    int (*slid)(const R2dSkeletonEditorCfg *args);
    void (*picked)(const R2dSkeletonEditorCfg *args);
    void (*locked)(const R2dSkeletonEditorCfg *args);
    int (*ordered)(const R2dSkeletonEditorCfg *args);
    void (*scrolled)(const R2dSkeletonEditorCfg *args);
    int (*pressed)(const R2dSkeletonEditorCfg *args);
    void (*moded)(const R2dSkeletonEditorCfg *args);
    void (*checked)(const R2dSkeletonEditorCfg *args);
    void (*begun)(const R2dSkeletonEditorCfg *args);
    unsigned int (*stroked)(const R2dSkeletonEditorCfg *args);
    int (*clicked)(const R2dSkeletonEditorCfg *args);
    int (*emptied)(const R2dSkeletonEditorCfg *args);
    void (*all)(const R2dSkeletonEditorCfg *args);
    int (*copied)(const R2dSkeletonEditorCfg *args);
    int (*pasted)(const R2dSkeletonEditorCfg *args);
    int (*flipped)(const R2dSkeletonEditorCfg *args);
    void (*boned)(const R2dSkeletonEditorCfg *args);
} R2dSkeletonWeightsNs;
EMBED_TABLE_LAYOUT(R2dSkeletonWeightsNs, acted, opted, slid, picked, locked, ordered, scrolled, pressed, moded, checked,
                   begun, stroked, clicked, emptied, all, copied, pasted, flipped, boned);
EMBED_TABLE_STORAGE R2dSkeletonWeightsNs r2d_skeleton_weights EMBED_UNUSED = {

    .acted = r2d_skeleton_weights_acted,
    .opted = r2d_skeleton_weights_opted,
    .slid = r2d_skeleton_weights_slid,
    .picked = r2d_skeleton_weights_picked,
    .locked = r2d_skeleton_weights_locked,
    .ordered = r2d_skeleton_weights_ordered,
    .scrolled = r2d_skeleton_weights_scrolled,
    .pressed = r2d_skeleton_weights_pressed,
    .moded = r2d_skeleton_weights_moded,
    .checked = r2d_skeleton_weights_checked,
    .begun = r2d_skeleton_weights_begun,
    .stroked = r2d_skeleton_weights_stroked,
    .clicked = r2d_skeleton_weights_clicked,
    .emptied = r2d_skeleton_weights_emptied,
    .all = r2d_skeleton_weights_all,
    .copied = r2d_skeleton_weights_copied,
    .pasted = r2d_skeleton_weights_pasted,
    .flipped = r2d_skeleton_weights_flipped,
    .boned = r2d_skeleton_weights_boned,
};

#endif
