// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_opens.h: the commands that end with a file in the editor. Each makes or finds its file here and leaves its name
// and its place, and the window opens it (view_opens.c)
#ifndef CLI_VIEW_OPENS_H
#define CLI_VIEW_OPENS_H
#include "../../../../includes/develop/editor/document.h"
#include "view_commands.h"

// the size of a view that a command opens itself. The window gives the view its own size as it takes the view
#define CLI_VIEW_OPENS_ROWS 24u
#define CLI_VIEW_OPENS_COLUMNS 80u

// The file that a command leaves for the view to open. `path` goes from the tree's top, or is whole, or is an `@` and
// the name of a mount. The cursor goes to `place` where `placed` is 1
typedef struct
{
    char path[PATH_MAX_LEN];
    Position place;
    int placed;
} CliViewOpen;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_view_opens_command(const CliViewCommandsCfg *args);
// the file to open, or EMBED_NULL where there is none. The next call gives EMBED_NULL until a command leaves a file
// again
const CliViewOpen *cli_view_opens_taken(void);
// The file `path` left for the view to open, with no place in it. 1, or 0 where the path is too long
int cli_view_opens_file(const char *path);
// The same with the cursor at `place`
int cli_view_opens_place(const char *path, const Position *place);
// The file at the whole path `path`, outside the tree, mounted and left for the view to open. 1, or 0 with a notice
int cli_view_opens_own(const char *path);
// The file taken last did not open. A step to a problem goes on to the next problem, whose file is then the one to open
void cli_view_opens_failed(void);

#endif
