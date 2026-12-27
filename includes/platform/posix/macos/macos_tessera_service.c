// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_tessera_service.c: the jobs of tessera's service on macOS, under launchd, run with root's rights
// (tessera_service.h). The daemon goes in /usr/local/bin and its plist in /Library/LaunchDaemons. The install makes
// the daemon's user, _tessera, with an id of the range that macOS keeps for the users of its daemons. Then it makes the
// daemon's folder, open to that user alone. The folder of its socket is root's alone. launchd listens on the socket,
// and starts the daemon as _tessera
//
// A stop is launchctl's bootout. The daemon hears SIGTERM, admits no new job and ends once the jobs that it holds end.
// The plist sets no limit on that wait, and the call waits until launchd holds the daemon no more
#include "../../../base/pool/pool.h"
#include "../../../base/system_calls/query_calls.h"
#include "../../../compute/tessera_service/tessera_service.h"
#include "../../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__APPLE__)

// the daemon's label with launchd, its plist and its program, which the plist names
#define MACOS_TESSERA_LABEL "orior.tessera"
#define MACOS_TESSERA_TARGET "system/" MACOS_TESSERA_LABEL
#define MACOS_TESSERA_PLIST "/Library/LaunchDaemons/" MACOS_TESSERA_LABEL ".plist"
#define MACOS_TESSERA_PROGRAMS "/usr/local/bin"
#define MACOS_TESSERA_DAEMON MACOS_TESSERA_PROGRAMS "/tessera_daemon"
// the folder of the socket, which every client knows (tessera_paths.c), and the daemon's own folder, which the plist
// names
#define MACOS_TESSERA_SOCKETS "/private/var/tessera"
#define MACOS_TESSERA_STATE "/private/var/db/tessera"
// the daemon's user and group, and the range of ids that macOS keeps for the users of its daemons
#define MACOS_TESSERA_USER "_tessera"
#define MACOS_TESSERA_ID_FIRST 200u
#define MACOS_TESSERA_ID_LAST 400u
// the bytes of a listing of the system's users, and how long a wait for launchd sleeps between looks
#define MACOS_TESSERA_LISTING (1u << 16u)
#define MACOS_TESSERA_LOOK_MS 1000u

// the words run: 1 where they ended 0, else 0 with why
static int macos_tessera_ran(const TesseraServiceCfg *args, const char *const *words)
{
    const long long code = EMBED_CALL(tessera_service_ran, TesseraServiceRunCfg, .job = args, .words = words);
    if (code != 0LL)
    {
        mmgr_line_put(args->err_msg, words[0]);
        mmgr_line_put(args->err_msg, " ended ");
        mmgr_line_decimal(args->err_msg, (code < 0LL) ? 0ULL : (unsigned long long)code, 0u);
        return 0;
    }
    return 1;
}

// the words run quietly, their output kept in `out`: 1 where they ended 0
static int macos_tessera_asked(const TesseraServiceCfg *args, const char *const *words, char *out,
                               unsigned long long capacity)
{
    return EMBED_CALL(tessera_service_ran, TesseraServiceRunCfg, .job = args, .words = words, .out = out,
                      .capacity = capacity) == 0LL;
}

// whether launchd holds the daemon's job
static int macos_tessera_loaded(const TesseraServiceCfg *args)
{
    static char s_printed[MACOS_TESSERA_LISTING];
    const char *const words[4] = {"launchctl", "print", MACOS_TESSERA_TARGET, EMBED_NULL};
    return macos_tessera_asked(args, words, s_printed, EMBED_SIZEOF(s_printed));
}

// whether the plist is in place
static int macos_tessera_installed(void)
{
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = MACOS_TESSERA_PLIST);
}

// The job taken out of launchd, and waited for. launchd sends the daemon SIGTERM, and the daemon ends once the jobs
// that it holds end. The socket goes with it, and no connection then starts the daemon again. 1, or 0 with why
static int macos_tessera_stopped(const TesseraServiceCfg *args)
{
    if (!macos_tessera_loaded(args))
    {
        return 1;
    }
    tessera_service_said(args, command_line_message("tessera-service.stopping"));
    const char *const words[4] = {"launchctl", "bootout", MACOS_TESSERA_TARGET, EMBED_NULL};
    (void)EMBED_CALL(tessera_service_ran, TesseraServiceRunCfg, .job = args, .words = words);
    while (macos_tessera_loaded(args))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = MACOS_TESSERA_LOOK_MS);
    }
    return 1;
}

// whether the listing `listed` holds `id` as the last word of one of its lines
static int macos_tessera_id_listed(const char *listed, unsigned int id)
{
    for (const char *line = listed; line != EMBED_NULL;)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
        // the cast measures a newline that the line holds, which sits after the line's first byte
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - line)
                                                      : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR);
        // the last word is the digits at the end of the line
        const embed_word digits =
            EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = line, .cap = length, .other = "0123456789");
        if ((digits != 0u) && (EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line + (length - digits),
                                          .end = EMBED_NULL, .base = 10u) == (unsigned long long)id))
        {
            return 1;
        }
        line = (end != EMBED_NULL) ? (end + 1) : EMBED_NULL;
    }
    return 0;
}

// The daemon's user and its group made, where the system has no such user. Its id is the first of the range that no
// user and no group holds. The user has no login, and no password or home. 1, or 0 with why
static int macos_tessera_user_made(const TesseraServiceCfg *args)
{
    static char s_users[MACOS_TESSERA_LISTING];
    static char s_groups[MACOS_TESSERA_LISTING];
    const char *const read[5] = {"dscl", ".", "-read", "/Users/" MACOS_TESSERA_USER, EMBED_NULL};
    if (macos_tessera_asked(args, read, s_users, EMBED_SIZEOF(s_users)))
    {
        return 1;
    }
    const char *const users_words[6] = {"dscl", ".", "-list", "/Users", "UniqueID", EMBED_NULL};
    const char *const groups_words[6] = {"dscl", ".", "-list", "/Groups", "PrimaryGroupID", EMBED_NULL};
    if (!macos_tessera_asked(args, users_words, s_users, EMBED_SIZEOF(s_users)) ||
        !macos_tessera_asked(args, groups_words, s_groups, EMBED_SIZEOF(s_groups)))
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.users-not-listed"));
        return 0;
    }
    unsigned int id = MACOS_TESSERA_ID_FIRST;
    while ((id <= MACOS_TESSERA_ID_LAST) &&
           (macos_tessera_id_listed(s_users, id) || macos_tessera_id_listed(s_groups, id)))
    {
        id += 1u;
    }
    if (id > MACOS_TESSERA_ID_LAST)
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.no-free-id"));
        return 0;
    }
    char number[24];
    VerbaLinea line = {number, EMBED_SIZEOF(number), 0ULL};
    mmgr_line_decimal(&line, id, 0u);
    (void)mmgr_line_finish(&line);
    char made[PATH_MAX_LEN];
    VerbaLinea made_line = {made, EMBED_SIZEOF(made), 0ULL};
    const char *const account = MACOS_TESSERA_USER;
    command_line_message_put(&(MessageCfg){.id = "tessera-service.user-created",
                                           .out = &made_line,
                                           .names = (const char *const[]){"user"},
                                           .values = &account,
                                           .count = 1u});
    tessera_service_said(args, (mmgr_line_finish(&made_line) != 0ULL) ? made : account);
    const char *const group[5] = {"dscl", ".", "-create", "/Groups/" MACOS_TESSERA_USER, EMBED_NULL};
    const char *const group_id[7] = {"dscl",           ".",    "-create", "/Groups/" MACOS_TESSERA_USER,
                                     "PrimaryGroupID", number, EMBED_NULL};
    const char *const group_password[7] = {"dscl",     ".", "-create", "/Groups/" MACOS_TESSERA_USER,
                                           "Password", "*", EMBED_NULL};
    const char *const user[5] = {"dscl", ".", "-create", "/Users/" MACOS_TESSERA_USER, EMBED_NULL};
    const char *const user_id[7] = {"dscl",     ".",    "-create", "/Users/" MACOS_TESSERA_USER,
                                    "UniqueID", number, EMBED_NULL};
    const char *const user_group[7] = {"dscl",           ".",    "-create", "/Users/" MACOS_TESSERA_USER,
                                       "PrimaryGroupID", number, EMBED_NULL};
    const char *const user_shell[7] = {
        "dscl", ".", "-create", "/Users/" MACOS_TESSERA_USER, "UserShell", "/usr/bin/false", EMBED_NULL};
    const char *const user_home[7] = {
        "dscl", ".", "-create", "/Users/" MACOS_TESSERA_USER, "NFSHomeDirectory", "/var/empty", EMBED_NULL};
    const char *const user_password[7] = {"dscl",     ".", "-create", "/Users/" MACOS_TESSERA_USER,
                                          "Password", "*", EMBED_NULL};
    const char *const user_name[7] = {"dscl",           ".",       "-create", "/Users/" MACOS_TESSERA_USER, "RealName",
                                      "tessera daemon", EMBED_NULL};
    const char *const user_hidden[7] = {"dscl",     ".", "-create", "/Users/" MACOS_TESSERA_USER,
                                        "IsHidden", "1", EMBED_NULL};
    return macos_tessera_ran(args, group) && macos_tessera_ran(args, group_id) &&
           macos_tessera_ran(args, group_password) && macos_tessera_ran(args, user) &&
           macos_tessera_ran(args, user_id) && macos_tessera_ran(args, user_group) &&
           macos_tessera_ran(args, user_shell) && macos_tessera_ran(args, user_home) &&
           macos_tessera_ran(args, user_password) && macos_tessera_ran(args, user_name) &&
           macos_tessera_ran(args, user_hidden);
}

// the daemon of the tree's build and its plist put in place, with its user and its folders, and launchd given the job
static int macos_tessera_placed(const TesseraServiceCfg *args)
{
    char daemon[PATH_MAX_LEN];
    char plist[PATH_MAX_LEN];
    if (!EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args,
                    .part = TESSERA_SERVICE_BUILT "/tessera_daemon", .path = daemon) ||
        !EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args,
                    .part = TESSERA_SERVICE_FILES "/" MACOS_TESSERA_LABEL ".plist", .path = plist))
    {
        return 0;
    }
    if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = daemon))
    {
        const char *const named_path = daemon;
        command_line_message_put(&(MessageCfg){.id = "tessera-service.no-daemon-root",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = &named_path,
                                               .count = 1u});
        return 0;
    }
    const char *const sockets[10] = {"install", "-d", "-m", "0755", "-o", "root", "-g", "wheel", MACOS_TESSERA_SOCKETS,
                                     EMBED_NULL};
    const char *const state[10] = {
        "install",           "-d",      "-m", "0700", "-o", MACOS_TESSERA_USER, "-g", MACOS_TESSERA_USER,
        MACOS_TESSERA_STATE, EMBED_NULL};
    const char *const programs[10] = {
        "install", "-d", "-m", "0755", "-o", "root", "-g", "wheel", MACOS_TESSERA_PROGRAMS, EMBED_NULL};
    const char *const program[10] = {"install", "-m", "0755", "-o", "root", "-g", "wheel", daemon, MACOS_TESSERA_DAEMON,
                                     EMBED_NULL};
    const char *const placed[10] = {"install",           "-m",      "0644", "-o", "root", "-g", "wheel", plist,
                                    MACOS_TESSERA_PLIST, EMBED_NULL};
    const char *const started[5] = {"launchctl", "bootstrap", "system", MACOS_TESSERA_PLIST, EMBED_NULL};
    return macos_tessera_user_made(args) && macos_tessera_ran(args, sockets) && macos_tessera_ran(args, state) &&
           macos_tessera_ran(args, programs) && macos_tessera_ran(args, program) && macos_tessera_ran(args, placed) &&
           macos_tessera_ran(args, started);
}

// `path` removed where it is there, and said
static void macos_tessera_removed(const TesseraServiceCfg *args, const char *path)
{
    if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path) &&
        !EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path))
    {
        return;
    }
    EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
    char said[PATH_MAX_LEN];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    mmgr_line_put(&line, "  removed ");
    mmgr_line_put(&line, path);
    if (mmgr_line_finish(&line) != 0ULL)
    {
        tessera_service_said(args, said);
    }
}

// The service and everything of it removed, once it stops: the plist, the daemon, its folders, then its user
// and its group. 1, or 0 with why
static int macos_tessera_cleaned(const TesseraServiceCfg *args)
{
    static char s_printed[MACOS_TESSERA_LISTING];
    if (!macos_tessera_stopped(args))
    {
        return 0;
    }
    macos_tessera_removed(args, MACOS_TESSERA_PLIST);
    macos_tessera_removed(args, MACOS_TESSERA_DAEMON);
    macos_tessera_removed(args, MACOS_TESSERA_STATE);
    macos_tessera_removed(args, MACOS_TESSERA_SOCKETS);
    const char *const user[5] = {"dscl", ".", "-read", "/Users/" MACOS_TESSERA_USER, EMBED_NULL};
    const char *const group[5] = {"dscl", ".", "-read", "/Groups/" MACOS_TESSERA_USER, EMBED_NULL};
    const char *const user_gone[5] = {"dscl", ".", "-delete", "/Users/" MACOS_TESSERA_USER, EMBED_NULL};
    const char *const group_gone[5] = {"dscl", ".", "-delete", "/Groups/" MACOS_TESSERA_USER, EMBED_NULL};
    return (!macos_tessera_asked(args, user, s_printed, EMBED_SIZEOF(s_printed)) ||
            macos_tessera_ran(args, user_gone)) &&
           (!macos_tessera_asked(args, group, s_printed, EMBED_SIZEOF(s_printed)) ||
            macos_tessera_ran(args, group_gone));
}

int tessera_service_raised(const TesseraServiceCfg *args)
{
    const int installed = macos_tessera_installed();
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "install", .cap = POOL_BYTES}))
    {
        if (installed)
        {
            mmgr_line_put(args->err_msg, command_line_message("tessera-service.already-installed"));
            return 0;
        }
        return macos_tessera_placed(args);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "reinstall", .cap = POOL_BYTES}))
    {
        return macos_tessera_stopped(args) && macos_tessera_placed(args);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "clean", .cap = POOL_BYTES}))
    {
        return macos_tessera_cleaned(args);
    }
    if (!installed)
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.not-installed"));
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "start", .cap = POOL_BYTES}))
    {
        if (macos_tessera_loaded(args))
        {
            tessera_service_said(args, command_line_message("tessera-service.already-running"));
            return 1;
        }
        const char *const started[5] = {"launchctl", "bootstrap", "system", MACOS_TESSERA_PLIST, EMBED_NULL};
        return macos_tessera_ran(args, started);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->job, .other = "stop", .cap = POOL_BYTES}))
    {
        return macos_tessera_stopped(args);
    }
    const char *const jobs = TESSERA_SERVICE_JOBS;
    command_line_message_put(&(MessageCfg){.id = "tessera-service.jobs",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"jobs"},
                                           .values = &jobs,
                                           .count = 1u});
    return 0;
}
#endif
