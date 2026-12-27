// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// containers_pane.c: the Containers pane's list, its read, its acts and its menus. A read is a bounded job of the jobs'
// ring of threads.c. The job holds a pass of the pool while it runs. It reads the tool's output into one movable cell,
// a report and then its records, sized at the count of lines or of items. It pushes the cell on a ticket ring, as the
// Profile pane's sink does, and wakes the view's thread. The step pops the cell, waits for the job's ticket, and takes
// the cell in place of the last one
#include "containers_pane.h"
#include "../../../../includes/develop/runner/runner.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "containers.h"
#include "containers_internal.h"

// the bytes of the status line, of an act's name, and the seconds that kubectl waits for the cluster. Also the places
// of the ring of the reports as a shift
#define PANE_STATUS 256u
#define PANE_ACT 16u
#define PANE_KUBECTL_WAIT "--request-timeout=10s"
#define PANE_REPORTS_SHIFT 2u

// the bytes of a count of containers or pods with its word, in the status line
#define CONTAINERS_PANE_COUNT_TEXT 64u

// The report at the start of a job's cell: the kind it read, and whether it read. Then the count of its records after
// the report, and the count out of the list. Last, why it did not read, with its length
typedef struct
{
    unsigned int kind;
    int read;
    unsigned int count;
    unsigned int refused;
    unsigned long long why_length;
    char why[ERR_MSG_MAX_LEN];
} ContainersReport;

// the offset of the record `at` in a job's cell, after the report
#define PANE_ROW_AT(at)                                                                                                \
    (EMBED_SIZEOF(ContainersReport) + ((unsigned long long)(at) * EMBED_SIZEOF(CliContainersPaneRow)))

// The job: the kind it reads, and the act and the container before the read, an empty act for none. Then its record of
// the jobs' ring, its cell, and the report that it writes at the start of the cell. The caller keeps it until the
// job's ticket ends
typedef struct
{
    unsigned int kind;
    char act[PANE_ACT];
    char name[CLI_CONTAINERS_TEXT];
    Thread thread;
    const CarcerMovableEntry *cell;
    ContainersReport report;
} ContainersRun;

// The pane: its kind, and whether a read started since it began. The cell of its list, the report and the records, and
// the report as the step took it. The status line with its length, and whether it reports a failure. Then whether a
// job is out, the job, and where the wake goes. The view's thread alone reads and writes it, but the job's thread,
// which writes the job's cell and report and reads the wake
static struct
{
    unsigned int kind;
    int read_once;
    const CarcerMovableEntry *list;
    ContainersReport taken;
    char status[PANE_STATUS];
    unsigned long long status_length;
    int failed;
    int out;
    ContainersRun run;
    void (*woken)(void);
} s_pane;

// The cells of the ended jobs: a ticket ring of embedded_types over its places, behind its turnstiles. A job pushes its
// cell under the next ticket, and the step pops them in order. The wake moves at each pop. The step alone reads and
// writes the next ticket that it pops
static EmbedTicketRingSlot s_report_slots[1u << PANE_REPORTS_SHIFT];
static EmbedTicketRing s_reports = {.mask = (1u << PANE_REPORTS_SHIFT) - 1u, .slots = s_report_slots};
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
    unsigned long long *length_out;
    const char *text;
    unsigned long long size;
    ContainersRun *run;
    CliContainersPaneRow *row;
    const char *act;
} ContainersPaneCtx;

// The string member `name` of the object `node` into `text_out`, CLI_CONTAINERS_TEXT bytes, with its length. 1, or 0
// where it passes its bytes. A member that is no string reads as empty
EMBED_INLINE int pane_member_text(const ContainersPaneCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = args->name),
                   .length_pointer = &length);
    if (text == EMBED_NULL)
    {
        length = 0ULL;
    }
    if (length >= CLI_CONTAINERS_TEXT)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = (text != EMBED_NULL) ? text : "", .bytes = length});
    args->text_out[length] = '\0';
    *args->length_out = length;
    return 1;
}

// the member `name` of the object `node`, JSON_NONE where it is none
EMBED_INLINE unsigned int pane_member(const ContainersPaneCtx *args)
{
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json, .object = args->node,
                      .name = args->name);
}

// The record of one line of docker's list, `size` bytes of `text`, a JSON object, into `row`. 1, or 0 where a text
// passes its bytes or the line is no object
EMBED_INLINE int pane_docker_row(const ContainersPaneCtx *args)
{
    CliContainersPaneRow *const row = args->row;
    Json json = {0};
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->text,
                   .size = args->size, .err_msg = &err_msg, .owner = g_containers_pane_owner);
    char state[CLI_CONTAINERS_TEXT];
    unsigned long long state_length = 0ULL;
    const int read = (root != JSON_NONE) &&
                     EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = root,
                                .type = CFG_JSON_OBJECT) &&
                     EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = &json, .node = root, .name = "Names",
                                .text_out = row->text, .length_out = &row->text_length) &&
                     EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = &json, .node = root, .name = "Image",
                                .text_out = row->second, .length_out = &row->second_length) &&
                     EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = &json, .node = root, .name = "Status",
                                .text_out = row->third, .length_out = &row->third_length) &&
                     EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = &json, .node = root, .name = "State",
                                .text_out = state, .length_out = &state_length);
    if (json.node != EMBED_NULL)
    {
        g_platform_guard->buf_release(json.node, g_containers_pane_owner);
    }
    if (!read || (row->text_length == 0ULL))
    {
        return 0;
    }
    row->type = CLI_CONTAINERS_ROW_ITEM;
    row->container[0] = '\0';
    // a docker with no State runs the container where its status starts with Up
    row->running =
        (state_length != 0ULL)
            ? cellul.eq(&(CatenaFinitaCfg){.src = state, .other = "running", .cap = EMBED_SIZEOF(state)})
            : cellul.starts(&(CatenaFinitaCfg){.src = row->third, .other = "Up", .cap = EMBED_SIZEOF(row->third)});
    return 1;
}

// The records of docker's list, `size` bytes of `text`, a JSON object a line, into the job's cell after its report. The
// call counts the lines first, and takes the cell at that count. 1, or 0 where the pool gives no cell
EMBED_INLINE int pane_docker_read(const ContainersPaneCtx *args)
{
    ContainersRun *const run = args->run;
    const char *const end = args->text + args->size;
    unsigned int lines = 0u;
    for (const char *line = args->text; line < end;)
    {
        const char *const stop =
            cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = (unsigned long long)(end - line), .byte = '\n'});
        const char *const after = (stop != EMBED_NULL) ? stop : end;
        lines += (after > line) ? 1u : 0u;
        line = after + 1;
    }
    run->cell = g_platform_guard->movable_buf_alloc(PANE_ROW_AT(lines), g_containers_pane_owner);
    if (run->cell == EMBED_NULL)
    {
        return 0;
    }
    for (const char *line = args->text; line < end;)
    {
        const char *const stop =
            cellul.chr(&(CatenaFinitaCfg){.src = line, .cap = (unsigned long long)(end - line), .byte = '\n'});
        const char *const after = (stop != EMBED_NULL) ? stop : end;
        // the line's bytes run to the newline, a carriage return before it among them, which JSON reads as space
        CliContainersPaneRow row;
        if ((after > line) && EMBED_CALL(pane_docker_row, ContainersPaneCtx, .text = line,
                                         .size = (unsigned long long)(after - line), .row = &row))
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = run->cell, .offset = PANE_ROW_AT(run->report.count), .src = &row, .bytes = EMBED_SIZEOF(row)});
            run->report.count += 1u;
        }
        else if (after > line)
        {
            run->report.refused += 1u;
        }
        line = after + 1;
    }
    return 1;
}

// The record of the pod `node` of kubectl's list into `row`: `namespace/name`, its containers parted by commas, its
// phase, and its first container. 1, or 0 where a text passes its bytes
EMBED_INLINE int pane_pod_row(const ContainersPaneCtx *args)
{
    CliContainersPaneRow *const row = args->row;
    const Json *const json = args->json;
    const unsigned int metadata =
        EMBED_CALL(pane_member, ContainersPaneCtx, .json = json, .node = args->node, .name = "metadata");
    char space[CLI_CONTAINERS_TEXT];
    unsigned long long space_length = 0ULL;
    char name[CLI_CONTAINERS_TEXT];
    unsigned long long name_length = 0ULL;
    const unsigned int status =
        EMBED_CALL(pane_member, ContainersPaneCtx, .json = json, .node = args->node, .name = "status");
    if (!EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = json, .node = metadata, .name = "namespace",
                    .text_out = space, .length_out = &space_length) ||
        !EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = json, .node = metadata, .name = "name",
                    .text_out = name, .length_out = &name_length) ||
        !EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = json, .node = status, .name = "phase",
                    .text_out = row->third, .length_out = &row->third_length) ||
        (name_length == 0ULL))
    {
        return 0;
    }
    VerbaLinea text = {row->text, EMBED_SIZEOF(row->text), 0ULL};
    mmgr_line_put_n(&text, space, space_length);
    mmgr_line_ch(&text, '/');
    mmgr_line_put_n(&text, name, name_length);
    row->text_length = text.at;
    VerbaLinea second = {row->second, EMBED_SIZEOF(row->second), 0ULL};
    row->container[0] = '\0';
    const unsigned int spec =
        EMBED_CALL(pane_member, ContainersPaneCtx, .json = json, .node = args->node, .name = "spec");
    const unsigned int containers =
        EMBED_CALL(pane_member, ContainersPaneCtx, .json = json, .node = spec, .name = "containers");
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = containers,
                   .type = CFG_JSON_ARRAY))
    {
        for (unsigned int child = json->node[containers].first; child != JSON_NONE; child = json->node[child].next)
        {
            char one[CLI_CONTAINERS_TEXT];
            unsigned long long one_length = 0ULL;
            if (!EMBED_CALL(pane_member_text, ContainersPaneCtx, .json = json, .node = child, .name = "name",
                            .text_out = one, .length_out = &one_length))
            {
                return 0;
            }
            if (second.at != 0ULL)
            {
                mmgr_line_put(&second, ", ");
            }
            else
            {
                memor.cpy(&(MemoriaCfg){.dst = row->container, .src = one, .bytes = one_length + 1ULL});
            }
            mmgr_line_put_n(&second, one, one_length);
        }
    }
    row->second_length = second.at;
    (void)mmgr_line_finish(&text);
    (void)mmgr_line_finish(&second);
    if (!mmgr_line_ok(&text) || !mmgr_line_ok(&second))
    {
        return 0;
    }
    row->type = CLI_CONTAINERS_ROW_ITEM;
    row->running =
        cellul.eq(&(CatenaFinitaCfg){.src = row->third, .other = "Running", .cap = EMBED_SIZEOF(row->third)});
    return 1;
}

// The records of kubectl's list, `size` bytes of `text`, a JSON object with its pods in `items`, into the job's cell
// after its report. The call counts the pods first, and takes the cell at that count. 1, or 0 where the text is no list
// or the pool gives no cell, with why given
EMBED_INLINE int pane_pods_read(const ContainersPaneCtx *args)
{
    ContainersRun *const run = args->run;
    Json json = {0};
    VerbaLinea err_msg = {run->report.why, EMBED_SIZEOF(run->report.why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->text,
                   .size = args->size, .err_msg = &err_msg, .owner = g_containers_pane_owner);
    const unsigned int items =
        (root != JSON_NONE) ? EMBED_CALL(pane_member, ContainersPaneCtx, .json = &json, .node = root, .name = "items")
                            : JSON_NONE;
    int read = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = items,
                          .type = CFG_JSON_ARRAY);
    if (!read)
    {
        mmgr_line_put(&err_msg,
                      (root != JSON_NONE) ? command_line_message("containers-pane.kubectl-wrote-no-list") : "");
    }
    unsigned int pods = 0u;
    for (unsigned int child = read ? json.node[items].first : JSON_NONE; child != JSON_NONE;
         child = json.node[child].next)
    {
        pods += 1u;
    }
    if (read)
    {
        run->cell = g_platform_guard->movable_buf_alloc(PANE_ROW_AT(pods), g_containers_pane_owner);
        read = run->cell != EMBED_NULL;
    }
    for (unsigned int child = read ? json.node[items].first : JSON_NONE; child != JSON_NONE;
         child = json.node[child].next)
    {
        CliContainersPaneRow row;
        if (EMBED_CALL(pane_pod_row, ContainersPaneCtx, .json = &json, .node = child, .row = &row))
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = run->cell, .offset = PANE_ROW_AT(run->report.count), .src = &row, .bytes = EMBED_SIZEOF(row)});
            run->report.count += 1u;
        }
        else
        {
            run->report.refused += 1u;
        }
    }
    if (json.node != EMBED_NULL)
    {
        g_platform_guard->buf_release(json.node, g_containers_pane_owner);
    }
    run->report.why_length = err_msg.at;
    return read;
}

// The job's cell pushed on the ring under the next ticket, EMBED_NULL where the pool had no room for it. The job waits
// while the place of the ticket holds the ticket of one lap before. Then the view's thread wakes
EMBED_INLINE void pane_report_pushed(const ContainersPaneCtx *args)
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
    if (s_pane.woken != EMBED_NULL)
    {
        s_pane.woken();
    }
}

// The next job's cell on the ring, which the step pops, into `cell_out`, and its place released. 1, or 0 where no job
// pushed one. The cell is EMBED_NULL where the pool had no room for it
EMBED_INLINE int pane_report_taken(const CarcerMovableEntry **cell_out)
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
    // the job that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_report_wake);
    // Explicit cast reads the job of the place as the token of the cell that the job pushed
    *cell_out = (const CarcerMovableEntry *)popped;
    return 1;
}

// The job: the act first where it has one, then the list read into the job's cell after its report. The report goes
// at the start of the cell, and the cell on the ring. The tool runs in cells of the pool, and so the job holds a pass
// of the pool. Where the pool closed before the job began, the process ends, and the job does nothing
static void pane_run_job(void *context)
{
    ContainersRun *const run = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    ContainersReport *const report = &run->report;
    VerbaLinea err_msg = {report->why, EMBED_SIZEOF(report->why), 0ULL};
    const int docker = run->kind == CLI_CONTAINERS_DOCKER;
    int acted = 1;
    if (run->act[0] != '\0')
    {
        acted =
            EMBED_CALL(cli_containers.act, CliContainersCfg, .name = run->name, .act = run->act, .err_msg = &err_msg);
    }
    static const char *const s_docker_words[] = {"ps", "-a", "--format", "{{json .}}"};
    static const char *const s_pods_words[] = {"get", "pods", "--all-namespaces", "-o", "json", PANE_KUBECTL_WAIT};
    RunResult *const run_result = run_result_alloc();
    report->read =
        acted && EMBED_CALL(cli_containers_variable_internal.tool, CliContainersVariableCtx,
                            .variable = docker ? "ORIOR_DOCKER" : "ORIOR_KUBECTL",
                            .program = docker ? "docker" : "kubectl", .request = docker ? s_docker_words : s_pods_words,
                            .count = docker ? 4u : 6u, .run_result = run_result, .err_msg = &err_msg);
    report->why_length = err_msg.at;
    if (report->read)
    {
        report->read = docker ? EMBED_CALL(pane_docker_read, ContainersPaneCtx, .text = run_result->out,
                                           .size = run_result->out_size, .run = run)
                              : EMBED_CALL(pane_pods_read, ContainersPaneCtx, .text = run_result->out,
                                           .size = run_result->out_size, .run = run);
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    if (run->cell == EMBED_NULL)
    {
        // the report alone, where no list read or the read took no cell
        run->cell = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(ContainersReport), g_containers_pane_owner);
    }
    // The cell holds the report at its start, sized for it or for it and the rows. MMgr refuses a write only past a
    // cell's end or on a free entry, and this write never fails. The coverage report drops its arm
    if ((run->cell != EMBED_NULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        !g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = run->cell, .offset = 0ULL, .src = report, .bytes = EMBED_SIZEOF(*report)}))
    { // GCOVR_EXCL_START
        (void)g_platform_guard->movable_buf_release(run->cell, g_containers_pane_owner);
        run->cell = EMBED_NULL;
    }
    // GCOVR_EXCL_STOP
    EMBED_CALL(pane_report_pushed, ContainersPaneCtx, .run = run);
    platform_pool_pass_left(&pass);
}

// The status line written for the state of the pane: a job out, a failure, or the count of the list
EMBED_INLINE void pane_status_write(const ContainersPaneCtx *args)
{
    (void)args;
    VerbaLinea line = {s_pane.status, EMBED_SIZEOF(s_pane.status), 0ULL};
    const int docker = s_pane.kind == CLI_CONTAINERS_DOCKER;
    if (s_pane.out)
    {
        if (s_pane.run.act[0] != '\0')
        {
            mmgr_line_put(&line, docker ? "docker " : "kubectl ");
            mmgr_line_put(&line, s_pane.run.act);
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, s_pane.run.name);
        }
        else
        {
            mmgr_line_put(&line, docker ? command_line_message("containers-pane.reading-docker-s-containers")
                                        : command_line_message("containers-pane.reading-cluster-s-pods"));
        }
    }
    else if (s_pane.failed)
    {
        mmgr_line_put_n(&line, s_pane.taken.why, s_pane.taken.why_length);
    }
    else
    {
        const unsigned int count = s_pane.taken.count;
        unsigned int running = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            CliContainersPaneRow row;
            // The list's cell holds `count` rows after its report, and the read of each row never fails. The coverage
            // report drops its arm
            if (EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = at,
                           .row = &row) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                row.running)
            {
                running += 1u;
            }
        }
        // the count of containers or pods with its own singular and plural, then the count that runs
        char counted[CONTAINERS_PANE_COUNT_TEXT];
        VerbaLinea counted_line = {counted, EMBED_SIZEOF(counted), 0ULL};
        const char *const containers = (count == 1u) ? "containers-pane.container" : "containers-pane.containers";
        const char *const pods = (count == 1u) ? "containers-pane.pod" : "containers-pane.pods";
        command_line_message_put(&(MessageCfg){.id = docker ? containers : pods,
                                               .out = &counted_line,
                                               .number_names = (const char *const[]){"count"},
                                               .numbers = (const unsigned long long[]){count},
                                               .number_count = 1u});
        (void)mmgr_line_finish(&counted_line);
        const char *const listed = docker ? "containers-pane.docker-running" : "containers-pane.kubernetes-running";
        const char *const dropped =
            docker ? "containers-pane.docker-running-dropped" : "containers-pane.kubernetes-running-dropped";
        command_line_message_put(&(MessageCfg){.id = (s_pane.taken.refused != 0u) ? dropped : listed,
                                               .out = &line,
                                               .names = (const char *const[]){"counted"},
                                               .values = (const char *const[]){counted},
                                               .count = 1u,
                                               .number_names = (const char *const[]){"running", "dropped"},
                                               .numbers = (const unsigned long long[]){running, s_pane.taken.refused},
                                               .number_count = 2u});
    }
    s_pane.status_length = line.at;
    (void)mmgr_line_finish(&line);
}

// A job started on the jobs' ring, the act `act` on the container `name` first where `act` is not empty. Where the
// ring cannot start a thread, this call runs the job itself, as threads.c asks. 1, or 0 where a job is out
EMBED_INLINE int pane_run_start(const ContainersPaneCtx *args)
{
    if (s_pane.out)
    {
        return 0;
    }
    ContainersRun *const run = &s_pane.run;
    run->kind = s_pane.kind;
    run->cell = EMBED_NULL;
    memor.set(&(MemoriaCfg){.dst = &run->report, .val = 0, .bytes = EMBED_SIZEOF(run->report)});
    run->report.kind = s_pane.kind;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = run->act, .src = args->act, .cap = EMBED_SIZEOF(run->act)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = run->name, .src = args->name, .cap = EMBED_SIZEOF(run->name)});
    s_pane.out = 1;
    s_pane.read_once = 1;
    EMBED_CALL(pane_status_write, ContainersPaneCtx, .run = run);
    run->thread = (Thread){pane_run_job, run, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &run->thread))
    {
        pane_run_job(run);
    }
    return 1;
}

void cli_containers_pane_begin(const CliContainersPaneCfg *args)
{
    s_pane.woken = args->woken;
    s_pane.kind = CLI_CONTAINERS_DOCKER;
    EMBED_CALL(pane_status_write, ContainersPaneCtx, .run = &s_pane.run);
}

void cli_containers_pane_waited(const CliContainersPaneCfg *args)
{
    (void)args;
    if (s_pane.out)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_pane.run.thread);
    }
}

int cli_containers_pane_step(const CliContainersPaneCfg *args)
{
    (void)args;
    const CarcerMovableEntry *cell = EMBED_NULL;
    if (!pane_report_taken(&cell))
    {
        return 0;
    }
    // the job pushed its cell as its last act, and its ticket ends at once after
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_pane.run.thread);
    s_pane.out = 0;
    ContainersReport report = {0};
    // A job's cell holds its report at its start, and MMgr refuses a read only past a cell's end or on a free entry.
    // The read never fails, and the coverage report drops its arm
    if ((cell == EMBED_NULL) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        !g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &report, .bytes = EMBED_SIZEOF(report)}))
    {
        VerbaLinea why = {report.why, EMBED_SIZEOF(report.why), 0ULL};
        mmgr_line_put(&why, command_line_message("containers-pane.pool-no-room-list"));
        report.why_length = why.at;
        report.kind = s_pane.kind;
    }
    if (report.kind != s_pane.kind)
    {
        // the kind changed while the job was out: its list is of the other kind, and a read of this one follows
        (void)g_platform_guard->movable_buf_release(cell, g_containers_pane_owner);
        (void)EMBED_CALL(pane_run_start, ContainersPaneCtx, .act = "", .name = "");
        return 1;
    }
    const int acted = s_pane.run.act[0] != '\0';
    if (report.read || !acted)
    {
        // a list read, or a read that failed, takes the place of the last list
        (void)g_platform_guard->movable_buf_release(s_pane.list, g_containers_pane_owner);
        s_pane.list = cell;
        const unsigned int count = report.read ? report.count : 0u;
        s_pane.taken = report;
        s_pane.taken.count = count;
    }
    else
    {
        // an act that failed keeps the last list, and its why goes on the status line
        (void)g_platform_guard->movable_buf_release(cell, g_containers_pane_owner);
        memor.cpy(&(MemoriaCfg){.dst = s_pane.taken.why, .src = report.why, .bytes = EMBED_SIZEOF(report.why)});
        s_pane.taken.why_length = report.why_length;
    }
    s_pane.failed = !report.read;
    EMBED_CALL(pane_status_write, ContainersPaneCtx, .run = &s_pane.run);
    return 1;
}

void cli_containers_pane_kind_set(const CliContainersPaneCfg *args)
{
    s_pane.kind = (args->kind == CLI_CONTAINERS_PODS) ? CLI_CONTAINERS_PODS : CLI_CONTAINERS_DOCKER;
    if (s_pane.out)
    {
        // the job that is out reads the other kind, and its step starts a read of this one
        return;
    }
    (void)g_platform_guard->movable_buf_release(s_pane.list, g_containers_pane_owner);
    s_pane.list = EMBED_NULL;
    memor.set(&(MemoriaCfg){.dst = &s_pane.taken, .val = 0, .bytes = EMBED_SIZEOF(s_pane.taken)});
    s_pane.failed = 0;
    (void)EMBED_CALL(pane_run_start, ContainersPaneCtx, .act = "", .name = "");
}

int cli_containers_pane_read(const CliContainersPaneCfg *args)
{
    (void)args;
    return EMBED_CALL(pane_run_start, ContainersPaneCtx, .act = "", .name = "");
}

int cli_containers_pane_act(const CliContainersPaneCfg *args)
{
    if (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_CONTAINERS_TEXT}) >= CLI_CONTAINERS_TEXT)
    {
        return 0;
    }
    return EMBED_CALL(pane_run_start, ContainersPaneCtx, .act = args->act, .name = args->name);
}

unsigned int cli_containers_pane_rows(const CliContainersPaneCfg *args)
{
    (void)args;
    if (!s_pane.read_once)
    {
        // the first look at the pane reads its list
        (void)EMBED_CALL(pane_run_start, ContainersPaneCtx, .act = "", .name = "");
    }
    // the list's notice where it has no row: none while a job is out or a failure is on the status line
    const unsigned int count = s_pane.taken.count;
    return (count != 0u) ? count : ((s_pane.out || s_pane.failed) ? 0u : 1u);
}

int cli_containers_pane_row(const CliContainersPaneCfg *args)
{
    CliContainersPaneRow *const row = args->row;
    if (args->at < s_pane.taken.count)
    {
        return g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_pane.list, .offset = PANE_ROW_AT(args->at), .dst = row, .bytes = EMBED_SIZEOF(*row)});
    }
    // A row at 0 with a count past 0 took the read above, and the test of the count never passes. The coverage report
    // drops it
    if ((args->at != 0u) || (s_pane.taken.count != 0u) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
        s_pane.out || s_pane.failed)
    {
        return 0;
    }
    row->type = CLI_CONTAINERS_ROW_NOTICE;
    row->running = 0;
    VerbaLinea text = {row->text, EMBED_SIZEOF(row->text), 0ULL};
    mmgr_line_put(&text, command_line_message((s_pane.kind == CLI_CONTAINERS_DOCKER) ? "containers-pane.no-containers"
                                                                                     : "containers-pane.no-pods"));
    row->text_length = text.at;
    (void)mmgr_line_finish(&text);
    row->second[0] = '\0';
    row->second_length = 0ULL;
    row->third[0] = '\0';
    row->third_length = 0ULL;
    row->container[0] = '\0';
    return 1;
}

void cli_containers_pane_status(const CliContainersPaneCfg *args)
{
    *args->status_out =
        (CliContainersPaneStatus){s_pane.status, s_pane.status_length, s_pane.failed, s_pane.kind, s_pane.out};
}

int cli_containers_pane_line(const CliContainersPaneCfg *args)
{
    CliContainersLine *const line = args->line_out;
    const int docker = args->kind == CLI_CONTAINERS_DOCKER;
    // the variable's words, its program first, or the tool's name where it names none
    static Words s_words;
    s_words.count = 0u;
    s_words.used = 0u;
    s_words.full = 0;
    if (!EMBED_CALL(runner_variable.program_words, RunnerVariableCfg,
                    .variable = docker ? "ORIOR_DOCKER" : "ORIOR_KUBECTL", .words = &s_words))
    {
        s_words.count = 0u;
        s_words.used = 0u;
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = docker ? "docker" : "kubectl");
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = args->words[at]);
    }
    if (s_words.full || (s_words.count > CLI_CONTAINERS_WORDS))
    {
        return 0;
    }
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < s_words.count; at += 1u)
    {
        const unsigned long long length =
            cellul.len(&(CatenaFinitaCfg){.src = s_words.word_text[at], .cap = EMBED_SIZEOF(line->text)});
        if (used + length + 1ULL > EMBED_SIZEOF(line->text))
        {
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = line->text + used, .src = s_words.word_text[at], .bytes = length + 1ULL});
        line->word[at] = line->text + used;
        used += length + 1ULL;
    }
    line->word[s_words.count] = EMBED_NULL;
    line->count = s_words.count;
    return 1;
}

// the lines that a container's or a pod's logs show before they follow it
#define PANE_LOG_TAIL "500"

int cli_containers_pane_command(const CliContainersPaneCfg *args)
{
    const char *const name = (args->count != 0u) ? args->words[0] : "";
    const int logs = cellul.eq(&(CatenaFinitaCfg){.src = args->act, .other = "logs", .cap = POOL_BYTES});
    const int terminal = cellul.eq(&(CatenaFinitaCfg){.src = args->act, .other = "terminal", .cap = POOL_BYTES});
    const int run = cellul.eq(&(CatenaFinitaCfg){.src = args->act, .other = "run", .cap = POOL_BYTES});
    // Docker refuses a slash in a container's name. Thus a slash names a pod as `namespace/name`
    const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = name, .cap = CLI_CONTAINERS_TEXT, .byte = '/'});
    if ((name[0] == '\0') || !(logs || terminal || run) || (run && ((slash != EMBED_NULL) || (args->count < 2u))))
    {
        return 0;
    }
    const char *words[CLI_CONTAINERS_WORDS];
    unsigned int count = 0u;
    if (slash == EMBED_NULL)
    {
        static const char *const s_logs[] = {"logs", "-f", "--tail", PANE_LOG_TAIL};
        static const char *const s_exec[] = {"exec", "-it"};
        const char *const *const first = logs ? s_logs : s_exec;
        const unsigned int first_count = logs ? 4u : 2u;
        // the command's words after the name, the shell where the act is the terminal
        const unsigned int after = run ? (args->count - 1u) : (terminal ? 1u : 0u);
        if (first_count + 1u + after > CLI_CONTAINERS_WORDS)
        {
            return 0;
        }
        for (unsigned int at = 0u; at < first_count; at += 1u)
        {
            words[count] = first[at];
            count += 1u;
        }
        words[count] = name;
        count += 1u;
        for (unsigned int at = 0u; at < after; at += 1u)
        {
            words[count] = run ? args->words[at + 1u] : "sh";
            count += 1u;
        }
        return EMBED_CALL(cli_containers_pane.line, CliContainersPaneCfg, .kind = CLI_CONTAINERS_DOCKER, .words = words,
                          .count = count, .line_out = args->line_out);
    }
    // the namespace before the slash, its own word
    char space[CLI_CONTAINERS_TEXT];
    const unsigned long long space_length = (unsigned long long)(slash - name);
    if ((space_length == 0ULL) || (slash[1] == '\0'))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = space, .src = name, .bytes = space_length});
    space[space_length] = '\0';
    static const char *const s_pod_logs[] = {"logs", "-f", "--tail=" PANE_LOG_TAIL, "-n"};
    static const char *const s_pod_exec[] = {"exec", "-it", "-n"};
    const char *const *const first = logs ? s_pod_logs : s_pod_exec;
    const unsigned int first_count = logs ? 4u : 3u;
    for (unsigned int at = 0u; at < first_count; at += 1u)
    {
        words[count] = first[at];
        count += 1u;
    }
    words[count] = space;
    words[count + 1u] = slash + 1;
    count += 2u;
    if ((args->count > 1u) && (args->words[1][0] != '\0'))
    {
        words[count] = "-c";
        words[count + 1u] = args->words[1];
        count += 2u;
    }
    if (terminal)
    {
        words[count] = "--";
        words[count + 1u] = "sh";
        count += 2u;
    }
    return EMBED_CALL(cli_containers_pane.line, CliContainersPaneCfg, .kind = CLI_CONTAINERS_PODS, .words = words,
                      .count = count, .line_out = args->line_out);
}

int cli_containers_pane_menu(const CliContainersPaneCfg *args)
{
    CliContainersPaneRow row;
    const int item = EMBED_CALL(cli_containers_pane.row, CliContainersPaneCfg, .at = args->at, .row = &row) &&
                     (row.type == CLI_CONTAINERS_ROW_ITEM);
    const int docker = s_pane.kind == CLI_CONTAINERS_DOCKER;
    menus_own_begin();
    if (item)
    {
        // a tab parts a pod's name from its first container, two words of the command
        char words[(2u * CLI_CONTAINERS_TEXT) + 2u];
        VerbaLinea line = {words, EMBED_SIZEOF(words), 0ULL};
        mmgr_line_put(&line, row.text);
        if (!docker && (row.container[0] != '\0'))
        {
            mmgr_line_ch(&line, '\t');
            mmgr_line_put(&line, row.container);
        }
        (void)mmgr_line_finish(&line);
        (void)menus_own_named(&(MenusCfg){.command = "container-logs", .item_args = words});
        (void)menus_own_named(&(MenusCfg){.command = "container-terminal", .item_args = words});
        if (docker)
        {
            (void)menus_own_named(&(MenusCfg){.command = "container-run", .item_args = row.text});
            (void)menus_own_named(&(MenusCfg){.command = "container-open", .item_args = row.text});
            menus_own_line();
            if (row.running)
            {
                (void)menus_own_named(&(MenusCfg){.command = "container-stop", .item_args = row.text});
                (void)menus_own_named(&(MenusCfg){.command = "container-restart", .item_args = row.text});
            }
            else
            {
                (void)menus_own_named(&(MenusCfg){.command = "container-start", .item_args = row.text});
            }
        }
        menus_own_line();
    }
    (void)menus_own_named(&(MenusCfg){.command = "containers-read", .item_args = ""});
    (void)menus_own_named(&(MenusCfg){.command = "containers-type", .item_args = docker ? "pods" : "docker"});
    return 1;
}
