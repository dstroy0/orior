// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_triangles.c: the triangles that the meshes of a skeleton show of the images of a pack, for a pack by Polygons.
// The records grow on a text of the movable tier, as each skeleton of a pack adds its own. A sort by the image then
// gives the packer the triangles of each image side by side (texture_mask.h)
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export_internal.h"
#include "folder_images.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the bytes of the records at most
#define TRIANGLES_BYTES (64ULL << 20u)

embed_word export_name_length(const char *one, const Reddo2dAtlasImage *other)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = one, .cap = REDDO2D_CHAIN_BYTES);
    if (other->index == REDDO2D_ATLAS_NO_INDEX)
    {
        return length;
    }
    embed_i32 index = REDDO2D_ATLAS_NO_INDEX;
    const embed_word before = reddo2d_folder_image_index(one, length, &index);
    return (index == other->index) ? before : 0u;
}

int export_groups_masked(const Reddo2dAtlasGroup *groups, unsigned int count)
{
    int masked = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        masked = masked || (groups[at].settings_read->packing == REDDO2D_PACKING_POLYGONS);
    }
    return masked;
}

void export_triangles_begun(const Reddo2dExportCfg *args, ExportTriangles *triangles)
{
    *triangles = (ExportTriangles){.table = EMBED_NULL, .count = 0u};
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&triangles->text, TRIANGLES_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
}

// the triangles of `mesh` put on the records as those of the image `image`
static void triangles_mesh_put(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *mesh, unsigned int image,
                               ExportTriangles *triangles)
{
    const float *const uvs = &skeleton->numbers[mesh->first_uv];
    for (unsigned int at = 0u; (at + 2u) < mesh->triangles; at += 3u)
    {
        Reddo2dTextureTriangle record = {.image = image};
        int whole = 1;
        for (unsigned int corner = 0u; corner < 3u; corner += 1u)
        {
            // the number of a vertex is a small whole number
            const unsigned int vertex = (unsigned int)skeleton->numbers[mesh->first_triangle + at + corner];
            whole = whole && (((2u * vertex) + 1u) < mesh->uvs);
            record.points[2u * corner] = whole ? uvs[2u * vertex] : 0.0f;
            record.points[(2u * corner) + 1u] = whole ? uvs[(2u * vertex) + 1u] : 0.0f;
        }
        if (whole)
        {
            // the line copies the bytes of the record
            mmgr_line_put_n(&triangles->text.line, (const char *)(const void *)&record, EMBED_SIZEOF(record));
        }
    }
}

unsigned int export_triangles_put(const Reddo2dExportCfg *args, const Reddo2dAtlasImage *images, unsigned int count,
                                  ExportMeet meets, ExportTriangles *triangles)
{
    const Reddo2dSkeleton *const skeleton = &args->sheet->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const Reddo2dAttachment *const mesh = export_mesh_of(skeleton, attachment);
        const unsigned int shown = (mesh != EMBED_NULL) ? export_images_of(args, attachment) : 0u;
        for (unsigned int index = 0u; index < shown; index += 1u)
        {
            ExportImage named = {.attachment = at};
            if (!export_image_named(attachment, index, &named))
            {
                return REDDO2D_TEXT_LONG;
            }
            for (unsigned int one = 0u; one < count; one += 1u)
            {
                if ((images[one].whole == 0u) && meets(named.name, &images[one]))
                {
                    triangles_mesh_put(skeleton, mesh, one, triangles);
                }
            }
        }
    }
    return mmgr_line_ok(&triangles->text.line) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
}

// the order of two triangles: by their images, then by their places
static int triangles_order(const void *left, const void *right)
{
    const Reddo2dTextureTriangle *const one = (const Reddo2dTextureTriangle *)left;
    const Reddo2dTextureTriangle *const other = (const Reddo2dTextureTriangle *)right;
    if (one->image != other->image)
    {
        return (one->image < other->image) ? -1 : 1;
    }
    // the difference of two bytes fits an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->points, .other = other->points,
                           .bytes = EMBED_SIZEOF(one->points));
}

unsigned int export_triangles_sorted(const Reddo2dExportCfg *args, ExportTriangles *triangles)
{
    const unsigned long long size = platform_text_size(&triangles->text);
    // the text is TRIANGLES_BYTES at most, and its count fits an unsigned int
    triangles->count = (unsigned int)(size / EMBED_SIZEOF(Reddo2dTextureTriangle));
    if (triangles->count == 0u)
    {
        return REDDO2D_READ;
    }
    triangles->table = g_platform_guard->temporary_buf_alloc((embed_word)size, args->owner);
    if ((triangles->table == EMBED_NULL) || !platform_text_read(&triangles->text, 0ULL, triangles->table, size))
    {
        return REDDO2D_NO_CELL;
    }
    // two equal triangles stay side by side, and the mask takes both
    const int sorted = (triangles->count < 2u) ||
                       (statement_sorted(triangles->table, triangles->count, EMBED_SIZEOF(Reddo2dTextureTriangle),
                                         triangles_order, args->owner) != REDDO2D_NONE);
    return sorted ? REDDO2D_READ : REDDO2D_NO_CELL;
}

void export_triangles_ended(const Reddo2dExportCfg *args, ExportTriangles *triangles)
{
    if (triangles->table != EMBED_NULL)
    {
        g_platform_guard->buf_release(triangles->table, args->owner);
    }
    platform_text_ended(&triangles->text);
}
