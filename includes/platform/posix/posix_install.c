// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_install.c: orior's install on Linux and macOS. The default folder is .local/orior under the reader's home, and
// a copied program's mode lets its owner alone run it. A name reaches the PATH as a link in ~/.local/bin, or as an
// alias in the reader's shell profiles
#include "../../base/system_calls/query_calls.h"
#include "../../develop/toolchains/toolchains_calls.h"
#include "../../program/install/install_calls.h"
#include "../../text/messages/messages.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

int install_default_folder(const InstallCfg *args)
{
    VerbaLinea folder = {args->folder_out, PATH_MAX_LEN, 0ULL};
    const char *const base = args->home;
    if ((base == EMBED_NULL) || (base[0] == '\0'))
    {
        args->folder_out[0] = '\0';
        return 0;
    }
    mmgr_line_put(&folder, base);
    mmgr_line_put(&folder, "/.local/orior");
    return mmgr_line_finish(&folder) != 0ULL;
}

int install_default_found(const InstallCfg *args)
{
    char base[PATH_MAX_LEN];
    base[0] = '\0';
    (void)EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "HOME", .value_out = base,
                     .capacity = EMBED_SIZEOF(base));
    return EMBED_CALL(install_default_folder, InstallCfg, .home = base, .folder_out = args->folder_out);
}

int install_runnable(const InstallCtx *args)
{
    // the program's owner alone reads, writes and runs it
    return kernel_chmod(args->path, 0700) == 0;
}

// the link ~/.local/bin/`name` to the program, or with --aliases the alias line in the reader's shell profiles
int install_place(InstallCtx *args)
{
    char target[PATH_MAX_LEN];
    VerbaLinea target_line = {target, EMBED_SIZEOF(target), 0ULL};
    EMBED_CALL(install_shared.joined, InstallCtx, .line = &target_line, .folder = args->into, .name = args->name);
    if (args->cfg->options->aliases)
    {
        char alias[PATH_MAX_LEN + 64u];
        VerbaLinea alias_line = {alias, EMBED_SIZEOF(alias), 0ULL};
        mmgr_line_put(&alias_line, "alias ");
        mmgr_line_put(&alias_line, args->name);
        mmgr_line_put(&alias_line, "='");
        mmgr_line_put(&alias_line, target);
        mmgr_line_put(&alias_line, "'");
        (void)mmgr_line_finish(&alias_line);
        if (!EMBED_CALL(toolchains_err_msg_folder.profile_line_add, ToolchainsErrMsgFolderCfg, .what = alias,
                        .err_msg = args->cfg->err_msg))
        {
            return 0;
        }
        EMBED_CALL(install_shared.recorded, InstallCtx, .record = args->record, .text = "profile", .other = alias);
        EMBED_CALL(install_shared.said, InstallCtx, .cfg = args->cfg, .message = "install.alias-present",
                   .names = (const char *const[]){"name", "target"},
                   .values = (const char *const[]){args->name, target}, .count = 2u);
        return 1;
    }
    char links[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    VerbaLinea links_line = {links, EMBED_SIZEOF(links), 0ULL};
    VerbaLinea path_line = {path, EMBED_SIZEOF(path), 0ULL};
    EMBED_CALL(install_shared.joined, InstallCtx, .line = &links_line, .folder = args->folder, .name = INSTALL_LINKS);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = links))
    {
        const char *const named_path = links;
        command_line_message_put(&(MessageCfg){.id = "files.not-created",
                                               .out = args->cfg->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = &named_path,
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(install_shared.joined, InstallCtx, .line = &path_line, .folder = links, .name = args->name);
    (void)kernel_unlink(path);
    if (kernel_symlink(target, path) != 0)
    {
        EMBED_CALL(install_shared.said, InstallCtx, .cfg = args->cfg, .message = "install.link-not-made",
                   .names = (const char *const[]){"path", "folder"}, .values = (const char *const[]){path, args->into},
                   .count = 2u);
        return 1;
    }
    EMBED_CALL(install_shared.recorded, InstallCtx, .record = args->record, .text = "link", .other = path);
    EMBED_CALL(install_shared.said, InstallCtx, .cfg = args->cfg, .message = "install.answers-through",
               .names = (const char *const[]){"name", "path"}, .values = (const char *const[]){args->name, path},
               .count = 2u);
    args->placed = 1;
    return 1;
}

void install_answers(const InstallCtx *args)
{
    EMBED_CALL(install_shared.joined, InstallCtx, .line = args->line, .folder = args->folder, .name = INSTALL_LINKS);
}

void install_home(const InstallCtx *args)
{
    char home[PATH_MAX_LEN];
    home[0] = '\0';
    (void)EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "HOME", .value_out = home,
                     .capacity = EMBED_SIZEOF(home));
    mmgr_line_put(args->line, home);
    (void)mmgr_line_finish(args->line);
}

int install_removed_later(const InstallCtx *args)
{
    // a POSIX system removes the folder of a running program at once
    (void)args;
    return 0;
}
#endif
