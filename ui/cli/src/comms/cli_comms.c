// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms.c: the registered parts and their grants, the listeners on each channel, and each sent message. The code
// refuses a message where its sender cannot send there. Else it counts it, stores it among its channel's last, and
// passes it to every listener that has a grant of the channel's name. The tables, each part's grants and each stored
// message live in movable cells, read by value and written back
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/command_line/rings.h"
#include "../../../../includes/comms/comms.h"
#include "../../../../includes/comms/comms_internal.h"
#include "../../../../includes/comms/interface_internal.h"
#include "../../../../includes/comms/interface_serve.h"
#include "../../../../includes/container/container.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/machine/net.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "../requests/requests.h"

#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

// `run` with `context` run as one job of the comms, after the jobs pushed before it, and returned from as it ends.
// A job that runs a job of the comms runs it at once (cli_comms.c)
static void comms_run(void (*run)(void *context), void *context);

// The parts, the listeners and the traffic. Only a job of the comms reads and writes them, but `stamp`, an atomic
// word that a reader reads at any time
static CommsWorkState s_comms = {0};

// The jobs of the comms, on a claim and job ring of their own
static JobRing s_comms_jobs = JOB_RING_INIT(s_comms_jobs);

static void comms_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_comms_jobs, run, context);
}

// the tables taken in their one movable cell, all empty, as the code first needs one of them. The caller runs in a
// job of the comms
static void comms_tables_init(void)
{
    if (s_comms.tables != NULL)
    {
        return;
    }
    const CarcerMovableEntry *const tables = g_platform_guard->movable_buf_alloc(COMMS_TABLES_BYTES, g_comms_owner);
    if (tables == NULL)
    {
        return;
    }
    // the stored rings borrow their bytes. Thus they stay fixed, outside the pool, where they punch no hole in the
    // persistent tier. The code empties them here for each begin
    static CommsStored s_stored[COMMS_CHANNELS];
    // every place empty: the whole cell written as zeroes in one write from a temporary cell
    unsigned char *const zeroes = g_platform_guard->temporary_buf_alloc(COMMS_TABLES_BYTES, g_comms_owner);
    if (zeroes == NULL)
    {
        (void)g_platform_guard->movable_buf_release(tables, g_comms_owner);
        return;
    }
    memor.set(&(MemoriaCfg){.dst = s_stored, .val = 0, .bytes = sizeof(s_stored)});
    // each channel's messages lie in the channel's span of the comms part of the rings block
    unsigned char *const messages = EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_COMMS);
    for (unsigned int at = 0u; at < COMMS_CHANNELS; at += 1u)
    {
        s_stored[at].last = (CommsStoredMsg *)(void *)(messages + ((unsigned long long)at * COMMS_STORED_BYTES));
    }
    s_comms.stored = s_stored;
    memor.set(&(MemoriaCfg){.dst = zeroes, .val = 0, .bytes = (embed_word)COMMS_TABLES_BYTES});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = tables, .src = zeroes, .bytes = COMMS_TABLES_BYTES});
    g_platform_guard->buf_release(zeroes, g_comms_owner);
    s_comms.tables = tables;
    s_comms.parts_capacity = COMMS_PARTS;
    s_comms.listeners_capacity = COMMS_LISTENERS;
    s_comms.channels_capacity = COMMS_CHANNELS;
}

static void cli_comms_end_run(void)
{
    if (s_comms.tables == NULL)
    {
        return;
    }
    // every reserved part's grants cell let go
    for (unsigned int at = 0u; at < s_comms.parts_capacity; at += 1u)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        if (part.reserved && (part.grants != NULL))
        {
            (void)g_platform_guard->movable_buf_release(part.grants, g_comms_owner);
        }
    }
    // every channel's stored messages' cells let go, then the stored rings' cell and the tables
    for (unsigned int at = 0u; at < s_comms.channels; at += 1u)
    {
        CommsStored *const ring = &s_comms.stored[at];
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &ring->ring, .out_index = &front});
        const size_t stored = anularis.seg_inflight(&(AnularisCfg){.ring = &ring->ring});
        for (size_t one = 0u; one < stored; one += 1u)
        {
            (void)g_platform_guard->movable_buf_release(ring->last[MMGR_RING_WRAP(front + one, COMMS_STORED_RING)].cell,
                                                        g_comms_owner);
        }
    }
    (void)g_platform_guard->movable_buf_release(s_comms.tables, g_comms_owner);
    s_comms = (CommsWorkState){0};
}

// One call of comms_end as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliCommsJobCommsEnd;

// the job of comms_end, run by the thread that holds the claim of the comms
static void cli_comms_end_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsEnd *const call = (CliCommsJobCommsEnd *)context;
    call->ran = 1;
    cli_comms_end_run();
}

void comms_end(void)
{
    CliCommsJobCommsEnd call = {0};
    comms_run(cli_comms_end_job, &call);
}

typedef struct
{
    const char *key;
    const char *const *required;
    unsigned int count;
    const CommsPart *part;
    unsigned int from;
    unsigned int granted_count;
    const char *channel;
    unsigned int traffic_at;
    const char *from_name;
    const char *body;
    unsigned long long size;
    unsigned int part_at;
    int refused;
} CommsCtx;
// the place of the part of `key`, COMMS_PARTS where it is no part's. The caller runs in a job of the comms
EMBED_INLINE unsigned int comms_part_get(const CommsCtx *args)
{
    for (unsigned int at = 0u; at < s_comms.parts_capacity; at += 1u)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        if (part.reserved && (cellul.eq(&(CatenaFinitaCfg){.src = part.key, .other = args->key, .cap = POOL_BYTES})))
        {
            return at;
        }
    }
    return COMMS_PARTS;
}

// whether `channel` is within one of `part`'s grants from `from`, `granted_count` of them
EMBED_INLINE int comms_granted(const CommsCtx *args)
{
    int granted = 0;
    for (unsigned int grant = 0u; (grant < args->granted_count) && !granted; grant += 1u)
    {
        char outer[NAME_MAX_LEN];
        outer[0] = '\0';
        if ((args->part->grants != NULL) && ((args->from + grant) < args->part->listens + args->part->send_grants))
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->part->grants,
                                    .offset = (unsigned long long)(args->from + grant) * NAME_MAX_LEN,
                                    .dst = outer,
                                    .bytes = NAME_MAX_LEN});
        }
        granted = EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = args->channel, .outer = outer);
    }
    return granted;
}

static int cli_comms_register_run(const CommsNameCfg *args)
{
    int has_process = args->has_process;
    unsigned int process = args->process;
    const char *const *listen = args->listen;
    unsigned int listens = args->listens;
    const char *const *send_grant = args->send_grant;
    unsigned int send_grants = args->send_grants;
    unsigned char secret[32];
    if (!EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = secret, .size = sizeof(secret)))
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.system-did-not-give"));
        return 0;
    }
    if ((listens > COMMS_GRANTS) || (send_grants > COMMS_GRANTS))
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.part-max-16-grants"));
        return 0;
    }
    VerbaLinea written = {args->key_out, COMMS_KEY, 0ULL};
    for (unsigned int at = 0u; at < sizeof(secret); at += 1u)
    {
        mmgr_line_ch(&written, "0123456789abcdef"[secret[at] >> 4u]);
        mmgr_line_ch(&written, "0123456789abcdef"[secret[at] & 15u]);
    }
    mmgr_line_finish(&written);
    comms_tables_init();
    unsigned int place = COMMS_PARTS;
    for (unsigned int at = 0u; (at < s_comms.parts_capacity) && (place == COMMS_PARTS); at += 1u)
    {
        CommsPart part_1 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part_1)),
                                .dst = &part_1,
                                .bytes = sizeof(part_1)});

        place = part_1.reserved ? place : at;
    }
    const unsigned int grants = listens + send_grants;
    const CarcerMovableEntry *const granted =
        ((place != COMMS_PARTS) && (grants != 0u))
            ? g_platform_guard->movable_buf_alloc((unsigned long long)grants * NAME_MAX_LEN, g_comms_owner)
            : NULL;
    if ((place == COMMS_PARTS) || ((grants != 0u) && (granted == NULL)))
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.comms-layer-maximum-number"));
        return 0;
    }
    CommsPart part;
    memor.set(&(MemoriaCfg){.dst = &part, .val = 0, .bytes = sizeof(part)});
    part.reserved = 1;
    part.grants = granted;
    memor.cpy(&(MemoriaCfg){.dst = part.key,
                            .src = args->key_out,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key_out, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = part.name,
                            .src = args->name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1u});
    part.has_process = has_process;
    part.process = process;
    for (unsigned int at = 0u; at < grants; at += 1u)
    {
        char name[NAME_MAX_LEN];
        memor.set(&(MemoriaCfg){.dst = name, .val = 0, .bytes = sizeof(name)});
        const char *const grant = (at < listens) ? listen[at] : send_grant[at - listens];
        memor.cpy(&(MemoriaCfg){
            .dst = name, .src = grant, .bytes = cellul.len(&(CatenaFinitaCfg){.src = grant, .cap = POOL_BYTES}) + 1u});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = granted, .offset = (unsigned long long)at * NAME_MAX_LEN, .src = name, .bytes = sizeof(name)});
    }
    part.listens = listens;
    part.send_grants = send_grants;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)place * sizeof(CommsPart)),
                            .src = &part,
                            .bytes = sizeof(CommsPart)});
    (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
    return 1;
}

// One call of comms_comms_register as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsNameCfg *args;
    int result;
} CliCommsJobCommsRegister;

// the job of comms_comms_register, run by the thread that holds the claim of the comms
static void cli_comms_register_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsRegister *const call = (CliCommsJobCommsRegister *)context;
    call->result = cli_comms_register_run(call->args);
}

int comms_comms_register(const CommsNameCfg *args)
{
    CliCommsJobCommsRegister call = {args, 0};
    comms_run(cli_comms_register_job, &call);
    return call.result;
}

static int cli_comms_register_persistent_run(const CommsNameCfg *args)
{
    if (!EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = args->name, .has_process = 0, .process = 0u,
                    .listen = args->listen, .listens = args->listens, .send_grant = args->send_grant,
                    .send_grants = args->send_grants, .key_out = args->key_out, .err_msg = args->err_msg))
    {
        return 0;
    }
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key_out);
    if (at < COMMS_PARTS)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        part.persistent = 1;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(CommsPart)),
                                .src = &part,
                                .bytes = sizeof(CommsPart)});
    }
    return 1;
}

// One call of comms_register_persistent as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsNameCfg *args;
    int result;
} CliCommsJobCommsRegisterPersistent;

// the job of comms_register_persistent, run by the thread that holds the claim of the comms
static void cli_comms_register_persistent_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsRegisterPersistent *const call = (CliCommsJobCommsRegisterPersistent *)context;
    call->result = cli_comms_register_persistent_run(call->args);
}

int comms_register_persistent(const CommsNameCfg *args)
{
    CliCommsJobCommsRegisterPersistent call = {args, 0};
    comms_run(cli_comms_register_persistent_job, &call);
    return call.result;
}

// the first of `required`, `count` of them, that no grant of `part` from `from`, `granted_count` of them, contains
// within it. NULL where a grant holds each
EMBED_INLINE const char *comms_beyond(const CommsCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (!EMBED_CALL(comms_granted, CommsCtx, .part = args->part, .from = args->from,
                        .granted_count = args->granted_count, .channel = args->required[at]))
        {
            return args->required[at];
        }
    }
    return NULL;
}

static int cli_comms_register_under_run(const CommsNameCfg *args)
{
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->parent);
    if (at == COMMS_PARTS)
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.no-part-key"));
        return 0;
    }
    CommsPart granter = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(granter)),
                            .dst = &granter,
                            .bytes = sizeof(granter)});
    const char *beyond = EMBED_CALL(comms_beyond, CommsCtx, .required = args->listen, .count = args->listens,
                                    .part = &granter, .from = 0u, .granted_count = granter.listens);
    beyond = (beyond != NULL)
                 ? beyond
                 : EMBED_CALL(comms_beyond, CommsCtx, .required = args->send_grant, .count = args->send_grants,
                              .part = &granter, .from = granter.listens, .granted_count = granter.send_grants);
    if (beyond != NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "comms.cannot-grant-which-not",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name", "beyond"},
                                               .values = (const char *const[]){granter.name, beyond},
                                               .count = 2u});
        return 0;
    }
    return comms_name.comms_register(args);
}

// One call of comms_register_under as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsNameCfg *args;
    int result;
} CliCommsJobCommsRegisterUnder;

// the job of comms_register_under, run by the thread that holds the claim of the comms
static void cli_comms_register_under_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsRegisterUnder *const call = (CliCommsJobCommsRegisterUnder *)context;
    call->result = cli_comms_register_under_run(call->args);
}

int comms_register_under(const CommsNameCfg *args)
{
    CliCommsJobCommsRegisterUnder call = {args, 0};
    comms_run(cli_comms_register_under_job, &call);
    return call.result;
}

static int cli_comms_is_persistent_run(const CommsProcessCfg *args)
{
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key);
    CommsPart part_2 = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part_2)),
                            .dst = &part_2,
                            .bytes = sizeof(part_2)});

    const int persistent = (at < COMMS_PARTS) && part_2.persistent;
    return persistent;
}

// One call of comms_is_persistent as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsProcessCfg *args;
    int result;
} CliCommsJobCommsIsPersistent;

// the job of comms_is_persistent, run by the thread that holds the claim of the comms
static void cli_comms_is_persistent_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsIsPersistent *const call = (CliCommsJobCommsIsPersistent *)context;
    call->result = cli_comms_is_persistent_run(call->args);
}

int comms_is_persistent(const CommsProcessCfg *args)
{
    CliCommsJobCommsIsPersistent call = {args, 0};
    comms_run(cli_comms_is_persistent_job, &call);
    return call.result;
}

static void cli_comms_bind_run(const CommsProcessCfg *args)
{
    unsigned int process = args->process;
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key);
    if (at < COMMS_PARTS)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        part.has_process = 1;
        part.process = process;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(CommsPart)),
                                .src = &part,
                                .bytes = sizeof(CommsPart)});
        (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
    }
}

// One call of comms_bind as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsProcessCfg *args;
} CliCommsJobCommsBind;

// the job of comms_bind, run by the thread that holds the claim of the comms
static void cli_comms_bind_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliCommsJobCommsBind *const call = (const CliCommsJobCommsBind *)context;
    cli_comms_bind_run(call->args);
}

void comms_bind(const CommsProcessCfg *args)
{
    CliCommsJobCommsBind call = {args};
    comms_run(cli_comms_bind_job, &call);
}

static void cli_comms_leave_run(const CommsProcessCfg *args)
{
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key);
    if (at < COMMS_PARTS)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        part.reserved = 0;
        (void)g_platform_guard->movable_buf_release(part.grants, g_comms_owner);
        part.grants = NULL;
        part.listens = 0u;
        part.send_grants = 0u;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(CommsPart)),
                                .src = &part,
                                .bytes = sizeof(CommsPart)});
        for (unsigned int one = 0u; one < s_comms.listeners_capacity; one += 1u)
        {
            CommsListener listener = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_comms.tables,
                                    .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(listener)),
                                    .dst = &listener,
                                    .bytes = sizeof(listener)});
            if (listener.reserved && (listener.part == at))
            {
                listener.reserved = 0;
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = s_comms.tables,
                    .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(CommsListener)),
                    .src = &listener,
                    .bytes = sizeof(CommsListener)});
            }
        }
        (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
    }
}

// One call of comms_leave as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsProcessCfg *args;
} CliCommsJobCommsLeave;

// the job of comms_leave, run by the thread that holds the claim of the comms
static void cli_comms_leave_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliCommsJobCommsLeave *const call = (const CliCommsJobCommsLeave *)context;
    cli_comms_leave_run(call->args);
}

void comms_leave(const CommsProcessCfg *args)
{
    CliCommsJobCommsLeave call = {args};
    comms_run(cli_comms_leave_job, &call);
}

static int cli_comms_process_get_run(const CommsKeyProcessCfg *args)
{
    unsigned int *process = args->process_pointer;
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key);
    CommsPart part = {0};
    if (at < COMMS_PARTS)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
    }
    const int has = (at < COMMS_PARTS) && part.has_process;
    *process = has ? part.process : 0u;
    return has;
}

// One call of comms_process_get as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsKeyProcessCfg *args;
    int result;
} CliCommsJobCommsProcessGet;

// the job of comms_process_get, run by the thread that holds the claim of the comms
static void cli_comms_process_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsProcessGet *const call = (CliCommsJobCommsProcessGet *)context;
    call->result = cli_comms_process_get_run(call->args);
}

int comms_process_get(const CommsKeyProcessCfg *args)
{
    CliCommsJobCommsProcessGet call = {args, 0};
    comms_run(cli_comms_process_get_job, &call);
    return call.result;
}

static int cli_comms_name_get_run(const CommsKeyCfg *args)
{
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key);
    if (at < COMMS_PARTS)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        memor.cpy(&(MemoriaCfg){.dst = args->name_out,
                                .src = part.name,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = part.name, .cap = POOL_BYTES}) + 1u});
    }
    return at < COMMS_PARTS;
}

// One call of comms_name_get as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsKeyCfg *args;
    int result;
} CliCommsJobCommsNameGet;

// the job of comms_name_get, run by the thread that holds the claim of the comms
static void cli_comms_name_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsNameGet *const call = (CliCommsJobCommsNameGet *)context;
    call->result = cli_comms_name_get_run(call->args);
}

int comms_name_get(const CommsKeyCfg *args)
{
    CliCommsJobCommsNameGet call = {args, 0};
    comms_run(cli_comms_name_get_job, &call);
    return call.result;
}

// whether `channel` fits a channel's room. A channel comes off the wire from any part that joined, and every record of
// the comms holds a channel in a name's room
EMBED_INLINE int comms_channel_fits(const char *channel)
{
    return cellul.len(&(CatenaFinitaCfg){.src = channel, .cap = NAME_MAX_LEN}) < NAME_MAX_LEN;
}

static int cli_comms_listen_run(const CommsChannelCfg *args)
{
    unsigned int *listener = args->listener;
    if (!comms_channel_fits(args->channel))
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.channel-too-long"));
        return 0;
    }
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key);
    if (at == COMMS_PARTS)
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.no-part-key"));
        return 0;
    }
    CommsPart part = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                            .dst = &part,
                            .bytes = sizeof(part)});
    if (!EMBED_CALL(comms_granted, CommsCtx, .part = &part, .from = 0u, .granted_count = part.listens,
                    .channel = args->channel))
    {
        command_line_message_put(&(MessageCfg){.id = "comms.cannot-listen",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name", "channel"},
                                               .values = (const char *const[]){part.name, args->channel},
                                               .count = 2u});
        return 0;
    }
    comms_tables_init();
    unsigned int vacant = s_comms.listeners_capacity;
    for (unsigned int one = 0u; (one < s_comms.listeners_capacity) && (vacant == s_comms.listeners_capacity); one += 1u)
    {
        CommsListener listener_3 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(listener_3)),
                                .dst = &listener_3,
                                .bytes = sizeof(listener_3)});

        vacant = listener_3.reserved ? vacant : one;
    }
    if (vacant < s_comms.listeners_capacity)
    {
        CommsListener place = {1, at, "", args->queued, args->recv, args->context};
        memor.cpy(&(MemoriaCfg){.dst = place.pattern,
                                .src = args->channel,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->channel, .cap = POOL_BYTES}) + 1u});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_LISTENERS_AT + ((unsigned long long)vacant * sizeof(CommsListener)),
                                .src = &place,
                                .bytes = sizeof(CommsListener)});
        *listener = vacant;
        (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
        return 1;
    }
    mmgr_line_put(args->err_msg, command_line_message("comms.comms-layer-maximum-number-2"));
    return 0;
}

// One call of comms_listen as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsChannelCfg *args;
    int result;
} CliCommsJobCommsListen;

// the job of comms_listen, run by the thread that holds the claim of the comms
static void cli_comms_listen_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsListen *const call = (CliCommsJobCommsListen *)context;
    call->result = cli_comms_listen_run(call->args);
}

int comms_listen(const CommsChannelCfg *args)
{
    CliCommsJobCommsListen call = {args, 0};
    comms_run(cli_comms_listen_job, &call);
    return call.result;
}

static void cli_comms_unlisten_run(const CommsListenerCfg *args)
{
    if (args->listener_value < s_comms.listeners_capacity)
    {
        CommsListener listener = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_comms.tables,
            .offset = COMMS_LISTENERS_AT + ((unsigned long long)args->listener_value * sizeof(listener)),
            .dst = &listener,
            .bytes = sizeof(listener)});
        listener.reserved = 0;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_comms.tables,
            .offset = COMMS_LISTENERS_AT + ((unsigned long long)args->listener_value * sizeof(CommsListener)),
            .src = &listener,
            .bytes = sizeof(CommsListener)});
        (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
    }
}

// One call of comms_unlisten as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsListenerCfg *args;
} CliCommsJobCommsUnlisten;

// the job of comms_unlisten, run by the thread that holds the claim of the comms
static void cli_comms_unlisten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliCommsJobCommsUnlisten *const call = (const CliCommsJobCommsUnlisten *)context;
    cli_comms_unlisten_run(call->args);
}

void comms_unlisten(const CommsListenerCfg *args)
{
    CliCommsJobCommsUnlisten call = {args};
    comms_run(cli_comms_unlisten_job, &call);
}

// the place of the traffic of `channel`, made where it has none, COMMS_CHANNELS where the channels stored are
// full. The caller runs in a job of the comms
EMBED_INLINE unsigned int comms_traffic_get(const CommsCtx *args)
{
    for (unsigned int at = 0u; at < s_comms.channels; at += 1u)
    {
        CommsTraffic traffic = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)at * sizeof(traffic)),
                                .dst = &traffic,
                                .bytes = sizeof(traffic)});
        if (cellul.eq(&(CatenaFinitaCfg){.src = traffic.name, .other = args->channel, .cap = POOL_BYTES}))
        {
            return at;
        }
    }
    comms_tables_init();
    if ((s_comms.tables == NULL) || (s_comms.channels >= s_comms.channels_capacity))
    {
        return COMMS_CHANNELS;
    }
    const unsigned int at = s_comms.channels;
    s_comms.channels += 1u;
    CommsStored *const stored = &s_comms.stored[at];
    (void)anularis.init(&(AnularisCfg){.ring = &stored->ring,
                                       .buf = (embed_u8 *)(void *)stored->last,
                                       .capacity = COMMS_STORED_BYTES,
                                       .segment_count = COMMS_STORED_RING,
                                       .segment_bytes = sizeof(CommsStoredMsg)});
    CommsTraffic made;
    memor.set(&(MemoriaCfg){.dst = &made, .val = 0, .bytes = sizeof(made)});
    memor.cpy(&(MemoriaCfg){.dst = made.name,
                            .src = args->channel,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->channel, .cap = POOL_BYTES}) + 1u});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_TRAFFIC_AT + ((unsigned long long)at * sizeof(CommsTraffic)),
                            .src = &made,
                            .bytes = sizeof(CommsTraffic)});
    return at;
}

// the channel's traffic at `traffic_at` counted, nothing where it is COMMS_CHANNELS: a send refused where
// `refused`, else a message of `size` bytes
EMBED_INLINE void comms_traffic_counted(const CommsCtx *args)
{
    if (args->traffic_at == COMMS_CHANNELS)
    {
        return;
    }
    CommsTraffic traffic = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_TRAFFIC_AT + ((unsigned long long)args->traffic_at * sizeof(traffic)),
                            .dst = &traffic,
                            .bytes = sizeof(traffic)});
    traffic.refused += args->refused ? 1ULL : 0ULL;
    traffic.messages += args->refused ? 0ULL : 1ULL;
    traffic.bytes += args->refused ? 0ULL : args->size;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_TRAFFIC_AT + ((unsigned long long)args->traffic_at * sizeof(traffic)),
                            .src = &traffic,
                            .bytes = sizeof(traffic)});
}

// a message stored among the traffic at `traffic_at`'s last. Past the max stored, it goes over the oldest. It goes in
// the oldest's cell where it fits, else in a larger cell, with the oldest's given back. The code does not store it
// where the pool refuses the cell
EMBED_INLINE void comms_store(const CommsCtx *args)
{
    const char *from = args->from_name;
    const char *body = args->body;
    unsigned long long size = args->size;
    // in place of a body past the bound, its size from the catalog as a JSON text
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea said_line = {said, sizeof(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "comms.body-bytes",
                                           .out = &said_line,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){size},
                                           .number_count = 1u});
    char sized[ERR_MSG_MAX_LEN];
    VerbaLinea sized_line = {sized, sizeof(sized), 0ULL};
    mmgr_line_ch(&sized_line, '"');
    // Explicit cast reads the text as its bytes, the same width and sign as the escape reads
    EMBED_CALL(json_tree_length_out.json_escaped_lossy, JsonTreeLengthOutCfg, .out = &sized_line,
               .text_bytes = (const unsigned char *)said, .length = mmgr_line_finish(&said_line));
    mmgr_line_ch(&sized_line, '"');
    const int whole = size < COMMS_STORED_BODY_MAX;
    const char *const stored = whole ? body : sized;
    const unsigned long long stored_size = whole ? size : sized_line.at;
    const unsigned long long from_size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES}) + 1u;
    const unsigned long long need = from_size + stored_size;
    CommsStored *const ring = &s_comms.stored[args->traffic_at];
    const int full = anularis.seg_inflight(&(AnularisCfg){.ring = &ring->ring}) == COMMS_STORED_MAX;
    CommsStoredMsg oldest = {0};
    if (full)
    {
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &ring->ring, .out_index = &front});
        oldest = ring->last[front];
    }
    const int fits = full && (need <= oldest.capacity);
    const CarcerMovableEntry *const cell =
        fits ? oldest.cell : g_platform_guard->movable_buf_alloc(need, g_comms_owner);
    if (cell == NULL)
    {
        return;
    }
    if (full)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &ring->ring});
    }
    if (full && !fits)
    {
        (void)g_platform_guard->movable_buf_release(oldest.cell, g_comms_owner);
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = from, .bytes = from_size});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = from_size, .src = stored, .bytes = stored_size});
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &ring->ring, .out_index = &segment});
    ring->last[segment] = (CommsStoredMsg){cell, from_size, stored_size, fits ? oldest.capacity : need};
    anularis.seg_publish(&(AnularisCfg){.ring = &ring->ring});
}

// One send as the comms run it: the call, and the listeners to call after the job with their contexts and how many.
// Then how many took the message, the name of the part that sends, and whether the send went
typedef struct
{
    const CommsChannelErrMsgCfg *args;
    CommsRecvFn recv_fns[COMMS_LISTENERS];
    void *calls_context[COMMS_LISTENERS];
    unsigned int calls;
    unsigned long long count;
    char name[NAME_MAX_LEN];
    int sent;
} CliCommsSending;

// The send of `context` counted and stored, and its listeners gathered, run as a job of the comms. The job calls each
// queued listener, which must neither wait nor send, and puts each other listener in the list for its caller
static void comms_send_job(void *context)
{
    // Explicit cast reads the context as the send
    CliCommsSending *const sending = (CliCommsSending *)context;
    const CommsChannelErrMsgCfg *const args = sending->args;
    if (!comms_channel_fits(args->channel))
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.channel-too-long"));
        return;
    }
    const unsigned int at = EMBED_CALL(comms_part_get, CommsCtx, .key = args->key);
    if (at == COMMS_PARTS)
    {
        mmgr_line_put(args->err_msg, command_line_message("comms.no-part-key"));
        return;
    }
    CommsPart part = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                            .dst = &part,
                            .bytes = sizeof(part)});
    memor.cpy(&(MemoriaCfg){.dst = sending->name,
                            .src = part.name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = part.name, .cap = POOL_BYTES}) + 1u});
    const int granted = EMBED_CALL(comms_granted, CommsCtx, .part = &part, .from = part.listens,
                                   .granted_count = part.send_grants, .channel = args->channel);
    const unsigned int traffic_at = EMBED_CALL(comms_traffic_get, CommsCtx, .channel = args->channel);
    if (!granted)
    {
        part.refused += 1ULL;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)(at) * sizeof(CommsPart)),
                                .src = &part,
                                .bytes = sizeof(CommsPart)});
        EMBED_CALL(comms_traffic_counted, CommsCtx, .traffic_at = traffic_at, .refused = 1);
        command_line_message_put(&(MessageCfg){.id = "comms.cannot-send",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name", "channel"},
                                               .values = (const char *const[]){sending->name, args->channel},
                                               .count = 2u});
        (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
        return;
    }
    part.sent_count += 1ULL;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)(at) * sizeof(CommsPart)),
                            .src = &part,
                            .bytes = sizeof(CommsPart)});
    if (traffic_at != COMMS_CHANNELS)
    {
        EMBED_CALL(comms_traffic_counted, CommsCtx, .traffic_at = traffic_at, .size = args->size);
        EMBED_CALL(comms_store, CommsCtx, .traffic_at = traffic_at, .from_name = sending->name, .body = args->body,
                   .size = args->size);
    }
    (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
    for (unsigned int one = 0u; one < s_comms.listeners_capacity; one += 1u)
    {
        CommsListener listener = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(listener)),
                                .dst = &listener,
                                .bytes = sizeof(listener)});
        if (!listener.reserved ||
            !EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = listener.pattern, .channel = args->channel))
        {
            continue;
        }
        if (!listener.queued)
        {
            sending->recv_fns[sending->calls] = listener.recv;
            sending->calls_context[sending->calls] = listener.context;
            sending->calls += 1u;
            sending->count += 1ULL;
        }
        else
        {
            const int got =
                EMBED_CALL(listener.recv, CommsRecvCfg, .context = listener.context, .channel = args->channel,
                           .from = sending->name, .body = args->body, .size = args->size);
            sending->count += (got > 0) ? 1ULL : 0ULL;
            // the code lets go of a listener whose reader no longer exists
            if (got == 0)
            {
                listener.reserved = 0;
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = s_comms.tables,
                    .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(CommsListener)),
                    .src = &listener,
                    .bytes = sizeof(CommsListener)});
            }
        }
    }
    sending->sent = 1;
}

int comms_send(const CommsChannelErrMsgCfg *args)
{
    unsigned long long *delivered = args->delivered;
    // the code calls the listeners once the job of the send ends, each its function and context, in this send's own
    // record. A called listener can send in turn
    CliCommsSending sending = {.args = args, .calls = 0u, .count = 0ULL, .sent = 0};
    comms_run(comms_send_job, &sending);
    if (!sending.sent)
    {
        return 0;
    }
    for (unsigned int one = 0u; one < sending.calls; one += 1u)
    {
        (void)EMBED_CALL(sending.recv_fns[one], CommsRecvCfg, .context = sending.calls_context[one],
                         .channel = args->channel, .from = sending.name, .body = args->body, .size = args->size);
    }
    *delivered = sending.count;
    return 1;
}

static void cli_comms_transfer_run(const CommsChannelBytesCfg *args)
{
    // no send went on a channel past its room, and so it moved no bytes
    if (!comms_channel_fits(args->channel))
    {
        return;
    }
    const unsigned int traffic_at = EMBED_CALL(comms_traffic_get, CommsCtx, .channel = args->channel);
    if (traffic_at != COMMS_CHANNELS)
    {
        CommsTraffic traffic = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)traffic_at * sizeof(traffic)),
                                .dst = &traffic,
                                .bytes = sizeof(traffic)});
        traffic.transferred += args->bytes;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)traffic_at * sizeof(CommsTraffic)),
                                .src = &traffic,
                                .bytes = sizeof(CommsTraffic)});
        (void)EMBED_ATOMIC_ADD_32(&s_comms.stamp, 1u);
    }
}

// One call of comms_transfer as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsChannelBytesCfg *args;
} CliCommsJobCommsTransfer;

// the job of comms_transfer, run by the thread that holds the claim of the comms
static void cli_comms_transfer_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliCommsJobCommsTransfer *const call = (const CliCommsJobCommsTransfer *)context;
    cli_comms_transfer_run(call->args);
}

void comms_transfer(const CommsChannelBytesCfg *args)
{
    CliCommsJobCommsTransfer call = {args};
    comms_run(cli_comms_transfer_job, &call);
}

// The catalog's Comms commands run by name. Each runs on the request that the shown view's cursor is
// in, where it takes one. Thus the window reaches all of them through one entry

// what a command chooses: the view it shows, or none
#define COMMAND_NO_VIEW 0xffffffffu

// A command of the Comms pane: its name, and the view of the pane it shows, COMMAND_NO_VIEW for none
typedef struct
{
    const char *name;
    unsigned int view;
} CommsCommand;

// The shown view: its key and its path, each a copy out of the views table in a buffer of the record's own. NULL where
// no view shows. Also its cursor's line
typedef struct
{
    const char *key;
    const char *path;
    unsigned long long line;
    char key_text[NAME_MAX_LEN];
    char path_text[PATH_MAX_LEN];
} CommsShown;

static const CommsCommand s_commands[] = {
    {"send-request", COMMS_VIEW_REQUESTS},
    {"copy-as-curl", COMMAND_NO_VIEW},
    {"private-environment", COMMAND_NO_VIEW},
    {"network", COMMS_VIEW_NETWORK},
    {"network-off", COMMAND_NO_VIEW},
    {"report-issue", COMMS_VIEW_REPORT},
    {"remote-rejoin", COMMAND_NO_VIEW},
    {"remote-copy-address", COMMAND_NO_VIEW},
    {"input", COMMAND_NO_VIEW},
    {"comms-channels", COMMS_VIEW_CHANNELS},
    {"comms-requests", COMMS_VIEW_REQUESTS},
    {"comms-refresh", COMMAND_NO_VIEW},
    {"switch-environment", COMMAND_NO_VIEW},
};

// The environment of the Requests view that the word `<number>` names, 0 for none and 1 for the first. A word that is
// not a number, or a number past the last environment, chooses nothing
EMBED_INLINE void command_environment(const CommsCommandCfg *args)
{
    if (args->count == 0u)
    {
        return;
    }
    const char *const word = args->words[0];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word, .at = 0ULL, .size = size, .end = &end);
    if ((size == 0ULL) || (end != size) || (number > (unsigned long long)(0xffffffffu - CLI_REQUESTS_CHOICE_ENV)))
    {
        return;
    }
    // the number is less than an unsigned int counts past the first environment's choice, and the pane refuses a
    // number past its last environment
    EMBED_CALL(cli_requests_pane.env, CliRequestsPaneCfg, .at = CLI_REQUESTS_CHOICE_ENV + (unsigned int)number);
}

// The input of the fonts that sends the macros of text entry. Its word turns on the input of that name, or `off` turns
// it off. A notice says the input that is on. With no word, the notice also names the inputs of the loaded fonts
EMBED_INLINE void command_input(const CommsCommandCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if ((args->count != 0u) &&
        !EMBED_CALL(plugins_font.input_choose, PluginsFontCfg, .name = args->words[0], .err_msg = &err_msg))
    {
        if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            notice_post(&(NoticesCfg){.text = why, .failed = 1});
        }
        return;
    }
    char on[FONT_PROGRAM_NAME];
    char names[ERR_MSG_MAX_LEN];
    VerbaLinea listed = {names, sizeof(names), 0ULL};
    EMBED_CALL(plugins_font.inputs, PluginsFontCfg, .err_msg = &listed, .name_out = on);
    (void)mmgr_line_finish(&listed);
    command_line_message_put(&(MessageCfg){.id = (args->count != 0u) ? "plugins-font.input-on" : "plugins-font.inputs",
                                           .out = &err_msg,
                                           .names = (const char *const[]){"name", "names"},
                                           .values = (const char *const[]){on, names},
                                           .count = 2u});
    if (mmgr_line_finish(&err_msg) != 0ULL)
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 0});
    }
}

typedef struct
{
    const char *path;
    VerbaLinea *out;
    CommsShown *displayed_out;
} CommsCommandCtx;

// the shown view's key, its path and its cursor's line into `displayed_out`. 1, or 0 where no view shows
EMBED_INLINE int command_displayed(const CommsCommandCtx *args)
{
    CommsShown *const displayed_out = args->displayed_out;
    const int displayed = editor_view_displayed();
    if (displayed < 0)
    {
        return 0;
    }
    // the view displayed is among the views: its key and path copied into the displayed record's own buffers
    const int named =
        editor_view_key(&(ViewAtCfg){.at = (unsigned int)displayed, .key_out = displayed_out->key_text}) &&
        view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = displayed_out->path_text});
    displayed_out->key = named ? displayed_out->key_text : NULL;
    displayed_out->path = named ? displayed_out->path_text : NULL;
    Position cursor = {0ULL, 0ULL};
    const int placed = (displayed_out->key != NULL) && EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg,
                                                                  .key = displayed_out->key, .cursor = &cursor);
    displayed_out->line = cursor.line;
    return placed && (displayed_out->path != NULL);
}

// the reader's private environment file beside the file at `path`, written into `out` as its path in the tree. The call
// makes it where none is. 1, or 0 where it could not
EMBED_INLINE int command_private(const CommsCommandCtx *args)
{
    char written[PATH_MAX_LEN + 8u];
    VerbaLinea quoted = {written, sizeof(written), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_requests_text_table.private_init, CliRequestsTextCfg, .root = command_line_root(),
                    .path = args->path, .out = &quoted, .err_msg = &err_msg) ||
        !mmgr_line_ok(&quoted))
    {
        return 0;
    }
    // the call writes the path as a JSON string, with its characters read through a tree of this call alone
    Json read = {0};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &read, .text = written,
                   .size = quoted.at, .err_msg = &err_msg, .owner = g_comms_owner);
    unsigned long long length = 0ULL;
    const char *const characters = (root != JSON_NONE)
                                       ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                    .json_read = &read, .node = root, .length_pointer = &length)
                                       : NULL;
    if (characters != NULL)
    {
        (void)mmgr_line_put_n(args->out, characters, length);
    }
    g_platform_guard->buf_release(read.node, g_comms_owner);
    return characters != NULL;
}

int comms_command_run(const CommsCommandCfg *args)
{
    unsigned int found = sizeof(s_commands) / sizeof(s_commands[0]);
    for (unsigned int at = 0u; at < sizeof(s_commands) / sizeof(s_commands[0]); at += 1u)
    {
        found =
            cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_commands[at].name, .cap = 32ULL}) ? at : found;
    }
    if (found == sizeof(s_commands) / sizeof(s_commands[0]))
    {
        return 0;
    }
    const CommsCommand *const command = &s_commands[found];
    const char *const root = command_line_root();
    // a view chosen, or the layer listed again, reads the layer at once
    if (command->view != COMMAND_NO_VIEW)
    {
        EMBED_CALL(comms_pane.choose, CommsPaneCfg, .view = command->view);
        (void)EMBED_CALL(comms_pane.step, CommsPaneCfg, .root = root, .displayed = 1, .force = 1);
        *args->displayed_out = 1;
    }
    CommsShown displayed = {NULL, NULL, 0ULL};
    const int on_view = EMBED_CALL(command_displayed, CommsCommandCtx, .displayed_out = &displayed);
    switch (found)
    {
    case 0u:
        if (on_view)
        {
            (void)EMBED_CALL(cli_requests_pane.send, CliRequestsPaneCfg, .root = root, .path = displayed.path,
                             .key = displayed.key, .line = displayed.line);
        }
        return 1;
    case 1u:
        if (on_view)
        {
            (void)EMBED_CALL(cli_requests_pane.curl, CliRequestsPaneCfg, .root = root, .path = displayed.path,
                             .key = displayed.key, .line = displayed.line, .out = args->clipboard);
        }
        return 1;
    case 2u:
        if (on_view)
        {
            (void)EMBED_CALL(command_private, CommsCommandCtx, .path = displayed.path, .out = args->open_out);
        }
        return 1;
    case 4u: {
        // on or off by its word, else turned from what it is
        const char *const first_word = (args->count != 0u) ? args->words[0] : "";
        const int on = cellul.eq(&(CatenaFinitaCfg){.src = first_word, .other = "on", .cap = 8ULL});
        const int off = cellul.eq(&(CatenaFinitaCfg){.src = first_word, .other = "off", .cap = 8ULL});
        EMBED_CALL(machine_net.disable, NetCfg, .off = on || (!off && !net_is_disable()));
        return 1;
    }
    case 8u:
        EMBED_CALL(command_input, CommsCommandCfg, .words = args->words, .count = args->count);
        return 1;
    case 11u:
        (void)EMBED_CALL(comms_pane.step, CommsPaneCfg, .root = root, .displayed = 1, .force = 1);
        *args->displayed_out = 1;
        return 1;
    case 12u:
        EMBED_CALL(command_environment, CommsCommandCfg, .words = args->words, .count = args->count);
        return 1;
    default:
        return 1;
    }
}

// What a grant names: whether it grants a channel, and whether one grant lies within another

int comms_grants(const CommsGrantCfg *args)
{
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->grant, .other = "*", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->grant, .other = args->channel, .cap = POOL_BYTES})))
    {
        return 1;
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->grant, .cap = POOL_BYTES});
    // a grant ending in a slash and a star names every channel under the name before it
    if ((length < 2u) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->grant + length - 2u, .other = "/*", .cap = POOL_BYTES})))
    {
        return 0;
    }
    const embed_word under = length - 2u;
    return EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->channel, .other_pointer = args->grant,
                      .size = under) &&
           (args->channel[under] == '/');
}

int comms_within(const CommsInnerCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->outer, .other = "*", .cap = POOL_BYTES}))
    {
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->inner, .other = "*", .cap = POOL_BYTES}))
    {
        return 0;
    }
    char inner_under[NAME_MAX_LEN];
    char outer_under[NAME_MAX_LEN];
    const embed_word inner_length = cellul.len(&(CatenaFinitaCfg){.src = args->inner, .cap = POOL_BYTES});
    const embed_word outer_length = cellul.len(&(CatenaFinitaCfg){.src = args->outer, .cap = POOL_BYTES});
    const int inner_all =
        (inner_length >= 2u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->inner + inner_length - 2u, .other = "/*", .cap = POOL_BYTES}));
    const int outer_all =
        (outer_length >= 2u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->outer + outer_length - 2u, .other = "/*", .cap = POOL_BYTES}));
    if (inner_all && !outer_all)
    {
        return 0;
    }
    if (!inner_all)
    {
        return EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = args->outer, .channel = args->inner);
    }
    VerbaLinea inner_line = {inner_under, sizeof(inner_under), 0ULL};
    mmgr_line_put_n(&inner_line, args->inner, inner_length - 2u);
    mmgr_line_finish(&inner_line);
    VerbaLinea outer_line = {outer_under, sizeof(outer_under), 0ULL};
    mmgr_line_put_n(&outer_line, args->outer, outer_length - 2u);
    mmgr_line_finish(&outer_line);
    return (cellul.eq(&(CatenaFinitaCfg){.src = inner_under, .other = outer_under, .cap = POOL_BYTES})) ||
           EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = args->outer, .channel = inner_under);
}

// The Comms pane as the window reads it. The Channels view lists every part, and every channel that
// carried or refused a message, each list by name. The CLI writes them as items into one cell. The cell holds the
// items, and the row that each item's row is at. It also holds the messages stored under each open channel, and every
// text that the rows read.
//
// The cell has the size of what the layer contains at the list. The call writes the texts once into a line that only
// counts them, then once into the cell. The call lists the layer again only where its change stamp moved since the last
// list. Thus a frame reads numbers already in place, and a row is a binary search over the rows that the items start
// at.

// no channel; the group rows, Parts and Channels; and the bytes a counting line takes its texts in at once
#define COMMS_NONE 0xffffffffu
#define COMMS_GROUPS 2u
#define COMMS_COUNTING 64u
// the bytes of one value in a row's message: a count with its word, or a list of grants or listeners
#define COMMS_SEGMENT ERR_MSG_MAX_LEN

// An item of the Channels view: its type, and the part's or the channel's place in the layer's tables. Also its name,
// status and detail as offsets into the text, with their bytes. Last, the first of its messages, how many are under it,
// and whether it refused a message
typedef struct
{
    unsigned int type;
    unsigned int index;
    unsigned long long name;
    unsigned long long name_length;
    unsigned long long status;
    unsigned long long status_length;
    unsigned long long detail;
    unsigned long long detail_length;
    unsigned int message_first;
    unsigned int messages;
    int refused;
} CommsItem;

// A message stored under a channel opened: its sender and its body as offsets into the text and their bytes
typedef struct
{
    unsigned long long from;
    unsigned long long from_length;
    unsigned long long body;
    unsigned long long body_length;
} CommsMessage;

// The Channels view: its one movable cell. In it are the places of the items, and of the row that each item's row is
// at, with one more than the items. Also the places of the messages and of the texts, each read out by copy. Then how
// many items and messages there are, and the summary's offset and bytes, with the summary in the pane's own bytes.
//
// Then a byte for each channel, 1 where it is open, and the channel last opened or closed with its row, -1 for none.
// Then the stamp that the layer had at its last list, and whether a list happened. Last, the millisecond of the last
// look at the layer, and the view on the screen
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long item_at;
    unsigned long long first_row_at;
    unsigned long long message_at;
    unsigned long long text_at;
    unsigned int items;
    unsigned int messages;
    unsigned long long summary;
    unsigned long long summary_length;
    char summary_text[ERR_MSG_MAX_LEN];
    unsigned char open[COMMS_CHANNELS];
    unsigned int current;
    int current_row;
    unsigned int stamp;
    int listed;
    unsigned long long read_ms;
    unsigned int view;
} CommsPane;

static CommsPane s_pane = {.current = COMMS_NONE, .current_row = -1};

typedef struct
{
    VerbaLinea *line;
    unsigned int *order;
    unsigned int parts;
    unsigned int channels;
    CommsItem *item;
    CommsMessage *message;
    unsigned int messages_max;
    unsigned int *messages_out;
    unsigned long long offset;
    unsigned long long count;
    const char *word;
    const char *words;
    const CommsPart *part;
    unsigned int grants_from;
    unsigned int grants_count;
    const char *channel;
    unsigned int at;
    unsigned int key;
    char *name_out;
} CommsViewCtx;

// a counting line's bytes taken and let go, its flushed count the bytes of every text written to it
static int comms_counted(void *context, const char *bytes, size_t size)
{
    (void)context;
    (void)bytes;
    (void)size;
    return 1;
}

// the place the next text of `line` starts at: the bytes it passed on and those it has
EMBED_INLINE unsigned long long comms_place(const CommsViewCtx *args)
{
    return args->line->flushed + args->line->at;
}

// `count` written in its message: the message `word` where the count is one, else the message `words`
EMBED_INLINE void comms_plural(const CommsViewCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = (args->count == 1ULL) ? args->word : args->words,
                                           .out = args->line,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){args->count},
                                           .number_count = 1u});
}

// `part`'s grants from `grants_from`, `grants_count` of them, written joined by a comma, the word nothing where there
// are none
EMBED_INLINE void comms_grants_put(const CommsViewCtx *args)
{
    if (args->grants_count == 0u)
    {
        mmgr_line_put(args->line, command_line_message("comms-view.nothing"));
        return;
    }
    for (unsigned int at = 0u; at < args->grants_count; at += 1u)
    {
        char grant[NAME_MAX_LEN];
        grant[0] = '\0';
        if ((args->part->grants != NULL) && ((args->grants_from + at) < args->part->listens + args->part->send_grants))
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->part->grants,
                                    .offset = (unsigned long long)(args->grants_from + at) * NAME_MAX_LEN,
                                    .dst = grant,
                                    .bytes = NAME_MAX_LEN});
        }
        mmgr_line_put(args->line, (at != 0u) ? ", " : "");
        mmgr_line_put(args->line, grant);
    }
}

// the parts that listen on `channel`, written once each, with a comma between them. The words no part where none does
EMBED_INLINE void comms_listeners_put(const CommsViewCtx *args)
{
    unsigned int written = 0u;
    for (unsigned int one = 0u; one < s_comms.listeners_capacity; one += 1u)
    {
        CommsListener listener = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(listener)),
                                .dst = &listener,
                                .bytes = sizeof(listener)});
        if (!listener.reserved || (listener.part >= s_comms.parts_capacity) ||
            !EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = listener.pattern, .channel = args->channel))
        {
            continue;
        }
        int before = 0;
        for (unsigned int earlier = 0u; (earlier < one) && !before; earlier += 1u)
        {
            CommsListener other = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_comms.tables,
                                    .offset = COMMS_LISTENERS_AT + ((unsigned long long)earlier * sizeof(other)),
                                    .dst = &other,
                                    .bytes = sizeof(other)});
            before = other.reserved && (other.part == listener.part) &&
                     EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = other.pattern, .channel = args->channel);
        }
        if (before)
        {
            continue;
        }
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)listener.part * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        mmgr_line_put(args->line, (written != 0u) ? ", " : "");
        mmgr_line_put(args->line, part.name);
        written += 1u;
    }
    if (written == 0u)
    {
        mmgr_line_put(args->line, command_line_message("comms-view.no-part"));
    }
}

// the name of the table place `at`, read into `name_out`: a part's where `key` is 1, else a channel's. Each name is in
// NAME_MAX_LEN bytes, cleared at its register. Thus two names compare whole
EMBED_INLINE void comms_name_of(const CommsViewCtx *args)
{
    if (args->key != 0u)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)args->at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        memor.cpy(&(MemoriaCfg){.dst = args->name_out, .src = part.name, .bytes = NAME_MAX_LEN});
    }
    else
    {
        CommsTraffic traffic = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)args->at * sizeof(traffic)),
                                .dst = &traffic,
                                .bytes = sizeof(traffic)});
        memor.cpy(&(MemoriaCfg){.dst = args->name_out, .src = traffic.name, .bytes = NAME_MAX_LEN});
    }
}

// the places from `at` to before `count` of the order put in order of their names, parts where `key` is 1, as each
// list is few
EMBED_INLINE void comms_order_sorted(const CommsViewCtx *args)
{
    // the order's places are fewer than the parts and the channels together
    const unsigned int end = (unsigned int)args->count;
    for (unsigned int next = args->at + 1u; next < end; next += 1u)
    {
        const unsigned int moving = args->order[next];
        char name[NAME_MAX_LEN];
        EMBED_CALL(comms_name_of, CommsViewCtx, .at = moving, .key = args->key, .name_out = name);
        unsigned int place = next;
        while (place > args->at)
        {
            char before[NAME_MAX_LEN];
            EMBED_CALL(comms_name_of, CommsViewCtx, .at = args->order[place - 1u], .key = args->key,
                       .name_out = before);
            if (memor.cmp(&(MemoriaCfg){.src = before, .other = name, .bytes = NAME_MAX_LEN}) <= 0)
            {
                break;
            }
            args->order[place] = args->order[place - 1u];
            place -= 1u;
        }
        args->order[place] = moving;
    }
}

// every text of the view written into `line`. Where `item` is not NULL, the call puts each item in place with its
// texts' places. It also puts in `message` the messages under the open channels, `messages_max` of them at max. It
// writes how many messages into `messages_out`, and sets the summary's place
EMBED_INLINE void comms_written(const CommsViewCtx *args)
{
    VerbaLinea *const line = args->line;
    const unsigned int items = COMMS_GROUPS + args->parts + args->channels;
    unsigned int messages = 0u;
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        const int parts_group = at == 0u;
        const int channels_group = at == (1u + args->parts);
        const int is_part = !parts_group && (at <= args->parts);
        CommsItem positioned = {0};
        positioned.type = (parts_group || channels_group) ? COMMS_ROW_GROUP
                          : is_part                       ? COMMS_ROW_PART
                                                          : COMMS_ROW_CHANNEL;
        positioned.index = (positioned.type == COMMS_ROW_GROUP) ? COMMS_NONE : args->order[is_part ? at - 1u : at - 2u];
        positioned.message_first = messages;
        positioned.name = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
        if (positioned.type == COMMS_ROW_GROUP)
        {
            mmgr_line_put(line, parts_group ? "Parts" : "Channels");
            positioned.name_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.name;
            positioned.status = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            mmgr_line_decimal(line, parts_group ? args->parts : args->channels, 1u);
            positioned.status_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.status;
            positioned.detail = positioned.status + positioned.status_length;
        }
        else if (positioned.type == COMMS_ROW_PART)
        {
            CommsPart part = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_comms.tables,
                                    .offset = COMMS_PARTS_AT + ((unsigned long long)positioned.index * sizeof(part)),
                                    .dst = &part,
                                    .bytes = sizeof(part)});
            mmgr_line_put(line, part.name);
            positioned.name_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.name;
            positioned.status = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            command_line_message_put(
                &(MessageCfg){.id = (part.refused != 0ULL) ? "comms-view.sent-refused" : "comms-view.sent",
                              .out = line,
                              .number_names = (const char *const[]){"sent", "refused"},
                              .numbers = (const unsigned long long[]){part.sent_count, part.refused},
                              .number_count = 2u});
            positioned.status_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.status;
            positioned.detail = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            char listens[COMMS_SEGMENT];
            char speaks[COMMS_SEGMENT];
            VerbaLinea listens_line = {listens, sizeof(listens), 0ULL};
            VerbaLinea speaks_line = {speaks, sizeof(speaks), 0ULL};
            EMBED_CALL(comms_grants_put, CommsViewCtx, .line = &listens_line, .part = &part, .grants_from = 0u,
                       .grants_count = part.listens);
            EMBED_CALL(comms_grants_put, CommsViewCtx, .line = &speaks_line, .part = &part, .grants_from = part.listens,
                       .grants_count = part.send_grants);
            (void)mmgr_line_finish(&listens_line);
            (void)mmgr_line_finish(&speaks_line);
            command_line_message_put(
                &(MessageCfg){.id = part.has_process ? "comms-view.process-grants" : "comms-view.orior-grants",
                              .out = line,
                              .names = (const char *const[]){"listens", "speaks"},
                              .values = (const char *const[]){listens, speaks},
                              .count = 2u,
                              .number_names = (const char *const[]){"process"},
                              .numbers = (const unsigned long long[]){(unsigned long long)part.process},
                              .number_count = 1u});
            positioned.detail_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.detail;
            positioned.refused = part.refused != 0ULL;
        }
        else
        {
            CommsTraffic traffic = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = s_comms.tables,
                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)positioned.index * sizeof(traffic)),
                .dst = &traffic,
                .bytes = sizeof(traffic)});
            mmgr_line_put(line, traffic.name);
            positioned.name_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.name;
            positioned.status = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            char messages_said[COMMS_SEGMENT];
            char bytes[COMMS_SEGMENT];
            char listeners[COMMS_SEGMENT];
            VerbaLinea messages_line = {messages_said, sizeof(messages_said), 0ULL};
            VerbaLinea bytes_line = {bytes, sizeof(bytes), 0ULL};
            VerbaLinea listeners_line = {listeners, sizeof(listeners), 0ULL};
            EMBED_CALL(comms_plural, CommsViewCtx, .line = &messages_line, .count = traffic.messages,
                       .word = "comms-view.message", .words = "comms-view.messages");
            EMBED_CALL(comms_plural, CommsViewCtx, .line = &bytes_line, .count = traffic.bytes,
                       .word = "comms-view.byte", .words = "comms-view.bytes");
            EMBED_CALL(comms_listeners_put, CommsViewCtx, .line = &listeners_line, .channel = traffic.name);
            (void)mmgr_line_finish(&messages_line);
            (void)mmgr_line_finish(&bytes_line);
            (void)mmgr_line_finish(&listeners_line);
            command_line_message_put(&(MessageCfg){.id = (traffic.refused != 0ULL) ? "comms-view.messages-refused"
                                                                                   : "comms-view.messages-sent",
                                                   .out = line,
                                                   .names = (const char *const[]){"messages"},
                                                   .values = (const char *const[]){messages_said},
                                                   .count = 1u,
                                                   .number_names = (const char *const[]){"refused"},
                                                   .numbers = (const unsigned long long[]){traffic.refused},
                                                   .number_count = 1u});
            positioned.status_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.status;
            positioned.detail = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            command_line_message_put(&(MessageCfg){
                .id = (traffic.transferred != 0ULL) ? "comms-view.bytes-transferred-heard" : "comms-view.bytes-heard",
                .out = line,
                .names = (const char *const[]){"bytes", "listeners"},
                .values = (const char *const[]){bytes, listeners},
                .count = 2u,
                .number_names = (const char *const[]){"transferred"},
                .numbers = (const unsigned long long[]){traffic.transferred},
                .number_count = 1u});
            positioned.detail_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.detail;
            positioned.refused = traffic.refused != 0ULL;
            // the messages stored under an open channel, the oldest first, no more than the size of the cell. The call
            // reads each out of its cell into a temporary cell
            CommsStored *const ring = &s_comms.stored[positioned.index];
            size_t front = 0u;
            (void)anularis.seg_front(&(AnularisCfg){.ring = &ring->ring, .out_index = &front});
            // the messages stored are at max COMMS_STORED_MAX, inside an unsigned int
            const unsigned int stored = s_pane.open[positioned.index]
                                            ? (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &ring->ring})
                                            : 0u;
            for (unsigned int one = 0u; one < stored; one += 1u)
            {
                if ((args->item != NULL) && (messages >= args->messages_max))
                {
                    break;
                }
                const CommsStoredMsg *const stored_msg = &ring->last[MMGR_RING_WRAP(front + one, COMMS_STORED_RING)];
                const unsigned long long stored_bytes = stored_msg->from_size + stored_msg->size;
                char *const text =
                    (stored_bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(stored_bytes, g_comms_owner) : NULL;
                unsigned long long read = 0ULL;
                if ((text != NULL) && (stored_msg->cell != NULL))
                {
                    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                        .cell = stored_msg->cell, .offset = 0ULL, .dst = text, .bytes = stored_bytes});
                    read = stored_bytes;
                }
                CommsMessage written = {0};
                written.from = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
                if (read >= stored_msg->from_size)
                {
                    mmgr_line_put_n(line, text, stored_msg->from_size - 1ULL);
                }
                written.from_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - written.from;
                written.body = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
                if (read == stored_bytes)
                {
                    (void)mmgr_line_put_n(line, text + stored_msg->from_size, stored_msg->size);
                }
                g_platform_guard->buf_release(text, g_comms_owner);
                written.body_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - written.body;
                if (args->message != NULL)
                {
                    args->message[messages] = written;
                }
                messages += 1u;
                positioned.messages += 1u;
            }
        }
        if (args->item != NULL)
        {
            args->item[at] = positioned;
        }
    }
    *args->messages_out = messages;
    s_pane.summary = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
    EMBED_CALL(comms_plural, CommsViewCtx, .line = line, .count = args->parts, .word = "comms-view.part",
               .words = "comms-view.parts");
    mmgr_line_put(line, ", ");
    EMBED_CALL(comms_plural, CommsViewCtx, .line = line, .count = args->channels, .word = "comms-view.channel",
               .words = "comms-view.channels");
    s_pane.summary_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - s_pane.summary;
}

// the layer listed again into a cell with its size, and the old cell released. Where the cells cannot meet the list,
// the view stays as it was
EMBED_INLINE void comms_listed(const CommsViewCtx *args)
{
    (void)args;
    const unsigned int stamp = EMBED_ATOMIC_LOAD(&s_comms.stamp);
    unsigned int parts = 0u;
    for (unsigned int at = 0u; (s_comms.tables != NULL) && (at < s_comms.parts_capacity); at += 1u)
    {
        CommsPart part_1 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part_1)),
                                .dst = &part_1,
                                .bytes = sizeof(part_1)});

        parts += part_1.reserved ? 1u : 0u;
    }
    const unsigned int channels = (s_comms.tables != NULL) ? s_comms.channels : 0u;
    // the parts' places then the channels', each put in order of their names, for this listing alone
    unsigned int *const order =
        g_platform_guard->temporary_buf_alloc((parts + channels + 1ULL) * sizeof(unsigned int), g_comms_owner);
    if (order == NULL)
    {
        return;
    }
    unsigned int put = 0u;
    for (unsigned int at = 0u; (s_comms.tables != NULL) && (at < s_comms.parts_capacity) && (put < parts); at += 1u)
    {
        CommsPart part_2 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part_2)),
                                .dst = &part_2,
                                .bytes = sizeof(part_2)});

        if (part_2.reserved)
        {
            order[put] = at;
            put += 1u;
        }
    }
    parts = put;
    for (unsigned int at = 0u; at < channels; at += 1u)
    {
        order[parts + at] = at;
    }
    EMBED_CALL(comms_order_sorted, CommsViewCtx, .order = order, .at = 0u, .count = parts, .key = 1u);
    EMBED_CALL(comms_order_sorted, CommsViewCtx, .order = order, .at = parts, .count = parts + channels, .key = 0u);
    // the texts counted, then the cell taken for the items, their rows, the messages and the texts, and positioned
    char counting_bytes[COMMS_COUNTING];
    VerbaLinea counting = {counting_bytes, sizeof(counting_bytes), 0ULL, comms_counted, NULL, 0ULL};
    unsigned int messages = 0u;
    EMBED_CALL(comms_written, CommsViewCtx, .line = &counting, .order = order, .parts = parts, .channels = channels,
               .messages_out = &messages);
    const unsigned long long text_bytes = counting.flushed + counting.at;
    const unsigned int items = COMMS_GROUPS + parts + channels;
    const unsigned long long item_bytes = (unsigned long long)items * sizeof(CommsItem);
    const unsigned long long row_bytes = (((items + 1ULL) * sizeof(unsigned int)) + 7ULL) & ~7ULL;
    const unsigned long long message_bytes = (unsigned long long)messages * sizeof(CommsMessage);
    // the whole positioned in a cell of this call, then written once into a movable cell of its size
    const unsigned long long bytes = item_bytes + row_bytes + message_bytes + text_bytes + 1ULL;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_comms_owner);
    const CarcerMovableEntry *const stored =
        (cell != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_comms_owner) : NULL;
    if (stored == NULL)
    {
        g_platform_guard->buf_release(cell, g_comms_owner);
        g_platform_guard->buf_release(order, g_comms_owner);
        return;
    }
    CommsItem *const item = (CommsItem *)(void *)cell;
    unsigned int *const first_row = (unsigned int *)(void *)(cell + item_bytes);
    CommsMessage *const message = (CommsMessage *)(void *)(cell + item_bytes + row_bytes);
    char *const text = (char *)(cell + item_bytes + row_bytes + message_bytes);
    VerbaLinea text_line = {text, text_bytes + 1ULL, 0ULL};
    unsigned int positioned_messages = 0u;
    EMBED_CALL(comms_written, CommsViewCtx, .line = &text_line, .order = order, .parts = parts, .channels = channels,
               .item = item, .message = message, .messages_max = messages, .messages_out = &positioned_messages);
    (void)mmgr_line_finish(&text_line);
    g_platform_guard->buf_release(order, g_comms_owner);
    first_row[0] = 0u;
    s_pane.current_row = -1;
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        first_row[at + 1u] = first_row[at] + 1u + item[at].messages;
        // the rows are fewer than an int counts
        s_pane.current_row = ((item[at].type == COMMS_ROW_CHANNEL) && (item[at].index == s_pane.current))
                                 ? (int)first_row[at]
                                 : s_pane.current_row;
    }
    // the summary, cut to the pane's bytes, read off the positioned text
    const unsigned long long summary_length = (s_pane.summary_length < sizeof(s_pane.summary_text))
                                                  ? s_pane.summary_length
                                                  : (sizeof(s_pane.summary_text) - 1ULL);
    if (summary_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = s_pane.summary_text, .src = text + s_pane.summary, .bytes = (embed_word)summary_length});
    }
    s_pane.summary_text[summary_length] = '\0';
    s_pane.summary_length = summary_length;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .src = cell, .bytes = bytes});
    g_platform_guard->buf_release(cell, g_comms_owner);
    if (s_pane.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pane.cell, g_comms_owner);
    }
    s_pane.cell = stored;
    s_pane.item_at = 0ULL;
    s_pane.first_row_at = item_bytes;
    s_pane.message_at = item_bytes + row_bytes;
    s_pane.text_at = item_bytes + row_bytes + message_bytes;
    s_pane.items = items;
    s_pane.messages = positioned_messages;
    s_pane.stamp = stamp;
    s_pane.listed = 1;
}

// `count` bytes of the text at `offset` copied into `name_out`, a buffer of COMMS_ROW_TEXT bytes, with an end, cut to
// the buffer: the bytes copied
EMBED_INLINE unsigned long long comms_text_read(const CommsViewCtx *args)
{
    const unsigned long long copied =
        (args->count < COMMS_ROW_TEXT) ? args->count : (unsigned long long)(COMMS_ROW_TEXT - 1u);
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_pane.cell, .offset = s_pane.text_at + args->offset, .dst = args->name_out, .bytes = copied});
    }
    args->name_out[copied] = '\0';
    return copied;
}

// the item a row is under: the last whose first row is at max `at`, among `key` items
EMBED_INLINE unsigned int comms_item_under(const CommsViewCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->key;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        unsigned int first_row = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_pane.cell,
                                .offset = s_pane.first_row_at + ((unsigned long long)(middle) * sizeof(first_row)),
                                .dst = &first_row,
                                .bytes = sizeof(first_row)});
        if (first_row <= args->at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

void comms_pane_begin(const CommsPaneCfg *args)
{
    EMBED_CALL(cli_requests_pane.begin, CliRequestsPaneCfg, .woken = args->woken);
}

static int cli_comms_pane_step_run(const CommsPaneCfg *args)
{
    int listed = 0;
    if (args->displayed && (s_pane.view == COMMS_VIEW_CHANNELS))
    {
        const unsigned int stamp = EMBED_ATOMIC_LOAD(&s_comms.stamp);
        if (args->force || !s_pane.listed || (stamp != s_pane.stamp))
        {
            EMBED_CALL(comms_listed, CommsViewCtx, .at = 0u);
            listed = 1;
        }
        s_pane.read_ms = (args->now_ms != 0ULL) ? args->now_ms : clock_milliseconds();
    }
    const int stepped =
        EMBED_CALL(cli_requests_pane.step, CliRequestsPaneCfg, .root = args->root, .now_ms = args->now_ms,
                   .displayed = args->displayed && (s_pane.view == COMMS_VIEW_REQUESTS));
    return listed || stepped;
}

// One call of comms_pane_step as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsPaneCfg *args;
    int result;
} CliCommsJobCommsPaneStep;

// the job of comms_pane_step, run by the thread that holds the claim of the comms
static void cli_comms_pane_step_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsPaneStep *const call = (CliCommsJobCommsPaneStep *)context;
    call->result = cli_comms_pane_step_run(call->args);
}

int comms_pane_step(const CommsPaneCfg *args)
{
    CliCommsJobCommsPaneStep call = {args, 0};
    comms_run(cli_comms_pane_step_job, &call);
    return call.result;
}

static unsigned long long cli_comms_pane_deadline_ms_run(const CommsPaneCfg *args)
{
    return (args->displayed && (s_pane.view == COMMS_VIEW_CHANNELS)) ? s_pane.read_ms + COMMS_REFRESH_MS : 0ULL;
}

// One comms_pane_deadline_ms as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommsPaneCfg *args;
    unsigned long long out;
} CliCommsPaneDeadlineMsJob;

static void cli_comms_pane_deadline_ms_job(void *context)
{
    CliCommsPaneDeadlineMsJob *const job = context;
    job->out = cli_comms_pane_deadline_ms_run(job->args);
}

unsigned long long comms_pane_deadline_ms(const CommsPaneCfg *args)
{
    CliCommsPaneDeadlineMsJob job = {args, 0};
    comms_run(cli_comms_pane_deadline_ms_job, &job);
    return job.out;
}

static unsigned int cli_comms_pane_rows_run(const CommsPaneCfg *args)
{
    (void)args;
    unsigned int first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(s_pane.items) * sizeof(first_row)),
                            .dst = &first_row,
                            .bytes = sizeof(first_row)});
    return first_row;
}

// One comms_pane_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommsPaneCfg *args;
    unsigned int out;
} CliCommsPaneRowsJob;

static void cli_comms_pane_rows_job(void *context)
{
    CliCommsPaneRowsJob *const job = context;
    job->out = cli_comms_pane_rows_run(job->args);
}

unsigned int comms_pane_rows(const CommsPaneCfg *args)
{
    CliCommsPaneRowsJob job = {args, 0};
    comms_run(cli_comms_pane_rows_job, &job);
    return job.out;
}

static int cli_comms_pane_row_run(const CommsPaneCfg *args)
{
    unsigned int first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(s_pane.items) * sizeof(first_row)),
                            .dst = &first_row,
                            .bytes = sizeof(first_row)});
    if ((s_pane.cell == NULL) || (args->at >= first_row))
    {
        return 0;
    }
    const unsigned int place = EMBED_CALL(comms_item_under, CommsViewCtx, .at = args->at, .key = s_pane.items);
    CommsItem item;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.item_at + ((unsigned long long)(place) * sizeof(CommsItem)),
                            .dst = &item,
                            .bytes = sizeof(CommsItem)});
    unsigned int item_first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(place) * sizeof(item_first_row)),
                            .dst = &item_first_row,
                            .bytes = sizeof(item_first_row)});
    const unsigned int inner = args->at - item_first_row;
    CommsRow *const row = args->row;
    *row = (CommsRow){0};
    row->name = row->name_copied;
    row->status = row->status_copied;
    row->detail = row->detail_copied;
    if (inner != 0u)
    {
        CommsMessage message;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_pane.cell,
            .offset =
                s_pane.message_at + ((unsigned long long)(item.message_first + inner - 1u) * sizeof(CommsMessage)),
            .dst = &message,
            .bytes = sizeof(CommsMessage)});
        row->type = COMMS_ROW_MESSAGE;
        row->name_length = EMBED_CALL(comms_text_read, CommsViewCtx, .offset = message.from,
                                      .count = message.from_length, .name_out = row->name_copied);
        row->status_length = EMBED_CALL(comms_text_read, CommsViewCtx, .offset = message.body,
                                        .count = message.body_length, .name_out = row->status_copied);
        return 1;
    }
    row->type = item.type;
    row->name_length = EMBED_CALL(comms_text_read, CommsViewCtx, .offset = item.name, .count = item.name_length,
                                  .name_out = row->name_copied);
    row->status_length = EMBED_CALL(comms_text_read, CommsViewCtx, .offset = item.status, .count = item.status_length,
                                    .name_out = row->status_copied);
    row->detail_length = EMBED_CALL(comms_text_read, CommsViewCtx, .offset = item.detail, .count = item.detail_length,
                                    .name_out = row->detail_copied);
    row->refused = item.refused;
    row->open = (item.type == COMMS_ROW_CHANNEL) && s_pane.open[item.index];
    row->current = (item.type == COMMS_ROW_CHANNEL) && (item.index == s_pane.current);
    return 1;
}

// One comms_pane_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommsPaneCfg *args;
    int out;
} CliCommsPaneRowJob;

static void cli_comms_pane_row_job(void *context)
{
    CliCommsPaneRowJob *const job = context;
    job->out = cli_comms_pane_row_run(job->args);
}

int comms_pane_row(const CommsPaneCfg *args)
{
    CliCommsPaneRowJob job = {args, 0};
    comms_run(cli_comms_pane_row_job, &job);
    return job.out;
}

static void cli_comms_pane_toggle_run(const CommsPaneCfg *args)
{
    unsigned int first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(s_pane.items) * sizeof(first_row)),
                            .dst = &first_row,
                            .bytes = sizeof(first_row)});
    if ((s_pane.cell == NULL) || (args->at >= first_row))
    {
        return;
    }
    const unsigned int place = EMBED_CALL(comms_item_under, CommsViewCtx, .at = args->at, .key = s_pane.items);
    CommsItem item;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.item_at + ((unsigned long long)(place) * sizeof(CommsItem)),
                            .dst = &item,
                            .bytes = sizeof(CommsItem)});
    unsigned int item_first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(place) * sizeof(item_first_row)),
                            .dst = &item_first_row,
                            .bytes = sizeof(item_first_row)});
    if ((item.type != COMMS_ROW_CHANNEL) || (args->at != item_first_row))
    {
        return;
    }
    s_pane.open[item.index] ^= 1u;
    s_pane.current = item.index;
    EMBED_CALL(comms_listed, CommsViewCtx, .at = 0u);
}

// One call of comms_pane_toggle as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CommsPaneCfg *args;
} CliCommsJobCommsPaneToggle;

// the job of comms_pane_toggle, run by the thread that holds the claim of the comms
static void cli_comms_pane_toggle_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliCommsJobCommsPaneToggle *const call = (const CliCommsJobCommsPaneToggle *)context;
    cli_comms_pane_toggle_run(call->args);
}

void comms_pane_toggle(const CommsPaneCfg *args)
{
    CliCommsJobCommsPaneToggle call = {args};
    comms_run(cli_comms_pane_toggle_job, &call);
}

static int cli_comms_pane_current_run(const CommsPaneCfg *args)
{
    (void)args;
    return (s_pane.cell != NULL) ? s_pane.current_row : -1;
}

// One comms_pane_current as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommsPaneCfg *args;
    int out;
} CliCommsPaneCurrentJob;

static void cli_comms_pane_current_job(void *context)
{
    CliCommsPaneCurrentJob *const job = context;
    job->out = cli_comms_pane_current_run(job->args);
}

int comms_pane_current(const CommsPaneCfg *args)
{
    CliCommsPaneCurrentJob job = {args, 0};
    comms_run(cli_comms_pane_current_job, &job);
    return job.out;
}

static unsigned int cli_comms_pane_view_run(const CommsPaneCfg *args)
{
    (void)args;
    return s_pane.view;
}

// One comms_pane_view as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommsPaneCfg *args;
    unsigned int out;
} CliCommsPaneViewJob;

static void cli_comms_pane_view_job(void *context)
{
    CliCommsPaneViewJob *const job = context;
    job->out = cli_comms_pane_view_run(job->args);
}

unsigned int comms_pane_view(const CommsPaneCfg *args)
{
    CliCommsPaneViewJob job = {args, 0};
    comms_run(cli_comms_pane_view_job, &job);
    return job.out;
}

static void cli_comms_pane_choose_run(const CommsPaneCfg *args)
{
    if (args->view < COMMS_VIEWS)
    {
        s_pane.view = args->view;
    }
}

// One comms_pane_choose as a job: what the caller asks
typedef struct
{
    const CommsPaneCfg *args;
} CliCommsPaneChooseJob;

static void cli_comms_pane_choose_job(void *context)
{
    const CliCommsPaneChooseJob *const job = context;
    cli_comms_pane_choose_run(job->args);
}

void comms_pane_choose(const CommsPaneCfg *args)
{
    CliCommsPaneChooseJob job = {args};
    comms_run(cli_comms_pane_choose_job, &job);
}

static void cli_comms_pane_end_run(void)
{
    if (s_pane.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pane.cell, g_comms_owner);
    }
    s_pane = (CommsPane){.current = COMMS_NONE, .current_row = -1};
}

// comms_pane_end as a job, with no context
static void cli_comms_pane_end_job(void *context)
{
    (void)context;
    cli_comms_pane_end_run();
}

void comms_pane_end(void)
{
    comms_run(cli_comms_pane_end_job, NULL);
}

static const char *cli_comms_pane_summary_run(const CommsPaneCfg *args)
{
    *args->length_out = (s_pane.cell != NULL) ? s_pane.summary_length : 0ULL;
    return (s_pane.cell != NULL) ? s_pane.summary_text : "";
}

// One comms_pane_summary as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CommsPaneCfg *args;
    const char *out;
} CliCommsPaneSummaryJob;

static void cli_comms_pane_summary_job(void *context)
{
    CliCommsPaneSummaryJob *const job = context;
    job->out = cli_comms_pane_summary_run(job->args);
}

const char *comms_pane_summary(const CommsPaneCfg *args)
{
    CliCommsPaneSummaryJob job = {args, NULL};
    comms_run(cli_comms_pane_summary_job, &job);
    return job.out;
}

const char *comms_pane_label(const CommsPaneCfg *args)
{
    static const char *const s_labels[COMMS_READ] = {"comms.channels", "comms.requests", "comms.network",
                                                     "comms.report", "comms.refresh"};
    const unsigned int place = args->at - COMMS_CHOOSE;
    const char *const label =
        ((args->at >= COMMS_CHOOSE) && (place < COMMS_READ)) ? command_line_message(s_labels[place]) : "";
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 256ULL});
    return label;
}

// The interface's container side. That is the processes that join, each in a place of its own. Each
// has a thread that reads what it asks and a thread that sends it what it gets. The messages on its channels go in a
// queue between them. A body past the capacity of a queued message goes in a region of the transfer layer

// the channel `channel` listened on for the joined process: 1, or 0 with why given (cli_comms.c)
static int comms_ipc_listen_request(const IpcServeChannelCfg *args);
// a refusal answered, `size` bytes of why: 1, or 0 where its end is broken (cli_comms.c)
static int comms_ipc_reject(const IpcServeErrorCfg *args);
// an answer of `size` bytes passed to the writer of its end: 1, or 0 where its end is broken (cli_comms.c)
static int comms_ipc_answer(const IpcServeCfg *args);

// what a joined process requests, a frame at a time, answered until its end breaks (cli_comms.c)
static void comms_ipc_requests_serve(const IpcServeCfg *args);

typedef struct
{
    int (*ipc_listen_request)(const IpcServeChannelCfg *args);
} IpcServeChannelNs;
EMBED_TABLE_LAYOUT(IpcServeChannelNs, ipc_listen_request);
EMBED_TABLE_STORAGE IpcServeChannelNs ipc_serve_channel EMBED_UNUSED = {
    .ipc_listen_request = comms_ipc_listen_request,
};

typedef struct
{
    int (*ipc_reject)(const IpcServeErrorCfg *args);
} IpcServeErrorNs;
EMBED_TABLE_LAYOUT(IpcServeErrorNs, ipc_reject);
EMBED_TABLE_STORAGE IpcServeErrorNs ipc_serve_error EMBED_UNUSED = {
    .ipc_reject = comms_ipc_reject,
};

typedef struct
{
    int (*ipc_answer)(const IpcServeCfg *args);
    void (*ipc_requests_serve)(const IpcServeCfg *args);
} IpcServeNs;
EMBED_TABLE_LAYOUT(IpcServeNs, ipc_answer, ipc_requests_serve);
EMBED_TABLE_STORAGE IpcServeNs ipc_serve EMBED_UNUSED = {
    .ipc_answer = comms_ipc_answer,
    .ipc_requests_serve = comms_ipc_requests_serve,
};

// the interface's container side, and the cells its places and the processes it lists occupy
static IpcServed s_ipc_served = {0};

// The stamp of each place's grant, which the holder of the place alone reads and writes. Then the places as a ticket
// ring of embedded_types, one place for each joined process, behind its turnstiles, and the next ticket
static embed_word s_stamps[IPC_JOINED];
EMBED_STATIC_ASSERT((IPC_JOINED & (IPC_JOINED - 1u)) == 0u, "IPC_JOINED must be a power of two");
static EmbedTicketRingSlot s_place_slots[IPC_JOINED];
static EmbedTicketRing s_place_ring = {.mask = IPC_JOINED - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;

// the listener that the interface joins through
static IpcListener s_listener;

typedef struct
{
    IpcJoined *joined;
    const char *bytes;
    unsigned long long size;
    const char *why;
    IpcEntry *entry;
    const char *key;
    const char *name;
} InterfaceServeCtx;
// an answer passed to the writer of the process's end, once the one before it went: 1, or 0 where its end is broken
EMBED_INLINE int serve_answer(const InterfaceServeCtx *args)
{
    IpcJoined *const joined = args->joined;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &joined->queue_wake);
        if (EMBED_ATOMIC_LOAD(&joined->sending) == 0u)
        {
            return 0;
        }
        if (EMBED_ATOMIC_LOAD(&joined->answer_waits) == 0u)
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &joined->queue_wake, .seen = seen);
    }
    const unsigned long long size = (args->size < IPC_SERVE_ANSWER) ? args->size : IPC_SERVE_ANSWER;
    memor.cpy(&(MemoriaCfg){.dst = joined->answer, .src = args->bytes, .bytes = (embed_word)size});
    joined->answer_size = size;
    EMBED_ATOMIC_STORE(&joined->answer_waits, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
    return 1;
}

// a refusal answered, with the reason given
EMBED_INLINE int serve_reject(const InterfaceServeCtx *args)
{
    char answer[ERR_MSG_MAX_LEN + 8u];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    mmgr_line_ch(&out, IPC_TYPE_REFUSED);
    mmgr_line_put_n(&out, args->why, args->size);
    return EMBED_CALL(serve_answer, InterfaceServeCtx, .joined = args->joined, .bytes = out.out, .size = out.at);
}

// A message on a channel that the process listens on, which any thread puts in its queue. The code takes a ticket and
// gets its position before it writes and pushes the entry. Returns 1, 0 where the process no longer exists, or -1
// where every position is in flight
static int serve_recv(const CommsRecvCfg *args)
{
    unsigned long long size = args->size;
    IpcJoined *const joined = (IpcJoined *)args->context;
    if (EMBED_ATOMIC_LOAD(&joined->read_state) == 0u)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    Region region;
    const int has_region = (size > IPC_ENTRY_BODY);
    if (has_region && !EMBED_CALL(transfer_region_bytes.region_with, TransferRegionBytesCfg, .region = &region,
                                  .bytes = args->body, .size = size, .err_msg = &err_msg))
    {
        return -1;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&joined->claimed, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    IpcEntry *const entry = &joined->entries[ticket & (IPC_ENTRIES - 1u)];
    // Explicit cast carries the entry's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)entry;
    embed_word seen = 0u;
    // the queue grants the position once it sends and releases the entry a lap before it. This thread sleeps on the
    // queue's wake until then. The code lets go a message that comes once a thread of the place ended
    for (;;)
    {
        const unsigned int room = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &joined->queue_wake);
        if (ticket_order_room(&joined->ring, ticket) &&
            EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &joined->turnstiles, address,
                       &joined->ring, stamp, &seen))
        {
            break;
        }
        if (EMBED_ATOMIC_LOAD(&joined->going) != 2u)
        {
            if (has_region)
            {
                EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &region);
            }
            return -1;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &joined->queue_wake, .seen = room);
    }
    memor.cpy(&(MemoriaCfg){.dst = entry->channel,
                            .src = args->channel,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->channel, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = entry->from,
                            .src = args->from,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->from, .cap = POOL_BYTES}) + 1u});
    entry->size = size;
    entry->has_region = has_region;
    if (has_region)
    {
        entry->region = region;
    }
    else
    {
        memor.cpy(&(MemoriaCfg){.dst = entry->body, .src = args->body, .bytes = (embed_word)size});
    }
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &joined->turnstiles, address,
                     &joined->ring, stamp, entry, &seen);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
    return 1;
}

// a queued message sent to the process, through the transfer layer where its body is long: 1, or 0 where it did not go
EMBED_INLINE int serve_send(const InterfaceServeCtx *args)
{
    char head[NAME_MAX_LEN * 3u + 512u];
    VerbaLinea prefix = {head, sizeof(head), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int inline_body = (args->entry->size <= TRANSFER_SMALL);
    const char *const body = args->entry->has_region ? (const char *)args->entry->region.view : args->entry->body;
    mmgr_line_ch(&prefix, IPC_TYPE_MESSAGE);
    mmgr_line_put(&prefix, args->entry->channel);
    mmgr_line_ch(&prefix, '\0');
    mmgr_line_put(&prefix, args->entry->from);
    mmgr_line_ch(&prefix, '\0');
    mmgr_line_ch(&prefix, inline_body ? IPC_BODY_INLINE : IPC_BODY_TRANSFER);
    if (!inline_body &&
        !EMBED_CALL(ipc_err_msg_region_internal.dispatch, IpcErrMsgRegionCtx, .region = &args->entry->region,
                    .has_to = args->joined->has_peer, .to = args->joined->peer, .out = &prefix, .err_msg = &err_msg))
    {
        return 0;
    }
    if (!mmgr_line_ok(&prefix))
    {
        return 0;
    }
    const unsigned long long size = prefix.at + (inline_body ? args->entry->size : 0ULL);
    const unsigned char length[4] = {(unsigned char)(size & 0xffu), (unsigned char)((size >> 8u) & 0xffu),
                                     (unsigned char)((size >> 16u) & 0xffu), (unsigned char)((size >> 24u) & 0xffu)};
    const int sent =
        EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end, .bytes_read = length,
                   .size = sizeof(length), .region = inline_body ? NULL : &args->entry->region) &&
        EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end, .bytes_read = prefix.out,
                   .size = prefix.at, .region = NULL) &&
        (!inline_body || EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end,
                                    .bytes_read = body, .size = args->entry->size, .region = NULL));
    if (sent && !inline_body)
    {
        EMBED_CALL(comms_channel_bytes.transfer, CommsChannelBytesCfg, .channel = args->entry->channel,
                   .bytes = args->entry->size);
    }
    return sent;
}

// a thread's end in the process's place: the last of the two lets the end go and gives the place back
EMBED_INLINE void serve_thread_end(const InterfaceServeCtx *args)
{
    const int last = (EMBED_ATOMIC_ADD_32(&args->joined->going, (embed_u32)-1) == 1u);
    if (!last)
    {
        return;
    }
    EMBED_CALL(ipc_internal.close, IpcCtx, .end = &args->joined->end);
    ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[args->joined->place]);
}

// the end of the process, which takes no more messages: the code lets its reader go, and writes no more
EMBED_INLINE void serve_end_broken(const InterfaceServeCtx *args)
{
    EMBED_ATOMIC_STORE(&args->joined->sending, 0u);
    EMBED_ATOMIC_STORE(&args->joined->read_state, 0u);
    EMBED_CALL(ipc_internal.shut, IpcCtx, .end = &args->joined->end);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &args->joined->queue_wake);
}

// the end's one writer. It sends the answer that waits and the queued messages to the process, one at a time. That goes
// on until the process no longer exists and nothing waits. What does not go ends the send, and the code lets go what
// waits after it
static void serve_drain(void *context)
{
    IpcJoined *const joined = (IpcJoined *)context;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &joined->queue_wake);
        if (EMBED_ATOMIC_LOAD(&joined->answer_waits) != 0u)
        {
            if ((EMBED_ATOMIC_LOAD(&joined->sending) != 0u) &&
                !EMBED_CALL(ipc_end_internal.frame_write, IpcEndCtx, .end = &joined->end, .bytes = joined->answer,
                            .size = joined->answer_size, .region = NULL))
            {
                EMBED_CALL(serve_end_broken, InterfaceServeCtx, .joined = joined);
            }
            EMBED_ATOMIC_STORE(&joined->answer_waits, 0u);
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
            continue;
        }
        // The code pops the next entry in the order of the tickets and sends it. Then it releases the position
        embed_word stamp = 0u;
        void *job = NULL;
        embed_word found = 0u;
        if (ticket_order_pushed(&joined->ring, joined->taken, &stamp) &&
            // Explicit cast carries the place's address as the pass's entry
            EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &joined->turnstiles,
                       (embed_atomic_uptr_value)(embed_word)joined, &joined->ring, stamp, &job, &found))
        {
            IpcEntry *const entry = job;
            if ((EMBED_ATOMIC_LOAD(&joined->sending) != 0u) &&
                !EMBED_CALL(serve_send, InterfaceServeCtx, .joined = joined, .entry = entry))
            {
                EMBED_CALL(serve_end_broken, InterfaceServeCtx, .joined = joined);
            }
            if (entry->has_region)
            {
                EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &entry->region);
            }
            (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &joined->turnstiles,
                             &joined->ring, stamp, &found);
            joined->taken += 1u;
            // a thread that reads and waits for room in the position wakes
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
            continue;
        }
        if ((EMBED_ATOMIC_LOAD(&joined->read_state) == 0u) && (EMBED_ATOMIC_LOAD(&joined->claimed) == joined->taken))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &joined->queue_wake, .seen = seen);
    }
    EMBED_CALL(serve_thread_end, InterfaceServeCtx, .joined = joined);
}

// whether the process at the other end may take the key's part. That is a persistent part's key from any process, else
// only the process that the key went to or one under it. The code refuses it where it may not
EMBED_INLINE int serve_may_join(const InterfaceServeCtx *args)
{
    const char *key = args->key;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned int supplied = 0u;
    if (EMBED_CALL(comms_process.is_persistent, CommsProcessCfg, .key = key))
    {
        return 1;
    }
    if (!EMBED_CALL(comms_key_process.process_get, CommsKeyProcessCfg, .key = key, .process_pointer = &supplied))
    {
        command_line_message_put(&(MessageCfg){.id = "interface-serve.key-given-no-process",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        (void)EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = args->joined, .why = err_msg.out,
                         .size = err_msg.at);
        return 0;
    }
    unsigned int count = 0u;
    Process *const parents =
        EMBED_CALL(container_container.processes_alloc, ContainerCfg, .owner = g_ipc_owner, .count_pointer = &count);
    const int under =
        args->joined->has_peer &&
        ((args->joined->peer == supplied) || EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = supplied,
                                                        .id = args->joined->peer, .parents = parents, .count = count));
    g_platform_guard->buf_release(parents, g_ipc_owner);
    if (!under)
    {
        command_line_message_put(&(MessageCfg){.id = "interface-serve.key-given-another-process",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        (void)EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = args->joined, .why = err_msg.out,
                         .size = err_msg.at);
    }
    return under;
}

// A joined process served. Its first frame names its key, and each frame after asks to listen or to send, until its end
// breaks. The code lets its channels go and drains its queue as it goes.
//
// No caller waits for the reader. Thus the join holds a pass of the pool, and the let-go of the channels holds
// another. The reader holds none while it reads into its static frame. Where the pool refuses a pass, the process
// ends, and the reader ends with its static end signal
static void serve_read(void *context)
{
    IpcJoined *const joined = (IpcJoined *)context;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long size = 0ULL;
    PlatformPoolPass pass;
    int held = 0;
    if ((EMBED_CALL(ipc_err_msg_end_internal.frame_read, IpcErrMsgEndCtx, .end = &joined->end, .frame = joined->frame,
                    .capacity = IPC_FRAME, .size_pointer = &size, .err_msg = &err_msg) == IPC_FRAME_READ) &&
        platform_pool_pass_entered(&pass))
    {
        held = 1;
        joined->key[0] = '\0';
        if ((size != 0ULL) && (joined->frame[0] == IPC_TYPE_JOIN) &&
            (ipc_field_end(&(IpcFrameCfg){.frame = joined->frame, .size = size, .at = 1ULL}) != 0ULL))
        {
            VerbaLinea key = {joined->key, sizeof(joined->key), 0ULL};
            mmgr_line_put(&key, joined->frame + 1);
            (void)mmgr_line_finish(&key);
        }
        char name[NAME_MAX_LEN];
        if (!EMBED_CALL(comms_key.name_get, CommsKeyCfg, .key = joined->key, .name_out = name))
        {
            const char *const unknown = command_line_message("interface-serve.unknown-key");
            (void)EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = joined, .why = unknown,
                             .size = cellul.len(&(CatenaFinitaCfg){.src = unknown, .cap = ERR_MSG_MAX_LEN}));
        }
        else if (EMBED_CALL(serve_may_join, InterfaceServeCtx, .joined = joined, .key = joined->key, .name = name))
        {
            char answer[NAME_MAX_LEN + 8u];
            VerbaLinea out = {answer, sizeof(answer), 0ULL};
            mmgr_line_ch(&out, IPC_TYPE_ANSWER);
            mmgr_line_put(&out, name);
            if (EMBED_CALL(serve_answer, InterfaceServeCtx, .joined = joined, .bytes = out.out, .size = out.at))
            {
                // the requests take a pass of their own for each frame, and none while they read
                platform_pool_pass_left(&pass);
                EMBED_CALL(ipc_serve.ipc_requests_serve, IpcServeCfg, .joined = joined);
                held = platform_pool_pass_entered(&pass);
            }
        }
        if (held)
        {
            platform_pool_pass_left(&pass);
        }
    }
    if (platform_pool_pass_entered(&pass))
    {
        for (unsigned int at = 0u; at < joined->listens; at += 1u)
        {
            EMBED_CALL(comms_listener.unlisten, CommsListenerCfg, .listener_value = joined->listeners[at]);
        }
        platform_pool_pass_left(&pass);
    }
    EMBED_ATOMIC_STORE(&joined->read_state, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
    EMBED_CALL(serve_thread_end, InterfaceServeCtx, .joined = joined);
}

// the processes that join, taken each into a place of its own, a cell, with its two threads. The code refuses one where
// every place is in use or the cellblock cannot meet one
static void serve_accept(void *context)
{
    (void)context;
    for (;;)
    {
        IpcEnd end;
        int has_peer = 0;
        unsigned int peer = 0u;
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (!EMBED_CALL(ipc_listener_internal.accept, IpcListenerCtx, .listener = &s_listener, .end = &end,
                        .has_peer = &has_peer, .peer = &peer, .err_msg = &err_msg))
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 100u);
            continue;
        }
        // a joined process's record, frame, queued bodies and answer are the buffers of its two threads. Thus they
        // stand fixed outside the pool, one set for each place, where they punch no hole in the persistent tier. The
        // grant of a place's place guards its set
        static IpcJoined s_places[IPC_JOINED];
        static char s_bytes[IPC_JOINED][IPC_FRAME + (IPC_ENTRIES * IPC_ENTRY_BODY) + IPC_SERVE_ANSWER];
        embed_word stamp = 0u;
        const unsigned int place = ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                      (unsigned char *)s_places, sizeof(s_places[0]), &stamp);
        IpcJoined *const joined = (place < IPC_JOINED) ? &s_places[place] : NULL;
        if (joined != NULL)
        {
            s_stamps[place] = stamp;
        }
        if (joined != NULL)
        {
            memor.set(&(MemoriaCfg){.dst = joined, .val = 0, .bytes = sizeof(*joined)});
            joined->frame = s_bytes[place];
            for (unsigned int at = 0u; at < IPC_ENTRIES; at += 1u)
            {
                joined->entries[at].body = joined->frame + IPC_FRAME + ((unsigned long long)at * IPC_ENTRY_BODY);
            }
            memor.set(&(MemoriaCfg){.dst = &joined->turnstiles, .val = 0, .bytes = sizeof(joined->turnstiles)});
            // the positions of the ring: the run of this place in the joined part of the rings block
            EmbedTicketRingSlot *const slots =
                (EmbedTicketRingSlot *)(void *)(EMBED_CALL(command_line_rings.part, RingsPartCfg,
                                                           .part = RINGS_INTERFACE_JOINED) +
                                                ((unsigned long long)place * IPC_ENTRIES *
                                                 sizeof(EmbedTicketRingSlot)));
            memor.set(&(MemoriaCfg){
                .dst = slots, .val = 0, .bytes = (unsigned long long)IPC_ENTRIES * sizeof(EmbedTicketRingSlot)});
            EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &joined->ring, slots, IPC_ENTRIES_SHIFT);
            joined->answer = joined->frame + IPC_FRAME + ((unsigned long long)IPC_ENTRIES * IPC_ENTRY_BODY);
            joined->place = place;
            EMBED_ATOMIC_STORE(&joined->going, 2u);
        }
        if (joined == NULL)
        {
            char full[ERR_MSG_MAX_LEN + 8u];
            VerbaLinea full_line = {full, sizeof(full), 0ULL};
            mmgr_line_ch(&full_line, IPC_TYPE_REFUSED);
            mmgr_line_put(&full_line, command_line_message("interface-serve.process-limit"));
            (void)EMBED_CALL(ipc_end_internal.frame_write, IpcEndCtx, .end = &end, .bytes = full, .size = full_line.at,
                             .region = NULL);
            EMBED_CALL(ipc_internal.close, IpcCtx, .end = &end);
            continue;
        }
        joined->end = end;
        joined->has_peer = has_peer;
        joined->peer = peer;
        joined->queue_wake = (Wake)WAKE_INIT;
        EMBED_ATOMIC_STORE(&joined->claimed, 0u);
        joined->taken = 0u;
        EMBED_ATOMIC_STORE(&joined->answer_waits, 0u);
        joined->listens = 0u;
        EMBED_ATOMIC_STORE(&joined->read_state, 1u);
        EMBED_ATOMIC_STORE(&joined->sending, 1u);
        joined->reader = (Thread){serve_read, joined};
        joined->reporter = (Thread){serve_drain, joined};
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &joined->reporter))
        {
            EMBED_ATOMIC_STORE(&joined->sending, 0u);
            EMBED_CALL(serve_thread_end, InterfaceServeCtx, .joined = joined);
        }
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &joined->reader))
        {
            serve_read(joined);
        }
    }
}

static int cli_ipc_open_run(const IpcAddressCfg *args)
{
    if (s_ipc_served.open)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->address,
            .src = s_ipc_served.address,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_ipc_served.address, .cap = POOL_BYTES}) + 1u});
        return 1;
    }
    if (!EMBED_CALL(ipc_listener_address_internal.listening, IpcListenerAddressCtx, .listener = &s_listener,
                    .address = s_ipc_served.address, .err_msg = args->err_msg))
    {
        return 0;
    }
    s_ipc_served.accepter = (Thread){serve_accept, NULL};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_ipc_served.accepter))
    {
        mmgr_line_put(args->err_msg, command_line_message("interface-serve.interface-s-thread-did"));
        return 0;
    }
    s_ipc_served.open = 1;
    memor.cpy(
        &(MemoriaCfg){.dst = args->address,
                      .src = s_ipc_served.address,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_ipc_served.address, .cap = POOL_BYTES}) + 1u});
    return 1;
}

// One ipc_open as a job: what the caller asks, and what the job gives back
typedef struct
{
    const IpcAddressCfg *args;
    int out;
} CliIpcOpenJob;

static void cli_ipc_open_job(void *context)
{
    CliIpcOpenJob *const job = context;
    job->out = cli_ipc_open_run(job->args);
}

int ipc_open(const IpcAddressCfg *args)
{
    CliIpcOpenJob job = {args, 0};
    comms_run(cli_ipc_open_job, &job);
    return job.out;
}

static int comms_ipc_listen_request(const IpcServeChannelCfg *args)
{
    const char *channel = args->channel;
    VerbaLinea *err_msg = args->err_msg;
    unsigned int listener = 0u;
    if (args->joined->listens == IPC_LISTENS)
    {
        mmgr_line_put(err_msg, command_line_message("interface-serve.process-listens-max-32"));
        return 0;
    }
    if (!EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = args->joined->key, .channel = channel, .queued = 1,
                    .recv = serve_recv, .context = args->joined, .listener = &listener, .err_msg = err_msg))
    {
        return 0;
    }
    args->joined->listeners[args->joined->listens] = listener;
    args->joined->listens += 1u;
    return 1;
}

static int comms_ipc_reject(const IpcServeErrorCfg *args)
{
    return EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = args->joined, .why = args->why, .size = args->size);
}

static int comms_ipc_answer(const IpcServeCfg *args)
{
    return EMBED_CALL(serve_answer, InterfaceServeCtx, .joined = args->joined, .bytes = args->bytes,
                      .size = args->size);
}

// What a joined process requests of the interface, a frame at a time. It is to listen on a
// channel, or to send a body on one. The body is in the frame or, where it is long, in the region passed over with it

typedef struct
{
    IpcJoined *joined;
    const char *channel;
    const char *rest;
    unsigned long long size;
    unsigned long long *delivered;
    unsigned long long *moved;
    VerbaLinea *err_msg;
} InterfaceRequestsCtx;

// `size` bytes of `rest` read: a byte that says where the body is, and then the body or its transfer. The call sends
// the body, and puts how many received it into `delivered`. It puts the bytes that a region moved into `moved`. 1, or 0
// with why
EMBED_INLINE int request_send(const InterfaceRequestsCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    *args->moved = 0ULL;
    if (args->size == 0ULL)
    {
        mmgr_line_put(err_msg, command_line_message("interface-requests.frame-names-where-body"));
        return 0;
    }
    if (args->rest[0] == IPC_BODY_TRANSFER)
    {
        unsigned long long region_length = 0ULL;
        unsigned long long handle = 0ULL;
        Region region;
        if (!EMBED_CALL(ipc_err_msg_size_internal.transfer, IpcErrMsgSizeCtx, .transfer = args->rest + 1,
                        .size = args->size - 1ULL, .length_pointer = &region_length, .handle_pointer = &handle,
                        .err_msg = err_msg) ||
            !EMBED_CALL(ipc_err_msg_internal.transferred_over, IpcErrMsgCtx, .end = &args->joined->end,
                        .length = region_length, .handle = handle, .has_from = args->joined->has_peer,
                        .from = args->joined->peer, .region_out = &region, .err_msg = err_msg))
        {
            return 0;
        }
        const int sent = EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = args->joined->key,
                                    .channel = args->channel, .body = (const char *)region.view, .size = region.length,
                                    .delivered = args->delivered, .err_msg = err_msg);
        *args->moved = sent ? region.length : 0ULL;
        EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &region);
        return sent;
    }
    return EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = args->joined->key,
                      .channel = args->channel, .body = args->rest + 1, .size = args->size - 1ULL,
                      .delivered = args->delivered, .err_msg = err_msg);
}

static void comms_ipc_requests_serve(const IpcServeCfg *args)
{
    char *const frame = args->joined->frame;
    for (;;)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        unsigned long long size = 0ULL;
        const int read = EMBED_CALL(ipc_err_msg_end_internal.frame_read, IpcErrMsgEndCtx, .end = &args->joined->end,
                                    .frame = frame, .capacity = IPC_FRAME, .size_pointer = &size, .err_msg = &err_msg);
        if (read == IPC_FRAME_BROKEN)
        {
            return;
        }
        if (read == IPC_FRAME_PASSED)
        {
            if (!EMBED_CALL(ipc_serve_error.ipc_reject, IpcServeErrorCfg, .joined = args->joined, .why = err_msg.out,
                            .size = err_msg.at))
            {
                return;
            }
            continue;
        }
        // No caller waits for the reader, and a request works in cells of the pool. Thus each request holds a pass of
        // the pool, and the reader holds none while it reads into its static frame. Where the pool refuses the pass,
        // the process ends, and the serve ends
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        const char type = (size != 0ULL) ? frame[0] : '\0';
        const unsigned long long channel_end = ipc_field_end(&(IpcFrameCfg){.frame = frame, .size = size, .at = 1ULL});
        char answer[32];
        VerbaLinea out = {answer, sizeof(answer), 0ULL};
        mmgr_line_ch(&out, IPC_TYPE_ANSWER);
        int done = 0;
        if ((type == IPC_TYPE_LISTEN) && (channel_end != 0ULL))
        {
            done = EMBED_CALL(ipc_serve_channel.ipc_listen_request, IpcServeChannelCfg, .joined = args->joined,
                              .channel = frame + 1, .err_msg = &err_msg);
        }
        else if ((type == IPC_TYPE_SEND) && (channel_end != 0ULL))
        {
            unsigned long long delivered = 0ULL;
            unsigned long long moved = 0ULL;
            done = EMBED_CALL(request_send, InterfaceRequestsCtx, .joined = args->joined, .channel = frame + 1,
                              .rest = frame + channel_end, .size = size - channel_end, .delivered = &delivered,
                              .moved = &moved, .err_msg = &err_msg);
            if (done && (moved > 0ULL))
            {
                EMBED_CALL(comms_channel_bytes.transfer, CommsChannelBytesCfg, .channel = frame + 1, .bytes = moved);
            }
            if (done)
            {
                mmgr_line_decimal(&out, delivered, 1u);
            }
        }
        else
        {
            mmgr_line_put(&err_msg, command_line_message("interface-requests.frame-requests-listen-send"));
        }
        const int answered = done ? EMBED_CALL(ipc_serve.ipc_answer, IpcServeCfg, .joined = args->joined,
                                               .bytes = out.out, .size = out.at)
                                  : EMBED_CALL(ipc_serve_error.ipc_reject, IpcServeErrorCfg, .joined = args->joined,
                                               .why = err_msg.out, .size = err_msg.at);
        platform_pool_pass_left(&pass);
        if (!answered)
        {
            return;
        }
    }
}
