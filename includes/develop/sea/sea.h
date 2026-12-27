// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sea.h: Node's single executable: a script built into a copy of node (sea.c, sea_build.c). From Node 25.5,
// `node --build-sea` makes it. Before that, the program takes Node's documented steps itself, with no package fetched
// to take them.
//
// The command `node --experimental-sea-config` makes the script's blob, and the call copies node and takes the copy's
// signature off. It adds the blob to it as the resource NODE_SEA_BLOB on Windows. On Linux, it adds it as the note of
// that name in a segment of its own. Last, it turns the fuse from 0 to 1.
//
// The executable loads Node's own modules alone. Only a bundler such as Bun or Deno takes in another file or a package.
// Thus, before the build, the call tells the reader about a script that requires one.
#ifndef SEA_H
#define SEA_H
#include "../../base/pool/pool.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct SeaNodeCfg SeaNodeCfg;
typedef struct SeaErrMsgCfg SeaErrMsgCfg;
typedef struct SeaErrMsgProgramCfg SeaErrMsgProgramCfg;
typedef struct SeaErrMsgProgramSizeCfg SeaErrMsgProgramSizeCfg;
typedef struct SeaCfg SeaCfg;
typedef struct SeaSystemCfg SeaSystemCfg;

// the max program headers that the call reads a Linux node's with, with the two that this adds among them
#define SEA_HEADERS 4096u

// the modules that a script requires and that Node does not contain itself, into `found`, sized for `capacity`. A
// require(), an import or an import() names each, other than a `node:` name or one of Node's own. The call returns
// their count
unsigned int sea_outside(const SeaCfg *args);
// the script at `main` built into the single executable `output` with `node`. `module` tells whether the script is an
// ES module. Each step prints through `sink` as it goes. The executable's path goes into `made`, sized for
// PATH_MAX_LEN. 1, or 0 with why, as where `main` or `output` passes that room (sea_build.c)
int sea_build(const SeaNodeCfg *args);

// What a note added to a Linux node changes: the program headers as they become, `table` bytes of them. Also where the
// new segment starts, past every segment that the program loads, with the table at its head. Also where the note starts
// in it. Last, the note's head, its sizes, type and name, `head` bytes, before the blob, which has padding to four
// bytes after it
typedef struct
{
    unsigned char table[(SEA_HEADERS + 2u) * 56u];
    unsigned long long table_size;
    unsigned long long region;
    unsigned long long note_at;
    unsigned char head[32];
    unsigned long long head_size;
} SeaNote;

// what the checks check, each on a program's bytes.
//
// the place of the fuse's 0. 1, or 0 with why where the program has no fuse or has it turned
int sea_fuse_at(const SeaErrMsgProgramSizeCfg *args);
// a Windows program's signature. 1 with the place of the certificate table's entry to empty and the length of the cut
// file. 0 where it has none, and -1 with why where it is no Windows program
int sea_signature(const SeaErrMsgProgramCfg *args);
// the note of `data_size` bytes that a Linux program takes. 1, or 0 with why
int sea_note(const SeaErrMsgCfg *args);

// What each system adds (windows_sea.c, posix_sea.c). First the extension a program's file takes here, or EMBED_NULL
// where it takes none. Then whether node `major`.`minor`, older than 25.5, gives a single executable here: 1, or 0 with
// why.
//
// Then the copy of `program`, `size` bytes, with the blob `data` added and the fuse turned, written to `output`. Each
// step goes through `sink` as the copy makes it. The result is 1, or 0 with why
const char *sea_program_extension(void);
int sea_older_node(const SeaSystemCfg *args);
int sea_copy(const SeaSystemCfg *args);

struct SeaNodeCfg
{
    const char *node;
    const char *main;
    const char *output;
    int module;
    QuerySink sink;
    char *made;
    VerbaLinea *err_msg;
};

struct SeaErrMsgCfg
{
    VerbaLinea *err_msg;
    const unsigned char *program;
    unsigned long long size;
    unsigned long long data_size;
    SeaNote *note;
};

struct SeaErrMsgProgramCfg
{
    VerbaLinea *err_msg;
    const unsigned char *program;
    unsigned long long size;
    unsigned long long *entry;
    unsigned long long *length;
};

struct SeaErrMsgProgramSizeCfg
{
    VerbaLinea *err_msg;
    const unsigned char *program;
    unsigned long long size;
    unsigned long long *at;
};

struct SeaCfg
{
    const char *text;
    char (*found)[NAME_MAX_LEN];
    unsigned int capacity;
};

struct SeaSystemCfg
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
    int (*older_node)(const SeaSystemCfg *args);
    int (*copy)(const SeaSystemCfg *args);
} SeaSystemNs;
EMBED_TABLE_LAYOUT(SeaSystemNs, program_extension, older_node, copy);
EMBED_TABLE_STORAGE SeaSystemNs sea_system EMBED_UNUSED = {
    .program_extension = sea_program_extension,
    .older_node = sea_older_node,
    .copy = sea_copy,
};

typedef struct
{
    unsigned int (*outside)(const SeaCfg *args);
} SeaNs;
EMBED_TABLE_LAYOUT(SeaNs, outside);
EMBED_TABLE_STORAGE SeaNs sea_table EMBED_UNUSED = {
    .outside = sea_outside,
};

typedef struct
{
    int (*build)(const SeaNodeCfg *args);
} SeaNodeNs;
EMBED_TABLE_LAYOUT(SeaNodeNs, build);
EMBED_TABLE_STORAGE SeaNodeNs sea_node EMBED_UNUSED = {
    .build = sea_build,
};

typedef struct
{
    int (*fuse_at)(const SeaErrMsgProgramSizeCfg *args);
} SeaErrMsgProgramSizeNs;
EMBED_TABLE_LAYOUT(SeaErrMsgProgramSizeNs, fuse_at);
EMBED_TABLE_STORAGE SeaErrMsgProgramSizeNs sea_err_msg_program_size EMBED_UNUSED = {
    .fuse_at = sea_fuse_at,
};

typedef struct
{
    int (*signature)(const SeaErrMsgProgramCfg *args);
} SeaErrMsgProgramNs;
EMBED_TABLE_LAYOUT(SeaErrMsgProgramNs, signature);
EMBED_TABLE_STORAGE SeaErrMsgProgramNs sea_err_msg_program EMBED_UNUSED = {
    .signature = sea_signature,
};

typedef struct
{
    int (*note)(const SeaErrMsgCfg *args);
} SeaErrMsgNs;
EMBED_TABLE_LAYOUT(SeaErrMsgNs, note);
EMBED_TABLE_STORAGE SeaErrMsgNs sea_err_msg EMBED_UNUSED = {
    .note = sea_note,
};

#endif
