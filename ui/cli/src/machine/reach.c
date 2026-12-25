// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reach.c: the windows stored in orior's home, each in a file of its own, written beside and moved into place whole.
// Also a command sent to the window open on a tree, with its answer waited for on a channel of the command's own
#include "../../../../includes/program/machine/reach.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/command_line/rings.h"

#include "../../../../includes/network/comms/comms.h"
#include "../../../../includes/network/comms/interface.h"

#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// how long a command line waits for the window's answer in milliseconds
#define CLI_REACH_WAIT 10000ULL
// the milliseconds that a command line waits for a kept command's answer: a week
#define CLI_REACH_HELD_WAIT 604800000ULL

// A window stored: its process, the tree it has open, its interface's address, and its key
typedef struct
{
    unsigned int process;
    char root[PATH_MAX_LEN];
    int has_root;
    char address[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
} CliReachEntry;

// The windows stored, read from the folder: the entries in a movable cell of this read, which grows with each window
// read. Also how many there are, and the cell's capacity
typedef struct
{
    const char *folder;
    const CarcerMovableEntry *entries;
    unsigned int count;
    unsigned int capacity;
} CliReachRead;

typedef struct CliReachCommand CliReachCommand;

typedef struct
{
    const char *home;
    char *folder;
    const char *folder_read;
    const char *before;
    unsigned int process;
    char *path;
    const char *one;
    const char *other;
    IpcClient *client;
    const char *menu;
    const char *command;
    const char *const *request;
    unsigned int count;
    ReachAnswer *answer;
    VerbaLinea *err_msg;
    CliReachRead *read;
    const CliReachEntry *entry;
    CliReachCommand *message;
    const CliReachCommand *message_read;
    embed_word stamp;
    const char *id;
    char mark;
    const char *text;
} ReachCtx;

// `entry` added to the windows read, the entries' cell grown to twice its capacity where it is full; nothing where
// the cells refuse the growth
static void reach_entry_add(const ReachCtx *args)
{
    if (args->read->count == args->read->capacity)
    {
        const unsigned int capacity = (args->read->capacity != 0u) ? args->read->capacity * 2u : 4u;
        const CarcerMovableEntry *const grown =
            g_platform_guard->movable_buf_alloc((unsigned long long)capacity * sizeof(CliReachEntry), g_machine_owner);
        if (grown == NULL)
        {
            return;
        }
        for (unsigned int at = 0u; at < args->read->count; at += 1u)
        {
            CliReachEntry one;
            memor.set(&(MemoriaCfg){.dst = &one, .val = 0, .bytes = sizeof(one)});
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->read->entries,
                                                                         .offset = (embed_word)at * sizeof(one),
                                                                         .dst = &one,
                                                                         .bytes = sizeof(one)});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = grown, .offset = (embed_word)at * sizeof(one), .src = &one, .bytes = sizeof(one)});
        }
        if (args->read->entries != NULL)
        {
            (void)g_platform_guard->movable_buf_release(args->read->entries, g_machine_owner);
        }
        args->read->entries = grown;
        args->read->capacity = capacity;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->read->entries,
                            .offset = (embed_word)args->read->count * sizeof(*args->entry),
                            .src = args->entry,
                            .bytes = sizeof(*args->entry)});
    args->read->count += 1u;
}

// the folder that holds the stored windows, under `home`, into `folder`
EMBED_INLINE void reach_folder(const ReachCtx *args)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->home, .relative = "windows", .joined = args->folder);
}

// the file of the window of `process` in `folder`, its name begun by `before`, into `path`
EMBED_INLINE void reach_file(const ReachCtx *args)
{
    char name[64];
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, args->before);
    mmgr_line_decimal(&named, args->process, 1u);
    mmgr_line_put(&named, ".window");
    mmgr_line_finish(&named);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->folder_read, .relative = name, .joined = args->path);
}

int reach_store_in(const ReachCfg *args)
{
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char adjacent[PATH_MAX_LEN];
    char text[PATH_MAX_LEN * 3u];
    EMBED_CALL(reach_folder, ReachCtx, .home = args->home, .folder = folder);
    if (!EMBED_CALL(words_err_msg_internal.private_folder_init, WordsErrMsgCtx, .folder = folder))
    {
        command_line_message_put(&(MessageCfg){.id = "reach.cannot-make-folder-private",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"folder"},
                                               .values = (const char *const[]){folder},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(reach_file, ReachCtx, .folder_read = folder, .before = "", .process = args->process, .path = path);
    EMBED_CALL(reach_file, ReachCtx, .folder_read = folder, .before = ".", .process = args->process, .path = adjacent);
    VerbaLinea out = {text, sizeof(text), 0ULL};
    mmgr_line_decimal(&out, args->process, 1u);
    mmgr_line_ch(&out, '\0');
    mmgr_line_put(&out, (args->root != NULL) ? args->root : "");
    mmgr_line_ch(&out, '\0');
    mmgr_line_put(&out, args->address);
    mmgr_line_ch(&out, '\0');
    mmgr_line_put(&out, args->key);
    mmgr_line_ch(&out, '\0');
    if (!mmgr_line_ok(&out) ||
        !EMBED_CALL(path_bytes_internal.private_file_write, PathBytesCtx, .path = adjacent, .bytes = out.out,
                    .size = out.at) ||
        !EMBED_CALL(err_msg_from_internal.move, ErrMsgFromCtx, .from_text = adjacent, .to = path))
    {
        command_line_message_put(&(MessageCfg){.id = "reach.cannot-write-file-window",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"folder"},
                                               .values = (const char *const[]){folder},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

int reach_store(const ReachCfg *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        mmgr_line_put(args->err_msg, command_line_message("reach.impero-no-home-folder"));
        return 0;
    }
    return EMBED_CALL(machine_reach.store_in, ReachCfg, .home = home, .process = process_own(), .root = args->root,
                      .address = args->address, .key = args->key, .err_msg = args->err_msg);
}

void reach_forget(void)
{
    char home[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        EMBED_CALL(reach_folder, ReachCtx, .home = home, .folder = folder);
        EMBED_CALL(reach_file, ReachCtx, .folder_read = folder, .before = "", .process = process_own(), .path = path);
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
    }
}

// one file of the folder, read where it names a stored window: its name ends in .window and does not start with a dot
static void reach_entry(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    CliReachRead *const read = (CliReachRead *)args->context;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    if (args->is_folder || (name[0] == '.') || (length < 7u) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = name + length - 7u, .other = ".window", .cap = POOL_BYTES})))
    {
        return;
    }
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = read->folder, .relative = name, .joined = path);
    const char *const bytes = (const char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                       .size_pointer = &size, .owner = g_machine_owner);
    if (bytes == NULL)
    {
        return;
    }
    const char *field[4];
    unsigned int fields = 0u;
    unsigned long long at = 0ULL;
    while ((fields < 4u) && (at < size))
    {
        field[fields] = bytes + at;
        fields += 1u;
        at += cellul.len(&(CatenaFinitaCfg){.src = bytes + at, .cap = size - at}) + 1ULL;
    }
    CliReachEntry entry;
    CliReachEntry *const one = &entry;
    memor.set(&(MemoriaCfg){.dst = one, .val = 0, .bytes = sizeof(entry)});
    if ((fields == 4u) && (at <= size) && (bytes[size - 1ULL] == '\0'))
    {
        const unsigned long long digits = cellul.len(&(CatenaFinitaCfg){.src = field[0], .cap = size});
        // a process's id is no more than an unsigned int stores
        one->process = (unsigned int)EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = field[0], .at = 0ULL,
                                                .size = digits, .end = NULL);
        one->has_root = field[1][0] != '\0';
        VerbaLinea root = {one->root, sizeof(one->root), 0ULL};
        mmgr_line_put(&root, field[1]);
        VerbaLinea address = {one->address, sizeof(one->address), 0ULL};
        mmgr_line_put(&address, field[2]);
        VerbaLinea key = {one->key, sizeof(one->key), 0ULL};
        mmgr_line_put(&key, field[3]);
        if (((mmgr_line_finish(&root) != 0ULL) || !one->has_root) && (mmgr_line_finish(&address) != 0ULL) &&
            (mmgr_line_finish(&key) != 0ULL))
        {
            EMBED_CALL(reach_entry_add, ReachCtx, .read = read, .entry = one);
        }
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_machine_owner);
}

// whether two paths name one place, as their parts compare, a separator at the end aside
EMBED_INLINE int reach_same(const ReachCtx *args)
{
    const char *one = args->one;
    const char *other = args->other;
    embed_word one_length = cellul.len(&(CatenaFinitaCfg){.src = one, .cap = POOL_BYTES});
    embed_word other_length = cellul.len(&(CatenaFinitaCfg){.src = other, .cap = POOL_BYTES});
    one_length = (embed_word)(1u + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = one + 1u,
                                              .at = one_length - 1u, .set = "/\\"));
    other_length = (embed_word)(1u + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = other + 1u,
                                                .at = other_length - 1u, .set = "/\\"));
    return (one_length == other_length) &&
           EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = one, .other_pointer = other, .size = one_length);
}

// the command sent to the window `client` joined, and its answer waited for on a channel of the command's own
EMBED_INLINE int reach_window(const ReachCtx *args)
{
    IpcClient *client = args->client;
    VerbaLinea *err_msg = args->err_msg;
    char request_buf[1u << 16u];
    char body_text[1u << 16u];
    unsigned char secret[8];
    char id[24];
    char channel[64];
    if (!EMBED_CALL(size_bytes_internal.random_bytes, SizeBytesCtx, .bytes_out = secret, .size = sizeof(secret)))
    {
        mmgr_line_put(err_msg, command_line_message("comms.system-did-not-give"));
        return 0;
    }
    VerbaLinea id_line = {id, sizeof(id), 0ULL};
    for (unsigned int at = 0u; at < sizeof(secret); at += 1u)
    {
        mmgr_line_ch(&id_line, "0123456789abcdef"[secret[at] >> 4u]);
        mmgr_line_ch(&id_line, "0123456789abcdef"[secret[at] & 15u]);
    }
    mmgr_line_finish(&id_line);
    VerbaLinea channel_line = {channel, sizeof(channel), 0ULL};
    mmgr_line_put(&channel_line, "answer/");
    mmgr_line_put(&channel_line, id);
    mmgr_line_finish(&channel_line);
    if (!EMBED_CALL(ipc_err_msg.listen, IpcErrMsgCfg, .client = client, .channel = channel, .err_msg = err_msg))
    {
        return 0;
    }
    VerbaLinea request_line = {request_buf, sizeof(request_buf), 0ULL};
    mmgr_line_put(&request_line, id);
    mmgr_line_ch(&request_line, '\0');
    mmgr_line_put(&request_line, args->menu);
    mmgr_line_ch(&request_line, '\0');
    mmgr_line_put(&request_line, args->command);
    mmgr_line_ch(&request_line, '\0');
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(&request_line, args->request[at]);
        mmgr_line_ch(&request_line, '\0');
    }
    if (!mmgr_line_ok(&request_line))
    {
        mmgr_line_put(err_msg, command_line_message("reach.command-does-not-fit"));
        return 0;
    }
    unsigned long long delivered = 0ULL;
    if (!EMBED_CALL(ipc_err_msg.send, IpcErrMsgCfg, .client = client, .channel = "command", .body = request_line.out,
                    .size = request_line.at, .delivered = &delivered, .err_msg = err_msg))
    {
        return 0;
    }
    // the count shows where the silence is. It is 0 where no part of the window listens on command now, and more where
    // the window received and did not answer
    char from[NAME_MAX_LEN];
    char reply_channel[NAME_MAX_LEN];
    VerbaLinea body = {body_text, sizeof(body_text), 0ULL};
    if (!EMBED_CALL(ipc_client.next, IpcClientCfg, .client = client, .wait = CLI_REACH_WAIT,
                    .channel_out = reply_channel, .from = from, .body_verba_linea_pointer = &body))
    {
        command_line_message_put(&(MessageCfg){.id = "reach.window-did-not-answer",
                                               .out = err_msg,
                                               .number_names = (const char *const[]){"delivered"},
                                               .numbers = (const unsigned long long[]){(unsigned long long)(delivered)},
                                               .number_count = 1u});
        return 0;
    }
    // a kept command's answer comes when a person answers in the window. Thus the wait has no short bound
    if ((body.at != 0ULL) && (body.out[0] == REACH_HELD))
    {
        body.at = 0ULL;
        if (!EMBED_CALL(ipc_client.next, IpcClientCfg, .client = client, .wait = CLI_REACH_HELD_WAIT,
                        .channel_out = reply_channel, .from = from, .body_verba_linea_pointer = &body))
        {
            mmgr_line_put(err_msg, command_line_message("reach.window-accepted-command-did"));
            return 0;
        }
    }
    args->answer->done = (body.at != 0ULL) && (body.out[0] == REACH_DONE);
    args->answer->other = (body.at != 0ULL) && (body.out[0] == REACH_OTHER);
    VerbaLinea answer = {args->answer->text, sizeof(args->answer->text), 0ULL};
    if (body.at > 1ULL)
    {
        mmgr_line_put_n(&answer, body.out + 1, body.at - 1ULL);
    }
    if (mmgr_line_finish(&answer) == 0ULL)
    {
        args->answer->text[0] = '\0';
    }
    // a window with no such command gives the request to the next window of the tree
    return args->answer->other ? REACH_NONE : 1;
}

int reach_request_in(const ReachMenuCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    char folder[PATH_MAX_LEN];
    EMBED_CALL(reach_folder, ReachCtx, .home = args->home, .folder = folder);
    CliReachRead read = {folder, NULL, 0u, 0u};
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder, .each = reach_entry,
                     .context_bytess = &read);
    int answered = -1;
    // 1 once a window answered that the command is none of its own. That answer stays where no other window takes it
    int other = 0;
    for (unsigned int at = 0u; (at < read.count) && (answered < 0); at += 1u)
    {
        CliReachEntry read_entry;
        memor.set(&(MemoriaCfg){.dst = &read_entry, .val = 0, .bytes = sizeof(read_entry)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = read.entries,
                                                                     .offset = (embed_word)at * sizeof(read_entry),
                                                                     .dst = &read_entry,
                                                                     .bytes = sizeof(read_entry)});
        const CliReachEntry *const entry = &read_entry;
        // a command for a tree goes to the windows open on it; with no tree named, to the one window where there is
        // only one
        const int goes =
            (args->root != NULL)
                ? (entry->has_root && EMBED_CALL(reach_same, ReachCtx, .one = entry->root, .other = args->root))
                : (read.count == 1u);
        const int own = args->others && (entry->process == process_own());
        if (!goes || own)
        {
            continue;
        }
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea refused = {why, sizeof(why), 0ULL};
        IpcClient *const client = EMBED_CALL(ipc_err_msg_address.join, IpcErrMsgAddressCfg,
                                             .address_read = entry->address, .key = entry->key, .err_msg = &refused);
        if (client == NULL)
        {
            char path[PATH_MAX_LEN];
            EMBED_CALL(reach_file, ReachCtx, .folder_read = folder, .before = "", .process = entry->process,
                       .path = path);
            (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
            continue;
        }
        answered =
            EMBED_CALL(reach_window, ReachCtx, .client = client, .menu = args->menu, .command = args->command,
                       .request = args->request, .count = args->count, .answer = args->answer, .err_msg = err_msg);
        other = other || (answered == REACH_NONE);
        EMBED_CALL(ipc_client.leave, IpcClientCfg, .client = client);
    }
    answered = ((answered < 0) && other) ? 1 : answered;
    if (read.entries != NULL)
    {
        (void)g_platform_guard->movable_buf_release(read.entries, g_machine_owner);
    }
    return answered;
}

int reach_request(const ReachMenuCfg *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return -1;
    }
    return EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = home, .root = args->root, .menu = args->menu,
                      .command = args->command, .request = args->request, .count = args->count, .answer = args->answer,
                      .err_msg = args->err_msg, .others = args->others);
}

// the max words a command through the interface carries
#define CLI_REACH_WORDS 256u

// A command that came through the interface, on the stack of the interface's thread that read it. Every text is a place
// in the body that thread received, which stays as it was until the window finishes the command. It holds its id and
// name, its words, whether the window ran it, and its done word, which the interface's thread sleeps on
struct CliReachCommand
{
    const char *id;
    const char *menu;
    const char *command;
    const char *const *word_list;
    unsigned int words;
    int ran;
    embed_atomic_word done;
};

// The interface: the ticket ring. The interface's threads push their commands on it, and the window's thread pops them
// off in the order of their tickets. Also its turnstiles, and its entries, the interface's part of the rings block.
// Also the next ticket that an interface's thread takes, and the next that the window pops. Also the wake that an
// interface's thread sleeps on while every entry is in flight, and whether the interface closed. Also what wakes the
// window's thread, and this window's key, in a cell of its own
typedef struct
{
    EmbedTurnstiles turnstiles;
    EmbedTicketRing ring;
    embed_atomic_u32 ticket;
    embed_atomic_u32 taken;
    Wake room;
    embed_atomic_u32 closed;
    embed_atomic_uptr woken;
    char key[COMMS_KEY];
    // the id of the command whose answer the window holds, copied when its thread wakes, and whether the window holds
    // one
    char held_id[NAME_MAX_LEN];
    int held;
} CliReachInterface;

static CliReachInterface s_interface;

// the wake function read from its word
EMBED_INLINE void (*reach_woken(embed_atomic_uptr_value stored))(void)
{
    // Explicit cast reads the word as the function pointer stored in it
    return (void (*)(void))(embed_word)stored;
}

// a command's thread woken: its command done, or its answer kept
static void reach_wake(const ReachCtx *args)
{
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &args->message->done, .value = 1u);
    EMBED_CALL(embed_word_wake, EmbedWordWakeCfg, .word = &args->message->done);
}

// The next command popped off the ring, into `command_out`, with its stamp into `stamp_out`. Returns 1 where the entry
// of the next ticket carries that ticket, its push landed, and this pass popped it. Returns 0 where no command waits,
// or where another pass popped it first. It also returns 0 where the ring granted the next ticket and its push did not
// land yet
static int reach_popped(CliReachCommand **command_out, embed_word *stamp_out)
{
    if (!ticket_order_pushed(&s_interface.ring,
                             EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = &s_interface.taken),
                             stamp_out))
    {
        return 0;
    }
    void *job = NULL;
    embed_word seen = 0u;
    // Explicit cast carries the interface's address as the pass's entry
    if (!EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_interface.turnstiles,
                    (embed_atomic_uptr_value)(embed_word)&s_interface, &s_interface.ring, *stamp_out, &job, &seen))
    {
        return 0;
    }
    *command_out = job;
    return 1;
}

// a popped command's entry released when every pass that began before it ends. Also the window's next ticket moved past
// it, and an interface's thread that waits for room woken
static void reach_released(const ReachCtx *args)
{
    embed_u64 seen = 0u;
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_interface.turnstiles,
                     &s_interface.ring, args->stamp, &seen);
    // a ticket holds 32 bits at most, and the next ticket wraps to 0 as the 32 bit count of taken tickets does
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_interface.taken,
               .value = (embed_u32)(EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, args->stamp) + 1u));
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_interface.room);
}

// every command pushed, popped and marked done without a run, with its interface's thread woken. The window does this
// as it closes. An interface's thread does the same where it finds the interface closed after its push
static void reach_refused_all(void)
{
    CliReachCommand *command = NULL;
    embed_word stamp = 0u;
    while (reach_popped(&command, &stamp))
    {
        command->ran = 0;
        EMBED_CALL(reach_released, ReachCtx, .stamp = stamp);
        EMBED_CALL(reach_wake, ReachCtx, .message = command);
    }
}

// From an interface's thread: a command read where that thread received it, and its ticket taken. The ring grants the
// entry of the ticket when the window releases the command REACH_RING_SLOTS tickets back. Then the command goes on
// the ring, and the window's thread wakes. This thread sleeps on the command's done word until the window runs and
// answers it. The code lets go a command not ended by a 0, short of a command, or past CLI_REACH_WORDS words
static int reach_received(const CommsRecvCfg *args)
{
    unsigned int fields = 0u;
    for (unsigned long long at = 0ULL; at < args->size; fields += 1u)
    {
        at += cellul.len(&(CatenaFinitaCfg){.src = args->body + at, .cap = args->size - at}) + 1ULL;
    }
    if ((fields < REACH_HEAD_FIELDS) || (args->body[args->size - 1ULL] != '\0') ||
        ((fields - REACH_HEAD_FIELDS) > CLI_REACH_WORDS) ||
        (EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = &s_interface.closed) != 0u))
    {
        return 1;
    }
    const char *given[CLI_REACH_WORDS];
    CliReachCommand command;
    command.id = args->body;
    unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = args->body, .cap = args->size}) + 1ULL;
    command.menu = args->body + at;
    at += cellul.len(&(CatenaFinitaCfg){.src = args->body + at, .cap = args->size - at}) + 1ULL;
    command.command = args->body + at;
    at += cellul.len(&(CatenaFinitaCfg){.src = args->body + at, .cap = args->size - at}) + 1ULL;
    command.words = fields - REACH_HEAD_FIELDS;
    for (unsigned int each = 0u; each < command.words; each += 1u)
    {
        given[each] = args->body + at;
        at += cellul.len(&(CatenaFinitaCfg){.src = args->body + at, .cap = args->size - at}) + 1ULL;
    }
    command.word_list = given;
    command.ran = 0;
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &command.done, .value = 0u);
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_interface.ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the command's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&command;
    embed_word seen = 0u;
    for (;;)
    {
        const unsigned int room = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_interface.room);
        if (ticket_order_room(&s_interface.ring, ticket) &&
            EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_interface.turnstiles, address,
                       &s_interface.ring, stamp, &seen))
        {
            break;
        }
        if (EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = &s_interface.closed) != 0u)
        {
            return 1;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_interface.room, .seen = room);
    }
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_interface.turnstiles, address,
                     &s_interface.ring, stamp, &command, &seen);
    // an interface that closed as this pushed: the ring pops here. Thus no command stays on it with no one to mark it
    if (EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = &s_interface.closed) != 0u)
    {
        reach_refused_all();
    }
    void (*const woken)(void) =
        reach_woken(EMBED_CALL(embed_atomic_uptr_table.load, EmbedAtomicUptrLoadCfg, .word = &s_interface.woken));
    if (woken != NULL)
    {
        woken();
    }
    while (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &command.done) == 0u)
    {
        (void)EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &command.done, .old_value = 0u,
                         .nanoseconds = EMBED_WAIT_INFINITE);
    }
    return 1;
}

int reach_open(const ReachCfg *args)
{
    char address[PATH_MAX_LEN];
    char line_key[COMMS_KEY];
    memor.set(&(MemoriaCfg){.dst = &s_interface.turnstiles, .val = 0, .bytes = sizeof(s_interface.turnstiles)});
    EmbedTicketRingSlot *const slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_REACH);
    memor.set(&(MemoriaCfg){.dst = slots, .val = 0, .bytes = REACH_RING_BYTES});
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &s_interface.ring, slots, REACH_RING_SHIFT);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_interface.ticket, .value = 0u);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_interface.taken, .value = 0u);
    s_interface.room = (Wake)WAKE_INIT;
    // Explicit cast stores the function pointer as the word that holds it
    EMBED_CALL(embed_atomic_uptr_table.store, EmbedAtomicUptrStoreCfg, .word = &s_interface.woken,
               .value = (embed_atomic_uptr_value)(embed_word)args->woken);
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_interface.closed, .value = 0u);
    s_interface.key[0] = '\0';
    static const char *const s_listen[1] = {"command"};
    static const char *const s_send[1] = {"answer/*"};
    unsigned int listener = 0u;
    // the interface is open from the start, for every process that the container starts to join. The part that takes
    // the commands belongs to this process alone, and the interface never takes its key. The key that the command line
    // has gives it the command's channel
    return EMBED_CALL(comms_ipc_address.open, IpcAddressCfg, .address = address, .err_msg = args->err_msg) &&
           EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = "orior", .has_process = 0, .process = 0u,
                      .listen = s_listen, .listens = 1u, .send_grant = s_send, .send_grants = 1u,
                      .key_out = s_interface.key, .err_msg = args->err_msg) &&
           EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = s_interface.key, .channel = "command", .queued = 0,
                      .recv = reach_received, .context = NULL, .listener = &listener, .err_msg = args->err_msg) &&
           EMBED_CALL(comms_name.register_persistent, CommsNameCfg, .name = "command line", .listen = s_send,
                      .listens = 1u, .send_grant = s_listen, .send_grants = 1u, .key_out = line_key,
                      .err_msg = args->err_msg) &&
           EMBED_CALL(machine_reach.store, ReachCfg, .root = args->root, .address = address, .key = line_key,
                      .err_msg = args->err_msg);
}

// an answer sent on a command's own channel: the byte `mark`, then `text` where it is not NULL
static void reach_answer_text(const ReachCtx *args)
{
    char channel[NAME_MAX_LEN];
    VerbaLinea channel_line = {channel, sizeof(channel), 0ULL};
    mmgr_line_put(&channel_line, "answer/");
    mmgr_line_put(&channel_line, args->id);
    (void)mmgr_line_finish(&channel_line);
    char sent[ERR_MSG_MAX_LEN];
    VerbaLinea body = {sent, sizeof(sent), 0ULL};
    mmgr_line_ch(&body, args->mark);
    if (args->text != NULL)
    {
        mmgr_line_put(&body, args->text);
    }
    char quiet[256];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    unsigned long long delivered = 0ULL;
    (void)EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = s_interface.key, .channel = channel,
                     .body = sent, .size = mmgr_line_ok(&body) ? body.at : 1ULL, .delivered = &delivered,
                     .err_msg = &err_msg);
}

// What a command came to, sent on its own channel. It is `1` where it ran, and `3` and why where the window has no such
// command. Else it is `0` and why where the window refused it
static void reach_answer(const ReachCtx *args)
{
    if (args->message_read->ran == 1)
    {
        EMBED_CALL(reach_answer_text, ReachCtx, .id = args->message_read->id, .mark = REACH_DONE, .text = NULL);
        return;
    }
    char why[NAME_MAX_LEN + 64u];
    VerbaLinea line = {why, sizeof(why), 0ULL};
    if (args->message_read->ran == REACH_NONE)
    {
        command_line_message_put(&(MessageCfg){.id = "reach.not-command-window-s",
                                               .out = &line,
                                               .names = (const char *const[]){"command"},
                                               .values = (const char *const[]){args->message_read->command},
                                               .count = 1u});
    }
    else
    {
        command_line_message_put(&(MessageCfg){.id = "reach.window-refused",
                                               .out = &line,
                                               .names = (const char *const[]){"command"},
                                               .values = (const char *const[]){args->message_read->command},
                                               .count = 1u});
    }
    (void)mmgr_line_finish(&line);
    EMBED_CALL(reach_answer_text, ReachCtx, .id = args->message_read->id,
               .mark = (args->message_read->ran == REACH_NONE) ? REACH_OTHER : REACH_REFUSED, .text = why);
}

int reach_take(const ReachCfg *args)
{
    int taken = 0;
    CliReachCommand *command = NULL;
    embed_word stamp = 0u;
    // each command runs in the order of its ticket, and its entry goes back before its thread wakes. That is because
    // the command's stack frame ends when its thread wakes
    while (reach_popped(&command, &stamp))
    {
        taken = 1;
        // A menu that the catalog of this program does not hold is the menu of another program. Its command goes on to
        // the next window. An empty menu is the menu of every window
        unsigned int menu = 0u;
        const int ours =
            (command->menu[0] == '\0') ||
            command_line_menu_by_name(&(CommandsWordCfg){.word_text = command->menu, .menu_pointer = &menu});
        command->ran = ours ? args->run(command->command, command->word_list, command->words) : REACH_NONE;
        // A kept command keeps its id, and the byte `held` tells its requester to wait on. Its thread wakes at once,
        // because the interface's answer to the process that sent it waits on that thread. The window holds one command
        // at a time, and thus it refuses a second hold
        if ((command->ran == REACH_HOLD) && !s_interface.held)
        {
            VerbaLinea id_line = {s_interface.held_id, sizeof(s_interface.held_id), 0ULL};
            mmgr_line_put(&id_line, command->id);
            s_interface.held = mmgr_line_finish(&id_line) != 0ULL;
            EMBED_CALL(reach_answer_text, ReachCtx, .id = command->id,
                       .mark = s_interface.held ? REACH_HELD : REACH_REFUSED,
                       .text = s_interface.held ? NULL : command_line_message("reach.command-id-too-long"));
        }
        else
        {
            EMBED_CALL(reach_answer, ReachCtx, .message_read = command);
        }
        EMBED_CALL(reach_released, ReachCtx, .stamp = stamp);
        EMBED_CALL(reach_wake, ReachCtx, .message = command);
    }
    return taken;
}

void reach_held_answer(const ReachCfg *args)
{
    if (!s_interface.held)
    {
        return;
    }
    s_interface.held = 0;
    EMBED_CALL(reach_answer_text, ReachCtx, .id = s_interface.held_id, .mark = args->done ? REACH_DONE : REACH_REFUSED,
               .text = args->text);
}

void reach_close(void)
{
    EMBED_CALL(embed_atomic_u32_table.store, EmbedAtomicU32StoreCfg, .word = &s_interface.closed, .value = 1u);
    EMBED_ATOMIC_ORDERED();
    reach_held_answer(&(ReachCfg){.done = 0, .text = command_line_message("reach.window-closed-before-answer")});
    reach_refused_all();
    EMBED_CALL(embed_atomic_uptr_table.store, EmbedAtomicUptrStoreCfg, .word = &s_interface.woken, .value = 0u);
    s_interface.key[0] = '\0';
}
