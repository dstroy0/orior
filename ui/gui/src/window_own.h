// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_own.h: what the other files ask of the main window. window.c holds the window, and each call here works on
// that one. Thus a caller passes no window, and has no pointer that writes to it (window.c)
#ifndef GUI_WINDOW_OWN_H
#define GUI_WINDOW_OWN_H
#include "window_internal.h"

// the claim of the edges begun where `on`, or ended
void window_own_autohide(const GuiWindowCtx *args);
// the command `name` run with its words: 1 where it ran
int window_own_command_run(const GuiWindowCtx *args);
// the view on display changed: its frame, its panels and the keys follow it
void window_own_displayed(const GuiWindowCtx *args);
// the keys given to the editor where `on`, or taken from it
void window_own_editing(const GuiWindowCtx *args);
// the file `name` opened, at `place` where the caller gives one
void window_own_file_open(const GuiWindowCtx *args);
// the docks of the tools and the icons of the strip taken from the CLI
void window_own_layout_taken(const GuiWindowCtx *args);
// the open menus put at their places
void window_own_menus_positioned(const GuiWindowCtx *args);
// the view of a notebook opened or closed as the tab on display asks
void window_own_notebook_follow(const GuiWindowCtx *args);
// the palette made again, and the window laid out for it
void window_own_palette_rebuild(const GuiWindowCtx *args);
// what a row of a pane opens
void window_own_pane_opened(const GuiWindowCtx *args);
// each pane on display told of the event `event`
void window_own_pane_read_event(const GuiWindowCtx *args);
// the row of Preferences for `key` given `value`
void window_own_preference_row_value(const GuiWindowCtx *args);
// Preferences opened, or closed where it is open
void window_own_preferences_toggle(const GuiWindowCtx *args);
// the setting `key` applied at `value`
void window_own_setting_apply(const GuiWindowCtx *args);
// the window laid out for its settings, with its size too where `on`
void window_own_settings_layout(const GuiWindowCtx *args);
// the split laid out as the CLI has it now
void window_own_split_follow(const GuiWindowCtx *args);
// the terminal's panel laid out as its tabs are
void window_own_terminal(const GuiWindowCtx *args);
// the terminal's screens read again
void window_own_terminal_take(const GuiWindowCtx *args);
// what the commands of the themes and of the scheme asked of the window
void window_own_theme_wish_done(const GuiWindowCtx *args);
// the pane of the tool `at` opened, or closed where it shows
void window_own_tool_toggle(const GuiWindowCtx *args);
// the question of the trust put in the dialog: 1 where it shows
int window_own_trust_ask(const GuiWindowCtx *args);
// the view on display taken anew, with its text changed where `edited`
void window_own_view_take(const GuiWindowCtx *args);
// the row of the tabs moved to show the tabs from `pixels`, between its ends
void window_own_tabs_slide(const GuiWindowCtx *args);
// the bar shown for a press at x, y in the top band while the claim has the bar away: 1 where it shows
int window_own_top_band(const GuiWindowCtx *args);
// the bead of the tab `at` pressed
void window_own_tab_bead_press(const GuiWindowCtx *args);
// each pressed bead of the strip, of the bar and of the tabs let go
void window_own_beads_release(void);
// whether `item` of the menus is off now
int window_own_item_disabled(const CommandLineItem *item);
// the frame of the view on display written to the log under `key`
void window_own_frame_telemetry(const GuiWindowCtx *args);
// the tool `at` of the bar pressed
void window_own_bar_tool_pressed(const GuiWindowCtx *args);
// the claim, the marks of the strip and the waits of the side pane follow the pointer at x, y: the WINDOW_CHROME_* bits
unsigned int window_own_chrome_move(const GuiWindowCtx *args);
// the button `x` of the reader's toolbar lit, -1 for none
void window_own_reader_bar_point(const GuiWindowCtx *args);
// the tool `at` of the bar, NULL past the last
const TopMenuTool *window_own_top_tool(unsigned int at);
// the frame laid out again for the sides on display
void window_own_sides_positioned(const GuiWindowCtx *args);
// the left edge of the preview dragged to x
void window_own_preview_drag(const GuiWindowCtx *args);
// the name in the rename box given to the symbol
void window_own_rename_accepted(const GuiWindowCtx *args);
// the reader's menus read again
void window_own_reader_menus_read(const GuiWindowCtx *args);
// the panes laid out as the CLI has them now
void window_own_panes_follow(void);
// the marks of the saved files taken, as a save ends
void window_own_saved_done(void);
// the row of the tabs scrolls to the tab on display at the next frame
void window_own_tabs_scroll(void);
// the key of the view on display, NULL for none
const char *window_own_displayed_key(void);
// a key and a typed text, each taken as the main window takes its own
void window_own_key(const InputHandlerCfg *args);
void window_own_text(const InputHandlerCfg *args);
// The calls that a pane makes back: each file saved, a file read again, and a command run. No call reads the context
void window_own_save_all(void *context);
void window_own_file_reread(void *context, const char *path);
int window_own_pane_command(void *context, const char *name, const char *const *words, unsigned int count);

#endif
