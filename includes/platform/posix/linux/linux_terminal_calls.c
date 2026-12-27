// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_terminal_calls.c: the calls of posix_kernel.h on Linux for pseudo-terminals and for the path of the image that
// holds an address. A pseudo-terminal comes from /dev/ptmx and its ioctls. The image comes from the maps of the process
// in /proc/self/maps
#if defined(__linux__)

#include "../../platform.h"
#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "linux_kernel.h"
#include "linux_runtime.h"
#include "memoria_operor/memoria_operor.h"

// The requests of the terminals of Linux: the lock of a pseudo-terminal, the open of its other end, and its number.
// Then the set of its size, and the terminal that controls the process
#define LINUX_TIOCSPTLCK 0x40045431UL
#define LINUX_TIOCGPTPEER 0x5441UL
#define LINUX_TIOCGPTN 0x80045430UL
#define LINUX_TIOCSWINSZ 0x5414UL
#define LINUX_TIOCSCTTY 0x540EUL

int kernel_openpty(int *control, int *terminal, const KernelWindow *size)
{
    const int master = kernel_open("/dev/ptmx", KERNEL_O_RDWR | KERNEL_O_NOCTTY | KERNEL_O_CLOEXEC, 0u);
    if (master < 0)
    {
        return -1;
    }
    int unlocked = 0;
    // the other end opened through the pseudo-terminal itself, or by the path of its number on a kernel before 4.13
    int peer = -1;
    if (kernel_ioctl(master, LINUX_TIOCSPTLCK, &unlocked) == 0)
    {
        // Explicit cast carries the flags of the open of the other end as the word of the request
        peer = linux_answered_int(linux_call3(LINUX_CALL_IOCTL, (long)master, (long)LINUX_TIOCGPTPEER,
                                              (long)(KERNEL_O_RDWR | KERNEL_O_NOCTTY | KERNEL_O_CLOEXEC)));
        unsigned int number = 0u;
        if ((peer < 0) && (kernel_ioctl(master, LINUX_TIOCGPTN, &number) == 0))
        {
            char path[32];
            VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&path_line, "/dev/pts/");
            mmgr_line_decimal(&path_line, number, 1u);
            (void)mmgr_line_finish(&path_line);
            peer = kernel_open(path, KERNEL_O_RDWR | KERNEL_O_NOCTTY | KERNEL_O_CLOEXEC, 0u);
        }
    }
    if (peer < 0)
    {
        (void)kernel_close(master);
        return -1;
    }
    if ((size != EMBED_NULL) && (kernel_window_set(master, size) != 0))
    {
        (void)kernel_close(peer);
        (void)kernel_close(master);
        return -1;
    }
    *control = master;
    *terminal = peer;
    return 0;
}

// the request of the bytes that wait for a read
#define LINUX_FIONREAD 0x541BUL

int kernel_bytes_ready(int descriptor, int *count)
{
    const int answer = kernel_ioctl(descriptor, LINUX_FIONREAD, count);
    // the kernel writes the count where the call is no error, which kernel_ioctl answers as 0
    linux_written((answer == 0) ? 0L : -1L, count, EMBED_SIZEOF(*count));
    return answer;
}

int kernel_window_set(int descriptor, const KernelWindow *size)
{
    // Explicit cast takes the size as the word of the request, which the kernel only reads
    return kernel_ioctl(descriptor, LINUX_TIOCSWINSZ, (void *)size); // NOSONAR
}

int kernel_login_tty(int terminal)
{
    if ((kernel_setsid() < 0) || (kernel_ioctl(terminal, LINUX_TIOCSCTTY, EMBED_NULL) != 0))
    {
        return -1;
    }
    for (int stream = KERNEL_STDIN; stream <= KERNEL_STDERR; stream += 1)
    {
        if (kernel_dup2(terminal, stream) < 0)
        {
            return -1;
        }
    }
    if (terminal > KERNEL_STDERR)
    {
        (void)kernel_close(terminal);
    }
    return 0;
}

// ---- the module ----

// the bytes of one line of the maps of the process that the read holds at most
#define LINUX_MAPS_LINE_BYTES 4352u

embed_word kernel_page_bytes(void)
{
    // the bytes of a page that the kernel gave at the start, or 4096 where it gave none
    return (linux_start()->page_bytes != 0UL) ? (embed_word)linux_start()->page_bytes : 4096u;
}

unsigned long kernel_hardware_caps(void)
{
    return linux_start()->hardware_caps;
}

embed_word kernel_program_path(char *path, embed_word capacity)
{
    // readlink writes no terminator, and a link that fills the room can lack its end
    const kernel_ssize read = kernel_readlink("/proc/self/exe", path, capacity - 1u);
    // a count that readlink gives is the bytes that it wrote, below the room that it got
    if ((read <= 0) || ((embed_word)read >= (capacity - 1u)))
    {
        return 0u;
    }
    path[(embed_word)read] = '\0';
    return (embed_word)read;
}

embed_word kernel_module_path(const void *address, char *path, embed_word capacity, embed_u64 *base)
{
    const int descriptor = kernel_open("/proc/self/maps", KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    if (descriptor < 0)
    {
        return 0u;
    }
    // Explicit cast reads the address as the number that the maps write
    const embed_u64 sought = (embed_u64)(embed_address)address;
    char bytes[LINUX_MAPS_LINE_BYTES * 2u];
    embed_word held = 0u;
    embed_word found = 0u;
    int ended = 0;
    while ((found == 0u) && !ended)
    {
        const kernel_ssize read = kernel_read(descriptor, bytes + held, EMBED_SIZEOF(bytes) - 1u - held);
        ended = (read <= 0);
        // Explicit cast takes the count of the bytes read, which the room bounds
        held += ended ? 0u : (embed_word)read;
        bytes[held] = '\0';
        // each whole line in the buffer: its range, and its path where it maps a file
        embed_word at = 0u;
        // the lines end at a cut line, at the line that maps the address, and at the end of the buffer
        int going = 1;
        while (going)
        {
            const embed_word line_length =
                EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = bytes + at, .cap = held - at, .other = "\n");
            if (((at + line_length) >= held) && !ended)
            {
                going = 0;
                continue;
            }
            const char *const line = bytes + at;
            const char *end = line;
            const embed_u64 start =
                (embed_u64)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line, .end = &end, .base = 16u);
            const embed_u64 stop = (*end == '-') ? (embed_u64)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                         .src = end + 1, .end = EMBED_NULL, .base = 16u)
                                                 : 0ULL;
            const char *const slash =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = line_length, .byte = '/');
            if ((sought >= start) && (sought < stop) && (slash != EMBED_NULL))
            {
                // the offset in the file, the third field: the first byte of the image maps at the start less it
                const char *field = end;
                field += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = field, .cap = line_length, .other = " ");
                field += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = field, .cap = line_length, .other = " ");
                field += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = field, .cap = line_length, .other = " ");
                const embed_u64 offset = (embed_u64)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = field,
                                                               .end = EMBED_NULL, .base = 16u);
                if (base != EMBED_NULL)
                {
                    *base = start - offset;
                }
                // the path runs from its first slash to the end of the line
                const embed_word length = line_length - (embed_word)(slash - line);
                if (path == EMBED_NULL)
                {
                    found = 1u;
                }
                else if (length < capacity)
                {
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = slash, .bytes = length);
                    path[length] = '\0';
                    found = length;
                }
                going = 0;
                continue;
            }
            at += line_length + 1u;
            if (at >= held)
            {
                going = 0;
                continue;
            }
        }
        // the part of a line that the read cut goes to the start, for the next read to finish it
        const embed_word retained = (at < held) ? (held - at) : 0u;
        if ((retained > 0u) && (at > 0u))
        {
            EMBED_CALL(memor.move_down, MemoriaCfg, .dst = bytes, .src = bytes + at, .bytes = retained);
        }
        held = (retained < LINUX_MAPS_LINE_BYTES) ? retained : 0u;
    }
    (void)kernel_close(descriptor);
    return found;
}

#endif
