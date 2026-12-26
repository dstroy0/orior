// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_pace.c: the calls of r2d_pace.h, with the steps that only they take
#include "r2d_pace.h"
#include "../../includes/base/pool/pool.h"
#include "../../includes/base/system_calls/query_calls.h"
#include "../../includes/base/system_calls/system_calls.h"
#include "../../includes/develop/editor/document.h"
#include "../../includes/develop/editor/view.h"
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
#include "../../includes/window/window_hands.h"
#include "../../includes/window/work.h"
#include "console.h"
#include "game/game_editor.h"
#include "r2d.h"
#include "r2d_settings.h"
#include "r2d_started.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "skeleton/skeleton_editor_keys.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

#define R2D_PACER_LONGEST_MS 1000ULL

// the time of the next frame of Preferences, 0 where none is due
static unsigned long long r2d_preferences_deadline_ms(const R2dReadCfg *args);

// 1 where a rest of the pointer shows a tip: Tooltips of the settings of Spine is on
int r2d_tips_rest(void)
{
    return EMBED_CALL(r2d_skeleton_sheet.setting, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SETTING_TOOLTIPS);
}

static unsigned long long r2d_preferences_deadline_ms(const R2dReadCfg *args)
{
    const WindowPreferencesView *const view = &args->r2d->preferences_view;
    if (!view->preferences.displayed)
    {
        return 0ULL;
    }
    const unsigned long long now_ms = clock_milliseconds();
    return (view->preferences.buttons_moving || view->pending)
               ? (now_ms + 1ULL)
               : EMBED_CALL(window_preferences_view.deadline_ms, WindowPreferencesViewCfg);
}

embed_atomic_word_value r2d_chrome_paced(const R2dReadCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned long long playing = EMBED_CALL(r2d_skeleton_editor.deadline_ms, R2dSkeletonEditorCfg, .key = NULL);
    const int moving = r2d->game && EMBED_CALL(r2d_game_editor.moving, R2dGameEditorCfg, .key = NULL);
    if (r2d->chrome.autohide_moving || r2d->chrome.buttons_moving || (playing != 0ULL) || moving ||
        r2d_skeletonview_drag_waits() || r2d_skeletonview_slides_move())
    {
        return R2D_PACER_REFRESH;
    }
    const unsigned long long now_ms = clock_milliseconds();
    unsigned long long deadlines[WINDOW_CHROME_WAKES];
    EMBED_CALL(window_chrome.deadlines, WindowChromeCfg, .chrome_read = &r2d->chrome, .buttons_more_read = NULL,
               .deadlines_out = deadlines, .time_ms = now_ms);
    // the end of the rest of a tip is a deadline beside those of the chrome
    unsigned long long next_ms = r2d_tips_rest() ? EMBED_CALL(window_tip_read.deadline_ms, TipCfg) : 0ULL;
    // the next backup of the text
    const unsigned long long backup_ms = r2d->backup.due_ms;
    next_ms = ((backup_ms != 0ULL) && ((next_ms == 0ULL) || (backup_ms < next_ms))) ? backup_ms : next_ms;
    // the next frame of Preferences, while its window is open
    const unsigned long long preferences_ms = r2d_preferences_deadline_ms(args);
    next_ms =
        ((preferences_ms != 0ULL) && ((next_ms == 0ULL) || (preferences_ms < next_ms))) ? preferences_ms : next_ms;
    // the end of the rest on a row of a menu
    const unsigned long long rest_ms = menus_rest_due();
    next_ms = ((rest_ms != 0ULL) && ((next_ms == 0ULL) || (rest_ms < next_ms))) ? rest_ms : next_ms;
    // the next step of a glide of the pointer that the door drives
    const unsigned long long glide_ms = window_hands.due_ms();
    next_ms = ((glide_ms != 0ULL) && ((next_ms == 0ULL) || (glide_ms < next_ms))) ? glide_ms : next_ms;
    for (unsigned int at = 0u; at < WINDOW_CHROME_WAKES; at += 1u)
    {
        if ((deadlines[at] != 0ULL) && ((next_ms == 0ULL) || (deadlines[at] < next_ms)))
        {
            next_ms = deadlines[at];
        }
    }
    if (next_ms == 0ULL)
    {
        return R2D_PACER_STILL;
    }
    // a deadline that passed waits the least, 1 millisecond
    const unsigned long long wait_ms = (next_ms > now_ms) ? (next_ms - now_ms) : 1ULL;
    return (embed_atomic_word_value)(((wait_ms < R2D_PACER_LONGEST_MS) ? wait_ms : R2D_PACER_LONGEST_MS) +
                                     R2D_PACER_DELAYED);
}
