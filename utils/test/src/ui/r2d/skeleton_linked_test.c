// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_linked_test.c: New Linked Mesh and Inherit timelines of the skeleton editor, and the vertices that a mesh
// and its linked meshes share
#include "skeleton_mesh_check.h"

// a mesh with a linked mesh before it, where the slot shows the mesh
static const char s_linked[] = CHECK_HEAD "attachment root.body.m2 linkedmesh parent m path face\n"
                                          "attachment root.body.m mesh path face hull 4\nuvs 0 0 1 0 1 1 0 1\n"
                                          "triangles 0 1 2 0 2 3\nvertices -2 -2 4 -2 4 2 -2 2\nend\n" CHECK_TAIL;

// the row of the attachment `name`, or REDDO2D_NONE
static unsigned int row_of(const char *name)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_shown.rows; at += 1u)
    {
        const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_shown.tree[at].name, .other = name,
                                    .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
        found = (same && (s_shown.tree[at].kind == REDDO2D_TREE_ATTACHMENT)) ? at : found;
    }
    return found;
}

// The linked mesh of the check. Its image stands from 6, 6 to 12, 10 of the frame, as that of the mesh does
static void linked_checked(const char *key)
{
    text_put(key, s_mesh);
    baked_again(key);
    cli_check(mesh_row_pressed(key) && (s_shown.wire_count == 1u) && (s_shown.wires[0].shared == 0u),
              "a mesh with no linked mesh has its vertices alone");
    const unsigned int line = EMBED_CALL(r2d_skeleton_mesh.linked, R2dSkeletonEditorCfg, .key = key);
    cli_check((line != 0u) && cursor_put(key, line) &&
                  view_holds(key, "\nattachment root.body.m2 linkedmesh parent m path face\n") &&
                  view_holds(key, "slot root.body attachment m2\n"),
              "New Linked Mesh gives the slot a linked mesh with the image of the mesh");
    baked_again(key);
    cli_check((s_shown.mesh_offered == R2D_SKELETON_MESH_LINKED) &&
                  (s_shown.properties == R2D_SKELETON_PROPERTIES_MESH) && (s_shown.shape_slot == 0u),
              "the new linked mesh is the pick, with its words in the Inspector");
    const unsigned int row = row_of("m2");
    cli_check(row_pressed(key, "m2") && (row != REDDO2D_NONE) && (s_shown.tree[row].mesh == R2D_SKELETON_MESH_LINKED) &&
                  (s_shown.tree[row].line == line) && (s_shown.mesh_offered == R2D_SKELETON_MESH_LINKED) &&
                  (s_shown.mesh_inherits == 1u),
              "the linked mesh has a row, and Inherit timelines is on");
    EMBED_CALL(r2d_skeleton_vertices.shaped, R2dSkeletonEditorCfg, .key = key, .line = line);
    stepped(key);
    cli_check((s_shown.shape_slot == 0u) && (s_shown.shape_type == REDDO2D_ATTACHMENT_MESH) &&
                  (s_shown.wire_count == 1u) && (s_shown.wires[0].shared == 1u) && (s_shown.wires[0].vertices == 4u) &&
                  (s_shown.wires[0].triangles == 2u),
              "the selected linked mesh has the vertices and the edges of its parent");
    cli_check((EMBED_CALL(r2d_skeleton_vertices.pressed, R2dSkeletonEditorCfg, .key = key, .x = 12.0f, .y = 10.0f,
                          .grip = 0.5f) != 0ULL) &&
                  mesh_moved(key, 13.0f, 11.0f) && view_holds(key, "\nvertices -2 -2 4 -2 5 3 -2 2\n") &&
                  view_holds(key, "\nattachment root.body.m2 linkedmesh parent m path face\n"),
              "a drag of a vertex of the linked mesh moves the vertex of its parent");
    Position cursor = {0ULL, 0ULL};
    cli_check(EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = key, .cursor = &cursor) &&
                  ((cursor.line + 1ULL) == (unsigned long long)s_shown.tree[row_of("m2")].line),
              "the linked mesh stays the pick");
    mesh_let_go(key);
    const int other = EMBED_CALL(r2d_skeleton_visible.turned, R2dSkeletonEditorCfg, .key = key, .at = row_of("m"));
    stepped(key);
    cli_check(other && view_holds(key, "slot root.body attachment m\n") && (s_shown.shape_slot == REDDO2D_NONE) &&
                  (s_shown.mesh_offered == R2D_SKELETON_MESH_LINKED),
              "a picked linked mesh that its slot hides is not the selection of the viewport");
    const int back = EMBED_CALL(r2d_skeleton_visible.turned, R2dSkeletonEditorCfg, .key = key, .at = row_of("m2"));
    stepped(key);
    cli_check(back && view_holds(key, "slot root.body attachment m2\n") && (s_shown.shape_slot == 0u),
              "the linked mesh is the selection again where its slot shows it");
    mesh_let_go(key);
    (void)EMBED_CALL(r2d_skeleton_vertices.emptied, R2dSkeletonEditorCfg, .key = key);
    baked_again(key);
    cli_check(row_pressed(key, "m2") && EMBED_CALL(r2d_skeleton_mesh.inherited, R2dSkeletonEditorCfg, .key = key) &&
                  view_holds(key, "linkedmesh parent m path face timelines false\n"),
              "Inherit timelines goes off in the statement");
    baked_again(key);
    cli_check((s_shown.mesh_inherits == 0u) &&
                  EMBED_CALL(r2d_skeleton_mesh.inherited, R2dSkeletonEditorCfg, .key = key) &&
                  !view_holds(key, "timelines false"),
              "Inherit timelines goes on again");
    baked_again(key);
    cli_check((EMBED_CALL(r2d_skeleton_mesh.turned, R2dSkeletonEditorCfg, .key = key) == 0u) &&
                  !EMBED_CALL(r2d_skeleton_mesh.wired, R2dSkeletonEditorCfg, .key = key),
              "a linked mesh does not turn into a region");
    const unsigned int next = EMBED_CALL(r2d_skeleton_mesh.linked, R2dSkeletonEditorCfg, .key = key);
    cli_check((next != 0u) && view_holds(key, "\nattachment root.body.m3 linkedmesh parent m path face\n"),
              "a linked mesh of a linked mesh has the same parent");
    text_put(key, s_linked);
    baked_again(key);
    cli_check(mesh_row_pressed(key), "the parent that its slot shows is the selection");
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    stepped(key);
    cli_check((s_shown.mesh.editing == 1u) && (s_shown.mesh.shared == 1u),
              "Edit Mesh of a mesh with linked meshes says that they share its vertices");
    EMBED_CALL(r2d_skeleton_mesh.edited, R2dSkeletonEditorCfg, .key = key);
    (void)row_pressed(key, "dot");
    cli_check(EMBED_CALL(r2d_skeleton_mesh.linked, R2dSkeletonEditorCfg, .key = key) == 0u,
              "a region of shapes has no New Linked Mesh");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    char key[NAME_MAX_LEN];
    if (!mesh_begun("skeleton_linked_tree", key))
    {
        return cli_on_check();
    }
    linked_checked(key);
    return cli_on_check();
}
