// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// save_commands.h: the save of the views to their files, by the commands of the File menu and by auto save. A command
// that reads the files of the tree saves the views first through these calls (save_commands.c)
#ifndef CLI_SAVE_COMMANDS_H
#define CLI_SAVE_COMMANDS_H
#include "view_commands.h"

// the rest after the last edit before auto save writes, in milliseconds, while no setting gives one
#define CLI_SAVE_REST_MS 1000ULL

// Whether auto save is on, its rest in milliseconds, and the clock of the last edit in milliseconds, 0 with none. Then
// what a save that the reader asks for does first: format the text, trim the ends of its lines, and end its last line
typedef struct
{
    int autosave;
    unsigned long long autosave_ms;
    unsigned long long edited_ms;
    int format_on_save;
    int trim;
    int final_newline;
} CliSaveSettings;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_save_commands_command(const CliViewCommandsCfg *args);
// the settings of the saves as they are with none given
void cli_save_commands_begin(void);
// the setting `key` applied with the text `value`. 1, or 0 where it is no setting of the saves
int cli_save_commands_setting(const char *key, const char *value);
const CliSaveSettings *cli_save_commands_settings(void);
// Every view with changes not saved written to its file, whole as the call ends. Auto save gives `rested` 1, and each
// text then goes as it is.
// 1, or 0 with a notice where one did not save
int cli_save_commands_all(int rested);
// The clock of the next step that the saves need, 0 for none. A save that goes on needs one, and so does the end of the
// rest of auto save
unsigned long long cli_save_commands_due_ms(unsigned long long now_ms);
// each save that goes on ended, with the wait for its work
void cli_save_commands_ended(void);
// The text of the notebook under `key` put into its view, where the view does not hold it. 1, or 0 with a notice
int cli_save_commands_notebook(const char *key);
// An edit of a view at `now_ms`, from which the rest of auto save runs. Then the views saved where that rest is over.
// Last, the views saved as the reader leaves the window. The last two save only while auto save is on
void cli_save_commands_edited(unsigned long long now_ms);
void cli_save_commands_step(unsigned long long now_ms);
void cli_save_commands_left(void);
// A file of the tree changed on the disk, as the thread of the watch reports it. The next step puts each change of an
// open file into its view (view_disk_take). `file_reread` opens a file again where the view cannot
void cli_save_commands_disk_changed(void);
void cli_save_commands_reread(void (*file_reread)(void *context, const char *path));
// 1 once after a save, for the view to draw what the save changed, else 0
int cli_save_commands_saved_taken(void);

#endif
