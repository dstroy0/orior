// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// net.h: each address that impero reaches over the network, asked for here first (net.c). The program reaches one only
// for what the reader asked of it. That is a request sent, a database connected, or a repository pulled or pushed. It
// is also a machine linked or deployed to, settings carried, and an error report that the reader let file on its own.
//
// The setting `network`, `off`, blocks orior from the network entirely. Then the call refuses each reach, and tells
// what it was for. The call logs each reached address in `network.jsonl` in orior's own folder, with when and what for,
// the last 1000 of them, and Network lists them. This machine's own addresses are no part of the network, and the call
// neither blocks nor logs them.
#ifndef NET_H
#define NET_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliNetAddressCfg CliNetAddressCfg;
typedef struct CliNetAddressHostCfg CliNetAddressHostCfg;
typedef struct CliNetMaxCfg CliNetMaxCfg;
typedef struct CliNetCfg CliNetCfg;
typedef struct CliNetHostCfg CliNetHostCfg;

// impero blocked from the network, or let on, as the window's setting says
void cli_net_disable(const CliNetCfg *args);
// whether impero is off the network: as the window set it, or as settings.json says where the window did not set it
int cli_net_is_disable(void);
// the host of `address` into `host`, sized for CLI_PATH_MAX_LEN: a URL's, an ssh address's after its user, or the
// address itself, without a port
void cli_net_host_get(const CliNetAddressHostCfg *args);
// whether `host` is this machine's own
int cli_net_local(const CliNetHostCfg *args);
// whether `address` is a folder or a file of this machine's, as a repository's remote may be
int cli_net_path(const CliNetAddressCfg *args);
// `address`, asked for a reach for `purpose`. 1 where the reach may go, with a log entry where impero is on the
// network. 0 with why where impero is off it. This machine's own addresses and paths may go, with no log entry
int cli_net_reach(const CliNetAddressCfg *args);
struct CliNetAddressCfg
{
    const char *address;
    const char *purpose;
    VerbaLinea *err_msg;
};

struct CliNetAddressHostCfg
{
    const char *address;
    char *host;
};

struct CliNetMaxCfg
{
    unsigned int max;
    VerbaLinea *out;
};

struct CliNetCfg
{
    int off;
};

struct CliNetHostCfg
{
    const char *host_read;
};

typedef struct
{
    void (*disable)(const CliNetCfg *args);
} CliNetNs;
EMBED_TABLE_LAYOUT(CliNetNs, disable);
EMBED_TABLE_STORAGE CliNetNs cli_net EMBED_UNUSED = {
    .disable = cli_net_disable,
};

typedef struct
{
    void (*host_get)(const CliNetAddressHostCfg *args);
} CliNetAddressHostNs;
EMBED_TABLE_LAYOUT(CliNetAddressHostNs, host_get);
EMBED_TABLE_STORAGE CliNetAddressHostNs cli_net_address_host EMBED_UNUSED = {
    .host_get = cli_net_host_get,
};

typedef struct
{
    int (*local)(const CliNetHostCfg *args);
} CliNetHostNs;
EMBED_TABLE_LAYOUT(CliNetHostNs, local);
EMBED_TABLE_STORAGE CliNetHostNs cli_net_host EMBED_UNUSED = {
    .local = cli_net_local,
};

typedef struct
{
    int (*path)(const CliNetAddressCfg *args);
    int (*reach)(const CliNetAddressCfg *args);
} CliNetAddressNs;
EMBED_TABLE_LAYOUT(CliNetAddressNs, path, reach);
EMBED_TABLE_STORAGE CliNetAddressNs cli_net_address EMBED_UNUSED = {
    .path = cli_net_path,
    .reach = cli_net_reach,
};

#endif
