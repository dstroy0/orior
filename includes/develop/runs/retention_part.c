// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// retention_part.c: whether the part is free, the crystal's program built against the engine, and a folder's runs
// retained as their crystals
#include "../../base/callback_cfg/callback_cfg.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "retention_internal.h"

#include "../../text/messages/messages.h"
#include "../../text/text.h"

typedef struct
{
    const char *const *words;
    char *output;
    embed_word capacity;
    const char *folder;
} RetentionPartCtx;

// the output of `words` run, piped back, into `output`, sized for `capacity`, ended by a zero: 1 where it ran and ended
// 0
EMBED_INLINE int query_output_get(const RetentionPartCtx *args)
{
    const char *const *words = args->words;
    char *output = args->output;
    embed_word capacity = args->capacity;
    PlatformProgram process;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &process, .words = words,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED))
    {
        return 0;
    }
    unsigned long long length = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx, .process = &process,
                       .piece = output + length, .capacity_u64 = capacity - 1u - length);
        if (got == 0ULL)
        {
            break;
        }
        length += got;
    }
    output[length] = '\0';
    return EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &process) == 0LL;
}

// 1 where a line of `apps`, nvidia-smi's processes on the part, names a program under `root`, whichever separators and
// case the host writes the path with
int query_on_the_part(const QueryRetentionRootCtx *args)
{
    char top[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {top, EMBED_SIZEOF(top), 0ULL};
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = args->root, .from = '\\',
                     .to = '/');
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = top, .size = line.at);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return 0;
    }
    // the lines as the call writes the root, in a cell of their size. Where the pool refuses the cell, the answer is
    // that a program is there. Thus no run passes for one that the part let go
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->apps, .cap = POOL_BYTES});
    char *const plain = g_platform_guard->temporary_buf_alloc(size + 1u, g_query_owner);
    if (plain == EMBED_NULL)
    {
        return 1;
    }
    memor.cpy(&(MemoriaCfg){.dst = plain, .src = args->apps, .bytes = size + 1u});
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = plain, .size = size, .from = '\\', .to = '/');
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = plain, .size = size);
    const int there =
        cellul.find(&(CatenaFinitaCfg){.src = plain, .cap = size + 1u, .other = top, .other_cap = EMBED_SIZEOF(top)}) !=
        EMBED_NULL;
    g_platform_guard->buf_release(plain, g_query_owner);
    return there;
}

long long query_part_used_max(const QueryRetentionInputCtx *args)
{
    if (args->supplied == EMBED_NULL)
    {
        return 10LL;
    }
    char *end = EMBED_NULL;
    const long long read =
        (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = args->supplied, .end = (const char **)(&end));
    return ((end != args->supplied) && (*end == '\0')) ? read : 10LL;
}

int query_part_free(const QueryRetentionContextErrMsgCtx *args)
{
    static char s_smi[QUERY_PATH_MAX_LEN];
    char ignored_text[QUERY_LINE_MAX_LEN];
    VerbaLinea ignored = {ignored_text, EMBED_SIZEOF(ignored_text), 0ULL};
    if (!EMBED_CALL(args->context->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                    .context = args->context->programs->context, .role = QUERY_ROLE_NVIDIA_SMI, .path = s_smi,
                    .capacity = EMBED_SIZEOF(s_smi), .err_msg = &ignored))
    {
        mmgr_line_put(args->err_msg, command_line_message("retention-part.no-nvidia-smi-part"));
        return 0;
    }
    static char s_output[65536];
    const char *const apps[4] = {s_smi, "--query-compute-apps=process_name", "--format=csv,noheader", EMBED_NULL};
    if (!EMBED_CALL(query_output_get, RetentionPartCtx, .words = apps, .output = s_output,
                    .capacity = EMBED_SIZEOF(s_output)))
    {
        mmgr_line_put(args->err_msg, command_line_message("retention-part.nvidia-smi-did-not"));
        return 0;
    }
    if (EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx, .apps = s_output,
                   .root = args->context->root))
    {
        mmgr_line_put(args->err_msg, command_line_message("retention-part.process-tree-part"));
        return 0;
    }
    // the part's allowed use in percent, as QRY_PART_USED gives it, 10 where the environment does not set it or it is
    // no number. A negative bound bounds the part used whatever it reads
    char supplied[32];
    const long long max = EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx,
                                     .supplied = EMBED_CALL(query_name_value_internal.environment_read,
                                                            QueryNameValueCtx, .name = "QRY_PART_USED",
                                                            .value_out = supplied, .capacity = EMBED_SIZEOF(supplied))
                                                     ? supplied
                                                     : EMBED_NULL);
    const char *const used[4] = {s_smi, "--query-gpu=utilization.gpu", "--format=csv,noheader,nounits", EMBED_NULL};
    for (unsigned int read_state = 0u; read_state < 5u; read_state += 1u)
    {
        char *end = EMBED_NULL;
        const long long percent =
            EMBED_CALL(query_output_get, RetentionPartCtx, .words = used, .output = s_output,
                       .capacity = EMBED_SIZEOF(s_output))
                ? (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = s_output, .end = (const char **)(&end))
                : -1LL;
        if ((end == EMBED_NULL) || (end == s_output))
        {
            mmgr_line_put(args->err_msg, command_line_message("retention-part.part-s-use-not"));
            return 0;
        }
        if (percent > max)
        {
            command_line_message_put(&(MessageCfg){
                .id = "retention-part.part-used-percent",
                .out = args->err_msg,
                .number_names = (const char *const[]){"percent"},
                .numbers = (const unsigned long long[]){(unsigned long long)((unsigned long long)percent)},
                .number_count = 1u});
            return 0;
        }
        if (read_state < 4u)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1000u);
        }
    }
    return 1;
}

// what the walk for the size of every file under a folder records
typedef struct
{
    const char *folder;
    unsigned long long total;
} QuerySizeWalk;

EMBED_INLINE unsigned long long query_size_under(const RetentionPartCtx *args);

static void query_size_walk(const EachNameIsFolderCfg *args)
{
    QuerySizeWalk *const walk = (QuerySizeWalk *)args->context;
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, walk->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return;
    }
    if (args->is_folder)
    {
        walk->total += EMBED_CALL(query_size_under, RetentionPartCtx, .folder = path);
        return;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    if (bytes != EMBED_NULL)
    {
        platform_file_unmapped(bytes, size);
        walk->total += size;
    }
}

// the size of every file under `folder`
EMBED_INLINE unsigned long long query_size_under(const RetentionPartCtx *args)
{
    QuerySizeWalk walk = {args->folder, 0ULL};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = query_size_walk, .context_bytess = &walk);
    return walk.total;
}

void query_crystals(const QueryRetentionContextOwnCtx *args)
{
    QueryContext *context = args->context;
    const char *folder = args->folder;
    QueryRuns list_entries;
    (void)EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = folder,
                     .runs = &list_entries);
    char (*const paths)[QUERY_PATH_MAX_LEN] = list_entries.path;
    const unsigned int runs = list_entries.count;
    int newest = 1;
    for (unsigned int at = 0u; at < runs; at += 1u)
    {
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = paths[at], .cap = POOL_BYTES});
        if ((length < 4u) ||
            (!cellul.eq(&(CatenaFinitaCfg){.src = paths[at] + length - 4u, .other = ".qry", .cap = POOL_BYTES})))
        {
            continue;
        }
        if (newest)
        {
            newest = 0;
            continue;
        }
        QueryWriter writer = *args->own;
        writer.member = 0;
        memor.cpy(&(MemoriaCfg){.dst = writer.qry,
                                .src = paths[at],
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = paths[at], .cap = POOL_BYTES}) + 1u});
        if (EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &writer))
        {
            continue;
        }
        const char *const name =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = paths[at],
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = paths[at], .cap = POOL_BYTES}), .byte = '/')
                ? (EMBED_CALL(text_byte.last, TextByteCfg, .text = paths[at],
                              .length_value = cellul.len(&(CatenaFinitaCfg){.src = paths[at], .cap = POOL_BYTES}),
                              .byte = '/') +
                   1)
                : paths[at];
        char crystal_folder[QUERY_PATH_MAX_LEN];
        memor.cpy(&(MemoriaCfg){.dst = crystal_folder, .src = paths[at], .bytes = length - 4u});
        crystal_folder[length - 4u] = '\0';
        const unsigned long long began = query_now();
        static char s_output[4096];
        const char *const words[5] = {args->crystal, "write", paths[at], crystal_folder, EMBED_NULL};
        const int written = EMBED_CALL(query_output_get, RetentionPartCtx, .words = words, .output = s_output,
                                       .capacity = EMBED_SIZEOF(s_output));
        char text[QUERY_PATH_MAX_LEN + 4096u];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        unsigned long long size = 0ULL;
        const unsigned char *const mapped = platform_file_mapped(paths[at], &size);
        if (mapped != EMBED_NULL)
        {
            platform_file_unmapped(mapped, size);
        }
        if (written && (EMBED_CALL(query_size_under, RetentionPartCtx, .folder = crystal_folder) >= size))
        {
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, name);
            mmgr_line_put(&line, " is stored as its .qry: its crystal is no smaller");
            EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = crystal_folder);
        }
        else if (written)
        {
            EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = paths[at]);
            // the crystal's own line, its end trimmed, and the seconds it took
            embed_word len = cellul.len(&(CatenaFinitaCfg){.src = s_output, .cap = POOL_BYTES});
            len = (embed_word)EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = s_output,
                                         .at = len, .set = "\n\r");
            mmgr_line_put_max(&line, s_output, len);
            mmgr_line_put(&line, ", in ");
            mmgr_line_decimal(&line, (query_now() - began) * 1000ULL, 0u);
            mmgr_line_put(&line, " ms");
        }
        else
        {
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, name);
            mmgr_line_put(&line, " is stored as its .qry: its crystal did not check");
            EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = crystal_folder);
        }
        if (mmgr_line_finish(&line) != 0ULL)
        {
            EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = text);
        }
    }
    g_platform_guard->buf_release(list_entries.number, g_query_owner);
    g_platform_guard->buf_release(list_entries.path, g_query_owner);
    list_entries = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
}

int query_crystal_build(const QueryRetentionContextCtx *args)
{
    QueryContext *context = args->context;
    char *binary = args->binary;
    static char s_nvcc[QUERY_PATH_MAX_LEN];
    char ignored_text[QUERY_LINE_MAX_LEN];
    VerbaLinea ignored = {ignored_text, EMBED_SIZEOF(ignored_text), 0ULL};
    if (!EMBED_CALL(context->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                    .context = context->programs->context, .role = QUERY_ROLE_NVCC, .path = s_nvcc,
                    .capacity = EMBED_SIZEOF(s_nvcc), .err_msg = &ignored))
    {
        return 0;
    }
    char engine[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = "build/qry_crystal/engine", .path_out = engine);
    char base[64];
    EMBED_CALL(query_name_capacity_internal.binary_name, QueryNameCapacityCtx, .name = "qry_crystal", .binary = base,
               .capacity = EMBED_SIZEOF(base));
    VerbaLinea binary_line = {binary, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&binary_line, engine);
    mmgr_line_ch(&binary_line, '/');
    mmgr_line_put(&binary_line, base);
    mmgr_line_finish(&binary_line);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = engine))
    {
        return 0;
    }
    // the engine's changed sources compiled first through src/build_engine.sh, with BUILD_OUT naming its folder
    char script[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = "src/build_engine.sh", .path_out = script);
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "BUILD_OUT", .value = engine);
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH",
               .value = context->programs->run_path(context->programs->context));
    const char *const engine_build[3] = {"bash", script, EMBED_NULL};
    PlatformProgram built;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &built, .words = engine_build,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_NONE) ||
        (EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &built) != 0LL))
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  the crystal's engine did not build");
        return 0;
    }
    char source[QUERY_PATH_MAX_LEN];
    char header[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = "src/cu/transpiler/lstar/protocol/qry_crystal.c", .path_out = source);
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = "src/cu/engine/engine.h", .path_out = header);
    // The engine's objects, where the system links them in. The list's text stays in a cell of its size until the next
    // build looks at it, and the words name its lines
    static char *s_objects_text;
    static const char *s_objects[QUERY_WORDS_MAX];
    g_platform_guard->buf_release(s_objects_text, g_query_owner);
    s_objects_text = EMBED_NULL;
    const unsigned int objects =
        EMBED_CALL(query_engine_objects, QueryNvccCtx, .engine = engine, .objects = s_objects, .text = &s_objects_text);
    unsigned long long built_time = 0ULL;
    unsigned long long changed = 0ULL;
    int stale =
        !EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = binary, .seconds = &built_time);
    stale = stale ||
            (EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = source, .seconds = &changed) &&
             (changed > built_time));
    stale = stale ||
            (EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = header, .seconds = &changed) &&
             (changed > built_time));
    {
        unsigned int at = 0u;
        while (!stale && (at < objects))
        {
            stale = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = s_objects[at],
                               .seconds = &changed) &&
                    (changed > built_time);
            at += 1u;
        }
    }
    if (!stale)
    {
        return 1;
    }
    static QueryWords s_words;
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = s_nvcc);
    EMBED_CALL(query_nvcc_host, QueryNvccCtx, .words = &s_words, .programs = context->programs, .msvc = 1);
    char include[QUERY_PATH_MAX_LEN + 2u];
    char engine_folder[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context, .under = "src/cu/engine",
               .path_out = engine_folder);
    VerbaLinea include_line = {include, EMBED_SIZEOF(include), 0ULL};
    mmgr_line_put(&include_line, "-I");
    mmgr_line_put(&include_line, engine_folder);
    mmgr_line_finish(&include_line);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = include);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = "-o");
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = binary);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = source);
    EMBED_CALL(query_engine_link, QueryNvccCtx, .words = &s_words, .engine = engine, .objects = s_objects,
               .count = objects);
    PlatformProgram linked;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &linked,
                    .words = s_words.word_text, .folder = EMBED_NULL, .output = QUERY_OUTPUT_NONE) ||
        (EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &linked) != 0LL))
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  qry_crystal did not build; runs are stored as their .qry");
        return 0;
    }
    return 1;
}
