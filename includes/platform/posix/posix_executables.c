// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_executables.c: what Linux and macOS answer of a build. Meson needs no Visual Studio here. The .NET runtime
// installs where /etc/dotnet/install_location names and in the usual folders, and an exit code says nothing of a start
#include "../../base/pool/pool.h"
#include "../../develop/executables/executables_calls.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)

int executables_vsenv(void)
{
    return 0;
}

// the folder /etc/dotnet/install_location names, then the usual folders
unsigned int executables_dotnet_installed(const ExecutablesSystemPositionsCtx *args)
{
    unsigned int count = 0u;
    char text[PATH_MAX_LEN];
    if (EMBED_CALL(executables_capacity_internal.text_read, ExecutablesCapacityCtx,
                   .path = "/etc/dotnet/install_location", .bytes = text, .capacity = EMBED_SIZEOF(text)))
    {
        const char *from = text;
        unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
        EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx, .text_pointer = &from,
                   .length_pointer = &length);
        EMBED_CALL(executables_length_text_internal.scan_copy, ExecutablesLengthTextCtx, .text = from, .length = length,
                   .out = args->positions[count], .capacity = PATH_MAX_LEN);
        count += 1u;
    }
    static const char *const s_usual[3] = {"/usr/share/dotnet", "/usr/lib/dotnet", "/usr/local/share/dotnet"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->positions[count],
                                .src = s_usual[at],
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_usual[at], .cap = POOL_BYTES}) + 1u});
        count += 1u;
    }
    return count;
}

const char *executables_unstarted(const ExecutablesRootCfg *args)
{
    (void)args;
    return EMBED_NULL;
}
#endif
