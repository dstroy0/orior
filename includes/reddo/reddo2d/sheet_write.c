// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sheet_write.c: a sheet written to the disk. Each page becomes a PNG in one cell at the bound of its size, as the bake
// gives it, and goes to its file. The normals and the mask of a page go to files beside it. The atlas then grows on a
// text of the movable tier, as each file of a run does. It goes to its file whole
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "answer.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "png_write.h"
#include "sheet.h"

// the bytes of the atlas text at most, for the most regions of an atlas
#define SHEET_ATLAS_BYTES (64ULL << 20u)

// A write of a sheet: its call, and the answer of the writes. The first write that fails stops each write after it
typedef struct
{
    const Reddo2dSheetCfg *args;
    unsigned int answer;
} SheetWrite;

// the ends of the files of the companions of a page, the normals and then the mask, as a scene names them (scene.c)
static const char *const s_companion_ends[REDDO2D_COMPANIONS] = {"_n.png", "_m.png"};

// The path of the file of the first `length` bytes of `name` and then `end`, in the folder `out`, into `path` of
// REDDO2D_ART_PATH bytes. 1, or 0 where it does not fit
static int sheet_path(const char *out, const char *name, unsigned long long length, const char *end, char *path)
{
    VerbaLinea line = {path, REDDO2D_ART_PATH, 0ULL};
    mmgr_line_put(&line, out);
    mmgr_line_ch(&line, '/');
    mmgr_line_put_n(&line, name, length);
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) ? 1 : 0;
}

// The raster `raster` of the bake written as a PNG. Its name is the first `length` bytes of the name that the atlas
// gives the page `page`, and then `end`
static void sheet_raster_written(SheetWrite *write, unsigned int page, unsigned long long length, const char *end,
                                 const Raster *raster)
{
    const Reddo2dSheetCfg *const args = write->args;
    char path[REDDO2D_ART_PATH];
    if ((write->answer != REDDO2D_READ) ||
        !sheet_path(args->out, args->sheet->atlas.pages[page].name, length, end, path))
    {
        write->answer = (write->answer != REDDO2D_READ) ? write->answer : REDDO2D_TEXT_LONG;
        return;
    }
    const unsigned long long bound =
        EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = raster->width, .height = raster->height);
    // the bound of a page is inside the bytes of a size, as the side of a page is
    unsigned char *const file =
        (bound != 0ULL) ? g_platform_guard->temporary_buf_alloc((embed_word)bound, args->owner) : EMBED_NULL;
    if (file == EMBED_NULL)
    {
        write->answer = REDDO2D_NO_CELL;
        return;
    }
    unsigned long long size = 0ULL;
    write->answer = EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = raster->width, .height = raster->height,
                               .raster = raster, .out = file, .room = bound, .size_out = &size, .owner = args->owner);
    if ((write->answer == REDDO2D_READ) && !platform_file_written(path, file, size))
    {
        write->answer = REDDO2D_UNWRITTEN;
    }
    g_platform_guard->buf_release(file, args->owner);
}

// the page `page` of the bake written under the name that the atlas gives it
static void sheet_page_written(void *context, unsigned int page, const Raster *raster)
{
    SheetWrite *const write = (SheetWrite *)context;
    const char *const name = write->args->sheet->atlas.pages[page].name;
    sheet_raster_written(write, page, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES),
                         "", raster);
}

// The companion `kind` of the page `page` written beside it. Its name is that of the page up to the dot of its
// extension, and then the end of the kind. The bake gives each page a name with that dot (bake_pack.c)
static void sheet_companion_written(void *context, unsigned int kind, unsigned int page, const Raster *raster)
{
    SheetWrite *const write = (SheetWrite *)context;
    const char *const name = write->args->sheet->atlas.pages[page].name;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    // the dot is inside the name, at or past its start
    sheet_raster_written(write, page, (dot != EMBED_NULL) ? (unsigned long long)(dot - name) : 0ULL,
                         s_companion_ends[kind], raster);
}

// The atlas of the sheet written into `<skeleton>.atlas`. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG for a path
// that does not fit, REDDO2D_NO_CELL, or REDDO2D_UNWRITTEN
static unsigned int sheet_atlas_written(const Reddo2dSheetCfg *args)
{
    char path[REDDO2D_ART_PATH];
    const char *const name = args->sheet->skeleton.name;
    if (!sheet_path(args->out, name, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES),
                    ".atlas", path))
    {
        return REDDO2D_TEXT_LONG;
    }
    PlatformText text;
    platform_text_begun(&text, SHEET_ATLAS_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = &args->sheet->atlas, .text_out = &text);
    const unsigned long long size = platform_text_size(&text);
    const char *const bytes = platform_text_bytes(&text);
    const unsigned int answer = (bytes == EMBED_NULL)
                                    ? REDDO2D_NO_CELL
                                    : (platform_file_written(path, bytes, size) ? REDDO2D_READ : REDDO2D_UNWRITTEN);
    platform_text_ended(&text);
    return answer;
}

void reddo2d_sheet_refusal_put(const Reddo2dSheetCfg *args)
{
    VerbaLinea *const text = args->text_out;
    const char *const path = args->path;
    if (args->step == REDDO2D_SHEET_ART)
    {
        // the folder of the path ends at its last slash of either kind, and a path holds none where it is a bare name
        const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
        const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '/');
        const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = '\\');
        const char *const last = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
        if (last != EMBED_NULL)
        {
            // the slash is inside the path, at or past its start
            mmgr_line_put_n(text, path, (unsigned long long)(last - path) + 1ULL);
        }
        mmgr_line_put(text, args->sheet->skeleton.images);
    }
    else
    {
        mmgr_line_put(text, path);
    }
    if (args->line != 0u)
    {
        mmgr_line_ch(text, ':');
        mmgr_line_decimal(text, args->line, 1u);
    }
    mmgr_line_put(text, ": ");
    mmgr_line_put(text, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = args->answer));
}

unsigned int reddo2d_sheet_written(const Reddo2dSheetCfg *args)
{
    SheetWrite write = {args, REDDO2D_READ};
    unsigned int answer =
        EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = args->text, .length = args->length,
                   .folder = args->folder, .page_side = args->page_side, .budget = args->budget,
                   .page_put = sheet_page_written, .companion_put = sheet_companion_written, .context = &write,
                   .sheet = args->sheet, .owner = args->owner, .line_out = args->line_out, .step_out = args->step_out);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    answer = (write.answer == REDDO2D_READ) ? sheet_atlas_written(args) : write.answer;
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = args->sheet, .owner = args->owner);
    return answer;
}
