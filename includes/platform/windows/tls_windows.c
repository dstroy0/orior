// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tls_windows.c: TLS through Schannel: the handshake's tokens carried over the socket, and each record sealed and
// opened by the system
#include "../../base/system_calls/system_calls.h"
#include "../../network/tls/tls.h"
#include "../../text/messages/messages.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#define SECURITY_WIN32
#include <winsock2.h>

#include <windows.h>

#include <schannel.h>
#include <security.h>

#if (defined(_WIN32))
struct Tls
{
    unsigned int place;
    Socket *socket;
    CredHandle credential;
    CtxtHandle context;
    SecPkgContext_StreamSizes sizes;
    unsigned char *sealed;
    unsigned long sealed_size;
    unsigned long sealed_capacity;
    unsigned char *plain;
    unsigned long long plain_size;
    unsigned long long plain_capacity;
    unsigned char *message;
    unsigned long long message_capacity;
    int ended;
};
#endif
// the bytes that a session buffers through its handshake, of what came and the session did not open yet. The
// protocol sets no bound on the tokens of the handshake. After the handshake gives the largest record of the session,
// one record stores three cells. They hold what came, what the session opened, and what it sealed to send
#define SEALED_BYTES (1u << 17u)

// The sessions, one for each place of tls.c. The cells of a session come from the persistent tier. A session outlives
// the call that opens it, and its reads and writes are calls of their own
static Tls s_sessions[TLS_MAX];

typedef struct
{
#if (defined(_WIN32))
    VerbaLinea *err_msg;
    SECURITY_STATUS status;
    Tls *tls;
    unsigned long extra_len;
    const char *host;
    SecBuffer *buffers;
#endif
} TlsWindowsCtx;
// What a status Schannel gives means, in words where it is one a reader meets
EMBED_INLINE void status_err_write(const TlsWindowsCtx *args)
{
    // the call reads a status as its bit pattern
    const unsigned long code = (unsigned long)args->status;
    const char *reason = "tls.schannel-code";
    switch (code)
    {
    case 0x80090325UL:
        reason = "tls.certificate-untrusted";
        break;
    case 0x80090322UL:
        reason = "tls.certificate-wrong-host";
        break;
    case 0x80090328UL:
        reason = "tls.certificate-expired";
        break;
    case 0x80090331UL:
        reason = "tls.no-common-version";
        break;
    case 0x80090326UL:
        reason = "tls.message-not-allowed";
        break;
    case 0x80090327UL:
        reason = "tls.certificate-unreadable";
        break;
    default:
        break;
    }
    char hex[16];
    VerbaLinea hex_line = {hex, EMBED_SIZEOF(hex), 0ULL};
    mmgr_line_hex(&hex_line, code, 8u);
    const char *const value = (mmgr_line_finish(&hex_line) != 0ULL) ? hex : "";
    command_line_message_put(&(MessageCfg){
        .id = reason, .out = args->err_msg, .names = (const char *const[]){"code"}, .values = &value, .count = 1u});
}

// more of what came read onto the sealed bytes: the count, 0 where the peer closed or the cell is full
EMBED_INLINE long long platform_fill(const TlsWindowsCtx *args)
{
    const long long read = EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = args->tls->socket,
                                      .bytes_out = args->tls->sealed + args->tls->sealed_size,
                                      .capacity = args->tls->sealed_capacity - args->tls->sealed_size);
    // a count read is below the cell's capacity, which an unsigned long counts
    args->tls->sealed_size += (read > 0LL) ? (unsigned long)read : 0UL;
    return read;
}

// the last `extra_len` sealed bytes moved to the front, and the rest let go
EMBED_INLINE void extra_save(const TlsWindowsCtx *args)
{
    if ((args->extra_len > 0UL) && (args->extra_len < args->tls->sealed_size))
    {
        memor.move_down(&(MemoriaCfg){.dst = args->tls->sealed,
                                      .src = args->tls->sealed + (args->tls->sealed_size - args->extra_len),
                                      .bytes = args->extra_len});
    }
    args->tls->sealed_size = args->extra_len;
}

EMBED_INLINE int handshake(const TlsWindowsCtx *args)
{
    wchar_t target[PATH_MAX_LEN];
    if (MultiByteToWideChar(CP_UTF8, 0, args->host, -1, target, PATH_MAX_LEN) == 0)
    {
        mmgr_line_put(args->err_msg, command_line_message("tls.host-name-too-long"));
        return 0;
    }
    const unsigned long wanted = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY |
                                 ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM | ISC_REQ_EXTENDED_ERROR;
    int first = 1;
    for (;;)
    {
        SecBuffer input[2] = {{args->tls->sealed_size, SECBUFFER_TOKEN, args->tls->sealed},
                              {0UL, SECBUFFER_EMPTY, EMBED_NULL}};
        SecBuffer output[1] = {{0UL, SECBUFFER_TOKEN, EMBED_NULL}};
        SecBufferDesc input_list = {SECBUFFER_VERSION, 2UL, input};
        SecBufferDesc output_list = {SECBUFFER_VERSION, 1UL, output};
        unsigned long given = 0UL;
        const SECURITY_STATUS status = InitializeSecurityContextW(
            &args->tls->credential, first ? EMBED_NULL : &args->tls->context, target, wanted, 0UL, 0UL,
            first ? EMBED_NULL : &input_list, 0UL, &args->tls->context, &output_list, &given, EMBED_NULL);
        first = 0;
        if (output[0].pvBuffer != EMBED_NULL)
        {
            const int sent = (output[0].cbBuffer == 0UL) ||
                             EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->tls->socket,
                                        .bytes = output[0].pvBuffer, .size = output[0].cbBuffer);
            FreeContextBuffer(output[0].pvBuffer);
            if (!sent)
            {
                mmgr_line_put(args->err_msg, command_line_message("tls.handshake-write-failed"));
                return 0;
            }
        }
        const unsigned long extra = (input[1].BufferType == SECBUFFER_EXTRA) ? input[1].cbBuffer : 0UL;
        if (status == SEC_E_OK)
        {
            EMBED_CALL(extra_save, TlsWindowsCtx, .tls = args->tls, .extra_len = extra);
            return 1;
        }
        if (status == SEC_I_INCOMPLETE_CREDENTIALS)
        {
            continue;
        }
        if ((status == SEC_I_CONTINUE_NEEDED) || (status == SEC_E_INCOMPLETE_MESSAGE))
        {
            if (status == SEC_I_CONTINUE_NEEDED)
            {
                EMBED_CALL(extra_save, TlsWindowsCtx, .tls = args->tls, .extra_len = extra);
            }
            if (((status == SEC_E_INCOMPLETE_MESSAGE) || (args->tls->sealed_size == 0UL)) &&
                (platform_fill(args) <= 0LL))
            {
                mmgr_line_put(args->err_msg, command_line_message("tls.handshake-closed"));
                return 0;
            }
            continue;
        }
        EMBED_CALL(status_err_write, TlsWindowsCtx, .err_msg = args->err_msg, .status = status);
        return 0;
    }
}

// the session's cells sized to its largest record once the handshake gives it, with what came past the handshake
// kept. 1, or 0 where the pool refuses a cell
EMBED_INLINE int records_reserve(const TlsWindowsCtx *args)
{
    const unsigned long record =
        args->tls->sizes.cbHeader + args->tls->sizes.cbMaximumMessage + args->tls->sizes.cbTrailer;
    const unsigned long sealed_capacity = (record > args->tls->sealed_size) ? record : args->tls->sealed_size;
    // The cells last until the session ends, past this call: the persistent tier
    unsigned char *const sealed = g_platform_guard->persistent_buf_alloc(sealed_capacity, g_tls_owner);
    args->tls->plain = g_platform_guard->persistent_buf_alloc(args->tls->sizes.cbMaximumMessage, g_tls_owner);
    args->tls->plain_capacity = (args->tls->plain != EMBED_NULL) ? args->tls->sizes.cbMaximumMessage : 0ULL;
    args->tls->message = g_platform_guard->persistent_buf_alloc(record, g_tls_owner);
    args->tls->message_capacity = (args->tls->message != EMBED_NULL) ? record : 0ULL;
    if (sealed == EMBED_NULL)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = sealed, .src = args->tls->sealed, .bytes = args->tls->sealed_size});
    g_platform_guard->buf_release(args->tls->sealed, g_tls_owner);
    args->tls->sealed = sealed;
    args->tls->sealed_capacity = sealed_capacity;
    return (args->tls->plain != EMBED_NULL) && (args->tls->message != EMBED_NULL);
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
    memor.set(&(MemoriaCfg){.dst = tls, .val = 0, .bytes = EMBED_SIZEOF(*tls)});
    tls->place = place;
    tls->socket = args->socket;
    SCHANNEL_CRED credentials;
    memor.set(&(MemoriaCfg){.dst = &credentials, .val = 0, .bytes = EMBED_SIZEOF(credentials)});
    credentials.dwVersion = SCHANNEL_CRED_VERSION;
    credentials.dwFlags = SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO |
                          (args->verify ? SCH_CRED_AUTO_CRED_VALIDATION : SCH_CRED_MANUAL_CRED_VALIDATION);
    SECURITY_STATUS status =
        AcquireCredentialsHandleW(EMBED_NULL, (LPWSTR)UNISP_NAME_W, SECPKG_CRED_OUTBOUND, EMBED_NULL, &credentials,
                                  EMBED_NULL, EMBED_NULL, &tls->credential, EMBED_NULL);
    if (status != SEC_E_OK)
    {
        EMBED_CALL(status_err_write, TlsWindowsCtx, .err_msg = args->err_msg, .status = status);
        EMBED_CALL(tls_place.given, TlsPlaceCfg, .place = place);
        return EMBED_NULL;
    }
    // The cell lasts until the session ends, past this call: the persistent tier
    tls->sealed = g_platform_guard->persistent_buf_alloc(SEALED_BYTES, g_tls_owner);
    if (tls->sealed == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("tls.handshake-not-stored"));
        EMBED_CALL(tls_out.close, TlsOutCfg, .tls = tls);
        return EMBED_NULL;
    }
    tls->sealed_capacity = SEALED_BYTES;
    if (!EMBED_CALL(handshake, TlsWindowsCtx, .tls = tls, .host = args->host, .err_msg = args->err_msg))
    {
        EMBED_CALL(tls_out.close, TlsOutCfg, .tls = tls);
        return EMBED_NULL;
    }
    status = QueryContextAttributesW(&tls->context, SECPKG_ATTR_STREAM_SIZES, &tls->sizes);
    if (status != SEC_E_OK)
    {
        EMBED_CALL(status_err_write, TlsWindowsCtx, .err_msg = args->err_msg, .status = status);
        EMBED_CALL(tls_out.close, TlsOutCfg, .tls = tls);
        return EMBED_NULL;
    }
    if (!EMBED_CALL(records_reserve, TlsWindowsCtx, .tls = tls))
    {
        mmgr_line_put(args->err_msg, command_line_message("tls.records-not-stored"));
        EMBED_CALL(tls_out.close, TlsOutCfg, .tls = tls);
        return EMBED_NULL;
    }
    return tls;
}

// the opened bytes of each part of a record that came, put after those that the session holds. Also the bytes that
// came past the record, which the next read opens
EMBED_INLINE void opened_kept(const TlsWindowsCtx *args)
{
    const SecBuffer *const buffers = args->buffers;
    unsigned long extra = 0UL;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if ((buffers[at].BufferType == SECBUFFER_DATA) && (buffers[at].cbBuffer > 0UL) &&
            ((args->tls->plain_size + buffers[at].cbBuffer) <= args->tls->plain_capacity))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->tls->plain + args->tls->plain_size,
                                    .src = buffers[at].pvBuffer,
                                    .bytes = buffers[at].cbBuffer});
            args->tls->plain_size += buffers[at].cbBuffer;
        }
        extra = ((buffers[at].BufferType == SECBUFFER_EXTRA) && (extra == 0UL)) ? buffers[at].cbBuffer : extra;
    }
    EMBED_CALL(extra_save, TlsWindowsCtx, .tls = args->tls, .extra_len = extra);
}

long long tls_read(const TlsOutCfg *args)
{
    while ((args->tls->plain_size == 0ULL) && !args->tls->ended)
    {
        if (args->tls->sealed_size == 0UL)
        {
            const long long read = EMBED_CALL(platform_fill, TlsWindowsCtx, .tls = args->tls);
            if (read == SOCKET_WAITED)
            {
                return SOCKET_WAITED;
            }
            if (read <= 0LL)
            {
                args->tls->ended = 1;
                break;
            }
        }
        SecBuffer buffers[4] = {{args->tls->sealed_size, SECBUFFER_DATA, args->tls->sealed},
                                {0UL, SECBUFFER_EMPTY, EMBED_NULL},
                                {0UL, SECBUFFER_EMPTY, EMBED_NULL},
                                {0UL, SECBUFFER_EMPTY, EMBED_NULL}};
        SecBufferDesc list = {SECBUFFER_VERSION, 4UL, buffers};
        const SECURITY_STATUS status = DecryptMessage(&args->tls->context, &list, 0UL, EMBED_NULL);
        if ((status == SEC_E_OK) || (status == SEC_I_RENEGOTIATE))
        {
            EMBED_CALL(opened_kept, TlsWindowsCtx, .tls = args->tls, .buffers = buffers);
            if ((status == SEC_I_RENEGOTIATE) && (args->tls->plain_size == 0ULL))
            {
                mmgr_line_put(args->err_msg, command_line_message("tls.renegotiate"));
                return SOCKET_FAILED;
            }
        }
        else if (status == SEC_E_INCOMPLETE_MESSAGE)
        {
            const long long read = EMBED_CALL(platform_fill, TlsWindowsCtx, .tls = args->tls);
            if (read == SOCKET_WAITED)
            {
                return SOCKET_WAITED;
            }
            args->tls->ended = (read <= 0LL);
        }
        else if (status == SEC_I_CONTEXT_EXPIRED)
        {
            args->tls->ended = 1;
        }
        else
        {
            EMBED_CALL(status_err_write, TlsWindowsCtx, .err_msg = args->err_msg, .status = status);
            return SOCKET_FAILED;
        }
    }
    const unsigned long long taken = (args->capacity < args->tls->plain_size) ? args->capacity : args->tls->plain_size;
    memor.cpy(&(MemoriaCfg){.dst = args->out, .src = args->tls->plain, .bytes = taken});
    if (taken < args->tls->plain_size)
    {
        memor.move_down(&(MemoriaCfg){
            .dst = args->tls->plain, .src = args->tls->plain + taken, .bytes = args->tls->plain_size - taken});
    }
    args->tls->plain_size -= taken;
    // a count opened is below the capacity that a session has
    return (long long)taken;
}

long long tls_write(const TlsDataCfg *args)
{
    const unsigned long header = args->tls->sizes.cbHeader;
    const unsigned long trailer = args->tls->sizes.cbTrailer;
    const unsigned long max = args->tls->sizes.cbMaximumMessage;
    const unsigned long part = (args->size < max) ? (unsigned long)args->size : max;
    if ((header + part + trailer) > args->tls->message_capacity)
    {
        mmgr_line_put(args->err_msg, command_line_message("tls.record-too-large"));
        return SOCKET_FAILED;
    }
    unsigned char *const message = args->tls->message;
    memor.cpy(&(MemoriaCfg){.dst = message + header, .src = args->data, .bytes = part});
    SecBuffer buffers[4] = {{header, SECBUFFER_STREAM_HEADER, message},
                            {part, SECBUFFER_DATA, message + header},
                            {trailer, SECBUFFER_STREAM_TRAILER, message + header + part},
                            {0UL, SECBUFFER_EMPTY, EMBED_NULL}};
    SecBufferDesc list = {SECBUFFER_VERSION, 4UL, buffers};
    const SECURITY_STATUS status = EncryptMessage(&args->tls->context, 0UL, &list, 0UL);
    const int sent =
        (status == SEC_E_OK) &&
        EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->tls->socket, .bytes = message,
                   .size = (unsigned long long)buffers[0].cbBuffer + buffers[1].cbBuffer + buffers[2].cbBuffer);
    if (status != SEC_E_OK)
    {
        EMBED_CALL(status_err_write, TlsWindowsCtx, .err_msg = args->err_msg, .status = status);
        return SOCKET_FAILED;
    }
    if (!sent)
    {
        mmgr_line_put(args->err_msg, command_line_message("tls.write-failed"));
        return SOCKET_FAILED;
    }
    return (long long)part;
}

void tls_close(const TlsOutCfg *args)
{
    DeleteSecurityContext(&args->tls->context);
    FreeCredentialsHandle(&args->tls->credential);
    // what came and went in the clear, which the pool would leave as it is
    if (args->tls->plain != EMBED_NULL)
    {
        mmgr_buf_zero(args->tls->plain, args->tls->plain_capacity);
    }
    if (args->tls->message != EMBED_NULL)
    {
        mmgr_buf_zero(args->tls->message, args->tls->message_capacity);
    }
    g_platform_guard->buf_release(args->tls->sealed, g_tls_owner);
    g_platform_guard->buf_release(args->tls->plain, g_tls_owner);
    g_platform_guard->buf_release(args->tls->message, g_tls_owner);
    args->tls->sealed = EMBED_NULL;
    args->tls->plain = EMBED_NULL;
    args->tls->message = EMBED_NULL;
    EMBED_CALL(tls_place.given, TlsPlaceCfg, .place = args->tls->place);
}
#endif
