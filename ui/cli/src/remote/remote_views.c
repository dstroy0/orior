// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_views.c: the files of the far tree that the window edits in the remote mode. The near end asks for a file's
// text and sends each input and save, and the far end opens, edits and saves the file (remote_views.h)
#include "../command_line/serial.h"
#include "remote_views.h"
#include "remote_internal.h"
#include "remote_mode.h"
#include "remote_programs.h"

// the kinds of a message of the views: an open, a text, an input, a save, a save done, and a refusal
#define VIEWS_OPEN 1u
#define VIEWS_TEXT 2u
#define VIEWS_INPUT 3u
#define VIEWS_SAVE 4u
#define VIEWS_SAVED 5u
#define VIEWS_REFUSED 6u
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
    memor.cpy(&(MemoriaCfg){.dst = field + (VIEWS_NUMBERS * 8ULL) + name_bytes, .src = input->text, .bytes = text_bytes});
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
    }
    else if (bytes[0] == VIEWS_INPUT)
    {
        views_input_applied(key, bytes + 1ULL + path_bytes, size - 1ULL - path_bytes);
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
