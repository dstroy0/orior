// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_store.h: where a program keeps its k-files. krep writes each file whole and reads it back through these calls.
// Each program links one body of them. arto links disk/krep_disk.c, which keeps the files on the disk with no seal.
// The engine and the CLI link qry/writer/qry_krep_store.c. That body keeps each file in the query run where one runs.
// With no run, it writes the file with its seal beside it. krep thus calls no part of qry
#ifndef KREP_STORE_H
#define KREP_STORE_H

#ifdef __cplusplus
extern "C"
{
#endif

    // the `size` bytes at `bytes` kept as the k-file at `path`: 1, or 0 where they did not all go
    int krep_store_written(const char *path, const void *bytes, unsigned long long size);

    // The k-file at `path` taken for a read: its bytes into `*bytes` and their count into `*size`. `*mapped` is 1 where
    // the bytes are the disk's file mapped, which platform_file_unmapped lets go, and 0 where the store holds them. The
    // result is 1, or 0 where the store holds no such file
    int krep_store_taken(const char *path, const unsigned char **bytes, unsigned long long *size, int *mapped);

    // 1 where the store keeps each file whole, as a query run does. A shard goes to the disk a part at a time, and so
    // such a store takes no shard
    int krep_store_whole(void);

    // 1 where the store writes the file at `path` with its seal beside it. The library krep then streams a shard
    // through ksg_writing_opened. A shard goes to the disk a part at a time
    int krep_store_sealed(const char *path);

#ifdef __cplusplus
}
#endif

#endif
