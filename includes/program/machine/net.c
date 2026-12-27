// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// net.c: a request to reach an address. The call refuses it where the window blocks the program from the network, and
// logs it where the window lets the program on
#include "net.h"
#include "../../base/job_ring/job_ring.h"
#include "../../base/pool/pool.h"
#include "../../develop/deploy/devcontainer.h"
#include "../../text/json_tree/json_tree.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// the max addresses logged, and the bytes past the file that the call takes an address's written line with
#define NET_LOG_MAX_LINES 1000u

#define NET_LINE_MORE (4ULL << 10u)

// Whether the window blocks the program from the network: 0 where the window did not set it, and the call reads
// settings.json. 1 where it lets the program on, and 2 where it blocks the program from it. It is an atomic word. Then
// the jobs that write the file of addresses, one at a time, on a claim and job ring of their own
static embed_atomic_u32 s_disabled;
static JobRing s_net_jobs = JOB_RING_INIT(s_net_jobs);

// `run` with `context` run as one job of the file of addresses
static void net_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_net_jobs, run, context);
}

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned int *count;
    const char *address;
    const char *purpose;
} NetCtx;
// the tokens that `size` bytes of JSON make, in a temporary cell of their count. The caller gives it back as its call
// ends. EMBED_NULL where the pool refuses it. Their count into `count`
EMBED_INLINE CfgJsonToken *net_tokens(const NetCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int *count = args->count;
    *count = EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = text, .size = size) + 1u;
    return g_platform_guard->temporary_buf_alloc((unsigned long long)*count * EMBED_SIZEOF(CfgJsonToken),
                                                 g_machine_owner);
}

void net_disable(const NetCfg *args)
{
    EMBED_ATOMIC_STORE(&s_disabled, args->off ? 2u : 1u);
}

// `settings.json` in orior's folder read as JSON with comments: whether its `network` is `off`
static int settings_off(void)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return 0;
    }
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, "/settings.json");
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = (mmgr_line_finish(&line) != 0ULL)
                                           ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                        .size_pointer = &size, .owner = g_machine_owner)
                                           : EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    // a text made plain is never longer than the text, as it only leaves comments and commas out
    char *const plain_text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_machine_owner);
    VerbaLinea plain = mmgr_line_over(plain_text, size + 1ULL);
    EMBED_CALL(devcontainer_text.plain_json, DevcontainerTextCfg, .text = (const char *)bytes, .size = size,
               .plain = &plain);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_machine_owner);
    unsigned int count = 0u;
    CfgJsonToken *const tokens = (plain_text != EMBED_NULL) ? EMBED_CALL(net_tokens, NetCtx, .text = plain_text,
                                                                         .size = plain.at, .count = &count)
                                                            : EMBED_NULL;
    CfgJsonParse parse = {0u, 0u, 0u, EMBED_NULL};
    char value[8];
    const unsigned int network = ((tokens != EMBED_NULL) && mmgr_line_ok(&plain) &&
                                  cfg_json_parse_metadata(plain_text, plain.at, tokens, count, &parse))
                                     ? cfg_json_member(plain_text, tokens, 0u, "network")
                                     : 0u;
    const int off = (network != 0u) && cfg_json_string(plain_text, &tokens[network], value, EMBED_SIZEOF(value)) &&
                    (cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "off", .cap = POOL_BYTES}));
    g_platform_guard->buf_release(tokens, g_machine_owner);
    g_platform_guard->buf_release(plain_text, g_machine_owner);
    return off;
}

int net_is_disable(void)
{
    int disabled;
    const unsigned int window_set = EMBED_ATOMIC_LOAD(&s_disabled);
    if (window_set == 1u)
    {
        disabled = 0;
    }
    else if (window_set == 2u)
    {
        disabled = 1;
    }
    else
    {
        disabled = settings_off();
    }
    return disabled;
}

void net_host_get(const NetAddressHostCfg *args)
{
    const char *rest = cellul.find(
        &(CatenaFinitaCfg){.src = args->address, .cap = POOL_BYTES, .other = "://", .other_cap = POOL_BYTES});
    rest = (rest != EMBED_NULL) ? (rest + 3) : args->address;
    const char *end = rest;
    end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                      .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = "/?#");
    // after the last `@`, the user before it left off
    {
        const char *at = end;
        while (at > rest)
        {
            if (at[-1] == '@')
            {
                rest = at;
                break;
            }
            at -= 1;
        }
    }
    VerbaLinea line = {args->host, PATH_MAX_LEN, 0ULL};
    if (rest[0] == '[')
    {
        const char *close = rest + 1;
        close += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = close, .at = 0ULL,
                            .size = (unsigned long long)(end - close), .set = "]");
        mmgr_line_put_n(&line, rest + 1, (unsigned long long)(close - rest - 1));
        mmgr_line_finish(&line);
        return;
    }
    unsigned int colons = 0u;
    const char *colon = end;
    for (const char *at = rest; at < end; at += 1)
    {
        colon = ((at[0] == ':') && (colons == 0u)) ? at : colon;
        colons += (at[0] == ':') ? 1u : 0u;
    }
    mmgr_line_put_n(&line, rest, (unsigned long long)(((colons == 1u) ? colon : end) - rest));
    mmgr_line_finish(&line);
}

int net_local(const NetHostCfg *args)
{
    char lower[PATH_MAX_LEN];
    const char *from = args->host_read;
    const char *to = args->host_read + cellul.len(&(CatenaFinitaCfg){.src = args->host_read, .cap = POOL_BYTES});
    from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                       .size = (unsigned long long)(to - from), .set = TEXT_WHITE);
    to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                           .at = (unsigned long long)(to - from), .set = TEXT_WHITE);
    unsigned long long length = 0ULL;
    {
        const char *at = from;
        while ((at < to) && (length + 1ULL < EMBED_SIZEOF(lower)))
        {
            // Explicit cast reads the byte as its code point
            lower[length] = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)at[0]});
            length += 1ULL;
            at += 1;
        }
    }
    lower[length] = '\0';
    return (length == 0ULL) || (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "localhost", .cap = POOL_BYTES})) ||
           ((length >= 10u) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = lower + length - 10u, .other = ".localhost", .cap = POOL_BYTES}))) ||
           (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "::1", .cap = POOL_BYTES})) ||
           (cellul.starts(&(CatenaFinitaCfg){.src = lower, .other = "127.", .cap = POOL_BYTES})) ||
           (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "0.0.0.0", .cap = POOL_BYTES}));
}

int net_path(const NetAddressCfg *args)
{
    // A drive with no separator after it is no root, and `c:8080` stays a host and its port
    const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->address);
    return ((top != 0ULL) && (top != 2ULL)) || (args->address[0] == '.') ||
           (cellul.starts(&(CatenaFinitaCfg){.src = args->address, .other = "file://", .cap = POOL_BYTES}));
}

// One address reached logged as a line of network.jsonl, the file cut to its last NET_LOG_MAX_LINES where it
// contains twice as many
EMBED_INLINE void net_log_run(const NetCtx *args)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    VerbaLinea named = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&named, folder);
    mmgr_line_put(&named, "/network.jsonl");
    if (mmgr_line_finish(&named) == 0ULL)
    {
        return;
    }
    EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    unsigned long long log_size = 0ULL;
    (void)EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &log_size);
    const unsigned long long line_capacity = log_size + NET_LINE_MORE;
    char *const line_cell = g_platform_guard->temporary_buf_alloc(line_capacity, g_machine_owner);
    VerbaLinea line = mmgr_line_over(line_cell, line_capacity);
    if (line.out == EMBED_NULL)
    {
        return;
    }
    unsigned long long size = qry_member_file_read(path, (unsigned char *)line.out, line.capacity - 1ULL);
    line.at = (size == QRY_MEMBER_UNREAD) ? 0ULL : size;
    mmgr_line_put(&line, "{\"at\":");
    mmgr_line_decimal(&line, wall_milliseconds(), 1u);
    mmgr_line_put(&line, ",\"address\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &line, .text = args->address,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->address, .cap = POOL_BYTES}));
    mmgr_line_put(&line, ",\"for\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &line, .text = args->purpose,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->purpose, .cap = POOL_BYTES}));
    mmgr_line_put(&line, "}\n");
    if (!mmgr_line_ok(&line))
    {
        g_platform_guard->buf_release(line.out, g_machine_owner);
        return;
    }
    // the lines counted from the end, the file cut from the NET_LOG_MAX_LINES-th last where it contains more than
    // twice as many
    unsigned long long from = 0ULL;
    unsigned int lines = 0u;
    for (unsigned long long at = line.at; at > 0ULL; at -= 1ULL)
    {
        if ((line.out[at - 1u] == '\n') && (at != line.at))
        {
            lines += 1u;
            from = (lines == NET_LOG_MAX_LINES) ? at : from;
        }
    }
    lines += 1u;
    EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
               .bytes = line.out + ((lines > (2u * NET_LOG_MAX_LINES)) ? from : 0ULL),
               .size = line.at - ((lines > (2u * NET_LOG_MAX_LINES)) ? from : 0ULL));
    g_platform_guard->buf_release(line.out, g_machine_owner);
}

// One call of net_log as a job of the net: its arguments, and its result as the job ends
typedef struct
{
    const NetCtx *args;
} NetJobNetLog;

// the job of net_log, run by the thread that holds the claim of the net
static void net_log_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const NetJobNetLog *const call = (const NetJobNetLog *)context;
    net_log_run(call->args);
}

EMBED_INLINE void net_log(const NetCtx *args)
{
    NetJobNetLog call = {args};
    net_run(net_log_job, &call);
}

int net_reach(const NetAddressCfg *args)
{
    char host[PATH_MAX_LEN];
    EMBED_CALL(net_address_host.host_get, NetAddressHostCfg, .address = args->address, .host = host);
    if (net_address.path(args) || EMBED_CALL(net_host.local, NetHostCfg, .host_read = host))
    {
        return 1;
    }
    if (net_is_disable())
    {
        command_line_message_put(&(MessageCfg){.id = "net.blocked-network-did",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"purpose", "address"},
                                               .values = (const char *const[]){args->purpose, args->address},
                                               .count = 2u});
        return 0;
    }
    EMBED_CALL(net_log, NetCtx, .address = args->address, .purpose = args->purpose);
    return 1;
}
