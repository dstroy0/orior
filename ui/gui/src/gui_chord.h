// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_chord.h: the chord of the keys, as Ctrl+K V. Its first stroke waits for the next one, and the two go on as one
// key. It is static state of gui_chord.c, one for each program (gui_chord.c)
#ifndef GUI_CHORD_H
#define GUI_CHORD_H
#include "embed_dispatch_layout.h"

typedef struct GuiChordCfg GuiChordCfg;

// the max bytes of a key's name, as the system names a key, its terminator among them
#define GUI_WINDOW_CHORD 48u

// The name of a key. Then the text of the two strokes, of `capacity` bytes
struct GuiChordCfg
{
    const char *name;
    char *joined;
    unsigned long long capacity;
};

// the first stroke that waits, empty for none
const char *gui_chord_first(void);
// the first stroke waits no longer
void gui_chord_clear(void);
// the stroke `name` waits as the first
void gui_chord_wait(const GuiChordCfg *args);
// The stroke `name` joined to the first one after a space, into `joined`. The first one waits no longer. The last
// stroke types text only with no Ctrl and no Alt down, and the window then drops that text. 1 where the two fit
int gui_chord_join(const GuiChordCfg *args);
// a key came, and the text of the last chord no longer comes
void gui_chord_key(void);
// 1 where the text that came is that of a chord's last stroke, and the next text is then the reader's
int gui_chord_text_dropped(void);

typedef struct
{
    const char *(*first)(void);
    void (*clear)(void);
    void (*wait)(const GuiChordCfg *args);
    int (*join)(const GuiChordCfg *args);
    void (*key)(void);
    int (*text_dropped)(void);
} GuiChordNs;
EMBED_TABLE_LAYOUT(GuiChordNs, first, clear, wait, join, key, text_dropped);
EMBED_TABLE_STORAGE GuiChordNs gui_chord EMBED_UNUSED = {
    .first = gui_chord_first,
    .clear = gui_chord_clear,
    .wait = gui_chord_wait,
    .join = gui_chord_join,
    .key = gui_chord_key,
    .text_dropped = gui_chord_text_dropped,
};

#endif
