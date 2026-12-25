// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export.c: the data export of a skeleton. The skeleton reads into the sheet of the caller, after Clean Up where the
// caller asks for it. The writer of Spine makes the data on a text of the movable tier. The files go out last
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet.h"
#include "export_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_write.h"
#include "statement.h"

// the bytes of the data at most
#define EXPORT_DATA_BYTES (256ULL << 20u)
// the bytes that Clean Up adds at most: new keys of the draw order in place of those that go
#define EXPORT_CLEAN_ADDS (1u << 16u)
// the ruleset of the version of Spine that the export writes
#define EXPORT_RULES "spine4_2"

unsigned int export_file_written(const Reddo2dExportCfg *args, const char *name, const char *end, const void *bytes,
                                 unsigned long long size)
{
    char path[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, args->out);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, end);
    if (mmgr_line_finish(&line) == 0u)
    {
        return REDDO2D_TEXT_LONG;
    }
    return platform_file_written(path, bytes, size) ? REDDO2D_READ : REDDO2D_UNWRITTEN;
}

// The place in the text of `args` where the line `number` begins, from 1. The line past the last begins at the end
static unsigned int export_line_place(const Reddo2dExportCfg *args, unsigned int number)
{
    unsigned int at = 0u;
    for (unsigned int line = 1u; (line < number) && (at < args->length); line += 1u)
    {
        at = statement_line(args->text, args->length, at).next;
    }
    return at;
}

// The text of `args` after Clean Up of each animation of the sheet, in a cell into `cell_out` with its bytes in
// `length_out`. The answer is REDDO2D_READ or REDDO2D_NO_CELL. The caller gives back a cell that is not NULL
static unsigned int export_cleaned(const Reddo2dExportCfg *args, char **cell_out, unsigned int *length_out)
{
    unsigned long long every[REDDO2D_ANIMATIONS / 64u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = every, .val = 0xffu, .bytes = sizeof(every));
    // a text of a skeleton is under 64 MiB, and twice its bytes fit a size
    const size_t room = (size_t)args->length + EXPORT_CLEAN_ADDS;
    char *const whole = g_platform_guard->temporary_buf_alloc(room, args->owner);
    char *const run = (whole != NULL) ? g_platform_guard->temporary_buf_alloc(room, args->owner) : NULL;
    unsigned int answer = (run != NULL) ? REDDO2D_READ : REDDO2D_NO_CELL;
    if (answer == REDDO2D_READ)
    {
        VerbaLinea out = mmgr_line_over(run, room);
        unsigned int places[2] = {0u, 0u};
        unsigned int gone = 0u;
        const int made =
            EMBED_CALL(reddo2d_dopesheet_clean.cleaned, Reddo2dDopesheetCfg, .skeleton_read = &args->sheet->skeleton,
                       .text = args->text, .length = args->length, .animations_read = every, .out = &out,
                       .places_out = places, .gone_out = &gone, .owner = args->owner);
        // with no key to delete, the text stays whole
        const unsigned int first = (gone != 0u) ? export_line_place(args, places[0]) : args->length;
        const unsigned int last = (gone != 0u) ? export_line_place(args, places[1]) : args->length;
        VerbaLinea line = mmgr_line_over(whole, room);
        mmgr_line_put_n(&line, args->text, first);
        mmgr_line_put_n(&line, run, (gone != 0u) ? out.at : 0ULL);
        mmgr_line_put_n(&line, args->text + last, args->length - last);
        // the text is under its room, which an unsigned int holds
        *length_out = (unsigned int)line.at;
        answer = (made && mmgr_line_ok(&line)) ? REDDO2D_READ : REDDO2D_NO_CELL;
        g_platform_guard->buf_release(run, args->owner);
    }
    *cell_out = whole;
    return answer;
}

// The skeleton of the sheet written onto `data` in the form of `args`, by the ruleset that comes with the program. The
// answer is REDDO2D_READ, or a refusal of the ruleset or of the writer
static unsigned int export_data_made(const Reddo2dExportCfg *args, PlatformText *data)
{
    Reddo2dRules rules;
    void *cell = NULL;
    unsigned int line = 0u;
    unsigned int answer = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = EXPORT_RULES, .rules = &rules,
                                     .owner = args->owner, .cell_out = &cell, .line_out = &line);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const Reddo2dSpineWriteCfg write = {.skeleton_read = &args->sheet->skeleton,
                                        .rules_read = &rules,
                                        .text_out = data,
                                        .pretty = args->pretty,
                                        .data_format = args->data_format,
                                        .essential = args->essential,
                                        .owner = args->owner,
                                        .line_out = args->line_out};
    answer = (args->form == REDDO2D_EXPORT_BINARY) ? reddo2d_spine_write.packed(&write)
                                                   : reddo2d_spine_write.written(&write);
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

// The skeleton of `args` read and exported onto `data`. Where `files` is 1, its pages and its data go to their files.
// The cells of the sheet stay for the caller. The answer is REDDO2D_READ or a refusal
static unsigned int export_sheet_made(const Reddo2dExportCfg *args, PlatformText *data, int files)
{
    Reddo2dSheet *const sheet = args->sheet;
    ExportImages found = {NULL, 0u};
    unsigned int answer =
        EMBED_CALL(reddo2d_sheet.read, Reddo2dSheetCfg, .text = args->text, .length = args->length, .sheet = sheet,
                   .owner = args->owner, .line_out = args->line_out, .step_out = args->step_out);
    const int imaged = (answer == REDDO2D_READ) && ((args->pack != 0u) || export_sizes_open(&sheet->skeleton));
    if (imaged)
    {
        *args->step_out = REDDO2D_SHEET_ART;
        answer = EMBED_CALL(reddo2d_art.read, Reddo2dArtCfg, .folder = args->folder, .images = sheet->skeleton.images,
                            .art = &sheet->art, .owner = args->owner, .line_out = args->line_out);
    }
    *args->step_out = (answer == REDDO2D_READ) ? REDDO2D_SHEET_BAKE : *args->step_out;
    answer = (imaged && (answer == REDDO2D_READ)) ? export_images_found(args, &found) : answer;
    answer = (answer == REDDO2D_READ) ? export_data_made(args, data) : answer;
    answer = ((answer == REDDO2D_READ) && files && (args->pack != 0u)) ? export_packed(args, &found) : answer;
    if ((answer == REDDO2D_READ) && files)
    {
        const char *const bytes = platform_text_bytes(data);
        const char *const end = (args->form == REDDO2D_EXPORT_BINARY) ? ".skel" : ".json";
        answer = (bytes != NULL) ? export_file_written(args, sheet->skeleton.name,
                                                       (args->extension != NULL) ? args->extension : end, bytes,
                                                       platform_text_size(data))
                                 : REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_bake.pose_ended, Reddo2dBakeCfg, .pose_bake = &sheet->pose_bake, .owner = args->owner);
    if (found.images != NULL)
    {
        g_platform_guard->buf_release(found.images, args->owner);
    }
    return answer;
}

unsigned int reddo2d_export_data(const Reddo2dExportCfg *args)
{
    PlatformText data;
    platform_text_begun(&data, EXPORT_DATA_BYTES, (unsigned int)args->owner->place, PLATFORM_TIER_MOVABLE);
    char *cleaned = NULL;
    Reddo2dExportCfg each = *args;
    unsigned int answer = REDDO2D_READ;
    if (args->clean != 0u)
    {
        answer = EMBED_CALL(reddo2d_sheet.read, Reddo2dSheetCfg, .text = args->text, .length = args->length,
                            .sheet = args->sheet, .owner = args->owner, .line_out = args->line_out,
                            .step_out = args->step_out);
        answer = (answer == REDDO2D_READ) ? export_cleaned(args, &cleaned, &each.length) : answer;
        each.text = cleaned;
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = args->sheet, .owner = args->owner);
    }
    answer = (answer == REDDO2D_READ) ? export_sheet_made(&each, &data, 1) : answer;
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = args->sheet, .owner = args->owner);
    if ((cleaned != NULL) && (answer != REDDO2D_READ) && (*args->line_out != 0u))
    {
        // the line of a refusal is a line of the text of the caller, which has each key
        platform_text_reset(&data);
        (void)export_sheet_made(args, &data, 0);
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = args->sheet, .owner = args->owner);
    }
    if (cleaned != NULL)
    {
        g_platform_guard->buf_release(cleaned, args->owner);
    }
    platform_text_ended(&data);
    return answer;
}

unsigned int reddo2d_export_ran(const Reddo2dExportCfg *args)
{
    const Reddo2dExportSettings *const settings = args->settings_read;
    Reddo2dExportCfg each = *args;
    if (settings->format <= REDDO2D_FORMAT_BINARY)
    {
        each.form = (settings->format == REDDO2D_FORMAT_BINARY) ? REDDO2D_EXPORT_BINARY : REDDO2D_EXPORT_JSON;
        each.clean = settings->clean;
        each.pack = settings->pack;
        each.pretty = settings->pretty != 0u;
        each.data_format = settings->data_format;
        each.essential = settings->nonessential == 0u;
        each.extension = settings->extension;
        return reddo2d_export_data(&each);
    }
    char out[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(out, sizeof(out));
    mmgr_line_put(&line, args->out);
    mmgr_line_ch(&line, '/');
    each.out = out;
    return (mmgr_line_finish(&line) != 0u) ? reddo2d_export_rendered(&each) : REDDO2D_TEXT_LONG;
}
