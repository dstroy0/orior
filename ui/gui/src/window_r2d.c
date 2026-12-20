// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_r2d.c: r2d, the skeleton editor and the game editor of reddo2d, started on a file. R2d is a program of its
// own with its own window. It reads and writes the file itself, and keeps its own undo. Tab starts it beside the
// program of tab and lets it go: no link joins the two
#include "../../../includes/messages/messages.h"
#include "window_internal.h"

// The path of r2d, beside the program of tab, into `path`, sized for PATH_MAX_LEN. 1, or 0 where it does not fit
static int window_r2d_program(char *path)
{
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = path,
                    .capacity_bytes = PATH_MAX_LEN))
    {
        return 0;
    }
    const unsigned long long folder =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}), .set = "/\\");
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    line.at = folder;
    mmgr_line_put(&line, "r2d");
    mmgr_line_put(&line, g_system_facts.program_end);
    return mmgr_line_finish(&line) != 0ULL;
}

int window_r2d_started(const GuiWindowCtx *args)
{
    const char *const root = command_line_root();
    char program[PATH_MAX_LEN];
    // r2d opens at the width of the window of tab
    char pixels[16];
    VerbaLinea wide = mmgr_line_over(pixels, sizeof(pixels));
    mmgr_line_decimal(&wide, args->window->frame.width, 1u);
    (void)mmgr_line_finish(&wide);
    const PlatformSetting settings[2u] = {{"ORIOR_ROOT", root}, {"ORIOR_R2D_WIDTH", pixels}};
    const char *const words[3u] = {program, args->name, NULL};
    unsigned int id = 0u;
    // r2d starts outside the job of tab, which ends each process in it, and thus r2d runs on after tab lets it go
    const int started = (root != NULL) && window_r2d_program(program) &&
                        EMBED_CALL(words_id_internal.started_outside, WordsIdCtx, .words = words, .id = &id,
                                   .settings = settings, .count = 2u);
    if (!started)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.cannot-open-file"), .failed = 1});
    }
    return started;
}
