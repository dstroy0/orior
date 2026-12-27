// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_settings.h: the calls of r2d.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in r2d.c.
#ifndef UI_R2D_R2D_SETTINGS_H
#define UI_R2D_R2D_SETTINGS_H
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
#include "r2d.h"
#include "r2d_started.h"
#include "r2d_text.h"
#include "sheets/sheets.h"
#include "skeleton/skeleton_editor.h"
#include "view/gameview.h"
#include "view/gameview_play.h"
#include "view/projectview.h"
#include "view/skeletonview.h"
#include "view/viewpanels.h"

// the key of the view setting of the skeleton editor at `at`, in the order of R2D_SKELETON_SETTING_*
const char *r2d_spine_key(unsigned int at);

// The states of the play in orior's folder: the key of each and its values, in the order of the numbers of the state.
// Then the number of each that the folder has. The shape copies the sizes of the panels above
#define R2D_PLAY_MODE 0u

#define R2D_PLAY_MUTE 1u

// the key of the state of a game in orior's folder, with the path of the game after it
#define SCENE_KEY "r2d.scene:"

// The setting `name` read into `value`, sized for `capacity`. 1, or 0 where the setting is not there or is empty
int r2d_setting_read(const char *name, char *value, embed_word capacity);

// the view settings that are on now, a bit for each
unsigned int r2d_spine_states(void);

// the view setting whose key is `key`, and R2D_SKELETON_SETTINGS where none is
unsigned int r2d_spine_setting(const char *key);

// the setting that is a number whose key is `key`, R2D_SKELETON_SIZE_*, and R2D_SKELETON_SIZES where none is
unsigned int r2d_spine_number(const char *key);
// 1 where the setting `at` is a choice that has the word `value`, with its number in `number`
int r2d_spine_choice(unsigned int at, const char *value, unsigned int *number);

// the color of the background whose key is `key`, R2D_SKELETON_GROUND_*, and R2D_SKELETON_GROUNDS where none is
unsigned int r2d_spine_ground(const char *key);

// The range of the count `key`, where it is a setting of the skeleton editor. 1 where it is
int r2d_preferences_ranged(const WindowPreferencesViewCfg *args);

// the number of the state `at` of the play now
unsigned int r2d_play_state(unsigned int at);

// whether the switch `key` is on where orior's folder keeps no value of it: a view setting that the editor starts on
int r2d_preferences_switched(const WindowPreferencesViewCfg *args);

// a wake and a change of the wish for less motion go to the main window
void r2d_preferences_nothing(void *context);

// The key of the game of `r2d` into the `capacity` bytes of `key`, and orior's folder into `folder`. 1, or 0 where the
// path does not fit or there is no folder
int r2d_scene_keyed(const R2d *r2d, char *key, embed_word capacity, char *folder);

// the state of the key `key` in `folder` put into the open editor
void r2d_scene_put(const char *folder, const char *key);

// The state of the open game saved under its key in orior's folder. 1, or 0 with the reason in the `capacity` bytes of
// `reason`. A game that does not show its scene, and a state that does not write, give 1 and save nothing
int r2d_scene_saved(const R2d *r2d, char *reason, unsigned long long capacity);

#endif
