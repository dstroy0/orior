// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_jobs.c: one job for each deployment a tree names, which previews it, sends it, or rolls it back; and the act
// a job's `do` names
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/catalog.h"
#include "../../../../includes/text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"

int cli_deploy_act_get(const CliDeployCfg *args)
{
    static const char *const acts[3] = {"preview", "send", "roll back"};
    for (int act = 0; act < 3; act += 1)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->word_text, .other = acts[act], .cap = POOL_BYTES}))
        {
            return act;
        }
    }
    return -1;
}

typedef struct
{
    Catalog *catalog;
    const char *key;
    const char *first;
    const char *second;
    const char *third;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeployJobsCtx;
// a choice param put on the last job, its first choice its default
EMBED_INLINE void jobs_choice(const DeployJobsCtx *args)
{
    Catalog *catalog = args->catalog;
    const char *key = args->key;
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = key, .type = "choice",
               .required = 1);
    EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog, .choice = args->first);
    EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog, .choice = args->second);
    if (args->third != EMBED_NULL)
    {
        EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog, .choice = args->third);
    }
}

void command_line_deploy_jobs(const CatalogRootCfg *args)
{
    const char *root = args->root;
    unsigned int count = 0u;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea none = {why, EMBED_SIZEOF(why), 0ULL};
    const CliDeployment *deployments = EMBED_NULL;
    // the tree that the call reads deploy.json into, apart from a run's, a cell of this call
    CliDeployTree *const tree = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*tree), g_deploy_owner);
    if (tree == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = &tree->json, .val = 0, .bytes = EMBED_SIZEOF(tree->json)});
    tree->pool.used = 0ULL;
    tree->pool.refused = 0;
    if (!EMBED_CALL(cli_deploy_root_internal.read, CliDeployRootCtx, .root = root, .tree = tree,
                    .deployments = &deployments, .count_pointer = &count, .err_msg = &none))
    {
        count = 0u;
    }
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        const CliDeployment *const deployment = &deployments[index];
        char id_read[PATH_MAX_LEN];
        VerbaLinea id = {id_read, EMBED_SIZEOF(id_read), 0ULL};
        // the description: the folder it sends from and each place, and the words around them. The places, joined by
        // commas, take the second half of the same cell
        const unsigned long long capacity = 2ULL * ((unsigned long long)deployment->tos + 2ULL) * PATH_MAX_LEN;
        char *const about_text = g_platform_guard->temporary_buf_alloc(capacity, g_deploy_owner);
        if (about_text == EMBED_NULL)
        {
            continue;
        }
        mmgr_line_put(&id, "deploy/");
        mmgr_line_put(&id, deployment->name);
        const unsigned long long half = capacity / 2ULL;
        VerbaLinea places = mmgr_line_over(about_text + half, capacity - half);
        for (unsigned int at = 0u; at < deployment->tos; at += 1u)
        {
            mmgr_line_put(&places, (at > 0u) ? ", " : "");
            mmgr_line_put(&places, deployment->to[at]);
        }
        (void)mmgr_line_finish(&places);
        VerbaLinea about = mmgr_line_over(about_text, half);
        command_line_message_put(&(MessageCfg){.id = "deploy-jobs.about",
                                               .out = &about,
                                               .names = (const char *const[]){"from", "places"},
                                               .values = (const char *const[]){deployment->from, places.out},
                                               .count = 2u});
        const int list_entries = (mmgr_line_finish(&id) != 0ULL) && mmgr_line_ok(&about) &&
                                 (EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = args->catalog,
                                             .id = id_read, .group = "deploy", .title = deployment->name,
                                             .file = "deploy.json", .about = about_text, .opens = "") != CATALOG_NONE);
        g_platform_guard->buf_release(about_text, g_deploy_owner);
        if (!list_entries)
        {
            continue;
        }
        EMBED_CALL(jobs_choice, DeployJobsCtx, .catalog = args->catalog, .key = "do", .first = "preview",
                   .second = "send", .third = "roll back");
        EMBED_CALL(jobs_choice, DeployJobsCtx, .catalog = args->catalog, .key = "changed there", .first = "retain them",
                   .second = "replace them", .third = EMBED_NULL);
        EMBED_CALL(jobs_choice, DeployJobsCtx, .catalog = args->catalog, .key = "gone there", .first = "retain them",
                   .second = "delete them", .third = EMBED_NULL);
        EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = args->catalog, .program = PROGRAM_ORIOR,
                   .text = EMBED_NULL, .tool_program = EMBED_NULL, .system = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_LIT,
                   .a = "deploy", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_LIT,
                   .a = deployment->name, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_VALUE,
                   .a = "do", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_VALUE,
                   .a = "changed there", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_VALUE,
                   .a = "gone there", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    }
    g_platform_guard->buf_release(tree->json.node, mmgr_owner_of_buf(platform_pool_series(), tree->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&tree->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(tree, g_deploy_owner);
}
