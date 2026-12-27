// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gradle_check.c: a Gradle script checked. That is each brace that closes no block, and each block left open. Then each
// statement of a `dependencies` block, by the configuration that it names. The call reports one that Gradle 7 dropped,
// with the one in its place. It reports one that neither Gradle nor the script declares, with the configurations near
// its name.
//
// Also the dependency that a configuration gives as a string, in its notation. The call notes a snapshot with the line
// that refreshes the build's dependencies. Last, each name that a catalog's accessor leads, against the catalog's
// aliases (gradle_references.c). The call does not read a catalog larger than CLI_GRADLE_CATALOG_TEXT
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "gradle_internal.h"
#include "version_catalog_internal.h"

// What a check works with: the lines, the findings, the build's folder in the tree, and the program that runs it
typedef struct
{
    const CliBuildLines *lines;
    CliBuildFindings *found;
    char folder[PATH_MAX_LEN];
    char program[PATH_MAX_LEN];
    const CliGradleScript *script;
} CliGradleCheck;

// What one check takes as a cell of the temporary tier: its record and the catalogs of the build
typedef struct
{
    CliGradleCheck check;
    CliGradleCatalogs catalogs;
} CliGradleCheckWork;
// the max bytes of a catalog read
#define CLI_GRADLE_CATALOG_TEXT (1u << 22u)

// the configurations Gradle 7 has no more, and the one that is in for each
static const char *const s_removed[5][2] = {{"compile", "implementation"},
                                            {"testCompile", "testImplementation"},
                                            {"runtime", "runtimeOnly"},
                                            {"testRuntime", "testRuntimeOnly"},
                                            {"provided", "compileOnly"}};

typedef struct
{
    CliGradleCheck *check;
    unsigned long long from;
    unsigned long long to;
    const char *supplied;
    unsigned long long size;
    const char *text;
    unsigned long long *third;
    unsigned long long *third_size;
    unsigned long long after;
} GradleCheckCtx;
// a finding that the dependency `supplied`, over `from` to `to`, is a snapshot, with the line that refreshes it
EMBED_INLINE void check_snapshot(const GradleCheckCtx *args)
{
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    mmgr_line_ch(&msg, '`');
    mmgr_line_put_n(&msg, args->supplied, args->size);
    mmgr_line_put(&msg, command_line_message("gradle-check.snapshot-whose-newest-build"));
    const unsigned int finding =
        EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found, .message = &msg,
                   .lines = args->check->lines, .from = from, .to = to, .severity = CLI_BUILD_NOTE, .code = "snapshot");
    VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    command_line_message_put(&(MessageCfg){.id = "gradle-check.update-snapshot",
                                           .out = &title,
                                           .names = (const char *const[]){"supplied"},
                                           .values = (const char *const[]){args->supplied},
                                           .sizes = (const unsigned long long[]){(unsigned long long)(args->size)},
                                           .count = 1u});
    char line[PATH_MAX_LEN + 64u];
    VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&command, args->check->program);
    mmgr_line_put(&command, " --refresh-dependencies dependencies");
    EMBED_CALL(cli_builds_found.build_run_fix, CliBuildsFoundCfg, .found = args->check->found, .finding = finding,
               .title = &title, .folder = args->check->folder,
               .folder_size = cellul.len(&(CatenaFinitaCfg){.src = args->check->folder, .cap = POOL_BYTES}),
               .line_text = line, .line_size = command.at);
}

// the parts of `size` bytes of `text` split at `:`, at max `max` counted: their count, 0 where one is blank, and the
// third's bounds into `third`
EMBED_INLINE unsigned int check_parts(const GradleCheckCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long *third = args->third;
    unsigned long long *third_size = args->third_size;
    unsigned int parts = 0u;
    unsigned long long start = 0ULL;
    *third = 0ULL;
    *third_size = 0ULL;
    for (unsigned long long at = 0ULL; at <= size; at += 1u)
    {
        if ((at < size) && (text[at] != ':'))
        {
            continue;
        }
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = text + start, .size = at - start,
                   .from_u64s = &from, .to_u64s = &to);
        if (to == from)
        {
            return 0u;
        }
        if (parts == 2u)
        {
            *third = start;
            *third_size = at - start;
        }
        parts += 1u;
        start = at + 1u;
    }
    return parts;
}

// the dependency a configuration ending at `after` gives as a string, where it gives one, checked in its notation
EMBED_INLINE void check_notation(const GradleCheckCtx *args)
{
    const char *const text = args->check->script->text;
    const unsigned char *const class_of = args->check->script->class_of;
    const char *const newline =
        (args->after < args->check->script->size)
            ? memor.chr(&(MemoriaCfg){.src = text + args->after,
                                      .val = '\n',
                                      .bytes = (embed_word)(args->check->script->size - args->after)})
            : EMBED_NULL;
    const unsigned long long line_end =
        (newline != EMBED_NULL) ? (unsigned long long)(newline - text) : args->check->script->size;
    unsigned long long at = args->after;
    static const char *const s_wrappers[3] = {"platform", "enforcedPlatform", "testFixtures"};
    at = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at, .size = line_end,
                    .set = " \t(");
    for (unsigned int wrapper = 0u; wrapper < 3u; wrapper += 1u)
    {
        if (EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = text + at, .size = line_end - at,
                       .prefix = s_wrappers[wrapper]))
        {
            at += cellul.len(&(CatenaFinitaCfg){.src = s_wrappers[wrapper], .cap = POOL_BYTES});
            at = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text, .at = at,
                            .size = line_end, .set = " \t(");
        }
    }
    if ((at >= line_end) || (class_of[at] != CLI_GRADLE_STRING) || ((text[at] != '"') && (text[at] != '\'')))
    {
        return;
    }
    const unsigned long long opened = at + 1u;
    const unsigned long long end =
        opened + memor.run(&(MemoriaCfg){.src = class_of + opened,
                                         .bytes = (line_end > opened) ? (line_end - opened) : 0ULL,
                                         .val = CLI_GRADLE_STRING});
    const unsigned long long inner_from = at + 1u;
    const unsigned long long inner_to = ((end > 0u) && (end - 1u > at + 1u)) ? end - 1u : at + 1u;
    const char *const supplied = text + inner_from;
    const unsigned long long input_size = inner_to - inner_from;
    if (memor.chr(&(MemoriaCfg){.src = supplied, .val = '$', .bytes = (embed_word)input_size}) != EMBED_NULL)
    {
        return;
    }
    const char *const at_sign = memor.chr(&(MemoriaCfg){.src = supplied, .val = '@', .bytes = (embed_word)input_size});
    const unsigned long long bare = (at_sign != EMBED_NULL) ? (unsigned long long)(at_sign - supplied) : input_size;
    unsigned long long third = 0ULL;
    unsigned long long third_size = 0ULL;
    const unsigned int parts = EMBED_CALL(check_parts, GradleCheckCtx, .text = supplied, .size = bare, .third = &third,
                                          .third_size = &third_size);
    if ((parts < 2u) || (parts > 4u))
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        command_line_message_put(&(MessageCfg){.id = "gradle-check.no-dependency-dependency-written",
                                               .out = &msg,
                                               .names = (const char *const[]){"supplied"},
                                               .values = (const char *const[]){supplied},
                                               .sizes = (const unsigned long long[]){(unsigned long long)(input_size)},
                                               .count = 1u});
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = inner_from, .to = inner_to,
                         .severity = CLI_BUILD_WARNING, .code = "gradle-notation");
    }
    else if ((parts >= 3u) && EMBED_CALL(cli_builds_size_version.build_snapshot, CliBuildsSizeVersionCfg,
                                         .version = supplied + third, .size = third_size))
    {
        EMBED_CALL(check_snapshot, GradleCheckCtx, .check = args->check, .from = inner_from, .to = inner_to,
                   .supplied = supplied, .size = input_size);
    }
}

// a statement of a `dependencies` block checked by the configuration it names
static void check_dependency(const GradleStatementCfg *args)
{
    unsigned long long word_text = args->word_text;
    CliGradleCheck *const check = args->context;
    const char *const text = check->script->text;
    const char *const name = text + word_text;
    const unsigned long long lead =
        args->rest + EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text + args->rest,
                                .size = args->remainder_end - args->rest);
    const char next = (lead < args->remainder_end) ? text[lead] : '\0';
    unsigned int removed = 5u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        removed =
            ((cellul.len(&(CatenaFinitaCfg){.src = s_removed[at][0], .cap = POOL_BYTES}) == args->word_size) &&
             (memor.cmp(&(MemoriaCfg){.src = s_removed[at][0], .other = name, .bytes = (embed_word)args->word_size}) ==
              0))
                ? at
                : removed;
    }
    if (((next == '=') || (next == '.') || (next == '\0')) && (removed == 5u))
    {
        return;
    }
    if (removed < 5u)
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
        command_line_message_put(&(MessageCfg){.id = "gradle-check.configuration-removed",
                                               .out = &msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .sizes = (const unsigned long long[]){args->word_size},
                                               .count = 1u});
        command_line_message_put(&(MessageCfg){.id = "gradle-check.place",
                                               .out = &msg,
                                               .names = (const char *const[]){"removed"},
                                               .values = (const char *const[]){s_removed[removed][1]},
                                               .count = 1u});
        const unsigned int finding =
            EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                       .lines = check->lines, .from = word_text, .to = word_text + args->word_size,
                       .severity = CLI_BUILD_WARNING, .code = "gradle-configuration");
        VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
        command_line_message_put(&(MessageCfg){.id = "gradle-check.change",
                                               .out = &title,
                                               .names = (const char *const[]){"removed"},
                                               .values = (const char *const[]){s_removed[removed][1]},
                                               .count = 1u});
        EMBED_CALL(cli_builds_text.build_edit_fix, CliBuildsTextCfg, .found = check->found, .finding = finding,
                   .title = &title, .lines = check->lines, .from = word_text, .to = word_text + args->word_size,
                   .text = s_removed[removed][1],
                   .size = cellul.len(&(CatenaFinitaCfg){.src = s_removed[removed][1], .cap = POOL_BYTES}));
        return;
    }
    if (next == '{')
    {
        return;
    }
    if (!EMBED_CALL(cli_gradle_size_word_internal.known_configuration, CliGradleSizeWordCtx, .script = check->script,
                    .word_text = name, .size = args->word_size))
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
        mmgr_line_put(&msg, command_line_message("gradle-check.no-configuration"));
        mmgr_line_put_n(&msg, name, args->word_size);
        mmgr_line_put(&msg, command_line_message("gradle-check.declared-here-gradle-script"));
        const unsigned int finding =
            EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                       .lines = check->lines, .from = word_text, .to = word_text + args->word_size,
                       .severity = CLI_BUILD_WARNING, .code = "gradle-configuration");
        CliBuildAdjacent adjacent;
        EMBED_CALL(cli_builds_size.build_adjacent_begin, CliBuildsSizeCfg, .adjacent = &adjacent, .name = name,
                   .size = args->word_size);
        for (unsigned int at = 0u; at < 30u; at += 1u)
        {
            EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                       .one = cli_gradle_configurations[at],
                       .size = cellul.len(&(CatenaFinitaCfg){.src = cli_gradle_configurations[at], .cap = POOL_BYTES}));
        }
        for (unsigned int at = 0u; at < check->script->declares; at += 1u)
        {
            EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                       .one = check->script->declared[at], .size = check->script->declared_size[at]);
        }
        for (unsigned int at = 0u; at < adjacent.count; at += 1u)
        {
            VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
            command_line_message_put(
                &(MessageCfg){.id = "gradle-check.change-2",
                              .out = &title,
                              .names = (const char *const[]){"adjacent"},
                              .values = (const char *const[]){adjacent.adjacent[at]},
                              .sizes = (const unsigned long long[]){(unsigned long long)(adjacent.adjacent_size[at])},
                              .count = 1u});
            EMBED_CALL(cli_builds_text.build_edit_fix, CliBuildsTextCfg, .found = check->found, .finding = finding,
                       .title = &title, .lines = check->lines, .from = word_text, .to = word_text + args->word_size,
                       .text = adjacent.adjacent[at], .size = adjacent.adjacent_size[at]);
        }
        return;
    }
    EMBED_CALL(check_notation, GradleCheckCtx, .check = check, .after = word_text + args->word_size);
}

void cli_gradle_check(const CliGradleTextSizeCtx *args)
{
    const char *root = args->root;
    const CliBuildLines *lines = args->lines;
    CliBuildFindings *found = args->found;
    CliGradleScript *const script = cli_gradle_text_size_internal.read(args);
    CliGradleCheckWork *const work = (script != EMBED_NULL)
                                         ? g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*work), g_gradle_owner)
                                         : EMBED_NULL;
    if (work == EMBED_NULL)
    {
        cli_gradle_release(script);
        return;
    }
    work->check.script = script;
    work->check.lines = lines;
    work->check.found = found;
    for (unsigned int at = 0u; at < script->strays; at += 1u)
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = found);
        mmgr_line_put(&msg, command_line_message("gradle-check.closes-no-block"));
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = found, .message = &msg,
                         .lines = lines, .from = script->stray[at], .to = script->stray[at] + 1u,
                         .severity = CLI_BUILD_ERROR, .code = "gradle-brace");
    }
    for (unsigned int at = 0u; at < script->blocks; at += 1u)
    {
        const CliGradleBlock *const block = &script->block[at];
        if (block->close != CLI_GRADLE_NONE)
        {
            continue;
        }
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = found);
        command_line_message_put(&(MessageCfg){.id = (block->name_size > 0u) ? "gradle-check.block-named-not-closed"
                                                                             : "gradle-check.block-not-closed",
                                               .out = &msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->text + block->name},
                                               .sizes = (const unsigned long long[]){block->name_size},
                                               .count = 1u});
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = found, .message = &msg,
                         .lines = lines, .from = block->open, .to = block->open + 1u, .severity = CLI_BUILD_ERROR,
                         .code = "gradle-brace");
    }
    char folder[PATH_MAX_LEN];
    EMBED_CALL(cli_gradle_root_internal.build_root, CliGradleRootCtx, .root = root, .path = args->path, .out = folder);
    EMBED_CALL(cli_builds_root.build_inside, CliBuildsRootCfg, .root = root, .folder = folder,
               .out_capacity = work->check.folder);
    EMBED_CALL(cli_builds_internal.gradle_program, CliBuildsCtx, .folder = folder, .out = work->check.program);
    EMBED_CALL(cli_gradle_lines_internal.declare, CliGradleLinesCtx, .script = script, .lines = lines);
    for (unsigned int at = 0u; at < script->blocks; at += 1u)
    {
        const CliGradleBlock *const block = &script->block[at];
        if (EMBED_CALL(cli_gradle_internal.block_by_name, CliGradleCtx, .script = script, .block = block,
                       .name = "dependencies"))
        {
            EMBED_CALL(cli_gradle_lines_internal.statements, CliGradleLinesCtx, .script = script, .lines = lines,
                       .block_u32 = at, .end = (block->close != CLI_GRADLE_NONE) ? block->close : args->size,
                       .each = check_dependency, .context = &work->check);
        }
    }
    EMBED_CALL(cli_gradle_folder_internal.catalogs, CliGradleFolderCtx, .folder = folder, .catalogs = &work->catalogs);
    for (unsigned int at = 0u; at < work->catalogs.count; at += 1u)
    {
        // each catalog read where it lies, mapped while the call reads its aliases, and let go after. The call does not
        // check against a catalog whose aliases the cellblock could not meet
        unsigned long long read = 0ULL;
        const unsigned char *const catalog =
            EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = work->catalogs.path[at],
                       .size_pointer = &read, .owner = g_gradle_owner);
        CliVersionsAliases aliases;
        const int whole =
            (catalog != EMBED_NULL) && (read <= CLI_GRADLE_CATALOG_TEXT) &&
            EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)catalog, .size = read) &&
            EMBED_CALL(cli_version_catalog_text_size_aliases_internal.versions_aliases,
                       CliVersionCatalogTextSizeAliasesCtx, .text = (const char *)catalog, .size = read,
                       .aliases = &aliases);
        g_platform_guard->buf_release((void *)(embed_word)catalog, g_gradle_owner);
        if (!whole)
        {
            continue;
        }
        char displayed[PATH_MAX_LEN];
        EMBED_CALL(cli_builds_root.build_inside, CliBuildsRootCfg, .root = root, .folder = work->catalogs.path[at],
                   .out_capacity = displayed);
        EMBED_CALL(cli_version_catalog_lines_internal.gradle_references, CliVersionCatalogLinesCtx, .script = script,
                   .lines = lines, .found = found, .name = work->catalogs.name[at], .displayed = displayed,
                   .aliases_read = &aliases);
        g_platform_guard->buf_release(aliases.text, g_versions_owner);
        g_platform_guard->buf_release(aliases.alias, g_versions_owner);
        aliases.alias = EMBED_NULL;
        aliases.text = EMBED_NULL;
        aliases.count = 0u;
        aliases.used = 0u;
        aliases.capacity = 0u;
    }
    g_platform_guard->buf_release(work, g_gradle_owner);
    cli_gradle_release(script);
}
