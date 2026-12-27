// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_sheets_bake.c: the bake of a skeleton. R2d calls it with the whole text of its view after each change of the
// text (r2d.c). The bake makes the sheet once, and the editor reads that sheet.
//
// A text and art with the mark of the last put of the file bake nothing. A bake puts each page into a movable cell as
// the bake gives it. The frames and the animations fill one cell of the temporary tier, and each goes once into its
// movable cell. The store then takes the cells whole (servers_sheets.c)
#include "servers_sheets_internal.h"

#include "../../../includes/base/pool/pool.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The work of a bake, in one cell of the temporary tier. It holds the sheet as reddo2d makes it, and the sheet as the
// store takes it. A page that finds no cell marks the bake as lost
typedef struct
{
    Reddo2dSheet sheet;
    R2dSheetMade made;
    int lost;
    // the call that stops the bake, EMBED_NULL for none, and the count of the bake that it takes
    int (*stopped)(unsigned long long run);
    unsigned long long run;
} SheetsBake;

// A page of the bake copied into a movable cell of its own, with its size
static void bake_page_put(void *context, unsigned int page, const Raster *raster)
{
    SheetsBake *const bake = (SheetsBake *)context;
    const embed_word bytes = (embed_word)raster->width * raster->height * EMBED_SIZEOF(Color);
    const CarcerMovableEntry *const cell =
        (page < REDDO2D_PAGES) ? g_platform_guard->movable_buf_alloc(bytes, g_servers_owner) : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        bake->lost = 1;
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = raster->pixels, .bytes = bytes});
    R2dSheetHead *const head = &bake->made.head;
    bake->made.pages[page] = cell;
    head->page_width[page] = raster->width;
    head->page_height[page] = raster->height;
    head->pages = (page + 1u > head->pages) ? page + 1u : head->pages;
}

// The animation `at` of the skeleton, with its first frame and its count of frames from the atlas
static R2dSheetSpan bake_span(const Reddo2dSheet *sheet, unsigned int at)
{
    const Reddo2dAnimation *const animation = &sheet->skeleton.animations[at];
    char name[2u * REDDO2D_CHAIN_BYTES];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&named, sheet->skeleton.name);
    mmgr_line_ch(&named, '.');
    mmgr_line_put(&named, animation->name);
    (void)mmgr_line_finish(&named);
    unsigned int count = 0u;
    const unsigned int first = EMBED_CALL(reddo2d_atlas.frames, Reddo2dAtlasCfg, .atlas_read = &sheet->atlas,
                                          .name = name, .count_out = &count);
    R2dSheetSpan span = {.line = animation->line,
                         .end_line = animation->end_line,
                         .first = first,
                         .frames = (first != REDDO2D_NONE) ? count : 0u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = span.name, .src = animation->name, .bytes = EMBED_SIZEOF(span.name));
    return span;
}

// The frames of the atlas of the sheet, its animations, the bones and the outlines of each frame, and its head. Each
// table fills a cell of the temporary tier, and goes once into its movable cell. The bones and the outlines of a frame
// come from its place in the bake, and go at its place in the atlas. 1, or 0 where the call finds no cell
static int bake_kept(SheetsBake *bake)
{
    const Reddo2dSheet *const sheet = &bake->sheet;
    const Reddo2dAtlas *const atlas = &sheet->atlas;
    R2dSheetMade *const made = &bake->made;
    const unsigned int bones_count = (sheet->bones != EMBED_NULL) ? sheet->skeleton.count.bones : 0u;
    const embed_word frames_bytes = (embed_word)atlas->regions_count * EMBED_SIZEOF(R2dSheetFrame);
    const embed_word spans_bytes = (embed_word)sheet->skeleton.count.animations * EMBED_SIZEOF(R2dSheetSpan);
    const embed_word bones_bytes = (embed_word)atlas->regions_count * bones_count * EMBED_SIZEOF(Reddo2dBakeBone);
    const int outlined = sheet->outlines != EMBED_NULL;
    const embed_word records = outlined ? (embed_word)sheet->outline_count * EMBED_SIZEOF(Reddo2dBakeOutline) : 0u;
    const embed_word places = outlined ? (embed_word)sheet->outline_room * 2u * EMBED_SIZEOF(float) : 0u;
    const embed_word outlines_bytes = (embed_word)atlas->regions_count * (records + places);
    unsigned char *const laid = g_platform_guard->temporary_buf_alloc(
        frames_bytes + spans_bytes + bones_bytes + outlines_bytes + 8u, g_servers_owner);
    made->frames =
        (frames_bytes != 0u) ? g_platform_guard->movable_buf_alloc(frames_bytes, g_servers_owner) : EMBED_NULL;
    made->spans = (spans_bytes != 0u) ? g_platform_guard->movable_buf_alloc(spans_bytes, g_servers_owner) : EMBED_NULL;
    made->bones = (bones_bytes != 0u) ? g_platform_guard->movable_buf_alloc(bones_bytes, g_servers_owner) : EMBED_NULL;
    made->outlines =
        (outlines_bytes != 0u) ? g_platform_guard->movable_buf_alloc(outlines_bytes, g_servers_owner) : EMBED_NULL;
    if ((laid == EMBED_NULL) || ((frames_bytes != 0u) && (made->frames == EMBED_NULL)) ||
        ((spans_bytes != 0u) && (made->spans == EMBED_NULL)) || ((bones_bytes != 0u) && (made->bones == EMBED_NULL)) ||
        ((outlines_bytes != 0u) && (made->outlines == EMBED_NULL)))
    {
        g_platform_guard->buf_release(laid, g_servers_owner);
        return 0;
    }
    R2dSheetFrame *const frames = (R2dSheetFrame *)(void *)laid;
    Reddo2dBakeBone *const bones = (Reddo2dBakeBone *)(void *)(laid + frames_bytes + spans_bytes);
    const embed_word frame_bones = (embed_word)bones_count * EMBED_SIZEOF(Reddo2dBakeBone);
    unsigned char *const outlines = laid + frames_bytes + spans_bytes + bones_bytes;
    for (unsigned int at = 0u; at < atlas->regions_count; at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &atlas->regions[at];
        frames[at] = (R2dSheetFrame){region->page,   region->x,        region->y,        region->width,
                                     region->height, region->offset_x, region->offset_y, region->duration};
        if (bones_count != 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bones + ((embed_word)at * bones_count),
                       .src = sheet->bones + ((embed_word)region->frame * bones_count), .bytes = frame_bones);
        }
        if (outlines_bytes != 0u)
        {
            unsigned char *const block = outlines + ((embed_word)at * (records + places));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block,
                       .src = sheet->outlines + ((embed_word)region->frame * sheet->outline_count), .bytes = records);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block + records,
                       .src = sheet->places + ((embed_word)region->frame * 2u * sheet->outline_room), .bytes = places);
        }
    }
    R2dSheetSpan *const spans = (R2dSheetSpan *)(void *)(laid + frames_bytes);
    for (unsigned int at = 0u; at < sheet->skeleton.count.animations; at += 1u)
    {
        spans[at] = bake_span(sheet, at);
    }
    if (frames_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = made->frames, .offset = 0u, .src = frames, .bytes = frames_bytes});
    }
    if (spans_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = made->spans, .offset = 0u, .src = spans, .bytes = spans_bytes});
    }
    if (bones_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = made->bones, .offset = 0u, .src = bones, .bytes = bones_bytes});
    }
    if (outlines_bytes != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = made->outlines, .offset = 0u, .src = outlines, .bytes = outlines_bytes});
    }
    g_platform_guard->buf_release(laid, g_servers_owner);
    // the sheet holds the images in a cell of its own, which goes whole into the movable cell
    const embed_word images = (sheet->images != EMBED_NULL)
                                  ? (embed_word)sheet->skeleton.count.attachments * EMBED_SIZEOF(Reddo2dBakeImage)
                                  : 0u;
    made->images = (images != 0u) ? g_platform_guard->movable_buf_alloc(images, g_servers_owner) : EMBED_NULL;
    if ((images != 0u) && (made->images == EMBED_NULL))
    {
        return 0;
    }
    if (images != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = made->images, .offset = 0u, .src = sheet->images, .bytes = images});
    }
    made->head.images = (images != 0u) ? sheet->skeleton.count.attachments : 0u;
    made->head.frames = atlas->regions_count;
    unsigned int setup_count = 0u;
    made->head.setup = EMBED_CALL(reddo2d_atlas.frames, Reddo2dAtlasCfg, .atlas_read = atlas,
                                  .name = sheet->skeleton.name, .count_out = &setup_count);
    made->head.spans = sheet->skeleton.count.animations;
    made->head.bones = bones_count;
    made->head.outlines = outlined ? sheet->outline_count : 0u;
    made->head.outline_room = outlined ? sheet->outline_room : 0u;
    for (unsigned int at = 0u; at < bones_count; at += 1u)
    {
        made->head.bone_lines[at] = sheet->skeleton.bones[at].line;
    }
    for (unsigned int page = 0u; page < atlas->pages_count; page += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = made->head.page_names[page], .src = atlas->pages[page].name,
                   .bytes = REDDO2D_CHAIN_BYTES);
    }
    return 1;
}

// The path `path` from the top of the tree `root`, after the slash that follows the root. The whole path where it is
// not inside the root, or where the root is EMBED_NULL
static const char *bake_relative(const char *root, const char *path)
{
    if (root == EMBED_NULL)
    {
        return path;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = root, .cap = PATH_MAX_LEN);
    const int inside = (length != 0u) &&
                       EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN, .other = root) &&
                       ((path[length] == '/') || (path[length] == '\\'));
    return inside ? path + length + 1u : path;
}

// whether the caller stops the bake of the work in `context`
static int bake_stopped(void *context)
{
    // Explicit cast reads the context as the work that the bake gave
    const SheetsBake *const bake = (const SheetsBake *)context;
    return (bake->stopped != EMBED_NULL) && (bake->stopped(bake->run) != 0);
}

// The sheet of the text made into the work `bake`, from the folder of the skeleton, with its mark and its head. The
// cells of reddo2d go back before the call returns, and the cells of the store stay in the work. `setup` is that of
// the bake (bake.h)
static void bake_made(const CliServersSheetsCfg *args, SheetsBake *bake, const char *folder, unsigned int setup)
{
    R2dSheetMade *const made = &bake->made;
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    // the size is under R2D_SHEETS_TEXT, as checked, and fits an unsigned int
    unsigned int answer =
        ((args->skeleton_read != EMBED_NULL) || (args->size < R2D_SHEETS_TEXT)) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
    answer =
        (answer == REDDO2D_READ)
            ? EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = args->text, .length = (unsigned int)args->size,
                         .skeleton_read = args->skeleton_read, .folder = folder, .page_side = REDDO2D_BAKE_SIDE,
                         .budget = R2D_SHEETS_BUDGET, .bones = 1u, .setup = setup, .page_put = bake_page_put,
                         .stopped = bake_stopped, .context = bake, .missing = args->missing, .culled = args->culled,
                         .sheet = &bake->sheet, .owner = g_servers_owner, .line_out = &line, .step_out = &step)
            : answer;
    if (answer == REDDO2D_READ)
    {
        answer = (!bake->lost && bake_kept(bake)) ? REDDO2D_READ : REDDO2D_NO_CELL;
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &bake->sheet, .owner = g_servers_owner);
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made->head.name, .src = bake->sheet.skeleton.name,
               .cap = REDDO2D_CHAIN_BYTES);
    // the size of a frame is inside a page, as the bake checks
    made->head.width = (unsigned int)bake->sheet.skeleton.width;
    made->head.height = (unsigned int)bake->sheet.skeleton.height;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made->mark.images, .src = bake->sheet.skeleton.images,
               .cap = REDDO2D_CHAIN_BYTES);
    (void)EMBED_CALL(reddo2d_art.stamp, Reddo2dArtCfg, .folder = folder, .images = made->mark.images,
                     .stamp_out = &made->mark.stamp);
    made->mark.answer = answer;
    made->mark.line = (answer == REDDO2D_READ) ? 0u : line;
    made->mark.step = step;
    made->mark.missing = args->missing;
    made->mark.culled = args->culled;
    if (answer != REDDO2D_READ)
    {
        r2d_sheets_released(made);
        made->head.pages = 0u;
        VerbaLinea refusal = {made->head.refusal, EMBED_SIZEOF(made->head.refusal), 0ULL};
        EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &bake->sheet,
                   .path = bake_relative(args->root, args->path), .answer = answer, .line = line, .step = step,
                   .text_out = &refusal);
        // a refusal is far shorter than an unsigned int counts
        made->head.refusal_length = mmgr_line_ok(&refusal) ? (unsigned int)refusal.at : 0u;
    }
}

// whether the mark `had` holds the digest `digest`, and art whose stamp is the stamp of the disk now
static int bake_same(const R2dSheetMark *had, const unsigned char *digest, const char *folder)
{
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = had->digest, .other = digest, .bytes = BLAKE3_BYTES) != 0)
    {
        return 0;
    }
    Reddo2dArtStamp now = {0};
    (void)EMBED_CALL(reddo2d_art.stamp, Reddo2dArtCfg, .folder = folder, .images = had->images, .stamp_out = &now);
    return (now.newest == had->stamp.newest) && (now.count == had->stamp.count);
}

void r2d_sheets_baked(const CliServersSheetsCfg *args)
{
    char key[PATH_MAX_LEN];
    r2d_sheets_key(args->path, key);
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned char digest[BLAKE3_BYTES];
    blake3(args->text, args->size, digest);
    R2dSheetMark had;
    const int kept = r2d_sheets_marked(key, &had);
    const int looks = (had.missing == args->missing) && (had.culled == args->culled);
    if (kept && looks && bake_same(&had, digest, folder))
    {
        return;
    }
    SheetsBake *const bake = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(SheetsBake), g_servers_owner);
    if (bake == EMBED_NULL)
    {
        return;
    }
    // A file with no sheet gets the setup pose first, as one frame draws far sooner than all of them. Its mark holds no
    // digest, and so the whole bake follows. A refusal of that frame puts nothing, as the whole bake gives it again
    if (!kept && (args->stopped != EMBED_NULL))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bake, .val = 0u, .bytes = EMBED_SIZEOF(SheetsBake));
        bake_made(args, bake, folder, REDDO2D_BAKE_SETUP_ALONE);
        if ((bake->made.mark.answer == REDDO2D_READ) && r2d_sheets_put(key, args->run, &bake->made) &&
            (args->put != EMBED_NULL))
        {
            args->put();
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake, .val = 0u, .bytes = EMBED_SIZEOF(SheetsBake));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bake->made.mark.digest, .src = digest, .bytes = BLAKE3_BYTES);
    bake->stopped = args->stopped;
    bake->run = args->run;
    bake_made(args, bake, folder, 1u);
    // a bake that stopped gave back its cells with its refusal, and the store keeps the sheet that it has
    if (bake->made.mark.answer != REDDO2D_STOPPED)
    {
        (void)r2d_sheets_put(key, args->run, &bake->made);
    }
    g_platform_guard->buf_release(bake, g_servers_owner);
}
