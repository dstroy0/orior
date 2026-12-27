// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// impero.c: impero, the command line alone, for a machine with no window to open. A command that acts in the
// window specifies which program opens it
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/program/machine/overseer.h"
#include "../../../../includes/text/messages/messages.h"
#include "../machine/host.h"
#include "../scripts/scripts.h"

// What the process works in: the words that it took, what they came to, and the texts of a command that acts in the
// window. It is a cell of the temporary tier that the main takes and gives back
typedef struct
{
    const char *input[LAUNCH_ARGS];
    Outcome outcome;
    char words[LAUNCH_TEXT];
    char msg_buf[(LAUNCH_TEXT * 2u) + 64u];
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
        EMBED_CALL(capacity_count_internal.arguments, CapacityCountCtx, .count_i32 = args->count,
                   .supplied = args->supplied, .words_read = scratch->input, .capacity_u32 = LAUNCH_ARGS);
    // the one command this process runs is one lane's: its own cells are the lane's and are rewound as it ends
    EMBED_CALL(command_line_input.run, CommandLineInputCfg, .supplied = scratch->input, .count = words,
               .outcome = &scratch->outcome);
    cli_scripts_end();
    overseer_end();
    pool_peaks_report();
    if (!scratch->outcome.window)
    {
        return scratch->outcome.code;
    }
    VerbaLinea launch = {scratch->words, EMBED_SIZEOF(scratch->words), 0ULL};
    EMBED_CALL(command_line_launch_out.launch_words, CommandLineLaunchOutCfg, .launch = &scratch->outcome,
               .out = &launch);
    (void)mmgr_line_finish(&launch);
    VerbaLinea msg = {scratch->msg_buf, EMBED_SIZEOF(scratch->msg_buf), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "impero.acts-window-which-impero",
                                           .out = &msg,
                                           .names = (const char *const[]){"words"},
                                           .values = (const char *const[]){scratch->words},
                                           .count = 1u});
    EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = scratch->msg_buf,
               .size = mmgr_line_ok(&msg) ? msg.at : 0ULL);
    return WRONG;
}

int program_main(int count, char **supplied)
{
    (void)pool_made(POOL_BYTES);
    command_line_catalog_alloc();
    // inside a Flatpak's sandbox the machine's own programs run on the machine
    char why[4096];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (EMBED_CALL(cli_host_into.prepare, CliHostIntoCfg, .err_msg = &err_msg) == -1LL)
    {
        char line[4096u + 8u];
        VerbaLinea msg = {line, EMBED_SIZEOF(line), 0ULL};
        mmgr_line_put(&msg, "orior: ");
        mmgr_line_put_n(&msg, why, mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = line,
                   .size = mmgr_line_ok(&msg) ? msg.at : 0ULL);
    }
    // every process a command starts is under this one, and ends with it
    (void)container_init();
    CliImperoScratch *const scratch =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*scratch), g_command_line_owner);
    // where the cells cannot meet the process, it ends as a step that could not start
    if (scratch == EMBED_NULL)
    {
        return NO_CODE;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = EMBED_SIZEOF(*scratch)});
    const int code = EMBED_CALL(impero_with, ImperoCtx, .count = count, .supplied = supplied, .scratch = scratch);
    g_platform_guard->buf_release(scratch, g_command_line_owner);
    return code;
}
