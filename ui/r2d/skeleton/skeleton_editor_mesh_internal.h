// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh_internal.h: what the files of Edit Mesh share. Those are the state of the edit mode, the map
// from the viewport to the image, and the change of the text (skeleton_editor_mesh_edit.c,
// skeleton_editor_mesh_tools.c)
#ifndef R2D_SKELETON_EDITOR_MESH_INTERNAL_H
#define R2D_SKELETON_EDITOR_MESH_INTERNAL_H
#include "skeleton_editor_internal.h"

#include "../../../includes/reddo/reddo2d/edit_mesh.h"

// What a drag of Edit Mesh does: nothing, the move of the selected vertices, or a new edge. It also moves a vertex of
// New, or a setting of Trace
#define SKELETON_MESH_DRAG_NONE 0u
#define SKELETON_MESH_DRAG_MOVE 1u
#define SKELETON_MESH_DRAG_EDGE 2u
#define SKELETON_MESH_DRAG_NEW 3u
#define SKELETON_MESH_DRAG_TRACE 4u

// The edit mode of a mesh. First come whether it is on, its tool and its options. Then comes the mesh as the text has
// it, with the place of each vertex in the frame and the bits of the selected vertices. `corners` is the mesh with a
// vertex in each corner of the image. It fixes the place of the whole image in the frame while the mode is on.
//
// The drag comes next: what it does, and whether it left the press and wrote to the text. Then come the place of the
// press in the frame and on the image, and the mesh at the press. The vertex that the drag holds follows. An edge ends
// at the place `end` of the frame, or at the vertex `target` where that is not REDDO2D_NONE. `grip` is the reach of the
// press on the image.
//
// New comes next: whether it is on, and the places on the image of the hull that it makes. Then comes 1 where the next
// bake of the file comes from a write of the edit mode. Trace ends the record: whether its settings show, the settings,
// and the setting that a drag holds, from 1
typedef struct
{
    int on;
    unsigned int tool;
    unsigned int options;
    Reddo2dEditMesh mesh;
    float places[2u * REDDO2D_EDIT_VERTICES];
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    Reddo2dEditMesh corners;
    unsigned int drag;
    int moved;
    int written;
    float press[2];
    float pressed[2];
    Reddo2dEditMesh begun;
    unsigned int vertex;
    float end[2];
    unsigned int target;
    float grip;
    int drawing;
    float drawn[2u * REDDO2D_EDIT_VERTICES];
    float drawn_places[2u * REDDO2D_EDIT_VERTICES];
    unsigned int drawn_count;
    int own;
    int tracing;
    Reddo2dEditTrace trace;
    unsigned int trace_held;
} SkeletonMeshEdit;

extern SkeletonMeshEdit g_skeleton_mesh;

// 1 where the viewport shows the whole image with no deformation: Deformed is off, or New is on
// (skeleton_editor_mesh_edit.c)
int skeleton_editor_mesh_flat(void);
// The place `x`, `y` of the frame on the image of `mesh` into `image_out`. The answer is the count of units of the
// image in a unit of the frame there, or 0 for a mesh with no area (skeleton_editor_mesh_edit.c)
float skeleton_editor_mesh_image_at(const Reddo2dEditMesh *mesh, float x, float y, float *image_out);
// the place `image` on the image in the frame into `place_out`, while the viewport shows the whole image
// (skeleton_editor_mesh_edit.c)
void skeleton_editor_mesh_placed(const float *image, float *place_out);
// The place `x`, `y` in the triangle of the places `one`, `two` and `three`, as the shares of the three corners into
// `share`. The answer is the double of the area of the triangle, and 0 gives no shares (skeleton_editor_mesh_edit.c)
float skeleton_editor_mesh_shares(const float *one, const float *two, const float *three, float x, float y,
                                  float *share);
// the sides of an image
#define SKELETON_MESH_SIDES 4u
// The sides of the image near a vertex of the drag, while Deformed is on. The answer holds the two ends of each in the
// frame, and their count goes into `count_out` (skeleton_editor_mesh_border.c)
const float *skeleton_editor_mesh_borders(unsigned int *count_out);
// The change `change` of the mesh whose statement is at the line `line` of the view `key`, put into its text. The rest
// is as for skeleton_editor_mesh_changed, and the pick stays. The new line of the statement, or 0 where the change
// refuses (skeleton_editor_mesh_edit.c)
unsigned int skeleton_editor_mesh_line_changed(const char *key, unsigned int line,
                                               int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                               unsigned int drag);
// The change `change` of the mesh written into the text of the view on show. `args` has the values that the change
// takes. The change works on `mesh_read` of `args`, or on the mesh of the text where that is NULL. `drag` is the step
// of undo of the write. The mesh of the edit mode is then the new mesh. 1, or 0 where the change refuses
// (skeleton_editor_mesh_edit.c)
int skeleton_editor_mesh_changed(int (*change)(const Reddo2dEditCfg *args), const Reddo2dEditCfg *args,
                                 unsigned int drag);
// the viewport shown again after the options or New changed what it shows (skeleton_editor_mesh_edit.c)
void skeleton_editor_mesh_reviewed(void);
// the settings of Trace turned on or off. They go on with a new hull. 1 where the text changed
// (skeleton_editor_mesh_trace.c)
int skeleton_editor_mesh_trace_turned(void);
// the drag and New ended with no change of the text (skeleton_editor_mesh_tools.c)
void skeleton_editor_mesh_tools_ended(void);

#endif
