// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_packer.c: the read of a settings file of the packer, the pack of a folder, and the unpack of an atlas. A
// refusal that names no file takes the path of the folder of the output
#include "skeleton_packer.h"

#include "../../../includes/reddo/reddo2d/atlas_unpack.h"
#include "../../../includes/reddo/reddo2d/export_settings.h"
#include "../r2d.h"
#include "verba_scribo/verba_linea.h"

// the permission bits of a folder that the pack makes
#define PACKER_MODE 0755u

// the answer `answer`, with the folder of the output as the path of a refusal that has none
static unsigned int packer_answered(const R2dSkeletonPackerCfg *args, unsigned int answer)
{
    if ((answer != REDDO2D_READ) && (args->refused_out[0] == '\0'))
    {
        VerbaLinea line = mmgr_line_over(args->refused_out, REDDO2D_ART_PATH);
        mmgr_line_put(&line, args->out);
        (void)mmgr_line_finish(&line);
    }
    return answer;
}

unsigned int r2d_skeleton_packer_loaded(const R2dSkeletonPackerCfg *args)
{
    char *text = EMBED_NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = EMBED_CALL(r2d_file_read, R2dFileCfg, .path = args->path, .text_out = &text, .got_out = &got);
    // the text is under 64 MiB, as the read checks, and fits an unsigned int
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_export_settings.packer_read, Reddo2dExportSettingsCfg,
                                                   .text = text, .length = (unsigned int)got, .packer = args->packer,
                                                   .owner = args->owner, .line_out = args->line_out)
                                      : answer;
    if (text != EMBED_NULL)
    {
        g_platform_guard->buf_release(text, args->owner);
    }
    return answer;
}

unsigned int r2d_skeleton_packer_packed(const R2dSkeletonPackerCfg *args)
{
    unsigned int step = 0u;
    *args->line_out = 0u;
    args->refused_out[0] = '\0';
    if (!platform_folders_made(args->out, PACKER_MODE))
    {
        return packer_answered(args, REDDO2D_UNWRITTEN);
    }
    const unsigned int answer =
        EMBED_CALL(reddo2d_export.folder, Reddo2dExportCfg, .folder = args->path, .out = args->out,
                   .project = args->name, .packer_read = args->packer_read, .projects_read = args->projects_read,
                   .projects = args->projects, .refused_out = args->refused_out, .sheet = args->sheet,
                   .owner = args->owner, .line_out = args->line_out, .step_out = &step);
    return packer_answered(args, answer);
}

unsigned int r2d_skeleton_packer_unpacked(const R2dSkeletonPackerCfg *args)
{
    unsigned int images = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_atlas_unpack.unpacked, Reddo2dAtlasUnpackCfg, .path = args->path, .pages = args->pages,
                   .out = args->out, .straight = args->straight, .projects_read = args->projects_read,
                   .projects = args->projects, .sheet = args->sheet, .count_out = &images,
                   .refused_out = args->refused_out, .line_out = args->line_out, .owner = args->owner);
    return packer_answered(args, answer);
}
