// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// net.h: each address that the program reaches over the network, asked for here first (net.c). The program reaches one
// only for what the reader asked of it. That is a request sent, a database connected, or a repository pulled or pushed.
// It is also a machine linked or deployed to, settings carried, and an error report that the reader let file on its
// own.
//
// The setting `network`, `off`, blocks orior from the network entirely. Then the call refuses each reach, and tells
// what it was for. The call logs each reached address in `network.jsonl` in orior's own folder, with when and what for,
// the last 1000 of them, and Network lists them. This machine's own addresses are no part of the network, and the call
// neither blocks nor logs them.
#ifndef NET_H
#define NET_H
#include "../../base/system_calls/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct NetAddressCfg NetAddressCfg;
typedef struct NetAddressHostCfg NetAddressHostCfg;
typedef struct NetMaxCfg NetMaxCfg;
typedef struct NetCfg NetCfg;
typedef struct NetHostCfg NetHostCfg;

// the program blocked from the network, or let on, as the window's setting says
void net_disable(const NetCfg *args);
// whether the program is off the network: as the window set it, or as settings.json says where the window did not set
// it
int net_is_disable(void);
// the host of `address` into `host`, sized for PATH_MAX_LEN: a URL's, an ssh address's after its user, or the
// address itself, without a port
void net_host_get(const NetAddressHostCfg *args);
// whether `host` is this machine's own
int net_local(const NetHostCfg *args);
// whether `address` is a folder or a file of this machine's, as a repository's remote may be
int net_path(const NetAddressCfg *args);
// `address`, asked for a reach for `purpose`. 1 where the reach may go, with a log entry where the program is on the
// network. 0 with why where the program is off it. This machine's own addresses and paths may go, with no log entry
int net_reach(const NetAddressCfg *args);
struct NetAddressCfg
{
    const char *address;
    const char *purpose;
    VerbaLinea *err_msg;
};

struct NetAddressHostCfg
{
    const char *address;
    char *host;
};

struct NetMaxCfg
{
    unsigned int max;
    VerbaLinea *out;
};

struct NetCfg
{
    int off;
};

struct NetHostCfg
{
    const char *host_read;
};

typedef struct
{
    void (*disable)(const NetCfg *args);
} NetNs;
EMBED_TABLE_LAYOUT(NetNs, disable);
EMBED_TABLE_STORAGE NetNs machine_net EMBED_UNUSED = {
    .disable = net_disable,
};

typedef struct
{
    void (*host_get)(const NetAddressHostCfg *args);
} NetAddressHostNs;
EMBED_TABLE_LAYOUT(NetAddressHostNs, host_get);
EMBED_TABLE_STORAGE NetAddressHostNs net_address_host EMBED_UNUSED = {
    .host_get = net_host_get,
};

typedef struct
{
    int (*local)(const NetHostCfg *args);
} NetHostNs;
EMBED_TABLE_LAYOUT(NetHostNs, local);
EMBED_TABLE_STORAGE NetHostNs net_host EMBED_UNUSED = {
    .local = net_local,
};

typedef struct
{
    int (*path)(const NetAddressCfg *args);
    int (*reach)(const NetAddressCfg *args);
} NetAddressNs;
EMBED_TABLE_LAYOUT(NetAddressNs, path, reach);
EMBED_TABLE_STORAGE NetAddressNs net_address EMBED_UNUSED = {
    .path = net_path,
    .reach = net_reach,
};

#endif
