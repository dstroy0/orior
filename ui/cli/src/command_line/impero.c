// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// impero.c: impero, the command line alone, for a machine with no window to open. A command that acts in the
// window specifies which program opens it
#include "../machine/host.h"
#include "../machine/overseer.h"
#include "../../../../includes/messages/messages.h"
#include "../scripts/scripts.h"
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// What the process works in: the words that it took, what they came to, and the texts of a command that acts in the
// window. It is a cell of the temporary tier that the main takes and gives back
typedef struct
{
    const char *input[CLI_LAUNCH_ARGS];
    CliOutcome outcome;
    char words[CLI_LAUNCH_TEXT];
    char msg_buf[(CLI_LAUNCH_TEXT * 2u) + 64u];
} CliImperoScratch;

typedef struct
{
    int count;
    char **supplied;
    CliImperoScratch *scratch;
} ImperoCtx;

// the command of the words `supplied` run through the cell `scratch`, and its code
static int impero_with(const ImperoCtx *args)
{
    CliImperoScratch *const scratch = args->scratch;
    const unsigned int words =
        EMBED_CALL(cli_capacity_count_internal.arguments, CliCapacityCountCtx, .count_i32 = args->count,
                   .supplied = args->supplied, .words_read = scratch->input, .capacity_u32 = CLI_LAUNCH_ARGS);
    // the one command this process runs is one lane's: its own cells are the lane's and are rewound as it ends
    EMBED_CALL(cli_command_line_input.run, CliCommandLineInputCfg, .supplied = scratch->input, .count = words,
               .outcome = &scratch->outcome);
    cli_scripts_end();
    cli_overseer_end();
    cli_pool_peaks_report();
    if (!scratch->outcome.window)
    {
        return scratch->outcome.code;
    }
    VerbaLinea launch = {scratch->words, sizeof(scratch->words), 0ULL};
    EMBED_CALL(cli_command_line_launch_out.launch_words, CliCommandLineLaunchOutCfg, .launch = &scratch->outcome,
               .out = &launch);
    (void)mmgr_line_finish(&launch);
    VerbaLinea msg = {scratch->msg_buf, sizeof(scratch->msg_buf), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "impero.acts-window-which-impero",
                                     .out = &msg,
                                     .names = (const char *const[]){"words"},
                                     .values = (const char *const[]){scratch->words},
                                     .count = 1u});
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = scratch->msg_buf,
               .size = mmgr_line_ok(&msg) ? msg.at : 0ULL);
    return CLI_WRONG;
}

int program_main(int count, char **supplied)
{
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_command_line_catalog_alloc();
    // inside a Flatpak's sandbox the machine's own programs run on the machine
    char why[4096];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_host_into.prepare, CliHostIntoCfg, .err_msg = &err_msg) == -1LL)
    {
        char line[4096u + 8u];
        VerbaLinea msg = {line, sizeof(line), 0ULL};
        mmgr_line_put(&msg, "orior: ");
        mmgr_line_put_n(&msg, why, mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = line,
                   .size = mmgr_line_ok(&msg) ? msg.at : 0ULL);
    }
    // every process a command starts is under this one, and ends with it
    (void)cli_container_init();
    CliImperoScratch *const scratch = g_platform_guard->temporary_buf_alloc(sizeof(*scratch), g_cli_command_line_owner);
    // where the cells cannot meet the process, it ends as a step that could not start
    if (scratch == NULL)
    {
        return CLI_NO_CODE;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = sizeof(*scratch)});
    const int code = EMBED_CALL(impero_with, ImperoCtx, .count = count, .supplied = supplied, .scratch = scratch);
    g_platform_guard->buf_release(scratch, g_cli_command_line_owner);
    return code;
}
