// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// print_form.h: the settings of the print and its two commands. Print opens the form over the editor, and Print Here
// prints with the settings as they are. The window draws the form (print_form.c)
#ifndef CLI_PRINT_FORM_H
#define CLI_PRINT_FORM_H
#include "../command_line/view_commands.h"

// the settings with a text: the file of the PDF, the printer, the pages and the copies
#define CLI_PRINT_FORM_PATH 0u
#define CLI_PRINT_FORM_URI 1u
#define CLI_PRINT_FORM_PAGES 2u
#define CLI_PRINT_FORM_COPIES 3u
#define CLI_PRINT_FORM_TEXTS 4u
// the settings with a state: the paper, the page on its side, and the gray
#define CLI_PRINT_FORM_PAPER 0u
#define CLI_PRINT_FORM_LANDSCAPE 1u
#define CLI_PRINT_FORM_GRAY 2u

// The form: the text of each setting with its bytes, the name of the paper, and the two states. They last as long as
// the program, for the next print
typedef struct
{
    char text[CLI_PRINT_FORM_TEXTS][PATH_MAX_LEN];
    unsigned long long length[CLI_PRINT_FORM_TEXTS];
    const char *paper;
    int landscape;
    int gray;
} CliPrintForm;

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_print_form_command(const CliViewCommandsCfg *args);
const CliPrintForm *cli_print_form(void);
// the next paper, or the other state of the setting `state`, one of CLI_PRINT_FORM_PAPER, LANDSCAPE and GRAY
void cli_print_form_turned(unsigned int state);
// `length` bytes of `text` put after the text of the setting `at`. 1, or 0 with a notice where they do not fit
int cli_print_form_typed(unsigned int at, const char *text, unsigned long long length);
// the last character of the setting `at` gone
void cli_print_form_erased(unsigned int at);
// The file that the form is for, given to a thread that prints it with the settings. 1, or 0 with a notice where no
// print begins. As the print ends, the step posts a notice with the place it went to, or with why it failed
int cli_print_form_printed(void);
// the function that wakes the thread of the view, for a print that ends on another thread
void cli_print_form_begin(void (*woken)(void));
// each ended print taken, with its notice, and each print that waited for it begun. The thread of the view calls it
void cli_print_form_step(void);
// whether a print goes on or waits
int cli_print_form_waits(void);

#endif
