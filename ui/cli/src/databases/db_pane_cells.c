// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_pane_cells.c: the calls of db_pane_cells.h, with the steps that only they take
#include "db_pane_cells.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "db_grid.h"
#include "db_internal.h"
#include "db_pane.h"
#include "embed_atomic.h"
#include "embed_types.h"
#include "sql.h"

// the words of a refusal that ask for a password: PostgreSQL's code for one, MySQL's, and the words both servers use
static const char *const s_refusal_words[4] = {"28P01", "1045", "password", "authentication"};

// the catalog's ID of each action's command, by the action's number. Stop Reading never acts, and it runs none
static const char *const s_action_commands[CLI_DB_PANE_LAST_TOOL + 1u] = {
    [CLI_DB_PANE_PICK] = "db-choose",
    [CLI_DB_PANE_CONNECT] = "db-connect",
    [CLI_DB_PANE_NEW] = "db-new",
    [CLI_DB_PANE_EDIT] = "db-edit",
    [CLI_DB_PANE_READ] = "db-read-connections",
    [CLI_DB_PANE_STOP_READING] = "",
    [CLI_DB_PANE_STOP] = "db-stop",
    [CLI_DB_PANE_COMMIT] = "db-commit",
    [CLI_DB_PANE_ROLLBACK] = "db-roll-back",
};

static unsigned int cli_db_pane_head_rows_run(const CliDbPaneHeadCfg *args);

// the bytes of a string member `name` of the object `node`, 0 where it has none
unsigned long long db_pane_member_length(const DbPaneTreeCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = args->name),
                   .length_pointer = &length);
    return (text != EMBED_NULL) ? length : 0ULL;
}

// a movable cell of `bytes` bytes, taken with the first `at` bytes of `cell` copied in through a cell of this call. The
// new cell, or EMBED_NULL where the cells cannot meet it, with the old left as it is
const CarcerMovableEntry *db_pane_cell_grown(const DbPaneTreeCtx *args)
{
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(args->bytes, g_db_pane_owner);
    if ((grown == EMBED_NULL) || (args->at == 0u))
    {
        return grown;
    }
    unsigned char *const copied = g_platform_guard->temporary_buf_alloc(args->at, g_db_pane_owner);
    if (copied == EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(grown, g_db_pane_owner);
        return EMBED_NULL;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = (const CarcerMovableEntry *)args->name, .offset = 0ULL, .dst = copied, .bytes = args->at});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = copied, .bytes = args->at});
    g_platform_guard->buf_release(copied, g_db_pane_owner);
    return grown;
}

static unsigned int cli_db_pane_head_rows_run(const CliDbPaneHeadCfg *args)
{
    (void)args;
    return CLI_DB_PANE_HEAD_ROWS;
}

void cli_db_pane_head_rows_job(void *context)
{
    CliDbPaneHeadRowsJob *const job = context;
    job->out = cli_db_pane_head_rows_run(job->args);
}

// whether a failure is the server's refusal of the password
int db_pane_refused_password(const DbPaneActCtx *args)
{
    int refused = 0;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        refused =
            refused ||
            cellul.has(&(CatenaFinitaCfg){.src = args->failure->message,
                                          .cap = CLI_DB_FIELD,
                                          .other = s_refusal_words[at],
                                          .other_cap = 32ULL,
                                          .ci = 1}) ||
            cellul.has(&(CatenaFinitaCfg){
                .src = args->failure->code, .cap = 64ULL, .other = s_refusal_words[at], .other_cap = 32ULL, .ci = 1});
    }
    return refused;
}

const char *cli_db_pane_action_command(const CliDbPaneHeadCfg *args)
{
    return ((args->which >= CLI_DB_PANE_PICK) && (args->which <= CLI_DB_PANE_LAST_TOOL))
               ? s_action_commands[args->which]
               : "";
}

unsigned int cli_db_pane_action_named(const CliDbPaneHeadCfg *args)
{
    for (unsigned int which = CLI_DB_PANE_PICK; which <= CLI_DB_PANE_LAST_TOOL; which += 1u)
    {
        if ((s_action_commands[which][0] != '\0') &&
            cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_action_commands[which], .cap = 32ULL}))
        {
            return which;
        }
    }
    return 0u;
}
