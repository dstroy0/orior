// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tls_macos.c: TLS through Secure Transport, which reads and writes the socket through the two calls passed it
#include "../../../base/system_calls/system_calls.h"
#include "../../../network/tls/tls.h"
#include "../../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/SecureTransport.h>

struct Tls
{
    unsigned int place;
    Socket *socket;
    SSLContextRef context;
};

// the sessions, one for each place of tls.c
static Tls s_sessions[TLS_MAX];

typedef struct
{
    VerbaLinea *err_msg;
    OSStatus status;
} TlsMacosCtx;
// a status of Secure Transport written as its number into `err_msg`
EMBED_INLINE void status_err_write(const TlsMacosCtx *args)
{
    char shown[24];
    VerbaLinea shown_line = {shown, EMBED_SIZEOF(shown), 0ULL};
    mmgr_line_decimal_signed(&shown_line, args->status);
    const char *const value = (mmgr_line_finish(&shown_line) != 0ULL) ? shown : "";
    command_line_message_put(&(MessageCfg){.id = "tls.secure-transport-code",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"code"},
                                           .values = &value,
                                           .count = 1u});
}

// what came, read for Secure Transport, all that it asked for where it came. Closed where the peer closed, and
// would-block where the wait ran out
static OSStatus platform_read_from(SSLConnectionRef connection, void *data, embed_size *length)
{
    const Tls *const tls = (const Tls *)connection;
    const embed_word wanted = *length;
    embed_word got = 0u;
    OSStatus status = noErr;
    while (got < wanted)
    {
        const long long read = EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = tls->socket,
                                          .bytes_out = (unsigned char *)data + got, .capacity = wanted - got);
        if (read > 0LL)
        {
            // a count read is below what Secure Transport asked for
            got += (embed_word)read;
            continue;
        }
        status = (read == SOCKET_CLOSED)   ? errSSLClosedGraceful
                 : (read == SOCKET_WAITED) ? errSSLWouldBlock
                                           : errSSLClosedAbort;
        break;
    }
    *length = got;
    return status;
}

static OSStatus write_to(SSLConnectionRef connection, const void *data, embed_size *length)
{
    const Tls *const tls = (const Tls *)connection;
    if (EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = tls->socket, .bytes = data, .size = *length))
    {
        return noErr;
    }
    *length = 0u;
    return errSSLClosedAbort;
}

Tls *tls_connect(const TlsCfg *args)
{
    const unsigned int place = EMBED_CALL(tls_place.taken, TlsPlaceCfg, .records = (unsigned char *)s_sessions,
                                          .record_bytes = EMBED_SIZEOF(s_sessions[0]));
    if (place >= TLS_MAX)
    {
        mmgr_line_put(args->err_msg, command_line_message("tls.too-many-sessions"));
        return EMBED_NULL;
    }
    Tls *const tls = &s_sessions[place];
    tls->place = place;
    tls->socket = args->socket;
    tls->context = SSLCreateContext(EMBED_NULL, kSSLClientSide, kSSLStreamType);
    if (tls->context == EMBED_NULL)
    {
        EMBED_CALL(tls_place.given, TlsPlaceCfg, .place = place);
        mmgr_line_put(args->err_msg, command_line_message("tls.secure-transport-no-session"));
        return EMBED_NULL;
    }
    SSLSetIOFuncs(tls->context, platform_read_from, write_to);
    SSLSetConnection(tls->context, tls);
    SSLSetPeerDomainName(tls->context, args->host,
                         cellul.len(&(CatenaFinitaCfg){.src = args->host, .cap = PATH_MAX_LEN}));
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
            mmgr_line_put(args->err_msg, command_line_message("tls.handshake-too-long"));
        }
        else
        {
            EMBED_CALL(status_err_write, TlsMacosCtx, .err_msg = args->err_msg, .status = status);
        }
        EMBED_CALL(tls_out.close, TlsOutCfg, .tls = tls);
        return EMBED_NULL;
    }
}

long long tls_read(const TlsOutCfg *args)
{
    embed_size processed = 0u;
    const OSStatus status = SSLRead(args->tls->context, args->out, (embed_word)args->capacity, &processed);
    if ((status == noErr) || (status == errSSLClosedGraceful) || (status == errSSLClosedAbort) ||
        ((status == errSSLWouldBlock) && (processed > 0u)))
    {
        // a count read is below the capacity that the caller asked for
        return (long long)processed;
    }
    if (status == errSSLWouldBlock)
    {
        return SOCKET_WAITED;
    }
    EMBED_CALL(status_err_write, TlsMacosCtx, .err_msg = args->err_msg, .status = status);
    return SOCKET_FAILED;
}

long long tls_write(const TlsDataCfg *args)
{
    embed_size processed = 0u;
    const OSStatus status = SSLWrite(args->tls->context, args->data, (embed_word)args->size, &processed);
    if (status == noErr)
    {
        return (long long)processed;
    }
    EMBED_CALL(status_err_write, TlsMacosCtx, .err_msg = args->err_msg, .status = status);
    return SOCKET_FAILED;
}

void tls_close(const TlsOutCfg *args)
{
    SSLClose(args->tls->context);
    CFRelease(args->tls->context);
    EMBED_CALL(tls_place.given, TlsPlaceCfg, .place = args->tls->place);
}
#endif
