// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_scene.c: the state of the Scene of each game in orior's folder (game/game_state.h). It has a key for each file of
// a game, as the bookmarks have one for each tree (ui/cli/src/editor/bookmarks.c). The first frame that shows the game
// puts the state back, and the end of r2d saves it
#include "game/game_state.h"
#include "r2d.h"

// the key of the state of a game in orior's folder, with the path of the game after it
#define SCENE_KEY "r2d.scene:"

// The key of the game of `r2d` into the `capacity` bytes of `key`, and orior's folder into `folder`. 1, or 0 where the
// path does not fit or there is no folder
static int scene_keyed(const R2d *r2d, char *key, size_t capacity, char *folder)
{
    VerbaLinea line = mmgr_line_over(key, capacity);
    mmgr_line_put(&line, SCENE_KEY);
    const size_t size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = r2d->path, .cap = PATH_MAX_LEN);
    for (size_t at = 0u; at < size;)
    {
        // the folders of the path have one separator between them, whichever of those of the system the root came with
        const size_t part = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = r2d->path + at, .cap = size - at,
                                       .other = g_system_facts.path_separators);
        mmgr_line_put_n(&line, r2d->path + at, part);
        at += part;
        if (at < size)
        {
            mmgr_line_put(&line, "/");
            at += 1u;
        }
    }
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
}

// the state of the key `key` in `folder` put into the open editor
static void scene_put(const char *folder, const char *key)
{
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    const unsigned long long size = state_entry_size(&(StateEntryCfg){.entries = &entries, .key = key});
    char *const text = ((size != STATE_NONE) && (size != 0ULL))
                           ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_view_owner)
                           : NULL;
    const char *const saved =
        (text != NULL)
            ? state_entry_value(&(StateEntryCfg){.entries = &entries, .key = key, .out = text, .capacity = size + 1ULL})
            : NULL;
    if (saved != NULL)
    {
        // a state has a line for each row of a tree, far inside 32 bits
        (void)EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = saved, .length = (unsigned int)size);
    }
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, g_view_owner);
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

void r2d_scene_begun(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // an empty text puts nothing back, and tells whether the editor shows its game
    if (!r2d->game || r2d->scene_begun || !EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = "", .length = 0u))
    {
        return;
    }
    r2d->scene_begun = 1;
    char folder[PATH_MAX_LEN];
    char key[PATH_MAX_LEN + sizeof(SCENE_KEY)];
    if (scene_keyed(r2d, key, sizeof(key), folder))
    {
        scene_put(folder, key);
        r2d->owed = 1;
    }
}

void r2d_scene_ended(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    char folder[PATH_MAX_LEN];
    char key[PATH_MAX_LEN + sizeof(SCENE_KEY)];
    // a state that never came back stays as orior's folder has it
    if (!r2d->game || !r2d->scene_begun || !scene_keyed(r2d, key, sizeof(key), folder))
    {
        return;
    }
    const unsigned long long room = EMBED_CALL(r2d_scene_state.room, R2dSceneStateCfg, .length = 0u);
    char *const text = g_platform_guard->temporary_buf_alloc(room, g_view_owner);
    if (text == NULL)
    {
        return;
    }
    VerbaLinea line = mmgr_line_over(text, room);
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if (EMBED_CALL(r2d_scene_state.written, R2dSceneStateCfg, .out = &line) && (mmgr_line_finish(&line) != 0ULL) &&
        !state_value_save(&(StateValueCfg){.folder = folder, .key = key, .value = text, .err_msg = &why}))
    {
        (void)mmgr_line_finish(&why);
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason);
    }
    g_platform_guard->buf_release(text, g_view_owner);
}
