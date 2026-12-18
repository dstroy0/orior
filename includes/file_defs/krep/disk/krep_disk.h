// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_disk.h: the switch of the disk's store (krep_disk.c). A program with no query run keeps its k-files there, and
// it chooses whether each one takes a seal
#ifndef KREP_DISK_H
#define KREP_DISK_H

#ifdef __cplusplus
extern "C"
{
#endif

    // Where `sealed` is 1, each later write of a type that ksg seals takes its seal (.ksg) beside it, through
    // ksg_writing_whole. Where it is 0, the store writes no seal. The store starts at 0
    void krep_disk_sealing(int sealed);

#ifdef __cplusplus
}
#endif

#endif
