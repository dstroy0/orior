// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// trust_code.c: the files of a tree that run as code as its tools read it, kept a while. Also the words that git starts
// with where a tree's hook is off
#include "../../../../includes/pool/pool.h"
#include "../editor/files.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "trust_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// the configurations Prettier and ESLint run as code
static const char *const s_prettier[6] = {".prettierrc.js",     ".prettierrc.cjs",     ".prettierrc.mjs",
                                          "prettier.config.js", "prettier.config.cjs", "prettier.config.mjs"};

static const char *const s_eslint[5] = {".eslintrc.js", ".eslintrc.cjs", "eslint.config.js", "eslint.config.cjs",
                                        "eslint.config.mjs"};

// how long the cache keeps a tree's code found before the next look through the tree, in milliseconds
#define CLI_TRUST_FOUND_FOR 10000ULL

// the max trees the cache keeps the code found of, and the bytes the paths of a tree's code take
#define CLI_TRUST_TREES 8u
#define CLI_TRUST_PATHS_CAPACITY (1ULL << 20u)

// The code found in a tree looked through, and when. Its paths are in a movable cell of their bytes, with how many
// bytes and how many paths
typedef struct
{
    char tree[CLI_PATH_MAX_LEN];
    unsigned long long when;
    const CarcerMovableEntry *paths;
    unsigned long long size;
    unsigned int count;
    int has;
} CliTrustFound;

static CliTrustFound s_found[CLI_TRUST_TREES];

typedef struct
{
    const char *paths;
    unsigned long long size;
    unsigned int count;
    CliTrustCode *code;
    const char *text;
    unsigned long long length;
    const char *word_text;
    const char **from;
    const char **to;
    const char *folder;
    const char *name;
    const char *const *names;
    CliTrustFound *one;
} TrustCodeCtx;

// the cached paths of `one` let go
static void trust_found_let(const TrustCodeCtx *args)
{
    (void)g_platform_guard->movable_buf_release(args->one->paths, g_cli_trust_owner);
    args->one->paths = NULL;
    args->one->size = 0ULL;
    args->one->count = 0u;
}

void cli_trust_forget(void)
{
    for (unsigned int at = 0u; at < CLI_TRUST_TREES; at += 1u)
    {
        s_found[at].has = 0;
        EMBED_CALL(trust_found_let, TrustCodeCtx, .one = &s_found[at]);
    }
}

// `count` paths, `size` bytes of them at `paths`, copied into `code`, a cell of the temporary tier where there are
// any. The cell is the caller's for its one call. Returns 1, or 0 with none into `code` where the cellblock cannot
// meet them
EMBED_INLINE int cli_code_copy(const TrustCodeCtx *args)
{
    const char *paths = args->paths;
    unsigned long long size = args->size;
    unsigned int count = args->count;
    CliTrustCode *code = args->code;
    *code = (CliTrustCode){NULL, 0ULL, 0u};
    if (count == 0u)
    {
        return 1;
    }
    code->paths = g_platform_guard->temporary_buf_alloc(size, g_cli_trust_owner);
    if (code->paths == NULL)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = code->paths, .src = paths, .bytes = (embed_word)size});
    code->size = size;
    code->count = count;
    return 1;
}

// whether `length` bytes at `text` are `word` without regard to ASCII case
EMBED_INLINE int cli_same_word(const TrustCodeCtx *args)
{
    if (args->length != cellul.len(&(CatenaFinitaCfg){.src = args->word_text, .cap = CLI_POOL_BYTES}))
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < args->length; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        const char one = (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)args->text[at]}))
                             ? (char)(args->text[at] + ('a' - 'A'))
                             : args->text[at];
        if (one != args->word_text[at])
        {
            return 0;
        }
    }
    return 1;
}

// the bytes from `*from` to `*to` with the whitespace at either end left off
EMBED_INLINE void cli_trim(const TrustCodeCtx *args)
{
    const char **from = args->from;
    const char **to = args->to;
    *from += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = *from, .at = 0ULL,
                        .size = (unsigned long long)(*to - *from), .set = CLI_TEXT_WHITE);
    *to = *from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = *from,
                             .at = (unsigned long long)(*to - *from), .set = CLI_TEXT_WHITE);
}

int cli_trust_names_a_hook(const CliTrustCfg *args)
{
    static const char *const s_none[9] = {"", "true", "false", "yes", "no", "on", "off", "1", "0"};
    int in_core = 0;
    const char *line = args->config;
    while (line[0] != '\0')
    {
        const char *end = line;
        end += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = end, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = CLI_POOL_BYTES}), .set = "\n");
        const char *const next = (end[0] != '\0') ? (end + 1) : end;
        const char *from = line;
        const char *to = end;
        EMBED_CALL(cli_trim, TrustCodeCtx, .from = &from, .to = &to);
        line = next;
        if ((from < to) && (from[0] == '['))
        {
            from += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = from, .at = 0ULL,
                               .size = (unsigned long long)(to - from), .set = "[");
            to = from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = from,
                                   .at = (unsigned long long)(to - from), .set = "]");
            EMBED_CALL(cli_trim, TrustCodeCtx, .from = &from, .to = &to);
            in_core = EMBED_CALL(cli_same_word, TrustCodeCtx, .text = from, .length = (unsigned long long)(to - from),
                                 .word_text = "core");
            continue;
        }
        const char *equals = from;
        equals += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = equals, .at = 0ULL,
                             .size = (unsigned long long)(to - equals), .set = "=");
        if (!in_core || (equals == to))
        {
            continue;
        }
        const char *name_to = equals;
        const char *name_from = from;
        EMBED_CALL(cli_trim, TrustCodeCtx, .from = &name_from, .to = &name_to);
        const char *value_from = equals + 1;
        const char *value_to = to;
        EMBED_CALL(cli_trim, TrustCodeCtx, .from = &value_from, .to = &value_to);
        value_from += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = value_from,
                                 .at = 0ULL, .size = (unsigned long long)(value_to - value_from), .set = "\"");
        value_to =
            value_from + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = value_from,
                                    .at = (unsigned long long)(value_to - value_from), .set = "\"");
        if (!EMBED_CALL(cli_same_word, TrustCodeCtx, .text = name_from,
                        .length = (unsigned long long)(name_to - name_from), .word_text = "fsmonitor"))
        {
            continue;
        }
        int none = 0;
        {
            unsigned int at = 0u;
            while (!none && (at < 9u))
            {
                none = EMBED_CALL(cli_same_word, TrustCodeCtx, .text = value_from,
                                  .length = (unsigned long long)(value_to - value_from), .word_text = s_none[at]);
                at += 1u;
            }
        }
        if (!none)
        {
            return 1;
        }
    }
    return 0;
}

// The file `name` under `folder` read whole, a zero after it, into a cell of its size. The caller gives it back with
// g_platform_guard->buf_release. Returns the cell, or NULL where the read fails or the cellblock cannot meet
// it
EMBED_INLINE char *cli_read_in(const TrustCodeCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = (mmgr_line_finish(&line) != 0ULL)
                                           ? EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                        .size_pointer = &size, .owner = g_cli_trust_owner)
                                           : NULL;
    char *const text = (bytes != NULL) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_trust_owner) : NULL;
    if (text != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = text, .src = bytes, .bytes = (embed_word)size});
        text[size] = '\0';
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_trust_owner);
    return text;
}

// whether `text` contains a line that is `proc-macro=true` with its spaces left out
EMBED_INLINE int cli_proc_macro(const TrustCodeCtx *args)
{
    const char *text = args->text;
    const char *at = text;
    while (at[0] != '\0')
    {
        // the line's characters but its spaces, and its `\r` before the `\n` left off
        char name_buf[32];
        unsigned int count = 0u;
        int longer = 0;
        const unsigned long long stop =
            EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = at, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = at, .cap = CLI_POOL_BYTES}), .set = "\n");
        for (unsigned long long piece = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                   .text = at, .at = 0ULL, .size = stop, .set = " ");
             piece < stop;)
        {
            const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                      .text = at, .at = piece, .size = stop, .set = " ");
            const unsigned long long fits = sizeof(name_buf) - 1u - count;
            const unsigned long long take = ((end - piece) < fits) ? (end - piece) : fits;
            memor.cpy(&(MemoriaCfg){.dst = name_buf + count, .src = at + piece, .bytes = (embed_word)take});
            // no more than fit in the name's capacity, which an unsigned int stores
            count += (unsigned int)take;
            longer = longer || (take < (end - piece));
            piece = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = at, .at = end,
                               .size = stop, .set = " ");
        }
        at += stop;
        if ((at[0] == '\n') && (count > 0u) && (name_buf[count - 1u] == '\r') && !longer)
        {
            count -= 1u;
        }
        name_buf[count] = '\0';
        if (!longer &&
            (cellul.eq(&(CatenaFinitaCfg){.src = name_buf, .other = "proc-macro=true", .cap = CLI_POOL_BYTES})))
        {
            return 1;
        }
        at += (at[0] == '\n') ? 1 : 0;
    }
    return 0;
}

// whether `name` is one of `count` names
EMBED_INLINE int cli_by_name(const TrustCodeCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->names[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// What a look for code in the tree carries through its files: the tree, the line of paths it grows, and how many
typedef struct
{
    const char *tree;
    PlatformText *paths;
    unsigned int found;
} TrustLooked;

// each file of the tree that runs code as an open or a build reads it, put on the context's line of paths and counted
static void trust_files_looked(const CliFilesEachCfg *view)
{
    TrustLooked *const looked = view->context;
    const CliPicked *const files = view->files;
    for (unsigned int index = 0u; index < files->count; index += 1u)
    {
        char file_read[CLI_PATH_MAX_LEN];
        const char *const file =
            EMBED_CALL(cli_files_view_read.at, CliFilesViewCfg, .view = files, .index = index, .path_out = file_read);
        const char *const slash =
            EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = file,
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = file, .cap = CLI_POOL_BYTES}), .byte = '/');
        const char *const name = (slash != NULL) ? (slash + 1) : file;
        int is_code = 0;
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "build.rs", .cap = CLI_POOL_BYTES}))
        {
            char adjacent[CLI_PATH_MAX_LEN];
            VerbaLinea line = {adjacent, sizeof(adjacent), 0ULL};
            mmgr_line_put_n(&line, file, (unsigned long long)(name - file));
            mmgr_line_put(&line, "Cargo.toml");
            is_code = (mmgr_line_finish(&line) != 0ULL) &&
                      EMBED_CALL(cli_files_view_read.contains, CliFilesViewCfg, .view = files, .path = adjacent);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "Cargo.toml", .cap = CLI_POOL_BYTES}))
        {
            char *const text = EMBED_CALL(cli_read_in, TrustCodeCtx, .folder = looked->tree, .name = file);
            is_code = (text != NULL) && EMBED_CALL(cli_proc_macro, TrustCodeCtx, .text = text);
            g_platform_guard->buf_release(text, g_cli_trust_owner);
        }
        else
        {
            is_code = EMBED_CALL(cli_by_name, TrustCodeCtx, .name = name, .names = s_prettier, .count = 6u) ||
                      EMBED_CALL(cli_by_name, TrustCodeCtx, .name = name, .names = s_eslint, .count = 5u);
        }
        if (is_code)
        {
            mmgr_line_put_n(&looked->paths->line, file,
                            cellul.len(&(CatenaFinitaCfg){.src = file, .cap = CLI_POOL_BYTES}) + 1u);
            looked->found += 1u;
        }
    }
}

int cli_trust_looked_for(const CliTrustTreeCodeCfg *args)
{
    PlatformText paths;
    platform_text_begun(&paths, CLI_TRUST_PATHS_CAPACITY, platform_place_g_cli_trust_owner, PLATFORM_TIER_TEMPORARY);
    TrustLooked looked = {args->tree, &paths, 0u};
    (void)EMBED_CALL(cli_files_root_paths.each, CliFilesRootPathsCfg, .root = args->tree, .each = trust_files_looked,
                     .context = &looked);
    unsigned int found = looked.found;
    char *const config = EMBED_CALL(cli_read_in, TrustCodeCtx, .folder = args->tree, .name = ".git/config");
    if ((config != NULL) && EMBED_CALL(cli_trust_table.names_a_hook, CliTrustCfg, .config = config))
    {
        mmgr_line_put_n(&paths.line, ".git/config", sizeof(".git/config"));
        found += 1u;
    }
    g_platform_guard->buf_release(config, g_cli_trust_owner);
    const int done =
        mmgr_line_ok(&paths.line) && EMBED_CALL(cli_code_copy, TrustCodeCtx, .paths = paths.cell,
                                                .size = platform_text_size(&paths), .count = found, .code = args->code);
    platform_text_ended(&paths);
    return done;
}

int cli_trust_own_code(const CliTrustTreeCodeCfg *args)
{
    CliTrustCode *code = args->code;
    const unsigned long long now = cli_clock_milliseconds();
    for (unsigned int at = 0u; at < CLI_TRUST_TREES; at += 1u)
    {
        const CliTrustFound *const one = &s_found[at];
        if (one->has && (cellul.eq(&(CatenaFinitaCfg){.src = one->tree, .other = args->tree, .cap = CLI_POOL_BYTES})) &&
            ((now - one->when) < CLI_TRUST_FOUND_FOR))
        {
            // the cached paths read off their movable cell into a cell of the caller's call
            *code = (CliTrustCode){NULL, 0ULL, 0u};
            if (one->count == 0u)
            {
                return 1;
            }
            code->paths = g_platform_guard->temporary_buf_alloc(one->size, g_cli_trust_owner);
            if (code->paths == NULL)
            {
                return 0;
            }
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = one->paths, .dst = code->paths, .bytes = (embed_word)one->size});
            code->size = one->size;
            code->count = one->count;
            return 1;
        }
    }
    // the cache keeps no tree whose code the cellblock cannot meet, and the next ask looks through it again
    CliTrustCode looked = {NULL, 0ULL, 0u};
    if (!EMBED_CALL(cli_trust_tree_code.looked_for, CliTrustTreeCodeCfg, .tree = args->tree, .code = &looked))
    {
        *code = (CliTrustCode){NULL, 0ULL, 0u};
        return 0;
    }
    // the tree's place, else a free one, else the oldest
    unsigned int place = CLI_TRUST_TREES;
    {
        unsigned int at = 0u;
        while ((place == CLI_TRUST_TREES) && (at < CLI_TRUST_TREES))
        {
            place =
                (s_found[at].has &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = s_found[at].tree, .other = args->tree, .cap = CLI_POOL_BYTES})))
                    ? at
                    : place;
            at += 1u;
        }
    }
    {
        unsigned int at = 0u;
        while ((place == CLI_TRUST_TREES) && (at < CLI_TRUST_TREES))
        {
            place = !s_found[at].has ? at : place;
            at += 1u;
        }
    }
    if (place == CLI_TRUST_TREES)
    {
        place = 0u;
        for (unsigned int at = 1u; at < CLI_TRUST_TREES; at += 1u)
        {
            place = (s_found[at].when < s_found[place].when) ? at : place;
        }
    }
    CliTrustFound *const one = &s_found[place];
    memor.cpy(&(MemoriaCfg){.dst = one->tree,
                            .src = args->tree,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->tree, .cap = CLI_POOL_BYTES}) + 1u});
    one->when = cli_clock_milliseconds();
    one->has = 1;
    EMBED_CALL(trust_found_let, TrustCodeCtx, .one = one);
    // the paths go in the cache's movable cell of their bytes; the next ask looks again through a tree the cells cannot
    // keep
    one->paths = (looked.count != 0u) ? g_platform_guard->movable_buf_alloc(looked.size, g_cli_trust_owner) : NULL;
    one->has = (one->paths != NULL) || (looked.count == 0u);
    if (one->paths != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = one->paths, .src = looked.paths, .bytes = (embed_word)looked.size});
        one->size = looked.size;
        one->count = looked.count;
    }
    // the looked-for paths, a cell of this call, are the caller's answer
    *code = looked;
    return 1;
}

int cli_trust_block(const CliTrustTreeWordsCfg *args)
{
    int trusted = 0;
    if (EMBED_CALL(cli_trust_tree.answer, CliTrustTreeCfg, .tree = args->tree, .trusted = &trusted) && trusted)
    {
        return 0;
    }
    // the trust blocks a tree whose code the cellblock cannot meet, as it blocks one that contains code
    CliTrustCode code = {NULL, 0ULL, 0u};
    const int blocked =
        !EMBED_CALL(cli_trust_tree_code.own_code, CliTrustTreeCodeCfg, .tree = args->tree, .code = &code) ||
        (code.count != 0u);
    g_platform_guard->buf_release(code.paths, g_cli_trust_owner);
    code = (CliTrustCode){NULL, 0ULL, 0u};
    return blocked;
}

int cli_trust_prettier_block(const CliTrustTreeWordsCfg *args)
{
    if (!cli_trust_tree_words.block(args))
    {
        return 0;
    }
    CliTrustCode code = {NULL, 0ULL, 0u};
    int blocked = !EMBED_CALL(cli_trust_tree_code.own_code, CliTrustTreeCodeCfg, .tree = args->tree, .code = &code);
    const char *path = code.paths;
    for (unsigned int at = 0u; !blocked && (at < code.count); at += 1u)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES});
        const char *const slash =
            EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = path, .length_value = length, .byte = '/');
        blocked = EMBED_CALL(cli_by_name, TrustCodeCtx, .name = (slash != NULL) ? (slash + 1) : path,
                             .names = s_prettier, .count = 6u);
        path += length + 1u;
    }
    g_platform_guard->buf_release(code.paths, g_cli_trust_owner);
    code = (CliTrustCode){NULL, 0ULL, 0u};
    return blocked;
}

unsigned int cli_trust_git_words(const CliTrustTreeWordsCfg *args)
{
    char folder[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = folder,
                            .src = args->tree,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->tree, .cap = CLI_POOL_BYTES}) + 1u});
    int hook = 0;
    int going = 1;
    while (going)
    {
        char git[CLI_PATH_MAX_LEN];
        VerbaLinea line = {git, sizeof(git), 0ULL};
        mmgr_line_put(&line, folder);
        mmgr_line_put(&line, "/.git");
        if ((mmgr_line_finish(&line) != 0ULL) &&
            (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = git) ||
             EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git)))
        {
            char *const config = EMBED_CALL(cli_read_in, TrustCodeCtx, .folder = folder, .name = ".git/config");
            hook = (config != NULL) && EMBED_CALL(cli_trust_table.names_a_hook, CliTrustCfg, .config = config);
            g_platform_guard->buf_release(config, g_cli_trust_owner);
            going = 0;
            continue;
        }
        char above[CLI_PATH_MAX_LEN];
        if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = folder, .out = above))
        {
            going = 0;
            continue;
        }
        memor.cpy(&(MemoriaCfg){.dst = folder,
                                .src = above,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = above, .cap = CLI_POOL_BYTES}) + 1u});
    }
    int trusted = 0;
    if (!hook ||
        (EMBED_CALL(cli_trust_tree.answer, CliTrustTreeCfg, .tree = args->tree, .trusted = &trusted) && trusted))
    {
        return 0u;
    }
    args->words[0] = "-c";
    args->words[1] = "core.fsmonitor=false";
    return 2u;
}
