// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms.c: the registered parts and their grants, the listeners on each channel, and each sent message. The code
// refuses a message where its sender cannot send there. Else it counts it, stores it among its channel's last, and
// passes it to every listener that has a grant of the channel's name. The tables, each part's grants and each stored
// message live in movable cells, read by value and written back
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/comms/comms_internal.h"
#include "../../../../includes/job_ring/job_ring.h"

#include "../../../../includes/command_line/rings.h"

#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

// The parts, the listeners and the traffic. Only a job of the comms reads and writes them, but `stamp`, an atomic
// word that a reader reads at any time
CommsWorkState g_comms = {0};

// The jobs of the comms, on a claim and job ring of their own
static JobRing s_comms_jobs = JOB_RING_INIT(s_comms_jobs);

void comms_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_comms_jobs, run, context);
}

// the tables taken in their one movable cell, all empty, as the code first needs one of them. The caller runs in a
// job of the comms
static void comms_tables_init(void)
{
    if (g_comms.tables != NULL)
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
    g_comms.stored = s_stored;
    memor.set(&(MemoriaCfg){.dst = zeroes, .val = 0, .bytes = (embed_word)COMMS_TABLES_BYTES});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = tables, .src = zeroes, .bytes = COMMS_TABLES_BYTES});
    g_platform_guard->buf_release(zeroes, g_comms_owner);
    g_comms.tables = tables;
    g_comms.parts_capacity = COMMS_PARTS;
    g_comms.listeners_capacity = COMMS_LISTENERS;
    g_comms.channels_capacity = COMMS_CHANNELS;
}

static void cli_comms_end_run(void)
{
    if (g_comms.tables == NULL)
    {
        return;
    }
    // every reserved part's grants cell let go
    for (unsigned int at = 0u; at < g_comms.parts_capacity; at += 1u)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        if (part.reserved && (part.grants != NULL))
        {
            (void)g_platform_guard->movable_buf_release(part.grants, g_comms_owner);
        }
    }
    // every channel's stored messages' cells let go, then the stored rings' cell and the tables
    for (unsigned int at = 0u; at < g_comms.channels; at += 1u)
    {
        CommsStored *const ring = &g_comms.stored[at];
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &ring->ring, .out_index = &front});
        const size_t stored = anularis.seg_inflight(&(AnularisCfg){.ring = &ring->ring});
        for (size_t one = 0u; one < stored; one += 1u)
        {
            (void)g_platform_guard->movable_buf_release(ring->last[MMGR_RING_WRAP(front + one, COMMS_STORED_RING)].cell,
                                                        g_comms_owner);
        }
    }
    (void)g_platform_guard->movable_buf_release(g_comms.tables, g_comms_owner);
    g_comms = (CommsWorkState){0};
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
    for (unsigned int at = 0u; at < g_comms.parts_capacity; at += 1u)
    {
        CommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_comms.tables,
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
    for (unsigned int at = 0u; (at < g_comms.parts_capacity) && (place == COMMS_PARTS); at += 1u)
    {
        CommsPart part_1 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_comms.tables,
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
        &(CarcerMovableCfg){.cell = g_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)place * sizeof(CommsPart)),
                            .src = &part,
                            .bytes = sizeof(CommsPart)});
    (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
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
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        part.persistent = 1;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_comms.tables,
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
        &(CarcerMovableCfg){.cell = g_comms.tables,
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
        &(CarcerMovableCfg){.cell = g_comms.tables,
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
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        part.has_process = 1;
        part.process = process;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(CommsPart)),
                                .src = &part,
                                .bytes = sizeof(CommsPart)});
        (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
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
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        part.reserved = 0;
        (void)g_platform_guard->movable_buf_release(part.grants, g_comms_owner);
        part.grants = NULL;
        part.listens = 0u;
        part.send_grants = 0u;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(CommsPart)),
                                .src = &part,
                                .bytes = sizeof(CommsPart)});
        for (unsigned int one = 0u; one < g_comms.listeners_capacity; one += 1u)
        {
            CommsListener listener = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_comms.tables,
                                    .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(listener)),
                                    .dst = &listener,
                                    .bytes = sizeof(listener)});
            if (listener.reserved && (listener.part == at))
            {
                listener.reserved = 0;
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = g_comms.tables,
                    .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(CommsListener)),
                    .src = &listener,
                    .bytes = sizeof(CommsListener)});
            }
        }
        (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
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
            &(CarcerMovableCfg){.cell = g_comms.tables,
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
            &(CarcerMovableCfg){.cell = g_comms.tables,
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
        &(CarcerMovableCfg){.cell = g_comms.tables,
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
    unsigned int vacant = g_comms.listeners_capacity;
    for (unsigned int one = 0u; (one < g_comms.listeners_capacity) && (vacant == g_comms.listeners_capacity); one += 1u)
    {
        CommsListener listener_3 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(listener_3)),
                                .dst = &listener_3,
                                .bytes = sizeof(listener_3)});

        vacant = listener_3.reserved ? vacant : one;
    }
    if (vacant < g_comms.listeners_capacity)
    {
        CommsListener place = {1, at, "", args->queued, args->recv, args->context};
        memor.cpy(&(MemoriaCfg){.dst = place.pattern,
                                .src = args->channel,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->channel, .cap = POOL_BYTES}) + 1u});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_LISTENERS_AT + ((unsigned long long)vacant * sizeof(CommsListener)),
                                .src = &place,
                                .bytes = sizeof(CommsListener)});
        *listener = vacant;
        (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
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
    if (args->listener_value < g_comms.listeners_capacity)
    {
        CommsListener listener = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_comms.tables,
            .offset = COMMS_LISTENERS_AT + ((unsigned long long)args->listener_value * sizeof(listener)),
            .dst = &listener,
            .bytes = sizeof(listener)});
        listener.reserved = 0;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = g_comms.tables,
            .offset = COMMS_LISTENERS_AT + ((unsigned long long)args->listener_value * sizeof(CommsListener)),
            .src = &listener,
            .bytes = sizeof(CommsListener)});
        (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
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
    for (unsigned int at = 0u; at < g_comms.channels; at += 1u)
    {
        CommsTraffic traffic = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)at * sizeof(traffic)),
                                .dst = &traffic,
                                .bytes = sizeof(traffic)});
        if (cellul.eq(&(CatenaFinitaCfg){.src = traffic.name, .other = args->channel, .cap = POOL_BYTES}))
        {
            return at;
        }
    }
    comms_tables_init();
    if ((g_comms.tables == NULL) || (g_comms.channels >= g_comms.channels_capacity))
    {
        return COMMS_CHANNELS;
    }
    const unsigned int at = g_comms.channels;
    g_comms.channels += 1u;
    CommsStored *const stored = &g_comms.stored[at];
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
        &(CarcerMovableCfg){.cell = g_comms.tables,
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
        &(CarcerMovableCfg){.cell = g_comms.tables,
                            .offset = COMMS_TRAFFIC_AT + ((unsigned long long)args->traffic_at * sizeof(traffic)),
                            .dst = &traffic,
                            .bytes = sizeof(traffic)});
    traffic.refused += args->refused ? 1ULL : 0ULL;
    traffic.messages += args->refused ? 0ULL : 1ULL;
    traffic.bytes += args->refused ? 0ULL : args->size;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_comms.tables,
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
    CommsStored *const ring = &g_comms.stored[args->traffic_at];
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
        &(CarcerMovableCfg){.cell = g_comms.tables,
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
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)(at) * sizeof(CommsPart)),
                                .src = &part,
                                .bytes = sizeof(CommsPart)});
        EMBED_CALL(comms_traffic_counted, CommsCtx, .traffic_at = traffic_at, .refused = 1);
        command_line_message_put(&(MessageCfg){.id = "comms.cannot-send",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name", "channel"},
                                               .values = (const char *const[]){sending->name, args->channel},
                                               .count = 2u});
        (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
        return;
    }
    part.sent_count += 1ULL;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_comms.tables,
                            .offset = COMMS_PARTS_AT + ((unsigned long long)(at) * sizeof(CommsPart)),
                            .src = &part,
                            .bytes = sizeof(CommsPart)});
    if (traffic_at != COMMS_CHANNELS)
    {
        EMBED_CALL(comms_traffic_counted, CommsCtx, .traffic_at = traffic_at, .size = args->size);
        EMBED_CALL(comms_store, CommsCtx, .traffic_at = traffic_at, .from_name = sending->name, .body = args->body,
                   .size = args->size);
    }
    (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
    for (unsigned int one = 0u; one < g_comms.listeners_capacity; one += 1u)
    {
        CommsListener listener = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_comms.tables,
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
                    .cell = g_comms.tables,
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
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)traffic_at * sizeof(traffic)),
                                .dst = &traffic,
                                .bytes = sizeof(traffic)});
        traffic.transferred += args->bytes;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)traffic_at * sizeof(CommsTraffic)),
                                .src = &traffic,
                                .bytes = sizeof(CommsTraffic)});
        (void)EMBED_ATOMIC_ADD_32(&g_comms.stamp, 1u);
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
