// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_views.c: the files of the far tree that the window edits in the remote mode. The near end asks for a file's
// text and sends each input and save, and the far end opens, edits and saves the file (remote_views.h)
#include "../command_line/serial.h"
#include "remote_views.h"
#include "../command_line/command_line.h"
#include "../editor/document.h"
#include "../plugins/plugins.h"
#include "../servers/servers.h"
#include "remote_internal.h"
#include "remote_mode.h"
#include "remote_programs.h"

// The kinds of a message of the views: an open, a text, an input, a save, a save done, and a refusal. Last, a report of
// a far server's diagnostics of a file
#define VIEWS_OPEN 1u
#define VIEWS_TEXT 2u
#define VIEWS_INPUT 3u
#define VIEWS_SAVE 4u
#define VIEWS_SAVED 5u
#define VIEWS_REFUSED 6u
#define VIEWS_DIAGNOSTICS 7u
// the most reports that the far end holds for its step to send
#define VIEWS_QUEUED_MAX 64u
// the numbers of an input, eight bytes each
#define VIEWS_NUMBERS 17u

// The states of a file that the near end waits on: none, asked, its text came, and refused
#define VIEW_NONE 0u
#define VIEW_ASKED 1u
#define VIEW_CAME 2u
#define VIEW_REFUSED 3u

// One file that the near end waits on: its path and its state. Then its text in a movable cell, the text's bytes, and
// the reason of a refusal
typedef struct
{
    char path[CLI_PATH_MAX_LEN];
    unsigned int state;
    const CarcerMovableEntry *cell;
    unsigned long long size;
    char why[CLI_ERR_MSG_MAX_LEN];
} RemoteViewWait;

// The near end's files, whether texts or answers came since the last ask, and the reason of the last refused save.
// The gate of the mode holds each read and write
static struct
{
    RemoteViewWait waits[CLI_REMOTE_VIEWS_MAX];
    int changed;
    int refused;
    char refusal[CLI_ERR_MSG_MAX_LEN];
} s_views;

// The far end's reports that wait for its step: the link of each, and its message in a movable cell with its bytes.
// Then their count. The threads of the servers add them. A gate of its own holds them
typedef struct
{
    CliRemoteLink *link;
    unsigned int channel;
    const CarcerMovableEntry *message;
    unsigned long long size;
} RemoteViewQueued;

// The messages of the far end that wait for its step, the state of an owner of their own (serial.h)
static struct
{
    RemoteViewQueued queued[VIEWS_QUEUED_MAX];
    unsigned int count;
} s_far;

static CliSerial s_far_owner = CLI_SERIAL_INIT(s_far_owner);

// a message of `kind` for the file `path` with `size` bytes of `field` after it, sent on `link`: 1 where the link took
// it. The message lives in a temporary cell of the call
static int views_sent(CliRemoteLink *link, unsigned int kind, const char *path, const void *field,
                      unsigned long long size)
{
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
    unsigned char *const message =
        g_platform_guard->temporary_buf_alloc(1ULL + path_bytes + size + 1ULL, g_cli_remote_owner);
    if ((message == NULL) || (link == NULL))
    {
        g_platform_guard->persistent_buf_release(message, g_cli_remote_owner);
        return 0;
    }
    // a kind is one byte
    message[0] = (unsigned char)kind;
    memor.cpy(&(MemoriaCfg){.dst = message + 1, .src = path, .bytes = path_bytes});
    memor.cpy(&(MemoriaCfg){.dst = message + 1ULL + path_bytes, .src = field, .bytes = size});
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int sent = EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link, .channel = CLI_REMOTE_VIEWS,
                                .bytes = message, .size = 1ULL + path_bytes + size,
                                .err_msg = &err_msg) == CLI_REMOTE_QUEUED;
    g_platform_guard->persistent_buf_release(message, g_cli_remote_owner);
    return sent;
}

// the path of the file whose view is under `key`, NULL where the key is no file's
static const char *views_path_of(const char *key)
{
    const size_t head = sizeof(CLI_VIEW_KEY_HEAD) - 1u;
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = key, .cap = CLI_PATH_MAX_LEN + head,
                      .other = CLI_VIEW_KEY_HEAD, .other_cap = head)
               ? key + head
               : NULL;
}

// the wait of the file `path`, or a free one where none holds it and `free` is 1: its place, or NULL
static RemoteViewWait *views_wait_of(const char *path, int free)
{
    RemoteViewWait *found = NULL;
    RemoteViewWait *empty = NULL;
    for (unsigned int at = 0u; (found == NULL) && (at < CLI_REMOTE_VIEWS_MAX); at += 1u)
    {
        RemoteViewWait *const wait = &s_views.waits[at];
        const int used = wait->state != VIEW_NONE;
        found = (used && cellul.eq(&(CatenaFinitaCfg){.src = wait->path, .other = path, .cap = CLI_PATH_MAX_LEN}))
                    ? wait
                    : NULL;
        empty = ((empty == NULL) && !used) ? wait : empty;
    }
    return (found != NULL) ? found : (free ? empty : NULL);
}

// the wait `wait` let go, its cell with it
static void views_wait_freed(RemoteViewWait *wait)
{
    if (wait->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(wait->cell, g_cli_remote_owner);
    }
    memor.set(&(MemoriaCfg){.dst = wait, .val = 0, .bytes = sizeof(*wait)});
}

// One read of the text of a far file, given to the owner: its path, the reason of a refusal, and the answer. Then the
// cell of the text that came, with its bytes. The cell leaves the wait to the caller. The caller gives it back
typedef struct
{
    const char *path;
    VerbaLinea *err_msg;
    int answer;
    const CarcerMovableEntry *cell;
    unsigned long long size;
} RemoteViewRead;

// the wait of the far file read, asked where none waits, on the thread of the owner
static void views_text_owned(void *context)
{
    // Explicit cast reads the context as the read that the caller gave
    RemoteViewRead *const read = (RemoteViewRead *)context;
    RemoteViewWait *const wait = views_wait_of(read->path, 1);
    read->answer = CLI_REMOTE_VIEW_WAITS;
    if (wait == NULL)
    {
        mmgr_line_put(read->err_msg, "the near end waits on too many files of the far host");
        read->answer = CLI_REMOTE_VIEW_REFUSED;
    }
    else if (wait->state == VIEW_NONE)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = wait->path, .src = read->path, .cap = sizeof(wait->path)});
        wait->state = VIEW_ASKED;
        if (!views_sent(cli_remote_mode_link(), VIEWS_OPEN, read->path, NULL, 0ULL))
        {
            views_wait_freed(wait);
            mmgr_line_put(read->err_msg, "the link to the far host takes no open now");
            read->answer = CLI_REMOTE_VIEW_REFUSED;
        }
    }
    else if (wait->state == VIEW_REFUSED)
    {
        mmgr_line_put(read->err_msg, wait->why);
        views_wait_freed(wait);
        read->answer = CLI_REMOTE_VIEW_REFUSED;
    }
    else if (wait->state == VIEW_CAME)
    {
        // the movable cell of the text goes to the caller, and the wait ends without it
        read->cell = wait->cell;
        read->size = wait->size;
        wait->cell = NULL;
        views_wait_freed(wait);
        read->answer = CLI_REMOTE_VIEW_CAME;
    }
}

int cli_remote_view_text(const char *path, CliRemoteViewEach each, void *context, VerbaLinea *err_msg)
{
    RemoteViewRead read = {path, err_msg, CLI_REMOTE_VIEW_WAITS, NULL, 0ULL};
    cli_serial_run(cli_remote_owner(), views_text_owned, &read);
    // the call reads the text into a copy of its own, on its own thread, and passes the copy on
    char *copy = NULL;
    if (read.cell != NULL)
    {
        copy = g_platform_guard->temporary_buf_alloc(read.size + 1ULL, g_cli_remote_owner);
        if (copy != NULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = read.cell, .offset = 0ULL, .dst = copy, .bytes = read.size});
        }
        (void)g_platform_guard->movable_buf_release(read.cell, g_cli_remote_owner);
        read.answer = (copy != NULL) ? CLI_REMOTE_VIEW_CAME : CLI_REMOTE_VIEW_REFUSED;
    }
    if (copy != NULL)
    {
        each(context, copy, read.size);
        g_platform_guard->persistent_buf_release(copy, g_cli_remote_owner);
    }
    else if ((read.answer == CLI_REMOTE_VIEW_REFUSED) && (err_msg->at == 0ULL))
    {
        mmgr_line_put(err_msg, "the cells cannot meet the text of the far file");
    }
    return read.answer;
}

// One message of the views given to the owner: its kind, its path, its field and its bytes. Then whether it went, and
// the line that takes the reason of a refusal
typedef struct
{
    unsigned int kind;
    const char *path;
    const unsigned char *field;
    unsigned long long size;
    int sent;
    char *why;
} RemoteViewSend;

// the message sent to the far host, on the thread of the owner
static void views_sent_owned(void *context)
{
    // Explicit cast reads the context as the message that the caller gave
    RemoteViewSend *const send = (RemoteViewSend *)context;
    send->sent = (send->path != NULL) &&
                 views_sent(cli_remote_mode_link(), send->kind, send->path, send->field, send->size);
}

// whether a view changed since the last read, and the mark cleared, on the thread of the owner
static void views_changed_owned(void *context)
{
    // Explicit cast reads the context as the answer of the caller
    RemoteViewSend *const send = (RemoteViewSend *)context;
    send->sent = s_views.changed;
    s_views.changed = 0;
}

// whether the far host refused a view since the last read, its reason into the caller's line, on the thread of the
// owner
static void views_refused_owned(void *context)
{
    // Explicit cast reads the context as the answer of the caller
    RemoteViewSend *const send = (RemoteViewSend *)context;
    send->sent = s_views.refused;
    if (s_views.refused)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = send->why, .src = s_views.refusal, .cap = CLI_ERR_MSG_MAX_LEN});
    }
    s_views.refused = 0;
}

void cli_remote_view_input(const char *key, const CliViewInput *input)
{
    const char *const path = views_path_of(key);
    if (path == NULL)
    {
        return;
    }
    const char *const name = (input->name != NULL) ? input->name : "";
    const unsigned long long name_bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_NAME_MAX_LEN}) + 1ULL;
    const unsigned long long text_bytes = (input->text != NULL) ? input->length : 0ULL;
    const unsigned long long size = (VIEWS_NUMBERS * 8ULL) + name_bytes + text_bytes;
    unsigned char *const field = g_platform_guard->temporary_buf_alloc(size, g_cli_remote_owner);
    if (field == NULL)
    {
        return;
    }
    // The numbers in the order of the input, a signed number as its two's complement
    const unsigned long long numbers[VIEWS_NUMBERS] = {input->type,
                                                       input->name != NULL,
                                                       input->pointer,
                                                       input->row,
                                                       input->column,
                                                       input->clicks,
                                                       (unsigned long long)(long long)input->shift,
                                                       input->top,
                                                       input->rows,
                                                       input->columns,
                                                       (unsigned long long)(long long)input->gutter,
                                                       (unsigned long long)input->wheel_rows,
                                                       input->from.line,
                                                       input->from.col,
                                                       input->to.line,
                                                       input->to.col,
                                                       text_bytes};
    for (unsigned int at = 0u; at < VIEWS_NUMBERS; at += 1u)
    {
        remote_number_put(&field[at * 8u], numbers[at], 8u);
    }
    memor.cpy(&(MemoriaCfg){.dst = field + (VIEWS_NUMBERS * 8ULL), .src = name, .bytes = name_bytes});
    memor.cpy(
        &(MemoriaCfg){.dst = field + (VIEWS_NUMBERS * 8ULL) + name_bytes, .src = input->text, .bytes = text_bytes});
    RemoteViewSend send = {VIEWS_INPUT, path, field, size, 0, NULL};
    cli_serial_run(cli_remote_owner(), views_sent_owned, &send);
    g_platform_guard->persistent_buf_release(field, g_cli_remote_owner);
}

int cli_remote_view_save(const char *key, VerbaLinea *err_msg)
{
    const char *const path = views_path_of(key);
    RemoteViewSend send = {VIEWS_SAVE, path, NULL, 0ULL, 0, NULL};
    cli_serial_run(cli_remote_owner(), views_sent_owned, &send);
    const int sent = send.sent;
    if (!sent)
    {
        mmgr_line_put(err_msg, "the link to the far host takes no save now");
    }
    return sent;
}

int cli_remote_views_changed(void)
{
    RemoteViewSend read = {0u, NULL, NULL, 0ULL, 0, NULL};
    cli_serial_run(cli_remote_owner(), views_changed_owned, &read);
    return read.sent;
}

int cli_remote_views_refused(char *why)
{
    RemoteViewSend read = {0u, NULL, NULL, 0ULL, 0, why};
    cli_serial_run(cli_remote_owner(), views_refused_owned, &read);
    return read.sent;
}

void cli_remote_views_taken(const unsigned char *bytes, unsigned long long size)
{
    if (size < 2ULL)
    {
        return;
    }
    // the path ends at its 0 inside the body
    const char *const path = (const char *)&bytes[1];
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = size - 1ULL}) + 1ULL;
    if ((1ULL + path_bytes) > size)
    {
        return;
    }
    const unsigned char *const field = bytes + 1ULL + path_bytes;
    const unsigned long long field_size = size - 1ULL - path_bytes;
    if (bytes[0] == VIEWS_DIAGNOSTICS)
    {
        // The far server's report goes to this window's problems as a report of its own servers would. Its cell is
        // the servers' own, and the problems give it back as the servers' report
        const CarcerMovableEntry *const report =
            (field_size != 0ULL) ? g_platform_guard->movable_buf_alloc(field_size, g_cli_servers_owner) : NULL;
        if (report != NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .src = field, .bytes = field_size});
        }
        const CliServersSink sink =
            cli_servers_problems_sink(&(CliServersProblemsCfg){.root = cli_command_line_root()});
        int taken = 0;
        EMBED_CALL(sink.diagnostics, CliServerDiagnosticsCfg, .context = sink.context, .path = path, .item = NULL,
                   .count = 0u, .report = report, .taken = &taken);
        if ((report != NULL) && !taken)
        {
            cli_servers_report_release(&(CliServersReportCfg){.report = report});
        }
        return;
    }
    RemoteViewWait *const wait = views_wait_of(path, 0);
    if ((bytes[0] == VIEWS_TEXT) && (wait != NULL) && (wait->state == VIEW_ASKED))
    {
        wait->cell = g_platform_guard->movable_buf_alloc(field_size + 1ULL, g_cli_remote_owner);
        wait->state = (wait->cell != NULL) ? VIEW_CAME : VIEW_REFUSED;
        wait->size = field_size;
        if (wait->cell != NULL)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = wait->cell, .offset = 0ULL, .src = field, .bytes = field_size});
        }
        else
        {
            (void)cellul.copy(&(CatenaFinitaCfg){
                .dst = wait->why, .src = "the cells cannot meet the text of the far file", .cap = sizeof(wait->why)});
        }
    }
    else if ((bytes[0] == VIEWS_REFUSED) && (wait != NULL) && (wait->state == VIEW_ASKED))
    {
        wait->state = VIEW_REFUSED;
        VerbaLinea why = {wait->why, sizeof(wait->why), 0ULL};
        mmgr_line_put_n(&why, (const char *)field, field_size);
        (void)mmgr_line_finish(&why);
    }
    else if (bytes[0] == VIEWS_REFUSED)
    {
        s_views.refused = 1;
        VerbaLinea why = {s_views.refusal, sizeof(s_views.refusal), 0ULL};
        mmgr_line_put(&why, path);
        mmgr_line_put(&why, ": ");
        mmgr_line_put_n(&why, (const char *)field, field_size);
        (void)mmgr_line_finish(&why);
    }
    s_views.changed = 1;
}

void cli_remote_views_ended(void)
{
    for (unsigned int at = 0u; at < CLI_REMOTE_VIEWS_MAX; at += 1u)
    {
        views_wait_freed(&s_views.waits[at]);
    }
    memor.set(&(MemoriaCfg){.dst = &s_views, .val = 0, .bytes = sizeof(s_views)});
}

// The bytes of a report's cell, as its layout gives them. The cell ends past the last of its head, its diagnostics,
// its path and its messages
static unsigned long long views_report_size(const CarcerMovableEntry *report)
{
    CliServerReportHead head = {0u, 0ULL};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
    unsigned long long end = CLI_SERVER_REPORT_ITEM_AT(head.count);
    const unsigned long long path_length =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = report, .offset = head.path_at});
    const unsigned long long path_end = head.path_at + path_length + 1ULL;
    end = (path_end > end) ? path_end : end;
    for (unsigned int at = 0u; at < head.count; at += 1u)
    {
        CliServerStoredDiagnostic item;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = report, .offset = CLI_SERVER_REPORT_ITEM_AT(at), .dst = &item, .bytes = sizeof(item)});
        const unsigned long long message_end = item.message_at + item.message_length + 1ULL;
        end = (message_end > end) ? message_end : end;
    }
    return end;
}

// one message given to the owner of the far end's queue, and whether the queue had room for it
typedef struct
{
    RemoteViewQueued queued;
    int room;
} RemoteViewFarQueue;

// the message put after the messages that wait, where the queue has room, on the thread of the owner
static void views_far_queued_owned(void *context)
{
    // Explicit cast reads the context as the message that the caller gave
    RemoteViewFarQueue *const queue = (RemoteViewFarQueue *)context;
    queue->room = s_far.count < VIEWS_QUEUED_MAX;
    if (queue->room)
    {
        s_far.queued[s_far.count] = queue->queued;
        s_far.count += 1u;
    }
}

void cli_remote_far_queued(CliRemoteLink *link, unsigned int channel, const unsigned char *bytes,
                           unsigned long long size)
{
    const CarcerMovableEntry *const message = g_platform_guard->movable_buf_alloc(size, g_cli_remote_owner);
    if (message == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = message, .offset = 0ULL, .src = bytes, .bytes = size});
    RemoteViewFarQueue queue = {{link, channel, message, size}, 0};
    cli_serial_run(&s_far_owner, views_far_queued_owned, &queue);
    const int room = queue.room;
    if (!room)
    {
        (void)g_platform_guard->movable_buf_release(message, g_cli_remote_owner);
    }
}

// A far server's report of a file's diagnostics, on the server's thread. A message of the report's bytes waits for the
// far end's step, and the report goes back to the server as the call returns
static void views_far_reported(const CliServerDiagnosticsCfg *args)
{
    const unsigned long long report_size = (args->report != NULL) ? views_report_size(args->report) : 0ULL;
    const unsigned long long path_bytes =
        cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
    const unsigned long long size = 1ULL + path_bytes + report_size;
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(size, g_cli_remote_owner);
    if (bytes == NULL)
    {
        return;
    }
    bytes[0] = (unsigned char)VIEWS_DIAGNOSTICS;
    memor.cpy(&(MemoriaCfg){.dst = bytes + 1, .src = args->path, .bytes = path_bytes});
    if (report_size != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->report, .offset = 0ULL, .dst = bytes + 1ULL + path_bytes, .bytes = report_size});
    }
    cli_remote_far_queued(args->context, CLI_REMOTE_VIEWS, bytes, size);
    g_platform_guard->persistent_buf_release(bytes, g_cli_remote_owner);
}

// What the far end gives a far server: the link that its reports go to, the far tree, and the file's whole path. Then
// its language, and whether the server opens the file or takes its new text
typedef struct
{
    CliRemoteLink *link;
    const char *root;
    const char *full;
    const char *language;
    int opening;
} RemoteViewServe;

// The text of a far view given to the server of its language: opened in it, or sent as its new text
static void views_serve_text(const CliEachTextLengthCfg *args)
{
    const RemoteViewServe *const serve = args->context;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea ignored = {why, sizeof(why), 0ULL};
    if (!serve->opening)
    {
        (void)EMBED_CALL(cli_servers_root.change, CliServersRootCfg, .path = serve->full, .text = args->text,
                         .size = args->length, .err_msg = &ignored);
        return;
    }
    CliServersSink sink;
    memor.set(&(MemoriaCfg){.dst = &sink, .val = 0, .bytes = sizeof(sink)});
    sink.diagnostics = views_far_reported;
    sink.context = serve->link;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = sink.tree, .src = serve->root, .cap = sizeof(sink.tree)});
    int served = 0;
    (void)EMBED_CALL(cli_servers_root.open, CliServersRootCfg, .root = serve->root, .path = serve->full,
                     .language = serve->language, .text = args->text, .size = args->length, .sink = &sink,
                     .served = &served, .err_msg = &ignored);
}

// The far view under `key` of the file `path`, whole at `full`, given to the server of its language where the plugins
// know one. It opens in the server where `opening`, else the server takes its new text
static void views_served(CliRemoteLink *link, const char *root, const char *path, const char *full, const char *key,
                         int opening)
{
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                    .id_out = language))
    {
        return;
    }
    const RemoteViewServe serve = {link, root, full, language, opening};
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key, .each = views_serve_text,
                     .context = (void *)(embed_word)&serve);
}

// The messages that wait sent in their order, on the thread of the owner of the queue, until the link is busy
static void views_far_step_owned(void *context)
{
    (void)context;
    unsigned int sent = 0u;
    int busy = 0;
    while (!busy && (sent < s_far.count))
    {
        const RemoteViewQueued *const queued = &s_far.queued[sent];
        unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(queued->size, g_cli_remote_owner);
        unsigned int answer = CLI_REMOTE_REFUSED;
        if ((bytes != NULL) && (queued->link != NULL))
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = queued->message, .offset = 0ULL, .dst = bytes, .bytes = queued->size});
            char why[128];
            VerbaLinea err_msg = {why, sizeof(why), 0ULL};
            answer = EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = queued->link, .channel = queued->channel,
                                .bytes = bytes, .size = queued->size, .err_msg = &err_msg);
        }
        g_platform_guard->persistent_buf_release(bytes, g_cli_remote_owner);
        busy = (answer == CLI_REMOTE_BUSY);
        if (!busy)
        {
            (void)g_platform_guard->movable_buf_release(queued->message, g_cli_remote_owner);
            sent += 1u;
        }
    }
    // The reports that wait move to the front, in the order that they came
    for (unsigned int at = sent; at < s_far.count; at += 1u)
    {
        s_far.queued[at - sent] = s_far.queued[at];
    }
    s_far.count -= sent;
}

void cli_remote_views_far_step(void)
{
    cli_serial_run(&s_far_owner, views_far_step_owned, NULL);
}

// the link of each message that waits on the ended link cleared, on the thread of the owner of the queue
static void views_far_ended_owned(void *context)
{
    // Explicit cast reads the context as the link that ended
    const CliRemoteLink *const link = (const CliRemoteLink *)context;
    for (unsigned int at = 0u; at < s_far.count; at += 1u)
    {
        s_far.queued[at].link = (s_far.queued[at].link == link) ? NULL : s_far.queued[at].link;
    }
}

void cli_remote_views_far_ended(const CliRemoteLink *link)
{
    // Explicit cast drops the qualifier of the link for the context of the call, which only compares it
    cli_serial_run(&s_far_owner, views_far_ended_owned, (void *)(uintptr_t)link);
}

// The refusal of `path` sent on `link` with the reason in `why`
static void views_refused(CliRemoteLink *link, const char *path, const VerbaLinea *why)
{
    (void)views_sent(link, VIEWS_REFUSED, path, why->out, mmgr_line_ok(why) ? why->at : 0ULL);
}

// The input of `field_size` bytes at `field` read back and applied to the far view under `key`
static void views_input_applied(const char *key, const unsigned char *field, unsigned long long field_size)
{
    if (field_size < (VIEWS_NUMBERS * 8ULL))
    {
        return;
    }
    unsigned long long numbers[VIEWS_NUMBERS];
    for (unsigned int at = 0u; at < VIEWS_NUMBERS; at += 1u)
    {
        numbers[at] = remote_number_read(&field[at * 8u], 8u);
    }
    const char *const name = (const char *)field + (VIEWS_NUMBERS * 8ULL);
    const unsigned long long room = field_size - (VIEWS_NUMBERS * 8ULL);
    const unsigned long long name_bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = room}) + 1ULL;
    const unsigned long long text_bytes = numbers[16];
    if ((name_bytes + text_bytes) > room)
    {
        return;
    }
    // each number goes back to the width of its own field, as the near end sent it
    const CliViewInput input = {.type = (unsigned int)numbers[0],
                                .name = (numbers[1] != 0ULL) ? name : NULL,
                                .text = (text_bytes != 0ULL) ? (name + name_bytes) : NULL,
                                .length = text_bytes,
                                .pointer = (unsigned int)numbers[2],
                                .row = numbers[3],
                                .column = numbers[4],
                                .clicks = (unsigned int)numbers[5],
                                .shift = (int)(long long)numbers[6],
                                .top = numbers[7],
                                .rows = (unsigned int)numbers[8],
                                .columns = (unsigned int)numbers[9],
                                .gutter = (int)(long long)numbers[10],
                                .wheel_rows = (long long)numbers[11],
                                .from = {numbers[12], numbers[13]},
                                .to = {numbers[14], numbers[15]}};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = &input, .err_msg = &err_msg);
}

void cli_remote_views_far_taken(CliRemoteLink *link, const char *root, const unsigned char *bytes,
                                unsigned long long size)
{
    if ((size < 2ULL) || (root == NULL))
    {
        return;
    }
    // the path ends at its 0 inside the body
    const char *const path = (const char *)&bytes[1];
    const unsigned long long path_bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = size - 1ULL}) + 1ULL;
    if ((1ULL + path_bytes) > size)
    {
        return;
    }
    char key[CLI_PATH_MAX_LEN + sizeof(CLI_VIEW_KEY_HEAD)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, CLI_VIEW_KEY_HEAD);
    mmgr_line_put(&keyed, path);
    char full[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if ((mmgr_line_finish(&keyed) == 0ULL) ||
        !EMBED_CALL(cli_root_internal.inside, CliRootCtx, .root = root, .relative = path, .joined = full,
                    .err_msg = &err_msg))
    {
        mmgr_line_put(&err_msg, "the path lies outside the far tree");
        views_refused(link, path, &err_msg);
        return;
    }
    if (bytes[0] == VIEWS_OPEN)
    {
        // The far view opens on the file, and the near end gets the file's bytes as they are on the far disk
        unsigned long long text_size = 0ULL;
        const unsigned char *const text = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full,
                                                     .size_pointer = &text_size, .owner = g_cli_remote_owner);
        if (text == NULL)
        {
            mmgr_line_put(&err_msg, "the far file could not be read");
        }
        if ((text == NULL) ||
            (cli_view_file_open(root, path, CLI_REMOTE_VIEW_ROWS, CLI_REMOTE_VIEW_COLUMNS, NULL, &err_msg) < 0))
        {
            g_platform_guard->persistent_buf_release((void *)(embed_word)text, g_cli_remote_owner);
            views_refused(link, path, &err_msg);
            return;
        }
        (void)views_sent(link, VIEWS_TEXT, path, text, text_size);
        g_platform_guard->persistent_buf_release((void *)(embed_word)text, g_cli_remote_owner);
        views_served(link, root, path, full, key, 1);
    }
    else if (bytes[0] == VIEWS_INPUT)
    {
        // an input that changed the view's text goes to its server as the file's new text
        views_input_applied(key, bytes + 1ULL + path_bytes, size - 1ULL - path_bytes);
        if (cli_view_changed_clear(&(CliViewCfg){.key = key}))
        {
            views_served(link, root, path, full, key, 0);
        }
    }
    else if (bytes[0] == VIEWS_SAVE)
    {
        if (EMBED_CALL(cli_view_save_table.save, CliViewSaveCfg, .key = key, .full = full, .err_msg = &err_msg))
        {
            (void)views_sent(link, VIEWS_SAVED, path, NULL, 0ULL);
        }
        else
        {
            views_refused(link, path, &err_msg);
        }
    }
}
