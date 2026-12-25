// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// print_form.c: the settings of the print and its two commands. The print takes the text of the view that was on
// display as the command came
#include "print_form.h"

#include "print.h"

#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/messages/messages.h"

// the most copies of one print
#define FORM_COPIES_MAX 999ULL

// the papers in the order that a turn goes through them, as the print names them
static const char *const s_papers[2] = {"a4", "letter"};

static CliPrintForm s_form = {.paper = "a4"};
// The view to print and its title. `offered` is the path that the last command gave the form. A path of the reader is
// another text, and it stays for the next file
static char s_key[NAME_MAX_LEN];
static char s_title[PATH_MAX_LEN];
static char s_offered[PATH_MAX_LEN];

// one print: where its failure goes, and what came of it
typedef struct
{
    VerbaLinea *err_msg;
    int printed;
} FormPrint;

const CliPrintForm *cli_print_form(void)
{
    return &s_form;
}

void cli_print_form_turned(unsigned int state)
{
    if (state == CLI_PRINT_FORM_PAPER)
    {
        s_form.paper = (s_form.paper == s_papers[0]) ? s_papers[1] : s_papers[0];
    }
    else if (state == CLI_PRINT_FORM_LANDSCAPE)
    {
        s_form.landscape = !s_form.landscape;
    }
    else if (state == CLI_PRINT_FORM_GRAY)
    {
        s_form.gray = !s_form.gray;
    }
}

int cli_print_form_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (at >= CLI_PRINT_FORM_TEXTS)
    {
        return 0;
    }
    if (length >= (PATH_MAX_LEN - s_form.length[at]))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("view-files.path-longer-than-path"), .failed = 1});
        return 0;
    }
    char *const end = s_form.text[at] + s_form.length[at];
    memor.cpy(&(MemoriaCfg){.dst = end, .src = text, .bytes = (embed_word)length});
    end[length] = '\0';
    s_form.length[at] += length;
    return 1;
}

void cli_print_form_erased(unsigned int at)
{
    if (at >= CLI_PRINT_FORM_TEXTS)
    {
        return;
    }
    // the bytes that continue a character go with the byte that starts it
    char *const text = s_form.text[at];
    int more = s_form.length[at] != 0ULL;
    while (more)
    {
        s_form.length[at] -= 1ULL;
        more = (s_form.length[at] != 0ULL) && (((unsigned char)text[s_form.length[at]] & 0xC0u) == 0x80u);
    }
    text[s_form.length[at]] = '\0';
}

// the text of the view printed with the settings, as the document gives it whole
static void form_text_printed(const EachTextLengthCfg *args)
{
    FormPrint *const print = args->context;
    const char *const copies_text = s_form.text[CLI_PRINT_FORM_COPIES];
    const char *stop = NULL;
    const unsigned long long copies = cellul.to_ulong(&(TransfiguroCfg){.src = copies_text, .end = &stop});
    const int counted = (stop != copies_text) && (copies != 0ULL) && (copies <= FORM_COPIES_MAX);
    // a path that is not whole starts at the folder of the tree
    char whole[PATH_MAX_LEN];
    const char *const path = s_form.text[CLI_PRINT_FORM_PATH];
    const char *const root = command_line_root();
    const int joined = (root != NULL) && (EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = path) == 0ULL);
    if (joined)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = whole);
    }
    print->printed = cli_print_document(&(CliPrintTextOutCfg){.title = s_title,
                                                              .text = args->text,
                                                              .size = args->length,
                                                              .paper = s_form.paper,
                                                              .landscape = s_form.landscape,
                                                              .gray = s_form.gray,
                                                              .pages = s_form.text[CLI_PRINT_FORM_PAGES],
                                                              // the copies are at most FORM_COPIES_MAX
                                                              .copies = counted ? (unsigned int)copies : 1u,
                                                              .uri = s_form.text[CLI_PRINT_FORM_URI],
                                                              .path = joined ? whole : path,
                                                              .err_msg = print->err_msg});
}

int cli_print_form_printed(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    FormPrint print = {&err_msg, 0};
    const int to_printer = s_form.length[CLI_PRINT_FORM_URI] != 0ULL;
    if (!to_printer && (s_form.length[CLI_PRINT_FORM_PATH] == 0ULL))
    {
        mmgr_line_put(&err_msg, command_line_message("printform.path-uri-empty"));
    }
    else
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_key, .each = form_text_printed,
                         .context = &print);
    }
    const int named = mmgr_line_finish(&err_msg) != 0ULL;
    const char *const went = s_form.text[to_printer ? CLI_PRINT_FORM_URI : CLI_PRINT_FORM_PATH];
    const char *const failed = named ? why : command_line_message("window-notice.print-failed");
    notice_post(&(NoticesCfg){.text = print.printed ? went : failed, .failed = !print.printed});
    return print.printed;
}

// The form set for the file on display. The path becomes the path of the file with `.pdf` after it, except where the
// reader gave another one. 1, or 0 with a notice where no file is on display
static int form_set(const char *root)
{
    const int displayed = editor_view_displayed();
    // the view on display is among the views where it is not negative
    if ((displayed < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = s_key}) ||
        !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = s_title}))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("print.no-file"), .failed = 1});
        return 0;
    }
    char *const path = s_form.text[CLI_PRINT_FORM_PATH];
    if ((path[0] != '\0') && !cellul.eq(&(CatenaFinitaCfg){.src = path, .other = s_offered, .cap = sizeof(s_offered)}))
    {
        return 1;
    }
    VerbaLinea line = {s_offered, sizeof(s_offered), 0ULL};
    mmgr_line_put(&line, (root != NULL) ? root : "");
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, s_title);
    mmgr_line_put(&line, ".pdf");
    if (mmgr_line_finish(&line) == 0ULL)
    {
        s_offered[0] = '\0';
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = path, .src = s_offered, .cap = PATH_MAX_LEN});
    s_form.length[CLI_PRINT_FORM_PATH] = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
    return 1;
}

int cli_print_form_command(const CliViewCommandsCfg *args)
{
    const int here = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "print-here", .cap = LABEL_MAX_LEN});
    if (!here && !cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "print", .cap = LABEL_MAX_LEN}))
    {
        return 0;
    }
    const int set = form_set(args->root);
    if (set && !here)
    {
        cli_view_commands_over_set(CLI_VIEW_OVER_PRINT);
    }
    *args->ran_out = set && (!here || cli_print_form_printed());
    return 1;
}
