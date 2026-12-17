// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tls_libssl.c: TLS through the system's libssl on Linux and the other Unix systems. The program finds the calls in
// the library as it runs, and the build links none of it
#include "../../../../ui/cli/src/command_line/job_ring.h"
#include "../../../../ui/cli/src/comms/tls.h"
#include "../../../messages/messages.h"
#include "memoria_operor/memoria_operor.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "../../../system_calls/system_calls.h"

#if !defined(_WIN32) && !defined(__APPLE__)
#include "../posix_kernel.h"

#if (!defined(_WIN32) && !defined(__APPLE__))
struct CliTls
{
    unsigned int place;
    CliSocket *socket;
    void *context;
    void *ssl;
};
#endif
// the values that impero passes to the calls of libssl. First the load of the error strings and ciphers of the
// library. Then the name of a host as the SSL_ctrl that sets the server name. Last, the option that reads an end with
// no close as an end, and what SSL_get_error returns
#define CLI_SSL_NOW 2

#define CLI_SSL_SET_HOST_NAME 55

#define CLI_SSL_IGNORE_UNEXPECTED_EOF (1ULL << 7u)

#define CLI_SSL_WANT_READ 2

#define CLI_SSL_WANT_WRITE 3

#define CLI_SSL_SYSCALL 5

#define CLI_SSL_ZERO_RETURN 6

// The calls of libssl impero makes, found in the system's libssl as it runs; `set_options` and `verify_text` may be
// none
typedef struct
{
    int (*init)(unsigned long long options, const void *settings);
    const void *(*client_method)(void);
    void *(*context_new)(const void *method);
    void (*context_free)(void *context);
    int (*default_paths)(void *context);
    void (*set_verify)(void *context, int mode, const void *callback);
    unsigned long long (*set_options)(void *context, unsigned long long options);
    void *(*new_session)(void *context);
    void (*free_session)(void *ssl);
    int (*set_fd)(void *ssl, int fd);
    long (*control)(void *ssl, int command, long larg, void *parg);
    int (*set_host)(void *ssl, const char *host);
    int (*connect)(void *ssl);
    int (*error)(const void *ssl, int returned);
    int (*read)(void *ssl, void *buffer, int length);
    int (*write)(void *ssl, const void *buffer, int length);
    int (*shutdown)(void *ssl);
    long (*verify_result)(const void *ssl);
    const char *(*verify_text)(long code);
} CliSsl;

// The sessions, one for each place of tls.c, and the calls of the library. Then whether the load looked for the
// library: 0 where it did not, 1 where it found the library whole, and -1 where it did not. Last, the call that it
// did not find. Only the job of the load writes them, and each session's open runs that job first
static CliTls s_sessions[CLI_TLS_MAX];
static CliSsl s_ssl;
static int s_loaded;
static char s_missing[CLI_NAME_MAX_LEN];
static CliJobRing s_load_jobs = CLI_JOB_RING_INIT(s_load_jobs);

typedef struct
{
#if (!defined(_WIN32) && !defined(__APPLE__))
    void *handle;
    const char *name;
    int needed;
    const char *host;
    const CliTls *tls;
    int returned;
    long long *result;
    VerbaLinea *err_msg;
#endif
} TlsLibsslCtx;
// a call found in the library: the address of a function, as the symbol gives it
EMBED_INLINE void *cli_on_find(const TlsLibsslCtx *args)
{
    void *const found = platform_library_symbol(args->handle, args->name);
    // the names of the calls are literals of this file, each shorter than CLI_NAME_MAX_LEN
    if ((found == NULL) && args->needed && (s_missing[0] == '\0'))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_missing, .src = args->name, .cap = sizeof(s_missing)});
    }
    return found;
}

// The library found and its calls read, as a job of the load, its result into the int at `context`. 1, or 0 where the
// library is not there or lacks a call
static void cli_load_job(void *context)
{
    int *const loaded = (int *)context;
    if (s_loaded != 0)
    {
        *loaded = (s_loaded > 0);
        return;
    }
    static const char *const s_names[3] = {"libssl.so.3", "libssl.so.1.1", "libssl.so"};
    void *handle = NULL;
    for (unsigned int at = 0u; (handle == NULL) && (at < 3u); at += 1u)
    {
        handle = platform_library_opened(s_names[at]);
    }
    if (handle == NULL)
    {
        s_loaded = -1;
        *loaded = 0;
        return;
    }
    // a symbol's address is the function's: POSIX gives the object pointers of dlsym as those of functions
    *(void **)&s_ssl.init =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "OPENSSL_init_ssl", .needed = 1);
    *(void **)&s_ssl.client_method =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "TLS_client_method", .needed = 1);
    *(void **)&s_ssl.context_new =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_CTX_new", .needed = 1);
    *(void **)&s_ssl.context_free =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_CTX_free", .needed = 1);
    *(void **)&s_ssl.default_paths = EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle,
                                                .name = "SSL_CTX_set_default_verify_paths", .needed = 1);
    *(void **)&s_ssl.set_verify =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_CTX_set_verify", .needed = 1);
    *(void **)&s_ssl.set_options =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_CTX_set_options", .needed = 0);
    *(void **)&s_ssl.new_session =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_new", .needed = 1);
    *(void **)&s_ssl.free_session =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_free", .needed = 1);
    *(void **)&s_ssl.set_fd =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_set_fd", .needed = 1);
    *(void **)&s_ssl.control = EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_ctrl", .needed = 1);
    *(void **)&s_ssl.set_host =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_set1_host", .needed = 1);
    *(void **)&s_ssl.connect =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_connect", .needed = 1);
    *(void **)&s_ssl.error =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_get_error", .needed = 1);
    *(void **)&s_ssl.read = EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_read", .needed = 1);
    *(void **)&s_ssl.write = EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_write", .needed = 1);
    *(void **)&s_ssl.shutdown =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_shutdown", .needed = 1);
    *(void **)&s_ssl.verify_result =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "SSL_get_verify_result", .needed = 1);
    *(void **)&s_ssl.verify_text =
        EMBED_CALL(cli_on_find, TlsLibsslCtx, .handle = handle, .name = "X509_verify_cert_error_string", .needed = 0);
    s_loaded = (s_missing[0] == '\0') ? 1 : -1;
    *loaded = (s_loaded > 0);
}

// whether `host` is an IP address. An IPv6 address holds a colon, and an IPv4 address holds only digits and dots
EMBED_INLINE int cli_address(const TlsLibsslCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->host, .cap = CLI_PATH_MAX_LEN});
    return (cellul.chr(&(CatenaFinitaCfg){.src = args->host, .cap = length, .byte = ':'}) != NULL) ||
           (cellul.span(&(CatenaFinitaCfg){.src = args->host, .cap = length, .other = "0123456789."}) == length);
}

// why the handshake failed: the check of the certificate where it failed, else the handshake
EMBED_INLINE void cli_handshake_err(const TlsLibsslCtx *args)
{
    const long code = s_ssl.verify_result(args->tls->ssl);
    if (code == 0L)
    {
        mmgr_line_put(args->err_msg, cli_message("tls.handshake-failed"));
        return;
    }
    if (s_ssl.verify_text != NULL)
    {
        const char *const value = s_ssl.verify_text(code);
        cli_message_put(&(CliMessageCfg){.id = "tls.certificate-check",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"reason"},
                                         .values = &value,
                                         .count = 1u});
        return;
    }
    char shown[24];
    VerbaLinea shown_line = {shown, sizeof(shown), 0ULL};
    mmgr_line_decimal_signed(&shown_line, code);
    const char *const value = (mmgr_line_finish(&shown_line) != 0ULL) ? shown : "";
    cli_message_put(&(CliMessageCfg){.id = "tls.certificate-did-not-check",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"code"},
                                     .values = &value,
                                     .count = 1u});
}

CliTls *cli_tls_connect(const CliTlsCfg *args)
{
    int loaded = 0;
    cli_job_ring_run(&s_load_jobs, cli_load_job, &loaded);
    if (!loaded)
    {
        const char *const value = s_missing;
        cli_message_put(&(CliMessageCfg){.id = (s_missing[0] != '\0') ? "tls.libssl-missing-call" : "tls.no-libssl",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = &value,
                                         .count = 1u});
        return NULL;
    }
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
    s_ssl.init(0ULL, NULL);
    tls->context = s_ssl.context_new(s_ssl.client_method());
    if (tls->context == NULL)
    {
        EMBED_CALL(cli_tls_place.given, CliTlsPlaceCfg, .place = place);
        mmgr_line_put(args->err_msg, cli_message("tls.libssl-no-context"));
        return NULL;
    }
    if (s_ssl.set_options != NULL)
    {
        s_ssl.set_options(tls->context, CLI_SSL_IGNORE_UNEXPECTED_EOF);
    }
    if (args->verify)
    {
        s_ssl.default_paths(tls->context);
    }
    s_ssl.set_verify(tls->context, args->verify ? 1 : 0, NULL);
    tls->ssl = s_ssl.new_session(tls->context);
    if (tls->ssl == NULL)
    {
        s_ssl.context_free(tls->context);
        EMBED_CALL(cli_tls_place.given, CliTlsPlaceCfg, .place = place);
        mmgr_line_put(args->err_msg, cli_message("tls.libssl-no-session"));
        return NULL;
    }
    // the socket's descriptor, which an int holds
    s_ssl.set_fd(tls->ssl, (int)(args->socket->handle - 1ULL));
    // SSL_ctrl takes the name in a buffer of its own
    char name[CLI_PATH_MAX_LEN];
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->host, .cap = sizeof(name)});
    if (name_length >= sizeof(name))
    {
        mmgr_line_put(args->err_msg, cli_message("tls.host-name-too-long"));
        EMBED_CALL(cli_tls_out.close, CliTlsOutCfg, .tls = tls);
        return NULL;
    }
    if (!EMBED_CALL(cli_address, TlsLibsslCtx, .host = args->host))
    {
        memor.cpy(&(MemoriaCfg){.dst = name, .src = args->host, .bytes = name_length + 1ULL});
        s_ssl.control(tls->ssl, CLI_SSL_SET_HOST_NAME, 0L, name);
    }
    if (args->verify)
    {
        s_ssl.set_host(tls->ssl, args->host);
    }
    if (s_ssl.connect(tls->ssl) != 1)
    {
        EMBED_CALL(cli_handshake_err, TlsLibsslCtx, .tls = tls, .err_msg = args->err_msg);
        EMBED_CALL(cli_tls_out.close, CliTlsOutCfg, .tls = tls);
        return NULL;
    }
    return tls;
}

// what a call that took nothing returns: 1 to try again, else its answer into `result`
EMBED_INLINE int cli_retry(const TlsLibsslCtx *args)
{
    long long *result = args->result;
    const int code = s_ssl.error(args->tls->ssl, args->returned);
    if ((code == CLI_SSL_WANT_READ) || (code == CLI_SSL_WANT_WRITE))
    {
        return 1;
    }
    if ((code == CLI_SSL_ZERO_RETURN) || ((code == CLI_SSL_SYSCALL) && (args->returned == 0)))
    {
        *result = 0LL;
        return 0;
    }
    // the kernel layer keeps the number of the last error of the thread, as errno holds it with a C library
    const int error = kernel_error_last();
    if ((code == CLI_SSL_SYSCALL) && ((error == KERNEL_EAGAIN) || (error == KERNEL_EWOULDBLOCK)))
    {
        *result = CLI_SOCKET_WAITED;
        return 0;
    }
    char shown[24];
    VerbaLinea shown_line = {shown, sizeof(shown), 0ULL};
    mmgr_line_decimal_signed(&shown_line, code);
    const char *const value = (mmgr_line_finish(&shown_line) != 0ULL) ? shown : "";
    cli_message_put(&(CliMessageCfg){.id = "tls.libssl-code",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"code"},
                                     .values = &value,
                                     .count = 1u});
    *result = CLI_SOCKET_FAILED;
    return 0;
}

long long cli_tls_read(const CliTlsOutCfg *args)
{
    // a piece is at max what an int counts
    const int piece = (int)((args->capacity < 0x7fffffffULL) ? args->capacity : 0x7fffffffULL);
    for (;;)
    {
        const int read = s_ssl.read(args->tls->ssl, args->out, piece);
        long long result = 0LL;
        if (read > 0)
        {
            return read;
        }
        if (!EMBED_CALL(cli_retry, TlsLibsslCtx, .tls = args->tls, .returned = read, .result = &result,
                        .err_msg = args->err_msg))
        {
            return result;
        }
    }
}

long long cli_tls_write(const CliTlsDataCfg *args)
{
    const int piece = (int)((args->size < 0x7fffffffULL) ? args->size : 0x7fffffffULL);
    for (;;)
    {
        const int written = s_ssl.write(args->tls->ssl, args->data, piece);
        long long result = 0LL;
        if (written > 0)
        {
            return written;
        }
        if (!EMBED_CALL(cli_retry, TlsLibsslCtx, .tls = args->tls, .returned = written, .result = &result,
                        .err_msg = args->err_msg))
        {
            return (result == 0LL) ? CLI_SOCKET_FAILED : result;
        }
    }
}

void cli_tls_close(const CliTlsOutCfg *args)
{
    s_ssl.shutdown(args->tls->ssl);
    s_ssl.free_session(args->tls->ssl);
    s_ssl.context_free(args->tls->context);
    EMBED_CALL(cli_tls_place.given, CliTlsPlaceCfg, .place = args->tls->place);
}
#endif
