// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// trust.c: the reader's answers stored by folder, in trust.json in orior's home
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "trust_internal.h"

// the nodes and the bytes of their texts that the stored answers take past those read. That is the list, its two lists,
// the answered folder, and the names of the lists among them. Also the bytes that the call writes the answers in
#define CLI_TRUST_NODES_MORE 4u
#define CLI_TRUST_TEXT_MORE 64u

// The jobs that read and write the file of answers, one at a time, on a claim and job ring of their own
static JobRing s_trust_jobs = JOB_RING_INIT(s_trust_jobs);

// `run` with `context` run as one job of the file of answers
static void cli_trust_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_trust_jobs, run, context);
}

typedef struct
{
    char *path;
    const char *folder;
    char *key;
    Json *json;
    const char *path_read;
    unsigned int *trusted;
    unsigned int *refused;
    const Json *json_read;
    unsigned int list;
    const char *tree;
    const Json *from;
    unsigned int into;
    VerbaLinea *out;
    int add;
} TrustCtx;
// the file of answers into `path`, sized for PATH_MAX_LEN: 1, or 0 where impero has no home folder
EMBED_INLINE int cli_trust_file(const TrustCtx *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/trust.json");
    return mmgr_line_finish(&line) != 0ULL;
}

// A folder as the call stores the answers by it, into `key`, sized for PATH_MAX_LEN. That is its path with `/`
// between its parts, in lower case where the system does not distinguish the cases
EMBED_INLINE void cli_key(const TrustCtx *args)
{
    VerbaLinea line = {args->key, PATH_MAX_LEN, 0ULL};
    if (system_facts()->case_folded)
    {
        unsigned int characters_read[PATH_MAX_LEN];
        const unsigned long long count =
            EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->folder,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES}),
                       .characters = characters_read, .capacity_u64 = PATH_MAX_LEN);
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line,
                       .character = (characters_read[at] == '\\') ? '/'
                                                                  : EMBED_CALL(regexp_character.lower, RegexpLetterCfg,
                                                                               .character = characters_read[at]));
        }
    }
    else
    {
        (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = args->folder,
                         .from = '\\', .to = '/');
    }
    mmgr_line_finish(&line);
    unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    length =
        EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->key, .at = length, .set = "/");
    args->key[length] = '\0';
}

int cli_trust_under(const CliTrustFolderInnerCfg *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES});
    return EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->inner, .other_pointer = args->folder,
                      .size = length) &&
           ((args->inner[length] == '\0') || (args->inner[length] == '/'));
}

// the file of answers at `path`, read into a tree in a cell of its own, in a job of the answers. The call releases the
// cell through buf_release. Its `trusted` and `refused` lists, each none where the file has no such list
EMBED_INLINE void machine_state_read(const TrustCtx *args)
{
    Json *json = args->json;
    const char *path = args->path_read;
    unsigned int *trusted = args->trusted;
    unsigned int *refused = args->refused;
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = json, .path = path, .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = &err_msg, .owner = g_machine_owner);
    const int object = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = root,
                                  .type = CFG_JSON_OBJECT);
    *trusted = object ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = root,
                                   .name = "trusted")
                      : JSON_NONE;
    *refused = object ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = root,
                                   .name = "refused")
                      : JSON_NONE;
    *trusted = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = *trusted,
                          .type = CFG_JSON_ARRAY)
                   ? *trusted
                   : JSON_NONE;
    *refused = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = *refused,
                          .type = CFG_JSON_ARRAY)
                   ? *refused
                   : JSON_NONE;
}

// the length of the longest folder of a list that is the tree or contains it, plus one, or 0 where none is
EMBED_INLINE unsigned long long cli_nearest(const TrustCtx *args)
{
    const Json *json = args->json_read;
    unsigned long long nearest = 0ULL;
    for (unsigned int item = (args->list != JSON_NONE) ? json->node[args->list].first : JSON_NONE; item != JSON_NONE;
         item = json->node[item].next)
    {
        const char *const folder = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                              .json_read = json, .node = item, .length_pointer = EMBED_NULL);
        if ((folder != EMBED_NULL) &&
            EMBED_CALL(cli_trust_folder_inner.under, CliTrustFolderInnerCfg, .inner = args->tree, .folder = folder) &&
            ((cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}) + 1ULL) > nearest))
        {
            nearest = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}) + 1ULL;
        }
    }
    return nearest;
}

static int cli_trust_answer_in_run(const CliTrustTreeCfg *args)
{
    int *trusted = args->trusted;
    char key[PATH_MAX_LEN];
    EMBED_CALL(cli_key, TrustCtx, .folder = args->tree, .key = key);
    Json json = {0};
    unsigned int yes = JSON_NONE;
    unsigned int no = JSON_NONE;
    EMBED_CALL(machine_state_read, TrustCtx, .json = &json, .path_read = args->path, .trusted = &yes, .refused = &no);
    const unsigned long long by_trusted =
        EMBED_CALL(cli_nearest, TrustCtx, .json_read = &json, .list = yes, .tree = key);
    const unsigned long long by_refused =
        EMBED_CALL(cli_nearest, TrustCtx, .json_read = &json, .list = no, .tree = key);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    *trusted = by_trusted > by_refused;
    return (by_trusted != 0ULL) || (by_refused != 0ULL);
}

// One call of cli_trust_answer_in as a job of the trust: its arguments, and its result as the job ends
typedef struct
{
    const CliTrustTreeCfg *args;
    int result;
} CliTrustJobTrustAnswerIn;

// the job of cli_trust_answer_in, run by the thread that holds the claim of the trust
static void cli_trust_answer_in_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTrustJobTrustAnswerIn *const call = (CliTrustJobTrustAnswerIn *)context;
    call->result = cli_trust_answer_in_run(call->args);
}

int cli_trust_answer_in(const CliTrustTreeCfg *args)
{
    CliTrustJobTrustAnswerIn call = {args, 0};
    cli_trust_run(cli_trust_answer_in_job, &call);
    return call.result;
}

static int cli_trust_answer_run(const CliTrustTreeCfg *args)
{
    int *trusted = args->trusted;
    char path[PATH_MAX_LEN];
    *trusted = 0;
    return EMBED_CALL(cli_trust_file, TrustCtx, .path = path) &&
           EMBED_CALL(cli_trust_tree.answer_in, CliTrustTreeCfg, .path = path, .tree = args->tree, .trusted = trusted);
}

// One call of cli_trust_answer as a job of the trust: its arguments, and its result as the job ends
typedef struct
{
    const CliTrustTreeCfg *args;
    int result;
} CliTrustJobTrustAnswer;

// the job of cli_trust_answer, run by the thread that holds the claim of the trust
static void cli_trust_answer_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTrustJobTrustAnswer *const call = (CliTrustJobTrustAnswer *)context;
    call->result = cli_trust_answer_run(call->args);
}

int cli_trust_answer(const CliTrustTreeCfg *args)
{
    CliTrustJobTrustAnswer call = {args, 0};
    cli_trust_run(cli_trust_answer_job, &call);
    return call.result;
}

// the folders of `list` written into `out` as JSON strings with commas between, the folder `tree` left out, and `tree`
// itself written last where `add` is 1
EMBED_INLINE void cli_list_write(const TrustCtx *args)
{
    const Json *json = args->json_read;
    int first = 1;
    for (unsigned int item = (args->list != JSON_NONE) ? json->node[args->list].first : JSON_NONE; item != JSON_NONE;
         item = json->node[item].next)
    {
        unsigned long long length = 0ULL;
        const char *const folder = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                              .json_read = json, .node = item, .length_pointer = &length);
        if ((folder == EMBED_NULL) ||
            cellul.eq(&(CatenaFinitaCfg){.src = folder, .other = args->tree, .cap = PATH_MAX_LEN}))
        {
            continue;
        }
        mmgr_line_put(args->out, first ? "" : ", ");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = folder,
                   .length = length);
        first = 0;
    }
    if (args->add)
    {
        mmgr_line_put(args->out, first ? "" : ", ");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = args->tree,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->tree, .cap = PATH_MAX_LEN}));
    }
}

static int cli_trust_answer_set_run(const CliTrustFolderCfg *args)
{
    char path[PATH_MAX_LEN];
    if (args->path != EMBED_NULL)
    {
        VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&line, args->path);
        (void)mmgr_line_finish(&line);
    }
    else if (!EMBED_CALL(cli_trust_file, TrustCtx, .path = path))
    {
        mmgr_line_put(args->err_msg, command_line_message("at-terminal.impero-cannot-find-settings"));
        return 0;
    }
    char key[PATH_MAX_LEN];
    EMBED_CALL(cli_key, TrustCtx, .folder = args->folder, .key = key);
    Json json = {0};
    unsigned int yes = JSON_NONE;
    unsigned int no = JSON_NONE;
    EMBED_CALL(machine_state_read, TrustCtx, .json = &json, .path_read = path, .trusted = &yes, .refused = &no);
    // the answers written anew: each list's folders as they are, less this folder, and this folder in the list that its
    // answer names. Each folder's bytes escape to six at max
    const unsigned long long capacity = (json.used * 6ULL) + (PATH_MAX_LEN * 6ULL) + 64ULL;
    char *const cell = g_platform_guard->temporary_buf_alloc(capacity, g_machine_owner);
    if (cell == EMBED_NULL)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        mmgr_line_put(args->err_msg, command_line_message("trust.not-enough-memory-answers"));
        return 0;
    }
    VerbaLinea out = mmgr_line_over(cell, capacity);
    mmgr_line_put(&out, "{\n  \"trusted\": [");
    EMBED_CALL(cli_list_write, TrustCtx, .json_read = &json, .list = yes, .tree = key, .out = &out,
               .add = args->trusted_value != 0);
    mmgr_line_put(&out, "],\n  \"refused\": [");
    EMBED_CALL(cli_list_write, TrustCtx, .json_read = &json, .list = no, .tree = key, .out = &out,
               .add = args->trusted_value == 0);
    mmgr_line_put(&out, "]\n}\n");
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    const int written =
        mmgr_line_ok(&out) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                         .bytes = out.out, .size = out.at);
    if (!written)
    {
        command_line_message_put(&(MessageCfg){.id = "trust.cannot-write-answers",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
    }
    g_platform_guard->buf_release(cell, g_machine_owner);
    return written;
}

// One call of cli_trust_answer_set as a job of the trust: its arguments, and its result as the job ends
typedef struct
{
    const CliTrustFolderCfg *args;
    int result;
} CliTrustJobTrustAnswerSet;

// the job of cli_trust_answer_set, run by the thread that holds the claim of the trust
static void cli_trust_answer_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTrustJobTrustAnswerSet *const call = (CliTrustJobTrustAnswerSet *)context;
    call->result = cli_trust_answer_set_run(call->args);
}

int cli_trust_answer_set(const CliTrustFolderCfg *args)
{
    CliTrustJobTrustAnswerSet call = {args, 0};
    cli_trust_run(cli_trust_answer_set_job, &call);
    return call.result;
}
