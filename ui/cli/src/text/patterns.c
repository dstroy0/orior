// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// patterns.c: the patterns of a part read from their lines, and matched against a path. Also written as git's
// pathspecs, and stored for each part of the window
#include "patterns.h"
#include "../../../../includes/regexp/regexp.h"
#include "../command_line/job_ring.h"
#include "text.h"

// the patterns of each part, 1 in `s_created` where the call set them, each read and set in a job of the patterns ring
static CliPatterns s_set[CLI_PARTS];
static int s_created[CLI_PARTS];
static CliJobRing s_patterns_jobs = CLI_JOB_RING_INIT(s_patterns_jobs);

// `run` with `context` run as one job of the patterns ring
static void patterns_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_patterns_jobs, run, context);
}

typedef struct
{
    unsigned int character;
    char character_character;
    const unsigned int *pattern_u32s;
    unsigned long long pattern_length;
    const unsigned int *path;
    unsigned long long length;
    const CliPatterns *patterns;
    const CliPattern *pattern;
    int dir;
    CliPatterns *patterns_out;
    const char *from;
    const char *to;
    int include;
    const char *line;
    unsigned long long size;
    const char *path_text;
    unsigned int *characters;
    const char *magic;
    CliWords *words;
    const CliPatterns *one;
    const CliPattern *list;
    const CliPatterns *other;
    const CliPattern *other_list;
    unsigned int count;
} PatternsCtx;
// A character as a pattern compares it: whatever its case where the system folds a path's case, as it is elsewhere
EMBED_INLINE unsigned int cli_fold(const PatternsCtx *args)
{
    unsigned int character = args->character;
    return g_cli_system_facts.case_folded ? EMBED_CALL(regexp_character.lower, RegexpLetterCfg, .character = character)
                                          : character;
}

// whether a byte is one of ASCII's spaces
EMBED_INLINE int cli_is_space(const PatternsCtx *args)
{
    return (args->character_character == ' ') ||
           ((args->character_character >= '\t') && (args->character_character <= '\r'));
}

// whether the glob names the path from its first character to its last
static int cli_glob(const PatternsCtx *args)
{
    if (args->pattern_length == 0ULL)
    {
        return args->length == 0ULL;
    }
    if ((args->pattern_length >= 3ULL) && (args->pattern_u32s[0] == '*') && (args->pattern_u32s[1] == '*') &&
        (args->pattern_u32s[2] == '/'))
    {
        if (EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = args->pattern_u32s + 3u,
                       .pattern_length = args->pattern_length - 3ULL, .path = args->path, .length = args->length))
        {
            return 1;
        }
        for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
        {
            if ((args->path[at] == '/') && EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = args->pattern_u32s + 3u,
                                                      .pattern_length = args->pattern_length - 3ULL,
                                                      .path = args->path + at + 1u, .length = args->length - at - 1ULL))
            {
                return 1;
            }
        }
        return 0;
    }
    if ((args->pattern_length >= 2ULL) && (args->pattern_u32s[0] == '*') && (args->pattern_u32s[1] == '*'))
    {
        for (unsigned long long at = 0ULL; at <= args->length; at += 1ULL)
        {
            if (EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = args->pattern_u32s + 2u,
                           .pattern_length = args->pattern_length - 2ULL, .path = args->path + at,
                           .length = args->length - at))
            {
                return 1;
            }
        }
        return 0;
    }
    if (args->pattern_u32s[0] == '*')
    {
        unsigned long long name = 0ULL;
        while ((name < args->length) && (args->path[name] != '/'))
        {
            name += 1ULL;
        }
        for (unsigned long long at = 0ULL; at <= name; at += 1ULL)
        {
            if (EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = args->pattern_u32s + 1u,
                           .pattern_length = args->pattern_length - 1ULL, .path = args->path + at,
                           .length = args->length - at))
            {
                return 1;
            }
        }
        return 0;
    }
    if (args->pattern_u32s[0] == '?')
    {
        return (args->length != 0ULL) && (args->path[0] != '/') &&
               EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = args->pattern_u32s + 1u,
                          .pattern_length = args->pattern_length - 1ULL, .path = args->path + 1u,
                          .length = args->length - 1ULL);
    }
    return (args->length != 0ULL) && (args->path[0] == args->pattern_u32s[0]) &&
           EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = args->pattern_u32s + 1u,
                      .pattern_length = args->pattern_length - 1ULL, .path = args->path + 1u,
                      .length = args->length - 1ULL);
}

// whether the pattern names the path, or a folder it is in; the path's characters folded as a pattern compares them
EMBED_INLINE int cli_hits(const PatternsCtx *args)
{
    const unsigned int *const glob = args->patterns->characters + args->pattern->first;
    for (unsigned long long end = 0ULL; end < args->length; end += 1ULL)
    {
        if ((args->path[end] == '/') &&
            EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = glob, .pattern_length = args->pattern->length,
                       .path = args->path, .length = end))
        {
            return 1;
        }
    }
    return (args->dir || !args->pattern->folders) &&
           EMBED_CALL(cli_glob, PatternsCtx, .pattern_u32s = glob, .pattern_length = args->pattern->length,
                      .path = args->path, .length = args->length);
}

// One pattern's line read into the patterns that hide or those that include. The call trims it, leaves off a `./`
// before it, and lets a `/` at its end name only folders. It puts `**/` before one that has no `/` of its own. An empty
// one names nothing
EMBED_INLINE void cli_pattern_read(const PatternsCtx *args)
{
    const char *from = args->from;
    const char *to = args->to;
    while ((from < to) && EMBED_CALL(cli_is_space, PatternsCtx, .character_character = from[0]))
    {
        from += 1;
    }
    while ((to > from) && EMBED_CALL(cli_is_space, PatternsCtx, .character_character = to[-1]))
    {
        to -= 1;
    }
    from += (((to - from) >= 2) && (from[0] == '.') && (from[1] == '/')) ? 2 : 0;
    const int folders = (to > from) && (to[-1] == '/');
    to = from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = from,
                           .at = (unsigned long long)(to - from), .set = "/");
    if (from == to)
    {
        return;
    }
    int slashed = 0;
    slashed = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = from, .at = 0ULL,
                         .size = (unsigned long long)(to - from), .set = "/") < (unsigned long long)(to - from);
    from += slashed ? EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = from, .at = 0ULL,
                                 .size = (unsigned long long)(to - from), .set = "/")
                    : 0ULL;
    unsigned int *const count = args->include ? &args->patterns_out->includes : &args->patterns_out->hides;
    CliPattern *const list = args->include ? args->patterns_out->include : args->patterns_out->hide;
    const unsigned int first = args->patterns_out->used;
    const unsigned long long capacity = CLI_PATTERN_CHARACTERS - first;
    unsigned long long length = 0ULL;
    static const unsigned int s_anywhere[3] = {'*', '*', '/'};
    if (!slashed && (capacity >= 3ULL))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->patterns_out->characters + first, .src = s_anywhere, .bytes = sizeof(s_anywhere)});
        length = 3ULL;
    }
    length +=
        EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = from, .size = (unsigned long long)(to - from),
                   .characters = args->patterns_out->characters + first + length, .capacity_u64 = capacity - length);
    if ((*count >= CLI_PATTERNS_MAX) || (capacity < 3ULL))
    {
        return;
    }
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        args->patterns_out->characters[first + at] =
            EMBED_CALL(cli_fold, PatternsCtx, .character = args->patterns_out->characters[first + at]);
    }
    // the length is below CLI_PATTERN_CHARACTERS, which an unsigned int counts
    const CliPattern pattern = {first, (unsigned int)length, folders};
    list[*count] = pattern;
    *count += 1u;
    args->patterns_out->used = first + (unsigned int)length;
}

// one line of the patterns read: trimmed, and nothing where it is empty or starts with `#`. A pattern that includes,
// where it starts with `!`
EMBED_INLINE void cli_line_read(const PatternsCtx *args)
{
    const char *from = args->line;
    const char *to = args->line + args->size;
    while ((from < to) && EMBED_CALL(cli_is_space, PatternsCtx, .character_character = from[0]))
    {
        from += 1;
    }
    while ((to > from) && EMBED_CALL(cli_is_space, PatternsCtx, .character_character = to[-1]))
    {
        to -= 1;
    }
    if ((from == to) || (from[0] == '#'))
    {
        return;
    }
    const int include = from[0] == '!';
    EMBED_CALL(cli_pattern_read, PatternsCtx, .patterns_out = args->patterns_out, .from = from + (include ? 1 : 0),
               .to = to, .include = include);
}

void cli_patterns_read(const CliPatternsLinesCfg *args)
{
    args->patterns_out->hides = 0u;
    args->patterns_out->includes = 0u;
    args->patterns_out->used = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(cli_line_read, PatternsCtx, .patterns_out = args->patterns_out, .line = args->lines[at],
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->lines[at], .cap = CLI_POOL_BYTES}));
    }
}

// one line of a set read, `size` bytes of `line`: trimmed, and nothing where it is empty or starts with `#`. The call
// turns it about: one that takes out is a pattern that hides, and one that matches includes
EMBED_INLINE void cli_set_line_read(const PatternsCtx *args)
{
    const char *from = args->line;
    const char *to = args->line + args->size;
    while ((from < to) && EMBED_CALL(cli_is_space, PatternsCtx, .character_character = from[0]))
    {
        from += 1;
    }
    while ((to > from) && EMBED_CALL(cli_is_space, PatternsCtx, .character_character = to[-1]))
    {
        to -= 1;
    }
    if ((from == to) || (from[0] == '#'))
    {
        return;
    }
    char flipped[CLI_PATH_MAX_LEN];
    VerbaLinea line = {flipped, sizeof(flipped), 0ULL};
    if (from[0] != '!')
    {
        mmgr_line_ch(&line, '!');
    }
    mmgr_line_put_n(&line, from + ((from[0] == '!') ? 1 : 0),
                    (unsigned long long)(to - from) - ((from[0] == '!') ? 1ULL : 0ULL));
    const unsigned long long length = mmgr_line_ok(&line) ? line.at : 0ULL;
    mmgr_line_finish(&line);
    EMBED_CALL(cli_line_read, PatternsCtx, .patterns_out = args->patterns_out, .line = flipped, .size = length);
}

void cli_patterns_read_set(const CliPatternsLinesCfg *args)
{
    args->patterns_out->hides = 0u;
    args->patterns_out->includes = 0u;
    args->patterns_out->used = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(cli_set_line_read, PatternsCtx, .patterns_out = args->patterns_out, .line = args->lines[at],
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->lines[at], .cap = CLI_POOL_BYTES}));
    }
}

void cli_patterns_read_set_text(const CliPatternsTextCfg *args)
{
    args->patterns_out->hides = 0u;
    args->patterns_out->includes = 0u;
    args->patterns_out->used = 0u;
    // each line to its newline, found a word at a time, and the last to the text's end
    unsigned long long from = 0ULL;
    while (from <= args->size)
    {
        const unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                 .text = args->text, .at = from, .size = args->size, .set = "\n");
        EMBED_CALL(cli_set_line_read, PatternsCtx, .patterns_out = args->patterns_out, .line = args->text + from,
                   .size = at - from);
        from = at + 1ULL;
    }
}

int cli_patterns_empty(const CliPatternsCfg *args)
{
    return (args->patterns->hides == 0u) && (args->patterns->includes == 0u);
}

int cli_patterns_include_only(const CliPatternsCfg *args)
{
    return args->patterns->includes != 0u;
}

// the path's characters, each folded as a pattern compares it, into `characters`, sized for CLI_PATH_MAX_LEN: their
// count
EMBED_INLINE unsigned long long cli_path_characters(const PatternsCtx *args)
{
    unsigned int *characters = args->characters;
    const unsigned long long length =
        EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->path_text,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->path_text, .cap = CLI_POOL_BYTES}),
                   .characters = characters, .capacity_u64 = CLI_PATH_MAX_LEN);
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        characters[at] = EMBED_CALL(cli_fold, PatternsCtx, .character = characters[at]);
    }
    return length;
}

int cli_patterns_hides(const CliPatternsPathCfg *args)
{
    unsigned int characters[CLI_PATH_MAX_LEN];
    const unsigned long long length =
        EMBED_CALL(cli_path_characters, PatternsCtx, .path_text = args->path, .characters = characters);
    for (unsigned int at = 0u; at < args->patterns->hides; at += 1u)
    {
        if (EMBED_CALL(cli_hits, PatternsCtx, .patterns = args->patterns, .pattern = &args->patterns->hide[at],
                       .path = characters, .length = length, .dir = args->dir))
        {
            return 1;
        }
    }
    if (args->dir || (args->patterns->includes == 0u))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->patterns->includes; at += 1u)
    {
        if (EMBED_CALL(cli_hits, PatternsCtx, .patterns = args->patterns, .pattern = &args->patterns->include[at],
                       .path = characters, .length = length, .dir = 0))
        {
            return 0;
        }
    }
    return 1;
}

int cli_patterns_include_folder(const CliPatternsPathCfg *args)
{
    unsigned int characters[CLI_PATH_MAX_LEN];
    const unsigned long long length =
        EMBED_CALL(cli_path_characters, PatternsCtx, .path_text = args->path, .characters = characters);
    for (unsigned int at = 0u; at < args->patterns->includes; at += 1u)
    {
        if (EMBED_CALL(cli_hits, PatternsCtx, .patterns = args->patterns, .pattern = &args->patterns->include[at],
                       .path = characters, .length = length, .dir = 1))
        {
            return 1;
        }
    }
    return 0;
}

// one pattern as git's pathspecs: the path itself and everything in it, under `magic`
EMBED_INLINE void cli_pattern_specs(const PatternsCtx *args)
{
    CliWords *words = args->words;
    const char *const character_case = g_cli_system_facts.case_folded ? ",icase" : "";
    char spec[CLI_PATH_MAX_LEN];
    for (int inside = args->pattern->folders ? 1 : 0; inside < 2; inside += 1)
    {
        VerbaLinea line = {spec, sizeof(spec), 0ULL};
        mmgr_line_put(&line, ":(");
        mmgr_line_put(&line, args->magic);
        mmgr_line_put(&line, "glob");
        mmgr_line_put(&line, character_case);
        mmgr_line_ch(&line, ')');
        for (unsigned int at = 0u; at < args->pattern->length; at += 1u)
        {
            EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line,
                       .character = args->patterns->characters[args->pattern->first + at]);
        }
        if (inside)
        {
            mmgr_line_put(&line, "/**");
        }
        words->full = words->full || !mmgr_line_ok(&line);
        mmgr_line_finish(&line);
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = words,
                   .word_text = spec);
    }
}

void cli_patterns_include_specs(const CliPatternsCfg *args)
{
    for (unsigned int at = 0u; at < args->patterns->includes; at += 1u)
    {
        EMBED_CALL(cli_pattern_specs, PatternsCtx, .patterns = args->patterns, .pattern = &args->patterns->include[at],
                   .magic = "", .words = args->words);
    }
}

void cli_patterns_hidden_specs(const CliPatternsCfg *args)
{
    for (unsigned int at = 0u; at < args->patterns->hides; at += 1u)
    {
        EMBED_CALL(cli_pattern_specs, PatternsCtx, .patterns = args->patterns, .pattern = &args->patterns->hide[at],
                   .magic = "exclude,", .words = args->words);
    }
}

void cli_patterns_pathspecs(const CliPatternsCfg *args)
{
    if (args->patterns->includes == 0u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = args->words,
                   .word_text = ".");
    }
    cli_patterns.include_specs(args);
    cli_patterns.hidden_specs(args);
}

// whether two lists of patterns name the same, pattern by pattern
EMBED_INLINE int cli_same_list(const PatternsCtx *args)
{
    const CliPatterns *other = args->other;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if ((args->list[at].folders != args->other_list[at].folders) ||
            (args->list[at].length != args->other_list[at].length) ||
            (memor.cmp(&(MemoriaCfg){.src = args->one->characters + args->list[at].first,
                                     .other = other->characters + args->other_list[at].first,
                                     .bytes = args->list[at].length * sizeof(unsigned int)}) != 0))
        {
            return 0;
        }
    }
    return 1;
}

static int cli_patterns_set_run(const CliPatternsLinesCountCfg *args)
{
    // the patterns read, in a cell of the temporary tier of the set. A set that the cells cannot meet changes nothing
    CliPatterns *const read = g_platform_guard->temporary_buf_alloc(sizeof(*read), g_cli_text_owner);
    if (read == NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_patterns_lines.read, CliPatternsLinesCfg, .lines = args->lines, .count = args->count,
               .patterns_out = read);
    CliPatterns *const set_at = &s_set[args->part];
    const int same = s_created[args->part] && (set_at->hides == read->hides) && (set_at->includes == read->includes) &&
                     EMBED_CALL(cli_same_list, PatternsCtx, .one = set_at, .list = set_at->hide, .other = read,
                                .other_list = read->hide, .count = read->hides) &&
                     EMBED_CALL(cli_same_list, PatternsCtx, .one = set_at, .list = set_at->include, .other = read,
                                .other_list = read->include, .count = read->includes);
    memor.cpy(&(MemoriaCfg){.dst = set_at, .src = read, .bytes = sizeof(*read)});
    s_created[args->part] = 1;
    g_platform_guard->persistent_buf_release(read, g_cli_text_owner);
    return !same;
}

// One call of cli_patterns_set as a job of the patterns: its arguments, and its result as the job ends
typedef struct
{
    const CliPatternsLinesCountCfg *args;
    int result;
} CliPatternsJobPatternsSet;

// the job of cli_patterns_set, run by the thread that holds the claim of the patterns
static void cli_patterns_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPatternsJobPatternsSet *const call = (CliPatternsJobPatternsSet *)context;
    call->result = cli_patterns_set_run(call->args);
}

int cli_patterns_set(const CliPatternsLinesCountCfg *args)
{
    CliPatternsJobPatternsSet call = {args, 0};
    patterns_run(cli_patterns_set_job, &call);
    return call.result;
}

static void cli_patterns_get_run(const CliPatternsPartCfg *args)
{
    if (s_created[args->part])
    {
        memor.cpy(
            &(MemoriaCfg){.dst = args->patterns_out, .src = &s_set[args->part], .bytes = sizeof(*args->patterns_out)});
    }
    else
    {
        args->patterns_out->hides = 0u;
        args->patterns_out->includes = 0u;
        args->patterns_out->used = 0u;
    }
}

// One call of cli_patterns_get as a job of the patterns: its arguments, and its result as the job ends
typedef struct
{
    const CliPatternsPartCfg *args;
} CliPatternsJobPatternsGet;

// the job of cli_patterns_get, run by the thread that holds the claim of the patterns
static void cli_patterns_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliPatternsJobPatternsGet *const call = (CliPatternsJobPatternsGet *)context;
    cli_patterns_get_run(call->args);
}

void cli_patterns_get(const CliPatternsPartCfg *args)
{
    CliPatternsJobPatternsGet call = {args};
    patterns_run(cli_patterns_get_job, &call);
}
