// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_bake.c: the word `bake` of r2d. `r2d bake <skeleton|game> <folder>` writes the sheet of a skeleton of reddo2d into
// the folder, or the sheet of each skeleton that a game of reddo2d names. It opens no window. A refusal goes to the
// standard error as a compiler gives a fault: the path, the line and the reason
#include "../../includes/command_line/command_line_base_calls.h"
#include "../../includes/reddo/reddo2d/answer.h"
#include "../../includes/reddo/reddo2d/game.h"
#include "../../includes/reddo/reddo2d/sheet.h"
#include "r2d.h"

// the owner of the cells of the bake, the owner of r2d
#define R2D_BAKE_OWNER g_r2d_owner

// the line of a refusal, which holds a path, a line and a reason
static char s_refusal[PATH_MAX_LEN + ERR_MSG_MAX_LEN];

// the refusal in `refusal` said with the end of a line
static void bake_refusal_said(VerbaLinea *refusal)
{
    mmgr_line_ch(refusal, '\n');
    (void)mmgr_line_finish(refusal);
    EMBED_CALL(r2d_said, R2dCfg, .text = s_refusal);
}

// The file at `path` read once into a temporary cell at its size, into `text_out` with its bytes in `got_out`. The
// answer is REDDO2D_READ, REDDO2D_UNREAD for a file that does not read, REDDO2D_TOO_LARGE past 64 MiB, or
// REDDO2D_NO_CELL. The caller gives back the cell where it is not NULL
static unsigned int bake_file_read(const char *path, char **text_out, unsigned long long *got_out)
{
    unsigned long long size = 0ULL;
    unsigned int answer = !platform_file_size(path, &size) ? REDDO2D_UNREAD
                          : (size >= REDDO2D_FILE_BYTES)   ? REDDO2D_TOO_LARGE
                                                           : REDDO2D_READ;
    // a file below REDDO2D_FILE_BYTES has a size that a size_t holds
    char *const text = (answer == REDDO2D_READ)
                           ? g_platform_guard->temporary_buf_alloc((size_t)size + 1u, R2D_BAKE_OWNER)
                           : NULL;
    answer = ((answer == REDDO2D_READ) && (text == NULL)) ? REDDO2D_NO_CELL : answer;
    answer = ((answer == REDDO2D_READ) && !platform_file_read(path, text, size, got_out)) ? REDDO2D_UNREAD : answer;
    *text_out = text;
    return answer;
}

// The sheet of the skeleton at `path` written into the folder `out`, made where it is not there. Each page is a PNG
// beside the atlas. The answer is 0, or 1 for a refusal
static int bake_skeleton_written(const char *path, const char *out)
{
    // the sheet holds REDDO2D_PAGES pages inline, too large for the stack, and a run of r2d makes one sheet at a time
    static Reddo2dSheet s_sheet;
    char *text = NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = bake_file_read(path, &text, &got);
    answer = ((answer == REDDO2D_READ) && !platform_folders_made(out, 0755u)) ? REDDO2D_UNWRITTEN : answer;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        folder[0u] = '.';
        folder[1u] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    // the text is under 64 MiB, as checked, and fits an unsigned int
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_sheet.written, Reddo2dSheetCfg, .text = text, .length = (unsigned int)got,
                              .folder = folder, .page_side = REDDO2D_BAKE_SIDE, .sheet = &s_sheet,
                              .owner = R2D_BAKE_OWNER, .line_out = &line, .step_out = &step, .out = out)
                 : answer;
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, R2D_BAKE_OWNER);
    }
    if (answer == REDDO2D_READ)
    {
        return 0;
    }
    VerbaLinea refusal = mmgr_line_over(s_refusal, sizeof(s_refusal));
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &s_sheet, .path = path, .answer = answer,
               .line = line, .step = step, .text_out = &refusal);
    bake_refusal_said(&refusal);
    return 1;
}

// The refusal of the game at `path` said. It gives the path, the line where it is not 0, and the reason of the answers
// table of game_format.md. The answer is 1
static int bake_game_refused(const char *path, unsigned int line, unsigned int answer)
{
    VerbaLinea refusal = mmgr_line_over(s_refusal, sizeof(s_refusal));
    mmgr_line_put(&refusal, path);
    if (line != 0u)
    {
        mmgr_line_ch(&refusal, ':');
        mmgr_line_decimal(&refusal, line, 1u);
    }
    mmgr_line_put(&refusal, ": ");
    mmgr_line_put(&refusal, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
    bake_refusal_said(&refusal);
    return 1;
}

// 1 where the name `name` ends in `.skeleton` after a name of its own
static int bake_skeleton_named(const char *name)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PATH_MAX_LEN);
    return (length > 9u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name + length - 9u, .other = ".skeleton",
                                       .cap = PATH_MAX_LEN);
}

// 1 where the name `name` ends in `.game` after a name of its own
static int bake_game_named(const char *name)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PATH_MAX_LEN);
    return (length > 5u) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name + length - 5u, .other = ".game", .cap = PATH_MAX_LEN);
}

// Each skeleton that an atlas of the game at `path` names, baked into the folder `out`. The game reads whole into a
// temporary cell, which the call gives back. An atlas that names a `.atlas` file is a sheet already, and the call
// passes it. Each skeleton bakes, though one before it refuses. The answer is 0, or 1 where one refuses
static int bake_game_written(const char *path, const char *out)
{
    char *text = NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = bake_file_read(path, &text, &got);
    Reddo2dGameCounts counts;
    // the text is under REDDO2D_FILE_BYTES, as the read checked, and fits an unsigned int
    const unsigned int length = (unsigned int)got;
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length,
                                                   .counts_out = &counts)
                                      : answer;
    const unsigned long long bytes =
        (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) : 0ULL;
    // the bytes of the tables are under the bound of the game, which a size_t holds
    void *const cell =
        (answer == REDDO2D_READ) ? g_platform_guard->temporary_buf_alloc((size_t)bytes, R2D_BAKE_OWNER) : NULL;
    answer = ((answer == REDDO2D_READ) && (cell == NULL)) ? REDDO2D_NO_CELL : answer;
    Reddo2dGame game;
    unsigned int line = 0u;
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = cell, .game = &game);
        answer = EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length, .game = &game,
                            .owner = R2D_BAKE_OWNER, .line_out = &line);
    }
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, R2D_BAKE_OWNER);
    }
    if (answer != REDDO2D_READ)
    {
        if (cell != NULL)
        {
            g_platform_guard->buf_release(cell, R2D_BAKE_OWNER);
        }
        return bake_game_refused(path, line, answer);
    }
    char folder[PATH_MAX_LEN];
    const int parent = EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder);
    int code = 0;
    for (unsigned int at = 0u; at < game.count.atlases; at += 1u)
    {
        const Reddo2dGameFile *const named = &game.atlases[at];
        char skeleton[PATH_MAX_LEN];
        VerbaLinea joined = mmgr_line_over(skeleton, PATH_MAX_LEN);
        mmgr_line_put(&joined, parent ? folder : ".");
        mmgr_line_ch(&joined, '/');
        mmgr_line_put(&joined, named->path);
        const int whole = mmgr_line_finish(&joined) != 0ULL;
        if (!whole)
        {
            code |= bake_game_refused(path, named->line, REDDO2D_TEXT_LONG);
        }
        else if (bake_skeleton_named(skeleton))
        {
            code |= bake_skeleton_written(skeleton, out);
        }
    }
    g_platform_guard->buf_release(cell, R2D_BAKE_OWNER);
    return code;
}

int r2d_baked(const R2dWordsCfg *args)
{
    if (args->count != 4)
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.bake-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 2;
    }
    return bake_game_named(args->words[2]) ? bake_game_written(args->words[2], args->words[3])
                                           : bake_skeleton_written(args->words[2], args->words[3]);
}
