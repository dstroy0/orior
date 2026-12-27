// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_jobs.c: the facts of this machine that make a build job, and the C compiler and linker that a build for
// another machine needs. Also the params of the job that builds each program that the tree's scripts make
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../program/command_line/command_line_base_calls.h"
#include "../../text/text.h"
#include "executables_internal.h"

// the target choice that builds for the machine the build runs on, and the cgo choice that leaves it to Go
static const char s_this_machine[] = "this machine";

static const char s_as_go_chooses[] = "as Go chooses";

// the targets that Rust can build a binary for, by Rust's own names. The musl ones link as a whole file that requires
// no glibc
static const char *const s_rust_targets[8] = {
    s_this_machine,           "x86_64-unknown-linux-musl", "aarch64-unknown-linux-musl", "x86_64-unknown-linux-gnu",
    "x86_64-pc-windows-msvc", "aarch64-pc-windows-msvc",   "x86_64-apple-darwin",        "aarch64-apple-darwin"};

void executables_program_file(const ExecutablesNameOutFolderCtx *args)
{
    VerbaLinea line = {args->out, NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, system_facts()->program_end);
    mmgr_line_finish(&line);
}

void executables_folder_get(const ExecutablesOutCtx *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->script, .out = folder))
    {
        memor.cpy(&(MemoriaCfg){.dst = folder,
                                .src = args->root,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) + 1u});
    }
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->root, .path = folder, .relative_out = args->out);
    if (args->out[0] == '\0')
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->out, .src = ".", .bytes = cellul.len(&(CatenaFinitaCfg){.src = ".", .cap = POOL_BYTES}) + 1u});
    }
}

void executables_build_folder(const ExecutablesOutCtx *args)
{
    char folder[PATH_MAX_LEN];
    EMBED_CALL(executables_out_internal.folder_get, ExecutablesOutCtx, .root = args->root, .script = args->script,
               .out = folder);
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "build/");
    mmgr_line_put(&line, args->tool);
    mmgr_line_ch(&line, '/');
    if (!cellul.eq(&(CatenaFinitaCfg){.src = folder, .other = ".", .cap = POOL_BYTES}))
    {
        mmgr_line_put(&line, folder);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_finish(&line);
}

void executables_go_host(const ExecutablesSystemCtx *args)
{
    *args->system = system_facts()->go_system;
    *args->processor = system_facts()->go_processor;
}

const char *executables_first(const ExecutablesKeyCtx *args)
{
    const char *const first =
        EMBED_CALL(catalog_key.values_first, CatalogKeyCfg, .values = args->values, .key = args->key);
    return ((first != EMBED_NULL) && (first[0] != '\0')) ? first : args->fallback;
}

typedef struct
{
    const char *system;
    const char *processor;
    char *out;
    const char *zig;
    const char *language;
    const char *target;
    unsigned long long capacity;
    Catalog *catalog;
    const char *key;
    const char *const *choices;
    unsigned int count;
    const Executable *exe;
} ExecutablesJobsCtx;
// Zig's name for a system and processor, as `zig cc -target` takes it, from Go's names or Rust's target, into `out`,
// sized for NAME_MAX_LEN: 1, or 0 where Zig has none
EMBED_INLINE int zig_target(const ExecutablesJobsCtx *args)
{
    const char *zig_processor;
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->processor, .other = "amd64", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->processor, .other = "x86_64", .cap = POOL_BYTES})))
    {
        zig_processor = "x86_64";
    }
    else if ((cellul.eq(&(CatenaFinitaCfg){.src = args->processor, .other = "arm64", .cap = POOL_BYTES})) ||
             (cellul.eq(&(CatenaFinitaCfg){.src = args->processor, .other = "aarch64", .cap = POOL_BYTES})))
    {
        zig_processor = "aarch64";
    }
    else
    {
        zig_processor = EMBED_NULL;
    }
    const char *zig_system;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->system, .other = "linux", .cap = POOL_BYTES}))
    {
        zig_system = "linux-musl";
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->system, .other = "windows", .cap = POOL_BYTES}))
    {
        zig_system = "windows-gnu";
    }
    else if ((cellul.eq(&(CatenaFinitaCfg){.src = args->system, .other = "darwin", .cap = POOL_BYTES})) ||
             (cellul.eq(&(CatenaFinitaCfg){.src = args->system, .other = "macos", .cap = POOL_BYTES})))
    {
        zig_system = "macos";
    }
    else
    {
        zig_system = EMBED_NULL;
    }
    if ((zig_processor == EMBED_NULL) || (zig_system == EMBED_NULL))
    {
        return 0;
    }
    VerbaLinea line = {args->out, NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, zig_processor);
    mmgr_line_ch(&line, '-');
    mmgr_line_put(&line, zig_system);
    return mmgr_line_finish(&line) != 0ULL;
}

// `zig cc` or `zig c++` for a Zig target, as a variable of the environment stores it, into `out`
EMBED_INLINE void zig_command(const ExecutablesJobsCtx *args)
{
    VerbaLinea line = {args->out, args->capacity, 0ULL};
    mmgr_line_put(&line, args->zig);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, args->language);
    mmgr_line_put(&line, " -target ");
    mmgr_line_put(&line, args->target);
    mmgr_line_finish(&line);
}

void executables_cross_env(const ExecutablesTypeCfg *args)
{
    const Values *values = args->values;
    char zig[PATH_MAX_LEN + 2u];
    char found[PATH_MAX_LEN];
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int has_zig = EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "zig", .name = "zig",
                                   .path = found, .err_msg = &err_msg);
    VerbaLinea quoted = {zig, EMBED_SIZEOF(zig), 0ULL};
    const int spaced = cellul.chr(&(CatenaFinitaCfg){.src = found, .cap = POOL_BYTES, .byte = ' '}) != EMBED_NULL;
    mmgr_line_put(&quoted, (has_zig && spaced) ? "\"" : "");
    mmgr_line_put(&quoted, has_zig ? found : "");
    mmgr_line_put(&quoted, (has_zig && spaced) ? "\"" : "");
    mmgr_line_finish(&quoted);
    char target[NAME_MAX_LEN];
    char command[PATH_MAX_LEN + NAME_MAX_LEN];
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = "go", .cap = POOL_BYTES}))
    {
        const char *host_system = EMBED_NULL;
        const char *host_processor = EMBED_NULL;
        EMBED_CALL(executables_system_internal.go_host, ExecutablesSystemCtx, .system = &host_system,
                   .processor = &host_processor);
        const char *const system = EMBED_CALL(executables_key_internal.first, ExecutablesKeyCtx, .values = values,
                                              .key = "GOOS", .fallback = host_system);
        const char *const processor = EMBED_CALL(executables_key_internal.first, ExecutablesKeyCtx, .values = values,
                                                 .key = "GOARCH", .fallback = host_processor);
        const int other =
            (!cellul.eq(&(CatenaFinitaCfg){.src = system, .other = host_system, .cap = POOL_BYTES})) ||
            (!cellul.eq(&(CatenaFinitaCfg){.src = processor, .other = host_processor, .cap = POOL_BYTES}));
        if ((cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(executables_key_internal.first, ExecutablesKeyCtx,
                                                            .values = values, .key = "CGO_ENABLED",
                                                            .fallback = s_as_go_chooses),
                                          .other = "1",
                                          .cap = POOL_BYTES})) &&
            other && has_zig &&
            EMBED_CALL(zig_target, ExecutablesJobsCtx, .system = system, .processor = processor, .out = target))
        {
            EMBED_CALL(zig_command, ExecutablesJobsCtx, .zig = zig, .language = "cc", .target = target, .out = command,
                       .capacity = EMBED_SIZEOF(command));
            EMBED_CALL(args->each, EachNameValueCfg, .context = args->context, .name = "CC", .value = command);
            EMBED_CALL(zig_command, ExecutablesJobsCtx, .zig = zig, .language = "c++", .target = target, .out = command,
                       .capacity = EMBED_SIZEOF(command));
            EMBED_CALL(args->each, EachNameValueCfg, .context = args->context, .name = "CXX", .value = command);
        }
        return;
    }
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = "rust", .cap = POOL_BYTES}))
    {
        return;
    }
    const char *const rust = EMBED_CALL(executables_key_internal.first, ExecutablesKeyCtx, .values = values,
                                        .key = "target", .fallback = s_this_machine);
    // a target cut short would name another. A target past a name's room sets no variable
    const embed_word rust_length = cellul.len(&(CatenaFinitaCfg){.src = rust, .cap = NAME_MAX_LEN});
    if ((rust_length == NAME_MAX_LEN) ||
        cellul.eq(&(CatenaFinitaCfg){.src = rust, .other = s_this_machine, .cap = POOL_BYTES}))
    {
        return;
    }
    // the target's variables' names: the target in upper case, `_` for each `-`
    char upper[NAME_MAX_LEN];
    char lower[NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = upper, .src = rust, .bytes = rust_length + 1u});
    memor.cpy(&(MemoriaCfg){.dst = lower, .src = rust, .bytes = rust_length + 1u});
    const unsigned long long upper_size = cellul.len(&(CatenaFinitaCfg){.src = upper, .cap = POOL_BYTES});
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = upper, .size = upper_size, .from = '-', .to = '_');
    EMBED_CALL(text_size_from.raise, TextSizeFromCfg, .text_out = upper, .size = upper_size);
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = lower, .size = upper_size, .from = '-', .to = '_');
    char linker[NAME_MAX_LEN * 2u];
    VerbaLinea named = {linker, EMBED_SIZEOF(linker), 0ULL};
    mmgr_line_put(&named, "CARGO_TARGET_");
    mmgr_line_put(&named, upper);
    mmgr_line_put(&named, "_LINKER");
    mmgr_line_finish(&named);
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = rust, .cap = POOL_BYTES});
    char set[PATH_MAX_LEN];
    const int on_linux = system_facts()->on_linux;
    if ((length >= 11ULL) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = rust + length - 11ULL, .other = "-linux-musl", .cap = POOL_BYTES})) &&
        !on_linux &&
        !EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = linker, .value_out = set,
                    .capacity = EMBED_SIZEOF(set)))
    {
        EMBED_CALL(args->each, EachNameValueCfg, .context = args->context, .name = linker, .value = "rust-lld");
    }
    char processor[NAME_MAX_LEN];
    const char *const dash = cellul.chr(&(CatenaFinitaCfg){.src = rust, .cap = POOL_BYTES, .byte = '-'});
    VerbaLinea part = {processor, EMBED_SIZEOF(processor), 0ULL};
    mmgr_line_put_n(&part, rust, (dash != EMBED_NULL) ? (unsigned long long)(dash - rust) : length);
    mmgr_line_finish(&part);
    const char *system;
    if (cellul.find(&(CatenaFinitaCfg){.src = rust, .cap = POOL_BYTES, .other = "linux", .other_cap = POOL_BYTES}) !=
        EMBED_NULL)
    {
        system = "linux";
    }
    else if (cellul.find(&(CatenaFinitaCfg){
                 .src = rust, .cap = POOL_BYTES, .other = "windows-gnu", .other_cap = POOL_BYTES}) != EMBED_NULL)
    {
        system = "windows";
    }
    else if (cellul.find(&(CatenaFinitaCfg){
                 .src = rust, .cap = POOL_BYTES, .other = "apple", .other_cap = POOL_BYTES}) != EMBED_NULL)
    {
        system = "darwin";
    }
    else
    {
        system = "";
    }
    if (has_zig && EMBED_CALL(zig_target, ExecutablesJobsCtx, .system = system, .processor = processor, .out = target))
    {
        char compiler[NAME_MAX_LEN * 2u];
        VerbaLinea name = {compiler, EMBED_SIZEOF(compiler), 0ULL};
        mmgr_line_put(&name, "CC_");
        mmgr_line_put(&name, lower);
        mmgr_line_finish(&name);
        EMBED_CALL(zig_command, ExecutablesJobsCtx, .zig = zig, .language = "cc", .target = target, .out = command,
                   .capacity = EMBED_SIZEOF(command));
        EMBED_CALL(args->each, EachNameValueCfg, .context = args->context, .name = compiler, .value = command);
    }
}

// a choice param put on the last job, its first choice its default
EMBED_INLINE void executables_choice(const ExecutablesJobsCtx *args)
{
    Catalog *catalog = args->catalog;
    const char *key = args->key;
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = key, .type = "choice",
               .required = 1);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog, .choice = args->choices[at]);
    }
}

// the params a type of build takes before those every build takes
EMBED_INLINE void type_params(const ExecutablesJobsCtx *args)
{
    static const char *const s_profiles[2] = {"dev", "release"};
    static const char *const s_configs[4] = {"Debug", "Release", "RelWithDebInfo", "MinSizeRel"};
    static const char *const s_buildtypes[4] = {"debug", "debugoptimized", "release", "minsize"};
    static const char *const s_cgo[3] = {s_as_go_chooses, "0", "1"};
    static const char *const s_dotnet_configs[2] = {"Debug", "Release"};
    static const char *const s_outputs[2] = {"files", "one file"};
    static const char *const s_optimize[4] = {"Debug", "ReleaseSafe", "ReleaseFast", "ReleaseSmall"};
    if (args->exe->type == TYPE_CARGO)
    {
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "profile",
                   .choices = s_profiles, .count = 2u);
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "target",
                   .choices = s_rust_targets, .count = 8u);
    }
    else if (args->exe->type == TYPE_CMAKE)
    {
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "config",
                   .choices = s_configs, .count = 4u);
    }
    else if (args->exe->type == TYPE_MESON)
    {
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "buildtype",
                   .choices = s_buildtypes, .count = 4u);
    }
    else if (args->exe->type == TYPE_GO)
    {
        const char *system = EMBED_NULL;
        const char *processor = EMBED_NULL;
        EMBED_CALL(executables_system_internal.go_host, ExecutablesSystemCtx, .system = &system,
                   .processor = &processor);
        // each choice with this machine's first
        const char *const systems_all[3] = {"windows", "linux", "darwin"};
        const char *const processors_all[2] = {"amd64", "arm64"};
        const char *systems[4] = {system, EMBED_NULL, EMBED_NULL, EMBED_NULL};
        const char *processors[3] = {processor, EMBED_NULL, EMBED_NULL};
        unsigned int system_count = 1u;
        unsigned int processor_count = 1u;
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            if (!cellul.eq(&(CatenaFinitaCfg){.src = systems_all[at], .other = system, .cap = POOL_BYTES}))
            {
                systems[system_count] = systems_all[at];
                system_count += 1u;
            }
        }
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            if (!cellul.eq(&(CatenaFinitaCfg){.src = processors_all[at], .other = processor, .cap = POOL_BYTES}))
            {
                processors[processor_count] = processors_all[at];
                processor_count += 1u;
            }
        }
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "GOOS", .choices = systems,
                   .count = system_count);
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "GOARCH",
                   .choices = processors, .count = processor_count);
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "CGO_ENABLED",
                   .choices = s_cgo, .count = 3u);
    }
    else if (args->exe->type == TYPE_DOTNET)
    {
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "configuration",
                   .choices = s_dotnet_configs, .count = 2u);
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "output",
                   .choices = s_outputs, .count = 2u);
    }
    else if ((args->exe->type == TYPE_ZIG) && args->exe->optimize)
    {
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "optimize",
                   .choices = s_optimize, .count = 4u);
    }
    else if ((args->exe->type == TYPE_NPM) && (args->exe->withs != 0u))
    {
        EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = args->catalog, .key = "with",
                   .choices = args->exe->with, .count = args->exe->withs);
    }
}

void command_line_executables_jobs(const CatalogRootCfg *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    Executables found = {EMBED_NULL, 0u, 0u, EMBED_NULL};
    EMBED_CALL(executables_found_internal.read, ExecutablesFoundCtx, .root = root, .found = &found);
    for (unsigned int index = 0u; index < found.count; index += 1u)
    {
        const Executable *const exe = &found.item[found.order[index]];
        unsigned int named = 0u;
        for (unsigned int other = 0u; other < found.count; other += 1u)
        {
            named +=
                (cellul.eq(&(CatenaFinitaCfg){.src = found.item[other].name, .other = exe->name, .cap = POOL_BYTES}))
                    ? 1u
                    : 0u;
        }
        char title[PATH_MAX_LEN];
        VerbaLinea line = {title, EMBED_SIZEOF(title), 0ULL};
        if (named > 1u)
        {
            char folder[PATH_MAX_LEN];
            const char *base = "";
            if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = exe->script, .out = folder))
            {
                base = folder;
                const unsigned long long base_end =
                    EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = folder,
                               .at = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}), .set = "/\\");
                base = (base_end != 0ULL) ? (folder + base_end) : base;
            }
            mmgr_line_put(&line, base);
            mmgr_line_ch(&line, '/');
        }
        mmgr_line_put(&line, exe->name);
        mmgr_line_finish(&line);
        if (EMBED_CALL(executables_root_internal.job_begin, ExecutablesRootCtx, .root = root, .exe = exe,
                       .title = title, .catalog = catalog))
        {
            EMBED_CALL(type_params, ExecutablesJobsCtx, .exe = exe, .catalog = catalog);
            static const char *const s_then[3] = {"build", "run", "run as the system runs it"};
            EMBED_CALL(executables_choice, ExecutablesJobsCtx, .catalog = catalog, .key = "then", .choices = s_then,
                       .count = 3u);
            EMBED_CALL(catalog_choice_table.trace, CatalogChoiceCfg, .catalog = catalog);
            EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "folder", .type = "dir",
                       .required = 0);
            EMBED_CALL(executables_root_internal.steps, ExecutablesRootCtx, .root = root, .exe = exe,
                       .catalog = catalog);
        }
    }
    g_platform_guard->buf_release(found.item, g_executables_owner);
    g_platform_guard->buf_release(found.order, g_executables_owner);
    found = (Executables){EMBED_NULL, 0u, 0u, EMBED_NULL};
}
