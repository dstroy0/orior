// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tables_pull.c: the tables pulled through the harness's image for every wanted architecture that lacks them. Also the
// two readings of a pulled table, `read <arch> [--bank <size>] <low> <high>...` and `fields <arch>`. Each is a run of
// the `orior_tables_read` tool over the architecture's instruction set
#include "../../text/messages/messages.h"
#include "tables_internal.h"

typedef struct
{
    QueryContext *context;
    const QueryRun *run;
    const char *const *words;
    unsigned int count;
    VerbaLinea *err_msg;
} TablesPullCtx;

// The tables pulled for every wanted architecture that lacks them. 0 where each now is there, 1 where the funnel found
// no tables in some capture, -1 with why. Each program runs through the writer's tee, the capture as
// `tables_capture.console` and the funnel as `orior_tables_funnel.console`
EMBED_INLINE int query_pull(const TablesPullCtx *args)
{
    QueryContext *context = args->context;
    const QueryRun *run = args->run;
    const char *const *words = args->words;
    VerbaLinea *err_msg = args->err_msg;
    char out[QUERY_PATH_MAX_LEN];
    char tables[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_TABLES_OUT, .path_out = out);
    EMBED_CALL(query_tables_folder_internal.in, QueryTablesFolderCtx, .folder = out, .name = "tables", .path = tables);
    static char s_requested[QUERY_ARCHITECTURES_MAX][16];
    static char s_missing[QUERY_ARCHITECTURES_MAX][16];
    const unsigned int required =
        EMBED_CALL(query_tables_err_msg_internal.architectures, QueryTablesErrMsgCtx, .context = context, .run = run,
                   .words = words, .count = args->count, .arches = s_requested, .err_msg = err_msg);
    if (required == 0u)
    {
        return -1;
    }
    unsigned int missing = 0u;
    char instructions[QUERY_PATH_MAX_LEN];
    char latencies[QUERY_PATH_MAX_LEN];
    char line_text[QUERY_PATH_MAX_LEN + 128u];
    VerbaLinea line = {line_text, EMBED_SIZEOF(line_text), 0ULL};
    for (unsigned int at = 0u; at < required; at += 1u)
    {
        EMBED_CALL(query_tables_out_internal.get, QueryTablesOutCtx, .out = out, .arch = s_requested[at],
                   .instructions = instructions, .latencies = latencies);
        if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = instructions) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = latencies))
        {
            line.at = 0ULL;
            mmgr_line_put(&line, "  ");
            mmgr_line_put(&line, s_requested[at]);
            mmgr_line_put(&line, ": its tables are");
            mmgr_line_finish(&line);
            EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = line_text);
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = s_missing[missing], .src = s_requested[at], .bytes = 16u});
        missing += 1u;
    }
    if (missing == 0u)
    {
        line.at = 0ULL;
        command_line_message_put(&(MessageCfg){.id = "tables-pull.tables-every-one-architectures",
                                               .out = &line,
                                               .names = (const char *const[]){"tables"},
                                               .values = (const char *const[]){tables},
                                               .count = 1u,
                                               .number_names = (const char *const[]){"required"},
                                               .numbers = (const unsigned long long[]){(unsigned long long)(required)},
                                               .number_count = 1u});
        mmgr_line_finish(&line);
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = line_text);
        return 0;
    }
    static char s_disassembler[QUERY_PATH_MAX_LEN];
    static char s_cubins[QUERY_ARCHITECTURES_MAX][QUERY_PATH_MAX_LEN];
    if (!EMBED_CALL(query_tables_out_err_msg_internal.disassembler, QueryTablesOutErrMsgCtx, .context = context,
                    .run = run, .out = out, .program = s_disassembler, .err_msg = err_msg))
    {
        return -1;
    }
    for (unsigned int at = 0u; at < missing; at += 1u)
    {
        if (!EMBED_CALL(query_tables_out_arch_internal.key_cubin, QueryTablesOutArchCtx, .context = context, .run = run,
                        .out = out, .arch = s_missing[at], .cubin = s_cubins[at], .err_msg = err_msg))
        {
            return -1;
        }
    }
    static char s_docker[QUERY_PATH_MAX_LEN];
    if (!EMBED_CALL(query_tables_path_internal.program, QueryTablesPathCtx, .context_read = context,
                    .role = QUERY_ROLE_DOCKER, .path = s_docker, .err_msg = err_msg))
    {
        return -1;
    }
    char mount[QUERY_PATH_MAX_LEN + 8u];
    VerbaLinea mount_line = {mount, EMBED_SIZEOF(mount), 0ULL};
    mmgr_line_put(&mount_line, context->root);
    mmgr_line_put(&mount_line, ":/tree");
    mmgr_line_finish(&mount_line);
    char source[QUERY_PATH_MAX_LEN];
    char capture_script[QUERY_PATH_MAX_LEN];
    char intercept[QUERY_PATH_MAX_LEN];
    char captures[QUERY_PATH_MAX_LEN];
    char inside_disassembler[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_TABLES_SOURCE, .path_out = source);
    EMBED_CALL(query_tables_folder_internal.in, QueryTablesFolderCtx, .folder = source, .name = "tables_capture.sh",
               .path = capture_script);
    EMBED_CALL(query_tables_folder_internal.in, QueryTablesFolderCtx, .folder = source, .name = "tables_intercept.c",
               .path = intercept);
    EMBED_CALL(query_tables_folder_internal.in, QueryTablesFolderCtx, .folder = out, .name = "captures",
               .path = captures);
    static QueryWords s_docker_words;
    memor.set(&(MemoriaCfg){.dst = &s_docker_words, .val = 0, .bytes = EMBED_SIZEOF(s_docker_words)});
    static const char *const s_head[6] = {"run", "--rm", "-v", EMBED_NULL, QUERY_TABLES_IMAGE, "sh"};
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_docker_words,
               .word_text = s_docker);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_docker_words,
                   .word_text = (at == 3u) ? mount : s_head[at]);
    }
    // The script's words (tables_capture.sh): the disassembler, the folder of the captures, then the hook and the words
    // of its build. They are MMgr's include folders, its settings and the sources of its line, as the container sees
    // them. A `--` comes before the cubins
    const char *const inside_of[4] = {capture_script, s_disassembler, captures, intercept};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = context->root,
                   .path_read = inside_of[at], .inside = inside_disassembler);
        EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg,
                   .words_words_pointer = &s_docker_words, .text = inside_disassembler);
    }
    for (unsigned int at = 0u; query_mmgr_includes[at] != EMBED_NULL; at += 1u)
    {
        char include[QUERY_PATH_MAX_LEN];
        EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = context->root,
                   .path_read = query_mmgr_includes[at], .inside = inside_disassembler);
        VerbaLinea include_line = {include, EMBED_SIZEOF(include), 0ULL};
        mmgr_line_put(&include_line, "-I");
        mmgr_line_put(&include_line, inside_disassembler);
        mmgr_line_finish(&include_line);
        EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg,
                   .words_words_pointer = &s_docker_words, .text = include);
    }
    for (unsigned int at = 0u; query_mmgr_settings[at] != EMBED_NULL; at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_docker_words,
                   .word_text = query_mmgr_settings[at]);
    }
    for (unsigned int at = 0u; query_mmgr_line[at] != EMBED_NULL; at += 1u)
    {
        EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = context->root,
                   .path_read = query_mmgr_line[at], .inside = inside_disassembler);
        EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg,
                   .words_words_pointer = &s_docker_words, .text = inside_disassembler);
    }
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_docker_words,
               .word_text = "--");
    // The list of words holds QUERY_WORDS_MAX, and the add drops a word past it. Thus the cubins go in groups. Each
    // group fills the room that the fixed words leave, and each group is one run of the container
    const unsigned int fixed = s_docker_words.count;
    // the fixed words come to 32 at most: the program, its six, the script's four, then MMgr's four folders, five
    // settings and eleven sources, and the `--`. That is half of QUERY_WORDS_MAX, and none of it is the caller's
    if (fixed >= QUERY_WORDS_MAX) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        mmgr_line_put(err_msg, command_line_message("scripts-processes.start-too-many-arguments")); // GCOVR_EXCL_LINE
        return -1;                                                                                  // GCOVR_EXCL_LINE
    }
    const unsigned int room = QUERY_WORDS_MAX - fixed;
    line.at = 0ULL;
    mmgr_line_put(&line, "  the disassembler run over ");
    mmgr_line_decimal(&line, missing, 0u);
    mmgr_line_put(&line, " key cubins in " QUERY_TABLES_IMAGE);
    mmgr_line_finish(&line);
    EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = line_text);
    long long code = -1LL;
    for (unsigned int first = 0u; first < missing; first += room)
    {
        s_docker_words.count = fixed;
        const unsigned int last = ((missing - first) < room) ? missing : (first + room);
        for (unsigned int at = first; at < last; at += 1u)
        {
            EMBED_CALL(query_tables_root_internal.in_container, QueryTablesRootCtx, .root = context->root,
                       .path_read = s_cubins[at], .inside = inside_disassembler);
            EMBED_CALL(query_loops_words_words_text.words_text, QueryLoopsWordsWordsTextCfg,
                       .words_words_pointer = &s_docker_words, .text = inside_disassembler);
        }
        if (!EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                        .context = context, .run = run, .name = "tables_capture", .words = s_docker_words.word_text,
                        .code = &code, .err_msg = err_msg))
        {
            return -1;
        }
        if (code != 0LL)
        {
            command_line_message_put(&(MessageCfg){.id = "tables-pull.capture-did-not-end",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"image"},
                                                   .values = (const char *const[]){QUERY_TABLES_IMAGE},
                                                   .count = 1u});
            return -1;
        }
    }
    static char s_funnel[QUERY_PATH_MAX_LEN];
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_tables_funnel", .binary = s_funnel, .err_msg = err_msg) ||
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = tables))
    {
        return -1;
    }
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < missing; at += 1u)
    {
        char capture_name[32];
        char capture[QUERY_PATH_MAX_LEN];
        VerbaLinea capture_line = {capture_name, EMBED_SIZEOF(capture_name), 0ULL};
        mmgr_line_put(&capture_line, s_missing[at]);
        mmgr_line_put(&capture_line, ".capture");
        mmgr_line_finish(&capture_line);
        EMBED_CALL(query_tables_folder_internal.in, QueryTablesFolderCtx, .folder = captures, .name = capture_name,
                   .path = capture);
        EMBED_CALL(query_tables_out_internal.get, QueryTablesOutCtx, .out = out, .arch = s_missing[at],
                   .instructions = instructions, .latencies = latencies);
        const char *const funnel[5] = {s_funnel, capture, instructions, latencies, EMBED_NULL};
        if (!EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                        .context = context, .run = run, .name = "orior_tables_funnel", .words = funnel, .code = &code,
                        .err_msg = err_msg))
        {
            return -1;
        }
        line.at = 0ULL;
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, s_missing[at]);
        if (code == 0LL)
        {
            written += 1u;
            mmgr_line_put(&line, ": its tables written");
        }
        else
        {
            mmgr_line_put(&line, ": the funnel found no tables in its capture, exit ");
            mmgr_line_decimal(&line, (unsigned long long)code, 0u);
        }
        mmgr_line_finish(&line);
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = line_text);
    }
    line.at = 0ULL;
    command_line_message_put(&(MessageCfg){
        .id = "tables-pull.tables-architectures-written-under",
        .out = &line,
        .names = (const char *const[]){"tables"},
        .values = (const char *const[]){tables},
        .count = 1u,
        .number_names = (const char *const[]){"written", "missing"},
        .numbers = (const unsigned long long[]){(unsigned long long)(written), (unsigned long long)(missing)},
        .number_count = 2u});
    mmgr_line_finish(&line);
    EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = line_text);
    return (written == missing) ? 0 : 1;
}

// The two readings of a pulled table, `read <arch> [--bank <size>] <low> <high>...` and `fields <arch>`: 1 where the
// words request one, its mode in `mode`, 0 where they request a pull, -1 with why given
int query_read_state(const QueryLoopsErrMsgWordsCountModeCfg *args)
{
    const char **mode = args->mode;
    if (args->count == 0u)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "read", .cap = POOL_BYTES}))
    {
        *mode = "class";
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "fields", .cap = POOL_BYTES}))
    {
        *mode = "spans";
    }
    else
    {
        *mode = EMBED_NULL;
    }
    if (*mode == EMBED_NULL)
    {
        return 0;
    }
    if (args->count < 2u)
    {
        command_line_message_put(&(MessageCfg){.id = "tables-pull.tables-takes-architecture-sm",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"words"},
                                               .values = (const char *const[]){args->words[0]},
                                               .count = 1u});
        return -1;
    }
    const unsigned int tail = args->count - 2u;
    if ((cellul.eq(&(CatenaFinitaCfg){.src = *mode, .other = "spans", .cap = POOL_BYTES})) && (tail != 0u))
    {
        mmgr_line_put(args->err_msg, command_line_message("tables-pull.tables-fields-takes-architecture"));
        return -1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = *mode, .other = "class", .cap = POOL_BYTES}))
    {
        const int banked = (tail != 0u) &&
                           (cellul.eq(&(CatenaFinitaCfg){.src = args->words[2], .other = "--bank", .cap = POOL_BYTES}));
        unsigned int encodings;
        if (banked && (tail >= 2u))
        {
            encodings = tail - 2u;
        }
        else if (banked)
        {
            encodings = 0u;
        }
        else
        {
            encodings = tail;
        }
        if ((banked && (tail < 2u)) || (encodings < 2u) || ((encodings % 2u) != 0u))
        {
            mmgr_line_put(args->err_msg, command_line_message("tables-pull.tables-read-takes-architecture"));
            return -1;
        }
    }
    return 1;
}

int query_tables_run(const QueryLoopCfg *args)
{
    QueryContext *context = args->context;
    const char *const *words = args->words;
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    const char *mode = EMBED_NULL;
    const int parsed = EMBED_CALL(query_loops_err_msg_words_count_mode.read_state, QueryLoopsErrMsgWordsCountModeCfg,
                                  .words = words, .count = count, .mode = &mode, .err_msg = err_msg);
    if (parsed < 0)
    {
        return -1;
    }
    static QueryRun s_run;
    if (!EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_run, .folder = QUERY_TABLES_OUT "/qry", .err_msg = err_msg))
    {
        return -1;
    }
    char why[QUERY_LINE_MAX_LEN];
    VerbaLinea failed = {why, EMBED_SIZEOF(why), 0ULL};
    int code = -1;
    if (parsed == 0)
    {
        code = EMBED_CALL(query_pull, TablesPullCtx, .context = context, .run = &s_run, .words = words, .count = count,
                          .err_msg = &failed);
    }
    else
    {
        // `read` and `fields` run the reader over the architecture's table through the writer's tee
        char out[QUERY_PATH_MAX_LEN];
        char instructions[QUERY_PATH_MAX_LEN];
        char latencies[QUERY_PATH_MAX_LEN];
        EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
                   .under = QUERY_TABLES_OUT, .path_out = out);
        EMBED_CALL(query_tables_out_internal.get, QueryTablesOutCtx, .out = out, .arch = words[1],
                   .instructions = instructions, .latencies = latencies);
        static char s_reader[QUERY_PATH_MAX_LEN];
        if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = instructions))
        {
            command_line_message_put(&(MessageCfg){.id = "tables-pull.no-table-run",
                                                   .out = &failed,
                                                   .names = (const char *const[]){"words"},
                                                   .values = (const char *const[]){words[1]},
                                                   .count = 1u});
        }
        else if (EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg,
                            .context_read = context, .name = "orior_tables_read", .binary = s_reader,
                            .err_msg = &failed))
        {
            static QueryWords s_words;
            memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
            EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
                       .word_text = s_reader);
            EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
                       .word_text = instructions);
            EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
                       .word_text = mode);
            for (unsigned int at = 2u; at < count; at += 1u)
            {
                EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
                           .word_text = words[at]);
            }
            long long run_result = -1LL;
            // an exit code is far below what an int represents
            code = EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                              .context = context, .run = &s_run, .name = "orior_tables_read",
                              .words = s_words.word_text, .code = &run_result, .err_msg = &failed)
                       ? (int)run_result
                       : -1;
        }
    }
    if ((code < 0) && (mmgr_line_finish(&failed) != 0ULL))
    {
        EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = why);
    }
    if (!EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context, .run_out = &s_run,
                    .err_msg = err_msg))
    {
        return -1;
    }
    if (code < 0)
    {
        mmgr_line_put_max(err_msg, why, failed.at);
    }
    return code;
}
