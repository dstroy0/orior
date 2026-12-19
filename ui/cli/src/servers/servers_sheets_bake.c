// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_sheets_bake.c: the bake of a skeleton on a thread of the servers. The own check of the servers calls it with
// the text of the file. The bake makes the sheet once, and its diagnostics and the preview both take that sheet.
//
// A text and art with the mark of the last put of the file bake nothing. A bake puts each page into a movable cell as
// the bake gives it. The frames and the animations fill one cell of the temporary tier, and each goes once into its
// movable cell. The store then takes the cells whole (servers_sheets.c)
#include "servers_sheets_internal.h"

#include "../../../../includes/command_line/command_line_base_calls.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../includes/servers/servers_internal.h"
#include "../builds/builds.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The work of a bake, in one cell of the temporary tier. It holds the sheet as reddo2d makes it, and the sheet as the
// store takes it. A page that finds no cell marks the bake as lost
typedef struct
{
    Reddo2dSheet sheet;
    CliSheetMade made;
    int lost;
} SheetsBake;

// A page of the bake copied into a movable cell of its own, with its size
static void bake_page_put(void *context, unsigned int page, const Raster *raster)
{
    SheetsBake *const bake = (SheetsBake *)context;
    const size_t bytes = (size_t)raster->width * raster->height * sizeof(Color);
    const CarcerMovableEntry *const cell =
        (page < REDDO2D_PAGES) ? g_platform_guard->movable_buf_alloc(bytes, g_servers_owner) : NULL;
    if (cell == NULL)
    {
        bake->lost = 1;
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0u, .src = raster->pixels, .bytes = bytes});
    CliSheetHead *const head = &bake->made.head;
    bake->made.pages[page] = cell;
    head->page_width[page] = raster->width;
    head->page_height[page] = raster->height;
    head->pages = (page + 1u > head->pages) ? page + 1u : head->pages;
}

// The animation `at` of the skeleton, with its first frame and its count of frames from the atlas
static CliSheetSpan bake_span(const Reddo2dSheet *sheet, unsigned int at)
{
    const Reddo2dAnimation *const animation = &sheet->skeleton.animations[at];
    char name[2u * REDDO2D_CHAIN_BYTES];
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, sheet->skeleton.name);
    mmgr_line_ch(&named, '.');
    mmgr_line_put(&named, animation->name);
    (void)mmgr_line_finish(&named);
    unsigned int count = 0u;
    const unsigned int first = EMBED_CALL(reddo2d_atlas.frames, Reddo2dAtlasCfg, .atlas_read = &sheet->atlas,
                                          .name = name, .count_out = &count);
    CliSheetSpan span = {.line = animation->line,
                         .end_line = animation->end_line,
                         .first = first,
                         .frames = (first != REDDO2D_NONE) ? count : 0u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = span.name, .src = animation->name, .bytes = sizeof(span.name));
    return span;
}

// The frames of the atlas of the sheet, its animations, the bones and the outlines of each frame, and its head. Each
// table fills a cell of the temporary tier, and goes once into its movable cell. The bones and the outlines of a frame
// come from its place in the bake, and go at its place in the atlas. 1, or 0 where the call finds no cell
static int bake_kept(SheetsBake *bake)
{
    const Reddo2dSheet *const sheet = &bake->sheet;
    const Reddo2dAtlas *const atlas = &sheet->atlas;
    CliSheetMade *const made = &bake->made;
    const unsigned int bones_count = (sheet->bones != NULL) ? sheet->skeleton.count.bones : 0u;
    const size_t frames_bytes = (size_t)atlas->regions_count * sizeof(CliSheetFrame);
    const size_t spans_bytes = (size_t)sheet->skeleton.count.animations * sizeof(CliSheetSpan);
    const size_t bones_bytes = (size_t)atlas->regions_count * bones_count * sizeof(Reddo2dBakeBone);
    const int outlined = sheet->outlines != NULL;
    const size_t records = outlined ? (size_t)sheet->outline_count * sizeof(Reddo2dBakeOutline) : 0u;
    const size_t places = outlined ? (size_t)sheet->outline_room * 2u * sizeof(float) : 0u;
    const size_t outlines_bytes = (size_t)atlas->regions_count * (records + places);
    unsigned char *const laid = g_platform_guard->temporary_buf_alloc(
        frames_bytes + spans_bytes + bones_bytes + outlines_bytes + 8u, g_servers_owner);
    made->frames = (frames_bytes != 0u) ? g_platform_guard->movable_buf_alloc(frames_bytes, g_servers_owner) : NULL;
    made->spans = (spans_bytes != 0u) ? g_platform_guard->movable_buf_alloc(spans_bytes, g_servers_owner) : NULL;
    made->bones = (bones_bytes != 0u) ? g_platform_guard->movable_buf_alloc(bones_bytes, g_servers_owner) : NULL;
    made->outlines =
        (outlines_bytes != 0u) ? g_platform_guard->movable_buf_alloc(outlines_bytes, g_servers_owner) : NULL;
    if ((laid == NULL) || ((frames_bytes != 0u) && (made->frames == NULL)) ||
        ((spans_bytes != 0u) && (made->spans == NULL)) || ((bones_bytes != 0u) && (made->bones == NULL)) ||
        ((outlines_bytes != 0u) && (made->outlines == NULL)))
    {
        g_platform_guard->buf_release(laid, g_servers_owner);
        return 0;
    }
    CliSheetFrame *const frames = (CliSheetFrame *)(void *)laid;
    Reddo2dBakeBone *const bones = (Reddo2dBakeBone *)(void *)(laid + frames_bytes + spans_bytes);
    const size_t frame_bones = (size_t)bones_count * sizeof(Reddo2dBakeBone);
    unsigned char *const outlines = laid + frames_bytes + spans_bytes + bones_bytes;
    for (unsigned int at = 0u; at < atlas->regions_count; at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &atlas->regions[at];
        frames[at] = (CliSheetFrame){region->page,   region->x,        region->y,        region->width,
                                     region->height, region->offset_x, region->offset_y, region->duration};
        if (bones_count != 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bones + ((size_t)at * bones_count),
                       .src = sheet->bones + ((size_t)region->frame * bones_count), .bytes = frame_bones);
        }
        if (outlines_bytes != 0u)
        {
            unsigned char *const block = outlines + ((size_t)at * (records + places));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block,
                       .src = sheet->outlines + ((size_t)region->frame * sheet->outline_count), .bytes = records);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block + records,
                       .src = sheet->places + ((size_t)region->frame * 2u * sheet->outline_room), .bytes = places);
        }
    }
    CliSheetSpan *const spans = (CliSheetSpan *)(void *)(laid + frames_bytes);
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

// The diagnostics of the mark `mark` onto `out`: none where the bake reads whole, else the refusal across its line.
// A refusal of the art names the art. A refusal with no line is at the first line
static void bake_diagnostics(VerbaLinea *out, const CliSheetMark *mark)
{
    if (mark->answer == REDDO2D_READ)
    {
        mmgr_line_put(out, "[]");
        return;
    }
    char message[2u * REDDO2D_CHAIN_BYTES + 128u];
    VerbaLinea said = {message, sizeof(message), 0ULL};
    if (mark->step == REDDO2D_SHEET_ART)
    {
        mmgr_line_put(&said, mark->images);
        mmgr_line_put(&said, ": ");
    }
    mmgr_line_put(&said, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = mark->answer));
    const unsigned int line = (mark->line != 0u) ? mark->line - 1u : 0u;
    // the message is far shorter than an unsigned int counts
    CliBuildFinding finding = {.from = {line, 0u},
                               .to = {line + 1u, 0u},
                               .severity = 1u,
                               .code = "reddo2d",
                               .message_size = mmgr_line_ok(&said) ? (unsigned int)said.at : 0u};
    const CliBuildFindings found = {.finding = &finding, .count = 1u, .finding_capacity = 1u, .text = message};
    EMBED_CALL(cli_builds_table.build_findings_write, CliBuildsCfg, .out = out, .found_read = &found);
}

// The path `path` from the top of the tree `root`, after the slash that follows the root. The whole path where it is
// not inside the root, or where the root is NULL
static const char *bake_relative(const char *root, const char *path)
{
    if (root == NULL)
    {
        return path;
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = root, .cap = PATH_MAX_LEN);
    const int inside = (length != 0u) &&
                       EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN, .other = root) &&
                       ((path[length] == '/') || (path[length] == '\\'));
    return inside ? path + length + 1u : path;
}

// The sheet of the text made into the work `bake`, from the folder of the skeleton, with its mark and its head. The
// cells of reddo2d go back before the call returns, and the cells of the store stay in the work
static void bake_made(const CliServersSheetsCfg *args, SheetsBake *bake, const char *folder)
{
    CliSheetMade *const made = &bake->made;
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    // the size is under CLI_SHEETS_TEXT, as checked, and fits an unsigned int
    unsigned int answer = (args->size < CLI_SHEETS_TEXT) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
    answer =
        (answer == REDDO2D_READ)
            ? EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = args->text, .length = (unsigned int)args->size,
                         .folder = folder, .page_side = REDDO2D_BAKE_SIDE, .budget = CLI_SHEETS_BUDGET, .bones = 1u,
                         .setup = 1u, .page_put = bake_page_put, .context = bake, .sheet = &bake->sheet,
                         .owner = g_servers_owner, .line_out = &line, .step_out = &step)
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
    if (answer != REDDO2D_READ)
    {
        cli_servers_sheets_released(made);
        made->head.pages = 0u;
        VerbaLinea refusal = {made->head.refusal, sizeof(made->head.refusal), 0ULL};
        EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &bake->sheet,
                   .path = bake_relative(args->root, args->path), .answer = answer, .line = line, .step = step,
                   .text_out = &refusal);
        // a refusal is far shorter than an unsigned int counts
        made->head.refusal_length = mmgr_line_ok(&refusal) ? (unsigned int)refusal.at : 0u;
    }
}

// whether the mark `had` holds the digest `digest`, and art whose stamp is the stamp of the disk now
static int bake_same(const CliSheetMark *had, const unsigned char *digest, const char *folder)
{
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = had->digest, .other = digest, .bytes = BLAKE3_BYTES) != 0)
    {
        return 0;
    }
    Reddo2dArtStamp now = {0};
    (void)EMBED_CALL(reddo2d_art.stamp, Reddo2dArtCfg, .folder = folder, .images = had->images, .stamp_out = &now);
    return (now.newest == had->stamp.newest) && (now.count == had->stamp.count);
}

void cli_servers_sheets_baked(const CliServersSheetsCfg *args)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned char digest[BLAKE3_BYTES];
    blake3(args->text, args->size, digest);
    CliSheetMark had;
    if (cli_servers_sheets_marked(key, &had) && bake_same(&had, digest, folder))
    {
        bake_diagnostics(args->out, &had);
        return;
    }
    SheetsBake *const bake = g_platform_guard->temporary_buf_alloc(sizeof(SheetsBake), g_servers_owner);
    if (bake == NULL)
    {
        const CliSheetMark lost = {.answer = REDDO2D_NO_CELL};
        bake_diagnostics(args->out, &lost);
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bake, .val = 0u, .bytes = sizeof(SheetsBake));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bake->made.mark.digest, .src = digest, .bytes = BLAKE3_BYTES);
    bake_made(args, bake, folder);
    bake_diagnostics(args->out, &bake->made.mark);
    (void)cli_servers_sheets_put(key, args->run, &bake->made);
    g_platform_guard->buf_release(bake, g_servers_owner);
}
