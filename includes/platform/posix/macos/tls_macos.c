// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tls_macos.c: TLS through Secure Transport, which reads and writes the socket through the two calls passed it
#include "../../../../ui/cli/src/comms/tls.h"
#include "../../../../ui/cli/src/messages/messages.h"

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/SecureTransport.h>

struct CliTls
{
    int used;
    CliSocket *socket;
    SSLContextRef context;
};

static CliTls s_sessions[CLI_TLS_MAX];

long long cli_tls_write(const CliTlsDataCfg *args)
{
    embed_word processed = 0u;
    const OSStatus status = SSLWrite(args->tls->context, args->data, (embed_word)args->size, &processed);
    if (status == noErr)
    {
        return (long long)processed;
    }
    char shown[24];
    VerbaLinea shown_line = {shown, sizeof(shown), 0ULL};
    mmgr_line_decimal_signed(&shown_line, status);
    const char *const value = (mmgr_line_finish(&shown_line) != 0ULL) ? shown : "";
    cli_message_put(&(CliMessageCfg){.id = "tls.secure-transport-code",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"code"},
                                     .values = &value,
                                     .count = 1u});
    return CLI_SOCKET_FAILED;
}

void cli_tls_close(const CliTlsOutCfg *args)
{
    SSLClose(args->tls->context);
    CFRelease(args->tls->context);
    args->tls->used = 0;
}
#endif
