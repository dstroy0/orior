// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_folder.c: the pack of a folder of images with no export, as Texture Packer of Spine runs it. The skeletons of
// the call give the boxes that their meshes keep. An image is that of a mesh where the two paths have the same end. The
// folder of the pack can be above or below the images of the skeleton
#include "../../base/arith/arith.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the bytes of the text of a skeleton at most
#define FOLDER_SKELETON_BYTES (1ULL << 26u)

// 1 where the shorter of the path `one` and the path of `other` is the end of the longer one, from the start of a
// folder
static int export_paths_meet(const char *one, const Reddo2dAtlasImage *other)
{
    const embed_word lengths[2] = {
        export_name_length(one, other),
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = other->name, .cap = REDDO2D_CHAIN_BYTES)};
    const int first = lengths[0] >= lengths[1];
    const char *const longer = first ? one : other->name;
    const char *const shorter = first ? other->name : one;
    const embed_word bytes = first ? lengths[1] : lengths[0];
    const embed_word before = (first ? lengths[0] : lengths[1]) - bytes;
    return (bytes != 0u) && ((before == 0u) || (longer[before - 1u] == '/')) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = longer + before, .other = shorter, .bytes = bytes) == 0);
}

// The boxes of the meshes of `found` added to the `count` images. A box goes round the box that is there
static void export_folder_boxed(const ExportImages *found, Reddo2dAtlasImage *images, unsigned int count)
{
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        const ExportImage *const own = &found->images[at];
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            Reddo2dAtlasImage *const image = &images[one];
            if (!export_paths_meet(own->name, image))
            {
                continue;
            }
            image->whole |= own->covered;
            for (unsigned int side = 0u; (own->meshed != 0u) && (side < 4u); side += 1u)
            {
                const float both = (side < 2u) ? arith_min_f32(image->uvs[side], own->uvs[side])
                                               : arith_max_f32(image->uvs[side], own->uvs[side]);
                image->uvs[side] = (image->meshed != 0u) ? both : own->uvs[side];
            }
            image->meshed |= own->meshed;
        }
    }
}

// The folder of the file at `path` into `folder`, of REDDO2D_ART_PATH bytes. It is `.` for a path with no folder. 1, or
// 0 where it does not fit
static int export_folder_of(const char *path, char *folder)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
    // each mark lies inside the path
    const embed_word ends[2] = {(slash != EMBED_NULL) ? (embed_word)(slash - path) : 0u,
                                (back != EMBED_NULL) ? (embed_word)(back - path) : 0u};
    const embed_word end = (ends[0] > ends[1]) ? ends[0] : ends[1];
    VerbaLinea line = mmgr_line_over(folder, REDDO2D_ART_PATH);
    (void)mmgr_line_put_n(&line, path, end);
    mmgr_line_put(&line, (end == 0u) ? "." : "");
    return mmgr_line_finish(&line) != 0u;
}

// The skeleton at `path` read, and the boxes of its meshes put on the `count` images. The triangles of the meshes go
// into `triangles`. The answer is REDDO2D_READ or a refusal, with its line and its step in the call
static unsigned int export_project_boxed(const Reddo2dExportCfg *args, const char *path, Reddo2dAtlasImage *images,
                                         unsigned int count, ExportTriangles *triangles)
{
    char folder[REDDO2D_ART_PATH];
    unsigned long long size = 0ULL;
    if (!export_folder_of(path, folder))
    {
        return REDDO2D_TEXT_LONG;
    }
    if (!platform_file_size(path, &size) || (size > FOLDER_SKELETON_BYTES))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    // the text is under FOLDER_SKELETON_BYTES, which a size and an unsigned int hold
    char *const text = g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, args->owner);
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    unsigned int answer = platform_file_read(path, text, size, &got) ? REDDO2D_READ : REDDO2D_NAME_UNKNOWN;
    Reddo2dSheet *const sheet = args->sheet;
    ExportImages found = {EMBED_NULL, 0u};
    if (answer == REDDO2D_READ)
    {
        answer =
            EMBED_CALL(reddo2d_sheet.read, Reddo2dSheetCfg, .text = text, .length = (unsigned int)got, .sheet = sheet,
                       .owner = args->owner, .line_out = args->line_out, .step_out = args->step_out);
        if (answer == REDDO2D_READ)
        {
            *args->step_out = REDDO2D_SHEET_ART;
            answer = EMBED_CALL(reddo2d_art.read, Reddo2dArtCfg, .folder = folder, .images = sheet->skeleton.images,
                                .art = &sheet->art, .owner = args->owner, .line_out = args->line_out);
        }
        if (answer == REDDO2D_READ)
        {
            *args->step_out = REDDO2D_SHEET_BAKE;
            answer = export_images_found(args, &found);
        }
        if (answer == REDDO2D_READ)
        {
            export_folder_boxed(&found, images, count);
            answer = export_triangles_put(args, images, count, export_paths_meet, triangles);
        }
        if (found.images != EMBED_NULL)
        {
            g_platform_guard->buf_release(found.images, args->owner);
        }
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = sheet, .owner = args->owner);
    }
    g_platform_guard->buf_release(text, args->owner);
    return answer;
}

unsigned int export_projects_boxed(const Reddo2dExportCfg *args, Reddo2dAtlasImage *images, unsigned int count,
                                   ExportTriangles *triangles)
{
    for (unsigned int at = 0u; at < args->projects; at += 1u)
    {
        const unsigned int answer = export_project_boxed(args, args->projects_read[at], images, count, triangles);
        if (answer != REDDO2D_READ)
        {
            VerbaLinea line = mmgr_line_over(args->refused_out, REDDO2D_ART_PATH);
            mmgr_line_put(&line, args->projects_read[at]);
            (void)mmgr_line_finish(&line);
            return answer;
        }
    }
    return export_triangles_sorted(args, triangles);
}

unsigned int reddo2d_export_folder(const Reddo2dExportCfg *args)
{
    Reddo2dFolderImages images;
    *args->line_out = 0u;
    *args->step_out = REDDO2D_SHEET_ART;
    unsigned int answer = EMBED_CALL(
        reddo2d_folder_images.read, Reddo2dFolderImagesCfg, .folder = args->folder, .settings_read = args->packer_read,
        .images = &images, .refused_out = args->refused_out, .line_out = args->line_out, .owner = args->owner);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    ExportTriangles triangles;
    export_triangles_begun(args, &triangles);
    answer = export_projects_boxed(args, images.images, images.count, &triangles);
    unsigned int refused = REDDO2D_NONE;
    answer =
        (answer == REDDO2D_READ)
            ? EMBED_CALL(reddo2d_atlas_pack.packed, Reddo2dAtlasPackCfg, .settings_read = args->packer_read,
                         .images_read = images.images, .count = images.count, .groups_read = images.groups,
                         .groups = images.groups_count, .triangles_read = triangles.table, .triangles = triangles.count,
                         .out = args->out, .name = args->project, .draw = reddo2d_folder_images.drawn,
                         .context = &images, .refused_out = &refused, .owner = args->owner)
            : answer;
    if (refused != REDDO2D_NONE)
    {
        VerbaLinea line = mmgr_line_over(args->refused_out, REDDO2D_ART_PATH);
        mmgr_line_put(&line, args->folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, images.files[refused]);
        (void)mmgr_line_finish(&line);
    }
    export_triangles_ended(args, &triangles);
    EMBED_CALL(reddo2d_folder_images.ended, Reddo2dFolderImagesCfg, .images = &images);
    return answer;
}
