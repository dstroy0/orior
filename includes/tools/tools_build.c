// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tools_build.c: a stale tool built into a folder. Every source gives an object under `<out>/objects/<name>`, and its
// compile writes the dependency file `<object>.d` beside it. An object compiles where it or its dependency file is
// not there, or where its source or a listed file is newer. The compilers run all at once.
//
// The link runs where the binary is not there or an object is newer than it. The device link does the same for the
// cubin. The call reports a compiler that is not there before it compiles.
//
// The stamp of the objects is `compiled.stamp` in their folder. It holds the compilers and every word of the compile
// and the link of the last build that linked. A tool whose stamp differs from the words of now is stale, and every
// object of it compiles again. The times of the files cannot tell that the words changed.
#include "../messages/messages.h"
#include "../text/text.h"
#include "../system_calls/query_loops.h"
#include "tools_internal.h"

// the max include folders that a tool names, MMgr's among them. Also the max words of one compile: the compiler, its
// flags, MMgr's settings, the includes, the source, the object and the dependency words
#define QUERY_INCLUDES_MAX 32u
#define QUERY_DEPENDS_WORDS 3u
#define QUERY_COMPILE_WORDS (8u + 4u + QUERY_INCLUDES_MAX + 8u + QUERY_DEPENDS_WORDS)
// One compile: the compiler, its words, the program first and NULL after the last, and the source they compile. Then
// the path of the dependency file that it writes beside its object
typedef struct
{
    const char *words[QUERY_COMPILE_WORDS];
    const char *source;
    char depends[QUERY_PATH_MAX_LEN];
} QueryCompile;

// the max of what a compiler or the linker printed that the call keeps to explain why a build failed. Also the bytes of
// the cell that holds it
#define QUERY_BUILD_OUTPUT_MAX_LEN 65536u
// the bytes of the words of a stamp, and the name of the stamp in the folder of the objects
#define QUERY_STAMP_BYTES 16384u
#define QUERY_STAMP_NAME "/compiled.stamp"

static char s_includes[QUERY_INCLUDES_MAX][QUERY_PATH_MAX_LEN + 2u];
// the stamp of the build of now, and the stamp that the folder of the objects holds
static char s_stamp_now[QUERY_STAMP_BYTES];
static char s_stamp_held[QUERY_STAMP_BYTES];

// The device build of a tool that names .cu files (QueryTool). Its .cu files and MMgr's line with the cellblock as the
// last walk listed them. Then the objects of the two passes. The host objects of the .cu files come first, and the link
// takes them. The device objects come after them, and the device link takes them
static QueryPaths s_device_sources;
static QueryPaths s_device_line;
static QueryPaths s_device_objects;
// nvcc, the words of its host compiler (query_nvcc_host), and the architecture of the part as two digits, as
// `-arch=sm_<arch>`
static char s_nvcc[QUERY_PATH_MAX_LEN];
static QueryWords s_nvcc_host;
static char s_arch[8];
static char s_arch_word[16];
// the architecture where nvidia-smi gives none, as exact_types_split_arches takes it
#define QUERY_DEVICE_ARCH_DEFAULT "86"

// the words of a host pass of a .cu file, and those of a device pass, after nvcc and its host compiler's words
#if defined(_WIN32)
static const char *const s_device_host_pass[] = {
    "-Xcompiler", "/Zc:preprocessor", "-x", "c++", "-Xcompiler", "/std:c++20 /Zc:__cplusplus /EHsc /O2", NULL};
static const char *const s_device_pass[] = {"-Xcompiler", "/Zc:preprocessor", "-x",  "cu", "-rdc=true",
                                            "-dlto",      "-std=c++20",       "-O2", NULL};
#else
static const char *const s_device_host_pass[] = {"-x", "c++", "-std=c++20", "-O2", "-Xcompiler", "-fPIC", NULL};
static const char *const s_device_pass[] = {"-x", "cu", "-rdc=true", "-dlto", "-std=c++20", "-O2", NULL};
#endif

typedef struct
{
    PlatformProgram *process;
    VerbaLinea *output;
    const char *name;
    const char *what;
    VerbaLinea *err_msg;
    const QueryCompile *compiles;
    unsigned int count;
    QueryCompile *compile;
    const char *compiler;
    const char *const *flags;
    unsigned int includes;
    int as_cxx;
    const char *source;
    const char *object;
    const char *root;
    const QueryPrograms *programs;
    const QueryTool *tool;
    const char *out;
    const char *binary;
    const char *c_compiler;
    char *cxx_compiler;
    int every;
    const char *stamp;
    unsigned long long stamp_bytes;
    const char *const *words;
    VerbaLinea *line;
    const char *const *pass;
    const char *phase;
    const char *objects;
    char *cubin;
    const QueryPaths *paths;
    unsigned int first;
    const char *depends_word;
    unsigned int word_at;
} ToolsBuildCtx;

// The dependency words of `compile` from its word `word_at`, and the NULL after them. The words are `depends_word`,
// `-MF` and the path `<object>.d`. The C compilers take -MMD, which lists the tree's own headers. The CUDA compiler
// takes -MD, which lists the system's headers too
EMBED_INLINE void query_depends_words(const ToolsBuildCtx *args)
{
    QueryCompile *const compile = args->compile;
    VerbaLinea line = {compile->depends, sizeof(compile->depends), 0ULL};
    mmgr_line_put(&line, args->object);
    mmgr_line_put(&line, ".d");
    (void)mmgr_line_finish(&line);
    compile->words[args->word_at] = args->depends_word;
    compile->words[args->word_at + 1u] = "-MF";
    compile->words[args->word_at + 2u] = compile->depends;
    compile->words[args->word_at + 3u] = NULL;
}

// 1 where an object `object` is fresh against its source `source`, as query_fresh judges it
EMBED_INLINE int query_object_fresh(const ToolsBuildCtx *args)
{
    unsigned long long source_time = 0ULL;
    unsigned long long object_time = 0ULL;
    unsigned long long depends_time = 0ULL;
    const int source_known = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->source,
                                        .seconds = &source_time);
    const int object_known = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->object,
                                        .seconds = &object_time);
    const int depends_known =
        object_known && EMBED_CALL(query_tools_object_newest_internal.depends_newest, QueryToolsObjectNewestCtx,
                                   .object = args->object, .newest = &depends_time);
    return EMBED_CALL(query_tools_source_known_internal.fresh, QueryToolsSourceKnownCtx, .source_known = source_known,
                      .source = source_time, .object_known = object_known, .object = object_time,
                      .depends_known = depends_known, .depends = depends_time);
}

// 1 where the link must run: `binary` is not there, or an object of `paths` from `first` to before `count` is not
// there or is newer than it. Each object that the call compiled is newer than it
EMBED_INLINE int query_link_needed(const ToolsBuildCtx *args)
{
    unsigned long long built = 0ULL;
    int needed =
        !EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->binary, .seconds = &built);
    for (unsigned int at = args->first; !needed && (at < args->count); at += 1u)
    {
        unsigned long long seconds = 0ULL;
        needed = !EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->paths->path[at],
                             .seconds = &seconds) ||
                 (seconds > built);
    }
    return needed;
}

// each of the NULL-ended `words` put on `line`, one a line
EMBED_INLINE void query_stamp_words(const ToolsBuildCtx *args)
{
    for (unsigned int at = 0u; (args->words != NULL) && (args->words[at] != NULL); at += 1u)
    {
        mmgr_line_put(args->line, args->words[at]);
        mmgr_line_ch(args->line, '\n');
    }
}
// the output of `process` read to its end, QUERY_BUILD_OUTPUT_MAX_LEN bytes of it at max, into `output`, a line. The
// call drops its blank lines at the end, closes it, and waits on the process. It returns its exit code
EMBED_INLINE long long query_build_read(const ToolsBuildCtx *args)
{
    PlatformProgram *process = args->process;
    VerbaLinea *output = args->output;
    char *const cell = g_platform_guard->temporary_buf_alloc(QUERY_BUILD_OUTPUT_MAX_LEN + 1ULL, g_query_owner);
    *output = mmgr_line_over(cell, QUERY_BUILD_OUTPUT_MAX_LEN + 1ULL);
    for (;;)
    {
        char piece[4096];
        const unsigned long long got = EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx,
                                                  .process = process, .piece = piece, .capacity_u64 = sizeof(piece));
        if (got == 0ULL)
        {
            break;
        }
        const unsigned long long capacity =
            (output->at < QUERY_BUILD_OUTPUT_MAX_LEN) ? (QUERY_BUILD_OUTPUT_MAX_LEN - output->at) : 0ULL;
        mmgr_line_put_n(output, piece, (got < capacity) ? got : capacity);
    }
    // what the compiler printed, with its blank lines at the end dropped
    if (mmgr_line_ok(output))
    {
        output->at = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = output->out,
                                .at = output->at, .set = "\n\r");
    }
    (void)mmgr_line_finish(output);
    return EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = process);
}

// A build that failed. The message of id `what` names `name`, and what the compiler printed, `output`, follows it in
// `err_msg`. The call gives back the cell of `output`
EMBED_INLINE void query_build_fail(const ToolsBuildCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = args->what,
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    mmgr_line_ch(args->err_msg, '\n');
    mmgr_line_put_n(args->err_msg, args->output->out, mmgr_line_ok(args->output) ? args->output->at : 0ULL);
    g_platform_guard->buf_release(args->output->out, g_query_owner);
}

// Every compile of `compiles`, `count` of them, started at once and then read in their order: 1, or 0 with the first
// that fails reported. A start that fails starts no more, and the call still reads each compile that started
EMBED_INLINE int query_compiled_at_once(const ToolsBuildCtx *args)
{
    if (args->count == 0u)
    {
        return 1;
    }
    // the programs of the compiles, which last as long as this call
    PlatformProgram *const running = (PlatformProgram *)g_platform_guard->temporary_buf_alloc(
        (embed_word)args->count * (embed_word)sizeof(PlatformProgram), g_query_owner);
    if (running == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("tools-build.build-failed-no-memory"));
        return 0;
    }
    int whole = 1;
    unsigned int started = 0u;
    while (started < args->count)
    {
        if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &running[started],
                        .words = args->compiles[started].words, .folder = NULL, .output = QUERY_OUTPUT_PIPED))
        {
            command_line_message_put(&(MessageCfg){.id = "tessera-service.could-not-started",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"words"},
                                             .values = (const char *const[]){args->compiles[started].words[0]},
                                             .count = 1u});
            whole = 0;
            break;
        }
        started += 1u;
    }
    for (unsigned int at = 0u; at < started; at += 1u)
    {
        VerbaLinea output;
        const long long code = EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &running[at], .output = &output);
        if (whole && (code != 0LL))
        {
            const char *const slash = EMBED_CALL(
                text_byte.last, TextByteCfg, .text = args->compiles[at].source,
                .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->compiles[at].source, .cap = POOL_BYTES}),
                .byte = '/');
            EMBED_CALL(query_build_fail, ToolsBuildCtx,
                       .name = (slash != NULL) ? (slash + 1) : args->compiles[at].source,
                       .what = "tools-build.compile-failed", .output = &output, .err_msg = args->err_msg);
            whole = 0;
            continue;
        }
        g_platform_guard->buf_release(output.out, g_query_owner);
    }
    g_platform_guard->buf_release(running, g_query_owner);
    return whole;
}

// the compile of `source` into `object` with `compiler`, `flags`, the includes and, where `as_cxx`, `-x c++`, added
// to the compiles: its place
EMBED_INLINE void query_compile_add(const ToolsBuildCtx *args)
{
    const char *source = args->source;
    unsigned int word_text = 0u;
    args->compile->words[word_text++] = args->compiler;
    for (unsigned int flag = 0u; (args->flags[flag] != NULL) && (word_text < 8u); flag += 1u)
    {
        args->compile->words[word_text++] = args->flags[flag];
    }
    for (unsigned int setting = 0u; g_query_mmgr_settings[setting] != NULL; setting += 1u)
    {
        args->compile->words[word_text++] = g_query_mmgr_settings[setting];
    }
    for (unsigned int include = 0u; include < args->includes; include += 1u)
    {
        args->compile->words[word_text++] = s_includes[include];
    }
    if (args->as_cxx)
    {
        args->compile->words[word_text++] = "-x";
        args->compile->words[word_text++] = "c++";
    }
    args->compile->words[word_text++] = "-c";
    args->compile->words[word_text++] = source;
    args->compile->words[word_text++] = "-o";
    args->compile->words[word_text++] = args->object;
    EMBED_CALL(query_depends_words, ToolsBuildCtx, .compile = args->compile, .object = args->object,
               .depends_word = "-MMD", .word_at = word_text);
    args->compile->source = source;
}

// The compile of `source` into `object` by nvcc, added to the compiles at `compile`. It takes nvcc's host words, the
// words of `pass`, the architecture where the pass is the device pass, MMgr's settings and the includes. Then `phase`,
// `-c` or `-dc`, the source and the object, and the dependency words
EMBED_INLINE void query_device_compile_add(const ToolsBuildCtx *args)
{
    unsigned int word_text = 0u;
    args->compile->words[word_text++] = s_nvcc;
    for (unsigned int at = 0u; at < s_nvcc_host.count; at += 1u)
    {
        args->compile->words[word_text++] = s_nvcc_host.word_text[at];
    }
    for (unsigned int at = 0u; args->pass[at] != NULL; at += 1u)
    {
        args->compile->words[word_text++] = args->pass[at];
    }
    if (args->pass == s_device_pass)
    {
        args->compile->words[word_text++] = s_arch_word;
    }
    for (unsigned int setting = 0u; g_query_mmgr_settings[setting] != NULL; setting += 1u)
    {
        args->compile->words[word_text++] = g_query_mmgr_settings[setting];
    }
    // the includes leave room for the phase, the source, `-o`, the object, the dependency words and the NULL
    for (unsigned int include = 0u;
         (include < args->includes) && (word_text < (QUERY_COMPILE_WORDS - 5u - QUERY_DEPENDS_WORDS)); include += 1u)
    {
        args->compile->words[word_text++] = s_includes[include];
    }
    args->compile->words[word_text++] = args->phase;
    args->compile->words[word_text++] = args->source;
    args->compile->words[word_text++] = "-o";
    args->compile->words[word_text++] = args->object;
    EMBED_CALL(query_depends_words, ToolsBuildCtx, .compile = args->compile, .object = args->object,
               .depends_word = "-MD", .word_at = word_text);
    args->compile->source = args->source;
}

// The architecture of the part, as nvidia-smi gives its compute capability, put in s_arch as two digits and in
// s_arch_word as `-arch=sm_<arch>`. It is QUERY_DEVICE_ARCH_DEFAULT where nvidia-smi is not there or gives none, as
// exact_types_split_arches reads it
EMBED_INLINE void query_device_arch(const ToolsBuildCtx *args)
{
    VerbaLinea arch = mmgr_line_over(s_arch, sizeof(s_arch));
    char smi[QUERY_PATH_MAX_LEN];
    char unused[256];
    VerbaLinea no_reason = {unused, sizeof(unused), 0ULL};
    PlatformProgram asked;
    const char *const words[4] = {smi, "--query-gpu=compute_cap", "--format=csv,noheader", NULL};
    int known =
        EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                   .role = QUERY_ROLE_NVIDIA_SMI, .path = smi, .capacity = sizeof(smi), .err_msg = &no_reason) &&
        EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &asked, .words = words,
                   .folder = NULL, .output = QUERY_OUTPUT_PIPED);
    if (known)
    {
        // the first line of the answer, as `8.6`: the major before the dot and the minor after it
        VerbaLinea output;
        const long long code = EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &asked, .output = &output);
        const char *const dot = ((code == 0LL) && mmgr_line_ok(&output))
                                    ? cellul.chr(&(CatenaFinitaCfg){.src = output.out, .cap = output.at, .byte = '.'})
                                    : NULL;
        known = (dot != NULL) && (dot != output.out) && (dot[1] != '\0');
        if (known)
        {
            // Explicit cast takes the length of the major, a few digits before the dot
            mmgr_line_put_max(&arch, output.out, (size_t)(dot - output.out));
            mmgr_line_ch(&arch, dot[1]);
        }
        g_platform_guard->buf_release(output.out, g_query_owner);
    }
    if (!known)
    {
        mmgr_line_put(&arch, QUERY_DEVICE_ARCH_DEFAULT);
    }
    (void)mmgr_line_finish(&arch);
    VerbaLinea arch_word = mmgr_line_over(s_arch_word, sizeof(s_arch_word));
    mmgr_line_put(&arch_word, "-arch=sm_");
    mmgr_line_put(&arch_word, s_arch);
    (void)mmgr_line_finish(&arch_word);
}

// The cubin of the device link beside `binary`, into `cubin`, sized for QUERY_PATH_MAX_LEN:
// <stem>.sm_<arch>.cubin, the stem the path past the extension of the file name, as exact_types_split_link names it
EMBED_INLINE void query_device_cubin(const ToolsBuildCtx *args)
{
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = args->binary, .cap = QUERY_PATH_MAX_LEN});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = args->binary, .cap = length, .byte = '/'});
    const char *const back = cellul.chr_last(&(CatenaFinitaCfg){.src = args->binary, .cap = length, .byte = '\\'});
    const char *const folder = (back > slash) ? back : slash;
    const char *const dot = cellul.chr_last(&(CatenaFinitaCfg){.src = args->binary, .cap = length, .byte = '.'});
    // Explicit cast takes the place of the extension, past the folder, as the end of the stem
    const size_t stem = ((dot != NULL) && ((folder == NULL) || (dot > folder))) ? (size_t)(dot - args->binary) : length;
    VerbaLinea line = mmgr_line_over(args->cubin, QUERY_PATH_MAX_LEN);
    mmgr_line_put_max(&line, args->binary, stem);
    mmgr_line_put(&line, ".sm_");
    mmgr_line_put(&line, s_arch);
    mmgr_line_put(&line, ".cubin");
    (void)mmgr_line_finish(&line);
}

// The .cu files of `tool` listed under `root` into s_device_sources, and MMgr's line, then the cellblock, into
// s_device_line. The call takes each list afresh. 1, or 0 where the cells refuse a list
EMBED_INLINE int query_device_listed(const ToolsBuildCtx *args)
{
    QueryPaths *const lists[2] = {&s_device_sources, &s_device_line};
    const char *const *const patterns[2][2] = {{args->tool->device, NULL},
                                               {g_query_mmgr_line, g_query_device_cellblock}};
    for (unsigned int list = 0u; list < 2u; list += 1u)
    {
        g_platform_guard->buf_release(lists[list]->path, g_query_owner);
        *lists[list] = (QueryPaths){NULL, 0u, 0u};
        if (!EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = lists[list],
                        .count = QUERY_SOURCES_MAX))
        {
            return 0;
        }
        // each walk adds to the list, and gives the count of the whole list
        for (unsigned int part = 0u; (part < 2u) && (patterns[list][part] != NULL); part += 1u)
        {
            lists[list]->count = EMBED_CALL(query_tools_root_internal.sources, QueryToolsRootCtx, .root = args->root,
                                            .patterns = patterns[list][part], .found = lists[list]);
        }
    }
    return 1;
}

// the device lists and objects given back
EMBED_INLINE void query_device_released(void)
{
    QueryPaths *const lists[3] = {&s_device_sources, &s_device_line, &s_device_objects};
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        g_platform_guard->buf_release(lists[list]->path, g_query_owner);
        *lists[list] = (QueryPaths){NULL, 0u, 0u};
    }
}

// 1 where the device build of `tool` is stale against `binary`. The cubin beside it is not there, or a .cu file of
// the tool is newer than the cubin. It is 0 where the tool names no .cu file
EMBED_INLINE int query_device_stale(const ToolsBuildCtx *args)
{
    if (args->tool->device == NULL)
    {
        return 0;
    }
    char cubin[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_device_arch, ToolsBuildCtx, .programs = args->programs);
    EMBED_CALL(query_device_cubin, ToolsBuildCtx, .binary = args->binary, .cubin = cubin);
    unsigned long long built = 0ULL;
    int stale = !EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = cubin, .seconds = &built);
    stale = stale || !EMBED_CALL(query_device_listed, ToolsBuildCtx, .root = args->root, .tool = args->tool);
    for (unsigned int at = 0u; !stale && (at < s_device_sources.count); at += 1u)
    {
        unsigned long long seconds = 0ULL;
        stale = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = s_device_sources.path[at],
                           .seconds = &seconds) &&
                (seconds > built);
    }
    query_device_released();
    return stale;
}

// The device build of `tool` after the host compiles of its C sources, as exact_types_device_program builds it. The
// host pass of nvcc compiles each .cu file of the tool into an object, first in s_device_objects, for the link. The
// device pass compiles each .cu file and each source of MMgr's line and the cellblock for the architecture of the part.
// Then the device link of the device objects writes the cubin beside `binary`. 1, or 0 with why
//
// Each object compiles where `every`, or where query_object_fresh finds it stale. The device link runs where `every`,
// or where query_link_needed finds the cubin older than a device object
EMBED_INLINE int query_device_built(const ToolsBuildCtx *args)
{
    const unsigned int sources = s_device_sources.count;
    const unsigned int line = s_device_line.count;
    const unsigned int objects = sources + sources + line;
    if (!EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                    .role = QUERY_ROLE_NVCC, .path = s_nvcc, .capacity = sizeof(s_nvcc), .err_msg = args->err_msg))
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = &s_nvcc_host, .val = 0, .bytes = sizeof(s_nvcc_host)});
    EMBED_CALL(query_nvcc_host, QueryNvccCtx, .words = &s_nvcc_host, .programs = args->programs);
    EMBED_CALL(query_device_arch, ToolsBuildCtx, .programs = args->programs);
    if (!EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &s_device_objects, .count = objects))
    {
        return 0;
    }
    // The compiles on the temporary tier, which the call gives back before it returns. The device link's words come
    // after them: nvcc, its host words, five of the link, the architecture, the cubin, each device object, and NULL
    const unsigned long long compile_bytes = (objects + 1ULL) * sizeof(QueryCompile);
    const unsigned long long link_words = s_nvcc_host.count + sources + line + 10ULL;
    char *const cell =
        g_platform_guard->temporary_buf_alloc(compile_bytes + (link_words * sizeof(const char *)), g_query_owner);
    if (cell == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("tools-build.build-failed-no-memory"));
        return 0;
    }
    QueryCompile *const compile_list = (QueryCompile *)(void *)cell;
    const char **const link = (const char **)(void *)(cell + compile_bytes);
    unsigned int compiles = 0u;
    // the host pass of the .cu files, then the device pass of the .cu files and of the line
    const QueryPaths *const lists[3] = {&s_device_sources, &s_device_sources, &s_device_line};
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        for (unsigned int at = 0u; at < lists[list]->count; at += 1u)
        {
            const char *const source = lists[list]->path[at];
            char *const object = s_device_objects.path[s_device_objects.count];
            EMBED_CALL(query_tools_root_objects_internal.object_get, QueryToolsRootObjectsCtx, .root = args->root,
                       .objects = args->objects, .source_text = source, .object_capacity = object);
            if (list != 0u)
            {
                // the device object of the source: its host object's name, its `.o` taken for the architecture's
                const size_t length = cellul.len(&(CatenaFinitaCfg){.src = object, .cap = QUERY_PATH_MAX_LEN});
                VerbaLinea device = mmgr_line_over(object + length - 2u, QUERY_PATH_MAX_LEN - (length - 2u));
                mmgr_line_put(&device, ".sm_");
                mmgr_line_put(&device, s_arch);
                mmgr_line_put(&device, ".lto.o");
                (void)mmgr_line_finish(&device);
            }
            s_device_objects.count += 1u;
            if (args->every || !EMBED_CALL(query_object_fresh, ToolsBuildCtx, .source = source, .object = object))
            {
                EMBED_CALL(query_device_compile_add, ToolsBuildCtx, .compile = &compile_list[compiles],
                           .pass = (list == 0u) ? s_device_host_pass : s_device_pass,
                           .phase = (list == 0u) ? "-c" : "-dc", .includes = args->includes, .source = source,
                           .object = object);
                compiles += 1u;
            }
        }
    }
    if (!EMBED_CALL(query_compiled_at_once, ToolsBuildCtx, .compiles = compile_list, .count = compiles,
                    .err_msg = args->err_msg))
    {
        g_platform_guard->buf_release(cell, g_query_owner);
        return 0;
    }
    static char s_cubin[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_device_cubin, ToolsBuildCtx, .binary = args->binary, .cubin = s_cubin);
    // the device link only where the cubin is not there or a device object is newer than it
    if (!args->every && !EMBED_CALL(query_link_needed, ToolsBuildCtx, .binary = s_cubin, .paths = &s_device_objects,
                                    .first = sources, .count = s_device_objects.count))
    {
        g_platform_guard->buf_release(cell, g_query_owner);
        return 1;
    }
    unsigned int word_text = 0u;
    link[word_text++] = s_nvcc;
    for (unsigned int at = 0u; at < s_nvcc_host.count; at += 1u)
    {
        link[word_text++] = s_nvcc_host.word_text[at];
    }
    link[word_text++] = "-dlink";
    link[word_text++] = "-dlto";
    link[word_text++] = "-cubin";
    link[word_text++] = s_arch_word;
    link[word_text++] = "-o";
    link[word_text++] = s_cubin;
    for (unsigned int at = sources; at < s_device_objects.count; at += 1u)
    {
        link[word_text++] = s_device_objects.path[at];
    }
    link[word_text] = NULL;
    PlatformProgram linked;
    int built = EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &linked, .words = link,
                           .folder = NULL, .output = QUERY_OUTPUT_PIPED);
    if (!built)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.could-not-started",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"link"},
                                         .values = (const char *const[]){link[0]},
                                         .count = 1u});
    }
    VerbaLinea output;
    if (built && (EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &linked, .output = &output) != 0LL))
    {
        EMBED_CALL(query_build_fail, ToolsBuildCtx, .name = s_cubin, .what = "tools-build.link-failed",
                   .output = &output, .err_msg = args->err_msg);
        built = 0;
    }
    else if (built)
    {
        g_platform_guard->buf_release(output.out, g_query_owner);
    }
    g_platform_guard->buf_release(cell, g_query_owner);
    return built;
}

// the stale tool `tool`, compiled and linked into `binary` as query_tool_built_into builds it. Its C compiler is
// `c_compiler`. Where a source needs a C++ compiler, the call finds it into `cxx_compiler`, sized for
// QUERY_PATH_MAX_LEN. 1, or 0 with why
EMBED_INLINE int query_tool_compile(const ToolsBuildCtx *args);

int query_tool_built_into(const QueryNameCapacityCtx *args)
{
    const QueryTool *const tool = EMBED_CALL(query_tools_internal.tool_by_name, QueryToolsCtx, .name = args->name);
    if (tool == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.no-tool",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){args->name},
                                         .count = 1u});
        return 0;
    }
    char base[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_name_capacity_internal.binary_name, QueryNameCapacityCtx, .name = args->name, .binary = base,
               .capacity = sizeof(base));
    VerbaLinea binary_line = {args->binary, args->capacity, 0ULL};
    mmgr_line_put(&binary_line, args->out_text);
    mmgr_line_ch(&binary_line, '/');
    mmgr_line_put(&binary_line, base);
    if (mmgr_line_finish(&binary_line) == 0ULL)
    {
        return args->binary[0] != '\0';
    }
    const int timed_stale = EMBED_CALL(query_tools_root_tool_internal.stale, QueryToolsRootToolCtx, .root = args->root,
                                       .tool = tool, .binary = args->binary) ||
                            EMBED_CALL(query_device_stale, ToolsBuildCtx, .root = args->root, .tool = tool,
                                       .programs = args->programs, .binary = args->binary);
    // the compilers of now, each empty where the machine has none: a tool that is current needs no compiler
    static char s_c[QUERY_PATH_MAX_LEN];
    static char s_cxx[QUERY_PATH_MAX_LEN];
    char unused[256];
    VerbaLinea no_reason = {unused, sizeof(unused), 0ULL};
    s_c[0] = '\0';
    s_cxx[0] = '\0';
    const int has_c =
        EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                   .role = QUERY_ROLE_C, .path = s_c, .capacity = sizeof(s_c), .err_msg = &no_reason);
    if (!EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                    .role = QUERY_ROLE_CXX, .path = s_cxx, .capacity = sizeof(s_cxx), .err_msg = &no_reason))
    {
        s_cxx[0] = '\0';
    }
    // the stamp of now: the compilers, then every word that the compiles and the link of the tool take
    VerbaLinea stamp = {s_stamp_now, sizeof(s_stamp_now), 0ULL};
    mmgr_line_put(&stamp, has_c ? s_c : "");
    mmgr_line_ch(&stamp, '\n');
    mmgr_line_put(&stamp, s_cxx);
    mmgr_line_ch(&stamp, '\n');
    const char *const *const lists[9] = {tool->c_flags,         tool->cxx_flags, g_query_mmgr_settings,
                                         g_query_mmgr_includes, tool->includes,  tool->link,
                                         g_query_mmgr_link,     tool->device,    NULL};
    for (unsigned int list = 0u; lists[list] != NULL; list += 1u)
    {
        EMBED_CALL(query_stamp_words, ToolsBuildCtx, .words = lists[list], .line = &stamp);
        mmgr_line_ch(&stamp, '\n');
    }
    const unsigned long long stamp_bytes = mmgr_line_finish(&stamp);
    // the stamp that the folder of the objects holds, and whether the words of now differ from it
    char stamp_path[QUERY_PATH_MAX_LEN];
    VerbaLinea stamp_path_line = {stamp_path, sizeof(stamp_path), 0ULL};
    mmgr_line_put(&stamp_path_line, args->out_text);
    mmgr_line_put(&stamp_path_line, "/objects/");
    mmgr_line_put(&stamp_path_line, args->name);
    mmgr_line_put(&stamp_path_line, QUERY_STAMP_NAME);
    // the build keeps no stamp whose words or path do not fit, and every build then compiles every object
    const int stamp_known = (stamp_bytes != 0ULL) && (mmgr_line_finish(&stamp_path_line) != 0ULL);
    unsigned long long held = 0ULL;
    const int stamped = stamp_known && platform_file_read(stamp_path, s_stamp_held, sizeof(s_stamp_held), &held) &&
                        (held == stamp_bytes) &&
                        (memor.cmp(&(MemoriaCfg){.src = s_stamp_held, .other = s_stamp_now, .bytes = held}) == 0);
    if (!timed_stale && stamped)
    {
        return args->binary[0] != '\0';
    }
    if (!has_c)
    {
        // the reason that the machine has no C compiler, said through the caller's own line
        (void)EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                         .context = args->programs->context, .role = QUERY_ROLE_C, .path = s_c, .capacity = sizeof(s_c),
                         .err_msg = args->err_msg);
        return 0;
    }
    const int built =
        EMBED_CALL(query_tool_compile, ToolsBuildCtx, .root = args->root, .programs = args->programs,
                   .name = args->name, .tool = tool, .out = args->out_text, .binary = args->binary, .c_compiler = s_c,
                   .cxx_compiler = s_cxx, .every = !stamped, .stamp = stamp_known ? stamp_path : NULL,
                   .stamp_bytes = stamp_bytes, .err_msg = args->err_msg);
    g_platform_guard->buf_release(g_query_c_sources.path, g_query_owner);
    g_query_c_sources = (QueryPaths){NULL, 0u, 0u};
    g_platform_guard->buf_release(g_query_cxx_sources.path, g_query_owner);
    g_query_cxx_sources = (QueryPaths){NULL, 0u, 0u};
    g_platform_guard->buf_release(g_query_tool_sources.path, g_query_owner);
    g_query_tool_sources = (QueryPaths){NULL, 0u, 0u};
    g_platform_guard->buf_release(g_query_objects.path, g_query_owner);
    g_query_objects = (QueryPaths){NULL, 0u, 0u};
    return built;
}

EMBED_INLINE int query_tool_compile(const ToolsBuildCtx *args)
{
    const char *root = args->root;
    const char *name = args->name;
    const QueryTool *tool = args->tool;
    unsigned int c = 0u;
    unsigned int cxx = 0u;
    unsigned int tools = 0u;
    EMBED_CALL(query_tools_root_tool_c_internal.every_source, QueryToolsRootToolCCtx, .root = root, .tool = tool,
               .c = &c, .cxx = &cxx, .tools = &tools);
    const int with_cxx = (cxx != 0u) || (tools != 0u);
    if (with_cxx && !EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                                .context = args->programs->context, .role = QUERY_ROLE_CXX, .path = args->cxx_compiler,
                                .capacity = QUERY_PATH_MAX_LEN, .err_msg = args->err_msg))
    {
        return 0;
    }
    char objects[QUERY_PATH_MAX_LEN];
    VerbaLinea objects_line = {objects, sizeof(objects), 0ULL};
    mmgr_line_put(&objects_line, args->out);
    mmgr_line_put(&objects_line, "/objects/");
    mmgr_line_put(&objects_line, name);
    if ((mmgr_line_finish(&objects_line) == 0ULL) ||
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = objects))
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.could-not-made",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"objects"},
                                         .values = (const char *const[]){objects},
                                         .count = 1u});
        return 0;
    }
    // MMgr's include folders first, then the tool's own
    unsigned int includes = 0u;
    const char *const *const folders[2] = {g_query_mmgr_includes, tool->includes};
    for (unsigned int list = 0u; list < 2u; list += 1u)
    {
        unsigned int at = 0u;
        while ((folders[list][at] != NULL) && (includes < QUERY_INCLUDES_MAX))
        {
            VerbaLinea line = {s_includes[includes], sizeof(s_includes[includes]), 0ULL};
            mmgr_line_put(&line, "-I");
            mmgr_line_put(&line, root);
            mmgr_line_ch(&line, '/');
            mmgr_line_put(&line, folders[list][at]);
            includes += (mmgr_line_finish(&line) != 0ULL) ? 1u : 0u;
            at += 1u;
        }
    }
    char (*const lists[3])[QUERY_PATH_MAX_LEN] = {g_query_c_sources.path, g_query_cxx_sources.path,
                                                  g_query_tool_sources.path};
    const unsigned int counts[3] = {c, cxx, tools};
    // the call takes the objects' capacity for every source before it names one, as each compile reserves its object's
    // place
    if (!EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &g_query_objects,
                    .count = c + cxx + tools))
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.objects-could-not-given",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){name},
                                         .count = 1u});
        return 0;
    }
    // a compile for each source, and the link's words: the compiler, its output, each object, the tool's own words, and
    // the NULL after them. They are in one cell of their count
    unsigned int tool_link_words = 0u;
    while (tool->link[tool_link_words] != NULL)
    {
        tool_link_words += 1u;
    }
    unsigned int link_words = tool_link_words;
    unsigned int shared_link_words = 0u;
    while (g_query_mmgr_link[shared_link_words] != NULL)
    {
        shared_link_words += 1u;
    }
    link_words += shared_link_words;
    // the .cu files of a device build, whose host objects the link takes too
    if ((tool->device != NULL) && !EMBED_CALL(query_device_listed, ToolsBuildCtx, .root = root, .tool = tool))
    {
        query_device_released();
        command_line_message_put(&(MessageCfg){.id = "tools-build.objects-could-not-given",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){name},
                                         .count = 1u});
        return 0;
    }
    link_words += s_device_sources.count;
    const unsigned long long compile_bytes = (c + cxx + tools + 1ULL) * sizeof(QueryCompile);
    char *const cell = g_platform_guard->temporary_buf_alloc(
        compile_bytes + ((c + cxx + tools + link_words + 4ULL) * sizeof(const char *)), g_query_owner);
    if (cell == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.compiles-could-not-given",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){name},
                                         .count = 1u});
        return 0;
    }
    // the compiles on the cell's boundary, the link's words after them
    QueryCompile *const compile_list = (QueryCompile *)(void *)cell;
    const char **const link = (const char **)(void *)(cell + compile_bytes);
    unsigned int compiles = 0u;
    unsigned int objected = 0u;
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        for (unsigned int at = 0u; at < counts[list]; at += 1u)
        {
            const char *const source = lists[list][at];
            char *const object = g_query_objects.path[objected];
            EMBED_CALL(query_tools_root_objects_internal.object_get, QueryToolsRootObjectsCtx, .root = root,
                       .objects = objects, .source_text = source, .object_capacity = object);
            g_query_objects.count += 1u;
            if (args->every || !EMBED_CALL(query_object_fresh, ToolsBuildCtx, .source = source, .object = object))
            {
                EMBED_CALL(query_compile_add, ToolsBuildCtx, .compile = &compile_list[compiles],
                           .compiler = (list == 0u) ? args->c_compiler : args->cxx_compiler,
                           .flags = (list == 0u) ? tool->c_flags : tool->cxx_flags, .includes = includes,
                           .as_cxx = list == 1u, .source = source, .object = object);
                compiles += 1u;
            }
            objected += 1u;
        }
    }
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH",
               .value = args->programs->run_path(args->programs->context));
    if (!EMBED_CALL(query_compiled_at_once, ToolsBuildCtx, .compiles = compile_list, .count = compiles,
                    .err_msg = args->err_msg) ||
        ((tool->device != NULL) &&
         !EMBED_CALL(query_device_built, ToolsBuildCtx, .root = root, .programs = args->programs, .tool = tool,
                     .binary = args->binary, .objects = objects, .includes = includes, .every = args->every,
                     .err_msg = args->err_msg)))
    {
        query_device_released();
        g_platform_guard->buf_release(cell, g_query_owner);
        return 0;
    }
    // the link only where the binary is not there, or an object of the tool or a host object of its .cu files is newer
    if (!args->every &&
        !EMBED_CALL(query_link_needed, ToolsBuildCtx, .binary = args->binary, .paths = &g_query_objects, .first = 0u,
                    .count = objected) &&
        !EMBED_CALL(query_link_needed, ToolsBuildCtx, .binary = args->binary, .paths = &s_device_objects, .first = 0u,
                    .count = s_device_sources.count))
    {
        query_device_released();
        g_platform_guard->buf_release(cell, g_query_owner);
        return 1;
    }
    unsigned int word_text = 0u;
    link[word_text++] = with_cxx ? args->cxx_compiler : args->c_compiler;
    link[word_text++] = "-o";
    link[word_text++] = args->binary;
    for (unsigned int at = 0u; at < objected; at += 1u)
    {
        link[word_text++] = g_query_objects.path[at];
    }
    // the host objects of the device build's .cu files, first in its objects
    for (unsigned int at = 0u; at < s_device_sources.count; at += 1u)
    {
        link[word_text++] = s_device_objects.path[at];
    }
    // the tool's own words alone. The count of the link holds the device objects too
    for (unsigned int at = 0u; at < tool_link_words; at += 1u)
    {
        link[word_text++] = tool->link[at];
    }
    for (unsigned int at = 0u; at < shared_link_words; at += 1u)
    {
        link[word_text++] = g_query_mmgr_link[at];
    }
    link[word_text] = NULL;
    PlatformProgram linked;
    int built = EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &linked, .words = link,
                           .folder = NULL, .output = QUERY_OUTPUT_PIPED);
    if (!built)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.could-not-started",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"link"},
                                         .values = (const char *const[]){link[0]},
                                         .count = 1u});
    }
    VerbaLinea output;
    if (built && (EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &linked, .output = &output) != 0LL))
    {
        EMBED_CALL(query_build_fail, ToolsBuildCtx, .name = name, .what = "tools-build.link-failed", .output = &output,
                   .err_msg = args->err_msg);
        built = 0;
    }
    else if (built)
    {
        g_platform_guard->buf_release(output.out, g_query_owner);
        // the stamp of this build, written once its link took: a build that stops before writes none
        if (args->stamp != NULL)
        {
            (void)platform_file_written(args->stamp, s_stamp_now, args->stamp_bytes);
        }
    }
    query_device_released();
    g_platform_guard->buf_release(cell, g_query_owner);
    return built;
}
