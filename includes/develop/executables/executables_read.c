// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_read.c: the tree's build scripts found, to EXECUTABLES_DEEP folders deep. The search passes the
// folders that a build writes into or a package manager fills, and those whose names start with a dot. Also every
// program that they make, read
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../program/command_line/command_line_base_calls.h"
#include "../../text/text.h"
#include "executables_internal.h"

// folders a build writes into or a package manager fills, which contain no build scripts of the tree's
static const char *const s_skipped[8] = {"target", "node_modules", "build", "out", "dist", "vendor", "bin", "obj"};

// The scripts found, and what the call reads of a script, a cell of the temporary tier that the read takes and gives
// back. Each script's text is a cell of its own
typedef struct
{
    Walk walk;
    Names names;
    Names merged;
} ScriptsWorkState;

unsigned int executables_type_get(const ExecutablesNameOutFolderCtx *args)
{
    static const char *const s_names_of[6] = {"Cargo.toml", "CMakeLists.txt", "meson.build",
                                              "go.mod",     "build.zig",      "package.json"};
    static const unsigned int s_types[6] = {TYPE_CARGO, TYPE_CMAKE, TYPE_MESON, TYPE_GO, TYPE_ZIG, TYPE_NPM};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_names_of[at], .cap = POOL_BYTES}))
        {
            return s_types[at];
        }
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    if ((length >= 5ULL) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - 5ULL, .other = ".spec", .cap = POOL_BYTES})))
    {
        return TYPE_PYINSTALLER;
    }
    static const char *const s_projects[3] = {".csproj", ".fsproj", ".vbproj"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = s_projects[at], .cap = POOL_BYTES});
        if ((length >= size) && (cellul.eq(&(CatenaFinitaCfg){
                                    .src = args->name + length - size, .other = s_projects[at], .cap = POOL_BYTES})))
        {
            return TYPE_DOTNET;
        }
    }
    return TYPE_NONE;
}

int executables_text_read(const ExecutablesCapacityCtx *args)
{
    const unsigned long long size =
        qry_member_file_read(args->path, (unsigned char *)args->bytes, args->capacity - 1ULL);
    // QRY_MEMBER_UNREAD is above every size
    if (size >= args->capacity)
    {
        args->bytes[0] = '\0';
        return 0;
    }
    args->bytes[size] = '\0';
    return 1;
}

char *executables_text_alloc(const ExecutablesWalkCtx *args)
{
    unsigned long long size = 0ULL;
    char *const text = EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = args->path, .size_pointer = &size)
                           ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_executables_owner)
                           : EMBED_NULL;
    if ((text != EMBED_NULL) && !EMBED_CALL(executables_capacity_internal.text_read, ExecutablesCapacityCtx,
                                            .path = args->path, .bytes = text, .capacity = size + 1ULL))
    {
        g_platform_guard->buf_release(text, g_executables_owner);
        return EMBED_NULL;
    }
    return text;
}

void executables_walk_alloc(const ExecutablesWalkCtx *args)
{
    Walk *walk = args->walk;
    const unsigned long long paths = (unsigned long long)EXECUTABLES_PENDING + EXECUTABLES_SCRIPTS;
    char (*const cell)[PATH_MAX_LEN] = g_platform_guard->temporary_buf_alloc(
        (paths * PATH_MAX_LEN) + ((unsigned long long)EXECUTABLES_PENDING * EMBED_SIZEOF(unsigned int)),
        g_executables_owner);
    *walk = (Walk){EMBED_NULL, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u, EMBED_NULL, 0u, 0u, 0};
    if (cell == EMBED_NULL)
    {
        return;
    }
    walk->pending = cell;
    walk->pending_capacity = EXECUTABLES_PENDING;
    walk->found = cell + EXECUTABLES_PENDING;
    walk->found_capacity = EXECUTABLES_SCRIPTS;
    walk->depth = (unsigned int *)(void *)(cell + paths);
}

int executables_pending_append(const ExecutablesWalkCtx *args)
{
    if (args->walk->pending_count >= args->walk->pending_capacity)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->walk->pending[args->walk->pending_count],
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
    args->walk->depth[args->walk->pending_count] = args->depth;
    args->walk->pending_count += 1u;
    return 1;
}

int executables_found_append(const ExecutablesWalkCtx *args)
{
    if (args->walk->found_count >= args->walk->found_capacity)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->walk->found[args->walk->found_count],
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
    args->walk->found_count += 1u;
    return 1;
}

int executables_join(const ExecutablesNameOutFolderCtx *args)
{
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    return mmgr_line_finish(&line) != 0ULL;
}

int executables_pass(const ExecutablesNameOutFolderCtx *args)
{
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_skipped[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// an entry of a folder the walk looks in: a folder to look in after, or a build script found
static void script_each(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    Walk *const walk = (Walk *)args->context;
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx, .folder = walk->folder,
                    .name = name, .out = path))
    {
        return;
    }
    if (args->is_folder)
    {
        if (((walk->at_depth + 1u) < EXECUTABLES_DEEP) && (name[0] != '.') &&
            !EMBED_CALL(executables_name_out_folder_internal.pass, ExecutablesNameOutFolderCtx, .name = name))
        {
            (void)EMBED_CALL(executables_walk_internal.pending_append, ExecutablesWalkCtx, .walk = walk, .path = path,
                             .depth = walk->at_depth + 1u);
        }
    }
    else if (EMBED_CALL(executables_name_out_folder_internal.type_get, ExecutablesNameOutFolderCtx, .name = name) !=
             TYPE_NONE)
    {
        (void)EMBED_CALL(executables_walk_internal.found_append, ExecutablesWalkCtx, .walk = walk, .path = path);
    }
}

void executables_walk(const ExecutablesWalkTopCtx *args)
{
    Walk *walk = args->walk;
    walk->pending_count = 0u;
    (void)EMBED_CALL(executables_walk_internal.pending_append, ExecutablesWalkCtx, .walk = walk, .path = args->top,
                     .depth = 0u);
    while (walk->pending_count > 0u)
    {
        walk->pending_count -= 1u;
        char folder[PATH_MAX_LEN];
        memor.cpy(&(MemoriaCfg){
            .dst = folder,
            .src = walk->pending[walk->pending_count],
            .bytes =
                cellul.len(&(CatenaFinitaCfg){.src = walk->pending[walk->pending_count], .cap = POOL_BYTES}) + 1u});
        walk->folder = folder;
        walk->at_depth = walk->depth[walk->pending_count];
        walk->main = 0;
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder, .each = args->each,
                   .context_bytess = walk);
        if (walk->main)
        {
            (void)EMBED_CALL(executables_walk_internal.found_append, ExecutablesWalkCtx, .walk = walk, .path = folder);
        }
    }
}

typedef struct
{
    const char *path;
    const char *folder;
    Executables *found;
    unsigned int type;
    const char *script;
    const char *name;
    const Walk *walk;
    const char *file;
    const char *root;
    const char *text;
    ScriptsWorkState *scripts;
} ExecutablesReadCtx;
// the last part of a path
EMBED_INLINE const char *executables_base(const ExecutablesReadCtx *args)
{
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    return name;
}

// whether `path` is `folder` or under it, part by part
EMBED_INLINE int container_under(const ExecutablesReadCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES});
    return EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->path, .other_pointer = args->folder,
                      .size = length) &&
           ((args->path[length] == '\0') || (args->path[length] == '/') || (args->path[length] == '\\'));
}

// a program put after those found
EMBED_INLINE void read_found_append(const ExecutablesReadCtx *args)
{
    unsigned int type = args->type;
    if (args->found->count >= args->found->capacity)
    {
        return;
    }
    Executable *const one = &args->found->item[args->found->count];
    memor.set(&(MemoriaCfg){.dst = one, .val = 0, .bytes = EMBED_SIZEOF(*one)});
    one->type = type;
    memor.cpy(&(MemoriaCfg){.dst = one->script,
                            .src = args->script,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->script, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = one->name,
                            .src = args->name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1u});
    args->found->count += 1u;
}

// the programs of the CMake or the Meson projects among the found scripts. Each script named `file` that calls
// project() with none above it in the tree names a project. The project's targets are those of every such file under
// its folder
static void executables_projects(const ExecutablesReadCtx *args)
{
    for (unsigned int top = 0u; top < args->walk->found_count; top += 1u)
    {
        const char *const script = args->walk->found[top];
        char folder[PATH_MAX_LEN];
        if ((!cellul.eq(&(CatenaFinitaCfg){
                .src = EMBED_CALL(executables_base, ExecutablesReadCtx, .scripts = args->scripts, .path = script),
                .other = args->file,
                .cap = POOL_BYTES})) ||
            !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = script, .out = folder))
        {
            continue;
        }
        int above = 0;
        for (unsigned int other = 0u; !above && (other < args->walk->found_count); other += 1u)
        {
            char dir[PATH_MAX_LEN];
            above = (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(executables_base, ExecutablesReadCtx,
                                                                    .scripts = args->scripts,
                                                                    .path = args->walk->found[other]),
                                                  .other = args->file,
                                                  .cap = POOL_BYTES})) &&
                    EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->walk->found[other],
                               .out = dir) &&
                    EMBED_CALL(container_under, ExecutablesReadCtx, .scripts = args->scripts, .path = folder,
                               .folder = dir) &&
                    (!cellul.eq(&(CatenaFinitaCfg){.src = dir, .other = folder, .cap = POOL_BYTES}));
        }
        char project[NAME_MAX_LEN];
        char *const top_text =
            above ? EMBED_NULL : EMBED_CALL(executables_walk_internal.text_alloc, ExecutablesWalkCtx, .path = script);
        const int named =
            (top_text != EMBED_NULL) &&
            ((args->type == TYPE_CMAKE) ? EMBED_CALL(executables_text_out_internal.cmake_project, ExecutablesTextOutCtx,
                                                     .text = top_text, .out = project)
                                        : EMBED_CALL(executables_text_out_internal.meson_project, ExecutablesTextOutCtx,
                                                     .text = top_text, .out = project));
        g_platform_guard->buf_release(top_text, g_executables_owner);
        if (!named)
        {
            continue;
        }
        args->scripts->merged.count = 0u;
        for (unsigned int list = 0u; list < args->walk->found_count; list += 1u)
        {
            if ((!cellul.eq(
                    &(CatenaFinitaCfg){.src = EMBED_CALL(executables_base, ExecutablesReadCtx, .scripts = args->scripts,
                                                         .path = args->walk->found[list]),
                                       .other = args->file,
                                       .cap = POOL_BYTES})) ||
                !EMBED_CALL(container_under, ExecutablesReadCtx, .scripts = args->scripts,
                            .path = args->walk->found[list], .folder = folder))
            {
                continue;
            }
            char *const reserved =
                EMBED_CALL(executables_walk_internal.text_alloc, ExecutablesWalkCtx, .path = args->walk->found[list]);
            const char *const text = (reserved != EMBED_NULL) ? reserved : "";
            char own[NAME_MAX_LEN];
            if (args->type == TYPE_CMAKE)
            {
                EMBED_CALL(executables_names_text_internal.cmake_targets, ExecutablesNamesTextCtx, .text = text,
                           .project = EMBED_CALL(executables_text_out_internal.cmake_project, ExecutablesTextOutCtx,
                                                 .text = text, .out = own)
                                          ? own
                                          : project,
                           .names = &args->scripts->names);
            }
            else
            {
                EMBED_CALL(executables_names_internal.meson_targets, ExecutablesNamesCtx, .text = text,
                           .names = &args->scripts->names);
            }
            g_platform_guard->buf_release(reserved, g_executables_owner);
            for (unsigned int at = 0u; at < args->scripts->names.count; at += 1u)
            {
                EMBED_CALL(executables_name_names_internal.names_append, ExecutablesNameNamesCtx,
                           .names = &args->scripts->merged, .name = args->scripts->names.name[at],
                           .length =
                               cellul.len(&(CatenaFinitaCfg){.src = args->scripts->names.name[at], .cap = POOL_BYTES}),
                           .value = EMBED_NULL);
            }
        }
        for (unsigned int at = 0u; at < args->scripts->merged.count; at += 1u)
        {
            EMBED_CALL(read_found_append, ExecutablesReadCtx, .scripts = args->scripts, .found = args->found,
                       .type = args->type, .script = script, .name = args->scripts->merged.name[at]);
        }
    }
}

// the programs a script of a type other than CMake's and Meson's, whose text is `text`, makes put after those found
EMBED_INLINE void script_text_read(const ExecutablesReadCtx *args)
{
    const char *root = args->root;
    const char *script = args->script;
    const char *text = args->text;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = script, .out = folder))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = folder, .src = root, .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES}) + 1u});
    }
    int module = 0;
    switch (args->type)
    {
    case TYPE_CARGO: {
        EMBED_CALL(executables_names_internal.cargo_bins, ExecutablesNamesCtx, .manifest = script, .text = text,
                   .names = &args->scripts->names);
        break;
    }
    case TYPE_GO: {
        EMBED_CALL(executables_text_module_internal.go_mains, ExecutablesTextModuleCtx, .module_text = script,
                   .text = text, .mains = &args->scripts->names);
        break;
    }
    case TYPE_ZIG: {
        EMBED_CALL(executables_names_internal.zig_exes, ExecutablesNamesCtx, .text = text,
                   .names = &args->scripts->names);
        break;
    }
    case TYPE_NPM: {
        EMBED_CALL(executables_names_text_module_internal.npm_bins, ExecutablesNamesTextModuleCtx, .text = text,
                   .names = &args->scripts->names, .module = &module);
        break;
    }
    default: {
        args->scripts->names.count = 0u;
        char name[NAME_MAX_LEN];
        char path[PATH_MAX_LEN];
        const int one = (args->type == TYPE_DOTNET)
                            ? EMBED_CALL(executables_text_out_internal.dotnet_program, ExecutablesTextOutCtx,
                                         .project = script, .text = text, .out = name)
                            : EMBED_CALL(executables_text_exe_internal.spec_init, ExecutablesTextExeCtx, .text = text,
                                         .exe_capacity = name, .path_out = path);
        if (one)
        {
            EMBED_CALL(executables_name_names_internal.names_append, ExecutablesNameNamesCtx,
                       .names = &args->scripts->names, .name = name,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}),
                       .value = (args->type == TYPE_DOTNET) ? EMBED_NULL : path);
        }
        break;
    }
    }
    const int optimize =
        cellul.find(&(CatenaFinitaCfg){
            .src = text, .cap = POOL_BYTES, .other = "standardOptimizeOption", .other_cap = POOL_BYTES}) != EMBED_NULL;
    for (unsigned int at = 0u; at < args->scripts->names.count; at += 1u)
    {
        const unsigned int before = args->found->count;
        EMBED_CALL(read_found_append, ExecutablesReadCtx, .scripts = args->scripts, .found = args->found,
                   .type = args->type, .script = script, .name = args->scripts->names.name[at]);
        if (args->found->count == before)
        {
            return;
        }
        Executable *const one = &args->found->item[args->found->count - 1u];
        one->optimize = optimize;
        if ((args->type == TYPE_GO) || (args->type == TYPE_PYINSTALLER))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = one->detail,
                .src = args->scripts->names.value[at],
                .bytes =
                    cellul.len(&(CatenaFinitaCfg){.src = args->scripts->names.value[at], .cap = POOL_BYTES}) + 1u});
        }
        if (args->type == TYPE_NPM)
        {
            const char *const entry = args->scripts->names.value[at];
            const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = entry, .cap = POOL_BYTES});
            one->commonjs =
                ((length >= 4ULL) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = entry + length - 4ULL, .other = ".cjs", .cap = POOL_BYTES}))) ||
                ((length >= 3ULL) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = entry + length - 3ULL, .other = ".js", .cap = POOL_BYTES})) &&
                 !module);
            const char *trimmed = entry;
            while (cellul.starts(&(CatenaFinitaCfg){.src = trimmed, .other = "./", .cap = POOL_BYTES}))
            {
                trimmed += 2;
            }
            char path[PATH_MAX_LEN];
            EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx, .folder = folder,
                       .name = trimmed, .out = path);
            EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = path,
                       .relative_out = one->detail);
            char *const bin = EMBED_CALL(executables_walk_internal.text_alloc, ExecutablesWalkCtx, .path = path);
            EMBED_CALL(executables_folder_internal.npm_builders, ExecutablesFolderCtx, .folder = folder,
                       .script = (bin != EMBED_NULL) ? bin : "", .one = one);
            g_platform_guard->buf_release(bin, g_executables_owner);
        }
    }
}

// the programs that a script of a type other than CMake's and Meson's makes, put after those found. The call reads its
// text into a cell of its size
EMBED_INLINE void executables_script_read(const ExecutablesReadCtx *args)
{
    char *const text = EMBED_CALL(executables_walk_internal.text_alloc, ExecutablesWalkCtx, .path = args->script);
    if (text != EMBED_NULL)
    {
        EMBED_CALL(script_text_read, ExecutablesReadCtx, .scripts = args->scripts, .root = args->root,
                   .script = args->script, .text = text, .type = args->type, .found = args->found);
    }
    g_platform_guard->buf_release(text, g_executables_owner);
}

void executables_read(const ExecutablesFoundCtx *args)
{
    g_platform_guard->buf_release(args->found->item, g_executables_owner);
    g_platform_guard->buf_release(args->found->order, g_executables_owner);
    *args->found = (Executables){EMBED_NULL, 0u, 0u, EMBED_NULL};
    args->found->item = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)EXECUTABLES_MAX * EMBED_SIZEOF(*args->found->item), g_executables_owner);
    args->found->capacity = (args->found->item != EMBED_NULL) ? EXECUTABLES_MAX : 0u;
    ScriptsWorkState *const scripts =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*scripts), g_executables_owner);
    if (scripts == EMBED_NULL)
    {
        return;
    }
    Walk *const walk = &scripts->walk;
    EMBED_CALL(executables_walk_internal.walk_alloc, ExecutablesWalkCtx, .walk = walk);
    EMBED_CALL(executables_walk_top_internal.walk, ExecutablesWalkTopCtx, .walk = walk, .top = args->root,
               .each = script_each);
    EMBED_CALL(text_paths.paths_sort, TextPathsCfg, .paths = walk->found, .count = walk->found_count);
    EMBED_CALL(executables_projects, ExecutablesReadCtx, .scripts = scripts, .walk = walk, .file = "CMakeLists.txt",
               .type = TYPE_CMAKE, .found = args->found);
    EMBED_CALL(executables_projects, ExecutablesReadCtx, .scripts = scripts, .walk = walk, .file = "meson.build",
               .type = TYPE_MESON, .found = args->found);
    for (unsigned int at = 0u; at < walk->found_count; at += 1u)
    {
        const unsigned int type = EMBED_CALL(
            executables_name_out_folder_internal.type_get, ExecutablesNameOutFolderCtx,
            .name = EMBED_CALL(executables_base, ExecutablesReadCtx, .scripts = scripts, .path = walk->found[at]));
        if ((type != TYPE_CMAKE) && (type != TYPE_MESON) && (type != TYPE_NONE))
        {
            EMBED_CALL(executables_script_read, ExecutablesReadCtx, .scripts = scripts, .root = args->root,
                       .script = walk->found[at], .type = type, .found = args->found);
        }
    }
    g_platform_guard->buf_release(walk->pending, g_executables_owner);
    *walk = (Walk){EMBED_NULL, EMBED_NULL, 0u, 0u, EMBED_NULL, 0u, EMBED_NULL, 0u, 0u, 0};
    g_platform_guard->buf_release(scripts, g_executables_owner);
    executables_found_internal.order(args);
}
