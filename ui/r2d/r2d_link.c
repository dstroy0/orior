// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_link.c: the end of the link that r2d holds (r2d_link.h). The watch of the replaces sends each replace of the
// view to tab, with the count of the edit. The reader takes the messages of tab on a thread of its own. A whole text
// waits in the cell of the messages until the window thread applies it, and the reader goes on after that. A quit, or
// the loss of the link, closes the window
#include "r2d.h"

// the time that the reader waits for each message, and the time that it waits for the window to apply a text
#define R2D_READ_WAIT_MS 250ULL
#define R2D_APPLY_WAIT_NS (250ULL * 1000000ULL)
// the joins of the link that r2d tries, with the pause between them, while tab binds the process of r2d to its part
#define R2D_JOIN_TRIES 100u
#define R2D_JOIN_PAUSE_MS 50ULL

// The replace that writes a whole text of tab over the text of the view. The watch of the replaces knows it by its
// place, and does not send it back to tab. Only the window thread writes it
static ViewInput s_applied;

// The message `mark` sent to tab on the edit channel, with `head` and then the `length` bytes of `text`. A message
// with a text goes through a cell on the temporary tier, as the send copies it and the call gives it back
static void r2d_message_sent(const R2d *r2d, unsigned int mark, const R2dHead *head, const char *text,
                             unsigned long long length)
{
    const unsigned long long size = R2D_HEAD_BYTES + length;
    char small[R2D_HEAD_BYTES];
    char *const body = (length == 0ULL) ? small : (char *)g_platform_guard->temporary_buf_alloc(size, g_r2d_owner);
    if (body == NULL)
    {
        return;
    }
    // a mark is one of the bytes of r2d_link.h
    body[0] = (char)mark;
    memor.cpy(&(MemoriaCfg){.dst = body + 1, .src = head, .bytes = sizeof(*head)});
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = body + R2D_HEAD_BYTES, .src = text, .bytes = length});
    }
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    unsigned long long delivered = 0ULL;
    (void)EMBED_CALL(ipc_err_msg.send, IpcErrMsgCfg, .err_msg = &why, .client = r2d->client,
                     .channel = r2d->channel_edits, .body = body, .size = size, .delivered = &delivered);
    if (body != small)
    {
        g_platform_guard->buf_release(body, g_r2d_owner);
    }
}

// the count of the next edit of r2d, which the edit carries
static unsigned long long r2d_sequence_next(R2d *r2d)
{
    const embed_atomic_word_value next =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->sent) + 1u;
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->sent, .value = next);
    return (unsigned long long)next;
}

// A replace of the view sent to tab. It comes on the thread that holds the claim of the views, and calls no view. The
// replace of a whole text of tab does not go back
static void r2d_replaced(const char *key, const ViewInput *input)
{
    (void)key;
    R2d *const r2d = &g_r2d;
    if ((input == &s_applied) || (r2d->client == NULL))
    {
        return;
    }
    const R2dHead head = {
        .sequence = r2d_sequence_next(r2d), .from = input->from, .to = input->to, .drag = input->drag};
    r2d_message_sent(r2d, R2D_MARK_REPLACE, &head, input->text, input->length);
}

static const ViewWatcher s_watcher = {.replaced = r2d_replaced};

void r2d_link_sent(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const R2dHead head = {.sequence = r2d_sequence_next(r2d)};
    r2d_message_sent(r2d, args->mark, &head, NULL, 0ULL);
}

// The comparison of a whole text of tab with the text of the view. The context holds the text of tab, and the answer
// goes into it
typedef struct
{
    const char *text;
    unsigned long long length;
    int same;
} R2dCompared;

static void r2d_text_compared(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the comparison that the call gave
    R2dCompared *const compared = (R2dCompared *)args->context;
    compared->same = (args->length == compared->length) &&
                     (memor.cmp(&(MemoriaCfg){.src = args->text, .other = compared->text, .bytes = args->length}) == 0);
}

// The text `text` of `length` bytes written over the whole text of the view as one replace. The cursor and its anchor
// go back to where they were, and the view keeps them inside its text
static void r2d_text_applied(R2d *r2d, const char *text, unsigned long long length)
{
    Position cursor = {0ULL, 0ULL};
    Position anchor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = r2d->view_key, .cursor = &cursor,
                     .anchor = &anchor);
    DocumentMarks marks;
    const unsigned long long last =
        (document_marks(r2d->view_key, &marks) && (marks.lines != 0ULL)) ? (marks.lines - 1ULL) : 0ULL;
    unsigned long long units = 0ULL;
    (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = r2d->view_key, .line = last,
                     .count = &units, .dst = NULL, .capacity = 0ULL, .from = 0ULL);
    s_applied = (ViewInput){.type = VIEW_REPLACE,
                            .text = text,
                            .length = length,
                            .from = {0ULL, 0ULL},
                            .to = {last, units},
                            .drag = VIEW_DRAG_NONE};
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = r2d->view_key, .input = &s_applied, .err_msg = &why);
    const ViewInput placed = {.type = VIEW_POSITION, .row = cursor.line, .column = cursor.col};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = r2d->view_key, .input = &placed, .err_msg = &why);
}

// The command of tab in the cell run, where its name fits a line of the catalog and the menu R2D_MENU holds it
static void r2d_command_taken(R2d *r2d)
{
    char name[LABEL_MAX_LEN];
    const unsigned long long length = r2d->received_size - R2D_HEAD_BYTES;
    if (length < sizeof(name))
    {
        memor.cpy(&(MemoriaCfg){.dst = name, .src = r2d->received_cell + R2D_HEAD_BYTES, .bytes = length});
        name[length] = '\0';
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = name);
    }
}

void r2d_message_taken(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->waiting) == 0u)
    {
        return;
    }
    if (r2d->received_cell[0] == R2D_MARK_COMMAND)
    {
        r2d_command_taken(r2d);
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->waiting, .value = 0u);
        embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->waiting});
        return;
    }
    R2dHead head;
    memor.cpy(&(MemoriaCfg){.dst = &head, .src = r2d->received_cell + 1, .bytes = sizeof(head)});
    const char *const text = r2d->received_cell + R2D_HEAD_BYTES;
    const unsigned long long length = r2d->received_size - R2D_HEAD_BYTES;
    // A text older than the last edit of r2d does not hold that edit. Tab sends the text again after it applies the
    // edit, and r2d applies that text
    const unsigned long long sent =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->sent);
    if (head.sequence >= sent)
    {
        R2dCompared compared = {.text = text, .length = length, .same = 0};
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = r2d->view_key, .each = r2d_text_compared,
                         .context = &compared);
        if (!compared.same)
        {
            r2d_text_applied(r2d, text, length);
        }
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->waiting, .value = 0u);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->waiting});
}

// the link ended, by a quit of tab or by its loss: the window wakes and closes
static void r2d_link_ended(R2d *r2d)
{
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->ended, .value = 1u);
    EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
}

// The whole text or the command in the cell given to the window thread. The reader waits until the window thread takes
// it, or until r2d ends
static void r2d_message_given(R2d *r2d)
{
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->waiting, .value = 1u);
    EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
    while ((EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->waiting) != 0u) &&
           (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->stopped) == 0u))
    {
        (void)embed_word_wait(
            &(EmbedWordWaitCfg){.word = &r2d->waiting, .old_value = 1u, .nanoseconds = R2D_APPLY_WAIT_NS});
    }
}

// The reader, until r2d ends. A next that answers none before its wait ends found the reader of the client ended, and
// so r2d lost the link
static void r2d_read(void *context)
{
    R2d *const r2d = (R2d *)context;
    char channel[NAME_MAX_LEN];
    char from[NAME_MAX_LEN];
    while (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->stopped) == 0u)
    {
        r2d->received = mmgr_line_over(r2d->received_cell, R2D_RECEIVED_BYTES + 1ULL);
        const unsigned long long begun = clock_milliseconds();
        const int got = EMBED_CALL(ipc_client.next, IpcClientCfg, .client = r2d->client, .wait = R2D_READ_WAIT_MS,
                                   .channel_out = channel, .from = from, .body_verba_linea_pointer = &r2d->received);
        if (!got)
        {
            if ((clock_milliseconds() - begun) < (R2D_READ_WAIT_MS / 2ULL))
            {
                r2d_link_ended(r2d);
                return;
            }
            continue;
        }
        const unsigned long long size = mmgr_line_finish(&r2d->received);
        const char mark = (size != 0ULL) ? r2d->received_cell[0] : '\0';
        if (mark == R2D_MARK_QUIT)
        {
            r2d_link_ended(r2d);
            return;
        }
        if (((mark == R2D_MARK_TEXT) || (mark == R2D_MARK_COMMAND)) && (size >= R2D_HEAD_BYTES))
        {
            r2d->received_size = size;
            r2d_message_given(r2d);
        }
    }
}

int r2d_link_joined(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // The cell lives for the whole run, as each whole text of tab comes into it. No call holds that lifetime, and so it
    // goes on the persistent tier
    r2d->received_cell = (char *)g_platform_guard->persistent_buf_alloc(R2D_RECEIVED_BYTES + 1ULL, g_r2d_owner);
    if (r2d->received_cell == NULL)
    {
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = command_line_message("r2d.link-cell-not-there"));
        return 0;
    }
    char reason[ERR_MSG_MAX_LEN];
    VerbaLinea why = mmgr_line_over(reason, sizeof(reason));
    for (unsigned int tried = 0u; (r2d->client == NULL) && (tried < R2D_JOIN_TRIES); tried += 1u)
    {
        why = mmgr_line_over(reason, sizeof(reason));
        r2d->client = EMBED_CALL(ipc_err_msg_address.join, IpcErrMsgAddressCfg, .err_msg = &why,
                                 .address_read = r2d->address, .key = r2d->key);
        if (r2d->client == NULL)
        {
            platform_paused(R2D_JOIN_PAUSE_MS);
        }
    }
    const int joined = (r2d->client != NULL) &&
                       EMBED_CALL(ipc_err_msg.listen, IpcErrMsgCfg, .err_msg = &why, .client = r2d->client,
                                  .channel = r2d->channel_text) &&
                       platform_worker_started(&r2d->reader, r2d_read, r2d);
    if (!joined)
    {
        (void)mmgr_line_finish(&why);
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = reason);
        if (r2d->client != NULL)
        {
            EMBED_CALL(ipc_client.leave, IpcClientCfg, .client = r2d->client);
            r2d->client = NULL;
        }
        g_platform_guard->buf_release(r2d->received_cell, g_r2d_owner);
        r2d->received_cell = NULL;
        return 0;
    }
    view_replaces_watch(&(ViewAtCfg){.watcher = &s_watcher});
    const R2dHead head = {.sequence = 0ULL};
    r2d_message_sent(r2d, R2D_MARK_OPENED, &head, NULL, 0ULL);
    return 1;
}

void r2d_link_left(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const R2dHead head = {.sequence =
                              EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->sent)};
    r2d_message_sent(r2d, R2D_MARK_CLOSED, &head, NULL, 0ULL);
    view_replaces_watch(&(ViewAtCfg){.watcher = NULL});
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->stopped, .value = 1u);
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->waiting, .value = 0u);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->waiting});
    platform_worker_joined(&r2d->reader);
    EMBED_CALL(ipc_client.leave, IpcClientCfg, .client = r2d->client);
    r2d->client = NULL;
    g_platform_guard->buf_release(r2d->received_cell, g_r2d_owner);
    r2d->received_cell = NULL;
}
