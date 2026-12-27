// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_programs.c: the programs that the query needs, named by role and never by path. That is each role's name as a
// person reads it, and the programs as the PATH alone gives them. The command line falls back to those where the reader
// chose no toolchain
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/system_calls/query_internal.h"
#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// what the walk for MSVC's host compiler records: the folder it is in, a level's names, and the newest cl found
typedef struct
{
    char folder[QUERY_PATH_MAX_LEN];
    char found[QUERY_PATH_MAX_LEN];
    unsigned int depth;
} QueryClWalk;

// the byte between the folders of a PATH, and the byte between a path's parts, on this system
#define QUERY_PATH_SEPARATOR (system_facts()->list_separator)
#define QUERY_FOLDER_SEPARATOR (system_facts()->path_separator)

// the longest PATH the query reads
#define QUERY_RUN_PATH_MAX_LEN 32768u

const char *query_role_name(const QueryCfg *args)
{
    static const char *const s_names[QUERY_ROLE_COUNT] = {
        "the C compiler", "the C++ compiler", "nvcc",   "nvdisasm", "cuobjdump", "cl",
        "python",         "nvidia-smi",       "docker", "curl",     "tar"};
    return ((unsigned int)args->role < (unsigned int)QUERY_ROLE_COUNT) ? s_names[args->role] : "a program";
}

typedef struct
{
    const char *folder;
    unsigned long long folder_length;
    const char *name;
    char *path;
    embed_word capacity;
    const char *const *names;
    unsigned int count;
    QueryClWalk *walk;
    unsigned int depth;
} ProgramsCtx;
// `name` as a program in `folder`, with the ending that a program's name takes on this system, where it is there,
// written into `path`: 1, or 0.
//
// Where the system gives a program an ending, a file without the ending is not a program. Docker for Windows puts a
// shell script `docker` beside `docker.exe`, and Windows cannot start the script
EMBED_INLINE int query_in_folder(const ProgramsCtx *args)
{
    char *path = args->path;
    VerbaLinea line = {path, args->capacity, 0ULL};
    mmgr_line_put_n(&line, args->folder, args->folder_length);
    mmgr_line_ch(&line, QUERY_FOLDER_SEPARATOR);
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, system_facts()->program_end);
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
}

static const char *query_run_path_read(void *context)
{
    (void)context;
    static char s_path[QUERY_ENVIRONMENT_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH", .value_out = s_path,
                    .capacity = EMBED_SIZEOF(s_path)))
    {
        s_path[0] = '\0';
    }
    return s_path;
}

// The first of `names`, `count` of them, that a folder of the PATH holds as a program, written into `path`. The call
// looks for each name in every folder before it looks for the next name. 1, or 0
EMBED_INLINE int query_on_path_find(const ProgramsCtx *args)
{
    const char *const run_path = query_run_path_read(EMBED_NULL);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *folder = run_path;
        while (*folder != '\0')
        {
            const char *const end =
                cellul.chr(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES, .byte = QUERY_PATH_SEPARATOR});
            const unsigned long long length = (end != EMBED_NULL)
                                                  ? (unsigned long long)(end - folder)
                                                  : cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES});
            if ((length != 0ULL) && EMBED_CALL(query_in_folder, ProgramsCtx, .folder = folder, .folder_length = length,
                                               .name = args->names[at], .path = args->path, .capacity = args->capacity))
            {
                return 1;
            }
            folder += length + ((end != EMBED_NULL) ? 1u : 0u);
        }
    }
    return 0;
}

static void query_cl_walk(const EachNameIsFolderCfg *args);

// the folder `walk` is in joined with `name`, walked one level down at `depth`, and was back from
EMBED_INLINE void query_cl_enter(const ProgramsCtx *args)
{
    unsigned int depth = args->depth;
    const embed_word existing = cellul.len(&(CatenaFinitaCfg){.src = args->walk->folder, .cap = POOL_BYTES});
    VerbaLinea line = {args->walk->folder, EMBED_SIZEOF(args->walk->folder), existing};
    mmgr_line_ch(&line, QUERY_FOLDER_SEPARATOR);
    mmgr_line_put(&line, args->name);
    if (mmgr_line_finish(&line) != 0ULL)
    {
        const unsigned int saved_depth = args->walk->depth;
        args->walk->depth = depth;
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->walk->folder,
                   .each = query_cl_walk, .context_bytess = args->walk);
        args->walk->depth = saved_depth;
    }
    args->walk->folder[existing] = '\0';
}

// The walk under a base. At depth 0 is a year or a version: the version holds `bin\Hostx64\x64\cl.exe` directly, or the
// year holds an edition that holds `VC\Tools\MSVC\<version>`. The call records the found one where its path sorts last
static void query_cl_walk(const EachNameIsFolderCfg *args)
{
    void *context = args->context;
    const char *name = args->name;
    QueryClWalk *const walk = (QueryClWalk *)context;
    if (!args->is_folder)
    {
        return;
    }
    if ((walk->depth == 0u) || (walk->depth == 2u))
    {
        char cl[QUERY_PATH_MAX_LEN];
        VerbaLinea line = {cl, EMBED_SIZEOF(cl), 0ULL};
        mmgr_line_put(&line, walk->folder);
        mmgr_line_ch(&line, QUERY_FOLDER_SEPARATOR);
        mmgr_line_put(&line, name);
        mmgr_line_put(&line, "\\bin\\Hostx64\\x64\\cl.exe");
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = cl) &&
            (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = cl, .other_pointer = walk->found) > 0))
        {
            memor.cpy(&(MemoriaCfg){.dst = walk->found,
                                    .src = cl,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = cl, .cap = POOL_BYTES}) + 1u});
        }
    }
    if (walk->depth == 0u)
    {
        EMBED_CALL(query_cl_enter, ProgramsCtx, .walk = walk, .name = name, .depth = 1u);
    }
    else if (walk->depth == 1u)
    {
        const embed_word existing = cellul.len(&(CatenaFinitaCfg){.src = walk->folder, .cap = POOL_BYTES});
        VerbaLinea line = {walk->folder, EMBED_SIZEOF(walk->folder), existing};
        mmgr_line_ch(&line, QUERY_FOLDER_SEPARATOR);
        mmgr_line_put(&line, name);
        mmgr_line_put(&line, "\\VC\\Tools\\MSVC");
        if (mmgr_line_finish(&line) != 0ULL)
        {
            walk->depth = 2u;
            EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = walk->folder,
                       .each = query_cl_walk, .context_bytess = walk);
            walk->depth = 1u;
        }
        walk->folder[existing] = '\0';
    }
}

// MSVC's host compiler as nvcc wants it on Windows: the newest `cl` under Visual Studio's MSVC tools, the Build Tools'
// first. It goes into `path`. 1, or 0 where the machine has none
EMBED_INLINE int query_cl_install(const ProgramsCtx *args)
{
    static const char *const s_bases[2] = {
        "C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Tools\\MSVC",
        "C:\\Program Files\\Microsoft Visual Studio"};
    static QueryClWalk s_walk;
    s_walk.found[0] = '\0';
    for (unsigned int base = 0u; base < 2u; base += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_walk.folder,
                                .src = s_bases[base],
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_bases[base], .cap = POOL_BYTES}) + 1u});
        s_walk.depth = 0u;
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = s_walk.folder,
                   .each = query_cl_walk, .context_bytess = &s_walk);
    }
    if (s_walk.found[0] == '\0')
    {
        return 0;
    }
    VerbaLinea line = {args->path, args->capacity, 0ULL};
    mmgr_line_put(&line, s_walk.found);
    return mmgr_line_finish(&line) != 0ULL;
}

static int query_on_path_program(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    QueryRole role = args->role;
    char *path = args->path;
    embed_word capacity = args->capacity;
    // Clang first, as ui/cli/build.sh compiles with it. The entry of a program of Linux with no C library is a naked
    // function, and GCC makes none on AArch64. The calls of memory keep their loops through clang's no_builtin
    static const char *const s_c[3] = {"clang", "cc", "gcc"};
    static const char *const s_cxx[3] = {"clang++", "c++", "g++"};
    // Python 3's own name on this system first, then the other
    const int named_python =
        cellul.eq(&(CatenaFinitaCfg){.src = system_facts()->python_name, .other = "python", .cap = POOL_BYTES});
    const char *const pythons[2] = {system_facts()->python_name, named_python ? "python3" : "python"};
    static const char *const s_alone[QUERY_ROLE_COUNT] = {EMBED_NULL, EMBED_NULL, "nvcc",     EMBED_NULL,
                                                          EMBED_NULL, "cl",       EMBED_NULL, "nvidia-smi",
                                                          "docker",   "curl",     "tar"};
    int found = 0;
    if (role == QUERY_ROLE_C)
    {
        found =
            EMBED_CALL(query_on_path_find, ProgramsCtx, .names = s_c, .count = 3u, .path = path, .capacity = capacity);
    }
    else if (role == QUERY_ROLE_CXX)
    {
        found = EMBED_CALL(query_on_path_find, ProgramsCtx, .names = s_cxx, .count = 3u, .path = path,
                           .capacity = capacity);
    }
    else if (role == QUERY_ROLE_PYTHON)
    {
        found = EMBED_CALL(query_on_path_find, ProgramsCtx, .names = pythons, .count = 2u, .path = path,
                           .capacity = capacity);
    }
    else if ((role == QUERY_ROLE_NVDISASM) || (role == QUERY_ROLE_CUOBJDUMP))
    {
        // A program beside nvcc, in the folder of its real file. A link to nvcc, as /usr/local/bin/nvcc often is, has
        // none of the toolkit's other programs beside it
        char found_nvcc[QUERY_PATH_MAX_LEN];
        char nvcc[QUERY_PATH_MAX_LEN];
        const char *const nvcc_name = "nvcc";
        if (EMBED_CALL(query_on_path_find, ProgramsCtx, .names = &nvcc_name, .count = 1u, .path = found_nvcc,
                       .capacity = EMBED_SIZEOF(found_nvcc)) &&
            EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = found_nvcc, .full = nvcc,
                       .capacity = EMBED_SIZEOF(nvcc)))
        {
            const char *const slash =
                EMBED_CALL(text_byte.last, TextByteCfg, .text = nvcc,
                           .length_value = cellul.len(&(CatenaFinitaCfg){.src = nvcc, .cap = POOL_BYTES}),
                           .byte = QUERY_FOLDER_SEPARATOR);
            const unsigned long long folder = (slash != EMBED_NULL) ? (unsigned long long)(slash - nvcc) : 0ULL;
            found =
                (folder != 0ULL) && EMBED_CALL(query_in_folder, ProgramsCtx, .folder = nvcc, .folder_length = folder,
                                               .name = (role == QUERY_ROLE_NVDISASM) ? "nvdisasm" : "cuobjdump",
                                               .path = path, .capacity = capacity);
        }
    }
    else if ((unsigned int)role < (unsigned int)QUERY_ROLE_COUNT)
    {
        found = EMBED_CALL(query_on_path_find, ProgramsCtx, .names = &s_alone[role], .count = 1u, .path = path,
                           .capacity = capacity);
        found = found || ((role == QUERY_ROLE_CL) &&
                          EMBED_CALL(query_cl_install, ProgramsCtx, .path = path, .capacity = capacity));
    }
    if (!found)
    {
        command_line_message_put(
            &(MessageCfg){.id = "programs.not-on-path",
                          .out = args->err_msg,
                          .names = (const char *const[]){"program"},
                          .values = (const char *const[]){EMBED_CALL(query_table.role_name, QueryCfg, .role = role)},
                          .count = 1u});
    }
    return found;
}

QueryPrograms query_on_path(void)
{
    const QueryPrograms programs = {query_on_path_program, query_run_path_read, EMBED_NULL};
    return programs;
}
