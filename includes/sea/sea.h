// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sea.h: Node's single executable: a script built into a copy of node (sea.c, sea_build.c). From Node 25.5,
// `node --build-sea` makes it. Before that, impero takes Node's documented steps itself, with no package fetched to
// take them.
//
// The command `node --experimental-sea-config` makes the script's blob, and the call copies node and takes the copy's
// signature off. It adds the blob to it as the resource NODE_SEA_BLOB on Windows. On Linux, it adds it as the note of
// that name in a segment of its own. Last, it turns the fuse from 0 to 1.
//
// The executable loads Node's own modules alone. Only a bundler such as Bun or Deno takes in another file or a package.
// Thus, before the build, the call tells the reader about a script that requires one.
#ifndef SEA_H
#define SEA_H
#include "../system_calls/system_calls.h"
#include "../pool/pool.h"
#include "embed_dispatch_layout.h"
#include "../system_calls/query_calls.h"

typedef struct CliSeaNodeCfg CliSeaNodeCfg;
typedef struct CliSeaErrMsgCfg CliSeaErrMsgCfg;
typedef struct CliSeaErrMsgProgramCfg CliSeaErrMsgProgramCfg;
typedef struct CliSeaErrMsgProgramSizeCfg CliSeaErrMsgProgramSizeCfg;
typedef struct CliSeaCfg CliSeaCfg;
typedef struct CliSeaSystemCfg CliSeaSystemCfg;

// the max program headers that the call reads a Linux node's with, with the two that this adds among them
#define CLI_SEA_HEADERS 4096u

// the modules that a script requires and that Node does not contain itself, into `found`, sized for `capacity`. A
// require(), an import or an import() names each, other than a `node:` name or one of Node's own. The call returns
// their count
unsigned int cli_sea_outside(const CliSeaCfg *args);
// the script at `main` built into the single executable `output` with `node`. `module` tells whether the script is an
// ES module. Each step prints through `sink` as it goes. The executable's path goes into `made`, sized for
// CLI_PATH_MAX_LEN. 1, or 0 with why, as where `main` or `output` passes that room (sea_build.c)
int cli_sea_build(const CliSeaNodeCfg *args);

// What a note added to a Linux node changes: the program headers as they become, `table` bytes of them. Also where the
// new segment starts, past every segment that the program loads, with the table at its head. Also where the note starts
// in it. Last, the note's head, its sizes, type and name, `head` bytes, before the blob, which has padding to four
// bytes after it
typedef struct
{
    unsigned char table[(CLI_SEA_HEADERS + 2u) * 56u];
    unsigned long long table_size;
    unsigned long long region;
    unsigned long long note_at;
    unsigned char head[32];
    unsigned long long head_size;
} CliSeaNote;

// what the checks check, each on a program's bytes.
//
// the place of the fuse's 0. 1, or 0 with why where the program has no fuse or has it turned
int cli_sea_fuse_at(const CliSeaErrMsgProgramSizeCfg *args);
// a Windows program's signature. 1 with the place of the certificate table's entry to empty and the length of the cut
// file. 0 where it has none, and -1 with why where it is no Windows program
int cli_sea_signature(const CliSeaErrMsgProgramCfg *args);
// the note of `data_size` bytes that a Linux program takes. 1, or 0 with why
int cli_sea_note(const CliSeaErrMsgCfg *args);

// What each system adds (windows_sea.c, posix_sea.c). First the extension a program's file takes here, or NULL where
// it takes none. Then whether node `major`.`minor`, older than 25.5, gives a single executable here: 1, or 0 with why.
//
// Then the copy of `program`, `size` bytes, with the blob `data` added and the fuse turned, written to `output`. Each
// step goes through `sink` as the copy makes it. The result is 1, or 0 with why
const char *cli_sea_program_extension(void);
int cli_sea_older_node(const CliSeaSystemCfg *args);
int cli_sea_copy(const CliSeaSystemCfg *args);

struct CliSeaNodeCfg
{
    const char *node;
    const char *main;
    const char *output;
    int module;
    QuerySink sink;
    char *made;
    VerbaLinea *err_msg;
};

struct CliSeaErrMsgCfg
{
    VerbaLinea *err_msg;
    const unsigned char *program;
    unsigned long long size;
    unsigned long long data_size;
    CliSeaNote *note;
};

struct CliSeaErrMsgProgramCfg
{
    VerbaLinea *err_msg;
    const unsigned char *program;
    unsigned long long size;
    unsigned long long *entry;
    unsigned long long *length;
};

struct CliSeaErrMsgProgramSizeCfg
{
    VerbaLinea *err_msg;
    const unsigned char *program;
    unsigned long long size;
    unsigned long long *at;
};

struct CliSeaCfg
{
    const char *text;
    char (*found)[CLI_NAME_MAX_LEN];
    unsigned int capacity;
};

struct CliSeaSystemCfg
{
    QuerySink sink;
    VerbaLinea *err_msg;
    unsigned long long major;
    unsigned long long minor;
    const unsigned char *program;
    unsigned long long size;
    const unsigned char *data;
    unsigned long long data_size;
    const char *output;
};

typedef struct
{
    const char *(*program_extension)(void);
    int (*older_node)(const CliSeaSystemCfg *args);
    int (*copy)(const CliSeaSystemCfg *args);
} CliSeaSystemNs;
EMBED_TABLE_LAYOUT(CliSeaSystemNs, program_extension, older_node, copy);
EMBED_TABLE_STORAGE CliSeaSystemNs cli_sea_system EMBED_UNUSED = {
    .program_extension = cli_sea_program_extension,
    .older_node = cli_sea_older_node,
    .copy = cli_sea_copy,
};

typedef struct
{
    unsigned int (*outside)(const CliSeaCfg *args);
} CliSeaNs;
EMBED_TABLE_LAYOUT(CliSeaNs, outside);
EMBED_TABLE_STORAGE CliSeaNs cli_sea_table EMBED_UNUSED = {
    .outside = cli_sea_outside,
};

typedef struct
{
    int (*build)(const CliSeaNodeCfg *args);
} CliSeaNodeNs;
EMBED_TABLE_LAYOUT(CliSeaNodeNs, build);
EMBED_TABLE_STORAGE CliSeaNodeNs cli_sea_node EMBED_UNUSED = {
    .build = cli_sea_build,
};

typedef struct
{
    int (*fuse_at)(const CliSeaErrMsgProgramSizeCfg *args);
} CliSeaErrMsgProgramSizeNs;
EMBED_TABLE_LAYOUT(CliSeaErrMsgProgramSizeNs, fuse_at);
EMBED_TABLE_STORAGE CliSeaErrMsgProgramSizeNs cli_sea_err_msg_program_size EMBED_UNUSED = {
    .fuse_at = cli_sea_fuse_at,
};

typedef struct
{
    int (*signature)(const CliSeaErrMsgProgramCfg *args);
} CliSeaErrMsgProgramNs;
EMBED_TABLE_LAYOUT(CliSeaErrMsgProgramNs, signature);
EMBED_TABLE_STORAGE CliSeaErrMsgProgramNs cli_sea_err_msg_program EMBED_UNUSED = {
    .signature = cli_sea_signature,
};

typedef struct
{
    int (*note)(const CliSeaErrMsgCfg *args);
} CliSeaErrMsgNs;
EMBED_TABLE_LAYOUT(CliSeaErrMsgNs, note);
EMBED_TABLE_STORAGE CliSeaErrMsgNs cli_sea_err_msg EMBED_UNUSED = {
    .note = cli_sea_note,
};

#endif
