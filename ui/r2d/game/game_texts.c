// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_texts.c: the calls of game_texts.h, with the steps that only they take
#include "game_texts.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

static unsigned long long texts_serial(const char *root, const char *path);
static unsigned long long texts_beside(const char *root, const char *path, const char *name);

int game_texts_key(const GameTextsCfg *args)
{
    char full[PATH_MAX_LEN];
    if ((args->root == NULL) || !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                            .path = args->path, .full = full, .capacity = sizeof(full)))
    {
        return 0;
    }
    char relative[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = full, .root = args->root, .relative_out = relative);
    VerbaLinea key = mmgr_line_over(args->key_out, GAME_TEXTS_KEY_BYTES);
    mmgr_line_put(&key, VIEW_KEY_HEAD);
    mmgr_line_put(&key, relative);
    return mmgr_line_finish(&key) != 0u;
}

int game_texts_opened(const GameTextsCfg *args)
{
    DocumentMarks marks;
    if (!EMBED_CALL(game_texts_key, GameTextsCfg, .path = args->path, .root = args->root, .key_out = args->key_out))
    {
        return 0;
    }
    if (document_marks(args->key_out, &marks))
    {
        return 1;
    }
    const size_t head = sizeof(VIEW_KEY_HEAD) - 1u;
    const int shown = editor_view_displayed();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const int opened =
        view_file_open(args->root, args->key_out + head, GAME_TEXTS_VIEW_ROWS, GAME_TEXTS_VIEW_COLUMNS, NULL, &err_msg);
    if (shown >= 0)
    {
        // the place of a view on display is not negative, as checked
        view_show(&(ViewAtCfg){.at = (unsigned int)shown});
    }
    return opened >= 0;
}

// the serial of the view of the file at the whole path `path` under the top `root`, 0 where no view of it is open
static unsigned long long texts_serial(const char *root, const char *path)
{
    char key[GAME_TEXTS_KEY_BYTES];
    DocumentMarks marks;
    return (EMBED_CALL(game_texts_key, GameTextsCfg, .path = path, .root = root, .key_out = key) &&
            document_marks(key, &marks))
               ? marks.serial
               : 0ULL;
}

// The serial of the view of the file `name` beside the file at the whole path `path` under the top `root`. It is 0
// where no view of it is open
static unsigned long long texts_beside(const char *root, const char *path, const char *name)
{
    char beside[REDDO2D_MAP_PATH_BYTES];
    return (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = path, .name = name, .path_out = beside) ==
            REDDO2D_READ)
               ? texts_serial(root, beside)
               : 0ULL;
}

// The serials of the views of the files of the play `play_read` under the top `root` into `serials`, in the order
// that the play reads them. A kept refusal `refused` gives the serial of the file of the refusal alone
void game_texts_serials(const GameTextsCfg *args, GameTextsSerials *serials)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = serials, .val = 0, .bytes = sizeof(*serials));
    if (args->refused[0] != '\0')
    {
        serials->refused = texts_serial(args->root, args->refused);
        return;
    }
    const Reddo2dPlay *const play = args->play_read;
    const Reddo2dGame *const game = &play->game;
    for (unsigned int file = 0u; file < game->count.atlases; file += 1u)
    {
        serials->atlases[file] = texts_beside(args->root, play->game_path, game->atlases[file].path);
    }
    for (unsigned int file = 0u; file < game->count.maps; file += 1u)
    {
        char map[REDDO2D_MAP_PATH_BYTES];
        if (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = play->game_path, .name = game->maps[file].path,
                       .path_out = map) != REDDO2D_READ)
        {
            continue;
        }
        serials->maps[file] = texts_serial(args->root, map);
        const Reddo2dMap *const read = &play->maps[file];
        for (unsigned int at = 0u; at < read->tilesets_count; at += 1u)
        {
            serials->tilesets[file][at] = (read->tilesets[at].source[0] != '\0')
                                              ? texts_beside(args->root, map, read->tilesets[at].source)
                                              : 0ULL;
        }
    }
}
