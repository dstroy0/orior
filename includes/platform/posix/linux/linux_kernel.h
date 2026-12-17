// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_kernel.h: the calls of the kernel of Linux, with no C library. Each call goes to the kernel through the
// instruction of the system call of the processor, x86-64 or AArch64. A call answers its result, or the negated number
// of its error, from -4095 to -1, as the kernel gives it. The numbers of the calls are those of each architecture
#ifndef LINUX_KERNEL_H
#define LINUX_KERNEL_H

#if defined(__linux__)

#include "embed_types.h"

// the numbers of the calls of the kernel that the platform makes, on each architecture
#if defined(__x86_64__)
#define LINUX_CALL_READ 0
#define LINUX_CALL_WRITE 1
#define LINUX_CALL_CLOSE 3
#define LINUX_CALL_LSEEK 8
#define LINUX_CALL_MMAP 9
#define LINUX_CALL_MPROTECT 10
#define LINUX_CALL_MUNMAP 11
#define LINUX_CALL_RT_SIGACTION 13
#define LINUX_CALL_RT_SIGPROCMASK 14
#define LINUX_CALL_IOCTL 16
#define LINUX_CALL_PREAD64 17
#define LINUX_CALL_PWRITE64 18
#define LINUX_CALL_SCHED_YIELD 24
#define LINUX_CALL_MADVISE 28
#define LINUX_CALL_GETPID 39
#define LINUX_CALL_SOCKET 41
#define LINUX_CALL_CONNECT 42
#define LINUX_CALL_SENDTO 44
#define LINUX_CALL_RECVFROM 45
#define LINUX_CALL_SENDMSG 46
#define LINUX_CALL_RECVMSG 47
#define LINUX_CALL_SHUTDOWN 48
#define LINUX_CALL_BIND 49
#define LINUX_CALL_LISTEN 50
#define LINUX_CALL_GETSOCKNAME 51
#define LINUX_CALL_SOCKETPAIR 53
#define LINUX_CALL_SETSOCKOPT 54
#define LINUX_CALL_GETSOCKOPT 55
#define LINUX_CALL_CLONE 56
#define LINUX_CALL_FORK 57
#define LINUX_CALL_VFORK 58
#define LINUX_CALL_EXECVE 59
#define LINUX_CALL_EXIT 60
#define LINUX_CALL_WAIT4 61
#define LINUX_CALL_KILL 62
#define LINUX_CALL_UNAME 63
#define LINUX_CALL_FCNTL 72
#define LINUX_CALL_FLOCK 73
#define LINUX_CALL_FTRUNCATE 77
#define LINUX_CALL_GETCWD 79
#define LINUX_CALL_CHDIR 80
#define LINUX_CALL_GETUID 102
#define LINUX_CALL_GETGID 104
#define LINUX_CALL_SETPGID 109
#define LINUX_CALL_SETSID 112
#define LINUX_CALL_GETPRIORITY 140
#define LINUX_CALL_SETPRIORITY 141
#define LINUX_CALL_SCHED_SETSCHEDULER 144
#define LINUX_CALL_PRCTL 157
#define LINUX_CALL_ARCH_PRCTL 158
#define LINUX_CALL_GETTID 186
#define LINUX_CALL_FUTEX 202
#define LINUX_CALL_SCHED_SETAFFINITY 203
#define LINUX_CALL_SCHED_GETAFFINITY 204
#define LINUX_CALL_GETDENTS64 217
#define LINUX_CALL_FADVISE64 221
#define LINUX_CALL_CLOCK_GETTIME 228
#define LINUX_CALL_CLOCK_NANOSLEEP 230
#define LINUX_CALL_EXIT_GROUP 231
#define LINUX_CALL_WAITID 247
#define LINUX_CALL_INOTIFY_ADD_WATCH 254
#define LINUX_CALL_INOTIFY_RM_WATCH 255
#define LINUX_CALL_OPENAT 257
#define LINUX_CALL_FSYNC 74
#define LINUX_CALL_MKDIRAT 258
#define LINUX_CALL_UNLINKAT 263
#define LINUX_CALL_LINKAT 265
#define LINUX_CALL_SYMLINKAT 266
#define LINUX_CALL_READLINKAT 267
#define LINUX_CALL_FCHMODAT 268
#define LINUX_CALL_PPOLL 271
#define LINUX_CALL_UTIMENSAT 280
#define LINUX_CALL_ACCEPT4 288
#define LINUX_CALL_EVENTFD2 290
#define LINUX_CALL_DUP3 292
#define LINUX_CALL_PIPE2 293
#define LINUX_CALL_INOTIFY_INIT1 294
#define LINUX_CALL_RENAMEAT2 316
#define LINUX_CALL_GETRANDOM 318
#define LINUX_CALL_MEMFD_CREATE 319
#define LINUX_CALL_STATX 332
#define LINUX_CALL_PIDFD_OPEN 434
#define LINUX_CALL_OPEN_TREE 428
#define LINUX_CALL_MOVE_MOUNT 429
#define LINUX_CALL_MOUNT_SETATTR 442
#define LINUX_CALL_PIVOT_ROOT 155
#define LINUX_CALL_LANDLOCK_CREATE_RULESET 444
#define LINUX_CALL_LANDLOCK_ADD_RULE 445
#define LINUX_CALL_LANDLOCK_RESTRICT_SELF 446
#define LINUX_CALL_SECCOMP 317
#define LINUX_CALL_UNSHARE 272
#define LINUX_CALL_MOUNT 165
#define LINUX_CALL_UMOUNT2 166
#elif defined(__aarch64__)
#define LINUX_CALL_GETCWD 17
#define LINUX_CALL_EVENTFD2 19
#define LINUX_CALL_DUP3 24
#define LINUX_CALL_FCNTL 25
#define LINUX_CALL_INOTIFY_INIT1 26
#define LINUX_CALL_INOTIFY_ADD_WATCH 27
#define LINUX_CALL_INOTIFY_RM_WATCH 28
#define LINUX_CALL_IOCTL 29
#define LINUX_CALL_FLOCK 32
#define LINUX_CALL_MKDIRAT 34
#define LINUX_CALL_UNLINKAT 35
#define LINUX_CALL_SYMLINKAT 36
#define LINUX_CALL_LINKAT 37
#define LINUX_CALL_FTRUNCATE 46
#define LINUX_CALL_CHDIR 49
#define LINUX_CALL_FCHMODAT 53
#define LINUX_CALL_OPENAT 56
#define LINUX_CALL_FSYNC 82
#define LINUX_CALL_CLOSE 57
#define LINUX_CALL_PIPE2 59
#define LINUX_CALL_GETDENTS64 61
#define LINUX_CALL_LSEEK 62
#define LINUX_CALL_READ 63
#define LINUX_CALL_WRITE 64
#define LINUX_CALL_PREAD64 67
#define LINUX_CALL_PWRITE64 68
#define LINUX_CALL_PPOLL 73
#define LINUX_CALL_READLINKAT 78
#define LINUX_CALL_UTIMENSAT 88
#define LINUX_CALL_EXIT 93
#define LINUX_CALL_EXIT_GROUP 94
#define LINUX_CALL_WAITID 95
#define LINUX_CALL_FUTEX 98
#define LINUX_CALL_CLOCK_GETTIME 113
#define LINUX_CALL_CLOCK_NANOSLEEP 115
#define LINUX_CALL_SCHED_SETSCHEDULER 119
#define LINUX_CALL_SCHED_SETAFFINITY 122
#define LINUX_CALL_SCHED_GETAFFINITY 123
#define LINUX_CALL_SCHED_YIELD 124
#define LINUX_CALL_KILL 129
#define LINUX_CALL_RT_SIGACTION 134
#define LINUX_CALL_RT_SIGPROCMASK 135
#define LINUX_CALL_SETPRIORITY 140
#define LINUX_CALL_GETPRIORITY 141
#define LINUX_CALL_SETPGID 154
#define LINUX_CALL_SETSID 157
#define LINUX_CALL_UNAME 160
#define LINUX_CALL_PRCTL 167
#define LINUX_CALL_GETPID 172
#define LINUX_CALL_GETUID 174
#define LINUX_CALL_GETGID 176
#define LINUX_CALL_GETTID 178
#define LINUX_CALL_SOCKET 198
#define LINUX_CALL_SOCKETPAIR 199
#define LINUX_CALL_BIND 200
#define LINUX_CALL_LISTEN 201
#define LINUX_CALL_CONNECT 203
#define LINUX_CALL_GETSOCKNAME 204
#define LINUX_CALL_SENDTO 206
#define LINUX_CALL_RECVFROM 207
#define LINUX_CALL_SETSOCKOPT 208
#define LINUX_CALL_GETSOCKOPT 209
#define LINUX_CALL_SHUTDOWN 210
#define LINUX_CALL_SENDMSG 211
#define LINUX_CALL_FADVISE64 223
#define LINUX_CALL_RECVMSG 212
#define LINUX_CALL_MUNMAP 215
#define LINUX_CALL_CLONE 220
#define LINUX_CALL_EXECVE 221
#define LINUX_CALL_MMAP 222
#define LINUX_CALL_MPROTECT 226
#define LINUX_CALL_MADVISE 233
#define LINUX_CALL_ACCEPT4 242
#define LINUX_CALL_WAIT4 260
#define LINUX_CALL_RENAMEAT2 276
#define LINUX_CALL_GETRANDOM 278
#define LINUX_CALL_MEMFD_CREATE 279
#define LINUX_CALL_STATX 291
#define LINUX_CALL_PIDFD_OPEN 434
#define LINUX_CALL_OPEN_TREE 428
#define LINUX_CALL_MOVE_MOUNT 429
#define LINUX_CALL_MOUNT_SETATTR 442
#define LINUX_CALL_PIVOT_ROOT 41
#define LINUX_CALL_LANDLOCK_CREATE_RULESET 444
#define LINUX_CALL_LANDLOCK_ADD_RULE 445
#define LINUX_CALL_LANDLOCK_RESTRICT_SELF 446
#define LINUX_CALL_SECCOMP 277
#define LINUX_CALL_UNSHARE 97
#define LINUX_CALL_MOUNT 40
#define LINUX_CALL_UMOUNT2 39
#else
#error "linux_kernel.h: the platform calls the kernel on x86-64 and AArch64 alone"
#endif

// the numbers that both architectures share, past the calls that each numbers alone
#define LINUX_CALL_IO_URING_SETUP 425
#define LINUX_CALL_CLONE3 435

// the flag of umount2 that detaches a mount from the tree, as include/linux/fs.h of the kernel numbers it. No header of
// the kernel's interface to programs defines it
#define LINUX_MNT_DETACH 0x00000002

// The calls of the kernel with zero to six words. The instruction of the call keeps every register but some. It loses
// those of the words, that of the answer, and those that the architecture names as lost to the call
#if defined(__x86_64__)
static inline long linux_call6(long number, long one, long two, long three, long four, long five, long six)
{
    register long word_four __asm__("r10") = four;
    register long word_five __asm__("r8") = five;
    register long word_six __asm__("r9") = six;
    long answer;
    __asm__ volatile("syscall"
                     : "=a"(answer)
                     : "a"(number), "D"(one), "S"(two), "d"(three), "r"(word_four), "r"(word_five), "r"(word_six)
                     : "rcx", "r11", "memory");
    return answer;
}
#else
static inline long linux_call6(long number, long one, long two, long three, long four, long five, long six)
{
    register long word_number __asm__("x8") = number;
    register long word_one __asm__("x0") = one;
    register long word_two __asm__("x1") = two;
    register long word_three __asm__("x2") = three;
    register long word_four __asm__("x3") = four;
    register long word_five __asm__("x4") = five;
    register long word_six __asm__("x5") = six;
    __asm__ volatile("svc 0"
                     : "+r"(word_one)
                     : "r"(word_number), "r"(word_two), "r"(word_three), "r"(word_four), "r"(word_five), "r"(word_six)
                     : "memory");
    return word_one;
}
#endif

static inline long linux_call0(long number)
{
    return linux_call6(number, 0, 0, 0, 0, 0, 0);
}

static inline long linux_call1(long number, long one)
{
    return linux_call6(number, one, 0, 0, 0, 0, 0);
}

static inline long linux_call2(long number, long one, long two)
{
    return linux_call6(number, one, two, 0, 0, 0, 0);
}

static inline long linux_call3(long number, long one, long two, long three)
{
    return linux_call6(number, one, two, three, 0, 0, 0);
}

static inline long linux_call4(long number, long one, long two, long three, long four)
{
    return linux_call6(number, one, two, three, four, 0, 0);
}

static inline long linux_call5(long number, long one, long two, long three, long four, long five)
{
    return linux_call6(number, one, two, three, four, five, 0);
}

// 1 where an answer of the kernel is the negated number of an error
static inline int linux_failed(long answer)
{
    return (answer < 0) && (answer >= -4095);
}

#endif

#endif
