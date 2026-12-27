// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_folders.c: where the call looks for Jupyter's kernels. That is the Pythons that a notebook can run on, and
// whether each contains ipykernel. Also the folders that Jupyter stores its data in, in the order that it reads them
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../program/command_line/command_line_base_calls.h"
#include "../../text/text.h"
#include "../executables/executables.h"
#include "jupyter_internal.h"

typedef struct
{
    char (*folders)[PATH_MAX_LEN];
    unsigned int count;
    const char *folder;
    const char *name;
    const char *python;
    char *prefix;
    const char *end;
} JupyterFoldersCtx;

// `name` joined under `folder` into the listing's next folder, where one is free. The count after
EMBED_INLINE unsigned int jupyter_folder_append(const JupyterFoldersCtx *args)
{
    if (args->count >= KERNEL_FOLDERS)
    {
        return args->count;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->folder, .relative = args->name,
               .joined = args->folders[args->count]);
    return args->count + 1u;
}

unsigned int kernel_folder_append(const JupyterSystemCtx *args)
{
    return EMBED_CALL(jupyter_folder_append, JupyterFoldersCtx, .folders = args->folders, .count = args->count,
                      .folder = args->folder, .name = args->name);
}

// the path list's entry from `name` up to `end`, into the listing's next folder, where one is free. The count after
EMBED_INLINE unsigned int jupyter_entry_append(const JupyterFoldersCtx *args)
{
    if (args->count >= KERNEL_FOLDERS)
    {
        return args->count;
    }
    VerbaLinea line = {args->folders[args->count], PATH_MAX_LEN, 0ULL};
    // each run of the entry up to a quote, where the system takes quotes out of a path list's entries
    for (const char *from = args->name; from < args->end;)
    {
        const char *const quote =
            system_facts()->list_quoted
                ? memor.chr(&(MemoriaCfg){.src = from, .val = '"', .bytes = (embed_word)(args->end - from)})
                : EMBED_NULL;
        const char *const stop = (quote != EMBED_NULL) ? quote : args->end;
        mmgr_line_put_n(&line, from, (unsigned long long)(stop - from));
        from = (quote != EMBED_NULL) ? (quote + 1) : args->end;
    }
    mmgr_line_finish(&line);
    return args->count + 1u;
}

// the prefix a Python's program is in into `prefix`: its own folder on Windows, or the folder above its bin or
// Scripts folder. 1, or 0 where it has none
EMBED_INLINE int jupyter_python_prefix(const JupyterFoldersCtx *args)
{
    char folder[PATH_MAX_LEN];
    char above[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->python, .out = folder) ||
        !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = folder, .out = above))
    {
        return 0;
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES});
    const embed_word start = (embed_word)EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = folder,
                                                    .at = length, .set = "/\\");
    // the folder's own name is bin or Scripts, in either case
    const char *const name = folder + start;
    const int up = cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "bin", .cap = POOL_BYTES, .ci = 1}) ||
                   cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "scripts", .cap = POOL_BYTES, .ci = 1});
    memor.cpy(&(MemoriaCfg){.dst = args->prefix, .src = up ? above : folder, .bytes = PATH_MAX_LEN});
    return 1;
}

// whether a folder of a Python's lib contains site-packages/ipykernel
typedef struct
{
    const char *lib;
    int has_kernel;
} KernelLib;

static void jupyter_lib_entry(const EachNameIsFolderCfg *args)
{
    KernelLib *const lib = (KernelLib *)args->context;
    char entry[PATH_MAX_LEN];
    char packages[PATH_MAX_LEN];
    char kernel[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = lib->lib, .relative = args->name, .joined = entry);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = entry, .relative = "site-packages", .joined = packages);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = packages, .relative = "ipykernel", .joined = kernel);
    lib->has_kernel =
        lib->has_kernel || EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = kernel);
}

int jupyter_kernel_has_ipykernel(const JupyterJupyterCtx *args)
{
    char prefix[PATH_MAX_LEN];
    if (!EMBED_CALL(jupyter_python_prefix, JupyterFoldersCtx, .python = args->python, .prefix = prefix))
    {
        return 0;
    }
    char lib[PATH_MAX_LEN];
    char packages[PATH_MAX_LEN];
    char kernel[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = prefix, .relative = "Lib", .joined = lib);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = lib, .relative = "site-packages", .joined = packages);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = packages, .relative = "ipykernel", .joined = kernel);
    if (EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = kernel))
    {
        return 1;
    }
    KernelLib found = {lib, 0};
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = prefix, .relative = "lib", .joined = lib);
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = lib,
                     .each = jupyter_lib_entry, .context_bytess = &found);
    return found.has_kernel;
}

// What one call of jupyter_kernel_pythons works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    TreeEnvironment environment;
} KernelPythonsCell;

// jupyter_kernel_pythons, working in `cell`
static unsigned int kernel_pythons_with(const JupyterPythonsCtx *args, KernelPythonsCell *cell)
{
    int *has_environment = args->has_environment;
    unsigned int count = 0u;
    *has_environment = EMBED_CALL(toolchains_table.environment, ToolchainsCfg, .environment_out = &cell->environment);
    if (*has_environment && cell->environment.has_python)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->pythons[count], .src = cell->environment.python, .bytes = PATH_MAX_LEN});
        count += 1u;
    }
    char python[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "python", .name = "python", .path = python,
                   .err_msg = &err_msg) &&
        ((count == 0u) ||
         (!cellul.eq(&(CatenaFinitaCfg){.src = args->pythons[0], .other = python, .cap = POOL_BYTES}))))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->pythons[count], .src = python, .bytes = PATH_MAX_LEN});
        count += 1u;
    }
    return count;
}

unsigned int jupyter_kernel_pythons(const JupyterPythonsCtx *args)
{
    KernelPythonsCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_notebook_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const unsigned int done = kernel_pythons_with(args, cell);
    g_platform_guard->buf_release(cell, g_notebook_owner);
    return done;
}

// What one call of jupyter_kernel_data_folders works in, a cell of the temporary tier that the call takes and gives
// back
typedef struct
{
    char paths[PATH_TEXT];
} KernelDataFoldersCell;

// jupyter_kernel_data_folders, working in `cell`
static unsigned int kernel_data_folders_with(const JupyterPythonsPythonCountCtx *args, KernelDataFoldersCell *cell)
{
    char (*folders)[PATH_MAX_LEN] = args->folders;
    unsigned int count = 0u;
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "JUPYTER_PATH",
                   .value_out = cell->paths, .capacity = EMBED_SIZEOF(cell->paths)))
    {
        const char between[2] = {system_facts()->list_separator, '\0'};
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = cell->paths, .cap = POOL_BYTES});
        for (unsigned long long from = 0ULL; from <= size;)
        {
            // each entry of the path list, to the next separator or to the list's end
            const unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                     .text = cell->paths, .at = from, .size = size, .set = between);
            count = EMBED_CALL(jupyter_entry_append, JupyterFoldersCtx, .folders = folders, .count = count,
                               .name = cell->paths + from, .end = cell->paths + at);
            from = at + 1ULL;
        }
    }
    char under[PATH_MAX_LEN];
    count = EMBED_CALL(jupyter_system.reader_folders, JupyterSystemCtx, .folders = folders, .count = count);
    for (unsigned int python = 0u; python < args->python_count; python += 1u)
    {
        char prefix[PATH_MAX_LEN];
        if (EMBED_CALL(jupyter_python_prefix, JupyterFoldersCtx, .python = args->pythons_callback[python],
                       .prefix = prefix))
        {
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = prefix, .relative = "share", .joined = under);
            count = EMBED_CALL(jupyter_folder_append, JupyterFoldersCtx, .folders = folders, .count = count,
                               .folder = under, .name = "jupyter");
        }
    }
    return EMBED_CALL(jupyter_system.shared_folders, JupyterSystemCtx, .folders = folders, .count = count);
}

unsigned int jupyter_kernel_data_folders(const JupyterPythonsPythonCountCtx *args)
{
    KernelDataFoldersCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_notebook_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const unsigned int done = kernel_data_folders_with(args, cell);
    g_platform_guard->buf_release(cell, g_notebook_owner);
    return done;
}
