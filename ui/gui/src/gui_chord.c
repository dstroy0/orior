// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_chord.c: the chord of the keys (gui_chord.h)
#include "gui_chord.h"
#include "window_texts.h"

// The first stroke, which waits for the next one, empty for none. Then 1 where the last keys ended a chord, and the
// window drops the text that those keys type
static struct
{
    char first[GUI_WINDOW_CHORD];
    int ended;
} s_chord;

const char *gui_chord_first(void)
{
    return s_chord.first;
}

void gui_chord_clear(void)
{
    s_chord.first[0] = '\0';
}

void gui_chord_wait(const GuiChordCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.src = args->name, .cap = sizeof(s_chord.first), .dst = s_chord.first});
}

int gui_chord_join(const GuiChordCfg *args)
{
    VerbaLinea line = {args->joined, args->capacity, 0ULL};
    mmgr_line_put(&line, s_chord.first);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, args->name);
    s_chord.first[0] = '\0';
    s_chord.ended = !cellul.has(&(CatenaFinitaCfg){
                        .src = args->name, .cap = GUI_WINDOW_CHORD, .other = "Mod+", .other_cap = sizeof("Mod+")}) &&
                    !cellul.has(&(CatenaFinitaCfg){
                        .src = args->name, .cap = GUI_WINDOW_CHORD, .other = "Alt+", .other_cap = sizeof("Alt+")});
    return mmgr_line_finish(&line) != 0ULL;
}

void gui_chord_key(void)
{
    s_chord.ended = 0;
}

int gui_chord_text_dropped(void)
{
    const int dropped = s_chord.ended;
    s_chord.ended = 0;
    return dropped;
}
