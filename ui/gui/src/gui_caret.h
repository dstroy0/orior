// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_caret.h: the blink of the editor's caret, and whether the keys go to the editor. It is static state of
// gui_caret.c, one for each program. The editor draws the caret (gui_caret.c)
#ifndef GUI_CARET_H
#define GUI_CARET_H
#include "embed_dispatch_layout.h"

typedef struct GuiCaretCfg GuiCaretCfg;

// The blink of the caret shows the caret for the first half of its period and hides it for the second. After a key, the
// caret shows through the input rest before its blink begins
#define GUI_CARET_BLINK_PERIOD_MS 1060ULL
#define GUI_CARET_INPUT_REST_MS 300ULL

// When the blink begins, after the input rest, and the ink that the caret last took, 255 whole and 0 none. Then whether
// the keys go to the editor. Last, whether another window of the system has the keys: the caret stands still and sets
// no deadline while it does
typedef struct
{
    unsigned long long blink_start_ms;
    unsigned int color;
    int editing;
    int blurred;
} GuiCaret;

struct GuiCaretCfg
{
    int on;
};

const GuiCaret *gui_caret_state(void);
// the caret of a window that has the keys, with none of them in the editor
void gui_caret_begin(void);
// the input rest begun again, as a key comes or the keys come back
void gui_caret_rest(void);
// whether the keys go to the editor
void gui_caret_editing_set(const GuiCaretCfg *args);
// whether another window of the system has the keys
void gui_caret_blurred_set(const GuiCaretCfg *args);
// The ink that the blink is at now. The caret is whole while the input rest runs or while another window has the keys.
// It is whole too while the system asks for less motion, and it is not there while the editor lacks the keys
unsigned int gui_caret_ink(void);
// the ink of now taken as the caret's, and given to the editor's draw
void gui_caret_take(void);
// The deadline at which the caret's ink next changes. While the input rest runs, it is the end of the blink's first
// half. After the rest, it is the end of the half of the blink the caret is in. It is 0 while the editor lacks the
// keys, or while no cursor is. It is also 0 while the system asks for less motion, or another window has the keys
unsigned long long gui_caret_deadline_ms(void);

typedef struct
{
    const GuiCaret *(*state)(void);
    void (*begin)(void);
    void (*rest)(void);
    void (*editing_set)(const GuiCaretCfg *args);
    void (*blurred_set)(const GuiCaretCfg *args);
    unsigned int (*ink)(void);
    void (*take)(void);
    unsigned long long (*deadline_ms)(void);
} GuiCaretNs;
EMBED_TABLE_LAYOUT(GuiCaretNs, state, begin, rest, editing_set, blurred_set, ink, take, deadline_ms);
EMBED_TABLE_STORAGE GuiCaretNs gui_caret EMBED_UNUSED = {
    .state = gui_caret_state,
    .begin = gui_caret_begin,
    .rest = gui_caret_rest,
    .editing_set = gui_caret_editing_set,
    .blurred_set = gui_caret_blurred_set,
    .ink = gui_caret_ink,
    .take = gui_caret_take,
    .deadline_ms = gui_caret_deadline_ms,
};

#endif
