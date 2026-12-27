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
#include "../../base/system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct TlsCfg TlsCfg;
typedef struct TlsOutCfg TlsOutCfg;
typedef struct TlsDataCfg TlsDataCfg;
typedef struct TlsPlaceCfg TlsPlaceCfg;

// the max sessions open at once, a power of two for the ring of their places
#define TLS_MAX 32u

// A TLS session over a socket: what the call writes to it goes out sealed, and each read opens what came
typedef struct Tls Tls;

// TLS opened to `host` over `socket`, which the session uses until it closes. The system checks the peer's certificate
// where `verify` is 1. The session, or EMBED_NULL with why given
Tls *tls_connect(const TlsCfg *args);
// what came, opened, at max `capacity` bytes into `out`. Its count, or 0 where the peer closed. SOCKET_WAITED where
// the wait ran out, and SOCKET_FAILED with why given
long long tls_read(const TlsOutCfg *args);
// `size` bytes of `data` written sealed: the bytes taken, which may be fewer, or SOCKET_FAILED with why given
long long tls_write(const TlsDataCfg *args);
// `size` bytes written sealed whole: 1, or 0 with why given
int tls_on_write(const TlsDataCfg *args);
// the session closed and its capacity given back; the socket stays the caller's
void tls_close(const TlsOutCfg *args);

// A place of the sessions taken for a session that opens. The sessions' records lie in `records`, `record_bytes` each,
// one for each place. The index of the place, or TLS_MAX where a session holds each place (tls.c)
unsigned int tls_place_taken(const TlsPlaceCfg *args);
// the place `place` given back as its session closes (tls.c)
void tls_place_given(const TlsPlaceCfg *args);

struct TlsPlaceCfg
{
    unsigned char *records;
    unsigned long long record_bytes;
    unsigned int place;
};

struct TlsCfg
{
    Socket *socket;
    const char *host;
    int verify;
    VerbaLinea *err_msg;
};

struct TlsOutCfg
{
    VerbaLinea *err_msg;
    Tls *tls;
    void *out;
    unsigned long long capacity;
};

struct TlsDataCfg
{
    VerbaLinea *err_msg;
    Tls *tls;
    const void *data;
    unsigned long long size;
};

typedef struct
{
    Tls *(*connect)(const TlsCfg *args);
} TlsNs;
EMBED_TABLE_LAYOUT(TlsNs, connect);
EMBED_TABLE_STORAGE TlsNs tls_table EMBED_UNUSED = {
    .connect = tls_connect,
};

typedef struct
{
    long long (*read)(const TlsOutCfg *args);
    void (*close)(const TlsOutCfg *args);
} TlsOutNs;
EMBED_TABLE_LAYOUT(TlsOutNs, read, close);
EMBED_TABLE_STORAGE TlsOutNs tls_out EMBED_UNUSED = {
    .read = tls_read,
    .close = tls_close,
};

typedef struct
{
    unsigned int (*taken)(const TlsPlaceCfg *args);
    void (*given)(const TlsPlaceCfg *args);
} TlsPlaceNs;
EMBED_TABLE_LAYOUT(TlsPlaceNs, taken, given);
EMBED_TABLE_STORAGE TlsPlaceNs tls_place EMBED_UNUSED = {
    .taken = tls_place_taken,
    .given = tls_place_given,
};

typedef struct
{
    long long (*write)(const TlsDataCfg *args);
    int (*written)(const TlsDataCfg *args);
} TlsDataNs;
EMBED_TABLE_LAYOUT(TlsDataNs, write, written);
EMBED_TABLE_STORAGE TlsDataNs tls_data EMBED_UNUSED = {
    .write = tls_write,
    .written = tls_on_write,
};

#endif
