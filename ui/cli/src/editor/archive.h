// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// archive.h: archives as folders. A zip opens in the tree as a folder, as do a jar, a wheel and any other zip by
// another name. A tar, a gzipped tar and a gzipped file also open as folders. The code reads their files and does not
// unpack them. A path of the tree runs on into an archive past its file, as `lib/a.zip/docs/read.me`. It runs on into
// an archive inside it the same way (archive.c, archive_deflate.c, archive_pack.c, archive_zip.c, archive_tar.c,
// archive_path.c, archive_write.c).
//
// A change to a file in an archive goes back into it. The code writes the archive anew beside the old one, each other
// file's bytes as they were, and the changed one deflated. Then it puts the new archive in the old one's place.
//
// A zip's names are UTF-8 where its flag says so, and else the old DOS page, 437. Each name's own bytes go with it, for
// the window to read in an encoding that the reader chooses. The code reads and writes deflate, CRC-32, zip, tar and
// gzip here, with nothing from outside.
//
// A query run's .qry opens as a folder of its blobs, each name's blobs joined into one file in the order passed. A name
// with slashes goes in folders of its own, as a run names a file it read by its path. A run's .qry is the record of
// what the run did, and the code never writes it back
#ifndef ARCHIVE_H
#define ARCHIVE_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliArchiveSizeCfg CliArchiveSizeCfg;
typedef struct CliArchiveBytesCfg CliArchiveBytesCfg;
typedef struct CliArchiveErrMsgCfg CliArchiveErrMsgCfg;
typedef struct CliArchiveSizeDataCfg CliArchiveSizeDataCfg;
typedef struct CliArchiveErrMsgRootCfg CliArchiveErrMsgRootCfg;
typedef struct CliArchiveRootCfg CliArchiveRootCfg;
typedef struct CliArchiveBytesSizeCfg CliArchiveBytesSizeCfg;
typedef struct CliArchiveCfg CliArchiveCfg;

// What the archive passes the callback of a read: `context`, the movable cell of the archive module the bytes are in,
// and the bytes' count. The cell holds a 0 after them
typedef struct
{
    void *context;
    const CarcerMovableEntry *cell;
    unsigned long long size;
} CliArchiveEachCfg;

// the types of archive, and none
enum
{
    CLI_ARCHIVE_ZIP,
    CLI_ARCHIVE_TAR,
    CLI_ARCHIVE_TARGZ,
    CLI_ARCHIVE_GZ,
    CLI_ARCHIVE_QRY,
    CLI_ARCHIVE_NONE
};

// the max bytes that a capacity of the archives that a path runs through gets, and the max members of one archive. Also
// the max bytes of their names, and the max children that a folder within one lists
#define CLI_ARCHIVE_MAX (1ULL << 28u)

#define CLI_ARCHIVE_MEMBERS 16384u

#define CLI_ARCHIVE_NAMES (1u << 21u)

#define CLI_ARCHIVE_CHILDREN 16384u

// A file or folder of an archive: its path in the archive, with slashes, and with no slash at its start. Also its
// name's own bytes, in hex, where they are not UTF-8 by the archive's word, `raw` from `raw_at`. Also whether it is a
// folder, its size, and where its record starts. That is a zip's central record, a tar's header, or its place among a
// .qry's joined blobs
typedef struct
{
    unsigned int name;
    unsigned int raw;
    int has_raw;
    int dir;
    unsigned long long size;
    unsigned long long at;
} CliMember;

typedef struct
{
    CliMember item[CLI_ARCHIVE_MEMBERS];
    unsigned int count;
    char text[CLI_ARCHIVE_NAMES];
    unsigned long long used;
} CliMembers;

// What an archive, or a folder within one, contains: each child's name, and its path within the archive. Also whether
// it is a folder or an archive, and its name's own bytes, in hex, where they are not UTF-8
typedef struct
{
    unsigned int name;
    unsigned int path;
    int dir;
    int archive;
    unsigned int raw;
    int has_raw;
} CliChild;

typedef struct
{
    CliChild item[CLI_ARCHIVE_CHILDREN];
    unsigned int count;
    char text[CLI_ARCHIVE_NAMES];
    unsigned long long used;
} CliChildren;

// the type of archive a file is by its name, CLI_ARCHIVE_NONE for none
unsigned int cli_archive_type_get(const CliArchiveCfg *args);
// the CRC-32 of `size` bytes (archive_deflate.c)
unsigned int cli_crc32(const CliArchiveBytesSizeCfg *args);
// the bytes that the deflated `data` contains, into `out`, sized for `capacity`. Their count goes into `out_size`, and
// the bytes of `data` that it took into `used`: 1, or 0 with why given (archive_deflate.c)
int cli_inflate(const CliArchiveSizeCfg *args);
// the `size` bytes of `data` deflated into `out`, sized for `capacity`, in one block of the fixed codes. Each run seen
// in the 32 KiB before it goes as a length and a distance back: their count, or 0 where they do not fit
// (archive_pack.c)
unsigned long long cli_deflate(const CliArchiveSizeCfg *args);
// what a gzip contains, unzipped, into `out`, sized for `capacity`, its count into `out_size`: 1, or 0 with why given
// (archive_tar.c)
int cli_gunzip(const CliArchiveBytesCfg *args);
// the `size` bytes of `data` gzipped into `out`: their count, or 0 where they do not fit (archive_tar.c)
unsigned long long cli_gzip(const CliArchiveSizeCfg *args);
// `size` bytes read in the old DOS page, 437, written as UTF-8 after `out` (archive_zip.c)
void cli_dos(const CliArchiveBytesSizeCfg *args);
// where a path of the tree runs into an archive. The archive's file goes into `file`, and the path's parts past it,
// joined by `/`, into `inner`. Each field has the size PATH_MAX_LEN: 1, or 0 where the path runs into no archive
// (archive_path.c)
int cli_archive_split(const CliArchiveRootCfg *args);
// the children of the folder of the tree `path` that is an archive or runs into one: 1, or 0 with why given
// (archive_path.c)
int cli_archive_list(const CliArchiveErrMsgRootCfg *args);
// the bytes of the file of the tree `path` within an archive, in a movable cell of the archive module with a 0 after
// them. The cell and the bytes' count go to `each` with `context`. The call `each` reads the bytes it needs through
// movable_buf_read into a buffer of its own call. The archive gives the cell back after `each` returns, and the call
// gives its levels back before `each` runs. The call gives 1, or 0 with why given, where the cell does not go to `each`
// (archive_path.c)
int cli_archive_each(const CliArchiveErrMsgCfg *args);
// the `size` bytes of `data` saved as that file: 1, or 0 with why given (archive_write.c). The code writes the archive
// anew beside the old one and then puts it in the old one's place
int cli_archive_write(const CliArchiveSizeDataCfg *args);

struct CliArchiveSizeCfg
{
    unsigned long long size;
    const unsigned char *data;
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long *out_size;
    unsigned long long *used;
    VerbaLinea *err_msg;
};

struct CliArchiveBytesCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long *out_size;
    VerbaLinea *err_msg;
};

struct CliArchiveErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *root;
    const char *path;
    void (*each)(const CliArchiveEachCfg *args);
    void *context;
};

struct CliArchiveSizeDataCfg
{
    unsigned long long size;
    const unsigned char *data;
    VerbaLinea *err_msg;
    const char *root;
    const char *path;
};

struct CliArchiveErrMsgRootCfg
{
    VerbaLinea *err_msg;
    const char *root;
    const char *path;
    CliChildren *found;
};

struct CliArchiveRootCfg
{
    const char *root;
    const char *path;
    char *file;
    char *inner;
};

struct CliArchiveBytesSizeCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    VerbaLinea *out_verba_linea_pointer;
};

struct CliArchiveCfg
{
    const char *name;
};

typedef struct
{
    unsigned int (*type_get)(const CliArchiveCfg *args);
} CliArchiveNs;
EMBED_TABLE_LAYOUT(CliArchiveNs, type_get);
EMBED_TABLE_STORAGE CliArchiveNs cli_archive EMBED_UNUSED = {
    .type_get = cli_archive_type_get,
};

typedef struct
{
    unsigned int (*crc32)(const CliArchiveBytesSizeCfg *args);
    void (*dos)(const CliArchiveBytesSizeCfg *args);
} CliArchiveBytesSizeNs;
EMBED_TABLE_LAYOUT(CliArchiveBytesSizeNs, crc32, dos);
EMBED_TABLE_STORAGE CliArchiveBytesSizeNs cli_archive_bytes_size EMBED_UNUSED = {
    .crc32 = cli_crc32,
    .dos = cli_dos,
};

typedef struct
{
    int (*inflate)(const CliArchiveSizeCfg *args);
    unsigned long long (*deflate)(const CliArchiveSizeCfg *args);
    unsigned long long (*gzip)(const CliArchiveSizeCfg *args);
} CliArchiveSizeNs;
EMBED_TABLE_LAYOUT(CliArchiveSizeNs, inflate, deflate, gzip);
EMBED_TABLE_STORAGE CliArchiveSizeNs cli_archive_size EMBED_UNUSED = {
    .inflate = cli_inflate,
    .deflate = cli_deflate,
    .gzip = cli_gzip,
};

typedef struct
{
    int (*gunzip)(const CliArchiveBytesCfg *args);
} CliArchiveBytesNs;
EMBED_TABLE_LAYOUT(CliArchiveBytesNs, gunzip);
EMBED_TABLE_STORAGE CliArchiveBytesNs cli_archive_bytes EMBED_UNUSED = {
    .gunzip = cli_gunzip,
};

typedef struct
{
    int (*split)(const CliArchiveRootCfg *args);
} CliArchiveRootNs;
EMBED_TABLE_LAYOUT(CliArchiveRootNs, split);
EMBED_TABLE_STORAGE CliArchiveRootNs cli_archive_root EMBED_UNUSED = {
    .split = cli_archive_split,
};

typedef struct
{
    int (*list)(const CliArchiveErrMsgRootCfg *args);
} CliArchiveErrMsgRootNs;
EMBED_TABLE_LAYOUT(CliArchiveErrMsgRootNs, list);
EMBED_TABLE_STORAGE CliArchiveErrMsgRootNs cli_archive_err_msg_root EMBED_UNUSED = {
    .list = cli_archive_list,
};

typedef struct
{
    int (*each)(const CliArchiveErrMsgCfg *args);
} CliArchiveErrMsgNs;
EMBED_TABLE_LAYOUT(CliArchiveErrMsgNs, each);
EMBED_TABLE_STORAGE CliArchiveErrMsgNs cli_archive_err_msg EMBED_UNUSED = {
    .each = cli_archive_each,
};

typedef struct
{
    int (*write)(const CliArchiveSizeDataCfg *args);
} CliArchiveSizeDataNs;
EMBED_TABLE_LAYOUT(CliArchiveSizeDataNs, write);
EMBED_TABLE_STORAGE CliArchiveSizeDataNs cli_archive_size_data EMBED_UNUSED = {
    .write = cli_archive_write,
};

#endif
