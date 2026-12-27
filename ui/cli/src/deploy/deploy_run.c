// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_run.c: a deployment previewed, sent or rolled back. The code shows what each place has, and sends the files to
// every place at once. A machine's release goes in beside the one that it runs. The code turns every machine to the new
// release only once every place has it. A place that fails leaves each on the release that it had
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/messages/messages.h"
#include "../code/git.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"
#include "memoria_operor/memoria_operor.h"

// A place's send: its thread, the place's index, whether it sent, and why where it did not
typedef struct CliDeploySending
{
    Thread thread;
    unsigned int index;
    int sent;
    char why[ERR_MSG_MAX_LEN];
    unsigned long long error_size;
    CliDeployRun *run;
} CliDeploySending;

void cli_deploy_print(const CliDeployCtx *args)
{
    EMBED_CALL(args->run->print, EachLineSizeCfg, .context = args->run->context, .line = args->line->out,
               .size = args->line->at);
}

typedef struct
{
    unsigned int index;
    const char *message;
    const char *root;
    VerbaLinea *err_msg;
    int act;
    int replace;
    int remove;
    const char *release;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeployRunCtx;
// whether the place at `index` takes a release beside the one it runs, as a machine does unless the deployment goes in
// place
EMBED_INLINE int run_in_release(const DeployRunCtx *args)
{
    return !args->run->deployment.in_position && !args->run->place[args->index].here;
}

// a line printed: the message `message`, with the name of the place and the release `release` in their places
EMBED_INLINE void run_line_print(const DeployRunCtx *args)
{
    char place[2u * PATH_MAX_LEN];
    VerbaLinea place_line = {place, EMBED_SIZEOF(place), 0ULL};
    EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
               .place = &args->run->place[args->index], .out = &place_line);
    (void)mmgr_line_finish(&place_line);
    char line[(3u * PATH_MAX_LEN) + 256u];
    VerbaLinea print_line = {line, EMBED_SIZEOF(line), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = args->message,
                      .out = &print_line,
                      .names = (const char *const[]){"place", "release"},
                      .values = (const char *const[]){place, (args->release != EMBED_NULL) ? args->release : ""},
                      .count = 2u});
    EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_line);
}

// the files sent to one place, on a thread of its own
static void run_send(void *context)
{
    CliDeploySending *const sending = (CliDeploySending *)context;
    VerbaLinea why = {sending->why, EMBED_SIZEOF(sending->why), 0ULL};
    // what the place has and its releases, a cell of this send
    CliDeployWork *const work = cli_deploy_work_taken();
    if (work == EMBED_NULL)
    {
        mmgr_line_put(&why, command_line_message("deploy-run.cells-cannot-meet-what"));
    }
    const int sent = (work != EMBED_NULL) &&
                     EMBED_CALL(cli_deploy_err_msg_internal.send_to, CliDeployErrMsgCtx, .work = work,
                                .run = sending->run, .index = sending->index,
                                .releases = EMBED_CALL(run_in_release, DeployRunCtx, .work = work, .run = sending->run,
                                                       .index = sending->index),
                                .release = sending->run->release, .time = sending->run->time,
                                .replace = sending->run->replace, .remove = sending->run->remove, .err_msg = &why);
    cli_deploy_work_released(work);
    sending->sent = sent;
    sending->error_size = why.at;
}

// the deployment's places read, with each place's lists and send placed in the run's pool at the count of the places.
// Also its patterns set. 1, or 0 with why given
EMBED_INLINE int run_positions(const DeployRunCtx *args)
{
    const char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    CliDeployRun *const run = args->run;
    const unsigned int tos = run->deployment.tos;
    if (tos == 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-run.no-destination",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){run->deployment.name},
                                               .count = 1u});
        return 0;
    }
    run->place = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                            .pool = &run->pool, .size = (unsigned long long)tos * EMBED_SIZEOF(run->place[0]));
    run->changed_list =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                   .pool = &run->pool, .size = (unsigned long long)tos * EMBED_SIZEOF(run->changed_list[0]));
    run->changed = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                              .pool = &run->pool, .size = (unsigned long long)tos * EMBED_SIZEOF(run->changed[0]));
    run->removed_list =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                   .pool = &run->pool, .size = (unsigned long long)tos * EMBED_SIZEOF(run->removed_list[0]));
    run->deleted = EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                              .pool = &run->pool, .size = (unsigned long long)tos * EMBED_SIZEOF(run->deleted[0]));
    args->run->sending =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                   .pool = &run->pool, .size = (unsigned long long)tos * EMBED_SIZEOF(args->run->sending[0]));
    run->pattern = EMBED_CALL(
        cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run, .pool = &run->pool,
        .size = ((unsigned long long)run->deployment.excludes + 1u) * EMBED_SIZEOF(run->pattern[0]));
    if (run->pool.refused)
    {
        mmgr_line_put(err_msg, command_line_message("deploy-run.deploy-json-more-entries"));
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = run->changed_list, .bytes = tos * EMBED_SIZEOF(run->changed_list[0]), .val = 0u});
    memor.set(&(MemoriaCfg){.dst = run->changed, .bytes = tos * EMBED_SIZEOF(run->changed[0]), .val = 0u});
    memor.set(&(MemoriaCfg){.dst = run->removed_list, .bytes = tos * EMBED_SIZEOF(run->removed_list[0]), .val = 0u});
    memor.set(&(MemoriaCfg){.dst = run->deleted, .bytes = tos * EMBED_SIZEOF(run->deleted[0]), .val = 0u});
    memor.set(&(MemoriaCfg){.dst = args->run->sending, .bytes = tos * EMBED_SIZEOF(args->run->sending[0]), .val = 0u});
    run->positions = 0u;
    for (unsigned int at = 0u; at < tos; at += 1u)
    {
        if (!EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .work = args->work, .run = args->run,
                        .text = run->deployment.to[at], .root = root, .position_out = &run->place[run->positions],
                        .err_msg = err_msg))
        {
            return 0;
        }
        run->positions += 1u;
    }
    run->pattern[0] = ".git/";
    run->patterns = 1u;
    for (unsigned int at = 0u; at < run->deployment.excludes; at += 1u)
    {
        run->pattern[run->patterns] = run->deployment.exclude[at];
        run->patterns += 1u;
    }
    return 1;
}

// what the run sends, printed, and what each place has against it. 1, or 0 with why given where the code cannot reach a
// place and the run sends
EMBED_INLINE int run_show(const DeployRunCtx *args)
{
    int replace = args->replace;
    int remove = args->remove;
    VerbaLinea *err_msg = args->err_msg;
    CliDeployRun *const run = args->run;
    char line[(4u * PATH_MAX_LEN) + 128u];
    VerbaLinea print_buf = {line, EMBED_SIZEOF(line), 0ULL};
    command_line_message_put(&(MessageCfg){
        .id = "deploy-run.files-go-places",
        .out = &print_buf,
        .names = (const char *const[]){"from"},
        .values = (const char *const[]){run->deployment.from},
        .count = 1u,
        .number_names = (const char *const[]){"sents", "positions"},
        .numbers = (const unsigned long long[]){(unsigned long long)(run->sents), (unsigned long long)(run->positions)},
        .number_count = 2u});
    EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_buf);
    for (unsigned int at = 0u; at < run->outs; at += 1u)
    {
        print_buf.at = 0ULL;
        command_line_message_put(&(MessageCfg){.id = "deploy-run.left-out",
                                               .out = &print_buf,
                                               .names = (const char *const[]){"path", "text"},
                                               .values = (const char *const[]){run->out[at].path, run->out[at].text},
                                               .count = 2u});
        EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_buf);
    }
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        const int releases =
            EMBED_CALL(run_in_release, DeployRunCtx, .work = args->work, .run = args->run, .index = index);
        const char *const base = EMBED_CALL(cli_deploy_size_internal.position_folder, CliDeploySizeCtx,
                                            .work = args->work, .run = args->run, .place = &run->place[index]);
        char folder[PATH_MAX_LEN + 16u];
        VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
        mmgr_line_put(&folder_line, base);
        mmgr_line_put(&folder_line, releases ? "/current" : "");
        mmgr_line_finish(&folder_line);
        if (args->act == CLI_DEPLOY_PREVIEW)
        {
            EMBED_CALL(run_line_print, DeployRunCtx, .work = args->work, .run = args->run, .index = index,
                       .message = releases ? "deploy-run.place-new-release" : "deploy-run.place-in-position");
            for (unsigned int at = 0u; at < run->sents; at += 1u)
            {
                print_buf.at = 0ULL;
                // the target path of the file on the server, then the sentence that names both paths
                char target[(2u * PATH_MAX_LEN) + 32u];
                VerbaLinea target_line = {target, EMBED_SIZEOF(target), 0ULL};
                mmgr_line_put(&target_line, base);
                mmgr_line_put(&target_line, releases ? "/releases/<new>/" : "/");
                mmgr_line_put(&target_line, run->sent[at].path);
                (void)mmgr_line_finish(&target_line);
                command_line_message_put(&(MessageCfg){.id = "deploy-run.file-goes-to",
                                                       .out = &print_buf,
                                                       .names = (const char *const[]){"file", "target"},
                                                       .values = (const char *const[]){run->sent[at].path, target},
                                                       .count = 2u});
                EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run,
                           .line = &print_buf);
            }
        }
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea error_line = {why, EMBED_SIZEOF(why) - 1u, 0ULL};
        run->changed[index] = 0u;
        run->deleted[index] = 0u;
        if (!EMBED_CALL(cli_deploy_err_msg_index_internal.existing, CliDeployErrMsgIndexCtx, .work = args->work,
                        .run = args->run, .index = index, .folder = folder, .replace = replace, .remove = remove,
                        .err_msg = &error_line))
        {
            why[error_line.at] = '\0';
            VerbaLinea *const into = (args->act == CLI_DEPLOY_PREVIEW) ? &print_buf : err_msg;
            print_buf.at = 0ULL;
            char place[2u * PATH_MAX_LEN];
            VerbaLinea place_line = {place, EMBED_SIZEOF(place), 0ULL};
            EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
                       .place = &run->place[index], .out = &place_line);
            (void)mmgr_line_finish(&place_line);
            command_line_message_put(&(MessageCfg){.id = "deploy-run.place-not-reached",
                                                   .out = into,
                                                   .names = (const char *const[]){"place", "why"},
                                                   .values = (const char *const[]){place, why},
                                                   .sizes = (const unsigned long long[]){MESSAGE_WHOLE, error_line.at},
                                                   .count = 2u});
            if (args->act != CLI_DEPLOY_PREVIEW)
            {
                return 0;
            }
            EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run,
                       .line = &print_buf);
        }
    }
    return 1;
}

// the files sent to every place at once, each on a thread of its own: 1 where every place took them
static int run_sends(CliDeployRun *run)
{
    // Each place's send runs as a job of its own, or here where no thread starts. The run waits on each ticket before
    // it reads the sends' ends, and before its call gives the run's cell back
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        run->sending[index].index = index;
        run->sending[index].run = run;
        run->sending[index].thread = (Thread){run_send, &run->sending[index]};
        if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &run->sending[index].thread))
        {
            run_send(&run->sending[index]);
        }
    }
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &run->sending[index].thread);
    }
    int every = 1;
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        every = every && run->sending[index].sent;
    }
    return every;
}

// every release sent taken away again where a place failed, and the run failed with each place's reason
EMBED_INLINE int run_fail(const DeployRunCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    const CliDeployRun *const run = args->run;
    unsigned int failed = 0u;
    // the words before the places, and each place's name and its reason
    const unsigned long long capacity =
        ((unsigned long long)run->positions * (ERR_MSG_MAX_LEN + (2ULL * PATH_MAX_LEN) + 8ULL)) + 128ULL;
    char *const print_text = g_platform_guard->temporary_buf_alloc(capacity, g_deploy_owner);
    VerbaLinea print_buf = mmgr_line_over(print_text, capacity);
    mmgr_line_put(&print_buf, command_line_message("deploy-run.no-machine-turned-new"));
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        if (args->run->sending[index].sent &&
            EMBED_CALL(run_in_release, DeployRunCtx, .work = args->work, .run = args->run, .index = index))
        {
            char line[(2u * PATH_MAX_LEN) + 64u];
            VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
            char deleted[PATH_MAX_LEN + 64u];
            VerbaLinea removed_line = {deleted, EMBED_SIZEOF(deleted), 0ULL};
            mmgr_line_put(&removed_line, run->place[index].address.folder);
            mmgr_line_put(&removed_line, "/releases/");
            mmgr_line_put(&removed_line, args->release);
            mmgr_line_put(&command, "rm -rf ");
            EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = deleted, .size = removed_line.at,
                       .out = &command);
            mmgr_line_finish(&command);
            char why[ERR_MSG_MAX_LEN];
            VerbaLinea none = {why, EMBED_SIZEOF(why), 0ULL};
            VerbaLinea nothing = {EMBED_NULL, 0ULL, 0ULL};
            (void)EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work,
                             .run = args->run, .place = &run->place[index], .line_text = line, .input = EMBED_NULL,
                             .size = 0ULL, .out = &nothing, .err_msg = &none);
        }
        if (!args->run->sending[index].sent)
        {
            mmgr_line_put(&print_buf, (failed > 0u) ? "; " : "");
            EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
                       .place = &run->place[index], .out = &print_buf);
            mmgr_line_put(&print_buf, ": ");
            mmgr_line_put_n(&print_buf, args->run->sending[index].why, args->run->sending[index].error_size);
            failed += 1u;
        }
    }
    if (mmgr_line_ok(&print_buf))
    {
        EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_buf);
    }
    g_platform_guard->buf_release(print_text, g_deploy_owner);
    command_line_message_put(&(MessageCfg){
        .id = "deploy-run.places-failed",
        .out = err_msg,
        .number_names = (const char *const[]){"failed", "positions"},
        .numbers = (const unsigned long long[]){(unsigned long long)(failed), (unsigned long long)(run->positions)},
        .number_count = 2u});
    return 0;
}

// each place turned to the new release, or left with the sent files in it, and its record written. 1, or 0 with why
// given
EMBED_INLINE int run_turn(const DeployRunCtx *args)
{
    const char *release = args->release;
    int replace = args->replace;
    VerbaLinea *err_msg = args->err_msg;
    const CliDeployRun *const run = args->run;
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        const CliDeployPosition *const place = &run->place[index];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea error_line = {why, EMBED_SIZEOF(why), 0ULL};
        if (EMBED_CALL(run_in_release, DeployRunCtx, .work = args->work, .run = args->run, .index = index))
        {
            char line[(2u * PATH_MAX_LEN) + 256u];
            VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
            EMBED_CALL(cli_deploy_out_internal.switch_line, CliDeployOutCtx, .work = args->work, .run = args->run,
                       .folder = place->address.folder, .release = release, .out = &command);
            mmgr_line_finish(&command);
            VerbaLinea nothing = {EMBED_NULL, 0ULL, 0ULL};
            if (!EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work, .run = args->run,
                            .place = place, .line_text = line, .input = EMBED_NULL, .size = 0ULL, .out = &nothing,
                            .err_msg = &error_line))
            {
                EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work,
                           .run = args->run, .place = place, .out = err_msg);
                mmgr_line_put(err_msg, ": ");
                mmgr_line_put_n(err_msg, why, error_line.at);
                return 0;
            }
            EMBED_CALL(cli_deploy_index_internal.prune, CliDeployIndexCtx, .work = args->work, .run = args->run,
                       .index = index, .retain = run->deployment.retain);
            EMBED_CALL(run_line_print, DeployRunCtx, .work = args->work, .run = args->run, .index = index,
                       .message = "deploy-run.place-runs-release", .release = release);
        }
        else
        {
            if (args->remove && !EMBED_CALL(cli_deploy_err_msg_index_internal.remove, CliDeployErrMsgIndexCtx,
                                            .work = args->work, .run = args->run, .index = index, .err_msg = err_msg))
            {
                return 0;
            }
            EMBED_CALL(run_line_print, DeployRunCtx, .work = args->work, .run = args->run, .index = index,
                       .message = "deploy-run.place-files-sent");
        }
        EMBED_CALL(cli_deploy_err_msg_index_internal.record, CliDeployErrMsgIndexCtx, .work = args->work,
                   .run = args->run, .index = index, .replace = replace);
    }
    return 1;
}

// every cell of the run given back, with the tree that the code read it from and what its places had, its lists emptied
static void run_free(CliDeployRun *run)
{
    run->pool.used = 0ULL;
    run->pool.refused = 0;
    g_platform_guard->buf_release(run->tree.json.node, mmgr_owner_of_buf(platform_pool_series(), run->tree.json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&run->tree.json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    run->tree.pool.used = 0ULL;
    run->tree.pool.refused = 0;
    run->place = EMBED_NULL;
    run->positions = 0u;
    run->pattern = EMBED_NULL;
    run->patterns = 0u;
    run->sent = EMBED_NULL;
    run->sents = 0u;
    run->out = EMBED_NULL;
    run->outs = 0u;
    run->changed_list = EMBED_NULL;
    run->changed = EMBED_NULL;
    run->removed_list = EMBED_NULL;
    run->deleted = EMBED_NULL;
    run->sending = EMBED_NULL;
}

int cli_deploy_run(const CliDeployRootCfg *args)
{
    const char *root = args->root;
    CliDeployPrintFn print = args->print;
    void *context = args->context;
    // the run's record and its pools, a cell of this call, its head zero
    CliDeployRun *const run = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*run), g_deploy_owner);
    if (run == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("deploy-run.cells-cannot-meet-run"));
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = run, .val = 0, .bytes = EMBED_SIZEOF(*run)});
    run->root = root;
    run->print = print;
    run->context = context;
    unsigned int count = 0u;
    const CliDeployment *deployments = EMBED_NULL;
    int done = EMBED_CALL(cli_deploy_root_internal.read, CliDeployRootCtx, .run = run, .root = root, .tree = &run->tree,
                          .deployments = &deployments, .count_pointer = &count, .err_msg = args->err_msg);
    unsigned int found = 0u;
    while ((found < count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = deployments[found].name, .other = args->name, .cap = POOL_BYTES}))
    {
        found += 1u;
    }
    if (done && (found == count))
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-run.deploy-json-no-deployment",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        done = 0;
    }
    if (done)
    {
        run->deployment = deployments[found];
        done = EMBED_CALL(run_positions, DeployRunCtx, .run = run, .root = root, .err_msg = args->err_msg);
    }
    if (done && (args->act == CLI_DEPLOY_ROLL_BACK))
    {
        done = EMBED_CALL(cli_deploy_text_internal.roll_back, CliDeployTextCtx, .run = run, .err_msg = args->err_msg);
    }
    else if (done)
    {
        done = EMBED_CALL(cli_deploy_text_internal.gather, CliDeployTextCtx, .run = run, .err_msg = args->err_msg) &&
               EMBED_CALL(run_show, DeployRunCtx, .run = run, .act = args->act, .replace = args->replace,
                          .remove = args->remove, .err_msg = args->err_msg);
        if (done && (args->act != CLI_DEPLOY_PREVIEW))
        {
            char commit[NAME_MAX_LEN];
            long long when = 0;
            int clean = 0;
            const unsigned long long now = wall_milliseconds() / 1000u;
            // the code takes a commit's time before 1970 as 1970
            if (EMBED_CALL(cli_git_root_commit.head, CliGitRootCommitCfg, .root = root, .commit = commit, .when = &when,
                           .clean = &clean))
            {
                run->time = (when > 0) ? (unsigned long long)when : 0ULL;
            }
            else
            {
                run->time = now;
            }
            char release[32];
            VerbaLinea release_line = {release, EMBED_SIZEOF(release), 0ULL};
            EMBED_CALL(cli_deploy_out_seconds_internal.release_name, CliDeployOutSecondsCtx, .run = run, .seconds = now,
                       .out = &release_line);
            mmgr_line_finish(&release_line);
            run->release = release;
            run->replace = args->replace;
            run->remove = args->remove;
            done = run_sends(run)
                       ? EMBED_CALL(run_turn, DeployRunCtx, .run = run, .release = release, .replace = args->replace,
                                    .remove = args->remove, .err_msg = args->err_msg)
                       : EMBED_CALL(run_fail, DeployRunCtx, .run = run, .release = release, .err_msg = args->err_msg);
        }
    }
    run_free(run);
    g_platform_guard->buf_release(run, g_deploy_owner);
    return done;
}
