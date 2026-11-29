// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_resolver.c: the address of the internet of a host, with no C library. A dotted address is its own address. A
// name comes from /etc/hosts, or from the first server of names of /etc/resolv.conf that answers. The question is one
// of DNS over UDP for a record of type A, as RFC 1035 lays them
#if !defined(_WIN32)

#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "posix_kernel.h"

// the bytes of the largest file of hosts or of servers that the resolver reads, and of a message of DNS over UDP
#define RESOLVER_FILE_BYTES 65536u
#define RESOLVER_MESSAGE_BYTES 512u

// the servers of names that the resolver asks at most, and the milliseconds that it waits for each
#define RESOLVER_SERVERS_MOST 3u
#define RESOLVER_WAIT_MILLISECONDS 2000

// The 4 bytes of a dotted address `text` of `length` bytes, in the order of the network: 1, or 0 where it is none
static int resolver_dotted(const char *text, size_t length, embed_u32 *address)
{
    embed_u32 value = 0u;
    size_t at = 0u;
    for (unsigned int part = 0u; part < 4u; part += 1u)
    {
        const size_t digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = length - at, .other = "0123456789");
        if ((digits == 0u) || (digits > 3u))
        {
            return 0;
        }
        char piece[4];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece, .src = text + at, .bytes = digits);
        piece[digits] = '\0';
        const long number = (long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = piece, .end = NULL);
        if (number > 255L)
        {
            return 0;
        }
        // Explicit cast narrows a part of 0 to 255
        value = (value << 8u) | (embed_u32)number;
        at += digits;
        if (part < 3u)
        {
            if ((at >= length) || (text[at] != '.'))
            {
                return 0;
            }
            at += 1u;
        }
    }
    if (at != length)
    {
        return 0;
    }
    // the bytes in the order of the network, the first part first in memory
    const unsigned char bytes[4] = {(unsigned char)(value >> 24u), (unsigned char)(value >> 16u),
                                    (unsigned char)(value >> 8u), (unsigned char)value};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address, .src = bytes, .bytes = 4u);
    return 1;
}

// the bytes of the file at `path` into `bytes` of RESOLVER_FILE_BYTES, terminated: their count, or 0
static size_t resolver_file_read(const char *path, char *bytes)
{
    const int descriptor = kernel_open(path, KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    if (descriptor < 0)
    {
        return 0u;
    }
    size_t held = 0u;
    kernel_ssize read = 1;
    while ((read > 0) && (held < (RESOLVER_FILE_BYTES - 1u)))
    {
        read = kernel_read(descriptor, bytes + held, RESOLVER_FILE_BYTES - 1u - held);
        // Explicit cast takes the count of the bytes read, which the room bounds
        held += (read > 0) ? (size_t)read : 0u;
    }
    (void)kernel_close(descriptor);
    bytes[held] = '\0';
    return held;
}

// The next word of the line at `*at` of `text`, its bytes and its length, past the blanks. NULL at the end of the line
// or at a comment
static const char *resolver_word(const char *text, size_t *at, size_t *length)
{
    *at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + *at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = " \t\r");
    if ((text[*at] == '\0') || (text[*at] == '\n') || (text[*at] == '#'))
    {
        return NULL;
    }
    const char *const word = text + *at;
    *length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = " \t\r\n#");
    *at += *length;
    return word;
}

// the place past the end of the line at `at` of `text`
static size_t resolver_line_ended(const char *text, size_t at)
{
    at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = "\n");
    return (text[at] == '\n') ? (at + 1u) : at;
}

// the address of `host` of `length` from /etc/hosts: 1, or 0 where the file names no address of the internet for it
static int resolver_hosts(const char *host, size_t length, embed_u32 *address)
{
    static char s_hosts[RESOLVER_FILE_BYTES];
    const size_t held = resolver_file_read("/etc/hosts", s_hosts);
    size_t at = 0u;
    while (at < held)
    {
        size_t line = at;
        size_t word_length = 0u;
        const char *const first = resolver_word(s_hosts, &line, &word_length);
        embed_u32 found = 0u;
        if ((first != NULL) && resolver_dotted(first, word_length, &found))
        {
            size_t name_length = 0u;
            for (const char *name = resolver_word(s_hosts, &line, &name_length); name != NULL;
                 name = resolver_word(s_hosts, &line, &name_length))
            {
                if ((name_length == length) &&
                    EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .cap = name_length, .other = host,
                               .other_cap = length, .ci = EMBED_TRUE))
                {
                    *address = found;
                    return 1;
                }
            }
        }
        at = resolver_line_ended(s_hosts, line);
    }
    return 0;
}

// the question of DNS for the record of type A of `host`, into `message`: its bytes, or 0 where a label is too long
static size_t resolver_question(const char *host, size_t length, embed_u16 id, unsigned char *message)
{
    // the head: the number, recursion desired, one question
    const unsigned char head[12] = {(unsigned char)(id >> 8u),
                                    (unsigned char)id,
                                    0x01u,
                                    0x00u,
                                    0x00u,
                                    0x01u,
                                    0x00u,
                                    0x00u,
                                    0x00u,
                                    0x00u,
                                    0x00u,
                                    0x00u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = message, .src = head, .bytes = sizeof(head));
    size_t at = sizeof(head);
    size_t read = 0u;
    while (read < length)
    {
        const size_t label =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = host + read, .cap = length - read, .other = ".");
        if ((label == 0u) || (label > 63u) || ((at + label + 6u) > RESOLVER_MESSAGE_BYTES))
        {
            return 0u;
        }
        // Explicit cast narrows the length of a label, at max 63
        message[at] = (unsigned char)label;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = message + at + 1u, .src = host + read, .bytes = label);
        at += label + 1u;
        read += label + ((read + label < length) ? 1u : 0u);
    }
    // the end of the name, then the type A and the class of the internet
    const unsigned char tail[5] = {0x00u, 0x00u, 0x01u, 0x00u, 0x01u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = message + at, .src = tail, .bytes = sizeof(tail));
    return at + sizeof(tail);
}

// the place past the name at `at` of the answer of `count`, its labels or a pointer of compression, or 0 past the end
static size_t resolver_name_skipped(const unsigned char *answer, size_t count, size_t at)
{
    while (at < count)
    {
        const unsigned char label = answer[at];
        if (label == 0u)
        {
            return at + 1u;
        }
        if ((label & 0xC0u) == 0xC0u)
        {
            return at + 2u;
        }
        at += (size_t)label + 1u;
    }
    return 0u;
}

// The address of the first record of type A of the answer `answer` of `count` to question `id`: 1, or 0
static int resolver_answer_read(const unsigned char *answer, size_t count, embed_u16 id, embed_u32 *address)
{
    if ((count < 12u) || (((answer[0] << 8u) | answer[1]) != id) || ((answer[3] & 0x0Fu) != 0u))
    {
        return 0;
    }
    const unsigned int questions = ((unsigned int)answer[4] << 8u) | answer[5];
    const unsigned int records = ((unsigned int)answer[6] << 8u) | answer[7];
    size_t at = 12u;
    for (unsigned int question = 0u; (question < questions) && (at != 0u); question += 1u)
    {
        at = resolver_name_skipped(answer, count, at);
        at = (at != 0u) ? (at + 4u) : 0u;
    }
    for (unsigned int record = 0u; (record < records) && (at != 0u) && (at < count); record += 1u)
    {
        at = resolver_name_skipped(answer, count, at);
        if ((at == 0u) || ((at + 10u) > count))
        {
            return 0;
        }
        const unsigned int kind = ((unsigned int)answer[at] << 8u) | answer[at + 1u];
        const size_t data = ((size_t)answer[at + 8u] << 8u) | answer[at + 9u];
        at += 10u;
        if ((at + data) > count)
        {
            return 0;
        }
        if ((kind == 1u) && (data == 4u))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address, .src = answer + at, .bytes = 4u);
            return 1;
        }
        at += data;
    }
    return 0;
}

// The address of `host` from the server of names at `server`: 1, or 0 where it gave no answer in time
static int resolver_asked(embed_u32 server, const char *host, size_t length, embed_u32 *address)
{
    unsigned char message[RESOLVER_MESSAGE_BYTES];
    // a number of the question from the clock, which the answer repeats
    KernelTime now = {0, 0L};
    (void)kernel_clock_gettime(KERNEL_CLOCK_MONOTONIC, &now);
    // Explicit cast takes the low 16 bits of the nanoseconds of the clock
    const embed_u16 id = (embed_u16)(now.tv_nsec ^ (now.tv_nsec >> 16u));
    const size_t asked = resolver_question(host, length, id, message);
    const int socket = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_DGRAM, KERNEL_IPPROTO_UDP);
    if ((asked == 0u) || (socket < 0))
    {
        if (socket >= 0)
        {
            (void)kernel_close(socket);
        }
        return 0;
    }
    KernelAddressIp to;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &to, .bytes = sizeof(to), .val = 0);
#if defined(__APPLE__)
    to.sin_len = sizeof(to);
    int kernel_host_address(const char *host, unsigned int port, KernelAddressIp *address)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = address, .bytes = sizeof(*address), .val = 0);
#if defined(__APPLE__)
        address->sin_len = sizeof(*address);
#endif
        address->sin_family = KERNEL_AF_INET;
        // Explicit cast narrows the port, which a port of the internet holds in 16 bits
        address->sin_port = kernel_htons((unsigned short)port);
        return kernel_address_found(host, &address->sin_addr.s_addr);
    }

#endif
    to.sin_family = KERNEL_AF_INET;
    // the port of DNS, in the order of the network
    to.sin_port = kernel_htons(53u);
    to.sin_addr.s_addr = server;
    int found = 0;
    if ((kernel_connect(socket, &to, sizeof(to)) == 0) &&
        (kernel_send(socket, message, asked, 0) == (kernel_ssize)asked))
    {
        KernelWait wait = {socket, KERNEL_POLLIN, 0};
        if (kernel_poll(&wait, 1u, RESOLVER_WAIT_MILLISECONDS) == 1)
        {
            const kernel_ssize got = kernel_recv(socket, message, sizeof(message), 0);
            // Explicit cast takes the count of the bytes of the answer, which its room bounds
            found = (got > 0) && resolver_answer_read(message, (size_t)got, id, address);
        }
    }
    (void)kernel_close(socket);
    return found;
}

int kernel_address_found(const char *host, embed_u32 *address)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = host, .cap = 254u);
    if ((length == 0u) || (length > 253u))
    {
        return -1;
    }
    if (resolver_dotted(host, length, address) || resolver_hosts(host, length, address))
    {
        return 0;
    }
    static char s_servers[RESOLVER_FILE_BYTES];
    const size_t held = resolver_file_read("/etc/resolv.conf", s_servers);
    unsigned int asked = 0u;
    size_t at = 0u;
    while ((at < held) && (asked < RESOLVER_SERVERS_MOST))
    {
        size_t line = at;
        size_t word_length = 0u;
        const char *const word = resolver_word(s_servers, &line, &word_length);
        if ((word != NULL) && (word_length == 10u) &&
            EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = word, .cap = word_length, .other = "nameserver",
                       .other_cap = 10u, .ci = EMBED_FALSE))
        {
            size_t server_length = 0u;
            const char *const server_text = resolver_word(s_servers, &line, &server_length);
            embed_u32 server = 0u;
            if ((server_text != NULL) && resolver_dotted(server_text, server_length, &server))
            {
                asked += 1u;
                if (resolver_asked(server, host, length, address))
                {
                    return 0;
                }
            }
        }
        at = resolver_line_ended(s_servers, line);
    }
    return -1;
}

int kernel_host_address(const char *host, unsigned int port, KernelAddressIp *address)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = address, .bytes = sizeof(*address), .val = 0);
#if defined(__APPLE__)
    address->sin_len = sizeof(*address);
#endif
    address->sin_family = KERNEL_AF_INET;
    // Explicit cast narrows the port, which a port of the internet holds in 16 bits
    address->sin_port = kernel_htons((unsigned short)port);
    return kernel_address_found(host, &address->sin_addr.s_addr);
}

#endif
