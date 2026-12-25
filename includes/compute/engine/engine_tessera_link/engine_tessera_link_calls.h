// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_tessera_link_calls.h: the link of a tessera client to the system's daemon, which the platform gives in
// windows/windows_tessera_link.c and posix/posix_tessera_link.c. On Windows the link is the daemon's named pipe, and
// on Linux and macOS it is a local socket. The client of the daemon includes it
#ifndef ENGINE_TESSERA_LINK_CALLS_H
#define ENGINE_TESSERA_LINK_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

// the handle of no link: Windows' invalid handle and a descriptor of -1 both widen to it
#define TESSERA_LINK_NONE (~0ULL)

    typedef enum
    {
        TESSERA_CONNECT_MADE = 0,
        TESSERA_CONNECT_ABSENT = 1,
        TESSERA_CONNECT_FAILED = 2
    } TesseraConnect;

    // The daemon that listens at `endpoint` joined, its link into `link`. TESSERA_CONNECT_ABSENT where none listens
    // there. On Windows the call first grants the daemon's service the rights that it needs on this process. The daemon
    // drops a client whose process it cannot open
    TesseraConnect tessera_link_joined(const char *endpoint, unsigned long long *link);

    // The daemon that answered at `endpoint` is the system's. On Linux and macOS its process runs as the user who owns
    // the endpoint's folder. No other user writes that folder, and only root or this user writes the folder that holds
    // it. On Windows LocalService, or this user, owns the pipe. 1, or 0 where any of it fails
    int tessera_link_trusted(unsigned long long link, const char *endpoint);

    // The `size` bytes of `bytes` written whole to `link`: 1, or 0 where the link failed
    int tessera_link_written(unsigned long long link, const unsigned char *bytes, unsigned int size);

    // The `size` bytes of `bytes` read whole from `link`: 1, or 0 where the link failed or ended first
    int tessera_link_read(unsigned long long link, unsigned char *bytes, unsigned int size);

    // 1 when bytes wait on `link` for a read, 0 where the clock of platform_clock_ns, in microseconds, reaches
    // `deadline` first, and -1 where the link failed
    int tessera_link_readable(unsigned long long link, unsigned long long deadline);

    // 1 where `bytes` bytes wait on `link` for a read now, with no wait. Linux and macOS tell only that some bytes wait
    int tessera_link_waiting(unsigned long long link, unsigned int bytes);

    // the link closed. TESSERA_LINK_NONE is no link
    void tessera_link_closed(unsigned long long link);

#ifdef __cplusplus
}
#endif

#endif
