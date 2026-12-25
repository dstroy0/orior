// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_export.c: the word `export` of r2d. `r2d export <skeleton> <folder> <export> [--clean]` exports a skeleton as the
// command line of Spine does (export.h). The export is `json`, `json+pack`, `binary` or `binary+pack`. Else it is the
// path of a settings file that Save of the Export dialog gives (export_settings.h).
//
// The word opens no window. A refusal goes to the standard error as a compiler gives a fault: the path, the line and
// the reason. The path is that of the settings for a refusal of the settings
#include "../../includes/command_line/command_line_base_calls.h"
#include "../../includes/reddo/reddo2d/export.h"
#include "r2d.h"

// the owner of the cells of the export, the owner of r2d
#define R2D_EXPORT_OWNER g_r2d_owner

// A word of an export: its text, its format, and 1 where it packs an atlas
typedef struct
{
    const char *word;
    unsigned int format;
    unsigned int pack;
} R2dExportWord;

static const R2dExportWord s_words[] = {
    {"json", REDDO2D_FORMAT_JSON, 0u},
    {"json+pack", REDDO2D_FORMAT_JSON, 1u},
    {"binary", REDDO2D_FORMAT_BINARY, 0u},
    {"binary+pack", REDDO2D_FORMAT_BINARY, 1u},
};
// the bytes of the warnings of an export at most
#define R2D_EXPORT_NOTES 1048576u
#define R2D_EXPORT_WORDS (sizeof(s_words) / sizeof(s_words[0]))

// 1 where the word `one` is `other`
static int export_word_is(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = PATH_MAX_LEN) != 0;
}

// The settings of the export `word` into `settings`: those of a word of the table, or those of the file at the path
// `word`. The answer is REDDO2D_READ, or a refusal of the file at the line in `line_out`
static unsigned int export_settings_read(const char *word, Reddo2dExportSettings *settings, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < R2D_EXPORT_WORDS; at += 1u)
    {
        if (export_word_is(word, s_words[at].word))
        {
            EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = settings,
                       .format = s_words[at].format);
            settings->pack = s_words[at].pack;
            return REDDO2D_READ;
        }
    }
    char *text = NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = EMBED_CALL(r2d_file_read, R2dFileCfg, .path = word, .text_out = &text, .got_out = &got);
    // the text is under 64 MiB, as the read checks, and fits an unsigned int
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_export_settings.read, Reddo2dExportSettingsCfg, .text = text,
                                                   .length = (unsigned int)got, .settings = settings,
                                                   .owner = R2D_EXPORT_OWNER, .line_out = line_out)
                                      : answer;
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, R2D_EXPORT_OWNER);
    }
    return answer;
}

// The refusal `answer` of the step `step` at the line `line` of the file at `path` said. The answer is 1
static int export_refused(const char *path, const Reddo2dSheet *sheet, unsigned int answer, unsigned int line,
                          unsigned int step)
{
    char said[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    VerbaLinea refusal = mmgr_line_over(said, sizeof(said));
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = (Reddo2dSheet *)sheet, .path = path,
               .answer = answer, .line = line, .step = step, .text_out = &refusal);
    mmgr_line_ch(&refusal, '\n');
    (void)mmgr_line_finish(&refusal);
    EMBED_CALL(r2d_said, R2dCfg, .text = said);
    return 1;
}

// Each warning of the export on the text `notes` said for the file at `path`, a line each. A warning is a line
// `<line>: <text>` (export.h)
static void export_warned(const char *path, PlatformText *notes)
{
    const char *const bytes = platform_text_bytes(notes);
    const size_t size = (bytes != NULL) ? (size_t)platform_text_size(notes) : 0u;
    size_t at = 0u;
    while (at < size)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = bytes + at, .cap = size - at, .byte = '\n');
        // the end lies inside the text, at or after the start of the line
        const size_t length = (end != NULL) ? (size_t)(end - (bytes + at)) : (size - at);
        char said[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
        VerbaLinea line = mmgr_line_over(said, sizeof(said));
        mmgr_line_put(&line, path);
        mmgr_line_ch(&line, ':');
        const size_t digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = bytes + at, .cap = length, .other = "0123456789");
        (void)mmgr_line_put_n(&line, bytes + at, digits);
        mmgr_line_put(&line, ": warning");
        (void)mmgr_line_put_n(&line, bytes + at + digits, length - digits);
        mmgr_line_ch(&line, '\n');
        (void)mmgr_line_finish(&line);
        EMBED_CALL(r2d_said, R2dCfg, .text = said);
        at += length + 1u;
    }
}

// The skeleton at `path` exported by `settings` into the folder `out`, made where it is not there. The answer is 0, or
// 1 for a refusal
static int export_written(const char *path, const char *out, const Reddo2dExportSettings *settings)
{
    // a run of r2d exports one skeleton
    static Reddo2dSheet s_sheet;
    char *text = NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = EMBED_CALL(r2d_file_read, R2dFileCfg, .path = path, .text_out = &text, .got_out = &got);
    answer = ((answer == REDDO2D_READ) && !platform_folders_made(out, 0755u)) ? REDDO2D_UNWRITTEN : answer;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        folder[0u] = '.';
        folder[1u] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    char name[REDDO2D_CHAIN_BYTES];
    const int named = EMBED_CALL(r2d_path_stemmed, R2dPathCfg, .path = path, .name_out = name);
    PlatformText notes;
    platform_text_begun(&notes, R2D_EXPORT_NOTES, (unsigned int)R2D_EXPORT_OWNER->place, PLATFORM_TIER_MOVABLE);
    // the text is under 64 MiB, as the read checks, and fits an unsigned int
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_export.ran, Reddo2dExportCfg, .text = text, .length = (unsigned int)got,
                              .folder = folder, .out = out, .settings_read = settings, .project = named ? name : NULL,
                              .skin = REDDO2D_NONE, .sheet = &s_sheet, .owner = R2D_EXPORT_OWNER, .line_out = &line,
                              .step_out = &step, .notes_out = &notes)
                 : answer;
    export_warned(path, &notes);
    platform_text_ended(&notes);
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, R2D_EXPORT_OWNER);
    }
    return (answer == REDDO2D_READ) ? 0 : export_refused(path, &s_sheet, answer, line, step);
}

int r2d_exported(const R2dWordsCfg *args)
{
    const int cleans = (args->count == 6) && export_word_is(args->words[5], "--clean");
    if ((args->count != 5) && !cleans)
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.export-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 2;
    }
    // a run of r2d exports by one settings file
    static Reddo2dExportSettings s_settings;
    static const Reddo2dSheet s_none;
    unsigned int line = 0u;
    const unsigned int answer = export_settings_read(args->words[4], &s_settings, &line);
    if (answer != REDDO2D_READ)
    {
        return export_refused(args->words[4], &s_none, answer, line, REDDO2D_SHEET_SKELETON);
    }
    s_settings.clean = cleans ? 1u : s_settings.clean;
    return export_written(args->words[2], args->words[3], &s_settings);
}
