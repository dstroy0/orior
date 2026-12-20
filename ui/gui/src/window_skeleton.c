// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_skeleton.c: a tab's .skeleton open in r2d, the skeleton editor in a window of its own (r2d_link.h). The tab
// stays a view of the file's text and keeps its undo. Open As skeleton starts r2d on the file of the tab and holds a
// link to it. Each edit of r2d comes to the view of the tab, and each change of the text of the tab goes back to r2d.
// A command of the r2d menu goes to the r2d of its tab. Open As text, or the close of the tab, ends r2d
#include "../../../includes/comms/comms.h"
#include "../../../includes/comms/interface.h"
#include "../../../includes/messages/messages.h"
#include "../../cli/src/servers/sheets.h"
#include "../../r2d/r2d_link.h"
#include "window_internal.h"

// the time that a message of r2d waits for the window thread before it looks again at whether the link ends
#define WINDOW_SKELETON_WAIT_NS (250ULL * 1000000ULL)

// The states of a link: free, open on a tab, and left. A left link waits for the end of r2d before its place frees
#define WINDOW_SKELETON_FREE 0u
#define WINDOW_SKELETON_OPEN 1u
#define WINDOW_SKELETON_LEFT 2u

// One link to an r2d. `view_key` is the key of the tab, and `key` the key of the part of r2d. `serial` is the serial of
// the text that r2d holds last. `applied` is the count of the last edit of r2d that the tab applied. `due` asks for the
// whole text again, and `closed` tells that r2d closed.
//
// A message of r2d waits in `body` and `size` while `given` is 1, until the window thread applies it. `stopping` frees
// that wait while the link ends
typedef struct
{
    unsigned int state;
    unsigned int listener;
    PlatformProgram program;
    char view_key[NAME_MAX_LEN];
    char key[COMMS_KEY];
    char channel_text[R2D_CHANNEL_BYTES];
    unsigned long long serial;
    embed_atomic_word applied;
    embed_atomic_word due;
    embed_atomic_word closed;
    embed_atomic_word given;
    embed_atomic_word stopping;
    const char *body;
    unsigned long long size;
} WindowSkeletonLink;

// The links, at the bound of r2d_link.h, and the key of the part of tab that holds every link. Only the window thread
// opens and ends a link. The thread of the messages of a link reads only its own link
static struct
{
    WindowSkeletonLink links[R2D_LINKS];
    char key[COMMS_KEY];
} s_skeleton;

// the link of the tab under `key`, open or left, or NULL
static WindowSkeletonLink *window_skeleton_link(const char *key)
{
    for (unsigned int at = 0u; at < R2D_LINKS; at += 1u)
    {
        WindowSkeletonLink *const link = &s_skeleton.links[at];
        if ((link->state == WINDOW_SKELETON_OPEN) &&
            cellul.eq(&(CatenaFinitaCfg){.src = link->view_key, .other = key, .cap = NAME_MAX_LEN}))
        {
            return link;
        }
    }
    return NULL;
}

// A message of r2d, on the thread of the messages of r2d. The message waits for the window thread, as only that thread
// writes the views. The wait ends early where the link ends
static int window_skeleton_received(const CommsRecvCfg *args)
{
    // Explicit cast reads the context as the link that the listen gave
    WindowSkeletonLink *const link = (WindowSkeletonLink *)args->context;
    if (args->size < 1ULL)
    {
        return 1;
    }
    link->body = args->body;
    link->size = args->size;
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->given, .value = 1u);
    if (g_window_woken != NULL)
    {
        g_window_woken();
    }
    while ((EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &link->given) != 0u) &&
           (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &link->stopping) == 0u))
    {
        (void)embed_word_wait(
            &(EmbedWordWaitCfg){.word = &link->given, .old_value = 1u, .nanoseconds = WINDOW_SKELETON_WAIT_NS});
    }
    return 1;
}

// The part of tab that holds every link, registered once. It listens on the edit channel of each link, and sends on
// the text channel of each link
static int window_skeleton_keyed(VerbaLinea *err_msg)
{
    if (s_skeleton.key[0] != '\0')
    {
        return 1;
    }
    static const char *const s_grant[1] = {R2D_CHANNEL_GRANT};
    return EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = "skeleton", .has_process = 0, .process = 0u,
                      .listen = s_grant, .listens = 1u, .send_grant = s_grant, .send_grants = 1u,
                      .key_out = s_skeleton.key, .err_msg = err_msg);
}

// The path of r2d, beside the program of tab, into `path`, sized for PATH_MAX_LEN. 1, or 0 where it does not fit
static int window_skeleton_program(char *path)
{
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = path,
                    .capacity_bytes = PATH_MAX_LEN))
    {
        return 0;
    }
    const unsigned long long folder =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}), .set = "/\\");
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    line.at = folder;
    mmgr_line_put(&line, "r2d");
    mmgr_line_put(&line, g_system_facts.program_end);
    return mmgr_line_finish(&line) != 0ULL;
}

// The link at `at` opened on the tab under `key`, whose file is `relative` from the top of the tree `root`. The tab
// registers the part of r2d with no process, as the interface refuses a join until it binds. Then r2d starts at the
// width `width` of the window of tab, and its process binds to the part. 1, or 0 with why given and the part let go
static int window_skeleton_started(unsigned int at, const char *key, const char *root, const char *relative,
                                   unsigned int width, VerbaLinea *err_msg)
{
    WindowSkeletonLink *const link = &s_skeleton.links[at];
    memor.set(&(MemoriaCfg){.dst = link, .val = 0, .bytes = sizeof(*link)});
    char address[PATH_MAX_LEN];
    char channel_edits[R2D_CHANNEL_BYTES];
    char name[NAME_MAX_LEN];
    VerbaLinea named = mmgr_line_over(name, sizeof(name));
    mmgr_line_put(&named, "r2d/");
    mmgr_line_decimal(&named, at, 1u);
    const char *const listen[1] = {link->channel_text};
    const char *const send[1] = {channel_edits};
    const int registered = (mmgr_line_finish(&named) != 0ULL) &&
                           EMBED_CALL(r2d_channel_named, R2dLinkCfg, .channel_out = link->channel_text, .link = at,
                                      .tail = R2D_CHANNEL_TEXT) &&
                           EMBED_CALL(r2d_channel_named, R2dLinkCfg, .channel_out = channel_edits, .link = at,
                                      .tail = R2D_CHANNEL_EDITS) &&
                           EMBED_CALL(comms_ipc_address.open, IpcAddressCfg, .address = address, .err_msg = err_msg) &&
                           window_skeleton_keyed(err_msg) &&
                           EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = name, .has_process = 0,
                                      .process = 0u, .listen = listen, .listens = 1u, .send_grant = send,
                                      .send_grants = 1u, .key_out = link->key, .err_msg = err_msg);
    if (!registered)
    {
        return 0;
    }
    char program[PATH_MAX_LEN];
    char number[16];
    VerbaLinea counted = mmgr_line_over(number, sizeof(number));
    mmgr_line_decimal(&counted, at, 1u);
    (void)mmgr_line_finish(&counted);
    char pixels[16];
    VerbaLinea wide = mmgr_line_over(pixels, sizeof(pixels));
    mmgr_line_decimal(&wide, width, 1u);
    (void)mmgr_line_finish(&wide);
    const PlatformSetting settings[5] = {{R2D_SETTING_ADDRESS, address},
                                         {R2D_SETTING_KEY, link->key},
                                         {R2D_SETTING_LINK, number},
                                         {R2D_SETTING_ROOT, root},
                                         {R2D_SETTING_WIDTH, pixels}};
    const char *const words[3] = {program, relative, NULL};
    const int started =
        EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = s_skeleton.key, .channel = channel_edits, .queued = 0,
                   .recv = window_skeleton_received, .context = link, .listener = &link->listener,
                   .err_msg = err_msg) &&
        window_skeleton_program(program) &&
        EMBED_CALL(words_err_msg_internal.spawn, WordsErrMsgCtx, .words = words, .err_msg = err_msg,
                   .spawned = &link->program, .folder = NULL, .settings = settings, .count = 5u, .detached = 1);
    if (!started)
    {
        if (link->listener != 0u)
        {
            EMBED_CALL(comms_listener.unlisten, CommsListenerCfg, .listener_value = link->listener);
        }
        EMBED_CALL(comms_process.leave, CommsProcessCfg, .key = link->key);
        return 0;
    }
    // The number of a process fits in 32 bits on each system that tab runs on, and the comms keep it in that width
    EMBED_CALL(comms_process.bind, CommsProcessCfg, .key = link->key, .process = (unsigned int)link->program.id);
    memor.cpy(&(MemoriaCfg){.dst = link->view_key,
                            .src = key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = NAME_MAX_LEN - 1u}) + 1u});
    link->state = WINDOW_SKELETON_OPEN;
    return 1;
}

// The link ended. A link that r2d did not close sends the quit first. The wait of a message of r2d ends, the listener
// goes, and the part of r2d leaves. The place frees once r2d ends
static void window_skeleton_left(WindowSkeletonLink *link)
{
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &link->closed) == 0u)
    {
        const char quit[R2D_HEAD_BYTES] = {R2D_MARK_QUIT};
        char reason[ERR_MSG_MAX_LEN];
        VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
        unsigned long long delivered = 0ULL;
        (void)EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = s_skeleton.key,
                         .channel = link->channel_text, .body = quit, .size = sizeof(quit), .delivered = &delivered,
                         .err_msg = &why);
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->stopping, .value = 1u);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &link->given});
    EMBED_CALL(comms_listener.unlisten, CommsListenerCfg, .listener_value = link->listener);
    EMBED_CALL(comms_process.leave, CommsProcessCfg, .key = link->key);
    link->state = WINDOW_SKELETON_LEFT;
}

// The whole text of the tab sent to r2d, with the count of the last edit of r2d that the tab applied. The body goes
// through a cell on the temporary tier, as the send copies it and the call gives it back
static void window_skeleton_text_each(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the link that the call gave
    WindowSkeletonLink *const link = (WindowSkeletonLink *)args->context;
    if (args->length > CLI_SHEETS_TEXT)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.cannot-open-file"), .failed = 1});
        window_skeleton_left(link);
        return;
    }
    const unsigned long long size = R2D_HEAD_BYTES + args->length;
    char *const body = (char *)g_platform_guard->temporary_buf_alloc(size, g_skeleton_owner);
    if (body == NULL)
    {
        return;
    }
    const R2dHead head = {.sequence =
                              EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &link->applied)};
    body[0] = R2D_MARK_TEXT;
    memor.cpy(&(MemoriaCfg){.dst = body + 1, .src = &head, .bytes = sizeof(head)});
    memor.cpy(&(MemoriaCfg){.dst = body + R2D_HEAD_BYTES, .src = args->text, .bytes = args->length});
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    unsigned long long delivered = 0ULL;
    (void)EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = s_skeleton.key,
                     .channel = link->channel_text, .body = body, .size = size, .delivered = &delivered,
                     .err_msg = &why);
    g_platform_guard->buf_release(body, g_skeleton_owner);
}

// The message of r2d that waits on the link applied to the view of the tab. A replace writes its text over its span.
// An undo or a redo runs on the view, and r2d gets the whole text after it, as only the tab knows what it changed. The
// opening of r2d asks for the whole text, and its close ends the link
static void window_skeleton_applied(WindowSkeletonLink *link)
{
    const char mark = link->body[0];
    R2dHead head;
    memor.set(&(MemoriaCfg){.dst = &head, .val = 0, .bytes = sizeof(head)});
    if (link->size >= R2D_HEAD_BYTES)
    {
        memor.cpy(&(MemoriaCfg){.dst = &head, .src = link->body + 1, .bytes = sizeof(head)});
    }
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    if ((mark == R2D_MARK_REPLACE) && (link->size >= R2D_HEAD_BYTES))
    {
        const ViewInput input = {.type = VIEW_REPLACE,
                                 .text = link->body + R2D_HEAD_BYTES,
                                 .length = link->size - R2D_HEAD_BYTES,
                                 .from = head.from,
                                 .to = head.to,
                                 .drag = head.drag};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = link->view_key, .input = &input, .err_msg = &why);
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->applied,
                   .value = (embed_atomic_word_value)head.sequence);
        // r2d holds this edit already, and so the text after it is the text that r2d holds
        DocumentMarks marks;
        if (document_marks(link->view_key, &marks))
        {
            link->serial = marks.serial;
        }
    }
    else if ((mark == R2D_MARK_UNDO) || (mark == R2D_MARK_REDO))
    {
        const ViewInput input = {.type = EDITOR_VIEW_KEY, .name = (mark == R2D_MARK_UNDO) ? "undo" : "redo"};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = link->view_key, .input = &input, .err_msg = &why);
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->applied,
                   .value = (embed_atomic_word_value)head.sequence);
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->due, .value = 1u);
    }
    else if (mark == R2D_MARK_OPENED)
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->due, .value = 1u);
    }
    else if (mark == R2D_MARK_CLOSED)
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->closed, .value = 1u);
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &link->given, .value = 0u);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &link->given});
}

// The tab under `key` open in r2d where `on` is 1, and back to its text where it is 0. 1, or 0 with a notice where r2d
// does not start, or where R2D_LINKS tabs are open in r2d
int window_skeleton_set(const GuiWindowCtx *args)
{
    if (!args->on)
    {
        EMBED_CALL(window_skeleton_closed, GuiWindowCtx, .window = args->window, .key = args->key);
        return 1;
    }
    if (window_skeleton_link(args->key) != NULL)
    {
        return 1;
    }
    unsigned int at = 0u;
    while ((at < R2D_LINKS) && (s_skeleton.links[at].state != WINDOW_SKELETON_FREE))
    {
        at += 1u;
    }
    const unsigned int tab = EMBED_CALL(window_tab_at, GuiWindowCtx, .name = args->key);
    const char *const root = command_line_root();
    char relative[PATH_MAX_LEN];
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    const int started = (at < R2D_LINKS) && (root != NULL) && (tab < editor_view_count()) &&
                        view_path_at(&(ViewAtCfg){.at = tab, .path_out = relative}) &&
                        window_skeleton_started(at, args->key, root, relative, args->window->frame.width, &why);
    if (!started)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.cannot-open-file"), .failed = 1});
        return 0;
    }
    return 1;
}

// The tab under `key` closed, or back to its text. Its r2d ends with it
void window_skeleton_closed(const GuiWindowCtx *args)
{
    WindowSkeletonLink *const link = window_skeleton_link(args->key);
    if (link != NULL)
    {
        window_skeleton_left(link);
    }
}

int window_skeleton_is(const GuiWindowCtx *args)
{
    return EMBED_CALL(r2d_command_named, R2dLinkCfg, .name = args->name);
}

// The command `name` sent to the r2d of the tab under the key in `words`, or of the tab on display where no word comes.
// The body holds the mark, a head and the name. It goes through a cell on the stack, as a name fits a line of the
// catalog. 1 where it went, and 2 with a notice where the tab is not open in r2d or the send fails
int window_skeleton_run(const GuiWindowCtx *args)
{
    args->window->pending = 1;
    const char *const key =
        (args->count != 0u) ? args->words[0] : EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    WindowSkeletonLink *const link = (key != NULL) ? window_skeleton_link(key) : NULL;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = LABEL_MAX_LEN});
    char body[R2D_HEAD_BYTES + LABEL_MAX_LEN];
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    unsigned long long delivered = 0ULL;
    int sent = 0;
    if ((link != NULL) && (length < LABEL_MAX_LEN))
    {
        memor.set(&(MemoriaCfg){.dst = body, .val = 0, .bytes = R2D_HEAD_BYTES});
        body[0] = R2D_MARK_COMMAND;
        memor.cpy(&(MemoriaCfg){.dst = body + R2D_HEAD_BYTES, .src = args->name, .bytes = length});
        sent = EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = s_skeleton.key,
                          .channel = link->channel_text, .body = body, .size = R2D_HEAD_BYTES + length,
                          .delivered = &delivered, .err_msg = &why);
    }
    if (!sent)
    {
        notice_post(&(NoticesCfg){.text = command_line_message("window-notice.tab-not-in-r2d"), .failed = 1});
        return 2;
    }
    return 1;
}

// Each link followed on the window thread. The tab applies a message of r2d that waits. A link that r2d closed ends.
// The whole text goes to r2d where the text of the tab changed, or where r2d asked for it. A left link frees its place
// once r2d ends
void window_skeleton_follow(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < R2D_LINKS; at += 1u)
    {
        WindowSkeletonLink *const link = &s_skeleton.links[at];
        if (link->state == WINDOW_SKELETON_LEFT)
        {
            long long code = 0;
            if (EMBED_CALL(spawned_internal.spawn_poll, SpawnedCtx, .spawned = &link->program, .code = &code) != 0)
            {
                EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &link->program);
                link->state = WINDOW_SKELETON_FREE;
            }
            continue;
        }
        if (link->state != WINDOW_SKELETON_OPEN)
        {
            continue;
        }
        if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &link->given) != 0u)
        {
            window_skeleton_applied(link);
            args->window->pending = 1;
        }
        if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &link->closed) != 0u)
        {
            window_skeleton_left(link);
            continue;
        }
        DocumentMarks marks;
        const int marked = document_marks(link->view_key, &marks);
        const int due = EMBED_CALL(embed_atomic_word_table.exchange, EmbedAtomicWordExchangeCfg, .word = &link->due,
                                   .value = 0u) != 0u;
        if (due || (marked && (marks.serial != link->serial)))
        {
            link->serial = marked ? marks.serial : link->serial;
            (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = link->view_key,
                             .each = window_skeleton_text_each, .context = link);
        }
    }
}
