// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// stick.c: the stick: every function of the CUDA language in a kernel of its own (measuring_stick.py), compiled by nvcc
// and disassembled. It is the answer key against which the call checks what the engine builds for each function. The
// compiler nvcc runs only where the stick's text changed since the last compile of the container beside it.
//
// The engine's stick: the engine reads each kernel form by form through `cu.krs` and writes it in `sass.krs`. The call
// checks it against nvcc's listing on the host, and reads its encodings back through nvdisasm.
//
// The read: nvcc's listing read kernel by kernel, and against `sass.krs`, into `measuring_stick.md`
// (measuring_stick_read.c). Nothing goes to a device. The listing and each kernel's read go to the run's writer under
// their paths, the files that a run writes.
#include "../../../cli/src/command_line/callback_cfg.h"
#include "../../../cli/src/messages/messages.h"
#include "../../../cli/src/text/text.h"
#include "../query_loops.h"

// the stick's folder, the vendor's reading of it: the generator's text and manifest, nvcc's container and listing
#define QUERY_STICK "build/measuring_stick"

// the max codes of one folder the vendor reads at once
#define QUERY_CODES_MAX 4096u

typedef struct
{
    const char *folder;
    const char *name;
    char *path;
    const QueryContext *context_read;
    QueryRole role;
    VerbaLinea *err_msg;
    const QueryRun *run;
    const char *path_read;
    QueryContext *context;
    const QueryPaths *codes;
    const char *pattern;
    const char *prefix;
    const char *architecture;
    const char *const *words;
    unsigned int count;
} StickCtx;
// `folder`/`name` into `path`
EMBED_INLINE void query_in(const StickCtx *args)
{
    VerbaLinea line = {args->path, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    mmgr_line_finish(&line);
}

void query_stick_paths(const QueryLoopsContextCfg *args)
{
    const QueryContext *context = args->context_read;
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context, .under = QUERY_STICK,
               .path_out = args->paths->out);
    EMBED_CALL(query_in, StickCtx, .folder = args->paths->out, .name = "measuring_stick.cu", .path = args->paths->cu);
    EMBED_CALL(query_in, StickCtx, .folder = args->paths->out, .name = "measuring_stick.cu.new",
               .path = args->paths->cu_new);
    EMBED_CALL(query_in, StickCtx, .folder = args->paths->out, .name = "measuring_stick.tsv", .path = args->paths->tsv);
    EMBED_CALL(query_in, StickCtx, .folder = args->paths->out, .name = "measuring_stick_nvcc.cubin",
               .path = args->paths->cubin);
    EMBED_CALL(query_in, StickCtx, .folder = args->paths->out, .name = "measuring_stick_nvcc.sass",
               .path = args->paths->sass);
}

// 1 where the stick's text at `fresh` differs from the one at `cu` nvcc compiled, or no container is there
int query_stick_change(const QueryLoopsCuCfg *args)
{
    unsigned long long old_size = 0ULL;
    unsigned long long new_size = 0ULL;
    const unsigned char *const before = qry_member_file_mapped(args->cu, &old_size);
    const unsigned char *const after = qry_member_file_mapped(args->fresh, &new_size);
    const int same = (before != NULL) && (after != NULL) && (old_size == new_size) &&
                     ((old_size == 0ULL) ||
                      (memor.cmp(&(MemoriaCfg){.src = before, .other = after, .bytes = (size_t)old_size}) == 0));
    qry_member_file_unmapped(before, old_size);
    qry_member_file_unmapped(after, new_size);
    return !(same && EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->cubin));
}

// the program of `role` into `path`, sized for QUERY_PATH_MAX_LEN
EMBED_INLINE int query_program(const StickCtx *args)
{
    return EMBED_CALL(args->context_read->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                      .context = args->context_read->programs->context, .role = args->role, .path = args->path,
                      .capacity = QUERY_PATH_MAX_LEN, .err_msg = args->err_msg);
}

// the latest blob of `name` passed to the run's writer as the file at `path`
EMBED_INLINE int query_blob_file(const StickCtx *args)
{
    const char *name = args->name;
    const char *path = args->path_read;
    VerbaLinea *err_msg = args->err_msg;
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &args->run->writer,
                    .name = name, .bytes_u8s = &bytes, .size_pointer = &size))
    {
        cli_message_put(&(CliMessageCfg){.id = "stick.run-contains-no",
                                         .out = err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){name},
                                         .count = 1u});
        return 0;
    }
    return EMBED_CALL(query_path_bytes_size_internal.writer_file, QueryPathBytesSizeCtx, .writer = &args->run->writer,
                      .path = path, .bytes = bytes, .size = size, .err_msg = err_msg);
}

// The text's generator and nvcc's container and listing: the generator run, nvcc where the text changed, and the
// listing read by cuobjdump
EMBED_INLINE int query_vendor_read(const StickCtx *args)
{
    QueryContext *context = args->context;
    const QueryRun *run = args->run;
    VerbaLinea *err_msg = args->err_msg;
    static QueryStickPaths s_paths;
    EMBED_CALL(query_loops_context.stick_paths, QueryLoopsContextCfg, .context_read = context, .paths = &s_paths);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_paths.out))
    {
        cli_message_put(&(CliMessageCfg){.id = "pairs-judged.could-not-made",
                                         .out = err_msg,
                                         .names = (const char *const[]){"out"},
                                         .values = (const char *const[]){s_paths.out},
                                         .count = 1u});
        return 0;
    }
    static char s_python[QUERY_PATH_MAX_LEN];
    static char s_nvcc[QUERY_PATH_MAX_LEN];
    static char s_cuobjdump[QUERY_PATH_MAX_LEN];
    if (!EMBED_CALL(query_program, StickCtx, .context_read = context, .role = QUERY_ROLE_PYTHON, .path = s_python,
                    .err_msg = err_msg))
    {
        return 0;
    }
    char generator[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_NVIDIA "/measuring_stick.py", .path_out = generator);
    const char *const generate[5] = {s_python, generator, s_paths.cu_new, s_paths.tsv, NULL};
    long long code = -1LL;
    if (!EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                    .context = context, .run = run, .name = "measuring_stick", .words = generate, .code = &code,
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (code != 0LL)
    {
        mmgr_line_put(err_msg, cli_message("stick.stick-not-written"));
        return 0;
    }
    if (!EMBED_CALL(query_loops_cu.stick_change, QueryLoopsCuCfg, .cu = s_paths.cu, .fresh = s_paths.cu_new,
                    .cubin = s_paths.cubin))
    {
        EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_paths.cu_new);
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  the stick is unchanged: nvcc's cubin retained");
        return 1;
    }
    if (!EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = s_paths.cu_new, .to = s_paths.cu))
    {
        cli_message_put(&(CliMessageCfg){.id = "stick.new-text-could-not",
                                         .out = err_msg,
                                         .names = (const char *const[]){"cu"},
                                         .values = (const char *const[]){s_paths.cu},
                                         .count = 1u});
        return 0;
    }
    EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_paths.cubin);
    if (!EMBED_CALL(query_program, StickCtx, .context_read = context, .role = QUERY_ROLE_NVCC, .path = s_nvcc,
                    .err_msg = err_msg) ||
        !EMBED_CALL(query_program, StickCtx, .context_read = context, .role = QUERY_ROLE_CUOBJDUMP, .path = s_cuobjdump,
                    .err_msg = err_msg))
    {
        return 0;
    }
    static QueryWords s_compile;
    memor.set(&(MemoriaCfg){.dst = &s_compile, .val = 0, .bytes = sizeof(s_compile)});
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_compile,
               .word_text = s_nvcc);
    EMBED_CALL(query_nvcc_host, QueryNvccCtx, .words = &s_compile, .programs = context->programs);
    static const char *const s_flags[7] = {"-cubin", "-arch=sm_86", "-O3", "-diag-suppress", "177", "-o", NULL};
    for (unsigned int at = 0u; s_flags[at] != NULL; at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_compile,
                   .word_text = s_flags[at]);
    }
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_compile,
               .word_text = s_paths.cubin);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_compile,
               .word_text = s_paths.cu);
    if (!EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                    .context = context, .run = run, .name = "nvcc", .words = s_compile.word_text, .code = &code,
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (code != 0LL)
    {
        mmgr_line_put(err_msg, cli_message("stick.nvcc-did-not-compile"));
        return 0;
    }
    const char *const listing[4] = {s_cuobjdump, "-sass", s_paths.cubin, NULL};
    if (!EMBED_CALL(query_loops_context_err_msg_name_run.context_dispatch, QueryLoopsContextErrMsgNameRunCfg,
                    .context = context, .run = run, .name = "measuring_stick_nvcc.sass", .words = listing,
                    .code = &code, .err_msg = err_msg))
    {
        return 0;
    }
    if (code != 0LL)
    {
        mmgr_line_put(err_msg, cli_message("stick.cuobjdump-did-not-read"));
        return 0;
    }
    return EMBED_CALL(query_blob_file, StickCtx, .run = run, .name = "measuring_stick_nvcc.sass",
                      .path_read = s_paths.sass, .err_msg = err_msg);
}

// what the walk over a folder's codes records: the folder and the codes found, sorted
typedef struct
{
    const char *folder;
    QueryPaths *codes;
} QueryCodesWalk;

static void query_code_walk(const CliEachNameIsFolderCfg *args)
{
    const char *name = args->name;
    QueryCodesWalk *const walk = (QueryCodesWalk *)args->context;
    const size_t length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES});
    if (args->is_folder || (length <= 4u) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = name + length - 4u, .other = ".bin", .cap = CLI_POOL_BYTES})) ||
        (walk->codes->count >= walk->codes->capacity))
    {
        return;
    }
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_in, StickCtx, .folder = walk->folder, .name = name, .path = path);
    char (*const codes)[QUERY_PATH_MAX_LEN] = walk->codes->path;
    unsigned int at = walk->codes->count;
    while ((at > 0u) &&
           (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = codes[at - 1u], .other_pointer = path) > 0))
    {
        memor.cpy(&(MemoriaCfg){.dst = codes[at], .src = codes[at - 1u], .bytes = QUERY_PATH_MAX_LEN});
        at -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = codes[at], .src = path, .bytes = QUERY_PATH_MAX_LEN});
    walk->codes->count += 1u;
}

// the codes, a line each, passed to the run as `cubin_listing_codes.txt` from a cell of their size: 1, or 0 with why
// given
EMBED_INLINE int query_codes_dispatch(const StickCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < args->codes->count; at += 1u)
    {
        size += cellul.len(&(CatenaFinitaCfg){.src = args->codes->path[at], .cap = QUERY_PATH_MAX_LEN}) + 1u;
    }
    char *const text = g_platform_guard->persistent_buf_alloc(size + 1ULL, g_query_owner);
    if (text == NULL)
    {
        mmgr_line_put(err_msg, cli_message("stick.codes-vendor-reads-could"));
        return 0;
    }
    VerbaLinea list = {text, size + 1ULL, 0ULL};
    for (unsigned int at = 0u; at < args->codes->count; at += 1u)
    {
        mmgr_line_put(&list, args->codes->path[at]);
        mmgr_line_ch(&list, '\n');
    }
    // The cell holds each code and its newline with a 0 after them, and the list never passes it. The coverage report
    // drops the test of the list
    const int transferred = mmgr_line_ok(&list) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                            EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx,
                                       .writer = &args->run->writer, .name = "cubin_listing_codes.txt", .bytes = text,
                                       .size = list.at, .priority = QRY_ORDINARY, .err_msg = err_msg);
    g_platform_guard->buf_release(text, g_query_owner);
    return transferred;
}

// the vendor's listing of each code of `codes` read and filed: 1, or 0 with why given
EMBED_INLINE int query_codes_list(const StickCtx *args)
{
    QueryContext *context = args->context;
    const QueryRun *run = args->run;
    VerbaLinea *err_msg = args->err_msg;
    static char s_listing[QUERY_PATH_MAX_LEN];
    static char s_nvdisasm[QUERY_PATH_MAX_LEN];
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_cubin_listing", .binary = s_listing, .err_msg = err_msg) ||
        !EMBED_CALL(query_program, StickCtx, .context_read = context, .role = QUERY_ROLE_NVDISASM, .path = s_nvdisasm,
                    .err_msg = err_msg) ||
        !EMBED_CALL(query_codes_dispatch, StickCtx, .run = run, .codes = args->codes, .err_msg = err_msg))
    {
        return 0;
    }
    const char *const words[7] = {
        s_listing, args->pattern, args->prefix, args->architecture, s_nvdisasm, "cubin_listing_codes.txt", NULL};
    long long code = -1LL;
    if (!EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                    .context = context, .run = run, .name = "orior_cubin_listing", .words = words, .code = &code,
                    .err_msg = err_msg))
    {
        return 0;
    }
    if (code != 0LL)
    {
        mmgr_line_put(err_msg, cli_message("stick.vendor-did-not-read"));
        return 0;
    }
    for (unsigned int at = 0u; at < args->codes->count; at += 1u)
    {
        // the code's number, its file name's stem, and its listing's blob `<number>.dis`
        const char *const inner_code = args->codes->path[at];
        const char *name = EMBED_CALL(
            cli_text_byte.last, CliTextByteCfg, .text = inner_code,
            .length_value = cellul.len(&(CatenaFinitaCfg){.src = inner_code, .cap = CLI_POOL_BYTES}), .byte = '/');
        // Each code's path is its folder, a slash and its name (query_code_walk), and the slash is always there. The
        // coverage report drops the arm of a path with none
        name = (name != NULL) ? (name + 1) : inner_code; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        char blob[QUERY_PATH_MAX_LEN];
        char dis[QUERY_PATH_MAX_LEN];
        VerbaLinea blob_line = {blob, sizeof(blob), 0ULL};
        mmgr_line_put_max(&blob_line, name, cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}) - 4u);
        mmgr_line_put(&blob_line, ".dis");
        mmgr_line_finish(&blob_line);
        VerbaLinea dis_line = {dis, sizeof(dis), 0ULL};
        mmgr_line_put_max(&dis_line, inner_code,
                          cellul.len(&(CatenaFinitaCfg){.src = inner_code, .cap = CLI_POOL_BYTES}) - 4u);
        mmgr_line_put(&dis_line, ".dis");
        mmgr_line_finish(&dis_line);
        if (!EMBED_CALL(query_blob_file, StickCtx, .run = run, .name = blob, .path_read = dis, .err_msg = err_msg))
        {
            return 0;
        }
    }
    return 1;
}

int query_listings_read(const QueryLoopsContextFolderCfg *args)
{
    QueryPaths codes = {NULL, 0u, 0u};
    (void)EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &codes, .count = QUERY_CODES_MAX);
    QueryCodesWalk walk = {args->folder, &codes};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = query_code_walk, .context_bytess = &walk);
    const int read = (codes.count == 0u) ||
                     EMBED_CALL(query_codes_list, StickCtx, .context = args->context, .run = args->run,
                                .pattern = args->pattern, .prefix = args->prefix, .architecture = args->architecture,
                                .codes = &codes, .err_msg = args->err_msg);
    g_platform_guard->buf_release(codes.path, g_query_owner);
    codes = (QueryPaths){NULL, 0u, 0u};
    return read;
}

// the vendor's reading of the stick, and nvcc's listing read against `sass.krs` into the record
EMBED_INLINE int query_stick_vendor(const StickCtx *args)
{
    QueryContext *context = args->context;
    VerbaLinea *err_msg = args->err_msg;
    static char s_reader[QUERY_PATH_MAX_LEN];
    static QueryStickPaths s_paths;
    static QueryRun s_run;
    EMBED_CALL(query_loops_context.stick_paths, QueryLoopsContextCfg, .context_read = context, .paths = &s_paths);
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_measuring_stick_read", .binary = s_reader, .err_msg = err_msg) ||
        !EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_run, .folder = QUERY_STICK "/qry", .err_msg = err_msg))
    {
        return -1;
    }
    char krs[QUERY_PATH_MAX_LEN];
    char record[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_TABLE "/sass.krs", .path_out = krs);
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_NVIDIA "/measuring_stick.md", .path_out = record);
    long long code = -1LL;
    int whole = EMBED_CALL(query_vendor_read, StickCtx, .context = context, .run = &s_run, .err_msg = err_msg);
    if (whole)
    {
        // the record is the read's to write through the run's writer. The call names it here as a leaf. Thus the window
        // shows it, and a request can name it
        const char *const left[1] = {record};
        EMBED_CALL(query_count_err_msg_internal.run_leave, QueryCountErrMsgCtx, .run = &s_run, .paths_characters = left,
                   .count = 1u);
        const char *const words[6] = {s_reader, s_paths.sass, s_paths.tsv, krs, record, NULL};
        whole = EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                           .context = context, .run = &s_run, .name = "orior_measuring_stick_read", .words = words,
                           .code = &code, .err_msg = err_msg);
    }
    if (!EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context, .run_out = &s_run,
                    .err_msg = err_msg) ||
        !whole)
    {
        return -1;
    }
    // an exit code is far below what an int represents
    return (int)code;
}

// what the walk that clears the engine's folder records: the folder
static void query_engine_clear(const CliEachNameIsFolderCfg *args)
{
    const char *name = args->name;
    static const char *const s_types[4] = {".sass", ".bin", ".dis", ".registers"};
    const char *const dot =
        EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = name,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}), .byte = '.');
    for (unsigned int at = 0u; !args->is_folder && (dot != NULL) && (at < 4u); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = dot, .other = s_types[at], .cap = CLI_POOL_BYTES}))
        {
            char path[QUERY_PATH_MAX_LEN];
            EMBED_CALL(query_in, StickCtx, .folder = (const char *)args->context, .name = name, .path = path);
            EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
        }
    }
}

// the engine's stick: each kernel written through the rulesets, its encodings read back, and the record written
// against nvcc's listing
EMBED_INLINE int query_stick_engine(const StickCtx *args)
{
    QueryContext *context = args->context;
    VerbaLinea *err_msg = args->err_msg;
    static char s_engine[QUERY_PATH_MAX_LEN];
    static char s_reader[QUERY_PATH_MAX_LEN];
    static QueryStickPaths s_paths;
    static QueryRun s_run;
    EMBED_CALL(query_loops_context.stick_paths, QueryLoopsContextCfg, .context_read = context, .paths = &s_paths);
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_measuring_stick_engine", .binary = s_engine, .err_msg = err_msg) ||
        !EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_measuring_stick_read", .binary = s_reader, .err_msg = err_msg))
    {
        return -1;
    }
    char out[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_in, StickCtx, .folder = s_paths.out, .name = "engine", .path = out);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out))
    {
        cli_message_put(&(CliMessageCfg){.id = "pairs-judged.could-not-made",
                                         .out = err_msg,
                                         .names = (const char *const[]){"out"},
                                         .values = (const char *const[]){out},
                                         .count = 1u});
        return -1;
    }
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = out, .each = query_engine_clear,
               .context_bytess = out);
    char cu_krs[QUERY_PATH_MAX_LEN];
    char sass_krs[QUERY_PATH_MAX_LEN];
    char sass_ksc[QUERY_PATH_MAX_LEN];
    char machine[QUERY_PATH_MAX_LEN];
    char record[QUERY_PATH_MAX_LEN];
    char engine_tsv[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_TABLE "/cu.krs", .path_out = cu_krs);
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_TABLE "/sass.krs", .path_out = sass_krs);
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_TABLE "/sass.ksc", .path_out = sass_ksc);
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_TABLE "/sm_86.khw", .path_out = machine);
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_NVIDIA "/measuring_stick.md", .path_out = record);
    EMBED_CALL(query_in, StickCtx, .folder = out, .name = "engine.tsv", .path = engine_tsv);
    if (!EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_run, .folder = QUERY_STICK "/engine/qry", .err_msg = err_msg))
    {
        return -1;
    }
    const char *const read[7] = {cu_krs, sass_krs, sass_ksc, machine, s_paths.cu, s_paths.sass, s_paths.tsv};
    const char *const left[3] = {sass_krs, record, engine_tsv};
    int whole = EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                           .paths_characters = read, .count = 7u, .err_msg = err_msg);
    EMBED_CALL(query_count_err_msg_internal.run_leave, QueryCountErrMsgCtx, .run = &s_run, .paths_characters = left,
               .count = 3u);
    long long code = -1LL;
    if (whole)
    {
        const char *const words[5] = {s_engine, s_paths.cu, s_paths.sass, out, NULL};
        whole = EMBED_CALL(query_loops_context_err_msg_name_run.context_dispatch, QueryLoopsContextErrMsgNameRunCfg,
                           .context = context, .run = &s_run, .name = "assembler.log", .words = words, .code = &code,
                           .err_msg = err_msg);
    }
    if (whole && (code != 0LL))
    {
        // the engine's refusal ends the loop: the leaves passed as the run contains them, exit 1
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context,
                   .text = "  the engine did not write the stick");
        return EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context,
                          .run_out = &s_run, .err_msg = err_msg)
                   ? 1
                   : -1;
    }
    whole =
        whole && EMBED_CALL(query_loops_context_folder.listings_read, QueryLoopsContextFolderCfg, .context = context,
                            .run = &s_run, .pattern = s_paths.cubin, .prefix = "measuring_stick_",
                            .architecture = "SM86", .folder = out, .err_msg = err_msg);
    if (whole)
    {
        const char *const words[8] = {s_reader, s_paths.sass, s_paths.tsv, sass_krs, record, engine_tsv, out, NULL};
        whole = EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                           .context = context, .run = &s_run, .name = "orior_measuring_stick_read", .words = words,
                           .code = &code, .err_msg = err_msg);
    }
    if (!EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context, .run_out = &s_run,
                    .err_msg = err_msg) ||
        !whole)
    {
        return -1;
    }
    // an exit code is far below what an int represents
    return (int)code;
}

// the read with the words given, in the run joined or one of the stick's own
EMBED_INLINE int query_stick_read(const StickCtx *args)
{
    QueryContext *context = args->context;
    const char *const *words = args->words;
    VerbaLinea *err_msg = args->err_msg;
    static char s_reader[QUERY_PATH_MAX_LEN];
    static QueryRun s_run;
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_measuring_stick_read", .binary = s_reader, .err_msg = err_msg) ||
        !EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_run, .folder = QUERY_STICK "/engine/qry", .err_msg = err_msg))
    {
        return -1;
    }
    static QueryWords s_words;
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = s_reader);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
                   .word_text = words[at]);
    }
    long long code = -1LL;
    const int whole = EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                                 .context = context, .run = &s_run, .name = "orior_measuring_stick_read",
                                 .words = s_words.word_text, .code = &code, .err_msg = err_msg);
    if (!EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context, .run_out = &s_run,
                    .err_msg = err_msg) ||
        !whole)
    {
        return -1;
    }
    // an exit code is far below what an int represents
    return (int)code;
}

int query_stick_words(const QueryLoopsErrMsgWordsCfg *args)
{
    if ((args->count == 0u) ||
        ((args->count == 1u) &&
         (cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "vendor", .cap = CLI_POOL_BYTES}))))
    {
        return QUERY_STICK_VENDOR;
    }
    if ((args->count == 1u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "engine", .cap = CLI_POOL_BYTES})))
    {
        return QUERY_STICK_ENGINE;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "read", .cap = CLI_POOL_BYTES}))
    {
        return QUERY_STICK_READ;
    }
    mmgr_line_put(args->err_msg, cli_message("stick.stick-takes-nothing-vendor"));
    return -1;
}

int query_stick_run(const QueryLoopCfg *args)
{
    QueryContext *context = args->context;
    const char *const *words = args->words;
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    const int what = EMBED_CALL(query_loops_err_msg_words.stick_words, QueryLoopsErrMsgWordsCfg, .words = words,
                                .count = count, .err_msg = err_msg);
    if (what == QUERY_STICK_VENDOR)
    {
        return EMBED_CALL(query_stick_vendor, StickCtx, .context = context, .err_msg = err_msg);
    }
    if (what == QUERY_STICK_ENGINE)
    {
        return EMBED_CALL(query_stick_engine, StickCtx, .context = context, .err_msg = err_msg);
    }
    return (what == QUERY_STICK_READ) ? EMBED_CALL(query_stick_read, StickCtx, .context = context, .words = &words[1],
                                                   .count = count - 1u, .err_msg = err_msg)
                                      : -1;
}
