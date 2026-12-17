// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// printform.h: the print's form over the editor, for the displayed file. Its rows are the print's settings by their
// names in the listing's layout: path, uri, paper, landscape, gray, pages and copies, then the print button. A press
// or Tab gives a field the keys, a press steps the paper and turns a box, and Enter or the button prints. The PDF goes
// to the printer at uri where uri has text, else to the file at path (printform.c)
#ifndef GUI_WINDOW_PRINTFORM_H
#define GUI_WINDOW_PRINTFORM_H
#include "../../../includes/window/work.h"

typedef struct GuiPrintformCfg GuiPrintformCfg;

// the sizes in unscaled pixels: a row's height, the label column's width, the padding and a box's side. Then the text
// size
#define GUI_PRINTFORM_ROW 26
#define GUI_PRINTFORM_LABEL 110
#define GUI_PRINTFORM_PAD 10
#define GUI_PRINTFORM_BOX 12
#define GUI_PRINTFORM_SIZE 13u

// The form set for the view under `key`, titled `title`. Its path is `path`, a whole path, where the form has none yet.
// Then the view under `key` printed with the form's settings as they stand. 1, or 0 with why into `err_msg`
void gui_printform_set(const GuiPrintformCfg *args);
int gui_printform_print(const GuiPrintformCfg *args);
struct GuiPrintformCfg
{
    const char *key;
    const char *title;
    const char *path;
    VerbaLinea *err_msg;
};

// the form's table of the work's views
extern const GuiWorkTable gui_printform_table;

#endif
