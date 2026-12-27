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

// the most prints at one time, those that wait among them
#define FORM_PRINTS 4u

// One print: a copy of the settings and of the text as the command came, the text in a movable cell of `size` bytes.
// `goes_to` is the printer or the file as the reader wrote it. The thread alone has the record from the begin until
// `ended` is 1, and then `printed` and `why` tell what came of it. `serial` is 0 where the record holds no print. A
// print with `begun` 0 waits for an older one to the same place, because two writes of one file would mix
typedef struct
{
    Thread thread;
    embed_atomic_u32 ended;
    unsigned long long serial;
    int begun;
    const CarcerMovableEntry *text;
    unsigned long long size;
    const char *paper;
    int landscape;
    int gray;
    unsigned int copies;
    char title[PATH_MAX_LEN];
    char pages[PATH_MAX_LEN];
    char uri[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char goes_to[PATH_MAX_LEN];
    int printed;
    char why[ERR_MSG_MAX_LEN];
} FormPrint;

static FormPrint s_prints[FORM_PRINTS];
static unsigned long long s_print_serial;
// the wake of the view's thread, which an ended print calls. EMBED_NULL where no window began the module
static void (*s_print_woken)(void);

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

// The print of a record, a job of the jobs' ring of threads.c. The layout, the write of the file and the answer of the
// printer can each take seconds. A close of the program waits for the end, because the run holds a pass of the pool
static void form_print_run(void *context)
{
    FormPrint *const print = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    VerbaLinea err_msg = {print->why, EMBED_SIZEOF(print->why), 0ULL};
    char *const text = g_platform_guard->temporary_buf_alloc(print->size + 1ULL, g_print_owner);
    if (text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = print->text, .offset = 0ULL, .dst = text, .bytes = (embed_word)print->size});
        text[print->size] = '\0';
        print->printed = cli_print_document(&(CliPrintTextOutCfg){.title = print->title,
                                                                  .text = text,
                                                                  .size = print->size,
                                                                  .paper = print->paper,
                                                                  .landscape = print->landscape,
                                                                  .gray = print->gray,
                                                                  .pages = print->pages,
                                                                  .copies = print->copies,
                                                                  .uri = print->uri,
                                                                  .path = print->path,
                                                                  .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(text, g_print_owner);
    (void)mmgr_line_finish(&err_msg);
    void (*const woken)(void) = s_print_woken;
    EMBED_ATOMIC_STORE(&print->ended, 1u);
    if (woken != EMBED_NULL)
    {
        woken();
    }
    platform_pool_pass_left(&pass);
}

// whether an older print goes to the place of `print`
static int form_print_waits(const FormPrint *print)
{
    int waits = 0;
    for (unsigned int at = 0u; !waits && (at < FORM_PRINTS); at += 1u)
    {
        const FormPrint *const other = &s_prints[at];
        waits = (other->serial != 0ULL) && (other->serial < print->serial) &&
                cellul.eq(&(CatenaFinitaCfg){.src = other->uri, .other = print->uri, .cap = PATH_MAX_LEN}) &&
                ((print->uri[0] != '\0') ||
                 cellul.eq(&(CatenaFinitaCfg){.src = other->path, .other = print->path, .cap = PATH_MAX_LEN}));
    }
    return waits;
}

// each print that waits for no other one given to a thread, or run here where the jobs' ring cannot start one
static void form_prints_begun(void)
{
    for (unsigned int at = 0u; at < FORM_PRINTS; at += 1u)
    {
        FormPrint *const print = &s_prints[at];
        if ((print->serial == 0ULL) || print->begun || form_print_waits(print))
        {
            continue;
        }
        print->begun = 1;
        print->thread = (Thread){form_print_run, print, PLATFORM_PRIORITY_WORK, {0}, 0u};
        if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &print->thread))
        {
            form_print_run(print);
        }
    }
}

// the text of the view copied into the movable cell of the print, as the document gives it whole
static void form_text_copied(const EachTextLengthCfg *args)
{
    FormPrint *const print = args->context;
    print->text = g_platform_guard->movable_buf_alloc(args->length + 1ULL, g_print_owner);
    print->size = args->length;
    if (print->text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = print->text, .offset = 0ULL, .src = args->text, .bytes = (embed_word)args->length});
    }
}

// the settings of the form copied into the print
static void form_settings_copied(FormPrint *print)
{
    const char *const copies_text = s_form.text[CLI_PRINT_FORM_COPIES];
    const char *stop = EMBED_NULL;
    const unsigned long long copies = cellul.to_ulong(&(TransfiguroCfg){.src = copies_text, .end = &stop});
    const int counted = (stop != copies_text) && (copies != 0ULL) && (copies <= FORM_COPIES_MAX);
    // the copies are at most FORM_COPIES_MAX
    print->copies = counted ? (unsigned int)copies : 1u;
    print->paper = s_form.paper;
    print->landscape = s_form.landscape;
    print->gray = s_form.gray;
    // a path that is not whole starts at the folder of the tree
    const char *const path = s_form.text[CLI_PRINT_FORM_PATH];
    const char *const root = command_line_root();
    if ((root != EMBED_NULL) && (EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = path) == 0ULL))
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = print->path);
    }
    else
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = print->path, .src = path, .cap = PATH_MAX_LEN});
    }
    const char *const uri = s_form.text[CLI_PRINT_FORM_URI];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = print->title, .src = s_title, .cap = PATH_MAX_LEN});
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = print->pages, .src = s_form.text[CLI_PRINT_FORM_PAGES], .cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = print->uri, .src = uri, .cap = PATH_MAX_LEN});
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = print->goes_to, .src = (uri[0] != '\0') ? uri : path, .cap = PATH_MAX_LEN});
}

void cli_print_form_begin(void (*woken)(void))
{
    s_print_woken = woken;
}

int cli_print_form_printed(void)
{
    if ((s_form.length[CLI_PRINT_FORM_URI] == 0ULL) && (s_form.length[CLI_PRINT_FORM_PATH] == 0ULL))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("printform.path-uri-empty"), .failed = 1});
        return 0;
    }
    FormPrint *print = EMBED_NULL;
    for (unsigned int at = 0u; (print == EMBED_NULL) && (at < FORM_PRINTS); at += 1u)
    {
        print = (s_prints[at].serial == 0ULL) ? &s_prints[at] : EMBED_NULL;
    }
    if (print != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = print, .val = 0, .bytes = EMBED_SIZEOF(*print)});
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_key, .each = form_text_copied,
                         .context = print);
    }
    if ((print == EMBED_NULL) || (print->text == EMBED_NULL))
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.print-failed"), .failed = 1});
        return 0;
    }
    form_settings_copied(print);
    s_print_serial += 1ULL;
    print->serial = s_print_serial;
    form_prints_begun();
    return 1;
}

int cli_print_form_waits(void)
{
    int waits = 0;
    for (unsigned int at = 0u; !waits && (at < FORM_PRINTS); at += 1u)
    {
        waits = s_prints[at].serial != 0ULL;
    }
    return waits;
}

void cli_print_form_step(void)
{
    for (unsigned int at = 0u; at < FORM_PRINTS; at += 1u)
    {
        FormPrint *const print = &s_prints[at];
        if ((print->serial == 0ULL) || !print->begun || (EMBED_ATOMIC_LOAD(&print->ended) == 0u))
        {
            continue;
        }
        // the print ended as its last act but the wake, and its ticket ends at once after
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &print->thread);
        (void)g_platform_guard->movable_buf_release(print->text, g_print_owner);
        print->text = EMBED_NULL;
        const char *const failed =
            (print->why[0] != '\0') ? print->why : command_line_message("window-notice.print-failed");
        notice_post(&(NoticesCfg){.text = print->printed ? print->goes_to : failed, .failed = !print->printed});
        print->serial = 0ULL;
    }
    form_prints_begun();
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
    if ((path[0] != '\0') &&
        !cellul.eq(&(CatenaFinitaCfg){.src = path, .other = s_offered, .cap = EMBED_SIZEOF(s_offered)}))
    {
        return 1;
    }
    VerbaLinea line = {s_offered, EMBED_SIZEOF(s_offered), 0ULL};
    mmgr_line_put(&line, (root != EMBED_NULL) ? root : "");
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
