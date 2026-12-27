// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_row_test.c: the check of a row of the tree of the skeleton editor, made from a skeleton with no editor.
// The skeleton has a skin bone, a mesh of the skin `default`, a linked mesh of the skin `red`, and one constraint
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_tree_row.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static Reddo2dBone s_bones[1] = {{.name = "root"}};
static Reddo2dSkin s_skins[2] = {{.name = "default"}, {.name = "red"}};
static Reddo2dAttachment s_attachments[2] = {
    {.name = "body", .path = "body", .type = REDDO2D_ATTACHMENT_MESH},
    {.name = "body", .path = "red/body", .type = REDDO2D_ATTACHMENT_LINKEDMESH, .skin = 1u}};
static Reddo2dConstraint s_constraints[1] = {{.name = "reach", .kind = REDDO2D_CONSTRAINT_IK, .links = 1u}};
static unsigned int s_links[1];
static Reddo2dSkeleton s_skeleton;
static Reddo2dWarnings s_warnings;

// the row of the record `place` of the kind `kind`, with the names of the skin `red` left out
static R2dSkeletonTreeRow row_made(unsigned int kind, unsigned int place, int in_skin)
{
    const Reddo2dTreeRow from = {.kind = kind, .place = place, .depth = 2u, .line = 7u};
    const R2dSkeletonTreeRow before = {.id = 42ULL, .selected = 1u};
    static const R2dSkeletonMediaShown s_media;
    return EMBED_CALL(r2d_skeleton_tree_row.made, R2dSkeletonTreeRowCfg, .skeleton_read = &s_skeleton,
                      .warnings_read = &s_warnings, .from = &from, .row_read = &before, .in_skin = in_skin,
                      .every_skin = 1, .plain = 0u, .active = 1u, .hidden_skin = "red", .hidden_skeleton = "",
                      .media_read = &s_media);
}

// 1 where `text` is `other`
static int texts_equal(const char *text, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    s_bones[0].value[REDDO2D_BONE_SKIN] = 1.0;
    s_attachments[0].value[REDDO2D_ATTACHMENT_WIREFRAME] = 1.0;
    s_attachments[1].value[REDDO2D_ATTACHMENT_TIMELINES] = 1.0;
    s_links[0] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u);
    s_constraints[0].target = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u);
    s_warnings.attachments[0] = 1ULL;
    s_skeleton.bones = s_bones;
    s_skeleton.skins = s_skins;
    s_skeleton.attachments = s_attachments;
    s_skeleton.constraints = s_constraints;
    s_skeleton.links = s_links;
    s_skeleton.count.bones = 1u;
    s_skeleton.count.skins = 2u;
    s_skeleton.count.attachments = 2u;
    s_skeleton.count.constraints = 1u;
    const R2dSkeletonTreeRow bone = row_made(REDDO2D_TREE_BONE, 0u, 0);
    cli_check((bone.id == 42ULL) && (bone.selected == 1u) && (bone.depth == 2u) && (bone.line == 7u),
              "a row keeps its identity and its selection");
    cli_check((bone.filter == R2D_SKELETON_TREE_FILTER_BONES) && (bone.dot == R2D_SKELETON_TREE_DOT_SKIN) &&
                  (bone.bone == 0u) && (bone.warned == 0u),
              "a skin bone has the skin icon, and a bone has no warning");
    cli_check((bone.note_count == 1u) && (bone.notes[0] == 0u),
              "a constraint that moves a bone and has it as its target gives one annotation");
    const R2dSkeletonTreeRow under = row_made(REDDO2D_TREE_BONE, 0u, 1);
    cli_check((under.filter == R2D_SKELETON_TREE_FILTERS) && (under.dot == R2D_SKELETON_TREE_DOT_NONE) &&
                  (under.note_count == 0u),
              "the row of a bone under a skin has no filter, no icon and no annotation");
    const R2dSkeletonTreeRow mesh = row_made(REDDO2D_TREE_ATTACHMENT, 0u, 0);
    cli_check((mesh.mesh == R2D_SKELETON_MESH_ON) && (mesh.wireframe == 1u) && (mesh.skin[0] == '\0') &&
                  (mesh.hidden == 0u) && (mesh.warned == 1u),
              "a mesh of the skin default shows its Wireframe and no skin");
    const R2dSkeletonTreeRow linked = row_made(REDDO2D_TREE_ATTACHMENT, 1u, 0);
    cli_check((linked.mesh == R2D_SKELETON_MESH_LINKED) && (linked.inherits == 1u) && texts_equal(linked.skin, "red"),
              "a linked mesh has Inherit timelines and the name of its skin");
    cli_check(texts_equal(linked.name, "red/body") && (linked.hidden == 4u),
              "the name of the active skin and its slash are hidden");
    const R2dSkeletonTreeRow constraint = row_made(REDDO2D_TREE_CONSTRAINT, 0u, 0);
    cli_check((constraint.constraint == REDDO2D_CONSTRAINT_IK) && (constraint.constraint_bone == REDDO2D_NONE),
              "a constraint has the icon of its kind");
    static Reddo2dEvent s_events[1] = {{.name = "a/b/hit"}};
    s_skeleton.events = s_events;
    s_skeleton.count.events = 1u;
    const R2dSkeletonTreeRow event = row_made(REDDO2D_TREE_EVENT, 0u, 0);
    cli_check((event.hidden == 4u) && (event.elided == 0u) && texts_equal(event.name, "a/b/hit") &&
                  (linked.elided == 1u),
              "a record in a folder leaves out the path of the folder with no ellipsis");
    cli_check(EMBED_CALL(r2d_skeleton_tree_row.deforms, R2dSkeletonTreeRowCfg, .type = REDDO2D_ATTACHMENT_PATH) &&
                  !EMBED_CALL(r2d_skeleton_tree_row.deforms, R2dSkeletonTreeRowCfg, .type = REDDO2D_ATTACHMENT_REGION),
              "a deform key takes a path and no region");
    return cli_on_check();
}
