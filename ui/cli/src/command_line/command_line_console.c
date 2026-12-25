// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_console.c: the commands that the command line runs itself, in the terminal. That is the keys, and what
// impero is and its tree. Also the reports of errors that go on their own, turned on or off, and the bug report page
// opened. Also a search of the tree, the plugins, the reader's stylesheet, the toolchains, tessera's service, and a
// clone. Then the tree's dev container brought up and a window opened on it, and files formatted, run and validated.
//
// Also the tree's jobs listed, shown and run, and its tests and its bridge listed. Then the words of `imp protocol`,
// sent to a window open on the tree, or run here. Last, a word that names a file of the tree
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/compute/tessera_service/tessera_service.h"
#include "../../../../includes/develop/deploy/devcontainer.h"
#include "../../../../includes/develop/runner/runner.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/program/install/install.h"
#include "../../../../includes/program/machine/reach.h"
#include "../../../../includes/program/machine/report.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../comms/sessions.h"
#include "../editor/files.h"
#include "../programs/disasm_verify.h"
#include "../remote/remote.h"
#include "../runs/protocol.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// What one call works in: its scratch texts, a cell of the temporary tier that each entry takes and gives back. Also
// whether the command got to no part of the console
typedef struct
{
    char line[1u << 16u];
    char err_buf[1u << 14u];
    char root[PATH_MAX_LEN];
    int none;
} CliConsoleScratch;

typedef struct
{
    const char *one;
    const char *other;
    const VerbaLinea *err_msg;
    const char *word_text;
    const char *named;
    const char *const *words;
    unsigned int count;
    const char *root;
    const char *command;
    int *code;
    VerbaLinea *out_line;
    CliConsoleScratch *scratch;
} CommandLineConsoleCtx;
// why given written to the errors
EMBED_INLINE void console_err_print(const CommandLineConsoleCtx *args)
{
    EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = args->err_msg->out,
               .size = mmgr_line_ok(args->err_msg) ? args->err_msg->at : 0ULL);
}

// `imp help auto-report [on|off]`: the reports of errors that go on their own turned on or off, or which the call
// reported
EMBED_INLINE int console_auto_report(const CommandLineConsoleCtx *args)
{
    if (args->word_text == NULL)
    {
        EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = report_auto() ? "on" : "off");
        return 0;
    }
    if ((!cellul.eq(&(CatenaFinitaCfg){.src = args->word_text, .other = "on", .cap = POOL_BYTES})) &&
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->word_text, .other = "off", .cap = POOL_BYTES})))
    {
        VerbaLinea line = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "command-line-console.neither-nor-off",
                                               .out = &line,
                                               .names = (const char *const[]){"word"},
                                               .values = (const char *const[]){args->word_text},
                                               .count = 1u});
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = args->scratch->line,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
        return WRONG;
    }
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    if (!EMBED_CALL(report_on.set_auto, ReportOnCfg,
                    .on = cellul.eq(&(CatenaFinitaCfg){.src = args->word_text, .other = "on", .cap = POOL_BYTES}),
                    .err_msg = &err_msg))
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    return 0;
}

// What one call of console_report_page works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char url[REPORT_URL];
} CliConsoleReportPageCell;

// console_report_page, working in `cell`
EMBED_INLINE int console_report_page_with(const CommandLineConsoleCtx *args, CliConsoleReportPageCell *cell)
{
    const char *named = args->named;
    char title_text[1u << 12u];
    VerbaLinea title = {title_text, sizeof(title_text), 0ULL};
    const int known = (args->count > 0u) &&
                      EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = args->words[0]);
    for (unsigned int at = known ? 1u : 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&title, (title.at > 0ULL) ? " " : "");
        mmgr_line_put(&title, args->words[at]);
    }
    (void)mmgr_line_finish(&title);
    char root_text[PATH_MAX_LEN];
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    const int has_root = EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = root_text,
                                    .err_msg = &err_msg);
    const Report supplied = {known ? args->words[0] : "unknown", title_text, "", "", "", "imp"};
    VerbaLinea url = {cell->url, sizeof(cell->url), 0ULL};
    EMBED_CALL(report_root_out.page, ReportRootOutCfg, .report = &supplied, .root = has_root ? root_text : NULL,
               .out = &url);
    (void)mmgr_line_finish(&url);
    EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = cell->url);
    err_msg.at = 0ULL;
    if (!EMBED_CALL(report_err_msg.open_page, ReportErrMsgCfg, .url = cell->url, .err_msg = &err_msg))
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    return 0;
}

// `imp help report-issue [category] [title]`: the bug report page opened, with what the caller gave filled in
EMBED_INLINE int console_report_page(const CommandLineConsoleCtx *args)
{
    CliConsoleReportPageCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_command_line_owner);
    if (cell == NULL)
    {
        return NO_CODE;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = console_report_page_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}

// a docker line printed as the dev container comes up
static void console_docker_line(const EachLineSizeCfg *args)
{
    CliConsoleScratch *const scratch = args->context;
    const char *text = args->line;
    VerbaLinea line = {scratch->line, sizeof(scratch->line), 0ULL};
    mmgr_line_put(&line, "$ ");
    mmgr_line_put_n(&line, text, args->size);
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = scratch->line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// What one call of console_dev_container works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Plan plan;
} CliConsoleDevContainerCell;

// console_dev_container, working in `cell`
EMBED_INLINE int console_dev_container_with(const CommandLineConsoleCtx *args, CliConsoleDevContainerCell *cell)
{
    const char *named = args->named;
    char root_text[PATH_MAX_LEN];
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    if (!EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = root_text,
                    .err_msg = &err_msg))
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    if (!EMBED_CALL(devcontainer_root.plan, DevcontainerRootCfg, .root = root_text, .plan_out = &cell->plan,
                    .err_msg = &err_msg))
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return WRONG;
    }
    char address[PATH_MAX_LEN];
    const QuerySink sink = {console_docker_line, args->scratch};
    if (!EMBED_CALL(devcontainer_err_msg.up, DevcontainerErrMsgCfg, .plan = &cell->plan, .sink = sink,
                    .address = address, .err_msg = &err_msg))
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = address);
    return 0;
}

// the tree's dev container brought up as its description specifies, docker's output displayed as it comes, and its
// address written
EMBED_INLINE int console_dev_container(const CommandLineConsoleCtx *args)
{
    CliConsoleDevContainerCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_command_line_owner);
    if (cell == NULL)
    {
        return NO_CODE;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = console_dev_container_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}

// a line of `imp protocol` written to the output
static void console_protocol_line(const EachLineSizeCfg *args)
{
    const char *text = args->line;
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = text, .size = args->size);
}

// What one call of console_protocol works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    ReachAnswer answer;
} CliConsoleProtocolCell;

// console_protocol, working in `cell`
EMBED_INLINE int console_protocol_with(const CommandLineConsoleCtx *args, CliConsoleProtocolCell *cell)
{
    const char *root = args->root;
    const char *command = args->command;
    const char *const *words = args->words;
    unsigned int count = args->count;
    char value[16];
    const int inside_a_job = EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx,
                                        .name = RUN_VARIABLE, .value_out = value, .capacity = sizeof(value));
    const int read_state =
        (cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "decode", .cap = POOL_BYTES})) ||
        ((cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "tables", .cap = POOL_BYTES})) && (count > 0u) &&
         ((cellul.eq(&(CatenaFinitaCfg){.src = words[0], .other = "read", .cap = POOL_BYTES})) ||
          (cellul.eq(&(CatenaFinitaCfg){.src = words[0], .other = "fields", .cap = POOL_BYTES}))));
    if (!inside_a_job && !read_state)
    {
        VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
        const int requested =
            EMBED_CALL(reach_menu.request, ReachMenuCfg, .root = root, .menu = "protocol", .command = command,
                       .request = words, .count = count, .answer = &cell->answer, .err_msg = &err_msg);
        if (requested == 0)
        {
            EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
            return WRONG;
        }
        // the window of another program, as that of r2d, has no protocol, and then the command runs here
        if ((requested > 0) && !cell->answer.other)
        {
            const int answered = cell->answer.text[0] != '\0';
            if (answered && cell->answer.done)
            {
                EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = cell->answer.text);
            }
            if (answered && !cell->answer.done)
            {
                EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx, .text = cell->answer.text);
            }
            return cell->answer.done ? 0 : WRONG;
        }
    }
    static const char *s_all[LAUNCH_ARGS + 1u];
    const unsigned int arg_count = (count < LAUNCH_ARGS) ? count : LAUNCH_ARGS;
    s_all[0] = command;
    for (unsigned int at = 0u; at < arg_count; at += 1u)
    {
        s_all[at + 1u] = words[at];
    }
    const QuerySink sink = {console_protocol_line, NULL};
    const int code = EMBED_CALL(cli_protocol.run, CliProtocolCfg, .root = root, .words = s_all, .count = arg_count + 1u,
                                .sink = sink);
    return (code < 0) ? WRONG : code;
}

// the words of `imp protocol`, sent to a window open on the tree. The window runs the protocol command as its job and
// shows the run in its protocol panel. With none open, they run here. So does the job's own command, which carries the
// window's interface in its environment and must not reach the window again. A reading, `decode`, and the two readings
// of a pulled table print here, and are no job of the window's
EMBED_INLINE int console_protocol(const CommandLineConsoleCtx *args)
{
    CliConsoleProtocolCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_command_line_owner);
    if (cell == NULL)
    {
        return NO_CODE;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = console_protocol_with(args, cell);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}

// what a new user.css contains: a note on what it is for
#define CONSOLE_USER_CSS                                                                                               \
    "/* impero positions this stylesheet over its own, last, and reads it again each time the window\n"                \
    "   comes back to the front. Every color and font the app uses is a variable, named as\n"                          \
    "   Preferences lists them. This rule sets two of them for both schemes:\n\n"                                      \
    "   :root[data-scheme] { --fuse-fire: #ff7a1a; --code: \"Fira Code\", monospace; }\n\n"                            \
    "   Any other rule of CSS works here as well. */\n"

// `imp file user-css`: the path of user.css in the own folder of orior, which the call makes where it is not there
static int console_user_css(const CommandLineConsoleCtx *args)
{
    char path[PATH_MAX_LEN];
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    char folder[PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    int made = EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder);
    if (made)
    {
        mmgr_line_put(&line, folder);
        mmgr_line_put(&line, "/user.css");
        made = mmgr_line_finish(&line) != 0ULL;
    }
    if (!made)
    {
        mmgr_line_put(&err_msg, command_line_message("command-line-console.cannot-find-settings"));
    }
    made = made && EMBED_CALL(path_text_err_msg_internal.home_file_ensure, PathTextErrMsgCtx, .path = path,
                              .text = CONSOLE_USER_CSS, .err_msg = &err_msg);
    if (!made)
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = path);
    return 0;
}

// a line of the install's account printed
static void console_install_said(void *context, const char *text)
{
    (void)context;
    EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = text);
}

// a question of the install printed, and the reader's line read from the terminal. 1 where it begins with y. 0 where it
// does not, or where no terminal is there to answer
static int console_install_asked(void *context, const char *question)
{
    (void)context;
    EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = question);
    if (!query_terminal_is())
    {
        return 0;
    }
    char answer[64];
    const unsigned long long read = EMBED_CALL(query_capacity_line_internal.terminal_line_read, QueryCapacityLineCtx,
                                               .line = answer, .capacity = sizeof(answer));
    return (read != QRY_MEMBER_UNREAD) && ((answer[0] == 'y') || (answer[0] == 'Y'));
}

// The programs that the install places. The install needs imp, and it goes on without the window or r2d. The window
// starts r2d from its own folder, and thus r2d has no name on the PATH
static const InstallProgram s_install_programs[] = {
    {.name = "imp", .required = 1, .on_path = 1},
    {.name = "tab", .absent = "install.window-program-absent", .on_path = 1},
    {.name = "r2d"},
};
#define CONSOLE_INSTALL_PROGRAMS ((unsigned int)(sizeof(s_install_programs) / sizeof(s_install_programs[0])))
_Static_assert(CONSOLE_INSTALL_PROGRAMS <= INSTALL_PROGRAMS_MOST, "an install places INSTALL_PROGRAMS_MOST at most");

// `imp file install [folder] [--accept] [--yes] [--no-imp] [--no-tab] [--aliases]` and
// `imp file uninstall [--files] [--yes]`: the code to exit with
EMBED_INLINE int console_install(const CommandLineConsoleCtx *args)
{
    InstallOptions options;
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    const int uninstall = cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "uninstall", .cap = POOL_BYTES});
    int done = EMBED_CALL(install_install.options, InstallCfg, .words = args->words, .count = args->count,
                          .programs = s_install_programs, .program_count = CONSOLE_INSTALL_PROGRAMS,
                          .options = &options, .err_msg = &err_msg);
    if (done)
    {
        const InstallCfg run = {.programs = s_install_programs,
                                .program_count = CONSOLE_INSTALL_PROGRAMS,
                                .options = &options,
                                .err_msg = &err_msg,
                                .say = console_install_said,
                                .asked = console_install_asked};
        done = uninstall ? install_install.uninstall(&run) : install_install.install(&run);
    }
    if (!done)
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    return 0;
}

// `imp file tessera <job>`: a job of the system's tessera daemon as a service (tessera_service.h), on the named tree,
// and the code to exit with
EMBED_INLINE int console_tessera(const CommandLineConsoleCtx *args)
{
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    // The word is the first of the command's words where its count is 1, and a command line holds no NULL among its
    // words. The coverage report drops the test of NULL, which never passes
    if ((args->count != 1u) || (args->word_text == NULL)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-console.tessera-takes-one",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"jobs"},
                                               .values = (const char *const[]){TESSERA_SERVICE_JOBS},
                                               .count = 1u});
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return WRONG;
    }
    const int done =
        EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = args->named, .root = args->scratch->root,
                   .err_msg = &err_msg) &&
        EMBED_CALL(tessera_service.asked, TesseraServiceCfg, .job = args->word_text, .root = args->scratch->root,
                   .say = console_install_said, .context = NULL, .err_msg = &err_msg);
    if (!done)
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    return 0;
}

// the commands that need no tree, each run: 1 with the code to exit with into `code`, or 0 where `command` is none of
// them
EMBED_INLINE int console_treeless(const CommandLineConsoleCtx *args)
{
    const char *named = args->named;
    const char *const *words = args->words;
    unsigned int count = args->count;
    int *code = args->code;
    const char *const first = (count > 0u) ? words[0] : NULL;
    char root_text[PATH_MAX_LEN];
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "keys", .cap = POOL_BYTES}))
    {
        command_line_keys();
        *code = 0;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "about", .cap = POOL_BYTES}))
    {
        EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = "imp " VERSION);
        VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
        if (EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = root_text,
                       .err_msg = &err_msg))
        {
            EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = root_text);
        }
        *code = 0;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "auto-report", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(console_auto_report, CommandLineConsoleCtx, .scratch = args->scratch, .word_text = first);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "search", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(command_line_words_count_internal.console_search, CommandLineWordsCountCtx, .named = named,
                           .words = words, .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "plugins", .cap = POOL_BYTES}))
    {
        *code = plugins_list();
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "new-plugin", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(command_line_words_count_internal.new_plugin, CommandLineWordsCountCtx, .words = words,
                           .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "user-css", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(console_user_css, CommandLineConsoleCtx, .scratch = args->scratch, .command = args->command);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "toolchains", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(command_line_words_count_internal.toolchains_words, CommandLineWordsCountCtx, .words = words,
                           .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "install", .cap = POOL_BYTES}) ||
             cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "uninstall", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(console_install, CommandLineConsoleCtx, .scratch = args->scratch, .command = args->command,
                           .words = words, .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "tessera", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(console_tessera, CommandLineConsoleCtx, .scratch = args->scratch, .named = named,
                           .word_text = first, .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "clone", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(command_line_words_count_internal.clone_words, CommandLineWordsCountCtx, .words = words,
                           .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "dev-container", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(console_dev_container, CommandLineConsoleCtx, .scratch = args->scratch, .named = named);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "format", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(command_line_words_count_internal.format_files, CommandLineWordsCountCtx, .words = words,
                           .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "run-without-debugging", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(command_line_words_count_internal.run_file_words, CommandLineWordsCountCtx, .named = named,
                           .words = words, .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "validate", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(command_line_words_count_internal.validate_files, CommandLineWordsCountCtx, .words = words,
                           .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "disasm-verify", .cap = POOL_BYTES}))
    {
        *code =
            EMBED_CALL(cli_disasm_verify_words_table.words, CliDisasmVerifyWordsCfg, .words = words, .count = count);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "report-issue", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(console_report_page, CommandLineConsoleCtx, .scratch = args->scratch, .named = named,
                           .words = words, .count = count);
    }
    // The far end of the remote mode: the host that holds its sessions, and the serve that the near end's ssh runs. The
    // first word names the tree that they hold open, where one comes
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "remote-host", .cap = POOL_BYTES}) ||
             cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "remote-serve", .cap = POOL_BYTES}))
    {
        VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
        const int host = cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "remote-host", .cap = POOL_BYTES});
        const char *const tree = (count > 0u) ? words[0] : NULL;
        const int ran = host ? EMBED_CALL(cli_remote_host_table.run, CliRemoteCfg, .tree = tree, .err_msg = &err_msg)
                             : EMBED_CALL(cli_remote_host_table.serve, CliRemoteCfg, .tree = tree, .err_msg = &err_msg);
        if (!ran)
        {
            EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        }
        *code = ran ? 0 : WRONG;
    }
    // The far end of a session: each request read from the input runs as impero runs a command line. It runs on the
    // named tree where one is. With `--git` and the served tree's address, the call clones the tree into the folder
    // named first. Or it names the server as its remote, and the folder need not be a tree yet
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "relay", .cap = POOL_BYTES}))
    {
        VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
        const char *tree = NULL;
        const char *served = NULL;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if (cellul.eq(&(CatenaFinitaCfg){.src = words[at], .other = "--git", .cap = POOL_BYTES}))
            {
                served = (at + 1u < count) ? words[at + 1u] : "";
                at += 1u;
            }
            else
            {
                tree = words[at];
            }
        }
        if ((served == NULL) && (tree != NULL) &&
            !EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = tree, .root = root_text,
                        .err_msg = &err_msg))
        {
            EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
            *code = WRONG;
        }
        else if ((served != NULL) && (tree == NULL))
        {
            mmgr_line_put(&err_msg, command_line_message("command-line-console.served-project-needs-folder"));
            EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
            *code = WRONG;
        }
        else
        {
            const int ended = EMBED_CALL(cli_sessions.relay, CliSessionsCfg,
                                         .root = (served != NULL) ? tree : ((tree != NULL) ? root_text : NULL),
                                         .address = served, .err_msg = &err_msg);
            if (!ended)
            {
                EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
            }
            *code = ended ? 0 : WRONG;
        }
    }
    // on a session's far host: a state of the served tree fetched into the named tree, or the working folder's, and
    // checked out. The call prints the commit's hash
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "pull", .cap = POOL_BYTES}))
    {
        VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
        const int found = (named != NULL) ? EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named,
                                                       .root = root_text, .err_msg = &err_msg)
                                          : EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = root_text);
        if (!found)
        {
            if (err_msg.at == 0ULL)
            {
                mmgr_line_put(&err_msg, command_line_message("command-line-console.no-project-here-pull"));
            }
            EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
            *code = WRONG;
        }
        else
        {
            VerbaLinea hash = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
            const int pulled = EMBED_CALL(cli_sessions.pull, CliSessionsCfg, .root = root_text, .request = words,
                                          .count = count, .out = &hash, .err_msg = &err_msg);
            (void)mmgr_line_finish(&hash);
            if (pulled)
            {
                EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = args->scratch->line);
            }
            else
            {
                EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
            }
            *code = pulled ? 0 : WRONG;
        }
    }
    else
    {
        return 0;
    }
    return 1;
}

// the value that a setting's words write, as the node's `args_text` takes them, into `out_line`. That is `[on|off]` as
// true or false, and words that repeat, their args ending `...`, one to a line. Any other goes joined by spaces. 1, or
// 0 with why written
EMBED_INLINE int console_setting_value(const CommandLineConsoleCtx *args)
{
    VerbaLinea *const value = args->out_line;
    const char *const takes = (args->one != NULL) ? args->one : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = takes, .other = "[on|off]", .cap = POOL_BYTES}))
    {
        const int on = cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "on", .cap = POOL_BYTES});
        if (!on && !cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "off", .cap = POOL_BYTES}))
        {
            VerbaLinea line = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
            command_line_message_put(&(MessageCfg){.id = "command-line-console.neither-nor-off-2",
                                                   .out = &line,
                                                   .names = (const char *const[]){"words"},
                                                   .values = (const char *const[]){args->words[0]},
                                                   .count = 1u});
            EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = args->scratch->line,
                       .size = mmgr_line_ok(&line) ? line.at : 0ULL);
            return 0;
        }
        mmgr_line_put(value, on ? "true" : "false");
        return mmgr_line_finish(value) != 0ULL;
    }
    const unsigned long long takes_size = cellul.len(&(CatenaFinitaCfg){.src = takes, .cap = POOL_BYTES});
    const int lines = (takes_size >= 3ULL) &&
                      cellul.eq(&(CatenaFinitaCfg){.src = takes + takes_size - 3ULL, .other = "...", .cap = 4ULL});
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (at > 0u)
        {
            mmgr_line_ch(value, lines ? '\n' : ' ');
        }
        mmgr_line_put(value, args->words[at]);
    }
    return mmgr_line_finish(value) != 0ULL;
}

// What one call of command_line_console_setting works in, a cell of the temporary tier that the call takes and gives
// back
typedef struct
{
    ReachAnswer answer;
} CliConsoleSettingCell;

// command_line_console_setting, working in `cell`
static int cli_console_setting_in_cell(const CommandLineWordsCountCtx *args, CliConsoleSettingCell *cell,
                                       CliConsoleScratch *scratch)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("at-terminal.impero-cannot-find-settings"));
        return NO_CODE;
    }
    const char *const key = args->command;
    if (args->count == 0u)
    {
        StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_command_line_owner});
        // the text read out of the entries' cell into a cell of this call
        const unsigned long long size = state_entry_size(&(StateEntryCfg){.entries = &entries, .key = key});
        char *const located_text =
            (size != STATE_NONE) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_command_line_owner) : NULL;
        const char *const located =
            (located_text != NULL) ? state_entry_value(&(StateEntryCfg){
                                         .entries = &entries, .key = key, .out = located_text, .capacity = size + 1ULL})
                                   : NULL;
        if (located != NULL)
        {
            EMBED_CALL(command_line_internal.out, CommandLineCommandLineCtx, .text = located);
        }
        g_platform_guard->buf_release(located_text, g_command_line_owner);
        state_entries_release(&(StateEntriesCfg){.entries = &entries});
        return (located != NULL) ? 0 : WRONG;
    }
    VerbaLinea value = {scratch->line, sizeof(scratch->line), 0ULL};
    if (!EMBED_CALL(console_setting_value, CommandLineConsoleCtx, .scratch = scratch, .one = args->args_text,
                    .words = args->words, .count = args->count, .out_line = &value))
    {
        return WRONG;
    }
    VerbaLinea err_msg = {scratch->err_buf, sizeof(scratch->err_buf), 0ULL};
    if (!state_value_save(&(StateValueCfg){.folder = folder, .key = key, .value = scratch->line, .err_msg = &err_msg}))
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return WRONG;
    }
    char found_text[PATH_MAX_LEN];
    const int found = (args->named != NULL) ? EMBED_CALL(command_line_named.tree, CommandLineNamedCfg,
                                                         .named = args->named, .root = found_text, .err_msg = &err_msg)
                                            : EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found_text);
    err_msg.at = 0ULL;
    const char *const sent[2] = {key, scratch->line};
    const int requested = EMBED_CALL(reach_menu.request, ReachMenuCfg, .root = found ? found_text : NULL,
                                     .menu = "file", .command = "preferences", .request = sent, .count = 2u,
                                     .answer = &cell->answer, .err_msg = &err_msg);
    if (requested == 0)
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return WRONG;
    }
    // the window of another program, as that of r2d, reads the setting at its next start
    if ((requested > 0) && !cell->answer.done && !cell->answer.other)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx, .text = cell->answer.text);
        return WRONG;
    }
    return 0;
}

// command_line_console_setting, with its scratch texts in the cell `scratch`
static int cli_console_setting_with(const CommandLineWordsCountCtx *args, CliConsoleScratch *scratch)
{
    CliConsoleSettingCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_command_line_owner);
    if (cell == NULL)
    {
        return NO_CODE;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_console_setting_in_cell(args, cell, scratch);
    g_platform_guard->buf_release(cell, g_command_line_owner);
    return done;
}

int command_line_console_setting(const CommandLineWordsCountCtx *args)
{
    CliConsoleScratch *const scratch = g_platform_guard->temporary_buf_alloc(sizeof(*scratch), g_command_line_owner);
    if (scratch == NULL)
    {
        return NO_CODE;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = sizeof(*scratch)});
    const int done = cli_console_setting_with(args, scratch);
    g_platform_guard->buf_release(scratch, g_command_line_owner);
    return done;
}

// command_line_console, with its scratch texts in the cell `scratch`
static int cli_console_with(const CommandLineWordsCountCtx *args, CliConsoleScratch *scratch)
{
    const char *named = args->named;
    static const char *const s_protocol[] = {"course", "tables", "decode", "query",     "learn", "cross",
                                             "write",  "pairs",  "stick",  "retention", "sweep"};
    int code = 0;
    if (EMBED_CALL(console_treeless, CommandLineConsoleCtx, .scratch = scratch, .command = args->command,
                   .named = named, .words = args->words, .count = args->count, .code = &code))
    {
        return code;
    }
    VerbaLinea err_msg = {scratch->err_buf, sizeof(scratch->err_buf), 0ULL};
    if (!EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = scratch->root,
                    .err_msg = &err_msg))
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    const char *const first = (args->count > 0u) ? args->words[0] : NULL;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "list", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(command_line_word_internal.jobs_list, CommandLineWordCtx, .root = scratch->root,
                          .word_text = first);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "tests", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(command_line_root_internal.tests_list, CommandLineRootCtx, .root = scratch->root,
                          .words = args->words, .count = args->count);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "bridge", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(command_line_word_internal.bridge_words, CommandLineWordCtx, .root = scratch->root,
                          .word_text = first);
    }
    for (unsigned int at = 0u; at < sizeof(s_protocol) / sizeof(s_protocol[0]); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = s_protocol[at], .cap = POOL_BYTES}))
        {
            return EMBED_CALL(console_protocol, CommandLineConsoleCtx, .scratch = scratch, .root = scratch->root,
                              .command = args->command, .words = args->words, .count = args->count);
        }
    }
    // a job is Start's to run and Show's to show. Any other command that comes this far has no part in the console
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "start", .cap = POOL_BYTES}) &&
        !cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "show", .cap = POOL_BYTES}))
    {
        VerbaLinea line = {scratch->line, sizeof(scratch->line), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "at-terminal.no-part-imp",
                                               .out = &line,
                                               .names = (const char *const[]){"command"},
                                               .values = (const char *const[]){args->command},
                                               .count = 1u});
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = scratch->line,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
        scratch->none = 1;
        return WRONG;
    }
    if (first == NULL)
    {
        VerbaLinea line = {scratch->line, sizeof(scratch->line), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "command-line-console.needs-job-imp-run",
                                               .out = &line,
                                               .names = (const char *const[]){"command"},
                                               .values = (const char *const[]){args->command},
                                               .count = 1u});
        // The command here is start or show, and its message stays far below the line's room. The coverage report drops
        // the arm of a line past it
        EMBED_CALL(command_line_text_size_internal.err_line, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                   CommandLineTextSizeCtx, .text = scratch->line, .size = mmgr_line_ok(&line) ? line.at : 0ULL);
        return WRONG;
    }
    const Catalog *const catalog =
        EMBED_CALL(command_line_word_internal.catalog, CommandLineWordCtx, .root = scratch->root);
    err_msg.at = 0ULL;
    const unsigned int job =
        EMBED_CALL(command_line_catalog_among_internal.job_by_name, CommandLineCatalogAmongCtx, .catalog = catalog,
                   .among = NULL, .among_count = 0u, .name = first, .err_msg = &err_msg);
    if (job == CATALOG_NONE)
    {
        EMBED_CALL(console_err_print, CommandLineConsoleCtx, .err_msg = &err_msg);
        return NO_CODE;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "show", .cap = POOL_BYTES}))
    {
        EMBED_CALL(command_line_root_internal.job_show, CommandLineRootCtx, .root = scratch->root, .catalog = catalog,
                   .job = job);
        return 0;
    }
    return EMBED_CALL(command_line_root_internal.job_run, CommandLineRootCtx, .root = scratch->root, .catalog = catalog,
                      .job = job, .words = args->words + 1, .count = args->count - 1u);
}

int command_line_console(const CommandLineWordsCountCtx *args)
{
    CliConsoleScratch *const scratch = g_platform_guard->temporary_buf_alloc(sizeof(*scratch), g_command_line_owner);
    if (scratch == NULL)
    {
        return NO_CODE;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = sizeof(*scratch)});
    const int done = cli_console_with(args, scratch);
    // The command's telemetry line to the error stream where ORIOR_TELEMETRY names a value, as the window writes its
    // own: `command <chain> console <outcome>`. The outcome is ran, refused where it ended with an error, or none
    char telemetry[8];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TELEMETRY",
                   .value_out = telemetry, .capacity = sizeof(telemetry)) &&
        (telemetry[0] != '\0'))
    {
        VerbaLinea line = {scratch->line, sizeof(scratch->line), 0ULL};
        mmgr_line_put(&line, "command ");
        mmgr_line_put(&line, args->command);
        mmgr_line_put(&line, scratch->none ? " console none" : ((done == 0) ? " console ran" : " console refused"));
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = scratch->line,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    }
    g_platform_guard->buf_release(scratch, g_command_line_owner);
    return done;
}

int command_line_file_word(const CommandLineOutCtx *args)
{
    const char *named = args->named;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    // the path is the word before a line and a column, each a colon and digits, that follow it
    embed_word path = cellul.len(&(CatenaFinitaCfg){.src = args->word_text, .cap = POOL_BYTES});
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        embed_word colon = path;
        colon = (embed_word)EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->word_text,
                                       .at = colon, .set = ":");
        int digits = (colon > 0u) && (colon < path);
        {
            embed_word at = colon;
            while ((at < path) && digits)
            {
                // Explicit cast reads the byte as its code point
                digits = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->word_text[at]});
                at += 1u;
            }
        }
        if (digits && (colon > 1u))
        {
            path = colon - 1u;
        }
    }
    char supplied[PATH_MAX_LEN];
    if (path >= sizeof(supplied))
    {
        return -1;
    }
    memor.cpy(&(MemoriaCfg){.dst = supplied, .src = args->word_text, .bytes = path});
    supplied[path] = '\0';
    char full[PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = supplied, .full = full,
                    .capacity = sizeof(full)) ||
        !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = full))
    {
        return -1;
    }
    char root_text[PATH_MAX_LEN];
    if (!EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named, .root = root_text,
                    .err_msg = err_msg))
    {
        return 0;
    }
    const embed_word root = cellul.len(&(CatenaFinitaCfg){.src = root_text, .cap = POOL_BYTES});
    // a root of no bytes holds every whole path, as a path of Windows begins with its drive and not a separator
    const int separated = (root == 0u) || (root_text[root - 1u] == '/') || (root_text[root - 1u] == '\\');
    // A tree's root is a folder, and `full` names a file. A file's path that begins with the root thus runs past it,
    // and the test of its end never fails. The coverage report drops that test
    if (!EMBED_CALL(text_size_one.same, TextSizeOneCfg, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                    .one = full, .other_pointer = root_text, .size = root) ||
        (!separated && (full[root] != '/') && (full[root] != '\\') && (full[root] != '\0')))
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-console.not-project",
                                               .out = err_msg,
                                               .names = (const char *const[]){"full", "root"},
                                               .values = (const char *const[]){full, root_text},
                                               .count = 2u});
        return 0;
    }
    const char *inner = full + root;
    inner += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = inner, .at = 0ULL,
                        .size = cellul.len(&(CatenaFinitaCfg){.src = inner, .cap = POOL_BYTES}), .set = "/\\");
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = out, .text = inner, .from = '\\',
                     .to = '/');
    mmgr_line_put(out, args->word_text + path);
    return 1;
}
