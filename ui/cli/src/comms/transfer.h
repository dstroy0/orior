// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transfer.h: the container's transfer layer. What is too large for a message goes through memory shared with the
// process that it is for. That is a file's text, a statement's rows, or a run's output. The message carries only its
// length and the means to reach it.
//
// A region has no name that another process could find. On Windows it is a section of the paging file, and the
// container makes its handle in the other process itself, as a broker does. A process of the container's passes over a
// region by the handle it has. It gets one by a handle made for it, which reads the region and cannot write it.
//
// On Linux a region is a memory file sealed against every change once written. On macOS it is a file in the reader's
// own temporary folder, unlinked as soon as the code makes it. Either goes over the interface's socket with the frame
// that names it. The code reads a region from another process only once its seals apply. On macOS the code copies it
// whole into a region of this process's own (windows_transfer.c, posix_transfer.c, posix_descriptors.c)
#ifndef TRANSFER_H
#define TRANSFER_H
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliTransferRegionCfg CliTransferRegionCfg;
typedef struct CliTransferCfg CliTransferCfg;
typedef struct CliTransferRegionBytesCfg CliTransferRegionBytesCfg;
typedef struct CliTransferSocketCfg CliTransferSocketCfg;
typedef struct CliTransferSizeCfg CliTransferSizeCfg;

// the least body, in bytes, that goes through the transfer layer, and a smaller one goes in its frame. Also the max
// that a region contains
#define CLI_TRANSFER_SMALL (64u << 10u)
#define CLI_TRANSFER_MAX (1ULL << 30u)

// A region of memory shared with another process: its section's handle on Windows, and its descriptor elsewhere. Also
// this process's view of it, its length, and whether it contains one
typedef struct
{
    unsigned long long section;
    const unsigned char *view;
    unsigned long long length;
    int mapped;
} CliRegion;

// a region that contains `size` bytes of `bytes`, sealed on Linux against every change from now on: 1, or 0 with why
// given (posix_transfer.c, windows_transfer.c)
int cli_region_with(const CliTransferRegionBytesCfg *args);
// the region of `length` bytes that the container made in this process as `handle`, or whose descriptor `handle` came
// from another process: 1, or 0 with why given (posix_transfer.c, windows_transfer.c)
int cli_region_receive(const CliTransferRegionCfg *args);
// the region let go (posix_transfer.c, windows_transfer.c)
void cli_region_close(const CliTransferRegionBytesCfg *args);

// a handle to the region, made in the process `process`, which reads the region and cannot write it. Its value there
// goes into `theirs`: 1, or 0 with why given. Windows alone has it (windows_transfer.c)
int cli_region_free(const CliTransferCfg *args);
// the region of `length` bytes that the process `process` names by its handle `handle` there, taken into this process
// for reads: 1, or 0 with why given. Windows alone has it (windows_transfer.c)
int cli_region_alloc(const CliTransferRegionCfg *args);

// the max descriptors kept that came with bytes read and are not yet taken
#define CLI_DESCRIPTORS_PENDING_MAX 64u

// The descriptors that came with the bytes read from a socket and are not yet taken, in the order they came. The code
// closes those that it never takes with them
typedef struct
{
    int fd[CLI_DESCRIPTORS_PENDING_MAX];
    unsigned int start;
    unsigned int count;
} CliDescriptors;

// the `size` bytes of `frame` written to `socket`, with the descriptor `fd` sent with the first byte: 1, or 0 where the
// write failed. Linux and macOS alone have it (posix_transfer.c)
int cli_socket_sent_with(const CliTransferSizeCfg *args);
// what came on `socket` read into `buffer`, sized for `capacity`, with each descriptor that came with it stored in
// `pending`. The call gives the count read, 0 at the end, or -1 where the read failed. Linux and macOS alone have it
// (posix_descriptors.c)
long long cli_socket_receive(const CliTransferSocketCfg *args);
// the first descriptor stored, taken: -1 where none is. Linux and macOS alone have it (posix_descriptors.c)
int cli_descriptor_alloc(const CliTransferSocketCfg *args);
// every pending descriptor closed. Linux and macOS alone have it (posix_descriptors.c)
void cli_descriptors_close(const CliTransferSocketCfg *args);

struct CliTransferRegionCfg
{
    CliRegion *region;
    VerbaLinea *err_msg;
    unsigned long long handle;
    unsigned long long length;
    unsigned int process;
};

struct CliTransferCfg
{
    VerbaLinea *err_msg;
    const CliRegion *region_read;
    unsigned int process;
    unsigned long long *theirs;
};

struct CliTransferRegionBytesCfg
{
    CliRegion *region;
    const void *bytes;
    unsigned long long size;
    VerbaLinea *err_msg;
};

struct CliTransferSocketCfg
{
    int socket;
    void *buffer;
    unsigned long long capacity;
    CliDescriptors *pending;
};

struct CliTransferSizeCfg
{
    unsigned long long size;
    int socket;
    const void *frame;
    int fd;
};

typedef struct
{
    int (*region_with)(const CliTransferRegionBytesCfg *args);
    void (*region_close)(const CliTransferRegionBytesCfg *args);
} CliTransferRegionBytesNs;
EMBED_TABLE_LAYOUT(CliTransferRegionBytesNs, region_with, region_close);
EMBED_TABLE_STORAGE CliTransferRegionBytesNs cli_transfer_region_bytes EMBED_UNUSED = {
    .region_with = cli_region_with,
    .region_close = cli_region_close,
};

typedef struct
{
    int (*region_receive)(const CliTransferRegionCfg *args);
} CliTransferRegionNs;
EMBED_TABLE_LAYOUT(CliTransferRegionNs, region_receive);
EMBED_TABLE_STORAGE CliTransferRegionNs cli_transfer_region EMBED_UNUSED = {
    .region_receive = cli_region_receive,
};

#endif
