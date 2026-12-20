// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_texts.c: the texts of the files of a game in the game editor (game_texts.h). The key of a view starts with the
// head of a key. Then comes the path of its file from the top of the tree, as view_files.c makes it. The top of the
// tree comes from the whole path of the game and the key of its view.
//
// The serials have the shape of the tables of the play. There is one for each atlas, one for each map, and one for
// each tileset of each map. A view that is not open gives the serial 0
#include "game_texts.h"

#include "../../../../includes/command_line/command_line_base_calls.h"
#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/system_calls/query_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The serial of the view of each text file of a play. These are each atlas, each map, each tileset of each map, and
// the file of a refusal
typedef struct
{
    unsigned long long atlases[REDDO2D_MAPS];
    unsigned long long maps[REDDO2D_MAPS];
    unsigned long long tilesets[REDDO2D_MAPS][REDDO2D_MAP_TILESETS];
    unsigned long long refused;
} GameTextsSerials;

// The texts of the editor: the top of the tree and whether the editor found it. Then the serials of the last read, and
// the path of its refusal, empty where the play runs
typedef struct
{
    char root[PATH_MAX_LEN];
    unsigned int rooted;
    GameTextsSerials kept;
    char refused[PATH_MAX_LEN];
} GameTexts;

static GameTexts s_texts = {.rooted = 0u};

// the bytes that part the folders of a path
static const char s_separators[] = "/\\";

void game_texts_begun(const GameTextsCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_texts.kept, .val = 0, .bytes = sizeof(s_texts.kept));
    s_texts.refused[0] = '\0';
    s_texts.rooted = 0u;
    char full[PATH_MAX_LEN];
    const size_t head = sizeof(VIEW_KEY_HEAD) - 1u;
    const size_t key_bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key, .cap = GAME_TEXTS_KEY_BYTES);
    if ((key_bytes <= head) || !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                           .path = args->path, .full = full, .capacity = sizeof(full)))
    {
        return;
    }
    const char *const relative = args->key + head;
    const size_t relative_bytes = key_bytes - head;
    const size_t full_bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = full, .cap = sizeof(full));
    if (full_bytes <= relative_bytes + 1u)
    {
        return;
    }
    // the top ends at the separator before the path of the game from the top
    const size_t top = full_bytes - relative_bytes - 1u;
    // Explicit cast reads the byte before the path of the game as the unsigned byte that chr seeks
    const int parted =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_separators, .cap = 2u, .byte = (uint8_t)full[top]) != NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_texts.root, .src = full, .bytes = top);
    s_texts.root[top] = '\0';
    char found[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = full, .root = s_texts.root, .relative_out = found);
    s_texts.rooted =
        (parted && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = found, .other = relative, .cap = sizeof(found))) ? 1u
                                                                                                                  : 0u;
}

int game_texts_key(const GameTextsCfg *args)
{
    char full[PATH_MAX_LEN];
    if ((s_texts.rooted == 0u) || !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                              .path = args->path, .full = full, .capacity = sizeof(full)))
    {
        return 0;
    }
    char relative[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = full, .root = s_texts.root, .relative_out = relative);
    VerbaLinea key = mmgr_line_over(args->key_out, GAME_TEXTS_KEY_BYTES);
    mmgr_line_put(&key, VIEW_KEY_HEAD);
    mmgr_line_put(&key, relative);
    return mmgr_line_finish(&key) != 0u;
}

int game_texts_opened(const GameTextsCfg *args)
{
    DocumentMarks marks;
    if (!EMBED_CALL(game_texts_key, GameTextsCfg, .path = args->path, .key_out = args->key_out))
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
    const int opened = view_file_open(s_texts.root, args->key_out + head, GAME_TEXTS_VIEW_ROWS, GAME_TEXTS_VIEW_COLUMNS,
                                      NULL, &err_msg);
    if (shown >= 0)
    {
        // the place of a view on display is not negative, as checked
        view_show(&(ViewAtCfg){.at = (unsigned int)shown});
    }
    return opened >= 0;
}

int game_texts_each(const char *path, void (*each)(const EachTextLengthCfg *args), void *context)
{
    char key[GAME_TEXTS_KEY_BYTES];
    return EMBED_CALL(game_texts_key, GameTextsCfg, .path = path, .key_out = key) &&
           EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = each, .context = context);
}

// the serial of the view of the file at the whole path `path`, 0 where no view of it is open
static unsigned long long texts_serial(const char *path)
{
    char key[GAME_TEXTS_KEY_BYTES];
    DocumentMarks marks;
    return (EMBED_CALL(game_texts_key, GameTextsCfg, .path = path, .key_out = key) && document_marks(key, &marks))
               ? marks.serial
               : 0ULL;
}

// the serial of the view of the file `name` beside the file at the whole path `path`, 0 where no view of it is open
static unsigned long long texts_beside(const char *path, const char *name)
{
    char beside[REDDO2D_MAP_PATH_BYTES];
    return (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = path, .name = name, .path_out = beside) ==
            REDDO2D_READ)
               ? texts_serial(beside)
               : 0ULL;
}

// The serials of the views of the files of `play` into `serials`, in the order that the play reads them. A kept
// refusal gives the serial of the file of the refusal alone
static void texts_serials(const Reddo2dPlay *play, GameTextsSerials *serials)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = serials, .val = 0, .bytes = sizeof(*serials));
    if (s_texts.refused[0] != '\0')
    {
        serials->refused = texts_serial(s_texts.refused);
        return;
    }
    const Reddo2dGame *const game = &play->game;
    for (unsigned int file = 0u; file < game->count.atlases; file += 1u)
    {
        serials->atlases[file] = texts_beside(play->game_path, game->atlases[file].path);
    }
    for (unsigned int file = 0u; file < game->count.maps; file += 1u)
    {
        char map[REDDO2D_MAP_PATH_BYTES];
        if (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = play->game_path, .name = game->maps[file].path,
                       .path_out = map) != REDDO2D_READ)
        {
            continue;
        }
        serials->maps[file] = texts_serial(map);
        const Reddo2dMap *const read = &play->maps[file];
        for (unsigned int at = 0u; at < read->tilesets_count; at += 1u)
        {
            serials->tilesets[file][at] =
                (read->tilesets[at].source[0] != '\0') ? texts_beside(map, read->tilesets[at].source) : 0ULL;
        }
    }
}

void game_texts_kept(const GameTextsCfg *args)
{
    s_texts.refused[0] = '\0';
    if (args->path != NULL)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_texts.refused, .src = args->path, .cap = PATH_MAX_LEN);
    }
    texts_serials(args->play_read, &s_texts.kept);
}

int game_texts_changed(const GameTextsCfg *args)
{
    GameTextsSerials now;
    texts_serials(args->play_read, &now);
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = &now, .other = &s_texts.kept, .bytes = sizeof(now)) != 0;
}
