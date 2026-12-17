// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_client_socket.c: the client connects to the system's daemon and checks that the daemon is the system's. It
// also sends and receives frames. No client starts a daemon: the daemon's service does
//
// the internal header comes first, since it sets the macros of the system before any header
#include "tessera_client_internal.h"

#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#include <aclapi.h>
// the user of this process and the owner of the daemon's pipe are advapi32's
#pragma comment(lib, "advapi32.lib")

// The system's daemon opens the process of each client. It reads the facts of the process and waits for its end. The
// daemon's service runs as LocalService, and the security of a user's process gives LocalService no right. The call
// grants LocalService these two rights on this process alone. 1, or 0 where the security of the process did not change
static int tessera_service_granted(void)
{
    _Alignas(8) unsigned char local_service[SECURITY_MAX_SID_SIZE];
    DWORD local_bytes = (DWORD)sizeof(local_service);
    PACL held = NULL;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    if (!CreateWellKnownSid(WinLocalServiceSid, NULL, local_service, &local_bytes) ||
        (GetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, &held, NULL,
                         &descriptor) != ERROR_SUCCESS))
    {
        return 0;
    }
    EXPLICIT_ACCESS_A grant;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &grant, .bytes = sizeof(grant), .val = 0);
    grant.grfAccessPermissions = PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE;
    grant.grfAccessMode = GRANT_ACCESS;
    grant.grfInheritance = NO_INHERITANCE;
    grant.Trustee.TrusteeForm = TRUSTEE_IS_SID;
    grant.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
    // Explicit cast gives the SID where the trustee holds a name, as TRUSTEE_IS_SID tells the call to read it
    grant.Trustee.ptstrName = (LPSTR)local_service;
    PACL granted = NULL;
    const int merged = SetEntriesInAclA(1u, &grant, held, &granted) == ERROR_SUCCESS;
    const int set = merged && (SetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, NULL,
                                               NULL, granted, NULL) == ERROR_SUCCESS);
    LocalFree(granted);
    LocalFree(descriptor);
    return set;
}
#endif

TesseraConnect tessera_connect(TesseraClient *client, const char *endpoint)
{
#if defined(_WIN32)
    // the daemon drops a client whose process it cannot open
    if (!tessera_service_granted())
    {
        return TESSERA_CONNECT_FAILED;
    }
    for (;;)
    {
        // The client asks to read and to write data alone. GENERIC_WRITE holds FILE_CREATE_PIPE_INSTANCE, which
        // the daemon's pipe gives no other user
        client->pipe = CreateFileA(endpoint, GENERIC_READ | FILE_WRITE_DATA | FILE_WRITE_ATTRIBUTES, 0u, NULL,
                                   OPEN_EXISTING, 0u, NULL);
        if (client->pipe != INVALID_HANDLE_VALUE)
        {
            return TESSERA_CONNECT_MADE;
        }
        const DWORD failure = GetLastError();
        if (failure == ERROR_FILE_NOT_FOUND)
        {
            return TESSERA_CONNECT_ABSENT;
        }
        if ((failure != ERROR_PIPE_BUSY) || !WaitNamedPipeA(endpoint, NMPWAIT_WAIT_FOREVER))
        {
            return (GetLastError() == ERROR_FILE_NOT_FOUND) ? TESSERA_CONNECT_ABSENT : TESSERA_CONNECT_FAILED;
        }
    }
#else
    KernelAddressLocal address;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &address, .bytes = sizeof(address), .val = 0);
    address.sun_family = KERNEL_AF_UNIX;
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = endpoint, .cap = PLATFORM_TEXT_TO_TERMINATOR) >=
        sizeof(address.sun_path))
    {
        return TESSERA_CONNECT_FAILED;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address.sun_path, .src = endpoint,
               .bytes =
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = endpoint, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
    // the connection closes on exec: a program this process starts never leaves its job open
    client->socket_descriptor = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM | KERNEL_SOCK_CLOEXEC, 0);
    if (client->socket_descriptor < 0)
    {
        return TESSERA_CONNECT_FAILED;
    }
    if (kernel_connect(client->socket_descriptor, (const void *)&address, sizeof(address)) == 0)
    {
        return TESSERA_CONNECT_MADE;
    }
    const int failure = kernel_error_last();
    kernel_close(client->socket_descriptor);
    client->socket_descriptor = -1;
    return ((failure == KERNEL_ENOENT) || (failure == KERNEL_ECONNREFUSED)) ? TESSERA_CONNECT_ABSENT
                                                                            : TESSERA_CONNECT_FAILED;
#endif
}

#if defined(_WIN32)
// The user of this process's token into `user`, and the owner that the token gives what it makes into `owner`. Each
// takes `bytes` at most. 1, or 0 where either does not read. An elevated token gives its objects the group of the
// administrators, and a token of another kind gives them its user
static int tessera_process_user(unsigned char *user, unsigned char *owner, DWORD bytes)
{
    HANDLE token = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return 0;
    }
    DWORD length = 0u;
    const int read = GetTokenInformation(token, TokenUser, user, bytes, &length) &&
                     GetTokenInformation(token, TokenOwner, owner, bytes, &length);
    CloseHandle(token);
    return read && IsValidSid(((const TOKEN_USER *)user)->User.Sid) && IsValidSid(((const TOKEN_OWNER *)owner)->Owner);
}
#else
// the facts of the folder that holds `path`, its name cut at its last separator: 1, or 0 where it is no folder, a
// link, or not there
static int tessera_folder_of(const char *path, char *folder, KernelFacts *facts)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const separator =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = length, .byte = (uint8_t)'/');
    // the cut keeps the separator, as the folder's length is the cut less one
    const size_t cut = (separator != NULL) ? ((size_t)(separator - path) + 1u) : 0u;
    // a path with no folder, or the root alone, holds no folder that the check reads
    if ((cut <= 1u) || (cut > ENGINE_PATH_CAPACITY))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = path, .bytes = cut - 1u);
    folder[cut - 1u] = '\0';
    return (kernel_lstat(folder, facts) == 0) && KERNEL_S_ISDIR(facts->st_mode);
}
#endif

int tessera_daemon_trusted(const TesseraClient *client, const char *endpoint)
{
#if defined(_WIN32)
    (void)endpoint;
    // The owner of the pipe is the owner that the token of the process that created its first instance gives. The
    // daemon creates the first instance, and no other user may create another. Only a process with the right to restore
    // files sets an owner other than its own. A user's client reads the owner of the pipe, and no process's token
    _Alignas(8) unsigned char own[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    _Alignas(8) unsigned char owned_by[sizeof(TOKEN_OWNER) + SECURITY_MAX_SID_SIZE];
    _Alignas(8) unsigned char local_service[SECURITY_MAX_SID_SIZE];
    DWORD local_bytes = (DWORD)sizeof(local_service);
    PSID owner = NULL;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    if (!tessera_process_user(own, owned_by, sizeof(own)) ||
        !CreateWellKnownSid(WinLocalServiceSid, NULL, local_service, &local_bytes) ||
        (GetSecurityInfo(client->pipe, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, &owner, NULL, NULL, NULL,
                         &descriptor) != ERROR_SUCCESS))
    {
        return 0;
    }
    // the system's service runs as LocalService. A daemon that this user started by hand makes the pipe as this user
    const int trusted = (owner != NULL) && IsValidSid(owner) &&
                        (EqualSid(owner, (PSID)local_service) || EqualSid(owner, ((const TOKEN_USER *)own)->User.Sid) ||
                         EqualSid(owner, ((const TOKEN_OWNER *)owned_by)->Owner));
    LocalFree(descriptor);
    return trusted;
#else
    unsigned int answering = 0u;
    char folder[ENGINE_PATH_CAPACITY];
    char parent[ENGINE_PATH_CAPACITY];
    KernelFacts held;
    KernelFacts holder;
    if (!platform_socket_peer_user(client->socket_descriptor, &answering) ||
        !tessera_folder_of(endpoint, folder, &held) || !tessera_folder_of(folder, parent, &holder))
    {
        return 0;
    }
    // The folder of the endpoint is the daemon's: its owner is the user of the process that answers, and no other user
    // writes it. Root or this user alone writes the folder above it. No other user can then put it there
    const unsigned int written_by_others = 022u;
    const unsigned int own = kernel_getuid();
    return ((unsigned int)held.st_uid == answering) && (((unsigned int)held.st_mode & written_by_others) == 0u) &&
           (((unsigned int)holder.st_uid == 0u) || ((unsigned int)holder.st_uid == own)) &&
           (((unsigned int)holder.st_mode & written_by_others) == 0u);
#endif
}

int tessera_send(const TesseraClient *client, const TesseraFrame *frame)
{
    unsigned char bytes[TESSERA_FRAME_BYTES];
    if (!tessera_frame_pack(frame, bytes))
    {
        return 0;
    }
    // The thread that measures and the caller share the socket. A frame goes out in one write of 128 bytes, and the
    // kernel queues one write of that size to a local socket whole. So the frames of the two threads never mix
    unsigned int sent = 0u;
    int ok = 1;
    while (ok && (sent < TESSERA_FRAME_BYTES))
    {
#if defined(_WIN32)
        DWORD moved = 0u;
        ok = WriteFile(client->pipe, bytes + sent, TESSERA_FRAME_BYTES - sent, &moved, NULL) && (moved != 0u);
#else
        const kernel_ssize moved = kernel_write(client->socket_descriptor, bytes + sent, TESSERA_FRAME_BYTES - sent);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        ok = moved > 0;
#endif
        // a count of bytes moved is positive and at max one frame
        sent += ok ? (unsigned int)moved : 0u;
    }
    return ok;
}

int tessera_receive(const TesseraClient *client, TesseraFrame *frame)
{
    unsigned char bytes[TESSERA_FRAME_BYTES];
    unsigned int got = 0u;
    while (got < TESSERA_FRAME_BYTES)
    {
#if defined(_WIN32)
        DWORD moved = 0u;
        if (!ReadFile(client->pipe, bytes + got, TESSERA_FRAME_BYTES - got, &moved, NULL) || (moved == 0u))
        {
            return 0;
        }
#else
        const kernel_ssize moved = kernel_read(client->socket_descriptor, bytes + got, TESSERA_FRAME_BYTES - got);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (moved <= 0)
        {
            return 0;
        }
#endif
        // a count of bytes moved is positive and at max one frame
        got += (unsigned int)moved;
    }
    return tessera_frame_unpack(bytes, frame);
}

unsigned long long tessera_client_now(void)
{
    return platform_clock_ns() / 1000ULL;
}

int tessera_readable(const TesseraClient *client, unsigned long long deadline)
{
    if (deadline == 0ULL)
    {
        return 1;
    }
    for (;;)
    {
        const unsigned long long now = tessera_client_now();
#if defined(_WIN32)
        DWORD waiting = 0u;
        if (!PeekNamedPipe(client->pipe, NULL, 0u, NULL, &waiting, NULL))
        {
            return -1;
        }
        if (waiting != 0u)
        {
            return 1;
        }
        if (now >= deadline)
        {
            return 0;
        }
        // a synchronous pipe has no timed read, and the call looks at the bytes that wait every few milliseconds
        Sleep(TESSERA_CLIENT_LOOK_MILLISECONDS);
#else
        if (now >= deadline)
        {
            return 0;
        }
        const unsigned long long left = ((deadline - now) + 999ULL) / 1000ULL;
        KernelWait watched = {client->socket_descriptor, KERNEL_POLLIN, 0};
        // the bound keeps the milliseconds left below 2^31 here, and they narrow to int exactly
        const int ready = kernel_poll(&watched, 1u, (int)((left < 0x7FFFFFFFULL) ? left : 0x7FFFFFFFULL));
        if ((ready < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (ready < 0)
        {
            return -1;
        }
        if (ready > 0)
        {
            return 1;
        }
#endif
    }
}

void tessera_frame_start(const TesseraClient *client, TesseraFrame *frame, unsigned int type)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .bytes = sizeof(*frame), .val = 0);
    frame->magic = TESSERA_MAGIC;
    frame->version = TESSERA_VERSION;
    frame->type = type;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = frame->device, .src = client->device, .bytes = TESSERA_DEVICE_BYTES);
    frame->signum = client->signum;
    frame->identity = client->identity;
    frame->luid = client->luid;
}
