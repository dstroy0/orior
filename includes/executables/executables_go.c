// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_go.c: the main packages of a Go module, and the programs that can build a package.json's bin
#include "../callback_cfg/callback_cfg.h"
#include "../text/text.h"
#include "executables_internal.h"
#include "../sea/sea.h"
#include "../command_line/command_line_base_calls.h"

// an entry of a folder of a Go module. It is a folder to look in after, where it is no module of its own. Or it is a Go
// file other than a test that declares `package main`
static void go_each(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    Walk *const walk = (Walk *)args->context;
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx,
                    .folder = walk->folder, .name = name, .out = path))
    {
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    if (args->is_folder)
    {
        char module[PATH_MAX_LEN];
        const int own_module = EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx,
                                          .folder = path, .name = "go.mod", .out = module) &&
                               EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = module);
        if (((walk->at_depth + 1u) < EXECUTABLES_DEEP) && !own_module && (name[0] != '.') && (name[0] != '_') &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "testdata", .cap = POOL_BYTES})) &&
            !EMBED_CALL(executables_name_out_folder_internal.pass, ExecutablesNameOutFolderCtx, .name = name))
        {
            (void)EMBED_CALL(executables_walk_internal.pending_append, ExecutablesWalkCtx, .walk = walk,
                             .path = path, .depth = walk->at_depth + 1u);
        }
    }
    else if (!walk->main && (length > 3ULL) &&
             (cellul.eq(&(CatenaFinitaCfg){.src = name + length - 3ULL, .other = ".go", .cap = POOL_BYTES})) &&
             !((length > 8ULL) && (cellul.eq(&(CatenaFinitaCfg){
                                      .src = name + length - 8ULL, .other = "_test.go", .cap = POOL_BYTES}))))
    {
        char package[NAME_MAX_LEN];
        char *const text = EMBED_CALL(executables_walk_internal.text_alloc, ExecutablesWalkCtx, .path = path);
        walk->main = (text != NULL) &&
                     EMBED_CALL(executables_text_out_internal.go_package, ExecutablesTextOutCtx, .text = text,
                                .out = package) &&
                     (cellul.eq(&(CatenaFinitaCfg){.src = package, .other = "main", .cap = POOL_BYTES}));
        g_platform_guard->buf_release(text, g_executables_owner);
    }
}

// the main packages of the Go module whose go.mod is `module`. The call names each by its folder, and the module's own
// folder by the last part of the module's path. The package's folder is as `go build` takes it
void executables_go_mains(const ExecutablesTextModuleCtx *args)
{
    args->mains->count = 0u;
    char path[PATH_MAX_LEN] = "";
    for (const char *line = args->text; line[0] != '\0';)
    {
        const char *stop = line;
        stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "\n");
        const char *from = line;
        unsigned long long length = (unsigned long long)(stop - line);
        EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx, .text_pointer = &from,
                   .length_pointer = &length);
        if ((length >= 7ULL) && (memor.cmp(&(MemoriaCfg){.src = from, .other = "module ", .bytes = 7u}) == 0))
        {
            EMBED_CALL(executables_length_value_internal.toml_value, ExecutablesLengthValueCtx,
                       .value = from + 7, .length = length - 7ULL, .out = path, .capacity = sizeof(path));
            break;
        }
        line = (stop[0] != '\0') ? (stop + 1) : stop;
    }
    char top[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->module_text, .out = top))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = top, .src = ".", .bytes = cellul.len(&(CatenaFinitaCfg){.src = ".", .cap = POOL_BYTES}) + 1u});
    }
    Walk go_walk;
    Walk *const walk = &go_walk;
    EMBED_CALL(executables_walk_internal.walk_alloc, ExecutablesWalkCtx, .walk = walk);
    EMBED_CALL(executables_walk_top_internal.walk, ExecutablesWalkTopCtx, .walk = walk, .top = top,
               .each = go_each);
    const unsigned long long top_length = cellul.len(&(CatenaFinitaCfg){.src = top, .cap = POOL_BYTES});
    for (unsigned int at = 0u; at < walk->found_count; at += 1u)
    {
        char package[PATH_MAX_LEN];
        const char *inner = walk->found[at] + top_length;
        inner += ((inner[0] == '/') || (inner[0] == '\\')) ? 1 : 0;
        memor.cpy(&(MemoriaCfg){.dst = package,
                                .src = inner,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = inner, .cap = POOL_BYTES}) + 1u});
        EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = package,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = package, .cap = POOL_BYTES}), .from = '\\',
                   .to = '/');
        const char *const named = (package[0] == '\0') ? path : package;
        const char *const name =
            (EMBED_CALL(text_byte.last, TextByteCfg, .text = named,
                        .length_value = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = POOL_BYTES}),
                        .byte = '/') != NULL)
                ? (EMBED_CALL(text_byte.last, TextByteCfg, .text = named,
                              .length_value = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = POOL_BYTES}),
                              .byte = '/') +
                   1)
                : named;
        char displayed[PATH_MAX_LEN];
        VerbaLinea line = {displayed, sizeof(displayed), 0ULL};
        mmgr_line_put(&line, (package[0] == '\0') ? "." : "./");
        mmgr_line_put(&line, package);
        mmgr_line_finish(&line);
        if ((name[0] != '\0') && (args->mains->count < EXECUTABLES_NAMES))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->mains->name[args->mains->count],
                                    .src = name,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}) + 1u});
            memor.cpy(
                &(MemoriaCfg){.dst = args->mains->value[args->mains->count],
                              .src = displayed,
                              .bytes = cellul.len(&(CatenaFinitaCfg){.src = displayed, .cap = POOL_BYTES}) + 1u});
            args->mains->count += 1u;
        }
    }
    g_platform_guard->buf_release(walk->pending, g_executables_owner);
    *walk = (Walk){NULL, NULL, 0u, 0u, NULL, 0u, NULL, 0u, 0u, 0};
    // the mains in the order of their names, then their folders
    for (unsigned int at = 1u; at < args->mains->count; at += 1u)
    {
        for (unsigned int place = at; place > 0u; place -= 1u)
        {
            const int order =
                EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = args->mains->name[place - 1u],
                           .other_pointer = args->mains->name[place]);
            if ((order < 0) || ((order == 0) && (EMBED_CALL(text_size_one.order, TextSizeOneCfg,
                                                            .one = args->mains->value[place - 1u],
                                                            .other_pointer = args->mains->value[place]) <= 0)))
            {
                break;
            }
            char name[NAME_MAX_LEN];
            char value[PATH_MAX_LEN];
            memor.cpy(&(MemoriaCfg){
                .dst = name,
                .src = args->mains->name[place],
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->mains->name[place], .cap = POOL_BYTES}) + 1u});
            memor.cpy(&(MemoriaCfg){
                .dst = value,
                .src = args->mains->value[place],
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->mains->value[place], .cap = POOL_BYTES}) + 1u});
            memor.cpy(&(MemoriaCfg){
                .dst = args->mains->name[place], .bytes = NAME_MAX_LEN, .src = args->mains->name[place - 1u]});
            memor.cpy(&(MemoriaCfg){
                .dst = args->mains->value[place], .bytes = PATH_MAX_LEN, .src = args->mains->value[place - 1u]});
            memor.cpy(&(MemoriaCfg){.dst = args->mains->name[place - 1u],
                                    .src = name,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}) + 1u});
            memor.cpy(&(MemoriaCfg){.dst = args->mains->value[place - 1u],
                                    .src = value,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = POOL_BYTES}) + 1u});
        }
    }
}

// What one call of executables_npm_builders works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char outside[4][NAME_MAX_LEN];
} NpmBuildersCell;

// executables_npm_builders, working in `cell`
static void npm_builders_with(const ExecutablesFolderCtx *args, NpmBuildersCell *cell)
{
    static const char *const s_bun[3] = {"bun", "deno", "node"};
    static const char *const s_deno[3] = {"deno", "bun", "node"};
    static const char *const s_node[3] = {"node", "bun", "deno"};
    const char *const *order = NULL;
    char path[PATH_MAX_LEN];
    if ((EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx,
                    .folder = args->folder, .name = "bun.lock", .out = path) &&
         EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path)) ||
        (EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx,
                    .folder = args->folder, .name = "bun.lockb", .out = path) &&
         EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path)))
    {
        order = s_bun;
    }
    else if ((EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx,
                         .folder = args->folder, .name = "deno.json", .out = path) &&
              EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path)) ||
             (EMBED_CALL(executables_name_out_folder_internal.join, ExecutablesNameOutFolderCtx,
                         .folder = args->folder, .name = "deno.jsonc", .out = path) &&
              EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path)))
    {
        order = s_deno;
    }
    else if (EMBED_CALL(sea_table.outside, SeaCfg, .text = args->script, .found = cell->outside,
                        .capacity = 4u) == 0u)
    {
        order = s_node;
    }
    if (order != NULL)
    {
        args->one->with[0] = order[0];
        args->one->with[1] = order[1];
        args->one->with[2] = order[2];
        args->one->withs = 3u;
        return;
    }
    char found[PATH_MAX_LEN];
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int has_bun = EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "bun", .name = "bun",
                                   .path = found, .err_msg = &err_msg);
    err_msg.at = 0ULL;
    const int has_deno = EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "deno", .name = "deno",
                                    .path = found, .err_msg = &err_msg);
    // the bundlers the machine has first, Bun before Deno where it has both or neither
    args->one->with[0] = (!has_bun && has_deno) ? "deno" : "bun";
    args->one->with[1] = (!has_bun && has_deno) ? "bun" : "deno";
    args->one->with[2] = "node";
    args->one->withs = 3u;
}

// the programs that can build a bin, with the one that a job takes first unless the job says otherwise. That is Bun
// where the package contains Bun's lock, and Deno where it contains Deno's settings. Else it is Node itself where the
// script requires no module outside Node, which a single executable of Node's cannot contain. Else it is the bundlers,
// those that the machine has before those it lacks
void executables_npm_builders(const ExecutablesFolderCtx *args)
{
    NpmBuildersCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_executables_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    npm_builders_with(args, cell);
    g_platform_guard->buf_release(cell, g_executables_owner);
}
