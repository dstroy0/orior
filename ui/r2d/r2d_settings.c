// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_settings.c: the calls of r2d_settings.h, with the steps that only they take
#include "r2d_settings.h"
#include "../../includes/base/pool/pool.h"
#include "../../includes/base/system_calls/query_calls.h"
#include "../../includes/base/system_calls/system_calls.h"
#include "../../includes/graphics/raster/raster.h"
#include "../../includes/program/command_line/command_line_base.h"
#include "../../includes/program/command_line/commands.h"
#include "../../includes/program/machine/reach.h"
#include "../../includes/program/machine/report.h"
#include "../../includes/text/messages/messages.h"
#include "../../includes/text/text.h"
#include "../../includes/window/block.h"
#include "../../includes/window/chrome.h"
#include "../../includes/window/controls.h"
#include "../../includes/window/faces.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/hits.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/lights.h"
#include "../../includes/window/menubar.h"
#include "../../includes/window/pages.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/pointer.h"
#include "../../includes/window/preferences_view.h"
#include "../../includes/window/statusbar.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/window_ground.h"
#include "../../includes/window/work.h"
#include "console.h"
#include "game/game_editor.h"
#include "game/game_scene.h"
#include "r2d.h"
#include "r2d_started.h"
#include "r2d_text.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "skeleton/skeleton_editor_keys.h"
#include "skeleton/skeleton_ground.h"
#include "skeleton/skeleton_size.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// The keys of the view settings of the skeleton editor in orior's folder, in the order of R2D_SKELETON_SETTING_*
static const char *const s_spine_keys[R2D_SKELETON_SETTINGS] = {"spine.toolbar",
                                                                "spine.rows",
                                                                "spine.sync",
                                                                "spine.show-all-skin-attachments",
                                                                "spine.hide-skin-names",
                                                                "spine.hide-skin-bones",
                                                                "spine.hide-viewport-skin-bones",
                                                                "spine.hide-skeleton-names",
                                                                "spine.delete-confirmation",
                                                                "spine.double-click-shortcuts",
                                                                "spine.auto-scroll",
                                                                "spine.tooltips",
                                                                "spine.show-slot-folders-under-bones",
                                                                "spine.show-slot-paths",
                                                                "spine.dopesheet-box-select-pause",
                                                                "spine.dopesheet-jump-to-frame",
                                                                "spine.dopesheet-jump-to-key",
                                                                "spine.graph-drag-to-edit",
                                                                "spine.graph-jump-to-frame",
                                                                "spine.graph-jump-to-key",
                                                                "spine.middle-mouse-pans",
                                                                "spine.zoom-to-mouse",
                                                                "spine.anisotropic-filtering",
                                                                "spine.keep-edges",
                                                                "spine.missing-images",
                                                                "spine.backface-culling",
                                                                "spine.highlight-attachments",
                                                                "spine.highlight-smoothing",
                                                                "spine.pan-momentum",
                                                                "spine.smooth-scrolling",
                                                                "spine.pixel-grid",
                                                                "spine.show-fps"};

const char *r2d_spine_key(unsigned int at)
{
    return s_spine_keys[at];
}

// The setting `name` read into `value`, sized for `capacity`. 1, or 0 where the setting is not there or is empty
int r2d_setting_read(const char *name, char *value, embed_word capacity)
{
    return EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = name, .value_out = value,
                      .capacity = capacity) &&
           (value[0] != '\0');
}

// the view settings that are on now, a bit for each
unsigned int r2d_spine_states(void)
{
    unsigned int on = 0u;
    for (unsigned int at = 0u; at < R2D_SKELETON_SETTINGS; at += 1u)
    {
        // a setting is on or off, and so it gives the bit 1 or 0
        on |= (unsigned int)(EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = at) != 0) << at;
    }
    return on;
}

// the view setting whose key is `key`, and R2D_SKELETON_SETTINGS where none is
unsigned int r2d_spine_setting(const char *key)
{
    unsigned int at = 0u;
    while ((at < R2D_SKELETON_SETTINGS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = s_spine_keys[at], .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// The keys of the settings that are numbers in orior's folder, in the order of R2D_SKELETON_SIZE_*
static const char *const s_number_keys[R2D_SKELETON_SIZES] = {
    "spine.row-height",       "spine.tree-indentation",    "spine.bone-scale",           "spine.background-size",
    "spine.smoothing",        "spine.automatic-backup",    "spine.default-timeline-fps", "spine.editor-frame-rate",
    "spine.toolbar-position", "spine.toolbar-text-labels", "spine.default-curve",        "spine.sync-mode",
    "spine.only-pinned-skins"};

// The words of a setting that is a choice, in the order of its numbers. A setting that is a number has none
#define NUMBER_WORDS 4u
static const char *const s_number_words[R2D_SKELETON_SIZES][NUMBER_WORDS] = {
    [R2D_SKELETON_SIZE_TOOLBAR] = {"left", "center", "right"},
    [R2D_SKELETON_SIZE_LABELS] = {"automatic", "shown", "hidden"},
    [R2D_SKELETON_SIZE_CURVE] = {"linear", "stepped", "bezier", "last-chosen"},
    [R2D_SKELETON_SIZE_SYNC] = {"graph", "dopesheet"},
    [R2D_SKELETON_SIZE_PINNED] = {"off", "on"},
};

int r2d_spine_choice(unsigned int at, const char *value, unsigned int *number)
{
    unsigned int word = 0u;
    while (
        (word < NUMBER_WORDS) && (s_number_words[at][word] != EMBED_NULL) &&
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .other = s_number_words[at][word], .cap = LABEL_MAX_LEN))
    {
        word += 1u;
    }
    const int found = (word < NUMBER_WORDS) && (s_number_words[at][word] != EMBED_NULL);
    *number = found ? word : *number;
    return found;
}

unsigned int r2d_spine_number(const char *key)
{
    unsigned int at = 0u;
    while ((at < R2D_SKELETON_SIZES) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = s_number_keys[at], .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// The keys of the colors of the background in orior's folder, in the order of R2D_SKELETON_GROUND_*
static const char *const s_ground_keys[R2D_SKELETON_GROUNDS] = {"spine.background", "spine.background-checkers",
                                                                "spine.background-gradient"};

unsigned int r2d_spine_ground(const char *key)
{
    unsigned int at = 0u;
    while ((at < R2D_SKELETON_GROUNDS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key, .other = s_ground_keys[at], .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

int r2d_preferences_ranged(const WindowPreferencesViewCfg *args)
{
    const unsigned int at = r2d_spine_number(args->key);
    const R2dSkeletonSizeRange range = EMBED_CALL(r2d_skeleton_size.range, R2dSkeletonSizeCfg, .at = at);
    args->row_out->least = range.least;
    args->row_out->most = range.most;
    *args->percent_out = range.first;
    return at < R2D_SKELETON_SIZES;
}

// the number of the state `at` of the play now
unsigned int r2d_play_state(unsigned int at)
{
    if (at == R2D_PLAY_MODE)
    {
        return EMBED_CALL(gameview_play.mode, GameviewPlayCfg, .name = EMBED_NULL);
    }
    const int on = (at == R2D_PLAY_MUTE) ? EMBED_CALL(r2d_game_play.muting, R2dGameEditorCfg, .key = EMBED_NULL)
                                         : EMBED_CALL(gameview_play.shortcut, GameviewPlayCfg, .name = EMBED_NULL);
    return on ? 1u : 0u;
}

// whether the switch `key` is on where orior's folder keeps no value of it: a view setting that the editor starts on
int r2d_preferences_switched(const WindowPreferencesViewCfg *args)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->key, .other = R2D_KEY_ANIMATIONS, .cap = LABEL_MAX_LEN))
    {
        return 1;
    }
    const unsigned int at = r2d_spine_setting(args->key);
    return (at < R2D_SKELETON_SETTINGS) && (((R2D_SKELETON_SETTINGS_FIRST >> at) & 1u) != 0u);
}

// a wake and a change of the wish for less motion go to the main window
void r2d_preferences_nothing(void *context)
{
    (void)context;
}

// The key of the game of `r2d` into the `capacity` bytes of `key`, and orior's folder into `folder`. 1, or 0 where the
// path does not fit or there is no folder
int r2d_scene_keyed(const R2d *r2d, char *key, embed_word capacity, char *folder)
{
    VerbaLinea line = mmgr_line_over(key, capacity);
    mmgr_line_put(&line, SCENE_KEY);
    const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = r2d->path, .cap = PATH_MAX_LEN);
    for (embed_word at = 0u; at < size;)
    {
        // the folders of the path have one separator between them, whichever of those of the system the root came with
        const embed_word part = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = r2d->path + at, .cap = size - at,
                                           .other = system_facts()->path_separators);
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
void r2d_scene_put(const char *folder, const char *key)
{
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    const unsigned long long size = state_entry_size(&(StateEntryCfg){.entries = &entries, .key = key});
    char *const text = ((size != STATE_NONE) && (size != 0ULL))
                           ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_view_owner)
                           : EMBED_NULL;
    const char *const saved =
        (text != EMBED_NULL)
            ? state_entry_value(&(StateEntryCfg){.entries = &entries, .key = key, .out = text, .capacity = size + 1ULL})
            : EMBED_NULL;
    if (saved != EMBED_NULL)
    {
        // a state has a line for each row of a tree, far inside 32 bits
        (void)EMBED_CALL(r2d_scene_state.read, R2dSceneStateCfg, .text = saved, .length = (unsigned int)size);
    }
    if (text != EMBED_NULL)
    {
        g_platform_guard->buf_release(text, g_view_owner);
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

int r2d_scene_saved(const R2d *r2d, char *reason, unsigned long long capacity)
{
    char folder[PATH_MAX_LEN];
    char key[PATH_MAX_LEN + EMBED_SIZEOF(SCENE_KEY)];
    // a state that never came back stays as orior's folder has it
    if (!r2d->game || !r2d->scene_begun || !r2d_scene_keyed(r2d, key, EMBED_SIZEOF(key), folder))
    {
        return 1;
    }
    const unsigned long long room = EMBED_CALL(r2d_scene_state.room, R2dSceneStateCfg, .length = 0u);
    char *const text = g_platform_guard->temporary_buf_alloc(room, g_view_owner);
    if (text == EMBED_NULL)
    {
        return 1;
    }
    VerbaLinea line = mmgr_line_over(text, room);
    VerbaLinea why = mmgr_line_over(reason, capacity);
    const int saved = !EMBED_CALL(r2d_scene_state.written, R2dSceneStateCfg, .out = &line) ||
                      (mmgr_line_finish(&line) == 0ULL) ||
                      state_value_save(&(StateValueCfg){.folder = folder, .key = key, .value = text, .err_msg = &why});
    if (!saved)
    {
        (void)mmgr_line_finish(&why);
    }
    g_platform_guard->buf_release(text, g_view_owner);
    return saved;
}
