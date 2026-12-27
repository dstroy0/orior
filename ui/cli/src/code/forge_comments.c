// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// forge_comments.c: the review comments of the open pull request of the tree's branch. The list is a job of the jobs'
// ring of threads.c, with a pass of the pool. The job runs gh in the tree's folder. It reads the answer into one
// movable cell, a report and then its records, sized at the count of comments.
//
// The records go in the order of their ids. The job pushes the cell on a ticket ring and wakes the view's thread. The
// step pops the cell and takes it in place of the last one.
//
// The shape is the Containers pane's (containers_pane.c)
#include "forge_comments.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the max time of a run of gh, and the places of the ring of the reports as a shift
#define FORGE_COMMENTS_WAIT_MS 30000ULL
#define FORGE_COMMENTS_RING_SHIFT 2u

// the acts of a job before its read: none, a resolve, an open again, and a delete
#define FORGE_COMMENTS_ACT_NONE 0u
#define FORGE_COMMENTS_ACT_RESOLVE 1u
#define FORGE_COMMENTS_ACT_OPEN 2u
#define FORGE_COMMENTS_ACT_DELETE 3u

// The report at the start of a job's cell: whether the job read the list, and the count of its records after it. Then
// the count of comments with a text past its bytes, and the file and line of the first of them. Last, why the job did
// not read, with its length
typedef struct
{
    int read;
    unsigned int count;
    unsigned int refused;
    unsigned long long refused_line;
    char refused_path[PATH_MAX_LEN];
    unsigned long long why_length;
    char why[ERR_MSG_MAX_LEN];
} ForgeCommentsReport;

// the offset of the record `at_` in a job's cell, after the report
#define FORGE_COMMENTS_AT(at_)                                                                                         \
    (EMBED_SIZEOF(ForgeCommentsReport) + ((unsigned long long)(at_) * EMBED_SIZEOF(CliForgeComment)))

// The job: its act, and the thread or comment of the act. Then the tree's folder, its record of the jobs' ring, its
// cell, and the report that it writes at the start of the cell. The caller keeps it until the job's ticket ends
typedef struct
{
    unsigned int act;
    char target[CLI_FORGE_COMMENT_THREAD];
    char root[PATH_MAX_LEN];
    Thread thread;
    const CarcerMovableEntry *cell;
    ForgeCommentsReport report;
} ForgeCommentsRun;

// The list: the tree's folder, then 1 in `once` after the first job. The cell, a report and the records, and its count.
// Then the count of changes, whether a job is out, the job, and the wake. The view's thread alone reads and writes it.
// The job's thread writes the job's cell and report
static struct
{
    char root[PATH_MAX_LEN];
    int once;
    const CarcerMovableEntry *cell;
    unsigned int count;
    unsigned long long changes;
    int out;
    ForgeCommentsRun run;
    void (*woken)(void);
} s_forge;

// The cells of the ended jobs: a ticket ring of embedded_types over its places, behind its turnstiles. A job pushes its
// cell under the next ticket, and the step pops them in order. The step alone reads and writes the next ticket to pop
static EmbedTicketRingSlot s_report_slots[1u << FORGE_COMMENTS_RING_SHIFT];
static EmbedTicketRing s_reports = {.mask = (1u << FORGE_COMMENTS_RING_SHIFT) - 1u, .slots = s_report_slots};
static EmbedTurnstiles s_report_turnstiles;
static embed_atomic_u32 s_report_ticket;
static embed_u32 s_report_taken;
static Wake s_report_wake = WAKE_INIT;

typedef struct
{
    const Json *json;
    unsigned int node;
    const char *name;
    char *text_out;
    unsigned long long capacity;
    unsigned long long *length_out;
    ForgeCommentsRun *run;
    const char *text;
    unsigned long long size;
    CliForgeComment *comment;
    const char *const *words;
    RunResult *run_result;
    VerbaLinea *err_msg;
    const char *root;
    unsigned int at;
    const char *id;
    unsigned int act;
} ForgeCommentsCtx;

// the member `name` of the object `node`, JSON_NONE where it is none
EMBED_INLINE unsigned int forge_comments_member(const ForgeCommentsCtx *args)
{
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json, .object = args->node,
                      .name = args->name);
}

// The string member `name` of the object `node` into `text_out` of `capacity` bytes, with its length. A member that is
// no string reads as empty. The call gives 1, or 0 where the text passes its bytes
EMBED_INLINE int forge_comments_text(const ForgeCommentsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = args->json, .node = args->node,
                                      .name = args->name),
                   .length_pointer = &length);
    length = (text != EMBED_NULL) ? length : 0ULL;
    if (length >= args->capacity)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = (text != EMBED_NULL) ? text : "", .bytes = length});
    args->text_out[length] = '\0';
    *args->length_out = length;
    return 1;
}

// the number member `name` of the object `node`, 0 where it is none or no number
EMBED_INLINE unsigned long long forge_comments_number(const ForgeCommentsCtx *args)
{
    const Json *const json = args->json;
    const unsigned int member =
        EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = json, .node = args->node, .name = args->name);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    return EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = json->text + json->node[member].text, .at = 0ULL,
                      .size = json->node[member].length, .end = EMBED_NULL);
}

// The order of two comments by their ids: the shorter id first, then by bytes. An id is a letter and a decimal count.
// Thus the order is the order of the counts
static int forge_comments_order(const void *one, const void *other)
{
    const CliForgeComment *const left = one;
    const CliForgeComment *const right = other;
    const unsigned long long left_length = cellul.len(&(CatenaFinitaCfg){.src = left->id, .cap = CLI_FORGE_COMMENT_ID});
    const unsigned long long right_length =
        cellul.len(&(CatenaFinitaCfg){.src = right->id, .cap = CLI_FORGE_COMMENT_ID});
    if (left_length != right_length)
    {
        return (left_length < right_length) ? -1 : 1;
    }
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = left->id, .other = right->id, .bytes = left_length});
    return (order < 0L) ? -1 : ((order > 0L) ? 1 : 0);
}

// The comment `at` of the list into `comment`. The call gives 1, or 0 past the last
EMBED_INLINE int forge_comments_record(const ForgeCommentsCtx *args)
{
    if (args->at >= s_forge.count)
    {
        return 0;
    }
    return g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_forge.cell,
                                                                  .offset = FORGE_COMMENTS_AT(args->at),
                                                                  .dst = args->comment,
                                                                  .bytes = EMBED_SIZEOF(CliForgeComment)});
}

// The comment with the id `id` into `comment`. A binary search reads the records, which go in the order of their ids.
// The call gives 1, or 0 where no record has the id
EMBED_INLINE int forge_comments_found(const ForgeCommentsCtx *args)
{
    static CliForgeComment s_wanted;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_FORGE_COMMENT_ID});
    if (length >= CLI_FORGE_COMMENT_ID)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_wanted.id, .src = args->id, .bytes = length + 1ULL});
    unsigned int low = 0u;
    unsigned int high = s_forge.count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (!EMBED_CALL(forge_comments_record, ForgeCommentsCtx, .at = middle, .comment = args->comment))
        {
            return 0;
        }
        const int order = forge_comments_order(args->comment, &s_wanted);
        if (order == 0)
        {
            return 1;
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return 0;
}

// The program gh run in the tree's folder with `words`, gh first and EMBED_NULL after the last, into `run_result`. The
// call gives 1 where gh ended well. Else it gives 0, with the first line of what gh wrote to its errors in `err_msg`
EMBED_INLINE int forge_comments_gh(const ForgeCommentsCtx *args)
{
    RunResult *const run_result = args->run_result;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = args->words, .folder = args->root,
                    .settings = EMBED_NULL, .count = 0u, .input = EMBED_NULL, .length = 0ULL,
                    .milliseconds_u64 = FORGE_COMMENTS_WAIT_MS, .run_result = run_result, .err_msg = &unstarted))
    {
        command_line_message_put(&(MessageCfg){.id = "report-file.did-not-start",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"words"},
                                               .values = (const char *const[]){"gh"},
                                               .count = 1u});
        return 0;
    }
    if (run_result->code == 0LL)
    {
        return 1;
    }
    const char *const err = (run_result->err != EMBED_NULL) ? run_result->err : "";
    const unsigned long long size = (run_result->err != EMBED_NULL) ? run_result->err_size : 0ULL;
    const unsigned long long from = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = err,
                                               .at = 0ULL, .size = size, .set = TEXT_WHITE);
    const unsigned long long to = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = err, .at = from,
                                             .size = size, .set = "\r\n");
    mmgr_line_put_n(args->err_msg, err + from, to - from);
    if (to == from)
    {
        mmgr_line_put(args->err_msg, "gh");
    }
    return 0;
}

// The record of the forge's comment `node` of the thread `at` into `comment`. The call gives 1, or 0 where a text
// passes its bytes
EMBED_INLINE int forge_comments_made(const ForgeCommentsCtx *args)
{
    const Json *const json = args->json;
    CliForgeComment *const comment = args->comment;
    const unsigned int thread = args->at;
    memor.set(&(MemoriaCfg){.dst = comment, .val = 0, .bytes = EMBED_SIZEOF(*comment)});
    comment->done = EMBED_CALL(
        json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
        .node = EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = json, .node = thread, .name = "isResolved"),
        .type = CFG_JSON_TRUE);
    const unsigned long long line =
        EMBED_CALL(forge_comments_number, ForgeCommentsCtx, .json = json, .node = args->node, .name = "line");
    comment->line = (line != 0ULL) ? line
                                   : EMBED_CALL(forge_comments_number, ForgeCommentsCtx, .json = json,
                                                .node = args->node, .name = "originalLine");
    VerbaLinea id = {comment->id, CLI_FORGE_COMMENT_ID, 0ULL};
    mmgr_line_ch(&id, 'P');
    mmgr_line_decimal(
        &id,
        EMBED_CALL(forge_comments_number, ForgeCommentsCtx, .json = json, .node = args->node, .name = "databaseId"),
        1u);
    unsigned long long thread_length = 0ULL;
    return (mmgr_line_finish(&id) != 0ULL) &&
           EMBED_CALL(forge_comments_text, ForgeCommentsCtx, .json = json, .node = thread, .name = "id",
                      .text_out = comment->thread, .capacity = CLI_FORGE_COMMENT_THREAD,
                      .length_out = &thread_length) &&
           EMBED_CALL(forge_comments_text, ForgeCommentsCtx, .json = json, .node = args->node, .name = "path",
                      .text_out = comment->path, .capacity = PATH_MAX_LEN, .length_out = &comment->path_length) &&
           EMBED_CALL(forge_comments_text, ForgeCommentsCtx, .json = json, .node = args->node, .name = "body",
                      .text_out = comment->text, .capacity = CLI_FORGE_COMMENT_TEXT,
                      .length_out = &comment->text_length);
}

// the comments of the thread `node`, JSON_NONE where it has no list of them
EMBED_INLINE unsigned int forge_comments_of(const ForgeCommentsCtx *args)
{
    const unsigned int comments =
        EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = args->json,
                   .node = EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = args->json, .node = args->node,
                                      .name = "comments"),
                   .name = "nodes");
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = comments,
                      .type = CFG_JSON_ARRAY)
               ? comments
               : JSON_NONE;
}

// The comments of gh's answer, `size` bytes of `text`, into the job's cell after its report. The answer holds the
// review threads of the branch's open pull request, each with its comments. The call counts the comments first. It
// takes the records in a temporary cell at that count, and puts them in the order of their ids. Then the job's cell
// takes them.
//
// A comment with a text past its bytes counts as refused, and the first one's file and line go in the report. The
// call gives 1, or 0 where the text is no JSON or the pool gives no cell, with why given
EMBED_INLINE int forge_comments_parsed(const ForgeCommentsCtx *args)
{
    ForgeCommentsRun *const run = args->run;
    Json json = {0};
    VerbaLinea err_msg = {run->report.why, EMBED_SIZEOF(run->report.why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->text,
                   .size = args->size, .err_msg = &err_msg, .owner = g_forge_comments_owner);
    int read = root != JSON_NONE;
    // data.repository.pullRequests.nodes, then its first pull request and the nodes of its review threads
    static const char *const s_way[] = {"data", "repository", "pullRequests", "nodes"};
    unsigned int node = root;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_way) / EMBED_SIZEOF(s_way[0]); at += 1u)
    {
        node = EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = &json, .node = node, .name = s_way[at]);
    }
    const unsigned int pull = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                         .array = node, .index = 0u);
    const unsigned int threads = EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = &json,
                                            .node = EMBED_CALL(forge_comments_member, ForgeCommentsCtx, .json = &json,
                                                               .node = pull, .name = "reviewThreads"),
                                            .name = "nodes");
    const int listed = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = threads,
                                  .type = CFG_JSON_ARRAY);
    unsigned int count = 0u;
    for (unsigned int thread = listed ? json.node[threads].first : JSON_NONE; thread != JSON_NONE;
         thread = json.node[thread].next)
    {
        const unsigned int comments = EMBED_CALL(forge_comments_of, ForgeCommentsCtx, .json = &json, .node = thread);
        count += (comments != JSON_NONE) ? json.node[comments].count : 0u;
    }
    CliForgeComment *const records =
        (read && (count != 0u)) ? g_platform_guard->temporary_buf_alloc(
                                      (unsigned long long)count * EMBED_SIZEOF(CliForgeComment), g_forge_comments_owner)
                                : EMBED_NULL;
    read = read && ((count == 0u) || (records != EMBED_NULL));
    for (unsigned int thread = (records != EMBED_NULL) ? json.node[threads].first : JSON_NONE; thread != JSON_NONE;
         thread = json.node[thread].next)
    {
        const unsigned int comments = EMBED_CALL(forge_comments_of, ForgeCommentsCtx, .json = &json, .node = thread);
        for (unsigned int one = (comments != JSON_NONE) ? json.node[comments].first : JSON_NONE; one != JSON_NONE;
             one = json.node[one].next)
        {
            CliForgeComment *const comment = &records[run->report.count];
            if (EMBED_CALL(forge_comments_made, ForgeCommentsCtx, .json = &json, .node = one, .at = thread,
                           .comment = comment))
            {
                run->report.count += 1u;
                continue;
            }
            if (run->report.refused == 0u)
            {
                (void)cellul.copy(
                    &(CatenaFinitaCfg){.dst = run->report.refused_path, .src = comment->path, .cap = PATH_MAX_LEN});
                run->report.refused_line = comment->line;
            }
            run->report.refused += 1u;
        }
    }
    if (records != EMBED_NULL)
    {
        sort_records(&(SortRecordsCfg){.base = records,
                                       .count = run->report.count,
                                       .size = EMBED_SIZEOF(CliForgeComment),
                                       .order = forge_comments_order});
        run->cell = g_platform_guard->movable_buf_alloc(FORGE_COMMENTS_AT(run->report.count), g_forge_comments_owner);
        read = run->cell != EMBED_NULL;
        for (unsigned int at = 0u; read && (at < run->report.count); at += 1u)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = run->cell,
                                                                          .offset = FORGE_COMMENTS_AT(at),
                                                                          .src = &records[at],
                                                                          .bytes = EMBED_SIZEOF(CliForgeComment)});
        }
        g_platform_guard->buf_release(records, g_forge_comments_owner);
    }
    if (!read && (err_msg.at == 0ULL))
    {
        mmgr_line_put(&err_msg, command_line_message("containers-pane.pool-no-room-list"));
    }
    if (json.node != EMBED_NULL)
    {
        g_platform_guard->buf_release(json.node, g_forge_comments_owner);
    }
    run->report.count = read ? run->report.count : 0u;
    run->report.why_length = read ? 0ULL : err_msg.at;
    return read;
}

// The act of the job on the forge: a resolve or an open again of a thread, or a delete of a comment. The call gives 1
// where gh ended well, else 0 with why given
EMBED_INLINE int forge_comments_act(const ForgeCommentsCtx *args)
{
    const ForgeCommentsRun *const run = args->run;
    char field[CLI_FORGE_COMMENT_THREAD + 4u];
    VerbaLinea field_line = {field, EMBED_SIZEOF(field), 0ULL};
    mmgr_line_put(&field_line, "id=");
    mmgr_line_put(&field_line, run->target);
    char endpoint[CLI_FORGE_COMMENT_THREAD + 40u];
    VerbaLinea endpoint_line = {endpoint, EMBED_SIZEOF(endpoint), 0ULL};
    mmgr_line_put(&endpoint_line, "repos/{owner}/{repo}/pulls/comments/");
    // a comment's id is `P` and its number, and the endpoint takes the number
    mmgr_line_put(&endpoint_line, run->target + 1);
    if ((mmgr_line_finish(&field_line) == 0ULL) || (mmgr_line_finish(&endpoint_line) == 0ULL))
    {
        return 0;
    }
    const char *const resolve[] = {
        "gh",
        "api",
        "graphql",
        "-f",
        field,
        "-f",
        "query=mutation($id:ID!){resolveReviewThread(input:{threadId:$id}){thread{isResolved}}}",
        EMBED_NULL};
    const char *const reopen[] = {
        "gh",
        "api",
        "graphql",
        "-f",
        field,
        "-f",
        "query=mutation($id:ID!){unresolveReviewThread(input:{threadId:$id}){thread{isResolved}}}",
        EMBED_NULL};
    const char *const deleted[] = {"gh", "api", "-X", "DELETE", endpoint, EMBED_NULL};
    const char *const *const words =
        (run->act == FORGE_COMMENTS_ACT_RESOLVE) ? resolve : ((run->act == FORGE_COMMENTS_ACT_OPEN) ? reopen : deleted);
    RunResult *const run_result = run_result_alloc();
    const int acted = EMBED_CALL(forge_comments_gh, ForgeCommentsCtx, .words = words, .root = run->root,
                                 .run_result = run_result, .err_msg = args->err_msg);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return acted;
}

// The job's cell pushed on the ring under the next ticket, EMBED_NULL where the pool had no room for it. The job waits
// while the place of the ticket holds the ticket of one lap before. Then the view's thread wakes
EMBED_INLINE void forge_comments_pushed(const ForgeCommentsCtx *args)
{
    const CarcerMovableEntry *const cell = args->run->cell;
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_report_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_report_wake);
        if (ticket_order_room(&s_reports, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_report_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the job as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)args->run;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_report_turnstiles, address,
                     &s_reports, stamp, &found);
    // Explicit cast carries the token of the cell as the job of the place
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_report_turnstiles, address, &s_reports,
                     stamp, (void *)(embed_word)cell, &found);
    if (s_forge.woken != EMBED_NULL)
    {
        s_forge.woken();
    }
}

// The next job's cell on the ring, which the step pops, into `cell_out`, and its place released. The call gives 1, or
// 0 where no job pushed one. The cell is EMBED_NULL where the pool had no room for it
EMBED_INLINE int forge_comments_taken(const CarcerMovableEntry **cell_out)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_reports, s_report_taken, &stamp))
    {
        return 0;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_report_turnstiles, address, &s_reports,
                     stamp, &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_report_turnstiles, &s_reports,
                     stamp, &found);
    s_report_taken += 1u;
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_report_wake);
    // Explicit cast reads the job of the place as the token of the cell that the job pushed
    *cell_out = (const CarcerMovableEntry *)popped;
    return 1;
}

// The job: the act first where it has one, then the list read into the job's cell after its report. The report goes
// at the start of the cell, and the cell on the ring. Where the pool closed before the job began, the process ends,
// and the job does nothing
static void forge_comments_job(void *context)
{
    ForgeCommentsRun *const run = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    ForgeCommentsReport *const report = &run->report;
    VerbaLinea err_msg = {report->why, EMBED_SIZEOF(report->why), 0ULL};
    const int acted = (run->act == FORGE_COMMENTS_ACT_NONE) ||
                      EMBED_CALL(forge_comments_act, ForgeCommentsCtx, .run = run, .err_msg = &err_msg);
    // the review threads of the open pull request whose head is the branch. Thus a branch with none reads as no list
    static const char *const s_query[] = {
        "gh",
        "api",
        "graphql",
        "-F",
        "owner={owner}",
        "-F",
        "name={repo}",
        "-F",
        "branch={branch}",
        "-f",
        "query=query($owner:String!,$name:String!,$branch:String!){repository(owner:$owner,name:$name){"
        "pullRequests(headRefName:$branch,states:[OPEN],first:1){nodes{reviewThreads(first:100){nodes{id isResolved "
        "comments(first:100){nodes{databaseId path line originalLine body}}}}}}}}",
        EMBED_NULL};
    RunResult *const run_result = run_result_alloc();
    report->read = acted && EMBED_CALL(forge_comments_gh, ForgeCommentsCtx, .words = s_query, .root = run->root,
                                       .run_result = run_result, .err_msg = &err_msg);
    report->why_length = err_msg.at;
    if (report->read)
    {
        report->read = EMBED_CALL(forge_comments_parsed, ForgeCommentsCtx, .text = run_result->out,
                                  .size = run_result->out_size, .run = run);
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    if (run->cell == EMBED_NULL)
    {
        run->cell = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(ForgeCommentsReport), g_forge_comments_owner);
    }
    if (run->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = run->cell, .offset = 0ULL, .src = report, .bytes = EMBED_SIZEOF(*report)});
    }
    EMBED_CALL(forge_comments_pushed, ForgeCommentsCtx, .run = run);
    platform_pool_pass_left(&pass);
}

// A job started on the jobs' ring with the act `act` on `id` first, in the tree at `root`, the window's own where it is
// EMBED_NULL. Where the ring cannot start a thread, this call runs the job itself, as threads.c asks. The call gives 1,
// or 0 where a job is out
EMBED_INLINE int forge_comments_start(const ForgeCommentsCtx *args)
{
    if (s_forge.out)
    {
        return 0;
    }
    const char *const root = (args->root != EMBED_NULL) ? args->root : command_line_root();
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_forge.root, .src = (root != EMBED_NULL) ? root : "", .cap = PATH_MAX_LEN});
    s_forge.once = 1;
    ForgeCommentsRun *const run = &s_forge.run;
    run->act = args->act;
    run->cell = EMBED_NULL;
    memor.set(&(MemoriaCfg){.dst = &run->report, .val = 0, .bytes = EMBED_SIZEOF(run->report)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = run->target, .src = args->id, .cap = EMBED_SIZEOF(run->target)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = run->root, .src = s_forge.root, .cap = EMBED_SIZEOF(run->root)});
    s_forge.out = 1;
    run->thread = (Thread){forge_comments_job, run, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &run->thread))
    {
        forge_comments_job(run);
    }
    return 1;
}

void cli_forge_comments_begin(const CliForgeCommentsCfg *args)
{
    s_forge.woken = args->woken;
}

void cli_forge_comments_waited(const CliForgeCommentsCfg *args)
{
    (void)args;
    if (s_forge.out)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_forge.run.thread);
    }
}

int cli_forge_comments_step(const CliForgeCommentsCfg *args)
{
    const CarcerMovableEntry *cell = EMBED_NULL;
    *args->length_out = 0ULL;
    if (!forge_comments_taken(&cell))
    {
        return 0;
    }
    // the job pushed its cell as its last act, and its ticket ends at once after
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_forge.run.thread);
    s_forge.out = 0;
    static ForgeCommentsReport s_report;
    memor.set(&(MemoriaCfg){.dst = &s_report, .val = 0, .bytes = EMBED_SIZEOF(s_report)});
    if ((cell == EMBED_NULL) || !g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                                    .cell = cell, .offset = 0ULL, .dst = &s_report, .bytes = EMBED_SIZEOF(s_report)}))
    {
        VerbaLinea why = {s_report.why, EMBED_SIZEOF(s_report.why), 0ULL};
        mmgr_line_put(&why, command_line_message("containers-pane.pool-no-room-list"));
        s_report.why_length = why.at;
        s_report.read = 0;
    }
    if (s_report.read)
    {
        (void)g_platform_guard->movable_buf_release(s_forge.cell, g_forge_comments_owner);
        s_forge.cell = cell;
        s_forge.count = s_report.count;
        s_forge.changes += 1ULL;
    }
    else
    {
        (void)g_platform_guard->movable_buf_release(cell, g_forge_comments_owner);
    }
    VerbaLinea why = {args->why_out, ERR_MSG_MAX_LEN, 0ULL};
    if (!s_report.read)
    {
        mmgr_line_put_n(&why, s_report.why, s_report.why_length);
    }
    else if (s_report.refused != 0u)
    {
        // the first comment whose text passes its bytes, by its file and line
        char line_text[24];
        VerbaLinea line = {line_text, EMBED_SIZEOF(line_text), 0ULL};
        mmgr_line_decimal(&line, s_report.refused_line, 1u);
        (void)mmgr_line_finish(&line);
        command_line_message_put(&(MessageCfg){.id = "definitions.too-long",
                                               .out = &why,
                                               .names = (const char *const[]){"path", "line"},
                                               .values = (const char *const[]){s_report.refused_path, line_text},
                                               .count = 2u});
    }
    *args->length_out = why.at;
    (void)mmgr_line_finish(&why);
    return 1;
}

int cli_forge_comments_read(const CliForgeCommentsCfg *args)
{
    return EMBED_CALL(forge_comments_start, ForgeCommentsCtx, .root = args->root, .act = FORGE_COMMENTS_ACT_NONE,
                      .id = "");
}

unsigned int cli_forge_comments_count(const CliForgeCommentsCfg *args)
{
    if (!s_forge.once)
    {
        // the first look at the list starts its first read
        (void)EMBED_CALL(forge_comments_start, ForgeCommentsCtx, .root = args->root, .act = FORGE_COMMENTS_ACT_NONE,
                         .id = "");
    }
    return s_forge.count;
}

int cli_forge_comments_at(const CliForgeCommentsCfg *args)
{
    return EMBED_CALL(forge_comments_record, ForgeCommentsCtx, .at = args->at, .comment = args->comment_out);
}

int cli_forge_comments_find(const CliForgeCommentsCfg *args)
{
    return EMBED_CALL(forge_comments_found, ForgeCommentsCtx, .id = args->id, .comment = args->comment_out);
}

// The act `act` on the comment `id` started in a job. The call gives 1, or 0 with why given where no comment has the
// id or a job is out
EMBED_INLINE int forge_comments_acted(const ForgeCommentsCtx *args)
{
    static CliForgeComment s_comment;
    if (!EMBED_CALL(forge_comments_found, ForgeCommentsCtx, .id = args->id, .comment = &s_comment))
    {
        command_line_message_put(&(MessageCfg){.id = "review-comments.no-comment",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->id},
                                               .count = 1u});
        return 0;
    }
    // a resolve acts on the comment's thread, and a delete on the comment
    const char *const target = (args->act == FORGE_COMMENTS_ACT_DELETE) ? s_comment.id : s_comment.thread;
    if (!EMBED_CALL(forge_comments_start, ForgeCommentsCtx, .root = EMBED_NULL, .act = args->act, .id = target))
    {
        mmgr_line_put(args->err_msg, command_line_message("containers.refreshing"));
        return 0;
    }
    return 1;
}

int cli_forge_comments_resolve(const CliForgeCommentsCfg *args)
{
    return EMBED_CALL(forge_comments_acted, ForgeCommentsCtx, .id = args->id,
                      .act = args->done ? FORGE_COMMENTS_ACT_RESOLVE : FORGE_COMMENTS_ACT_OPEN,
                      .err_msg = args->err_msg);
}

int cli_forge_comments_delete(const CliForgeCommentsCfg *args)
{
    return EMBED_CALL(forge_comments_acted, ForgeCommentsCtx, .id = args->id, .act = FORGE_COMMENTS_ACT_DELETE,
                      .err_msg = args->err_msg);
}

unsigned long long cli_forge_comments_changes(const CliForgeCommentsCfg *args)
{
    (void)args;
    return s_forge.changes;
}
