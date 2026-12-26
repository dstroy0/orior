// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_inspector.h: the inspector of the game editor, which game_editor.c alone reaches (game_inspector.c). The
// inspector holds the rows of the keys of the selection, and the field of the edit of one row. Each call here keeps no
// state, and the state machine is in game_editor.c.
#ifndef R2D_GAME_INSPECTOR_H
#define R2D_GAME_INSPECTOR_H
#include "game_editor.h"

// The inspector of the game editor, which game_editor.c alone reaches (game_editor.c). The
// inspector holds the rows of the keys of the selection, and the field of the edit of one row

typedef struct GameInspectorCfg GameInspectorCfg;

struct GameInspectorCfg
{
    const Reddo2dGame *game;
    unsigned int kind;
    unsigned int index;
    const char *text;
    unsigned long long length;
    R2dGameEditorShown *shown_out;
    unsigned int point_at;
    unsigned int point_line;
    const char *key;
    const char *name;
    const Reddo2dPlay *play_read;
    unsigned int room;
};

// the bytes that follow the first byte of a character in UTF-8, 0x80 to 0xBF
static const char s_follows[] = "\x80\x81\x82\x83\x84\x85\x86\x87\x88\x89\x8A\x8B\x8C\x8D\x8E\x8F"
                                "\x90\x91\x92\x93\x94\x95\x96\x97\x98\x99\x9A\x9B\x9C\x9D\x9E\x9F"
                                "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA8\xA9\xAA\xAB\xAC\xAD\xAE\xAF"
                                "\xB0\xB1\xB2\xB3\xB4\xB5\xB6\xB7\xB8\xB9\xBA\xBB\xBC\xBD\xBE\xBF";

// the bytes that part the words of a line, and those that end it
static const char s_inspector_gaps[] = " \t\r\n";

// the UTF-16 units of the `bytes` bytes of UTF-8 at `text`, as the view counts its columns
unsigned long long game_inspector_units(const char *text, unsigned long long bytes);

// The bytes of the head of the section of the line that begins at `at` of the `length` bytes at `text`. They are the
// first word of the line, and its second word too where `named` is not 0. The gaps between the words stay
unsigned int game_inspector_head_bytes(const char *text, unsigned long long length, unsigned int at, int named);

#endif
