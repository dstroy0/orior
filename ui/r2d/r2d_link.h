// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_link.h: the link between tab and r2d, the skeleton editor in a window of its own. Tab starts r2d on the file of
// a tab and keeps the text and its undo. R2d keeps a copy of the text and runs the skeleton editor on it.
//
// Each message is a mark byte, then an R2dHead, then the bytes of a text. R2d sends each edit of its copy to tab as a
// replace, and an undo or a redo by its mark. Tab applies each one to the view of the tab.
//
// Tab sends the whole text where the text of the tab changes, and where r2d asks for it. R2d applies a whole text only
// where its sequence is that of the last edit r2d sent. An older text does not hold the edits that r2d made after it.
// Tab also sends each command of the r2d menu that it runs on the tab, and r2d runs it as its strip does (r2d/,
// window_skeleton.c)
#ifndef R2D_LINK_H
#define R2D_LINK_H
#include "../../includes/command_line/command_line_base.h"
#include "../../includes/command_line/commands.h"
#include "../../includes/editor/document.h"

// The settings that tab gives r2d at its start: the address of the comms of tab and the key of the part of r2d. Then
// come the number of the link and the top of the tree. Last comes the width of the window of tab, which r2d opens at
#define R2D_SETTING_ADDRESS "ORIOR_R2D_ADDRESS"
#define R2D_SETTING_KEY "ORIOR_R2D_KEY"
#define R2D_SETTING_LINK "ORIOR_R2D_LINK"
#define R2D_SETTING_ROOT "ORIOR_ROOT"
#define R2D_SETTING_WIDTH "ORIOR_R2D_WIDTH"

// The channels of a link: `skeleton/<n>/edit` carries the edits of r2d to tab, and `skeleton/<n>/text` carries the
// whole text and the quit of tab to r2d. The grant of tab names every channel of every link
#define R2D_CHANNEL_GRANT "skeleton/*"
#define R2D_CHANNEL_EDITS "/edit"
#define R2D_CHANNEL_TEXT "/text"
#define R2D_CHANNEL_BYTES 64u

// The marks. From r2d: the window opened, a replace, an undo, a redo, and the window closed. From tab: the whole text,
// a command of the r2d menu, and the quit. The text of a command is its name. The quit comes where the tab closes or
// goes back to its text
#define R2D_MARK_OPENED 'O'
#define R2D_MARK_REPLACE 'R'
#define R2D_MARK_UNDO 'U'
#define R2D_MARK_REDO 'Y'
#define R2D_MARK_CLOSED 'C'
#define R2D_MARK_TEXT 'T'
#define R2D_MARK_COMMAND 'K'
#define R2D_MARK_QUIT 'Q'

// The word of the menu of the catalog that holds the commands of r2d. Tab sends each command of that menu to the r2d of
// its tab, and the strip and the keys of r2d run the same commands
#define R2D_MENU "r2d"

// the links that tab holds at most, one for each tab open in r2d
#define R2D_LINKS 16u

// The head of a message. `sequence` counts the edits of r2d from 1. An edit of r2d carries its own count. A whole text
// of tab carries the count of the last edit of r2d that tab applied. A replace writes its text over the span from
// `from` to `to`, and `drag` is its place in a drag, as ViewInput holds them
typedef struct
{
    unsigned long long sequence;
    Position from;
    Position to;
    unsigned int drag;
    unsigned int pad;
} R2dHead;

// the bytes before the text of a message: the mark, then the head
#define R2D_HEAD_BYTES (1u + sizeof(R2dHead))

// The channel that a call writes, the number of its link and the tail of its name. Then the name of a command
typedef struct
{
    char *channel_out;
    unsigned int link;
    const char *tail;
    const char *name;
} R2dLinkCfg;

// The channel of the link `link` that `tail` ends, R2D_CHANNEL_EDITS or R2D_CHANNEL_TEXT, written into `channel_out`,
// sized for R2D_CHANNEL_BYTES. 1, or 0 where it does not fit
EMBED_INLINE int r2d_channel_named(const R2dLinkCfg *args)
{
    VerbaLinea channel = mmgr_line_over(args->channel_out, R2D_CHANNEL_BYTES);
    mmgr_line_put(&channel, "skeleton/");
    mmgr_line_decimal(&channel, args->link, 1u);
    mmgr_line_put(&channel, args->tail);
    return mmgr_line_finish(&channel) != 0ULL;
}

// 1 where the menu R2D_MENU of the catalog has a row whose command is `name`, and else 0
EMBED_INLINE int r2d_command_named(const R2dLinkCfg *args)
{
    unsigned int menu = 0u;
    CommandLineItem item;
    return command_line_menu_by_name(&(CommandsWordCfg){.word_text = R2D_MENU, .menu_pointer = &menu}) &&
           command_line_menu_command(&(CommandsMenuCfg){.menu = menu, .word_text = args->name, .item = &item});
}

#endif
