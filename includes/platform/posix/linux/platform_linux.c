// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_linux.c: the platform's calls that Linux alone has (../platform_posix.h). The pages give up their bytes at
// once, and an address wait is a futex. A thread has an id and a nice value of its own, and an idle thread takes the
// idle policy
#include "../platform_posix.h"

#if defined(__linux__)
#include "../posix_kernel.h"

// the pages' bytes given up at once: the next touch of a page reads zeros
void platform_pages_discarded(void *at, unsigned long long bytes)
{
    (void)kernel_madvise(at, (size_t)bytes, KERNEL_MADV_DONTNEED);
}

unsigned long long platform_stat_changed_milliseconds(const KernelFacts *found)
{
    // a file's change since 1970 is not negative here
    return ((unsigned long long)found->st_mtim.tv_sec * 1000ULL) +
           ((unsigned long long)found->st_mtim.tv_nsec / 1000000ULL);
}

int platform_socket_peer(int fd, unsigned int *peer)
{
    KernelCredentials credentials;
    kernel_socklen length = sizeof(credentials);
    const int read_well = (kernel_getsockopt(fd, KERNEL_SOL_SOCKET, KERNEL_SO_PEERCRED, &credentials, &length) == 0);
    // a process number that the system reports is positive, which an unsigned int holds
    *peer = read_well ? (unsigned int)credentials.pid : 0u;
    return read_well;
}

int platform_socket_peer_user(int fd, unsigned int *user)
{
    KernelCredentials credentials;
    kernel_socklen length = sizeof(credentials);
    const int read_well = (kernel_getsockopt(fd, KERNEL_SOL_SOCKET, KERNEL_SO_PEERCRED, &credentials, &length) == 0);
    *user = read_well ? (unsigned int)credentials.uid : 0u;
    return read_well;
}

void platform_word_slept(embed_atomic_word *word, embed_atomic_word_value old_value, embed_word nanoseconds)
{
    KernelTime span;
    // the seconds and the nanoseconds of the limit, each in the range of its field
    span.tv_sec = (kernel_time)((embed_u64)nanoseconds / 1000000000ULL);
    span.tv_nsec = (long)((embed_u64)nanoseconds % 1000000000ULL);
    // The futex compares 32 bits: on this little-endian host the low half of the word, where the bits that a sleeper
    // watches lie. The sleeper tests the whole word again after the wake. Explicit casts take the low half of the
    // word and of its old value, and the nanoseconds of the limit as signed, below 2^63
    (void)span;
    (void)kernel_word_wait((volatile embed_u32 *)(uintptr_t)&word->value, (embed_u32)old_value,
                           (nanoseconds == EMBED_WAIT_INFINITE) ? -1LL : (long long)nanoseconds);
}

void platform_word_woken(embed_atomic_word *word)
{
    // Explicit cast takes the low half of the word, where the futex lies, and every sleeper wakes
    kernel_word_wake((volatile embed_u32 *)(uintptr_t)&word->value, 0x7FFFFFFFu);
}

embed_word platform_thread_id(void)
{
    // the id of a thread on Linux is a small positive count
    return (embed_word)kernel_thread_id();
}

// A thread on Linux has a nice value of its own, and an idle thread the idle policy. A thread of the run level keeps
// the level that it started at. A rise takes a right that the program does not ask for
void platform_thread_priority(unsigned int level)
{
    if ((level != PLATFORM_PRIORITY_GUEST) && (level != PLATFORM_PRIORITY_IDLE))
    {
        return;
    }
    // the thread's own id, which setpriority takes as a process's on Linux
    const int self = (int)kernel_thread_id();
    (void)kernel_setpriority(KERNEL_PRIO_PROCESS, (kernel_id)self, (level == PLATFORM_PRIORITY_IDLE) ? 19 : 9);
    if (level == PLATFORM_PRIORITY_IDLE)
    {
        (void)kernel_sched_policy(0L, KERNEL_SCHED_IDLE);
    }
}
#endif
