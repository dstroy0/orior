// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_macos.c: the platform's calls that macOS alone has (../platform_posix.h). The pages give up their bytes at
// once, an address wait is __ulock_wait, and a thread has a quality of service. A daemon takes the socket that launchd
// made for it
#if defined(__APPLE__)
// the quality of service of a thread is the system's, outside strict C11
#define _DARWIN_C_SOURCE
#endif
#include "../platform_posix.h"

#if defined(__APPLE__)
#include <launch.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

// The address wait and wake of macOS. The operation is compare and wait, the wake goes to every sleeper, and the call
// returns the error in place of errno. The limit is in microseconds, and 0 is no end
extern int __ulock_wait(embed_u32 operation, void *address, embed_u64 value, embed_u32 timeout_us);
extern int __ulock_wake(embed_u32 operation, void *address, embed_u64 wake_value);
#define PLATFORM_ULOCK_COMPARE_AND_WAIT 1u
#define PLATFORM_ULOCK_COMPARE_AND_WAIT64 5u
#define PLATFORM_ULOCK_WAKE_ALL 0x00000100u
#define PLATFORM_ULOCK_NO_ERRNO 0x01000000u

// The pages' bytes given up at once. A new mapping of no bytes goes over the span, and the next touch of a page reads
// zeros. MADV_FREE leaves the pages in the footprint until the system needs the memory. MADV_FREE_REUSABLE asks for
// MADV_FREE_REUSE before each reuse, and the pool writes into its pages with no call first
void platform_pages_discarded(void *at, unsigned long long bytes)
{
    (void)kernel_mmap(at, (embed_word)bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                      KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS | KERNEL_MAP_FIXED, -1, 0);
}

unsigned long long platform_stat_changed_milliseconds(const KernelFacts *found)
{
    // a file's change since 1970 is not negative here
    return ((unsigned long long)found->st_mtim.tv_sec * 1000ULL) +
           ((unsigned long long)found->st_mtim.tv_nsec / 1000000ULL);
}

int platform_socket_peer(int fd, unsigned int *peer)
{
    // LOCAL_PEERPID of SOL_LOCAL gives the process
    int pid = 0;
    socklen_t length = EMBED_SIZEOF(pid);
    const int read_well = (getsockopt(fd, 0, 2, &pid, &length) == 0);
    // a process number that the system reports is positive, which an unsigned int holds
    *peer = read_well ? (unsigned int)pid : 0u;
    return read_well;
}

int platform_socket_peer_user(int fd, unsigned int *user)
{
    // getpeereid of libSystem gives the user of the far end of a local socket, as macOS has no SO_PEERCRED
    uid_t uid = 0u;
    gid_t gid = 0u;
    const int read_well = (getpeereid(fd, &uid, &gid) == 0);
    *user = read_well ? (unsigned int)uid : 0u;
    return read_well;
}

int platform_socket_handed(int *listening)
{
    // launchd made the sockets of the entry Listeners of the daemon's plist, and hands them over on the first ask. A
    // process that launchd did not start errs with ESRCH. The daemon listens on one, and closes any more
    int *descriptors = EMBED_NULL;
    embed_size count = 0u;
    const int handed = (launch_activate_socket("Listeners", &descriptors, &count) == 0) && (count >= 1u);
    *listening = handed ? descriptors[0] : -1;
    for (embed_word at = 1u; handed && (at < count); at += 1u)
    {
        (void)close(descriptors[at]);
    }
    // the list is libSystem's, made for this call
    free(descriptors);
    return handed;
}

void platform_word_slept(embed_atomic_word *word, embed_atomic_word_value old_value, embed_word nanoseconds)
{
    // the limit in microseconds, rounded up, and 0 for no end
    const embed_u32 timeout_us =
        (nanoseconds == EMBED_WAIT_INFINITE) ? 0u : (embed_u32)(((embed_u64)nanoseconds + 999ULL) / 1000ULL);
    (void)__ulock_wait(
        ((EMBED_SIZEOF(old_value) == 8u) ? PLATFORM_ULOCK_COMPARE_AND_WAIT64 : PLATFORM_ULOCK_COMPARE_AND_WAIT) |
            PLATFORM_ULOCK_NO_ERRNO,
        (void *)(embed_address)&word->value, (embed_u64)old_value, timeout_us);
}

void platform_word_woken(embed_atomic_word *word)
{
    const embed_u32 operation = (EMBED_SIZEOF(embed_atomic_word_value) == 8u) ? PLATFORM_ULOCK_COMPARE_AND_WAIT64
                                                                              : PLATFORM_ULOCK_COMPARE_AND_WAIT;
    (void)__ulock_wake(operation | PLATFORM_ULOCK_WAKE_ALL | PLATFORM_ULOCK_NO_ERRNO,
                       (void *)(embed_address)&word->value, 0u);
}

embed_word platform_thread_id(void)
{
    // the handle of a thread read as the integer that it is, which names the thread for its life
    return (embed_word)(embed_address)pthread_self();
}

// A thread on macOS has a quality of service. A thread of the run level keeps the level that it started at. A rise
// takes a right that the program does not ask for
void platform_thread_priority(unsigned int level)
{
    if ((level != PLATFORM_PRIORITY_GUEST) && (level != PLATFORM_PRIORITY_IDLE))
    {
        return;
    }
    (void)pthread_set_qos_class_self_np((level == PLATFORM_PRIORITY_IDLE) ? QOS_CLASS_BACKGROUND : QOS_CLASS_UTILITY,
                                        0);
}
#endif
