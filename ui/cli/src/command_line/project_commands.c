// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// project_commands.c: the commands that open and make files, folders, projects, repositories and workspaces, each a row
// of one table with its function. A command leaves a file for the view to open, or starts this program again on another
// tree. The clone and the picker each push a record on a ring as they end, and the step of the view takes it
#include "project_commands.h"

#include "../../../../includes/program/command_line/saved_setting.h"
#include "view_opens.h"

#include "../code/git.h"
#include "../code/git_work.h"
#include "../comms/link.h"
#include "../editor/code_page.h"
#include "../editor/files.h"
#include "../plugins/templates.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/base/ticket_order/ticket_order.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// what the commands ask of the view, and the call that wakes it
static unsigned int s_wish;
static void (*s_woken)(void);

static int project_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the first word of the command, empty for none
static const char *project_first(const CliViewCommandsCfg *args)
{
    return (args->count != 0u) ? args->words[0] : "";
}

// the message `id` with `name` in it as a notice, of a failure where `failed` is 1
static void project_noticed(const char *id, const char *name, int failed)
{
    char said[ERR_MSG_MAX_LEN + 256u];
    VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
    command_line_message_put(&(MessageCfg){.id = id,
                                           .out = &line,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){name},
                                           .count = 1u});
    (void)mmgr_line_finish(&line);
    notice_post(&(NoticesCfg){.text = said, .failed = failed});
}

// the message `id` with the text of `err_msg` in it as the notice of a failure. 0, for the command that failed
static int project_failed(const char *id, VerbaLinea *err_msg)
{
    project_noticed(id, (mmgr_line_finish(err_msg) != 0ULL) ? err_msg->out : "", 1);
    return 0;
}

// the message `id` as the notice of a failure. 0, for the command that failed
static int project_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

static int project_ask(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
}

void cli_project_commands_whole(const CliProjectCfg *args)
{
    const int whole = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->path) != 0ULL;
    const char *const root = command_line_root();
    VerbaLinea line = {args->path_out, PATH_MAX_LEN, 0ULL};
    if (whole || (root != EMBED_NULL))
    {
        mmgr_line_put(&line, whole ? "" : root);
        mmgr_line_put(&line, whole ? "" : "/");
        mmgr_line_put(&line, args->path);
    }
    (void)mmgr_line_finish(&line);
}

// This program started again with the `count` settings `settings`, in the folder `folder`, EMBED_NULL for this one. It
// starts with no words, and thus no window on the tree takes its start. 1, or 0 with a notice
static int project_started(const char *folder, const PlatformSetting *settings, unsigned int count)
{
    char program[PATH_MAX_LEN];
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                    .capacity_bytes = EMBED_SIZEOF(program)))
    {
        return project_refused("window.no-executable");
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const char *const words[2] = {program, EMBED_NULL};
    PlatformProgram spawned;
    if (!EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .words = words, .folder = folder,
                    .settings = settings, .count = count, .detached = 1, .spawned = &spawned, .err_msg = &err_msg))
    {
        return project_failed("window-runs.window-could-not-open", &err_msg);
    }
    return 1;
}

int cli_project_commands_window(const CliProjectCfg *args)
{
    // the start takes out a setting with no value, and the new window does not get the setting of this one
    const PlatformSetting settings[3] = {
        {"ORIOR_ROOT", args->folder}, {"ORIOR_WORKSPACE", args->workspace}, {"ORIOR_FILE", args->file}};
    return project_started(args->folder, settings, 3u);
}

int cli_project_commands_remote(const CliProjectCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    CliLinkAddress address;
    if ((args->address == EMBED_NULL) ||
        !EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = args->address, .address_out = &address,
                    .err_msg = &err_msg) ||
        (address.way == CLI_LINK_LOCAL))
    {
        return project_refused("remote.address-needed");
    }
    const PlatformSetting settings[1] = {{"ORIOR_REMOTE", args->address}};
    return project_started(EMBED_NULL, settings, 1u);
}

// The path of the folder `at` of the workspace file `workspace` into `folder`. A path that is not whole starts at the
// folder of the file. 1, or 0 where the file has no such folder or its path does not fit
static int project_folder(const char *workspace, unsigned int at, char folder[PATH_MAX_LEN])
{
    Json json;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int top =
        EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = &json, .path = workspace,
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_view_owner);
    const unsigned int folders = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = top, .name = "folders");
    const unsigned int item = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                         .array = folders, .index = at);
    unsigned long long length = 0ULL;
    const char *const path = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &json, .object = item, .name = "path"),
                                        .length_pointer = &length);
    char given[PATH_MAX_LEN];
    VerbaLinea given_line = {given, EMBED_SIZEOF(given), 0ULL};
    if (path != EMBED_NULL)
    {
        mmgr_line_put_n(&given_line, path, length);
    }
    const int found = (path != EMBED_NULL) && (length != 0ULL) && (mmgr_line_finish(&given_line) != 0ULL);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    if (!found)
    {
        return 0;
    }
    VerbaLinea line = {folder, PATH_MAX_LEN, 0ULL};
    if (EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = given) == 0ULL)
    {
        const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = workspace, .cap = PATH_MAX_LEN});
        mmgr_line_put_n(&line, workspace,
                        whole -
                            cellul.span_not_last(&(CatenaFinitaCfg){.src = workspace, .cap = whole, .other = "/\\"}));
    }
    mmgr_line_put(&line, given);
    return mmgr_line_finish(&line) != 0ULL;
}

void cli_project_commands_mounted(void)
{
    char workspace[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_WORKSPACE",
                    .value_out = workspace, .capacity = EMBED_SIZEOF(workspace)) ||
        (workspace[0] == '\0'))
    {
        return;
    }
    char folder[PATH_MAX_LEN];
    for (unsigned int at = 1u; project_folder(workspace, at, folder); at += 1u)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        char mounted[NAME_MAX_LEN];
        if (!EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = folder, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            (void)project_failed("window-runs.window-cannot-add-workspace", &err_msg);
        }
    }
}

// the places of the ring of the ended threads as a shift
#define PROJECT_ENDS_SHIFT 2u

// The ended threads of the clone and the picker: a ticket ring of embedded_types over its places, behind its
// turnstiles. A thread pushes its record under the next ticket as its last act, and the step of the view pops them in
// order. The wake moves at each pop. The thread of the view alone reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_end_slots[1u << PROJECT_ENDS_SHIFT];
static EmbedTicketRing s_ends = {.mask = (1u << PROJECT_ENDS_SHIFT) - 1u, .slots = s_end_slots};
static EmbedTurnstiles s_end_turnstiles;
static embed_atomic_u32 s_end_ticket;
static embed_u32 s_end_taken;
static Wake s_end_wake = WAKE_INIT;

// The record `record` pushed on the ring of the ended threads under the next ticket. The thread waits while the place
// of the ticket holds the ticket of one lap before. Then the view wakes
static void project_end_pushed(void *record)
{
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_end_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_end_wake);
        // A clone and a picker each push one record and start no other until the step takes it. Thus two records
        // wait at most, and the ring's four places always hold room
        if (ticket_order_room(&s_ends, ticket)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_end_wake, // GCOVR_EXCL_LINE
                   .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the record as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)record;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, record, &found);
    if (s_woken != EMBED_NULL)
    {
        s_woken();
    }
}

// The record of the next ended thread on the ring, which the step of the view pops, and its place released. The record,
// or EMBED_NULL where no thread ended
static void *project_end_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_ends, s_end_taken, &stamp))
    {
        return EMBED_NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_end_turnstiles, address, &s_ends, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_end_turnstiles, &s_ends, stamp,
                     &found);
    s_end_taken += 1u;
    // the thread that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_end_wake);
    return popped;
}

// The clone of File, Open, Repository, on a thread of its own: the address, and the folder that it clones into. Also
// why it failed, whether it cloned, its thread, and whether it is out until the step takes it. The thread of the view
// alone reads and writes `out`. It writes the rest only while the clone is not out. The clone's thread writes `why`
// and `cloned`, and then pushes the record
typedef struct
{
    char url[PATH_MAX_LEN];
    char target[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    int cloned;
    Thread thread;
    int out;
} ProjectClone;

static ProjectClone s_clone;

// a line of the progress of git, which no view shows
static void project_clone_line(const EachLineEndedCfg *args)
{
    (void)args;
}

// the clone run on its own thread, with its record pushed on the ring of the ended threads as its last act
static void project_clone_run(void *context)
{
    ProjectClone *const clone = (ProjectClone *)context;
    VerbaLinea err_msg = {clone->why, EMBED_SIZEOF(clone->why), 0ULL};
    clone->cloned = EMBED_CALL(cli_git_err_msg.clone, CliGitErrMsgCfg, .url = clone->url, .target = clone->target,
                               .progress_line = project_clone_line, .context = EMBED_NULL, .err_msg = &err_msg);
    clone->why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
    project_end_pushed(clone);
}

// The system's picker for a command with no words, on a thread of its own. It holds the command, the kind of
// pick, the path chosen, and whether there is one. Then its thread, and whether it is out until the
// step takes it. The thread of the view alone reads and writes `out`. It writes the rest only while the picker is not
// out. The picker's thread writes the path and `chosen`, and then pushes the record
typedef struct
{
    char name[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned int type;
    int chosen;
    Thread thread;
    int out;
} ProjectPick;

static ProjectPick s_pick;

// the picker run on its own thread, with its record pushed on the ring of the ended threads as its last act
static void project_pick_run(void *context)
{
    ProjectPick *const pick = (ProjectPick *)context;
    pick->chosen = EMBED_CALL(path_capacity_internal.file_pick, PathCapacityCtx, .path_out = pick->path,
                              .capacity_bytes = EMBED_SIZEOF(pick->path), .type = pick->type);
    project_end_pushed(pick);
}

// The repository at the address `url` cloned into its own folder under the repositories' folder of orior. Then it opens
// in a window of its own. A clone made before opens as it is. The clone runs on a thread of its own, and
// cli_project_commands_step opens it. 1, or 0 with a notice
static int project_clone_open(const char *url)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (s_clone.out)
    {
        return project_refused("git.clone-running");
    }
    char parent[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_git_err_msg_folder.opened_parent, CliGitErrMsgFolderCfg, .folder = parent,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = url, .parent = parent,
                    .folder = s_clone.target, .err_msg = &err_msg))
    {
        return project_failed("window-runs.window-cannot-clone-repository", &err_msg);
    }
    char git[PATH_MAX_LEN];
    VerbaLinea git_line = {git, EMBED_SIZEOF(git), 0ULL};
    mmgr_line_put(&git_line, s_clone.target);
    mmgr_line_put(&git_line, "/.git");
    if ((mmgr_line_finish(&git_line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git))
    {
        return EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = s_clone.target);
    }
    VerbaLinea address = {s_clone.url, EMBED_SIZEOF(s_clone.url), 0ULL};
    mmgr_line_put(&address, url);
    if (mmgr_line_finish(&address) == 0ULL)
    {
        return project_refused("git.url-too-long");
    }
    s_clone.thread = (Thread){project_clone_run, &s_clone};
    s_clone.out = 1;
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_clone.thread))
    {
        s_clone.out = 0;
        return project_refused("git.clone-not-started");
    }
    project_noticed("window-runs.window-clones-repository-into", s_clone.target, 0);
    return 1;
}

// The picker of the system opened for the command `name`, with the kind of pick in `type`. The view goes on while the
// picker is open, and cli_project_commands_step runs the command on the path chosen. 1, or 0 with a notice
static int project_pick_open(const char *name, unsigned int type)
{
    if (s_pick.out)
    {
        return project_refused("window-runs.system-s-picker-open");
    }
    VerbaLinea line = {s_pick.name, EMBED_SIZEOF(s_pick.name), 0ULL};
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    s_pick.type = type;
    s_pick.thread = (Thread){project_pick_run, &s_pick};
    s_pick.out = 1;
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_pick.thread))
    {
        s_pick.out = 0;
        return project_refused("dialog.picker-failed");
    }
    return 1;
}

// The repository that a command makes. While `work` goes on, the worker alone uses `path`, `made` and `why`. `here` is
// 1 where the thread of the view made it, because no worker runs
typedef struct
{
    CliGitWork work;
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    int made;
    int here;
} ProjectRepository;

static ProjectRepository s_repository;

// the repository made by the thread that has the work
static void project_repository_run(void *context)
{
    // Explicit cast reads the context as the repository that the work names
    ProjectRepository *const repository = (ProjectRepository *)context;
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea out = {said, EMBED_SIZEOF(said), 0ULL};
    VerbaLinea err_msg = {repository->why, EMBED_SIZEOF(repository->why), 0ULL};
    repository->made =
        EMBED_CALL(cli_git_out.init, CliGitOutCfg, .folder_read = repository->path, .out = &out, .err_msg = &err_msg);
    repository->why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
}

// the notice of the repository that a worker made, or why git made none
static void project_repository_told(void)
{
    s_repository.here = 0;
    cli_files_explorer_refresh();
    if (s_repository.made)
    {
        project_noticed("window-edit.repository", s_repository.path, 0);
        return;
    }
    project_noticed("window-edit.no-repository-made", s_repository.why, 1);
}

int cli_project_commands_waits(void)
{
    return s_repository.work.going || s_repository.here;
}

int cli_project_commands_step(void)
{
    int ran = 0;
    if (s_repository.here || cli_git_work_ended(&s_repository.work))
    {
        project_repository_told();
        ran = 1;
    }
    for (const void *record = project_end_taken(); record != EMBED_NULL; record = project_end_taken())
    {
        // the end of the clone opens the repository in its own window, or tells why it failed
        if (record == &s_clone)
        {
            s_clone.out = 0;
            if (s_clone.cloned)
            {
                (void)EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = s_clone.target);
            }
            else
            {
                project_noticed("window-runs.window-cannot-clone-repository", s_clone.why, 1);
            }
        }
        // The end of the picker runs its command on the path chosen. A picker closed with no path ends with no notice.
        // The clone and the picker alone push their records, and so this record is the picker's
        else if (record == &s_pick) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            s_pick.out = 0;
            if (s_pick.chosen)
            {
                const char *const words[1] = {s_pick.path};
                int answer = 0;
                ran = cli_project_commands_command(&(CliViewCommandsCfg){.name = s_pick.name,
                                                                         .words = words,
                                                                         .count = 1u,
                                                                         .root = command_line_root(),
                                                                         .ran_out = &answer}) ||
                      ran;
            }
        }
    }
    return ran;
}

// an empty file made at the path from the top of the tree, with the folders above it, and left for the view to open
static int project_file(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_ask(args);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_files_root_err_msg_text.create_file, FilesRootErrMsgTextCfg, .root = args->root,
                    .file = args->words[0], .err_msg = &err_msg))
    {
        return project_failed("window-edit.file-could-not-made", &err_msg);
    }
    cli_files_explorer_refresh();
    return cli_view_opens_file(args->words[0]);
}

static int project_folder_made(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_ask(args);
    }
    char path[PATH_MAX_LEN];
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = args->words[0], .path_out = path);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path))
    {
        project_noticed("window-edit.folder-could-not-made", path, 1);
        return 0;
    }
    cli_files_explorer_refresh();
    return 1;
}

// A repository of git in the folder named, made where it is not there yet, else at the top of the tree. A worker makes
// it, and cli_project_commands_step tells the end. A second one waits here for the end of the first
static int project_repository(const CliViewCommandsCfg *args)
{
    if ((args->count == 0u) && (args->root == EMBED_NULL))
    {
        return project_refused("root.no-folder-open");
    }
    if (s_repository.here || cli_git_work_waited(&s_repository.work))
    {
        project_repository_told();
    }
    if (args->count != 0u)
    {
        EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = args->words[0], .path_out = s_repository.path);
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_repository.path);
    }
    else
    {
        VerbaLinea top = {s_repository.path, EMBED_SIZEOF(s_repository.path), 0ULL};
        mmgr_line_put(&top, args->root);
        (void)mmgr_line_finish(&top);
    }
    s_repository.work.run = project_repository_run;
    s_repository.work.context = &s_repository;
    if (!cli_git_work_begin(&s_repository.work))
    {
        project_repository_run(&s_repository);
        s_repository.here = 1;
    }
    return 1;
}

// the file named, or the one picked where the words name none, left for the view to open
static int project_file_open(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_pick_open(args->name, PICK_FILE);
    }
    char path[PATH_MAX_LEN];
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = args->words[0], .path_out = path);
    return cli_view_opens_file(path);
}

// A far tree opens in a window of its own, which the remote mode joins to the imp of the far host. With no words the
// view asks for the address
static int project_remote(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        s_wish |= CLI_PROJECT_WISH_REMOTE;
        return 1;
    }
    return EMBED_CALL(cli_project_commands.remote, CliProjectCfg, .address = args->words[0]);
}

// a folder, named or picked, opens in a window of its own, as a window is on one tree
static int project_folder_open(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_pick_open(args->name, PICK_FOLDER);
    }
    char path[PATH_MAX_LEN];
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = args->words[0], .path_out = path);
    return EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = path);
}

// a window of its own on the folder named, or on the same tree where the words name none
static int project_window(const CliViewCommandsCfg *args)
{
    return (args->count != 0u) ? project_folder_open(args)
                               : EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = args->root);
}

// the file named opened in a window of its own on the same tree
static int project_file_window(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_ask(args);
    }
    return EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = args->root, .file = args->words[0]);
}

// a file or a folder from another place, named or picked, beside the tree as a mount. The view opens a file
static int project_add(const CliViewCommandsCfg *args)
{
    const int file = project_is(args->name, "add-file");
    if (args->count == 0u)
    {
        return project_pick_open(args->name, file ? PICK_FILE : PICK_FOLDER);
    }
    char path[PATH_MAX_LEN];
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = args->words[0], .path_out = path);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char mounted[NAME_MAX_LEN + 1u];
    mounted[0] = '@';
    if (!EMBED_CALL(path_err_msg_name_internal.mount, PathErrMsgNameCtx, .path = path, .err_msg = &err_msg,
                    .name_out = mounted + 1))
    {
        return project_failed("window-edit.window-cannot-add", &err_msg);
    }
    cli_files_explorer_refresh();
    return !file || cli_view_opens_file(mounted);
}

// the mount of that name, with or without its `@`, taken away from beside the tree
static int project_remove(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_ask(args);
    }
    const char *const name = args->words[0];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int before = capacity_names_internal.mounts().count;
    EMBED_CALL(err_msg_name_internal.unmount, ErrMsgNameCtx, .name = name + ((name[0] == '@') ? 1 : 0),
               .err_msg = &err_msg);
    if (capacity_names_internal.mounts().count == before)
    {
        project_noticed("window-edit.no-file-folder-added", name, 1);
        return 0;
    }
    cli_files_explorer_refresh();
    return 1;
}

// the workspace file named or picked, opened in a window of its own on its first folder
static int project_workspace(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_pick_open(args->name, PICK_FILE);
    }
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = args->words[0], .path_out = path);
    if (!project_folder(path, 0u, folder))
    {
        project_noticed("window-edit.workspace-file-names-no", path, 1);
        return 0;
    }
    return EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = folder, .workspace = path);
}

// the names of the zip read in the code page of the second word, or as the zip gives them without it
static int project_names(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return project_ask(args);
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!cli_archive_names_set(&(CliArchiveNamesCfg){.root = args->root,
                                                     .path = args->words[0],
                                                     .word = (args->count > 1u) ? args->words[1] : EMBED_NULL,
                                                     .err_msg = &err_msg}))
    {
        (void)mmgr_line_finish(&err_msg);
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
        return 0;
    }
    cli_files_explorer_refresh();
    return 1;
}

static int project_clone(const CliViewCommandsCfg *args)
{
    return (args->count != 0u) ? project_clone_open(args->words[0]) : project_ask(args);
}

// the place in `root` of its last part, past its last slash of either type
static unsigned long long project_last(const char *root)
{
    return EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = root,
                      .at = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = PATH_MAX_LEN}), .set = "/\\");
}

// A project made from its template, with its name and the folder for it, and opened in a window of its own. The folder
// that holds the tree is the folder for it where the words name none
static int project_made(const CliViewCommandsCfg *args)
{
    if (args->count < 2u)
    {
        return project_ask(args);
    }
    char parent[PATH_MAX_LEN];
    if (args->count > 2u)
    {
        EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = args->words[2], .path_out = parent);
    }
    else if (args->root == EMBED_NULL)
    {
        return project_refused("root.no-folder-open");
    }
    else
    {
        const unsigned long long last = project_last(args->root);
        VerbaLinea line = {parent, EMBED_SIZEOF(parent), 0ULL};
        mmgr_line_put_n(&line, args->root, (last > 1ULL) ? (last - 1ULL) : 0ULL);
        (void)mmgr_line_finish(&line);
    }
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_templates_template_name.create, CliTemplatesTemplateNameCfg, .template_name = args->words[0],
                    .parent = parent, .name = args->words[1], .made = path, .err_msg = &err_msg))
    {
        return project_failed("window-edit.no-project-made", &err_msg);
    }
    return EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = path);
}

// the tree saved as a template with the name given, or with its own name
static int project_template(const CliViewCommandsCfg *args)
{
    if (args->root == EMBED_NULL)
    {
        return project_refused("root.no-folder-open");
    }
    char path[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!cli_templates_save(
            &(CliTemplatesNameCfg){.name = (args->count != 0u) ? args->words[0] : args->root + project_last(args->root),
                                   .root = args->root,
                                   .made = path,
                                   .err_msg = &err_msg}))
    {
        return project_failed("window-edit.window-cannot-save-project", &err_msg);
    }
    project_noticed("window-edit.window-saved-project-template", path, 0);
    return 1;
}

// the trust is of a tree, and a window with no tree has none to trust
static int project_trust(const CliViewCommandsCfg *args)
{
    if (args->root == EMBED_NULL)
    {
        return project_refused("root.no-folder-open");
    }
    s_wish |= CLI_PROJECT_WISH_TRUST;
    return 1;
}

static int project_plugins(const CliViewCommandsCfg *args)
{
    (void)args;
    s_wish |= CLI_PROJECT_WISH_PLUGINS;
    return 1;
}

// a setting that has the name of its command saved with the word given
static int project_setting(const CliViewCommandsCfg *args)
{
    if (project_first(args)[0] == '\0')
    {
        return project_ask(args);
    }
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = args->name, .value = args->words[0]);
    return 1;
}

unsigned int cli_project_commands_wish_taken(void)
{
    const unsigned int wish = s_wish;
    s_wish = 0u;
    return wish;
}

void cli_project_commands_begin(void (*woken)(void))
{
    s_woken = woken;
    s_wish = 0u;
}

int cli_project_commands_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"add-file", project_add},
        {"add-folder", project_add},
        {"auto-save-delay", project_setting},
        {"create-file", project_file},
        {"create-folder", project_folder_made},
        {"create-project", project_made},
        {"create-repository", project_repository},
        {"environment", project_setting},
        {"file-names", project_names},
        {"file-open-window", project_file_window},
        {"file-remove", project_remove},
        {"manage-workspace-trust", project_trust},
        {"new-window", project_window},
        {"open-file", project_file_open},
        {"open-folder", project_folder_open},
        {"open-folder-window", project_folder_open},
        {"open-remote", project_remote},
        {"open-repository", project_clone},
        {"open-workspace", project_workspace},
        {"reload-plugins", project_plugins},
        {"retain-template", project_template},
        {"tab-new-window", project_file_window},
    };
    // a command with an empty first word has no words
    CliViewCommandsCfg given = *args;
    given.count = (project_first(args)[0] != '\0') ? args->count : 0u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (project_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(&given);
            return 1;
        }
    }
    return 0;
}
