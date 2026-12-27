// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gradle_build.c: a Gradle build around a script. That is whether a word is a configuration that Gradle or the script
// declares, and the folder of the build that a file belongs to. Also the program that runs it, and the catalogs of its
// `gradle` folder, at max CLI_GRADLE_CATALOGS of them
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "gradle_internal.h"

#include "../../../../includes/text/text.h"

// the ends of the configurations that a source set or a build variant declares
static const char *const s_suffixes[8] = {"Implementation",      "Api",  "CompileOnly", "RuntimeOnly",
                                          "AnnotationProcessor", "Kapt", "Ksp",         "CompileOnlyApi"};

int cli_gradle_known_configuration(const CliGradleSizeWordCtx *args)
{
    for (unsigned int at = 0u; at < 30u; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = cli_gradle_configurations[at], .cap = POOL_BYTES}) == args->size) &&
            (memor.cmp(&(MemoriaCfg){.src = cli_gradle_configurations[at],
                                     .other = args->word_text,
                                     .bytes = (embed_word)args->size}) == 0))
        {
            return 1;
        }
    }
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = cli_gradle_helpers[at], .cap = POOL_BYTES});
        while ((length >= 2u) &&
               (memor.cmp(&(MemoriaCfg){.src = cli_gradle_helpers[at] + length - 2u, .other = "()", .bytes = 2u}) == 0))
        {
            length -= 2u;
        }
        if ((length == args->size) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = cli_gradle_helpers[at], .other = args->word_text, .bytes = (embed_word)args->size}) == 0))
        {
            return 1;
        }
    }
    for (unsigned int at = 0u; at < args->script->declares; at += 1u)
    {
        if ((args->script->declared_size[at] == args->size) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = args->script->declared[at], .other = args->word_text, .bytes = (embed_word)args->size}) == 0))
        {
            return 1;
        }
    }
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = s_suffixes[at], .cap = POOL_BYTES});
        if ((args->size > length) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = args->word_text + args->size - length, .other = s_suffixes[at], .bytes = length}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

typedef struct
{
    const char *root;
    const char *folder;
    const char *name;
    const char *from;
    char *out;
} GradleBuildCtx;
// whether `folder` is `root` or lies inside it
EMBED_INLINE int gradle_inside(const GradleBuildCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES});
    if (!EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->folder, .other_pointer = args->root,
                    .size = length))
    {
        return 0;
    }
    const char after = args->folder[length];
    return (after == '\0') || (after == '/') || (after == '\\') ||
           ((length > 0u) && ((args->root[length - 1u] == '/') || (args->root[length - 1u] == '\\')));
}

// whether `name` is a file in `folder`
EMBED_INLINE int gradle_has_file(const GradleBuildCtx *args)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->folder, .relative = args->name, .joined = path);
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

// `from` copied into `out`, sized for PATH_MAX_LEN
EMBED_INLINE void gradle_copy(const GradleBuildCtx *args)
{
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->from);
    (void)mmgr_line_finish(&line);
}

void cli_gradle_build_root(const CliGradleRootCtx *args)
{
    const char *path = args->path;
    char start[PATH_MAX_LEN];
    char above[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = start))
    {
        EMBED_CALL(gradle_copy, GradleBuildCtx, .from = args->root, .out = start);
    }
    if (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) == CLI_BUILD_CATALOG)
    {
        EMBED_CALL(gradle_copy, GradleBuildCtx,
                   .from = EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = start, .out = above)
                               ? above
                               : args->root,
                   .out = start);
    }
    char folder[PATH_MAX_LEN];
    EMBED_CALL(gradle_copy, GradleBuildCtx, .from = start, .out = folder);
    for (;;)
    {
        if (EMBED_CALL(gradle_has_file, GradleBuildCtx, .folder = folder, .name = "settings.gradle") ||
            EMBED_CALL(gradle_has_file, GradleBuildCtx, .folder = folder, .name = "settings.gradle.kts") ||
            EMBED_CALL(gradle_has_file, GradleBuildCtx, .folder = folder, .name = "gradlew"))
        {
            EMBED_CALL(gradle_copy, GradleBuildCtx, .from = folder, .out = args->out);
            return;
        }
        if ((cellul.eq(&(CatenaFinitaCfg){.src = folder, .other = args->root, .cap = POOL_BYTES})) ||
            !EMBED_CALL(gradle_inside, GradleBuildCtx, .root = args->root, .folder = folder) ||
            !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = folder, .out = above))
        {
            EMBED_CALL(gradle_copy, GradleBuildCtx, .from = start, .out = args->out);
            return;
        }
        EMBED_CALL(gradle_copy, GradleBuildCtx, .from = above, .out = folder);
    }
}

void cli_gradle_program(const CliBuildsCtx *args)
{
    EMBED_CALL(gradle_copy, GradleBuildCtx,
               .from = EMBED_CALL(gradle_has_file, GradleBuildCtx, .folder = args->folder, .name = "gradlew")
                           ? "./gradlew"
                           : "gradle",
               .out = args->out);
}

// The catalogs of a `gradle` folder as the call gathers them: the catalogs, and the folder
typedef struct
{
    CliGradleCatalogs *catalogs;
    const char *folder;
} CliGradleGathered;

// a catalog of the `gradle` folder stored, where its name ends `.versions.toml`
static void gradle_catalog_visit(const EachNameIsFolderCfg *args)
{
    const CliGradleGathered *const gathered = args->context;
    CliGradleCatalogs *const catalogs = gathered->catalogs;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    if (args->is_folder || (length < 14u) ||
        (!cellul.eq(
            &(CatenaFinitaCfg){.src = args->name + length - 14u, .other = ".versions.toml", .cap = POOL_BYTES})) ||
        (catalogs->count == CLI_GRADLE_CATALOGS) || (length - 14u >= NAME_MAX_LEN))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = catalogs->name[catalogs->count], .src = args->name, .bytes = length - 14u});
    catalogs->name[catalogs->count][length - 14u] = '\0';
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = gathered->folder, .relative = args->name,
               .joined = catalogs->path[catalogs->count]);
    catalogs->count += 1u;
}

// two catalogs in the order of their names, then their paths
static int gradle_catalog_order(const void *one, const void *other)
{
    const char *const *const left = one;
    const char *const *const right = other;
    const int names = EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = left[0], .other_pointer = right[0]);
    return (names != 0) ? names
                        : EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = left[1], .other_pointer = right[1]);
}

// What one call of cli_gradle_catalogs works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliGradleCatalogs sorted;
} CliGradleCatalogsCell;

// cli_gradle_catalogs, working in `cell`
static void cli_gradle_catalogs_with(const CliGradleFolderCtx *args, CliGradleCatalogsCell *cell)
{
    static const char *s_pairs[CLI_GRADLE_CATALOGS][2];
    args->catalogs->count = 0u;
    char gradle[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->folder, .relative = "gradle", .joined = gradle);
    CliGradleGathered gathered = {args->catalogs, gradle};
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = gradle,
                     .each = gradle_catalog_visit, .context_bytess = &gathered);
    for (unsigned int at = 0u; at < args->catalogs->count; at += 1u)
    {
        s_pairs[at][0] = args->catalogs->name[at];
        s_pairs[at][1] = args->catalogs->path[at];
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_pairs, .count = args->catalogs->count,
               .size = EMBED_SIZEOF(s_pairs[0]), .order = gradle_catalog_order);
    for (unsigned int at = 0u; at < args->catalogs->count; at += 1u)
    {
        EMBED_CALL(gradle_copy, GradleBuildCtx, .from = s_pairs[at][0], .out = cell->sorted.name[at]);
        EMBED_CALL(gradle_copy, GradleBuildCtx, .from = s_pairs[at][1], .out = cell->sorted.path[at]);
    }
    for (unsigned int at = 0u; at < args->catalogs->count; at += 1u)
    {
        EMBED_CALL(gradle_copy, GradleBuildCtx, .from = cell->sorted.name[at], .out = args->catalogs->name[at]);
        EMBED_CALL(gradle_copy, GradleBuildCtx, .from = cell->sorted.path[at], .out = args->catalogs->path[at]);
    }
}

void cli_gradle_catalogs(const CliGradleFolderCtx *args)
{
    CliGradleCatalogsCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_gradle_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_gradle_catalogs_with(args, cell);
    g_platform_guard->buf_release(cell, g_gradle_owner);
}
