// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mesh_source_test.c: the check of the mesh behind a linked mesh
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/mesh_source.h"
#include "../../../ui/cli/cli_check.h"

// a region, a mesh with a linked mesh, that linked mesh, a mesh of its own, and a linked mesh with no parent
static Reddo2dAttachment s_attachments[5];
static Reddo2dSkeleton s_skeleton;

static Reddo2dMeshSourceCfg of(unsigned int attachment)
{
    return (Reddo2dMeshSourceCfg){.skeleton_read = &s_skeleton, .attachment = attachment};
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    s_attachments[0].type = REDDO2D_ATTACHMENT_REGION;
    s_attachments[1].type = REDDO2D_ATTACHMENT_MESH;
    s_attachments[1].value[REDDO2D_ATTACHMENT_HULL] = 4.0;
    s_attachments[2].type = REDDO2D_ATTACHMENT_LINKEDMESH;
    s_attachments[2].parent = 1u;
    s_attachments[3].type = REDDO2D_ATTACHMENT_MESH;
    s_attachments[4].type = REDDO2D_ATTACHMENT_LINKEDMESH;
    s_attachments[4].parent = REDDO2D_NONE;
    s_skeleton.attachments = s_attachments;
    s_skeleton.count.attachments = 5u;
    const Reddo2dMeshSourceCfg region = of(0u);
    const Reddo2dMeshSourceCfg mesh = of(1u);
    const Reddo2dMeshSourceCfg linked = of(2u);
    const Reddo2dMeshSourceCfg own = of(3u);
    const Reddo2dMeshSourceCfg lost = of(4u);
    cli_check((reddo2d_mesh_source.of(&linked) == &s_attachments[1]) &&
                  (reddo2d_mesh_source.of(&mesh) == &s_attachments[1]) &&
                  (reddo2d_mesh_source.of(&lost) == &s_attachments[4]),
              "a linked mesh has the vertices of its parent");
    cli_check((reddo2d_mesh_source.hull(&linked) == 4u) && (reddo2d_mesh_source.hull(&mesh) == 4u) &&
                  (reddo2d_mesh_source.hull(&region) == 0u) && (reddo2d_mesh_source.hull(&own) == 0u) &&
                  (reddo2d_mesh_source.hull(&lost) == 0u),
              "a mesh and its linked meshes have one hull, and a region has none");
    cli_check(reddo2d_mesh_source.shared(&linked) && reddo2d_mesh_source.shared(&mesh) &&
                  !reddo2d_mesh_source.shared(&own) && !reddo2d_mesh_source.shared(&region),
              "a linked mesh and its parent share their vertices");
    return cli_on_check();
}
