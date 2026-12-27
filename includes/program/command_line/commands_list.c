// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// commands_list.c: the commands of the query, the one list that the command line and the window read. Each has its
// params and the words that run it. Also the dispatch of a command's name to its loop
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/system_calls/query_loops.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"

// the steps of the course by name, in order, as the window offers them to start from (course.c)
static const char *const s_course_names[QUERY_COURSE_STEPS] = {
    "vendor tables", "discover",    "turns",      "registers", "write krs",
    "stick engine",  "pairs stick", "pairs past", "costs",     "write krs"};

// the max names the bridge's folder contains whole of one set of types, and the longest one
#define QUERY_NAMES_MAX 64u

#define QUERY_NAME_MAX_LEN 64u

// What the walk for the names the folder contains whole records: the folder, the types, the names found and their count
typedef struct
{
    const char *folder;
    const char *const *types;
    unsigned int type_count;
    char (*names)[QUERY_NAME_MAX_LEN];
    unsigned int count;
} QueryNamesWalk;

static void query_names_walk(const EachNameIsFolderCfg *args)
{
    QueryNamesWalk *const walk = (QueryNamesWalk *)args->context;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    const embed_word type = cellul.len(&(CatenaFinitaCfg){.src = walk->types[0], .cap = POOL_BYTES});
    if (args->is_folder || (walk->count >= QUERY_NAMES_MAX) || (length <= (type + 1u)) ||
        (args->name[length - type - 1u] != '.') ||
        (!cellul.eq(
            &(CatenaFinitaCfg){.src = args->name + length - type, .other = walk->types[0], .cap = POOL_BYTES})) ||
        ((length - type - 1u) >= QUERY_NAME_MAX_LEN))
    {
        return;
    }
    char stem[QUERY_NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = stem, .src = args->name, .bytes = length - type - 1u});
    stem[length - type - 1u] = '\0';
    // every type of the stem a file of the folder
    for (unsigned int at = 0u; at < walk->type_count; at += 1u)
    {
        char path[QUERY_PATH_MAX_LEN];
        VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&line, walk->folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, stem);
        mmgr_line_ch(&line, '.');
        mmgr_line_put(&line, walk->types[at]);
        if ((mmgr_line_finish(&line) == 0ULL) ||
            !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
        {
            return;
        }
    }
    unsigned int at = walk->count;
    while ((at > 0u) &&
           (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = walk->names[at - 1u], .other_pointer = stem) > 0))
    {
        memor.cpy(&(MemoriaCfg){.dst = walk->names[at], .src = walk->names[at - 1u], .bytes = QUERY_NAME_MAX_LEN});
        at -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = walk->names[at], .src = stem, .bytes = QUERY_NAME_MAX_LEN});
    walk->count += 1u;
}

// Every name the table contains a file of each of `types` of, sorted, into `names`, its list into `named`: their count
unsigned int query_names_of_types(const QueryLoopsRootTypesCfg *args)
{
    char folder[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, QUERY_TABLE);
    QueryNamesWalk walk = {folder, args->types, args->type_count, args->names, 0u};
    if (mmgr_line_finish(&line) != 0ULL)
    {
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder,
                   .each = query_names_walk, .context_bytess = &walk);
    }
    for (unsigned int at = 0u; at < walk.count; at += 1u)
    {
        args->named[at] = args->names[at];
    }
    return walk.count;
}

static char s_languages[QUERY_NAMES_MAX][QUERY_NAME_MAX_LEN];
static const char *s_language[QUERY_NAMES_MAX];
static char s_parts[QUERY_NAMES_MAX][QUERY_NAME_MAX_LEN];
static const char *s_part[QUERY_NAMES_MAX];

static const char *const s_leave_choices[] = {"all", "none"};
static const char *const s_dry_choices[] = {"dry"};
static const char *const s_learn_steps[] = {"discover", "seed",  "turns",  "registers", "costs",     "stale", "late",
                                            "branch",   "reach", "rounds", "dry",       "enumerate", "clock"};
static const char *const s_writers[] = {"bridge", "krs", "gsm"};
static const char *const s_pairs_modes[] = {"frame", "fixed", "pair",  "cost",          "stall", "register",
                                            "past",  "queue", "curve", "text_identity", "stick", "writings"};
static const char *const s_stick_what[] = {"vendor", "engine", "read"};

#define QUERY_COUNT(list_) ((unsigned int)(EMBED_SIZEOF(list_) / EMBED_SIZEOF((list_)[0])))

static QueryParam s_course_params[2];
static const QueryParam s_tables_params[] = {{"architectures", "words", EMBED_NULL, 0u, 0},
                                             {"leave", "choice", s_leave_choices, 2u, 0}};
static const QueryParam s_decode_params[] = {{"words", "words", EMBED_NULL, 0u, 0}};
static QueryParam s_query_params[5];
static const QueryParam s_learn_params[] = {{"step", "choice", s_learn_steps, QUERY_COUNT(s_learn_steps), 1},
                                            {"word", "word", EMBED_NULL, 0u, 0},
                                            {"base", "word", EMBED_NULL, 0u, 0},
                                            {"leave", "choice", s_leave_choices, 2u, 0}};
static const QueryParam s_cross_params[] = {{"base", "word", EMBED_NULL, 0u, 0},
                                            {"leave", "choice", s_leave_choices, 2u, 0}};
static const QueryParam s_write_params[] = {{"writer", "choice", s_writers, 3u, 1},
                                            {"rulesets", "words", EMBED_NULL, 0u, 0},
                                            {"leave", "choice", s_leave_choices, 2u, 0}};
static QueryParam s_pairs_params[9];
static const QueryParam s_stick_params[] = {{"what", "choice", s_stick_what, 3u, 0},
                                            {"words", "words", EMBED_NULL, 0u, 0},
                                            {"leave", "choice", s_leave_choices, 2u, 0}};

static const QueryWord s_course_words[] = {{QUERY_WORD_LITERAL, "course", EMBED_NULL, EMBED_NULL},
                                           {QUERY_WORD_FLAG, "--from", "from", EMBED_NULL},
                                           {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_tables_words[] = {{QUERY_WORD_LITERAL, "tables", EMBED_NULL, EMBED_NULL},
                                           {QUERY_WORD_WORDS, "architectures", EMBED_NULL, EMBED_NULL},
                                           {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_decode_words[] = {{QUERY_WORD_LITERAL, "decode", EMBED_NULL, EMBED_NULL},
                                           {QUERY_WORD_WORDS, "words", EMBED_NULL, EMBED_NULL}};
static const QueryWord s_query_words[] = {{QUERY_WORD_LITERAL, "query", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--from", "from", EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--to", "to", EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--part", "part", EMBED_NULL},
                                          {QUERY_WORD_WHEN, "dry", "dry", "--dry"},
                                          {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_learn_words[] = {{QUERY_WORD_LITERAL, "learn", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_VALUE, "step", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_VALUE, "word", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--base", "base", EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_cross_words[] = {{QUERY_WORD_LITERAL, "cross", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--base", "base", EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_write_words[] = {{QUERY_WORD_LITERAL, "write", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_VALUE, "writer", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_WORDS, "rulesets", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_pairs_words[] = {
    {QUERY_WORD_LITERAL, "pairs", EMBED_NULL, EMBED_NULL}, {QUERY_WORD_VALUE, "mode", EMBED_NULL, EMBED_NULL},
    {QUERY_WORD_WORDS, "words", EMBED_NULL, EMBED_NULL},   {QUERY_WORD_FLAG, "--part", "part", EMBED_NULL},
    {QUERY_WORD_FLAG, "--to", "to", EMBED_NULL},           {QUERY_WORD_WHEN, "dry", "dry", "--dry"},
    {QUERY_WORD_FLAG, "--seed", "seed", EMBED_NULL},       {QUERY_WORD_FLAG, "--trace", "trace", EMBED_NULL},
    {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_stick_words[] = {{QUERY_WORD_LITERAL, "stick", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_VALUE, "what", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_WORDS, "words", EMBED_NULL, EMBED_NULL},
                                          {QUERY_WORD_FLAG, "--leave", "leave", EMBED_NULL}};
static const QueryWord s_retention_words[] = {{QUERY_WORD_LITERAL, "retention", EMBED_NULL, EMBED_NULL}};
static const QueryWord s_sweep_words[] = {{QUERY_WORD_LITERAL, "sweep", EMBED_NULL, EMBED_NULL}};

static QueryCommand s_commands[11];

unsigned int query_commands(const QueryCfg *args)
{
    const QueryCommand **commands = args->commands;
    static const char *const s_language_types[] = {"klm", "krs"};
    static const char *const s_part_types[] = {"khw", "kqr", "ksc"};
    const unsigned int languages =
        EMBED_CALL(query_loops_root_types.whole, QueryLoopsRootTypesCfg, .root = args->root, .types = s_language_types,
                   .type_count = 2u, .names = s_languages, .named = s_language);
    const unsigned int parts = EMBED_CALL(query_loops_root_types.whole, QueryLoopsRootTypesCfg, .root = args->root,
                                          .types = s_part_types, .type_count = 3u, .names = s_parts, .named = s_part);
    s_course_params[0] = (QueryParam){"from", "choice", s_course_names, QUERY_COURSE_STEPS, 0};
    s_course_params[1] = (QueryParam){"leave", "choice", s_leave_choices, 2u, 0};
    s_query_params[0] = (QueryParam){"from", "choice", s_language, languages, 1};
    s_query_params[1] = (QueryParam){"to", "choice", s_language, languages, 1};
    s_query_params[2] = (QueryParam){"part", "choice", s_part, parts, 0};
    s_query_params[3] = (QueryParam){"dry", "choice", s_dry_choices, 1u, 0};
    s_query_params[4] = (QueryParam){"leave", "choice", s_leave_choices, 2u, 0};
    s_pairs_params[0] = (QueryParam){"mode", "choice", s_pairs_modes, QUERY_COUNT(s_pairs_modes), 1};
    s_pairs_params[1] = (QueryParam){"words", "words", EMBED_NULL, 0u, 0};
    s_pairs_params[2] = (QueryParam){"part", "choice", s_part, parts, 0};
    s_pairs_params[3] = (QueryParam){"to", "choice", s_language, languages, 0};
    s_pairs_params[4] = (QueryParam){"dry", "choice", s_dry_choices, 1u, 0};
    s_pairs_params[5] = (QueryParam){"seed", "word", EMBED_NULL, 0u, 0};
    s_pairs_params[6] = (QueryParam){"trace", "word", EMBED_NULL, 0u, 0};
    s_pairs_params[7] = (QueryParam){"leave", "choice", s_leave_choices, 2u, 0};
    s_commands[0] = (QueryCommand){"course",
                                   "protocol",
                                   "the whole protocol in order: vendor tables, discover, turns, registers, write krs, "
                                   "stick engine, pairs stick, pairs past, costs, write krs",
                                   s_course_params,
                                   2u,
                                   s_course_words,
                                   QUERY_COUNT(s_course_words)};
    s_commands[1] = (QueryCommand){"tables",
                                   "tables",
                                   "the vendor's tables, the instruction set and the latencies of every architecture, "
                                   "pulled off its disassembler; `read <arch> [--bank <size>] <low> <high>...` names "
                                   "each encoding's class and its constant read, `fields <arch>` the constant address "
                                   "spans",
                                   s_tables_params,
                                   QUERY_COUNT(s_tables_params),
                                   s_tables_words,
                                   QUERY_COUNT(s_tables_words)};
    s_commands[2] = (QueryCommand){"decode",
                                   "decode",
                                   "a run's table or blob printed through the decoder: --table <table> <run.qry>, or "
                                   "--blob <name> <run.qry>",
                                   s_decode_params,
                                   QUERY_COUNT(s_decode_params),
                                   s_decode_words,
                                   QUERY_COUNT(s_decode_words)};
    s_commands[3] =
        (QueryCommand){"query",
                       "query",
                       "the bridge written over the two languages' rulesets, then its pairs put to the part "
                       "where one is chosen",
                       s_query_params,
                       5u,
                       s_query_words,
                       QUERY_COUNT(s_query_words)};
    s_commands[4] = (QueryCommand){
        "learn",
        "learn",
        "a part pass: discover, seed, turns, registers, costs, stale, late or branch through the airlock, or "
        "rounds, dry or enumerate",
        s_learn_params,
        QUERY_COUNT(s_learn_params),
        s_learn_words,
        QUERY_COUNT(s_learn_words)};
    s_commands[5] = (QueryCommand){"cross",
                                   "cross",
                                   "the cross alone over the latest listed questions, reaching no part",
                                   s_cross_params,
                                   QUERY_COUNT(s_cross_params),
                                   s_cross_words,
                                   QUERY_COUNT(s_cross_words)};
    s_commands[6] = (QueryCommand){"write",
                                   "write",
                                   "the writers: the bridge over rulesets, the part's krs, or its gsm",
                                   s_write_params,
                                   QUERY_COUNT(s_write_params),
                                   s_write_words,
                                   QUERY_COUNT(s_write_words)};
    s_commands[7] = (QueryCommand){"pairs",
                                   "pairs",
                                   "the bridge's pairs put to the part, and the other modes of orior_klq_identity",
                                   s_pairs_params,
                                   8u,
                                   s_pairs_words,
                                   QUERY_COUNT(s_pairs_words)};
    s_commands[8] =
        (QueryCommand){"stick",
                       "stick",
                       "the vendor's reading of the stick, the engine's stick checked against it, or the read "
                       "with its words",
                       s_stick_params,
                       QUERY_COUNT(s_stick_params),
                       s_stick_words,
                       QUERY_COUNT(s_stick_words)};
    s_commands[9] = (QueryCommand){"retention",
                                   "retention",
                                   "the runs of the tree retained while the host is idle",
                                   EMBED_NULL,
                                   0u,
                                   s_retention_words,
                                   QUERY_COUNT(s_retention_words)};
    s_commands[10] =
        (QueryCommand){"sweep",
                       "sweep",
                       "the host swept: the writer's and the file window's sizes timed, and platform_host.h and "
                       "files_host.js written from the sweeps' median",
                       EMBED_NULL,
                       0u,
                       s_sweep_words,
                       QUERY_COUNT(s_sweep_words)};
    *commands = s_commands;
    return 11u;
}

int query_loop_run(const QueryLoopsContextErrMsgNameCfg *args)
{
    QueryContext *context = args->context;
    const char *name = args->name;
    const char *const *words = args->words;
    unsigned int count = args->count;
    static const struct
    {
        const char *name;
        int (*loop)(const QueryLoopCfg *args);
    } s_loops[11] = {{"course", query_course_run},       {"tables", query_tables_run}, {"decode", query_decode_run},
                     {"learn", query_learn_run},         {"cross", query_cross_run},   {"write", query_write_run},
                     {"query", query_query_run},         {"pairs", query_pairs_run},   {"stick", query_stick_run},
                     {"retention", query_retention_run}, {"sweep", query_sweep_run}};
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_loops[at].name, .other = name, .cap = POOL_BYTES}))
        {
            return EMBED_CALL(s_loops[at].loop, QueryLoopCfg, .context = context, .words = words, .count = count,
                              .err_msg = args->err_msg);
        }
    }
    mmgr_line_put(args->err_msg, command_line_message("query.usage"));
    return -1;
}
