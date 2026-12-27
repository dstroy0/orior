// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deploy_send.c: a deployment's files sent to a place. On a machine, a tar stream goes into a new release beside the
// one that it runs. The files that it keeps go into the release from the one that it runs, or into its folder itself.
// So do those that the tree no longer has and that it keeps. To a folder here, the call copies each file into it.
//
// Also a machine's `current` turned to a release, and its old releases let go of. Last, each place turned back to the
// release before the one that it runs
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "deploy_internal.h"

typedef struct
{
    const CliDeployPosition *place;
    const PlatformText *line;
    const char *longer;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *text;
    const char *path;
    unsigned int index;
    int replace;
    unsigned int *count;
    const char *folder;
    const CliDeployPair *preserved;
    unsigned int preserved_count;
    const char *into;
    int remove;
    const char **current;
    CliDeployRun *run;
    struct CliDeployWork *work;
} DeploySendCtx;
// the shell line written on `line` run on `place`, `longer` given where it did not fit: 1, or 0 with why given
EMBED_INLINE int send_line_run(const DeploySendCtx *args)
{
    const CliDeployPosition *place = args->place;
    const PlatformText *line = args->line;
    VerbaLinea *err_msg = args->err_msg;
    if (!mmgr_line_ok(&line->line))
    {
        mmgr_line_put(err_msg, args->longer);
        return 0;
    }
    VerbaLinea nothing = {EMBED_NULL, 0ULL, 0ULL};
    return EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work, .run = args->run,
                      .place = place, .line_text = line->cell, .input = EMBED_NULL, .size = 0ULL, .out = &nothing,
                      .err_msg = err_msg);
}

// `size` bytes of `text`, then `path`, as one word of a shell line
EMBED_INLINE void send_quote(const DeploySendCtx *args)
{
    VerbaLinea *out = args->out;
    const char *text = args->text;
    char joined[(2u * PATH_MAX_LEN) + 64u];
    VerbaLinea line = {joined, EMBED_SIZEOF(joined), 0ULL};
    mmgr_line_put(&line, text);
    mmgr_line_put(&line, args->path);
    EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = joined, .size = line.at, .out = out);
}

void cli_deploy_switch_line(const CliDeployOutCtx *args)
{
    mmgr_line_put(args->out, "cd ");
    EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = args->folder,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES}), .out = args->out);
    mmgr_line_put(args->out, " && ln -sfn ");
    EMBED_CALL(send_quote, DeploySendCtx, .work = args->work, .run = args->run, .out = args->out, .text = "releases/",
               .path = args->release);
    mmgr_line_put(args->out, " current.orior && { mv -fT current.orior current 2>/dev/null || { rm -f current && mv "
                             "current.orior current; }; }");
}

// the files kept at the place at `index`, those changed there where `replace` is 0, in sorted order
EMBED_INLINE const CliDeployPair *send_preserve(const DeploySendCtx *args)
{
    unsigned int *count = args->count;
    const CliDeployRun *const run = args->run;
    *count = args->replace ? 0u : run->changed[args->index];
    return run->changed_list[args->index];
}

// the files the run sends but those retained copied into the folder `folder` of this machine: 1, or 0 with why given
EMBED_INLINE int send_here(const DeploySendCtx *args)
{
    const char *folder = args->folder;
    const CliDeployRun *const run = args->run;
    for (unsigned int index = 0u; index < run->sents; index += 1u)
    {
        int skipped = 0;
        for (unsigned int at = 0u; !skipped && (at < args->preserved_count); at += 1u)
        {
            skipped = cellul.eq(
                &(CatenaFinitaCfg){.src = args->preserved[at].path, .other = run->sent[index].path, .cap = POOL_BYTES});
        }
        if (skipped)
        {
            continue;
        }
        char to[(2u * PATH_MAX_LEN) + 2u];
        char parent[PATH_MAX_LEN];
        char full[(2u * PATH_MAX_LEN) + 2u];
        VerbaLinea to_line = {to, EMBED_SIZEOF(to), 0ULL};
        VerbaLinea full_line = {full, EMBED_SIZEOF(full), 0ULL};
        mmgr_line_put(&to_line, folder);
        mmgr_line_ch(&to_line, '/');
        mmgr_line_put(&to_line, run->sent[index].path);
        EMBED_CALL(cli_deploy_out_index_internal.full, CliDeployOutIndexCtx, .work = args->work, .run = args->run,
                   .index = index, .out = &full_line);
        if ((mmgr_line_finish(&to_line) == 0ULL) || (mmgr_line_finish(&full_line) == 0ULL) ||
            (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = to, .out = parent) &&
             !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = parent)))
        {
            command_line_message_put(&(MessageCfg){.id = "deploy-send.cannot-make-folder",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"to"},
                                                   .values = (const char *const[]){to},
                                                   .count = 1u});
            return 0;
        }
        if (!EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = full, .to = to))
        {
            command_line_message_put(&(MessageCfg){.id = "deploy-send.cannot-write",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"to"},
                                                   .values = (const char *const[]){to},
                                                   .count = 1u});
            return 0;
        }
    }
    return 1;
}

// the kept files, and the gone files that the place keeps, copied into the release `into` from the one that the place
// at `index` runs. 1, or 0 with why given
EMBED_INLINE int send_retained_files(const DeploySendCtx *args)
{
    const CliDeployRun *const run = args->run;
    const CliDeployPosition *const place = &run->place[args->index];
    const unsigned int deleted = args->remove ? 0u : run->deleted[args->index];
    if (args->preserved_count + deleted == 0u)
    {
        return 1;
    }
    PlatformText line_grown;
    platform_text_begun(&line_grown, CLI_DEPLOY_LINE, platform_place_g_deploy_owner, PLATFORM_TIER_TEMPORARY);
    VerbaLinea *const line = &line_grown.line;
    char current[PATH_MAX_LEN + 16u];
    VerbaLinea current_line = {current, EMBED_SIZEOF(current), 0ULL};
    mmgr_line_put(&current_line, EMBED_CALL(cli_deploy_size_internal.position_folder, CliDeploySizeCtx,
                                            .work = args->work, .run = args->run, .place = place));
    mmgr_line_put(&current_line, "/current/");
    mmgr_line_finish(&current_line);
    for (unsigned int at = 0u; at < args->preserved_count + deleted; at += 1u)
    {
        const char *const path = (at < args->preserved_count)
                                     ? args->preserved[at].path
                                     : run->removed_list[args->index][at - args->preserved_count].path;
        char to[(2u * PATH_MAX_LEN) + 2u];
        VerbaLinea to_line = {to, EMBED_SIZEOF(to), 0ULL};
        mmgr_line_put(&to_line, args->into);
        mmgr_line_ch(&to_line, '/');
        mmgr_line_put(&to_line, path);
        mmgr_line_finish(&to_line);
        unsigned long long slash = to_line.at;
        const unsigned long long end =
            EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = to, .at = slash, .set = "/");
        slash = (end != 0ULL) ? (end - 1ULL) : 0ULL;
        mmgr_line_put(line, (at > 0u) ? " && mkdir -p " : "mkdir -p ");
        EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = to, .size = slash, .out = line);
        mmgr_line_put(line, " && cp -p ");
        EMBED_CALL(send_quote, DeploySendCtx, .work = args->work, .run = args->run, .out = line, .text = current,
                   .path = path);
        mmgr_line_ch(line, ' ');
        EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = to, .size = to_line.at, .out = line);
    }
    const int run_result = EMBED_CALL(
        send_line_run, DeploySendCtx, .work = args->work, .run = args->run, .place = place, .line = &line_grown,
        .longer = command_line_message("deploy-send.copy-command-too-long"), .err_msg = args->err_msg);
    platform_text_ended(&line_grown);
    return run_result;
}

int cli_deploy_send_to(const CliDeployErrMsgCtx *args)
{
    const CliDeployPosition *const place = &args->run->place[args->index];
    unsigned int preserved_count = 0u;
    const CliDeployPair *const preserved =
        EMBED_CALL(send_preserve, DeploySendCtx, .work = args->work, .run = args->run, .index = args->index,
                   .replace = args->replace, .count = &preserved_count);
    if (place->here)
    {
        return EMBED_CALL(send_here, DeploySendCtx, .work = args->work, .run = args->run, .folder = place->path,
                          .preserved = preserved, .preserved_count = preserved_count, .err_msg = args->err_msg);
    }
    char into[PATH_MAX_LEN + 64u];
    VerbaLinea into_line = {into, EMBED_SIZEOF(into), 0ULL};
    mmgr_line_put(&into_line, place->address.folder);
    if (args->releases)
    {
        mmgr_line_put(&into_line, "/releases/");
        mmgr_line_put(&into_line, args->release);
    }
    mmgr_line_finish(&into_line);
    char tar[PATH_MAX_LEN];
    VerbaLinea tar_line = {tar, EMBED_SIZEOF(tar), 0ULL};
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = tar);
    tar_line.at = cellul.len(&(CatenaFinitaCfg){.src = tar, .cap = EMBED_SIZEOF(tar)});
    mmgr_line_put(&tar_line, "/orior-deploy-");
    mmgr_line_decimal(&tar_line, process_own(), 1u);
    mmgr_line_ch(&tar_line, '-');
    mmgr_line_decimal(&tar_line, args->index, 1u);
    mmgr_line_put(&tar_line, ".tar");
    mmgr_line_finish(&tar_line);
    if (!EMBED_CALL(cli_deploy_err_msg_path_internal.tar, CliDeployErrMsgPathCtx, .work = args->work, .run = args->run,
                    .path = tar, .preserved = preserved, .preserved_count = preserved_count, .time = args->time,
                    .err_msg = args->err_msg))
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = tar);
        return 0;
    }
    char line[(4u * PATH_MAX_LEN) + 64u];
    VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&command, "mkdir -p ");
    EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = into, .size = into_line.at, .out = &command);
    mmgr_line_put(&command, " && tar -x -f - -C ");
    EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = into, .size = into_line.at, .out = &command);
    mmgr_line_finish(&command);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = tar,
                                                  .size_pointer = &size, .owner = g_deploy_owner);
    VerbaLinea none = {EMBED_NULL, 0ULL, 0ULL};
    const int sent = (bytes != EMBED_NULL) &&
                     EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work,
                                .run = args->run, .place = place, .line_text = line, .input = (const char *)bytes,
                                .size = size, .out = &none, .err_msg = args->err_msg);
    if (bytes == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-send.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"tar"},
                                               .values = (const char *const[]){tar},
                                               .count = 1u});
    }
    else
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_deploy_owner);
    }
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = tar);
    return sent && (!args->releases ||
                    EMBED_CALL(send_retained_files, DeploySendCtx, .work = args->work, .run = args->run,
                               .index = args->index, .into = into, .preserved = preserved,
                               .preserved_count = preserved_count, .remove = args->remove, .err_msg = args->err_msg));
}

// two releases in the order of their names
static int send_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_deploy_left_internal.order, CliDeployLeftCtx, .left = *(const char *const *)one,
                      .right = *(const char *const *)other);
}

// the releases of the machine at `index`, oldest first, into s_releases, and the one `current` names, EMBED_NULL for
// none, those before given back: 1, or 0 with why given
static int send_releases(const DeploySendCtx *args)
{
    const char **current = args->current;
    VerbaLinea *err_msg = args->err_msg;
    const CliDeployPosition *const place = &args->run->place[args->index];
    g_platform_guard->buf_release((void *)args->work->releases, g_deploy_owner);
    args->work->releases = EMBED_NULL;
    args->work->release_count = 0u;
    platform_text_ended(&args->work->releases_listing);
    *current = EMBED_NULL;
    char line[PATH_MAX_LEN + 160u];
    VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&command, "cd ");
    EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = place->address.folder,
               .size = cellul.len(&(CatenaFinitaCfg){.src = place->address.folder, .cap = POOL_BYTES}),
               .out = &command);
    mmgr_line_put(&command, " 2>/dev/null || exit 0; ls -1 releases 2>/dev/null; echo '<current>'; readlink current "
                            "2>/dev/null; true");
    mmgr_line_finish(&command);
    platform_text_begun(&args->work->releases_listing, CLI_DEPLOY_LINE, platform_place_g_deploy_owner,
                        PLATFORM_TIER_TEMPORARY);
    const int run_result = EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work,
                                      .run = args->run, .place = place, .line_text = line, .input = EMBED_NULL,
                                      .size = 0ULL, .out = &args->work->releases_listing.line, .err_msg = err_msg);
    const unsigned long long size = platform_text_size(&args->work->releases_listing);
    if (!run_result)
    {
        g_platform_guard->buf_release((void *)args->work->releases, g_deploy_owner);
        args->work->releases = EMBED_NULL;
        args->work->release_count = 0u;
        platform_text_ended(&args->work->releases_listing);
        return 0;
    }
    if (!mmgr_line_ok(&args->work->releases_listing.line))
    {
        g_platform_guard->buf_release((void *)args->work->releases, g_deploy_owner);
        args->work->releases = EMBED_NULL;
        args->work->release_count = 0u;
        platform_text_ended(&args->work->releases_listing);
        mmgr_line_put(err_msg, command_line_message("deploy-send.more-files-than-impero"));
        return 0;
    }
    static const char s_mark[] = "<current>";
    const char *const mark_read = cellul.find(&(CatenaFinitaCfg){.src = args->work->releases_listing.cell,
                                                                 .cap = size + 1u,
                                                                 .other = s_mark,
                                                                 .other_cap = EMBED_SIZEOF(s_mark)});
    char *const mark = (mark_read != EMBED_NULL)
                           ? (args->work->releases_listing.cell + (mark_read - args->work->releases_listing.cell))
                           : EMBED_NULL;
    char *after = (mark != EMBED_NULL) ? (mark + 9) : EMBED_NULL;
    if (mark != EMBED_NULL)
    {
        *mark = '\0';
    }
    unsigned int lines = 1u;
    lines += (unsigned int)EMBED_CALL(
        text_size_byte.count, TextSizeByteCfg, .text = args->work->releases_listing.cell,
        .size = cellul.len(&(CatenaFinitaCfg){.src = args->work->releases_listing.cell, .cap = POOL_BYTES}),
        .byte = '\n');
    args->work->releases = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)lines * EMBED_SIZEOF(args->work->releases[0]), g_deploy_owner);
    if (args->work->releases == EMBED_NULL)
    {
        g_platform_guard->buf_release((void *)args->work->releases, g_deploy_owner);
        args->work->releases = EMBED_NULL;
        args->work->release_count = 0u;
        platform_text_ended(&args->work->releases_listing);
        mmgr_line_put(err_msg, command_line_message("deploy-send.more-files-than-impero"));
        return 0;
    }
    for (char *at = args->work->releases_listing.cell; (*at != '\0') && (args->work->release_count < lines);)
    {
        char *end = at;
        end += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = end, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = POOL_BYTES}), .set = "\n");
        const int more = (*end == '\n');
        *end = '\0';
        char *const start = at + EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = at, .at = 0ULL,
                                            .size = (unsigned long long)(end - at), .set = TEXT_WHITE);
        char *const last = start + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = start,
                                              .at = (unsigned long long)(end - start), .set = TEXT_WHITE);
        *last = '\0';
        if (*start != '\0')
        {
            args->work->releases[args->work->release_count] = start;
            args->work->release_count += 1u;
        }
        at = more ? (end + 1) : end;
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = (void *)args->work->releases, .count = args->work->release_count,
               .size = EMBED_SIZEOF(args->work->releases[0]), .order = send_order);
    while ((after != EMBED_NULL) && cellul.ws(&(CatenaFinitaCfg){.src = after}))
    {
        after += 1;
    }
    static const char s_releases_folder[] = "releases/";
    if ((after != EMBED_NULL) && cellul.starts(&(CatenaFinitaCfg){
                                     .src = after, .other = s_releases_folder, .cap = EMBED_SIZEOF(s_releases_folder)}))
    {
        char *name = after + 9;
        char *last = name + cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
        last = name + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = name,
                                 .at = (unsigned long long)(last - name), .set = TEXT_WHITE "/");
        *last = '\0';
        *current = name;
    }
    return 1;
}

static void cli_deploy_prune_with(const CliDeployIndexCtx *args)
{
    const CliDeployPosition *const place = &args->run->place[args->index];
    const char *current = EMBED_NULL;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea none = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(send_releases, DeploySendCtx, .work = args->work, .run = args->run, .index = args->index,
                    .current = &current, .err_msg = &none))
    {
        return;
    }
    const unsigned long long newest = (args->retain > 1u) ? args->retain : 1u;
    PlatformText line_grown;
    platform_text_begun(&line_grown, CLI_DEPLOY_LINE, platform_place_g_deploy_owner, PLATFORM_TIER_TEMPORARY);
    VerbaLinea *const line = &line_grown.line;
    mmgr_line_put(line, "cd ");
    EMBED_CALL(send_quote, DeploySendCtx, .work = args->work, .run = args->run, .out = line,
               .text = place->address.folder, .path = "/releases");
    mmgr_line_put(line, " && rm -rf --");
    unsigned int old = 0u;
    for (unsigned int at = args->work->release_count; at > 0u; at -= 1u)
    {
        const char *const name = args->work->releases[at - 1u];
        if (((unsigned long long)(args->work->release_count - at) >= newest) &&
            ((current == EMBED_NULL) ||
             !cellul.eq(&(CatenaFinitaCfg){.src = current, .other = name, .cap = POOL_BYTES})))
        {
            mmgr_line_ch(line, ' ');
            EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = name,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}), .out = line);
            old += 1u;
        }
    }
    g_platform_guard->buf_release((void *)args->work->releases, g_deploy_owner);
    args->work->releases = EMBED_NULL;
    args->work->release_count = 0u;
    platform_text_ended(&args->work->releases_listing);
    const int run_result =
        (old != 0u) && EMBED_CALL(send_line_run, DeploySendCtx, .work = args->work, .run = args->run, .place = place,
                                  .line = &line_grown, .longer = "", .err_msg = &none);
    platform_text_ended(&line_grown);
    if (!run_result)
    {
        return;
    }
    char place_name[PATH_MAX_LEN + 64u];
    VerbaLinea place_line = {place_name, EMBED_SIZEOF(place_name), 0ULL};
    EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
               .place = place, .out = &place_line);
    (void)mmgr_line_finish(&place_line);
    char print_buf[(2u * PATH_MAX_LEN) + 64u];
    VerbaLinea print_line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = (old == 1u) ? "deploy-send.removed-old-release" : "deploy-send.removed-old-releases",
                      .out = &print_line,
                      .names = (const char *const[]){"place"},
                      .values = (const char *const[]){place_name},
                      .count = 1u,
                      .number_names = (const char *const[]){"count"},
                      .numbers = (const unsigned long long[]){old},
                      .number_count = 1u});
    EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_line);
}

void cli_deploy_prune(const CliDeployIndexCtx *args)
{
    // what the places hold and their releases, a cell of this call
    CliDeployWork *const work = cli_deploy_work_taken();
    if (work == EMBED_NULL)
    {
        return;
    }
    CliDeployIndexCtx with = *args;
    with.work = work;
    cli_deploy_prune_with(&with);
    cli_deploy_work_released(work);
}

static int cli_deploy_roll_back_with(const CliDeployTextCtx *args)
{
    CliDeployRun *const run = args->run;
    // the release each place turns back to, stored in the run's pool
    const char **const back =
        EMBED_CALL(cli_deploy_pool_internal.place, CliDeployPoolCtx, .work = args->work, .run = args->run,
                   .pool = &run->pool, .size = (unsigned long long)run->positions * EMBED_SIZEOF(back[0]));
    if (back == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("deploy-send.no-place-rolled-back"));
        return 0;
    }
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        const CliDeployPosition *const place = &run->place[index];
        char target[PATH_MAX_LEN];
        VerbaLinea target_line = {target, EMBED_SIZEOF(target), 0ULL};
        EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
                   .place = place, .out = &target_line);
        (void)mmgr_line_finish(&target_line);
        if (run->deployment.in_position || place->here)
        {
            command_line_message_put(&(MessageCfg){.id = "deploy.rollback-in-place",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"target"},
                                                   .values = (const char *const[]){target},
                                                   .count = 1u});
            return 0;
        }
        const char *current = EMBED_NULL;
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea error_line = {why, EMBED_SIZEOF(why), 0ULL};
        if (!EMBED_CALL(send_releases, DeploySendCtx, .work = args->work, .run = args->run, .index = index,
                        .current = &current, .err_msg = &error_line))
        {
            EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
                       .place = place, .out = args->err_msg);
            mmgr_line_put(args->err_msg, ": ");
            mmgr_line_put_n(args->err_msg, why, error_line.at);
            return 0;
        }
        unsigned int at = 0u;
        while ((current != EMBED_NULL) && (at < args->work->release_count) &&
               !cellul.eq(&(CatenaFinitaCfg){.src = args->work->releases[at], .other = current, .cap = POOL_BYTES}))
        {
            at += 1u;
        }
        if ((current == EMBED_NULL) || (at == args->work->release_count) || (at == 0u))
        {
            g_platform_guard->buf_release((void *)args->work->releases, g_deploy_owner);
            args->work->releases = EMBED_NULL;
            args->work->release_count = 0u;
            platform_text_ended(&args->work->releases_listing);
            command_line_message_put(&(MessageCfg){.id = "deploy.rollback-no-previous",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"target"},
                                                   .values = (const char *const[]){target},
                                                   .count = 1u});
            return 0;
        }
        back[index] =
            EMBED_CALL(cli_deploy_pool_internal.text_store, CliDeployPoolCtx, .work = args->work, .run = args->run,
                       .pool = &run->pool, .text = args->work->releases[at - 1u],
                       .size = cellul.len(&(CatenaFinitaCfg){.src = args->work->releases[at - 1u], .cap = POOL_BYTES}));
        g_platform_guard->buf_release((void *)args->work->releases, g_deploy_owner);
        args->work->releases = EMBED_NULL;
        args->work->release_count = 0u;
        platform_text_ended(&args->work->releases_listing);
    }
    for (unsigned int index = 0u; index < run->positions; index += 1u)
    {
        const CliDeployPosition *const place = &run->place[index];
        char line[(2u * PATH_MAX_LEN) + 256u];
        VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
        EMBED_CALL(cli_deploy_out_internal.switch_line, CliDeployOutCtx, .work = args->work, .run = args->run,
                   .folder = place->address.folder, .release = back[index], .out = &command);
        mmgr_line_finish(&command);
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea error_line = {why, EMBED_SIZEOF(why), 0ULL};
        VerbaLinea none = {EMBED_NULL, 0ULL, 0ULL};
        if (!EMBED_CALL(cli_deploy_size_internal.remote_run, CliDeploySizeCtx, .work = args->work, .run = args->run,
                        .place = place, .line_text = line, .input = EMBED_NULL, .size = 0ULL, .out = &none,
                        .err_msg = &error_line))
        {
            EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
                       .place = place, .out = args->err_msg);
            mmgr_line_put(args->err_msg, ": ");
            mmgr_line_put_n(args->err_msg, why, error_line.at);
            return 0;
        }
        char place_name[PATH_MAX_LEN + 64u];
        VerbaLinea place_line = {place_name, EMBED_SIZEOF(place_name), 0ULL};
        EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
                   .place = place, .out = &place_line);
        (void)mmgr_line_finish(&place_line);
        char print_buf[(2u * PATH_MAX_LEN) + 64u];
        VerbaLinea print_line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "deploy-send.rolled-back",
                                               .out = &print_line,
                                               .names = (const char *const[]){"place", "release"},
                                               .values = (const char *const[]){place_name, back[index]},
                                               .count = 2u});
        EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_line);
    }
    return 1;
}

int cli_deploy_roll_back(const CliDeployTextCtx *args)
{
    // what the places hold and their releases, a cell of this call
    CliDeployWork *const work = cli_deploy_work_taken();
    if (work == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("deploy-send.cells-cannot-meet-what"));
        return 0;
    }
    CliDeployTextCtx with = *args;
    with.work = work;
    const int done = cli_deploy_roll_back_with(&with);
    cli_deploy_work_released(work);
    return done;
}

int cli_deploy_remove(const CliDeployErrMsgIndexCtx *args)
{
    const CliDeployRun *const run = args->run;
    const CliDeployPosition *const place = &run->place[args->index];
    const unsigned int count = run->deleted[args->index];
    if (count == 0u)
    {
        return 1;
    }
    const CliDeployPair *const deleted = run->removed_list[args->index];
    if (place->here)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            char path[(2u * PATH_MAX_LEN) + 2u];
            VerbaLinea path_line = {path, EMBED_SIZEOF(path), 0ULL};
            mmgr_line_put(&path_line, place->path);
            mmgr_line_ch(&path_line, '/');
            mmgr_line_put(&path_line, deleted[at].path);
            if ((mmgr_line_finish(&path_line) == 0ULL) ||
                !EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path))
            {
                command_line_message_put(&(MessageCfg){.id = "deploy-send.cannot-remove",
                                                       .out = args->err_msg,
                                                       .names = (const char *const[]){"path"},
                                                       .values = (const char *const[]){deleted[at].path},
                                                       .count = 1u});
                return 0;
            }
        }
    }
    else
    {
        PlatformText line_grown;
        platform_text_begun(&line_grown, CLI_DEPLOY_LINE, platform_place_g_deploy_owner, PLATFORM_TIER_TEMPORARY);
        VerbaLinea *const line = &line_grown.line;
        mmgr_line_put(line, "cd ");
        EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = place->address.folder,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = place->address.folder, .cap = POOL_BYTES}),
                   .out = line);
        mmgr_line_put(line, " && rm -f --");
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            mmgr_line_ch(line, ' ');
            EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = deleted[at].path,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = deleted[at].path, .cap = POOL_BYTES}), .out = line);
        }
        const int run_result = EMBED_CALL(
            send_line_run, DeploySendCtx, .work = args->work, .run = args->run, .place = place, .line = &line_grown,
            .longer = command_line_message("deploy-send.delete-command-too-long"), .err_msg = args->err_msg);
        platform_text_ended(&line_grown);
        if (!run_result)
        {
            return 0;
        }
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char print_buf[(3u * PATH_MAX_LEN) + 32u];
        VerbaLinea print_line = {print_buf, EMBED_SIZEOF(print_buf), 0ULL};
        mmgr_line_put(&print_line, "deleted ");
        mmgr_line_put(&print_line, deleted[at].path);
        mmgr_line_put(&print_line, " at ");
        EMBED_CALL(cli_deploy_size_internal.position_name, CliDeploySizeCtx, .work = args->work, .run = args->run,
                   .place = place, .out = &print_line);
        EMBED_CALL(cli_deploy_internal.print, CliDeployCtx, .work = args->work, .run = args->run, .line = &print_line);
    }
    return 1;
}
