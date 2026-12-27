// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_write.c: the writers, each over the part's files and the rulesets, with no reach to a part. The first,
// `orior_klq_write`, writes `Lstar.klq` and each given language's `.klm` beside the rulesets. The next,
// `orior_krs_write`, writes `sass.krs` and `sm_86.krs` beside `sm_86.khw` from the forms that the part answered for.
// The last, `orior_gsm_write`, writes `sm_86.gsm`, each relation that the part answered as the cases that it answered
// it on. Also the query: the bridge written over two languages' rulesets. Then the code puts its pairs to the part
// where the caller chooses one
#include "../../base/system_calls/query_loops.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"

// the max rulesets that the code writes one bridge over
#define QUERY_RULESETS_MAX 16u

typedef struct
{
    const QueryContext *context;
    const char *name;
    char *path;
    QueryContext *context_out;
    int krs;
    VerbaLinea *err_msg;
    int language;
    VerbaLinea *missing;
    const char *const *plain;
    unsigned int plains;
    const char **names;
    unsigned int *named;
    int dry;
    const char *const *words;
    unsigned int count;
} WriteCtx;
// `name` under the bridge's folder into `path`
EMBED_INLINE void query_table_by_name(const WriteCtx *args)
{
    const QueryContext *context = args->context;
    char *path = args->path;
    char table[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context, .under = QUERY_TABLE,
               .path_out = table);
    VerbaLinea line = {path, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, table);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    mmgr_line_finish(&line);
}

// `Lstar.klq` and each given language's `.klm` written beside the rulesets (`orior_klq_write`), teed as
// `orior_klq_write.console`: the writer's exit code
int query_bridge(const QueryLoopsContextErrMsgRulesetsCfg *args)
{
    QueryContext *context = args->context;
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    static const char *const s_default[3] = {"cu.krs", "sass.krs", "openqasm2_0.krs"};
    const char *const *supplied = (count == 0u) ? s_default : args->rulesets;
    unsigned int input_count;
    if (count == 0u)
    {
        input_count = 3u;
    }
    else if (count < QUERY_RULESETS_MAX)
    {
        input_count = count;
    }
    else
    {
        input_count = QUERY_RULESETS_MAX;
    }
    static char s_klq_write[QUERY_PATH_MAX_LEN];
    static QueryRun s_run;
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_klq_write", .binary = s_klq_write, .err_msg = err_msg) ||
        !EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_run, .folder = "build/engine/klq/qry", .err_msg = err_msg))
    {
        return -1;
    }
    static char s_read[QUERY_RULESETS_MAX + 1u][QUERY_PATH_MAX_LEN];
    static const char *s_reads[QUERY_RULESETS_MAX + 1u];
    for (unsigned int at = 0u; at < input_count; at += 1u)
    {
        EMBED_CALL(query_table_by_name, WriteCtx, .context = context, .name = supplied[at], .path = s_read[at]);
        s_reads[at] = s_read[at];
    }
    EMBED_CALL(query_table_by_name, WriteCtx, .context = context, .name = "Lstar.klq", .path = s_read[input_count]);
    s_reads[input_count] = s_read[input_count];
    char table[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context, .under = QUERY_TABLE,
               .path_out = table);
    static QueryWords s_words;
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = EMBED_SIZEOF(s_words)});
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = s_klq_write);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
               .word_text = table);
    for (unsigned int at = 0u; at < input_count; at += 1u)
    {
        EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = &s_words,
                   .word_text = supplied[at]);
    }
    long long code = -1LL;
    const int whole = EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                                 .paths_characters = s_reads, .count = input_count + 1u, .err_msg = err_msg) &&
                      EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                                 .context = context, .run = &s_run, .name = "orior_klq_write",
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

// `sass.krs` and `sm_86.krs` written beside `sm_86.khw` from the forms the part answered for (`orior_krs_write`), teed
// as `orior_krs_write.console`; or `sm_86.gsm`, each relation the part answered as the cases it answered it on
// (`orior_gsm_write`). The writer's exit code
EMBED_INLINE int query_part_write(const WriteCtx *args)
{
    QueryContext *context = args->context_out;
    VerbaLinea *err_msg = args->err_msg;
    static char s_tool[QUERY_PATH_MAX_LEN];
    static char s_writer[QUERY_PATH_MAX_LEN];
    static QueryFiles s_files;
    static QueryRun s_run;
    EMBED_CALL(query_loops_root.files_get, QueryLoopsRootCfg, .root = context->root, .part = "sm_86",
               .files = &s_files);
    if (!EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = args->krs ? "orior_krs_write" : "orior_gsm_write", .binary = s_tool, .err_msg = err_msg) ||
        !EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg, .context_read = context,
                    .name = "orior_khw_machine_write", .binary = s_writer, .err_msg = err_msg) ||
        !EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = context,
                    .run_out = &s_run, .folder = args->krs ? "build/engine/krs/qry" : "build/engine/gsm/qry",
                    .err_msg = err_msg))
    {
        return -1;
    }
    char part_krs[QUERY_PATH_MAX_LEN];
    char sass_krs[QUERY_PATH_MAX_LEN];
    char cu_krs[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_table_by_name, WriteCtx, .context = context, .name = "sm_86.krs", .path = part_krs);
    EMBED_CALL(query_table_by_name, WriteCtx, .context = context, .name = "sass.krs", .path = sass_krs);
    EMBED_CALL(query_table_by_name, WriteCtx, .context = context, .name = "cu.krs", .path = cu_krs);
    const char *const krs_read[8] = {s_files.machine, s_files.costs,  part_krs,          sass_krs,
                                     cu_krs,          s_files.layout, s_files.mnemonics, EMBED_NULL};
    const char *const gsm_read[4] = {s_files.machine, s_files.layout, s_files.mnemonics, EMBED_NULL};
    const char *const krs_words[9] = {s_tool,   "sass", "sm_86",   s_files.machine, s_files.layout, s_files.mnemonics,
                                      s_writer, cu_krs, EMBED_NULL};
    const char *const gsm_words[7] = {s_tool,   "sm_86",   s_files.machine, s_files.layout, s_files.mnemonics,
                                      s_writer, EMBED_NULL};
    long long code = -1LL;
    const int whole =
        EMBED_CALL(query_count_err_msg_internal.run_read, QueryCountErrMsgCtx, .run = &s_run,
                   .paths_characters = args->krs ? krs_read : gsm_read, .count = args->krs ? 7u : 3u,
                   .err_msg = err_msg) &&
        EMBED_CALL(query_loops_context_err_msg_name_run.context_teed, QueryLoopsContextErrMsgNameRunCfg,
                   .context = context, .run = &s_run, .name = args->krs ? "orior_krs_write" : "orior_gsm_write",
                   .words = args->krs ? krs_words : gsm_words, .code = &code, .err_msg = err_msg);
    if (!EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = context, .run_out = &s_run,
                    .err_msg = err_msg) ||
        !whole)
    {
        return -1;
    }
    // an exit code is far below what an int represents
    return (int)code;
}

int query_write_words(const QueryLoopsErrMsgWordsCfg *args)
{
    if ((args->count >= 1u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "bridge", .cap = POOL_BYTES})))
    {
        return QUERY_WRITE_BRIDGE;
    }
    if ((args->count == 1u) &&
        ((cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "krs", .cap = POOL_BYTES})) ||
         (cellul.eq(&(CatenaFinitaCfg){.src = args->words[0], .other = "gsm", .cap = POOL_BYTES}))))
    {
        return (args->words[0][0] == 'k') ? QUERY_WRITE_KRS : QUERY_WRITE_GSM;
    }
    mmgr_line_put(args->err_msg, command_line_message("write.write-takes-bridge-ruleset"));
    return -1;
}

int query_write_run(const QueryLoopCfg *args)
{
    QueryContext *context = args->context;
    const char *const *words = args->words;
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    const int writer = EMBED_CALL(query_loops_err_msg_words.write_words, QueryLoopsErrMsgWordsCfg, .words = words,
                                  .count = count, .err_msg = err_msg);
    if (writer == QUERY_WRITE_BRIDGE)
    {
        return EMBED_CALL(query_loops_context_err_msg_rulesets.bridge, QueryLoopsContextErrMsgRulesetsCfg,
                          .context = context, .rulesets = &words[1], .count = count - 1u, .err_msg = err_msg);
    }
    return (writer < 0) ? -1
                        : EMBED_CALL(query_part_write, WriteCtx, .context_out = context,
                                     .krs = writer == QUERY_WRITE_KRS, .err_msg = err_msg);
}

// a name that the table contains a whole set of files of. That is the language's `.klm` and `.krs` where `language`,
// else the part's `.khw`, `.kqr` and `.ksc`. The code lists each absent one after `missing`'s others
EMBED_INLINE void query_missing_files(const WriteCtx *args)
{
    static const char *const s_language[2] = {"klm", "krs"};
    static const char *const s_part[3] = {"khw", "kqr", "ksc"};
    const char *const *const types = args->language ? s_language : s_part;
    for (unsigned int at = 0u; at < (args->language ? 2u : 3u); at += 1u)
    {
        char file[QUERY_PATH_MAX_LEN];
        char path[QUERY_PATH_MAX_LEN];
        VerbaLinea line = {file, EMBED_SIZEOF(file), 0ULL};
        mmgr_line_put(&line, args->name);
        mmgr_line_ch(&line, '.');
        mmgr_line_put(&line, types[at]);
        mmgr_line_finish(&line);
        EMBED_CALL(query_table_by_name, WriteCtx, .context = args->context, .name = file, .path = path);
        if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
        {
            mmgr_line_put(args->missing, (args->missing->at == 0ULL) ? "" : ", ");
            mmgr_line_put(args->missing, QUERY_TABLE "/");
            mmgr_line_put(args->missing, file);
        }
    }
}

// the names that `--from <from> --to <to> [--part <part>]` gives in the `plains` words of `plain`, into `names`. They
// go in the order from, to and part, with their count into `named`. 1, or 0 where a flag is unknown or has no word
// after it
EMBED_INLINE int query_flagged_names(const WriteCtx *args)
{
    static const char *const s_flags[3] = {"--from", "--to", "--part"};
    const char *supplied[3] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    for (unsigned int at = 0u; at < args->plains; at += 2u)
    {
        unsigned int flag = 0u;
        while ((flag < 3u) &&
               !cellul.eq(&(CatenaFinitaCfg){.src = args->plain[at], .other = s_flags[flag], .cap = POOL_BYTES}))
        {
            flag += 1u;
        }
        if (((at + 1u) >= args->plains) || (flag == 3u))
        {
            return 0;
        }
        supplied[flag] = args->plain[at + 1u];
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (supplied[at] != EMBED_NULL)
        {
            args->names[*args->named] = supplied[at];
            *args->named += 1u;
        }
    }
    return 1;
}

// the names that `--<from> --<to> [--<part>]` gives in the `plains` words of `plain`, into `names`, with their count
// into `named`. 1, or 0 where a word does not open with `--` or the caller gives more than three
EMBED_INLINE int query_bare_names(const WriteCtx *args)
{
    for (unsigned int at = 0u; at < args->plains; at += 1u)
    {
        if ((!cellul.starts(&(CatenaFinitaCfg){.src = args->plain[at], .other = "--", .cap = POOL_BYTES})) ||
            (*args->named >= 3u))
        {
            return 0;
        }
        args->names[*args->named] = args->plain[at] + 2;
        *args->named += 1u;
    }
    return 1;
}

// whether the `named` names in `names` make a query: two or three, each with characters and no `/`, `\` or `.`, and
// three for a `dry` one
EMBED_INLINE int query_names_usable(const WriteCtx *args)
{
    const unsigned int named = *args->named;
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        if ((args->names[at][0] == '\0') ||
            (args->names[at][EMBED_CALL(text_set_table.upto, TextSetCfg, .text = args->names[at], .set = "/\\.")] !=
             '\0'))
        {
            return 0;
        }
    }
    // the readers give three names at most: the bare one refuses a fourth, and the flagged one has three flags
    return (named >= 2u) && (named <= 3u) && (!args->dry || (named == 3u)); // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
}

// each file that the `named` names in `names` and the L* query table need, where the table does not contain it. The
// code tells them after the `count` `words` of the query. 1 where none is absent, else 0 with them given
EMBED_INLINE int query_missing_reported(const WriteCtx *args)
{
    char missing_text[QUERY_LINE_MAX_LEN];
    VerbaLinea missing = {missing_text, EMBED_SIZEOF(missing_text), 0ULL};
    for (unsigned int at = 0u; at < *args->named; at += 1u)
    {
        EMBED_CALL(query_missing_files, WriteCtx, .context = args->context, .name = args->names[at],
                   .language = at < 2u, .missing = &missing);
    }
    char klq[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_table_by_name, WriteCtx, .context = args->context, .name = "Lstar.klq", .path = klq);
    if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = klq))
    {
        mmgr_line_put(&missing, (missing.at == 0ULL) ? "" : ", ");
        mmgr_line_put(&missing, QUERY_TABLE "/Lstar.klq");
    }
    if (missing.at == 0ULL)
    {
        return 1;
    }
    char command[ERR_MSG_MAX_LEN];
    VerbaLinea command_line = {command, EMBED_SIZEOF(command), 0ULL};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&command_line, (at == 0u) ? "" : " ");
        mmgr_line_put(&command_line, args->words[at]);
    }
    (void)mmgr_line_finish(&command_line);
    command_line_message_put(&(MessageCfg){.id = "write.files-not-in-tree",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"command"},
                                           .values = (const char *const[]){command},
                                           .count = 1u});
    mmgr_line_put_max(args->err_msg, missing_text, missing.at);
    return 0;
}

// The query that the words name, each checked against the files that make it whole. That is
// `--<from> --<to> [--<part>] [--dry]`, or `--from <from> --to <to> [--part <part>] [--dry]` as the window's job
// specifies it. The code answers a name that the table does not contain whole with each absent file. 1, or 0 with why
// given
int query_query_words(const QueryLoopsErrMsgContextWordsCfg *args)
{
    unsigned int *named = args->named_u32s;
    int *dry = args->dry_pointer;
    static const char *const s_usage = "query takes --<from> --<to> [--<part>] [--dry]: two languages, the part to run "
                                       "on, and dry to launch nothing";
    const char *plain[QUERY_WORDS_MAX];
    unsigned int plains = 0u;
    *dry = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--dry", .cap = POOL_BYTES}))
        {
            *dry = 1;
        }
        else if (plains < QUERY_WORDS_MAX)
        {
            plain[plains] = args->words[at];
            plains += 1u;
        }
    }
    *named = 0u;
    const int flagged =
        (plains != 0u) && ((cellul.eq(&(CatenaFinitaCfg){.src = plain[0], .other = "--from", .cap = POOL_BYTES})) ||
                           (cellul.eq(&(CatenaFinitaCfg){.src = plain[0], .other = "--to", .cap = POOL_BYTES})) ||
                           (cellul.eq(&(CatenaFinitaCfg){.src = plain[0], .other = "--part", .cap = POOL_BYTES})));
    const int read = flagged ? EMBED_CALL(query_flagged_names, WriteCtx, .plain = plain, .plains = plains,
                                          .names = args->names_characters, .named = named)
                             : EMBED_CALL(query_bare_names, WriteCtx, .plain = plain, .plains = plains,
                                          .names = args->names_characters, .named = named);
    if (!read ||
        !EMBED_CALL(query_names_usable, WriteCtx, .names = args->names_characters, .named = named, .dry = *dry))
    {
        mmgr_line_put(args->err_msg, s_usage);
        return 0;
    }
    return EMBED_CALL(query_missing_reported, WriteCtx, .context = args->context_read, .names = args->names_characters,
                      .named = named, .words = args->words, .count = args->count, .err_msg = args->err_msg);
}

int query_query_run(const QueryLoopCfg *args)
{
    QueryContext *context = args->context;
    const char *const *words = args->words;
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    const char *names[3] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    unsigned int named = 0u;
    int dry = 0;
    if (!EMBED_CALL(query_loops_err_msg_context_words.query_words, QueryLoopsErrMsgContextWordsCfg,
                    .context_read = context, .words = words, .count = count, .names_characters = names,
                    .named_u32s = &named, .dry_pointer = &dry, .err_msg = err_msg))
    {
        return -1;
    }
    char from[QUERY_PATH_MAX_LEN];
    char to[QUERY_PATH_MAX_LEN];
    VerbaLinea from_line = {from, EMBED_SIZEOF(from), 0ULL};
    mmgr_line_put(&from_line, names[0]);
    mmgr_line_put(&from_line, ".krs");
    mmgr_line_finish(&from_line);
    VerbaLinea to_line = {to, EMBED_SIZEOF(to), 0ULL};
    mmgr_line_put(&to_line, names[1]);
    mmgr_line_put(&to_line, ".krs");
    mmgr_line_finish(&to_line);
    const char *const rulesets[2] = {from, to};
    const int code = EMBED_CALL(query_loops_context_err_msg_rulesets.bridge, QueryLoopsContextErrMsgRulesetsCfg,
                                .context = context, .rulesets = rulesets, .count = 2u, .err_msg = err_msg);
    if ((code != 0) || (named < 3u))
    {
        return code;
    }
    return EMBED_CALL(query_loops_context_err_msg_part.pairs_pair, QueryLoopsContextErrMsgPartCfg, .context = context,
                      .part = names[2], .to = names[1], .dry = dry, .seed = EMBED_NULL, .trace = EMBED_NULL,
                      .err_msg = err_msg);
}
