// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tls.h: a TLS client over a connected socket, through the system's own TLS. That is Schannel on Windows
// (platform/tls_windows.c), and Secure Transport on macOS (platform/tls_macos.c). On Linux and the other Unix systems,
// it is the system's libssl, found as it runs (platform/tls_libssl.c). The CLI links nothing of TLS from outside the
// system. The system checks the peer's certificate against the roots that it trusts and against the host's name. The
// caller can request no check.
//
// Schannel gets the credentials of TLS 1.2 and before, which every server still supports. The library libssl supports
// TLS 1.3 as well
#ifndef TLS_H
#define TLS_H
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CliTlsCfg CliTlsCfg;
typedef struct CliTlsOutCfg CliTlsOutCfg;
typedef struct CliTlsDataCfg CliTlsDataCfg;
typedef struct CliTlsPlaceCfg CliTlsPlaceCfg;

// the max sessions open at once, a power of two for the ring of their places
#define CLI_TLS_MAX 32u

// A TLS session over a socket: what the call writes to it goes out sealed, and each read opens what came
typedef struct CliTls CliTls;

// TLS opened to `host` over `socket`, which the session uses until it closes. The system checks the peer's certificate
// where `verify` is 1. The session, or NULL with why given
CliTls *cli_tls_connect(const CliTlsCfg *args);
// what came, opened, at max `capacity` bytes into `out`. Its count, or 0 where the peer closed. CLI_SOCKET_WAITED where
// the wait ran out, and CLI_SOCKET_FAILED with why given
long long cli_tls_read(const CliTlsOutCfg *args);
// `size` bytes of `data` written sealed: the bytes taken, which may be fewer, or CLI_SOCKET_FAILED with why given
long long cli_tls_write(const CliTlsDataCfg *args);
// `size` bytes written sealed whole: 1, or 0 with why given
int cli_tls_on_write(const CliTlsDataCfg *args);
// the session closed and its capacity given back; the socket stays the caller's
void cli_tls_close(const CliTlsOutCfg *args);

// A place of the sessions taken for a session that opens. The sessions' records lie in `records`, `record_bytes` each,
// one for each place. The index of the place, or CLI_TLS_MAX where a session holds each place (tls.c)
unsigned int cli_tls_place_taken(const CliTlsPlaceCfg *args);
// the place `place` given back as its session closes (tls.c)
void cli_tls_place_given(const CliTlsPlaceCfg *args);

struct CliTlsPlaceCfg
{
    unsigned char *records;
    unsigned long long record_bytes;
    unsigned int place;
};

struct CliTlsCfg
{
    CliSocket *socket;
    const char *host;
    int verify;
    VerbaLinea *err_msg;
};

struct CliTlsOutCfg
{
    VerbaLinea *err_msg;
    CliTls *tls;
    void *out;
    unsigned long long capacity;
};

struct CliTlsDataCfg
{
    VerbaLinea *err_msg;
    CliTls *tls;
    const void *data;
    unsigned long long size;
};

typedef struct
{
    CliTls *(*connect)(const CliTlsCfg *args);
} CliTlsNs;
EMBED_TABLE_LAYOUT(CliTlsNs, connect);
EMBED_TABLE_STORAGE CliTlsNs cli_tls_table EMBED_UNUSED = {
    .connect = cli_tls_connect,
};

typedef struct
{
    long long (*read)(const CliTlsOutCfg *args);
    void (*close)(const CliTlsOutCfg *args);
} CliTlsOutNs;
EMBED_TABLE_LAYOUT(CliTlsOutNs, read, close);
EMBED_TABLE_STORAGE CliTlsOutNs cli_tls_out EMBED_UNUSED = {
    .read = cli_tls_read,
    .close = cli_tls_close,
};

typedef struct
{
    unsigned int (*taken)(const CliTlsPlaceCfg *args);
    void (*given)(const CliTlsPlaceCfg *args);
} CliTlsPlaceNs;
EMBED_TABLE_LAYOUT(CliTlsPlaceNs, taken, given);
EMBED_TABLE_STORAGE CliTlsPlaceNs cli_tls_place EMBED_UNUSED = {
    .taken = cli_tls_place_taken,
    .given = cli_tls_place_given,
};

typedef struct
{
    long long (*write)(const CliTlsDataCfg *args);
    int (*written)(const CliTlsDataCfg *args);
} CliTlsDataNs;
EMBED_TABLE_LAYOUT(CliTlsDataNs, write, written);
EMBED_TABLE_STORAGE CliTlsDataNs cli_tls_data EMBED_UNUSED = {
    .write = cli_tls_write,
    .written = cli_tls_on_write,
};

#endif
