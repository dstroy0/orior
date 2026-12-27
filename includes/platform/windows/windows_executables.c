// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_executables.c: what Windows answers about a build. It tells whether Meson sets up Visual Studio's
// environment, and where .NET installs for every user. It also tells why a program from a build did not start
#include "../../base/system_calls/query_calls.h"
#include "../../develop/executables/executables_calls.h"
#include "../../develop/toolchains/toolchains_calls.h"
#include "../../text/messages/messages.h"

#if defined(_WIN32)

// Where MSVC's cl is on the PATH and nothing set the environment it compiles in, Meson takes cl and cannot compile.
// Meson sets the environment up only where no cl is on the PATH, and its setup and compile run without cl's folders
int executables_vsenv(void)
{
    char include[PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "INCLUDE",
                   .value_out = include, .capacity = EMBED_SIZEOF(include)))
    {
        return 0;
    }
    static const char *const s_cl[1] = {"cl"};
    char path[PATH_MAX_LEN];
    return EMBED_CALL(toolchains_names.on_path, ToolchainsNamesCfg, .names = s_cl, .count = 1u, .program = path);
}

// the dotnet folder under ProgramFiles
unsigned int executables_dotnet_installed(const ExecutablesSystemPositionsCtx *args)
{
    char files[PATH_MAX_LEN];
    return (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ProgramFiles",
                       .value_out = files, .capacity = EMBED_SIZEOF(files)) &&
            EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx, .folder = files,
                       .name = "dotnet", .out = args->positions[0]))
               ? 1u
               : 0u;
}

const char *executables_unstarted(const ExecutablesRootCfg *args)
{
    // the exit code read as the unsigned number Windows writes it as
    const unsigned int status = args->has_code ? (unsigned int)args->code : 0u;
    if (status == 0xC0000135u)
    {
        return command_line_message("executables.dll-not-found");
    }
    if (status == 0xC000007Bu)
    {
        return command_line_message("executables.dll-bad-image");
    }
    if (status == 0xC0000139u)
    {
        return command_line_message("executables.dll-entry-missing");
    }
    return EMBED_NULL;
}
#endif
