// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_tessera_link.c: the link of a tessera client to the system's daemon on Windows, the daemon's named pipe. The
// client grants the daemon's service the rights on its process that the daemon needs, and checks the owner of the pipe
#include "../../compute/engine/engine_tessera_link/engine_tessera_link_calls.h"
#include "../platform.h"
#include "memoria_operor/memoria_operor.h"

#if (defined(_WIN32))
#define NOMINMAX
#include <windows.h>

#include <aclapi.h>
// the user of this process and the owner of the daemon's pipe are advapi32's
#pragma comment(lib, "advapi32.lib")

// how often a wait with a bound looks for an answer that waits in the pipe
#define TESSERA_LINK_LOOK_MILLISECONDS 20u

// the handle of a link, which the caller holds as a word
static HANDLE tessera_link_handle(unsigned long long link)
{
    // Explicit cast takes the word back as the handle that it widened from
    return (HANDLE)(embed_address)link;
}

// The system's daemon opens the process of each client. It reads the facts of the process and waits for its end. The
// daemon's service runs as LocalService, and the security of a user's process gives LocalService no right. The call
// grants LocalService these two rights on this process alone. 1, or 0 where the security of the process did not change
static int tessera_service_granted(void)
{
    _Alignas(8) unsigned char local_service[SECURITY_MAX_SID_SIZE];
    DWORD local_bytes = (DWORD)EMBED_SIZEOF(local_service);
    PACL held = EMBED_NULL;
    PSECURITY_DESCRIPTOR descriptor = EMBED_NULL;
    if (!CreateWellKnownSid(WinLocalServiceSid, EMBED_NULL, local_service, &local_bytes) ||
        (GetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, EMBED_NULL, EMBED_NULL,
                         &held, EMBED_NULL, &descriptor) != ERROR_SUCCESS))
    {
        return 0;
    }
    EXPLICIT_ACCESS_A grant;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &grant, .bytes = EMBED_SIZEOF(grant), .val = 0);
    grant.grfAccessPermissions = PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE;
    grant.grfAccessMode = GRANT_ACCESS;
    grant.grfInheritance = NO_INHERITANCE;
    grant.Trustee.TrusteeForm = TRUSTEE_IS_SID;
    grant.Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
    // Explicit cast gives the SID where the trustee holds a name, as TRUSTEE_IS_SID tells the call to read it
    grant.Trustee.ptstrName = (LPSTR)local_service;
    PACL granted = EMBED_NULL;
    const int merged = SetEntriesInAclA(1u, &grant, held, &granted) == ERROR_SUCCESS;
    const int set = merged && (SetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION,
                                               EMBED_NULL, EMBED_NULL, granted, EMBED_NULL) == ERROR_SUCCESS);
    LocalFree(granted);
    LocalFree(descriptor);
    return set;
}

TesseraConnect tessera_link_joined(const char *endpoint, unsigned long long *link)
{
    *link = TESSERA_LINK_NONE;
    // the daemon drops a client whose process it cannot open
    if (!tessera_service_granted())
    {
        return TESSERA_CONNECT_FAILED;
    }
    for (;;)
    {
        // The client asks to read and to write data alone. GENERIC_WRITE holds FILE_CREATE_PIPE_INSTANCE, which
        // the daemon's pipe gives no other user
        const HANDLE pipe = CreateFileA(endpoint, GENERIC_READ | FILE_WRITE_DATA | FILE_WRITE_ATTRIBUTES, 0u,
                                        EMBED_NULL, OPEN_EXISTING, 0u, EMBED_NULL);
        if (pipe != INVALID_HANDLE_VALUE)
        {
            // Explicit cast keeps the handle as the word that the caller holds
            *link = (unsigned long long)(embed_address)pipe;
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
}

// The user of this process's token into `user`, and the owner that the token gives what it makes into `owner`. Each
// takes `bytes` at most. 1, or 0 where either does not read. An elevated token gives its objects the group of the
// administrators, and a token of another kind gives them its user
static int tessera_process_user(unsigned char *user, unsigned char *owner, DWORD bytes)
{
    HANDLE token = EMBED_NULL;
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

int tessera_link_trusted(unsigned long long link, const char *endpoint)
{
    (void)endpoint;
    // The owner of the pipe is the owner that the token of the process that created its first instance gives. The
    // daemon creates the first instance, and no other user may create another. Only a process with the right to restore
    // files sets an owner other than its own. A user's client reads the owner of the pipe, and no process's token
    _Alignas(8) unsigned char own[EMBED_SIZEOF(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    _Alignas(8) unsigned char owned_by[EMBED_SIZEOF(TOKEN_OWNER) + SECURITY_MAX_SID_SIZE];
    _Alignas(8) unsigned char local_service[SECURITY_MAX_SID_SIZE];
    DWORD local_bytes = (DWORD)EMBED_SIZEOF(local_service);
    PSID owner = EMBED_NULL;
    PSECURITY_DESCRIPTOR descriptor = EMBED_NULL;
    if (!tessera_process_user(own, owned_by, EMBED_SIZEOF(own)) ||
        !CreateWellKnownSid(WinLocalServiceSid, EMBED_NULL, local_service, &local_bytes) ||
        (GetSecurityInfo(tessera_link_handle(link), SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, &owner, EMBED_NULL,
                         EMBED_NULL, EMBED_NULL, &descriptor) != ERROR_SUCCESS))
    {
        return 0;
    }
    // the system's service runs as LocalService. A daemon that this user started by hand makes the pipe as this user
    const int trusted = (owner != EMBED_NULL) && IsValidSid(owner) &&
                        (EqualSid(owner, (PSID)local_service) || EqualSid(owner, ((const TOKEN_USER *)own)->User.Sid) ||
                         EqualSid(owner, ((const TOKEN_OWNER *)owned_by)->Owner));
    LocalFree(descriptor);
    return trusted;
}

int tessera_link_written(unsigned long long link, const unsigned char *bytes, unsigned int size)
{
    unsigned int sent = 0u;
    int ok = 1;
    while (ok && (sent < size))
    {
        DWORD moved = 0u;
        ok = WriteFile(tessera_link_handle(link), bytes + sent, size - sent, &moved, EMBED_NULL) && (moved != 0u);
        // a count of bytes moved is positive and at max the bytes that remain
        sent += ok ? (unsigned int)moved : 0u;
    }
    return ok;
}

int tessera_link_read(unsigned long long link, unsigned char *bytes, unsigned int size)
{
    unsigned int got = 0u;
    while (got < size)
    {
        DWORD moved = 0u;
        if (!ReadFile(tessera_link_handle(link), bytes + got, size - got, &moved, EMBED_NULL) || (moved == 0u))
        {
            return 0;
        }
        // a count of bytes moved is positive and at max the bytes that remain
        got += (unsigned int)moved;
    }
    return 1;
}

int tessera_link_readable(unsigned long long link, unsigned long long deadline)
{
    for (;;)
    {
        const unsigned long long now = platform_clock_ns() / 1000ULL;
        DWORD waiting = 0u;
        if (!PeekNamedPipe(tessera_link_handle(link), EMBED_NULL, 0u, EMBED_NULL, &waiting, EMBED_NULL))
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
        Sleep(TESSERA_LINK_LOOK_MILLISECONDS);
    }
}

int tessera_link_waiting(unsigned long long link, unsigned int bytes)
{
    DWORD available = 0u;
    return PeekNamedPipe(tessera_link_handle(link), EMBED_NULL, 0u, EMBED_NULL, &available, EMBED_NULL) &&
           (available >= bytes);
}

void tessera_link_closed(unsigned long long link)
{
    if (link != TESSERA_LINK_NONE)
    {
        CloseHandle(tessera_link_handle(link));
    }
}
#endif
