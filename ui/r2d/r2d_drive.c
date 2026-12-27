// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_drive.c: the inputs that the door gives r2d. The command `r2d-pointer` drives the pointer of the window by the
// words of the `pointer` command of tab (pointer_words.h, window_hands.h). The command `r2d-input` takes the lines of a
// macro as its words, `key <name>` or `text <bytes>` each (input_lines.h).
//
// A command puts its inputs on a queue, and the window takes them after its frame as it takes those of the system. The
// pointer of r2d is the pointer of the window alone, and thus a command for a hand is a refusal
#include "r2d_drive.h"

#include "../../includes/program/machine/reach.h"
#include "../../includes/window/input_lines.h"
#include "../../includes/window/window_hands.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "r2d_bar.h"

// the bytes of the lines that wait at most, and of one line
#define R2D_DRIVE_BYTES 4096u

// The lines that wait, their bytes, and the bytes that the window took. `line` is the name or the text of the last
// input, which lasts until the next one. `driven` counts the inputs of the pointer that the window took
typedef struct
{
    char text[R2D_DRIVE_BYTES];
    unsigned long long size;
    unsigned long long at;
    char line[R2D_DRIVE_BYTES];
    unsigned int driven;
} R2dDrive;

static R2dDrive s_drive;

static int drive_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = LABEL_MAX_LEN) ? 1 : 0;
}

// The middle of the control `name` of the type `type` into `to_x` and `to_y`. A `tool` is a button of the toolbar or a
// tool of the strip, by its command. 1, or 0 where r2d has no such control
static int drive_control(const R2d *r2d, const PointerDrive *drive, int *to_x, int *to_y)
{
    if (!drive_same(drive->type, "tool"))
    {
        return 0;
    }
    const R2dReadCfg named = {.r2d = r2d, .text = drive->name};
    const unsigned int button = r2d_toolbar_place(drive->name);
    const unsigned int tool = r2d_tool_of(&named);
    if ((button == TOOLBAR_BUTTONS) && (tool == r2d_tool_set(&named)->count))
    {
        return 0;
    }
    const Rect rect = (button != TOOLBAR_BUTTONS)
                          ? r2d_toolbar_button(&r2d->frame, button)
                          : EMBED_CALL(window_side_menu.button, SideMenuCfg, .side_menu_read = &r2d->chrome.side_menu,
                                       .frame = &r2d->frame, .at = tool);
    *to_x = rect.x + (rect.width / 2);
    *to_y = rect.y + (rect.height / 2);
    return 1;
}

// the command of the pointer with its words: 1, or 0 for a refusal
static int drive_pointer(const R2dCfg *args)
{
    PointerDrive drive;
    int to_x = 0;
    int to_y = 0;
    if (!pointer_words_read(&(PointerWordsCfg){.drive = &drive, .words = args->words, .count = args->count}) ||
        (drive.hand != EMBED_NULL) ||
        ((drive.verb == POINTER_DRIVE_TO) && !drive_control(args->r2d, &drive, &to_x, &to_y)))
    {
        return 0;
    }
    EMBED_CALL(window_hands.verb, WindowHandsCfg, .hand = 0u, .pointed = &drive);
    return (drive.verb == POINTER_DRIVE_OFF) ||
           EMBED_CALL(window_hands.drive, WindowHandsCfg, .hand = 0u, .pointed = &drive, .x = args->r2d->pointer.x,
                      .y = args->r2d->pointer.y, .to_x = to_x, .to_y = to_y);
}

// the lines of the words put after those that wait: 1, or 0 where a word is no such line or they do not fit
static int drive_lines(const R2dCfg *args)
{
    VerbaLinea put = mmgr_line_over(s_drive.text, EMBED_SIZEOF(s_drive.text));
    put.at = s_drive.size;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        InputLine read = {INPUT_LINE_NONE, 0ULL};
        const char *const word = args->words[at];
        (void)input_line_read(
            &(InputLineCfg){.text = word,
                            .size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = R2D_DRIVE_BYTES),
                            .out = s_drive.line,
                            .capacity = EMBED_SIZEOF(s_drive.line),
                            .line = &read});
        if (read.type == INPUT_LINE_NONE)
        {
            return 0;
        }
        mmgr_line_put(&put, word);
        mmgr_line_ch(&put, '\n');
    }
    if ((args->count == 0u) || !mmgr_line_ok(&put))
    {
        return 0;
    }
    s_drive.size = put.at;
    return 1;
}

int r2d_drive_run(const R2dCfg *args)
{
    if (drive_same(args->text, R2D_COMMAND_POINTER))
    {
        return drive_pointer(args);
    }
    return drive_same(args->text, R2D_COMMAND_INPUT) ? drive_lines(args) : REACH_NONE;
}

int r2d_drive_next(Input *input)
{
    const WindowHands *const hands = window_hands.state();
    if (s_drive.driven < hands->driven_count)
    {
        *input = hands->driven[s_drive.driven];
        s_drive.driven += 1u;
        return 1;
    }
    EMBED_CALL(window_hands.cut, WindowHandsCfg, .count = 0u);
    s_drive.driven = 0u;
    if (s_drive.at >= s_drive.size)
    {
        s_drive.at = 0ULL;
        s_drive.size = 0ULL;
        return 0;
    }
    // each line that waits is of a type, as its command checked
    InputLine read = {INPUT_LINE_NONE, 0ULL};
    s_drive.at += input_line_read(&(InputLineCfg){.text = s_drive.text + s_drive.at,
                                                  .size = s_drive.size - s_drive.at,
                                                  .out = s_drive.line,
                                                  .capacity = EMBED_SIZEOF(s_drive.line),
                                                  .line = &read});
    *input = (read.type == INPUT_LINE_TEXT) ? (Input){.type = INPUT_TEXT, .text = s_drive.line, .size = read.length}
                                            : (Input){.type = INPUT_KEY, .name = s_drive.line};
    return 1;
}
