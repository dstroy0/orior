// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tls_macos.c: TLS through Secure Transport, which reads and writes the socket through the two calls passed it
#include "../../../../ui/cli/src/comms/tls.h"
#include "../../../messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "../../../system_calls/system_calls.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/SecureTransport.h>

struct CliTls
{
    unsigned int place;
    CliSocket *socket;
    SSLContextRef context;
};

// the sessions, one for each place of tls.c
static CliTls s_sessions[CLI_TLS_MAX];

typedef struct
{
    VerbaLinea *err_msg;
    OSStatus status;
} TlsMacosCtx;
// a status of Secure Transport written as its number into `err_msg`
EMBED_INLINE void cli_status_err_write(const TlsMacosCtx *args)
{
    char shown[24];
    VerbaLinea shown_line = {shown, sizeof(shown), 0ULL};
    mmgr_line_decimal_signed(&shown_line, args->status);
    const char *const value = (mmgr_line_finish(&shown_line) != 0ULL) ? shown : "";
    cli_message_put(&(CliMessageCfg){.id = "tls.secure-transport-code",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"code"},
                                     .values = &value,
                                     .count = 1u});
}

// what came, read for Secure Transport, all that it asked for where it came. Closed where the peer closed, and
// would-block where the wait ran out
static OSStatus cli_read_from(SSLConnectionRef connection, void *data, size_t *length)
{
    const CliTls *const tls = (const CliTls *)connection;
    const size_t wanted = *length;
    size_t got = 0u;
    OSStatus status = noErr;
    while (got < wanted)
    {
        const long long read = EMBED_CALL(cli_capacity_internal.socket_some, CliCapacityCtx, .sock = tls->socket,
                                          .bytes_out = (unsigned char *)data + got, .capacity = wanted - got);
        if (read > 0LL)
        {
            // a count read is below what Secure Transport asked for
            got += (size_t)read;
            continue;
        }
        status = (read == CLI_SOCKET_CLOSED)   ? errSSLClosedGraceful
                 : (read == CLI_SOCKET_WAITED) ? errSSLWouldBlock
                                               : errSSLClosedAbort;
        break;
    }
    *length = got;
    return status;
}

static OSStatus cli_write_to(SSLConnectionRef connection, const void *data, size_t *length)
{
    const CliTls *const tls = (const CliTls *)connection;
    if (EMBED_CALL(cli_bytes_size_internal.socket_write, CliBytesSizeCtx, .sock = tls->socket, .bytes = data,
                   .size = *length))
    {
        return noErr;
    }
    *length = 0u;
    return errSSLClosedAbort;
}

CliTls *cli_tls_connect(const CliTlsCfg *args)
{
    const unsigned int place = EMBED_CALL(cli_tls_place.taken, CliTlsPlaceCfg, .records = (unsigned char *)s_sessions,
                                          .record_bytes = sizeof(s_sessions[0]));
    if (place >= CLI_TLS_MAX)
    {
        mmgr_line_put(args->err_msg, cli_message("tls.too-many-sessions"));
        return NULL;
    }
    CliTls *const tls = &s_sessions[place];
    tls->place = place;
    tls->socket = args->socket;
    tls->context = SSLCreateContext(NULL, kSSLClientSide, kSSLStreamType);
    if (tls->context == NULL)
    {
        EMBED_CALL(cli_tls_place.given, CliTlsPlaceCfg, .place = place);
        mmgr_line_put(args->err_msg, cli_message("tls.secure-transport-no-session"));
        return NULL;
    }
    SSLSetIOFuncs(tls->context, cli_read_from, cli_write_to);
    SSLSetConnection(tls->context, tls);
    SSLSetPeerDomainName(tls->context, args->host,
                         cellul.len(&(CatenaFinitaCfg){.src = args->host, .cap = CLI_PATH_MAX_LEN}));
    if (!args->verify)
    {
        SSLSetSessionOption(tls->context, kSSLSessionOptionBreakOnServerAuth, true);
    }
    for (;;)
    {
        const OSStatus status = SSLHandshake(tls->context);
        if (status == noErr)
        {
            return tls;
        }
        if ((status == errSSLServerAuthCompleted) && !args->verify)
        {
            continue;
        }
        if (status == errSSLWouldBlock)
        {
            mmgr_line_put(args->err_msg, cli_message("tls.handshake-too-long"));
        }
        else
        {
            EMBED_CALL(cli_status_err_write, TlsMacosCtx, .err_msg = args->err_msg, .status = status);
        }
        EMBED_CALL(cli_tls_out.close, CliTlsOutCfg, .tls = tls);
        return NULL;
    }
}

long long cli_tls_read(const CliTlsOutCfg *args)
{
    size_t processed = 0u;
    const OSStatus status = SSLRead(args->tls->context, args->out, (size_t)args->capacity, &processed);
    if ((status == noErr) || (status == errSSLClosedGraceful) || (status == errSSLClosedAbort) ||
        ((status == errSSLWouldBlock) && (processed > 0u)))
    {
        // a count read is below the capacity that the caller asked for
        return (long long)processed;
    }
    if (status == errSSLWouldBlock)
    {
        return CLI_SOCKET_WAITED;
    }
    EMBED_CALL(cli_status_err_write, TlsMacosCtx, .err_msg = args->err_msg, .status = status);
    return CLI_SOCKET_FAILED;
}

long long cli_tls_write(const CliTlsDataCfg *args)
{
    size_t processed = 0u;
    const OSStatus status = SSLWrite(args->tls->context, args->data, (size_t)args->size, &processed);
    if (status == noErr)
    {
        return (long long)processed;
    }
    EMBED_CALL(cli_status_err_write, TlsMacosCtx, .err_msg = args->err_msg, .status = status);
    return CLI_SOCKET_FAILED;
}

void cli_tls_close(const CliTlsOutCfg *args)
{
    SSLClose(args->tls->context);
    CFRelease(args->tls->context);
    EMBED_CALL(cli_tls_place.given, CliTlsPlaceCfg, .place = args->tls->place);
}
#endif
