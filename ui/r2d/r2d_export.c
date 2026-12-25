// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_export.c: the word `export` of r2d. `r2d export <skeleton> <folder> json[+pack]|binary[+pack] [--clean]` exports
// a skeleton as the command line of Spine does (export.h). It opens no window. A refusal goes to the standard error as
// a compiler gives a fault: the path, the line and the reason
#include "../../includes/command_line/command_line_base_calls.h"
#include "../../includes/reddo/reddo2d/export.h"
#include "r2d.h"

// the owner of the cells of the export, the owner of r2d
#define R2D_EXPORT_OWNER g_r2d_owner

// A word of an export: its text, its form, and 1 where it packs an atlas
typedef struct
{
    const char *word;
    unsigned int form;
    unsigned int pack;
} R2dExportWord;

static const R2dExportWord s_words[] = {
    {"json", REDDO2D_EXPORT_JSON, 0u},
    {"json+pack", REDDO2D_EXPORT_JSON, 1u},
    {"binary", REDDO2D_EXPORT_BINARY, 0u},
    {"binary+pack", REDDO2D_EXPORT_BINARY, 1u},
};
#define R2D_EXPORT_WORDS (sizeof(s_words) / sizeof(s_words[0]))

// 1 where the word `one` is `other`
static int export_word_is(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = PATH_MAX_LEN) != 0;
}

// The skeleton at `path` exported into the folder `out`, made where it is not there. The answer is 0, or 1 for a
// refusal
static int export_written(const char *path, const char *out, const R2dExportWord *word, unsigned int clean)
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
    // the text is under 64 MiB, as the read checks, and fits an unsigned int
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_export.data, Reddo2dExportCfg, .text = text, .length = (unsigned int)got,
                              .folder = folder, .out = out, .form = word->form, .clean = clean, .pack = word->pack,
                              .sheet = &s_sheet, .owner = R2D_EXPORT_OWNER, .line_out = &line, .step_out = &step)
                 : answer;
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, R2D_EXPORT_OWNER);
    }
    if (answer == REDDO2D_READ)
    {
        return 0;
    }
    char said[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    VerbaLinea refusal = mmgr_line_over(said, sizeof(said));
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &s_sheet, .path = path, .answer = answer,
               .line = line, .step = step, .text_out = &refusal);
    mmgr_line_ch(&refusal, '\n');
    (void)mmgr_line_finish(&refusal);
    EMBED_CALL(r2d_said, R2dCfg, .text = said);
    return 1;
}

int r2d_exported(const R2dWordsCfg *args)
{
    const int cleans = (args->count == 6) && export_word_is(args->words[5], "--clean");
    const R2dExportWord *word = NULL;
    for (unsigned int at = 0u; ((args->count == 5) || cleans) && (at < R2D_EXPORT_WORDS); at += 1u)
    {
        word = export_word_is(args->words[4], s_words[at].word) ? &s_words[at] : word;
    }
    if (word == NULL)
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.export-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 2;
    }
    return export_written(args->words[2], args->words[3], word, cleans ? 1u : 0u);
}
