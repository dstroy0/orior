// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_disk.c: the k-files of a program with no query run, kept on the disk where their paths lie (krep_store.h). arto
// links this body. A write puts the file whole and writes no seal. A program that seals a file writes its seal itself.
// The file sits in a folder of its own, since every build that globs krep's folder links the body of qry
#include "../../../platform/platform.h"
#include "../krep_store.h"

int krep_store_written(const char *path, const void *bytes, unsigned long long size)
{
    return platform_file_written(path, bytes, size);
}

int krep_store_taken(const char *path, const unsigned char **bytes, unsigned long long *size, int *mapped)
{
    *mapped = 1;
    *bytes = platform_file_mapped(path, size);
    return *bytes != NULL;
}

int krep_store_whole(void)
{
    return 0;
}
