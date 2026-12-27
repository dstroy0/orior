// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_socket_calls.c: the calls of posix_kernel.h on Linux for sockets, waits and notices of files. Also the
// descriptors that a local socket carries. Each goes through the instruction of the system call
#if defined(__linux__)

#include "../posix_kernel.h"
#include "linux_kernel.h"
#include "linux_runtime.h"
#include "memoria_operor/memoria_operor.h"

// ---- sockets ----

int kernel_socket(int family, int kind, int protocol)
{
    return linux_answered_int(linux_call3(LINUX_CALL_SOCKET, (long)family, (long)kind, (long)protocol));
}

int kernel_socketpair(int family, int kind, int protocol, int ends[2])
{
    // Explicit casts carry the words of the call as the words of the instruction
    const long answer = linux_call4(LINUX_CALL_SOCKETPAIR, (long)family, (long)kind, (long)protocol, (long)ends);
    linux_written(answer, ends, 2u * EMBED_SIZEOF(int));
    return linux_answered_int(answer);
}

int kernel_bind(int socket, const void *address, kernel_socklen length)
{
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered_int(linux_call3(LINUX_CALL_BIND, (long)socket, (long)address, (long)length));
}

int kernel_listen(int socket, int backlog)
{
    return linux_answered_int(linux_call2(LINUX_CALL_LISTEN, (long)socket, (long)backlog));
}

int kernel_accept(int socket, void *address, kernel_socklen *length)
{
    // Explicit casts carry the words of the call as the words of the instruction
    const long answer = linux_call4(LINUX_CALL_ACCEPT4, (long)socket, (long)address, (long)length, 0L);
    linux_written(answer, length, EMBED_SIZEOF(*length));
    linux_written(answer, address, (length != EMBED_NULL) ? (embed_word)*length : 0u);
    return linux_answered_int(answer);
}

int kernel_connect(int socket, const void *address, kernel_socklen length)
{
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered_int(linux_call3(LINUX_CALL_CONNECT, (long)socket, (long)address, (long)length));
}

kernel_ssize kernel_send(int socket, const void *bytes, embed_word count, int flags)
{
    linux_passed();
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered(linux_call6(LINUX_CALL_SENDTO, (long)socket, (long)bytes, (long)count, (long)flags, 0L, 0L));
}

kernel_ssize kernel_recv(int socket, void *bytes, embed_word count, int flags)
{
    // Explicit casts carry the words of the call as the words of the instruction
    const long answer = linux_call6(LINUX_CALL_RECVFROM, (long)socket, (long)bytes, (long)count, (long)flags, 0L, 0L);
    // Explicit cast takes the count of the bytes read, which linux_written reads only where the answer is no error
    linux_written(answer, bytes, (embed_word)answer);
    linux_taken(answer);
    return linux_answered(answer);
}

int kernel_shutdown(int socket, int how)
{
    return linux_answered_int(linux_call2(LINUX_CALL_SHUTDOWN, (long)socket, (long)how));
}

int kernel_setsockopt(int socket, int level, int name, const void *value, kernel_socklen length)
{
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered_int(
        linux_call5(LINUX_CALL_SETSOCKOPT, (long)socket, (long)level, (long)name, (long)value, (long)length));
}

int kernel_getsockopt(int socket, int level, int name, void *value, kernel_socklen *length)
{
    // Explicit casts carry the words of the call as the words of the instruction
    const long answer =
        linux_call5(LINUX_CALL_GETSOCKOPT, (long)socket, (long)level, (long)name, (long)value, (long)length);
    linux_written(answer, length, EMBED_SIZEOF(*length));
    linux_written(answer, value, (embed_word)*length);
    return linux_answered_int(answer);
}

int kernel_getsockname(int socket, void *address, kernel_socklen *length)
{
    // Explicit casts carry the words of the call as the words of the instruction
    const long answer = linux_call3(LINUX_CALL_GETSOCKNAME, (long)socket, (long)address, (long)length);
    linux_written(answer, length, EMBED_SIZEOF(*length));
    linux_written(answer, address, (embed_word)*length);
    return linux_answered_int(answer);
}

// a message of sendmsg and recvmsg, as the kernel of Linux lays it
typedef struct
{
    void *name;
    unsigned int name_length;
    KernelPiece *pieces;
    embed_word piece_count;
    void *control;
    embed_word control_length;
    int flags;
} LinuxMessage;

// the head of one part of the control of a message, its data after it, as cmsghdr lays it on Linux
typedef struct
{
    embed_word length;
    int level;
    int kind;
} LinuxControlHead;

// the descriptors that one message carries at most
#define LINUX_DESCRIPTORS_CARRIED 16u

// the bytes of a part of the control with `bytes` of data, its head among them, and its room to the next part
#define LINUX_CONTROL_LENGTH(bytes_) (EMBED_SIZEOF(LinuxControlHead) + (bytes_))
#define LINUX_CONTROL_SPACE(bytes_) ((EMBED_SIZEOF(LinuxControlHead) + (bytes_) + 7u) & ~(embed_word)7u)

kernel_ssize kernel_send_descriptors(int socket, const void *bytes, embed_word count, const int *descriptors,
                                     unsigned int descriptor_count, int flags)
{
    if (descriptor_count > LINUX_DESCRIPTORS_CARRIED)
    {
        return linux_answered(-KERNEL_EINVAL);
    }
    // the control in words of 8 bytes, which holds its head at the alignment of the kernel
    embed_u64 control[(LINUX_CONTROL_SPACE(EMBED_SIZEOF(int) * LINUX_DESCRIPTORS_CARRIED) + 7u) / 8u];
    // Explicit cast takes the piece as the bytes of the call, which the kernel only reads
    KernelPiece piece = {(void *)bytes, count}; // NOSONAR
    LinuxMessage message;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &message, .bytes = EMBED_SIZEOF(message), .val = 0);
    message.pieces = &piece;
    message.piece_count = 1u;
    if (descriptor_count > 0u)
    {
        // Explicit cast reads the words of the control as its head
        LinuxControlHead *const head = (LinuxControlHead *)control;
        head->length = LINUX_CONTROL_LENGTH(EMBED_SIZEOF(int) * descriptor_count);
        head->level = KERNEL_SOL_SOCKET;
        head->kind = KERNEL_SCM_RIGHTS;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head + 1, .src = descriptors,
                   .bytes = EMBED_SIZEOF(int) * descriptor_count);
        message.control = control;
        message.control_length = LINUX_CONTROL_SPACE(EMBED_SIZEOF(int) * descriptor_count);
    }
    linux_passed();
    long answer = -KERNEL_EINTR;
    while (answer == -KERNEL_EINTR)
    {
        answer = linux_call3(LINUX_CALL_SENDMSG, (long)socket, (long)&message, (long)(flags | KERNEL_MSG_NOSIGNAL));
    }
    return linux_answered(answer);
}

kernel_ssize kernel_receive_descriptors(int socket, void *bytes, embed_word count, int *descriptors,
                                        unsigned int capacity, unsigned int *received)
{
    embed_u64 control[(LINUX_CONTROL_SPACE(EMBED_SIZEOF(int) * LINUX_DESCRIPTORS_CARRIED) + 7u) / 8u];
    KernelPiece piece = {bytes, count};
    LinuxMessage message;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &message, .bytes = EMBED_SIZEOF(message), .val = 0);
    message.pieces = &piece;
    message.piece_count = 1u;
    message.control = control;
    message.control_length = EMBED_SIZEOF(control);
    long answer = -KERNEL_EINTR;
    while (answer == -KERNEL_EINTR)
    {
        answer = linux_call3(LINUX_CALL_RECVMSG, (long)socket, (long)&message, (long)KERNEL_MSG_CMSG_CLOEXEC);
    }
    // Explicit cast takes the count of the bytes read, which linux_written reads only where the answer is no error
    linux_written(answer, bytes, (embed_word)answer);
    linux_written(answer, control, message.control_length);
    linux_taken(answer);
    *received = 0u;
    if (linux_answered(answer) < 0L)
    {
        return -1;
    }
    // each part of the control that holds rights, its descriptors taken to the capacity and the rest closed
    embed_word at = 0u;
    while ((at + EMBED_SIZEOF(LinuxControlHead)) <= message.control_length)
    {
        // Explicit casts read the part of the control at its place in the words
        const LinuxControlHead *const head = (const LinuxControlHead *)((const unsigned char *)control + at);
        if (head->length < EMBED_SIZEOF(LinuxControlHead))
        {
            break;
        }
        if ((head->level == KERNEL_SOL_SOCKET) && (head->kind == KERNEL_SCM_RIGHTS))
        {
            const embed_word carried = (head->length - EMBED_SIZEOF(LinuxControlHead)) / EMBED_SIZEOF(int);
            const int *const fds = (const int *)(const void *)(head + 1);
            for (embed_word one = 0u; one < carried; one += 1u)
            {
                if (*received < capacity)
                {
                    descriptors[*received] = fds[one];
                    *received += 1u;
                }
                else
                {
                    (void)kernel_close(fds[one]);
                }
            }
        }
        at += LINUX_CONTROL_SPACE(head->length - EMBED_SIZEOF(LinuxControlHead));
    }
    return answer;
}

// ---- waits ----

int kernel_poll(KernelWait *waits, unsigned int count, int milliseconds)
{
    KernelTime span = {(embed_i64)(milliseconds / 1000), (long)(milliseconds % 1000) * 1000000L};
    // A negative wait has no bound. The mask of the signals is 8 bytes to the kernel, and the call takes none
    const long answer =
        linux_call5(LINUX_CALL_PPOLL, (long)waits, (long)count, (milliseconds < 0) ? 0L : (long)&span, 0L, 8L);
    // the kernel writes the events of each wait that it read
    linux_written(answer, waits, EMBED_SIZEOF(*waits) * count);
    return linux_answered_int(answer);
}

int kernel_eventfd(unsigned int initial, int flags)
{
    return linux_answered_int(linux_call2(LINUX_CALL_EVENTFD2, (long)initial, (long)flags));
}

int kernel_inotify_init1(int flags)
{
    return linux_answered_int(linux_call1(LINUX_CALL_INOTIFY_INIT1, (long)flags));
}

int kernel_inotify_add_watch(int descriptor, const char *path, embed_u32 events)
{
    return linux_answered_int(linux_call3(LINUX_CALL_INOTIFY_ADD_WATCH, (long)descriptor, (long)path, (long)events));
}

int kernel_inotify_rm_watch(int descriptor, int watch)
{
    return linux_answered_int(linux_call2(LINUX_CALL_INOTIFY_RM_WATCH, (long)descriptor, (long)watch));
}

#endif
