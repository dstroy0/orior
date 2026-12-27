// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sheet.c: the make of a sheet. Each step takes its cell at the count of the step before it. The skeleton takes its
// cell at the counts of its text, and the art at the count of its files. The regions take theirs at the count of the
// frames. The cells go back in the reverse order of their takes, as the temporary tier is a stack.
//
// A pose bake outlasts its call, and so its skeleton, its art and its bake take the persistent tier
#include "sheet.h"
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"

void reddo2d_sheet_ended(const Reddo2dSheetCfg *args)
{
    Reddo2dSheet *const sheet = args->sheet;
    if (sheet->images != EMBED_NULL)
    {
        g_platform_guard->buf_release(sheet->images, args->owner);
    }
    if (sheet->outlines_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(sheet->outlines_cell, args->owner);
    }
    if (sheet->bones != EMBED_NULL)
    {
        g_platform_guard->buf_release(sheet->bones, args->owner);
    }
    if (sheet->live_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(sheet->live_cell, args->owner);
    }
    if (sheet->atlas_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(sheet->atlas_cell, args->owner);
    }
    EMBED_CALL(reddo2d_art.ended, Reddo2dArtCfg, .art = &sheet->art, .owner = args->owner);
    if (sheet->skeleton_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(sheet->skeleton_cell, args->owner);
    }
    sheet->bones = EMBED_NULL;
    sheet->images = EMBED_NULL;
    sheet->outlines_cell = EMBED_NULL;
    sheet->outlines = EMBED_NULL;
    sheet->places = EMBED_NULL;
    sheet->live_cell = EMBED_NULL;
    sheet->live = (Reddo2dLive){0};
    sheet->atlas_cell = EMBED_NULL;
    sheet->skeleton_cell = EMBED_NULL;
    sheet->skeleton.count = (Reddo2dSkeletonCounts){0};
    sheet->atlas = (Reddo2dAtlas){0};
}

// The skeleton of the text read into its cell, or the copy of the skeleton that the caller gives. The cell is on the
// persistent tier where `persistent` is 1, else on the temporary tier. The answer is REDDO2D_READ or the refusal of the
// read
static unsigned int sheet_skeleton_read(const Reddo2dSheetCfg *args, int persistent)
{
    Reddo2dSheet *const sheet = args->sheet;
    Reddo2dSkeletonCounts counts = {0};
    const int copies = args->skeleton_read != EMBED_NULL;
    if (copies)
    {
        counts = args->skeleton_read->count;
    }
    const unsigned int counted = copies ? REDDO2D_READ
                                        : EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                                                     .length = args->length, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    const unsigned long long bytes = EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    // the counts are inside their bounds, as the count checks, and their bytes fit a size
    sheet->skeleton_cell = persistent ? g_platform_guard->persistent_buf_alloc((embed_word)bytes, args->owner)
                                      : g_platform_guard->temporary_buf_alloc((embed_word)bytes, args->owner);
    if (sheet->skeleton_cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    if (copies)
    {
        EMBED_CALL(reddo2d_skeleton.copied, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                   .cell = sheet->skeleton_cell, .skeleton = &sheet->skeleton);
        return REDDO2D_READ;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = sheet->skeleton_cell,
               .skeleton = &sheet->skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = args->text, .length = args->length,
                      .skeleton = &sheet->skeleton, .owner = args->owner, .line_out = args->line_out);
}

// The art of the skeleton read. Where `missing` draws a picture, art that is not on the disk is art with no images. The
// answer is that of the read
static unsigned int sheet_art_read(const Reddo2dSheetCfg *args, unsigned int persistent)
{
    Reddo2dSheet *const sheet = args->sheet;
    *args->step_out = REDDO2D_SHEET_ART;
    const unsigned int answer =
        EMBED_CALL(reddo2d_art.read, Reddo2dArtCfg, .folder = args->folder, .images = sheet->skeleton.images,
                   .art = &sheet->art, .owner = args->owner, .line_out = args->line_out, .persistent = persistent);
    if ((answer != REDDO2D_NAME_UNKNOWN) || (args->missing == REDDO2D_MISSING_REFUSED))
    {
        return answer;
    }
    // the refusal gave back each cell of the art
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &sheet->art, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dArt));
    *args->line_out = 0u;
    return REDDO2D_READ;
}

// The live limbs of a skeleton of strokes alone laid in a cell at their counts, where the call asks for them. The
// answer is REDDO2D_READ, or REDDO2D_NO_CELL
static unsigned int sheet_live_laid(const Reddo2dSheetCfg *args, unsigned int frames)
{
    Reddo2dSheet *const sheet = args->sheet;
    unsigned int capsules = 0u;
    if ((args->live == 0u) || (EMBED_CALL(reddo2d_live.counted, Reddo2dLiveCfg, .skeleton_read = &sheet->skeleton,
                                          .capsules_out = &capsules) == 0u))
    {
        return REDDO2D_READ;
    }
    const unsigned int slots = sheet->skeleton.count.slots;
    const unsigned long long bytes =
        EMBED_CALL(reddo2d_live.bytes, Reddo2dLiveCfg, .capsules = capsules, .frames = frames, .slots = slots);
    // the tables of a skeleton inside its bounds fit a size
    sheet->live_cell = g_platform_guard->temporary_buf_alloc((embed_word)bytes + 8u, args->owner);
    if (sheet->live_cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_live.laid, Reddo2dLiveCfg, .capsules = capsules, .frames = frames, .slots = slots,
               .live = &sheet->live, .cell = sheet->live_cell);
    return REDDO2D_READ;
}

// The atlas of the skeleton baked, with a region for each frame in a cell at the count of the frames. The pages follow
// the regions in the cell. Each page holds one frame at the least, or stays clear for a skeleton that plays live. The
// answer is REDDO2D_READ or the refusal of the bake
static unsigned int sheet_baked(const Reddo2dSheetCfg *args)
{
    Reddo2dSheet *const sheet = args->sheet;
    const Reddo2dSkeleton *const skeleton = &sheet->skeleton;
    const unsigned int frames =
        EMBED_CALL(reddo2d_bake.frames, Reddo2dBakeCfg, .skeleton_read = skeleton, .setup = args->setup);
    const unsigned int pages = (frames < REDDO2D_PAGES) ? (frames + 1u) : REDDO2D_PAGES;
    // the frames of a skeleton inside its bounds, and REDDO2D_PAGES pages at most, fit a size
    const embed_word regions_bytes = (embed_word)frames * EMBED_SIZEOF(Reddo2dAtlasRegion);
    sheet->atlas_cell = g_platform_guard->temporary_buf_alloc(
        regions_bytes + ((embed_word)pages * EMBED_SIZEOF(Reddo2dAtlasPage)), args->owner);
    if (sheet->atlas_cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int laid = sheet_live_laid(args, frames);
    if (laid != REDDO2D_READ)
    {
        return laid;
    }
    // the frames and the bones of a skeleton inside its bounds fit a size
    const embed_word bones = (embed_word)frames * skeleton->count.bones * EMBED_SIZEOF(Reddo2dBakeBone);
    sheet->bones =
        ((args->bones != 0u) && (bones != 0u)) ? g_platform_guard->temporary_buf_alloc(bones, args->owner) : EMBED_NULL;
    if ((args->bones != 0u) && (bones != 0u) && (sheet->bones == EMBED_NULL))
    {
        return REDDO2D_NO_CELL;
    }
    // the outlines of a frame are a record for each `slot` and the vertices of its attachments, and fit a size
    sheet->outline_room = EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg, .skeleton_read = skeleton,
                                     .count_out = &sheet->outline_count);
    const embed_word records = (embed_word)frames * sheet->outline_count * EMBED_SIZEOF(Reddo2dBakeOutline);
    const embed_word places = (embed_word)frames * 2u * sheet->outline_room * EMBED_SIZEOF(float);
    const int outlined = (args->bones != 0u) && (sheet->outline_count != 0u);
    sheet->outlines_cell =
        outlined ? g_platform_guard->temporary_buf_alloc(records + places + 8u, args->owner) : EMBED_NULL;
    if (outlined && (sheet->outlines_cell == EMBED_NULL))
    {
        return REDDO2D_NO_CELL;
    }
    sheet->outlines = (Reddo2dBakeOutline *)sheet->outlines_cell;
    // the records are whole words, and the vertices after them keep the alignment of a float
    sheet->places = outlined ? (float *)(void *)((unsigned char *)sheet->outlines_cell + records) : EMBED_NULL;
    const embed_word images = (embed_word)skeleton->count.attachments * EMBED_SIZEOF(Reddo2dBakeImage);
    const int imaged = (args->bones != 0u) && (images != 0u);
    sheet->images = imaged ? g_platform_guard->temporary_buf_alloc(images, args->owner) : EMBED_NULL;
    if (imaged && (sheet->images == EMBED_NULL))
    {
        return REDDO2D_NO_CELL;
    }
    // a page and a region hold numbers of 32 bits at most, and so the pages follow the regions in line
    sheet->atlas =
        (Reddo2dAtlas){.pages = (Reddo2dAtlasPage *)(void *)((unsigned char *)sheet->atlas_cell + regions_bytes),
                       .pages_room = pages,
                       .regions = (Reddo2dAtlasRegion *)sheet->atlas_cell,
                       .regions_room = frames};
    const Reddo2dArt *const art = &sheet->art;
    return EMBED_CALL(reddo2d_bake.baked, Reddo2dBakeCfg, .skeleton_read = skeleton,
                      .art_read = (art->kind == REDDO2D_ART_SVG) ? &art->svg.document : EMBED_NULL,
                      .parts_read = art->parts, .parts_count = art->parts_count, .rasters = art->raster_list,
                      .skin = REDDO2D_NONE, .page_side = args->page_side, .scale = args->scale, .budget = args->budget,
                      .atlas = &sheet->atlas, .page_put = args->page_put, .companion_put = args->companion_put,
                      .stopped = args->stopped, .context = args->context, .owner = args->owner,
                      .refused_out = args->line_out,
                      .live = (sheet->live_cell != EMBED_NULL) ? &sheet->live : EMBED_NULL, .bones_out = sheet->bones,
                      .outlines_out = sheet->outlines, .places_out = sheet->places, .images_out = sheet->images,
                      .setup = args->setup, .missing = args->missing, .culled = args->culled);
}

unsigned int reddo2d_sheet_read(const Reddo2dSheetCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->sheet, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dSheet));
    *args->line_out = 0u;
    *args->step_out = REDDO2D_SHEET_SKELETON;
    const unsigned int answer = sheet_skeleton_read(args, 0);
    if (answer != REDDO2D_READ)
    {
        reddo2d_sheet_ended(args);
    }
    return answer;
}

unsigned int reddo2d_sheet_made(const Reddo2dSheetCfg *args)
{
    unsigned int answer = reddo2d_sheet_read(args);
    if (answer == REDDO2D_READ)
    {
        answer = sheet_art_read(args, 0u);
    }
    if (answer == REDDO2D_READ)
    {
        *args->step_out = REDDO2D_SHEET_BAKE;
        answer = sheet_baked(args);
    }
    if (answer != REDDO2D_READ)
    {
        reddo2d_sheet_ended(args);
    }
    return answer;
}

void reddo2d_sheet_pose_ended(const Reddo2dSheetCfg *args)
{
    Reddo2dSheet *const sheet = args->sheet;
    EMBED_CALL(reddo2d_bake.pose_ended, Reddo2dBakeCfg, .pose_bake = &sheet->view_bake, .owner = args->owner);
    EMBED_CALL(reddo2d_bake.pose_ended, Reddo2dBakeCfg, .pose_bake = &sheet->pose_bake, .owner = args->owner);
    reddo2d_sheet_ended(args);
}

unsigned int reddo2d_sheet_pose_begun(const Reddo2dSheetCfg *args)
{
    Reddo2dSheet *const sheet = args->sheet;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sheet, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dSheet));
    *args->line_out = 0u;
    *args->step_out = REDDO2D_SHEET_SKELETON;
    unsigned int answer = sheet_skeleton_read(args, 1);
    if (answer == REDDO2D_READ)
    {
        answer = sheet_art_read(args, 1u);
    }
    if (answer == REDDO2D_READ)
    {
        *args->step_out = REDDO2D_SHEET_BAKE;
        const Reddo2dArt *const art = &sheet->art;
        answer =
            EMBED_CALL(reddo2d_bake.pose_begun, Reddo2dBakeCfg, .skeleton_read = &sheet->skeleton,
                       .art_read = (art->kind == REDDO2D_ART_SVG) ? &art->svg.document : EMBED_NULL,
                       .parts_read = art->parts, .parts_count = art->parts_count, .rasters = art->raster_list,
                       .skin = REDDO2D_NONE, .scale = args->scale, .owner = args->owner, .refused_out = args->line_out,
                       .pose_bake = &sheet->pose_bake, .missing = args->missing, .culled = args->culled);
    }
    if (answer != REDDO2D_READ)
    {
        reddo2d_sheet_pose_ended(args);
    }
    return answer;
}

unsigned int reddo2d_sheet_posed(const Reddo2dSheetCfg *args)
{
    return EMBED_CALL(reddo2d_bake.posed, Reddo2dBakeCfg, .pose_bake = &args->sheet->pose_bake,
                      .pose_read = args->pose_read, .refused_out = args->line_out);
}

unsigned int reddo2d_sheet_viewed(const Reddo2dSheetCfg *args)
{
    Reddo2dSheet *const sheet = args->sheet;
    Reddo2dPoseBake *const view_bake = &sheet->view_bake;
    const Reddo2dArt *const art = &sheet->art;
    *args->line_out = 0u;
    if (sheet->pose_bake.cell == EMBED_NULL)
    {
        return REDDO2D_RANGE;
    }
    const int sized = (view_bake->cell != EMBED_NULL) && (view_bake->frame.width == args->view_read->width) &&
                      (view_bake->frame.height == args->view_read->height) &&
                      (sheet->view_smoothing == args->smoothing);
    unsigned int answer = REDDO2D_READ;
    if (!sized)
    {
        // the old cells go back first, and the new ones can take their place
        EMBED_CALL(reddo2d_bake.pose_ended, Reddo2dBakeCfg, .pose_bake = view_bake, .owner = args->owner);
        sheet->view_smoothing = args->smoothing;
        answer = EMBED_CALL(reddo2d_bake.pose_begun, Reddo2dBakeCfg, .skeleton_read = &sheet->skeleton,
                            .art_read = (art->kind == REDDO2D_ART_SVG) ? &art->svg.document : EMBED_NULL,
                            .parts_read = art->parts, .parts_count = art->parts_count, .rasters = art->raster_list,
                            .skin = REDDO2D_NONE, .owner = args->owner, .refused_out = args->line_out,
                            .pose_bake = view_bake, .missing = args->missing, .culled = args->culled,
                            .view_read = args->view_read, .smoothing = args->smoothing);
    }
    return (answer == REDDO2D_READ)
               ? EMBED_CALL(reddo2d_bake.posed, Reddo2dBakeCfg, .pose_bake = view_bake, .view_read = args->view_read,
                            .pose_read = args->pose_read, .refused_out = args->line_out)
               : answer;
}
