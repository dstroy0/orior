// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_disk.c: the k-files of a program with no query run, kept on the disk where their paths lie (krep_store.h). arto
// links this body. A write puts the file whole, with no seal until the program turns the seal on (krep_disk.h). The
// file sits in a folder of its own, since every build that globs krep's folder links the body of qry
#include "krep_disk.h"
#include "../../../platform/platform.h"
#include "../../ksg/ksg_writing.h"
#include "../krep_store.h"

// the store's one switch: 1 where each file of a type that ksg seals takes its seal beside it
typedef struct
{
    int sealed;
} KrepDiskCtx;

static KrepDiskCtx s_krep_disk;

void krep_disk_sealing(int sealed)
{
    s_krep_disk.sealed = (sealed != 0);
}

int krep_store_sealed(const char *path)
{
    return (s_krep_disk.sealed != 0) && ksg_type_sealed(path);
}

int krep_store_written(const char *path, const void *bytes, unsigned long long size)
{
    return krep_store_sealed(path) ? ksg_writing_whole(path, bytes, size) : platform_file_written(path, bytes, size);
}

int krep_store_taken(const char *path, const unsigned char **bytes, unsigned long long *size, int *mapped)
{
    *mapped = 1;
    *bytes = platform_file_mapped(path, size);
    return *bytes != EMBED_NULL;
}

int krep_store_whole(void)
{
    return 0;
}
