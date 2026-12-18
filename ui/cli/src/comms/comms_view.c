// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comms_view.c: the Comms pane as the window reads it. The Channels view lists every part, and every channel that
// carried or refused a message, each list by name. The CLI writes them as items into one cell. The cell holds the
// items, and the row that each item's row is at. It also holds the messages stored under each open channel, and every
// text that the rows read.
//
// The cell has the size of what the layer contains at the list. The call writes the texts once into a line that only
// counts them, then once into the cell. The call lists the layer again only where its change stamp moved since the last
// list. Thus a frame reads numbers already in place, and a row is a binary search over the rows that the items start
// at.
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/messages/messages.h"
#include "../requests/requests.h"
#include "../../../../includes/comms/comms_internal.h"

// no channel; the group rows, Parts and Channels; and the bytes a counting line takes its texts in at once
#define COMMS_NONE 0xffffffffu
#define COMMS_GROUPS 2u
#define COMMS_COUNTING 64u
// the bytes of one value in a row's message: a count with its word, or a list of grants or listeners
#define COMMS_SEGMENT CLI_ERR_MSG_MAX_LEN

// An item of the Channels view: its type, and the part's or the channel's place in the layer's tables. Also its name,
// status and detail as offsets into the text, with their bytes. Last, the first of its messages, how many are under it,
// and whether it refused a message
typedef struct
{
    unsigned int type;
    unsigned int index;
    unsigned long long name;
    unsigned long long name_length;
    unsigned long long status;
    unsigned long long status_length;
    unsigned long long detail;
    unsigned long long detail_length;
    unsigned int message_first;
    unsigned int messages;
    int refused;
} CommsItem;

// A message stored under a channel opened: its sender and its body as offsets into the text and their bytes
typedef struct
{
    unsigned long long from;
    unsigned long long from_length;
    unsigned long long body;
    unsigned long long body_length;
} CommsMessage;

// The Channels view: its one movable cell. In it are the places of the items, and of the row that each item's row is
// at, with one more than the items. Also the places of the messages and of the texts, each read out by copy. Then how
// many items and messages there are, and the summary's offset and bytes, with the summary in the pane's own bytes.
//
// Then a byte for each channel, 1 where it is open, and the channel last opened or closed with its row, -1 for none.
// Then the stamp that the layer had at its last list, and whether a list happened. Last, the millisecond of the last
// look at the layer, and the view on the screen
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long item_at;
    unsigned long long first_row_at;
    unsigned long long message_at;
    unsigned long long text_at;
    unsigned int items;
    unsigned int messages;
    unsigned long long summary;
    unsigned long long summary_length;
    char summary_text[CLI_ERR_MSG_MAX_LEN];
    unsigned char open[CLI_COMMS_CHANNELS];
    unsigned int current;
    int current_row;
    unsigned int stamp;
    int listed;
    unsigned long long read_ms;
    unsigned int view;
} CommsPane;

static CommsPane s_pane = {.current = COMMS_NONE, .current_row = -1};

typedef struct
{
    VerbaLinea *line;
    unsigned int *order;
    unsigned int parts;
    unsigned int channels;
    CommsItem *item;
    CommsMessage *message;
    unsigned int messages_max;
    unsigned int *messages_out;
    unsigned long long count;
    const char *word;
    const char *words;
    const CliCommsPart *part;
    unsigned int grants_from;
    unsigned int grants_count;
    const char *channel;
    unsigned int at;
    unsigned int key;
    char *name_out;
} CommsViewCtx;

// a counting line's bytes taken and let go, its flushed count the bytes of every text written to it
static int comms_counted(void *context, const char *bytes, size_t size)
{
    (void)context;
    (void)bytes;
    (void)size;
    return 1;
}

// the place the next text of `line` starts at: the bytes it passed on and those it has
EMBED_INLINE unsigned long long comms_place(const CommsViewCtx *args)
{
    return args->line->flushed + args->line->at;
}

// `count` written in its message: the message `word` where the count is one, else the message `words`
EMBED_INLINE void comms_plural(const CommsViewCtx *args)
{
    cli_message_put(&(CliMessageCfg){.id = (args->count == 1ULL) ? args->word : args->words,
                                     .out = args->line,
                                     .number_names = (const char *const[]){"count"},
                                     .numbers = (const unsigned long long[]){args->count},
                                     .number_count = 1u});
}

// `part`'s grants from `grants_from`, `grants_count` of them, written joined by a comma, the word nothing where there
// are none
EMBED_INLINE void comms_grants_put(const CommsViewCtx *args)
{
    if (args->grants_count == 0u)
    {
        mmgr_line_put(args->line, cli_message("comms-view.nothing"));
        return;
    }
    for (unsigned int at = 0u; at < args->grants_count; at += 1u)
    {
        char grant[CLI_NAME_MAX_LEN];
        grant[0] = '\0';
        if ((args->part->grants != NULL) && ((args->grants_from + at) < args->part->listens + args->part->send_grants))
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->part->grants,
                                    .offset = (unsigned long long)(args->grants_from + at) * CLI_NAME_MAX_LEN,
                                    .dst = grant,
                                    .bytes = CLI_NAME_MAX_LEN});
        }
        mmgr_line_put(args->line, (at != 0u) ? ", " : "");
        mmgr_line_put(args->line, grant);
    }
}

// the parts that listen on `channel`, written once each, with a comma between them. The words no part where none does
EMBED_INLINE void comms_listeners_put(const CommsViewCtx *args)
{
    unsigned int written = 0u;
    for (unsigned int one = 0u; one < g_cli_comms.listeners_capacity; one += 1u)
    {
        CliCommsListener listener = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                .offset = COMMS_LISTENERS_AT + ((unsigned long long)one * sizeof(listener)),
                                .dst = &listener,
                                .bytes = sizeof(listener)});
        if (!listener.reserved || (listener.part >= g_cli_comms.parts_capacity) ||
            !EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = listener.pattern, .channel = args->channel))
        {
            continue;
        }
        int before = 0;
        for (unsigned int earlier = 0u; (earlier < one) && !before; earlier += 1u)
        {
            CliCommsListener other = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                    .offset = COMMS_LISTENERS_AT + ((unsigned long long)earlier * sizeof(other)),
                                    .dst = &other,
                                    .bytes = sizeof(other)});
            before =
                other.reserved && (other.part == listener.part) &&
                EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = other.pattern, .channel = args->channel);
        }
        if (before)
        {
            continue;
        }
        CliCommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)listener.part * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        mmgr_line_put(args->line, (written != 0u) ? ", " : "");
        mmgr_line_put(args->line, part.name);
        written += 1u;
    }
    if (written == 0u)
    {
        mmgr_line_put(args->line, cli_message("comms-view.no-part"));
    }
}

// the name of the table place `at`, read into `name_out`: a part's where `key` is 1, else a channel's. Each name is in
// CLI_NAME_MAX_LEN bytes, cleared at its register. Thus two names compare whole
EMBED_INLINE void comms_name_of(const CommsViewCtx *args)
{
    if (args->key != 0u)
    {
        CliCommsPart part = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)args->at * sizeof(part)),
                                .dst = &part,
                                .bytes = sizeof(part)});
        memor.cpy(&(MemoriaCfg){.dst = args->name_out, .src = part.name, .bytes = CLI_NAME_MAX_LEN});
    }
    else
    {
        CliCommsTraffic traffic = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)args->at * sizeof(traffic)),
                                .dst = &traffic,
                                .bytes = sizeof(traffic)});
        memor.cpy(&(MemoriaCfg){.dst = args->name_out, .src = traffic.name, .bytes = CLI_NAME_MAX_LEN});
    }
}

// the places from `at` to before `count` of the order put in order of their names, parts where `key` is 1, as each
// list is few
EMBED_INLINE void comms_order_sorted(const CommsViewCtx *args)
{
    // the order's places are fewer than the parts and the channels together
    const unsigned int end = (unsigned int)args->count;
    for (unsigned int next = args->at + 1u; next < end; next += 1u)
    {
        const unsigned int moving = args->order[next];
        char name[CLI_NAME_MAX_LEN];
        EMBED_CALL(comms_name_of, CommsViewCtx, .at = moving, .key = args->key, .name_out = name);
        unsigned int place = next;
        while (place > args->at)
        {
            char before[CLI_NAME_MAX_LEN];
            EMBED_CALL(comms_name_of, CommsViewCtx, .at = args->order[place - 1u], .key = args->key,
                       .name_out = before);
            if (memor.cmp(&(MemoriaCfg){.src = before, .other = name, .bytes = CLI_NAME_MAX_LEN}) <= 0)
            {
                break;
            }
            args->order[place] = args->order[place - 1u];
            place -= 1u;
        }
        args->order[place] = moving;
    }
}

// every text of the view written into `line`. Where `item` is not NULL, the call puts each item in place with its
// texts' places. It also puts in `message` the messages under the open channels, `messages_max` of them at max. It
// writes how many messages into `messages_out`, and sets the summary's place
EMBED_INLINE void comms_written(const CommsViewCtx *args)
{
    VerbaLinea *const line = args->line;
    const unsigned int items = COMMS_GROUPS + args->parts + args->channels;
    unsigned int messages = 0u;
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        const int parts_group = at == 0u;
        const int channels_group = at == (1u + args->parts);
        const int is_part = !parts_group && (at <= args->parts);
        CommsItem positioned = {0};
        positioned.type = (parts_group || channels_group) ? CLI_COMMS_ROW_GROUP
                          : is_part                       ? CLI_COMMS_ROW_PART
                                                          : CLI_COMMS_ROW_CHANNEL;
        positioned.index =
            (positioned.type == CLI_COMMS_ROW_GROUP) ? COMMS_NONE : args->order[is_part ? at - 1u : at - 2u];
        positioned.message_first = messages;
        positioned.name = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
        if (positioned.type == CLI_COMMS_ROW_GROUP)
        {
            mmgr_line_put(line, parts_group ? "Parts" : "Channels");
            positioned.name_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.name;
            positioned.status = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            mmgr_line_decimal(line, parts_group ? args->parts : args->channels, 1u);
            positioned.status_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.status;
            positioned.detail = positioned.status + positioned.status_length;
        }
        else if (positioned.type == CLI_COMMS_ROW_PART)
        {
            CliCommsPart part = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                    .offset = COMMS_PARTS_AT + ((unsigned long long)positioned.index * sizeof(part)),
                                    .dst = &part,
                                    .bytes = sizeof(part)});
            mmgr_line_put(line, part.name);
            positioned.name_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.name;
            positioned.status = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            cli_message_put(
                &(CliMessageCfg){.id = (part.refused != 0ULL) ? "comms-view.sent-refused" : "comms-view.sent",
                                 .out = line,
                                 .number_names = (const char *const[]){"sent", "refused"},
                                 .numbers = (const unsigned long long[]){part.sent_count, part.refused},
                                 .number_count = 2u});
            positioned.status_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.status;
            positioned.detail = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            char listens[COMMS_SEGMENT];
            char speaks[COMMS_SEGMENT];
            VerbaLinea listens_line = {listens, sizeof(listens), 0ULL};
            VerbaLinea speaks_line = {speaks, sizeof(speaks), 0ULL};
            EMBED_CALL(comms_grants_put, CommsViewCtx, .line = &listens_line, .part = &part, .grants_from = 0u,
                       .grants_count = part.listens);
            EMBED_CALL(comms_grants_put, CommsViewCtx, .line = &speaks_line, .part = &part, .grants_from = part.listens,
                       .grants_count = part.send_grants);
            (void)mmgr_line_finish(&listens_line);
            (void)mmgr_line_finish(&speaks_line);
            cli_message_put(
                &(CliMessageCfg){.id = part.has_process ? "comms-view.process-grants" : "comms-view.orior-grants",
                                 .out = line,
                                 .names = (const char *const[]){"listens", "speaks"},
                                 .values = (const char *const[]){listens, speaks},
                                 .count = 2u,
                                 .number_names = (const char *const[]){"process"},
                                 .numbers = (const unsigned long long[]){(unsigned long long)part.process},
                                 .number_count = 1u});
            positioned.detail_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.detail;
            positioned.refused = part.refused != 0ULL;
        }
        else
        {
            CliCommsTraffic traffic = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = g_cli_comms.tables,
                .offset = COMMS_TRAFFIC_AT + ((unsigned long long)positioned.index * sizeof(traffic)),
                .dst = &traffic,
                .bytes = sizeof(traffic)});
            mmgr_line_put(line, traffic.name);
            positioned.name_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.name;
            positioned.status = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            char messages_said[COMMS_SEGMENT];
            char bytes[COMMS_SEGMENT];
            char listeners[COMMS_SEGMENT];
            VerbaLinea messages_line = {messages_said, sizeof(messages_said), 0ULL};
            VerbaLinea bytes_line = {bytes, sizeof(bytes), 0ULL};
            VerbaLinea listeners_line = {listeners, sizeof(listeners), 0ULL};
            EMBED_CALL(comms_plural, CommsViewCtx, .line = &messages_line, .count = traffic.messages,
                       .word = "comms-view.message", .words = "comms-view.messages");
            EMBED_CALL(comms_plural, CommsViewCtx, .line = &bytes_line, .count = traffic.bytes,
                       .word = "comms-view.byte", .words = "comms-view.bytes");
            EMBED_CALL(comms_listeners_put, CommsViewCtx, .line = &listeners_line, .channel = traffic.name);
            (void)mmgr_line_finish(&messages_line);
            (void)mmgr_line_finish(&bytes_line);
            (void)mmgr_line_finish(&listeners_line);
            cli_message_put(&(CliMessageCfg){.id = (traffic.refused != 0ULL) ? "comms-view.messages-refused"
                                                                             : "comms-view.messages-sent",
                                             .out = line,
                                             .names = (const char *const[]){"messages"},
                                             .values = (const char *const[]){messages_said},
                                             .count = 1u,
                                             .number_names = (const char *const[]){"refused"},
                                             .numbers = (const unsigned long long[]){traffic.refused},
                                             .number_count = 1u});
            positioned.status_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.status;
            positioned.detail = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
            cli_message_put(&(CliMessageCfg){.id = (traffic.transferred != 0ULL) ? "comms-view.bytes-transferred-heard"
                                                                                 : "comms-view.bytes-heard",
                                             .out = line,
                                             .names = (const char *const[]){"bytes", "listeners"},
                                             .values = (const char *const[]){bytes, listeners},
                                             .count = 2u,
                                             .number_names = (const char *const[]){"transferred"},
                                             .numbers = (const unsigned long long[]){traffic.transferred},
                                             .number_count = 1u});
            positioned.detail_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - positioned.detail;
            positioned.refused = traffic.refused != 0ULL;
            // the messages stored under an open channel, the oldest first, no more than the size of the cell. The call
            // reads each out of its cell into a temporary cell
            CliCommsStored *const ring = &g_cli_comms.stored[positioned.index];
            size_t front = 0u;
            (void)anularis.seg_front(&(AnularisCfg){.ring = &ring->ring, .out_index = &front});
            // the messages stored are at max CLI_COMMS_STORED_MAX, inside an unsigned int
            const unsigned int stored = s_pane.open[positioned.index]
                                            ? (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &ring->ring})
                                            : 0u;
            for (unsigned int one = 0u; one < stored; one += 1u)
            {
                if ((args->item != NULL) && (messages >= args->messages_max))
                {
                    break;
                }
                const CliCommsStoredMsg *const stored_msg =
                    &ring->last[MMGR_RING_WRAP(front + one, CLI_COMMS_STORED_RING)];
                const unsigned long long stored_bytes = stored_msg->from_size + stored_msg->size;
                char *const text = (stored_bytes != 0ULL)
                                       ? g_platform_guard->temporary_buf_alloc(stored_bytes, g_cli_comms_owner)
                                       : NULL;
                unsigned long long read = 0ULL;
                if ((text != NULL) && (stored_msg->cell != NULL))
                {
                    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                        .cell = stored_msg->cell, .offset = 0ULL, .dst = text, .bytes = stored_bytes});
                    read = stored_bytes;
                }
                CommsMessage written = {0};
                written.from = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
                if (read >= stored_msg->from_size)
                {
                    mmgr_line_put_n(line, text, stored_msg->from_size - 1ULL);
                }
                written.from_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - written.from;
                written.body = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
                if (read == stored_bytes)
                {
                    (void)mmgr_line_put_n(line, text + stored_msg->from_size, stored_msg->size);
                }
                g_platform_guard->buf_release(text, g_cli_comms_owner);
                written.body_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - written.body;
                if (args->message != NULL)
                {
                    args->message[messages] = written;
                }
                messages += 1u;
                positioned.messages += 1u;
            }
        }
        if (args->item != NULL)
        {
            args->item[at] = positioned;
        }
    }
    *args->messages_out = messages;
    s_pane.summary = EMBED_CALL(comms_place, CommsViewCtx, .line = line);
    EMBED_CALL(comms_plural, CommsViewCtx, .line = line, .count = args->parts, .word = "comms-view.part",
               .words = "comms-view.parts");
    mmgr_line_put(line, ", ");
    EMBED_CALL(comms_plural, CommsViewCtx, .line = line, .count = args->channels, .word = "comms-view.channel",
               .words = "comms-view.channels");
    s_pane.summary_length = EMBED_CALL(comms_place, CommsViewCtx, .line = line) - s_pane.summary;
}

// the layer listed again into a cell with its size, and the old cell released. Where the cells cannot meet the list,
// the view stays as it was
EMBED_INLINE void comms_listed(const CommsViewCtx *args)
{
    (void)args;
    const unsigned int stamp = EMBED_ATOMIC_LOAD(&g_cli_comms.stamp);
    unsigned int parts = 0u;
    for (unsigned int at = 0u; (g_cli_comms.tables != NULL) && (at < g_cli_comms.parts_capacity); at += 1u)
    {
        CliCommsPart part_1 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part_1)),
                                .dst = &part_1,
                                .bytes = sizeof(part_1)});

        parts += part_1.reserved ? 1u : 0u;
    }
    const unsigned int channels = (g_cli_comms.tables != NULL) ? g_cli_comms.channels : 0u;
    // the parts' places then the channels', each put in order of their names, for this listing alone
    unsigned int *const order =
        g_platform_guard->temporary_buf_alloc((parts + channels + 1ULL) * sizeof(unsigned int), g_cli_comms_owner);
    if (order == NULL)
    {
        return;
    }
    unsigned int put = 0u;
    for (unsigned int at = 0u; (g_cli_comms.tables != NULL) && (at < g_cli_comms.parts_capacity) && (put < parts);
         at += 1u)
    {
        CliCommsPart part_2 = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_comms.tables,
                                .offset = COMMS_PARTS_AT + ((unsigned long long)at * sizeof(part_2)),
                                .dst = &part_2,
                                .bytes = sizeof(part_2)});

        if (part_2.reserved)
        {
            order[put] = at;
            put += 1u;
        }
    }
    parts = put;
    for (unsigned int at = 0u; at < channels; at += 1u)
    {
        order[parts + at] = at;
    }
    EMBED_CALL(comms_order_sorted, CommsViewCtx, .order = order, .at = 0u, .count = parts, .key = 1u);
    EMBED_CALL(comms_order_sorted, CommsViewCtx, .order = order, .at = parts, .count = parts + channels, .key = 0u);
    // the texts counted, then the cell taken for the items, their rows, the messages and the texts, and positioned
    char counting_bytes[COMMS_COUNTING];
    VerbaLinea counting = {counting_bytes, sizeof(counting_bytes), 0ULL, comms_counted, NULL, 0ULL};
    unsigned int messages = 0u;
    EMBED_CALL(comms_written, CommsViewCtx, .line = &counting, .order = order, .parts = parts, .channels = channels,
               .messages_out = &messages);
    const unsigned long long text_bytes = counting.flushed + counting.at;
    const unsigned int items = COMMS_GROUPS + parts + channels;
    const unsigned long long item_bytes = (unsigned long long)items * sizeof(CommsItem);
    const unsigned long long row_bytes = (((items + 1ULL) * sizeof(unsigned int)) + 7ULL) & ~7ULL;
    const unsigned long long message_bytes = (unsigned long long)messages * sizeof(CommsMessage);
    // the whole positioned in a cell of this call, then written once into a movable cell of its size
    const unsigned long long bytes = item_bytes + row_bytes + message_bytes + text_bytes + 1ULL;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_cli_comms_owner);
    const CarcerMovableEntry *const stored =
        (cell != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_comms_owner) : NULL;
    if (stored == NULL)
    {
        g_platform_guard->buf_release(cell, g_cli_comms_owner);
        g_platform_guard->buf_release(order, g_cli_comms_owner);
        return;
    }
    CommsItem *const item = (CommsItem *)(void *)cell;
    unsigned int *const first_row = (unsigned int *)(void *)(cell + item_bytes);
    CommsMessage *const message = (CommsMessage *)(void *)(cell + item_bytes + row_bytes);
    char *const text = (char *)(cell + item_bytes + row_bytes + message_bytes);
    VerbaLinea text_line = {text, text_bytes + 1ULL, 0ULL};
    unsigned int positioned_messages = 0u;
    EMBED_CALL(comms_written, CommsViewCtx, .line = &text_line, .order = order, .parts = parts, .channels = channels,
               .item = item, .message = message, .messages_max = messages, .messages_out = &positioned_messages);
    (void)mmgr_line_finish(&text_line);
    g_platform_guard->buf_release(order, g_cli_comms_owner);
    first_row[0] = 0u;
    s_pane.current_row = -1;
    for (unsigned int at = 0u; at < items; at += 1u)
    {
        first_row[at + 1u] = first_row[at] + 1u + item[at].messages;
        // the rows are fewer than an int counts
        s_pane.current_row = ((item[at].type == CLI_COMMS_ROW_CHANNEL) && (item[at].index == s_pane.current))
                                 ? (int)first_row[at]
                                 : s_pane.current_row;
    }
    // the summary, cut to the pane's bytes, read off the positioned text
    const unsigned long long summary_length = (s_pane.summary_length < sizeof(s_pane.summary_text))
                                                  ? s_pane.summary_length
                                                  : (sizeof(s_pane.summary_text) - 1ULL);
    if (summary_length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = s_pane.summary_text, .src = text + s_pane.summary, .bytes = (embed_word)summary_length});
    }
    s_pane.summary_text[summary_length] = '\0';
    s_pane.summary_length = summary_length;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .src = cell, .bytes = bytes});
    g_platform_guard->buf_release(cell, g_cli_comms_owner);
    if (s_pane.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pane.cell, g_cli_comms_owner);
    }
    s_pane.cell = stored;
    s_pane.item_at = 0ULL;
    s_pane.first_row_at = item_bytes;
    s_pane.message_at = item_bytes + row_bytes;
    s_pane.text_at = item_bytes + row_bytes + message_bytes;
    s_pane.items = items;
    s_pane.messages = positioned_messages;
    s_pane.stamp = stamp;
    s_pane.listed = 1;
}

// `count` bytes of the text at `key` copied into `name_out`, a buffer of CLI_COMMS_ROW_TEXT bytes, with an end, cut to
// the buffer: the bytes copied
EMBED_INLINE unsigned long long comms_text_read(const CommsViewCtx *args)
{
    const unsigned long long copied =
        (args->count < CLI_COMMS_ROW_TEXT) ? args->count : (unsigned long long)(CLI_COMMS_ROW_TEXT - 1u);
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_pane.cell, .offset = s_pane.text_at + args->key, .dst = args->name_out, .bytes = copied});
    }
    args->name_out[copied] = '\0';
    return copied;
}

// the item a row is under: the last whose first row is at max `at`, among `key` items
EMBED_INLINE unsigned int comms_item_under(const CommsViewCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->key;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        unsigned int first_row = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_pane.cell,
                                .offset = s_pane.first_row_at + ((unsigned long long)(middle) * sizeof(first_row)),
                                .dst = &first_row,
                                .bytes = sizeof(first_row)});
        if (first_row <= args->at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

void cli_comms_pane_begin(const CliCommsPaneCfg *args)
{
    EMBED_CALL(cli_requests_pane.begin, CliRequestsPaneCfg, .woken = args->woken);
}

static int cli_comms_pane_step_run(const CliCommsPaneCfg *args)
{
    int listed = 0;
    if (args->displayed && (s_pane.view == CLI_COMMS_VIEW_CHANNELS))
    {
        const unsigned int stamp = EMBED_ATOMIC_LOAD(&g_cli_comms.stamp);
        if (args->force || !s_pane.listed || (stamp != s_pane.stamp))
        {
            EMBED_CALL(comms_listed, CommsViewCtx, .at = 0u);
            listed = 1;
        }
        s_pane.read_ms = (args->now_ms != 0ULL) ? args->now_ms : cli_clock_milliseconds();
    }
    const int stepped =
        EMBED_CALL(cli_requests_pane.step, CliRequestsPaneCfg, .root = args->root, .now_ms = args->now_ms,
                   .displayed = args->displayed && (s_pane.view == CLI_COMMS_VIEW_REQUESTS));
    return listed || stepped;
}

// One call of cli_comms_pane_step as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CliCommsPaneCfg *args;
    int result;
} CliCommsJobCommsPaneStep;

// the job of cli_comms_pane_step, run by the thread that holds the claim of the comms
static void cli_comms_pane_step_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCommsJobCommsPaneStep *const call = (CliCommsJobCommsPaneStep *)context;
    call->result = cli_comms_pane_step_run(call->args);
}

int cli_comms_pane_step(const CliCommsPaneCfg *args)
{
    CliCommsJobCommsPaneStep call = {args, 0};
    cli_comms_run(cli_comms_pane_step_job, &call);
    return call.result;
}

static unsigned long long cli_comms_pane_deadline_ms_run(const CliCommsPaneCfg *args)
{
    return (args->displayed && (s_pane.view == CLI_COMMS_VIEW_CHANNELS)) ? s_pane.read_ms + CLI_COMMS_REFRESH_MS : 0ULL;
}

// One cli_comms_pane_deadline_ms as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommsPaneCfg *args;
    unsigned long long out;
} CliCommsPaneDeadlineMsJob;

static void cli_comms_pane_deadline_ms_job(void *context)
{
    CliCommsPaneDeadlineMsJob *const job = context;
    job->out = cli_comms_pane_deadline_ms_run(job->args);
}

unsigned long long cli_comms_pane_deadline_ms(const CliCommsPaneCfg *args)
{
    CliCommsPaneDeadlineMsJob job = {args, 0};
    cli_comms_run(cli_comms_pane_deadline_ms_job, &job);
    return job.out;
}

static unsigned int cli_comms_pane_rows_run(const CliCommsPaneCfg *args)
{
    (void)args;
    unsigned int first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(s_pane.items) * sizeof(first_row)),
                            .dst = &first_row,
                            .bytes = sizeof(first_row)});
    return first_row;
}

// One cli_comms_pane_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommsPaneCfg *args;
    unsigned int out;
} CliCommsPaneRowsJob;

static void cli_comms_pane_rows_job(void *context)
{
    CliCommsPaneRowsJob *const job = context;
    job->out = cli_comms_pane_rows_run(job->args);
}

unsigned int cli_comms_pane_rows(const CliCommsPaneCfg *args)
{
    CliCommsPaneRowsJob job = {args, 0};
    cli_comms_run(cli_comms_pane_rows_job, &job);
    return job.out;
}

static int cli_comms_pane_row_run(const CliCommsPaneCfg *args)
{
    unsigned int first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(s_pane.items) * sizeof(first_row)),
                            .dst = &first_row,
                            .bytes = sizeof(first_row)});
    if ((s_pane.cell == NULL) || (args->at >= first_row))
    {
        return 0;
    }
    const unsigned int place = EMBED_CALL(comms_item_under, CommsViewCtx, .at = args->at, .key = s_pane.items);
    CommsItem item;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.item_at + ((unsigned long long)(place) * sizeof(CommsItem)),
                            .dst = &item,
                            .bytes = sizeof(CommsItem)});
    unsigned int item_first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(place) * sizeof(item_first_row)),
                            .dst = &item_first_row,
                            .bytes = sizeof(item_first_row)});
    const unsigned int inner = args->at - item_first_row;
    CliCommsRow *const row = args->row;
    *row = (CliCommsRow){0};
    row->name = row->name_copied;
    row->status = row->status_copied;
    row->detail = row->detail_copied;
    if (inner != 0u)
    {
        CommsMessage message;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_pane.cell,
            .offset =
                s_pane.message_at + ((unsigned long long)(item.message_first + inner - 1u) * sizeof(CommsMessage)),
            .dst = &message,
            .bytes = sizeof(CommsMessage)});
        row->type = CLI_COMMS_ROW_MESSAGE;
        row->name_length = EMBED_CALL(comms_text_read, CommsViewCtx, .key = message.from, .count = message.from_length,
                                      .name_out = row->name_copied);
        row->status_length = EMBED_CALL(comms_text_read, CommsViewCtx, .key = message.body,
                                        .count = message.body_length, .name_out = row->status_copied);
        return 1;
    }
    row->type = item.type;
    row->name_length = EMBED_CALL(comms_text_read, CommsViewCtx, .key = item.name, .count = item.name_length,
                                  .name_out = row->name_copied);
    row->status_length = EMBED_CALL(comms_text_read, CommsViewCtx, .key = item.status, .count = item.status_length,
                                    .name_out = row->status_copied);
    row->detail_length = EMBED_CALL(comms_text_read, CommsViewCtx, .key = item.detail, .count = item.detail_length,
                                    .name_out = row->detail_copied);
    row->refused = item.refused;
    row->open = (item.type == CLI_COMMS_ROW_CHANNEL) && s_pane.open[item.index];
    row->current = (item.type == CLI_COMMS_ROW_CHANNEL) && (item.index == s_pane.current);
    return 1;
}

// One cli_comms_pane_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommsPaneCfg *args;
    int out;
} CliCommsPaneRowJob;

static void cli_comms_pane_row_job(void *context)
{
    CliCommsPaneRowJob *const job = context;
    job->out = cli_comms_pane_row_run(job->args);
}

int cli_comms_pane_row(const CliCommsPaneCfg *args)
{
    CliCommsPaneRowJob job = {args, 0};
    cli_comms_run(cli_comms_pane_row_job, &job);
    return job.out;
}

static void cli_comms_pane_toggle_run(const CliCommsPaneCfg *args)
{
    unsigned int first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(s_pane.items) * sizeof(first_row)),
                            .dst = &first_row,
                            .bytes = sizeof(first_row)});
    if ((s_pane.cell == NULL) || (args->at >= first_row))
    {
        return;
    }
    const unsigned int place = EMBED_CALL(comms_item_under, CommsViewCtx, .at = args->at, .key = s_pane.items);
    CommsItem item;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.item_at + ((unsigned long long)(place) * sizeof(CommsItem)),
                            .dst = &item,
                            .bytes = sizeof(CommsItem)});
    unsigned int item_first_row = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_pane.cell,
                            .offset = s_pane.first_row_at + ((unsigned long long)(place) * sizeof(item_first_row)),
                            .dst = &item_first_row,
                            .bytes = sizeof(item_first_row)});
    if ((item.type != CLI_COMMS_ROW_CHANNEL) || (args->at != item_first_row))
    {
        return;
    }
    s_pane.open[item.index] ^= 1u;
    s_pane.current = item.index;
    EMBED_CALL(comms_listed, CommsViewCtx, .at = 0u);
}

// One call of cli_comms_pane_toggle as a job of the comms: its arguments, and its result as the job ends
typedef struct
{
    const CliCommsPaneCfg *args;
} CliCommsJobCommsPaneToggle;

// the job of cli_comms_pane_toggle, run by the thread that holds the claim of the comms
static void cli_comms_pane_toggle_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliCommsJobCommsPaneToggle *const call = (const CliCommsJobCommsPaneToggle *)context;
    cli_comms_pane_toggle_run(call->args);
}

void cli_comms_pane_toggle(const CliCommsPaneCfg *args)
{
    CliCommsJobCommsPaneToggle call = {args};
    cli_comms_run(cli_comms_pane_toggle_job, &call);
}

static int cli_comms_pane_current_run(const CliCommsPaneCfg *args)
{
    (void)args;
    return (s_pane.cell != NULL) ? s_pane.current_row : -1;
}

// One cli_comms_pane_current as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommsPaneCfg *args;
    int out;
} CliCommsPaneCurrentJob;

static void cli_comms_pane_current_job(void *context)
{
    CliCommsPaneCurrentJob *const job = context;
    job->out = cli_comms_pane_current_run(job->args);
}

int cli_comms_pane_current(const CliCommsPaneCfg *args)
{
    CliCommsPaneCurrentJob job = {args, 0};
    cli_comms_run(cli_comms_pane_current_job, &job);
    return job.out;
}

static unsigned int cli_comms_pane_view_run(const CliCommsPaneCfg *args)
{
    (void)args;
    return s_pane.view;
}

// One cli_comms_pane_view as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommsPaneCfg *args;
    unsigned int out;
} CliCommsPaneViewJob;

static void cli_comms_pane_view_job(void *context)
{
    CliCommsPaneViewJob *const job = context;
    job->out = cli_comms_pane_view_run(job->args);
}

unsigned int cli_comms_pane_view(const CliCommsPaneCfg *args)
{
    CliCommsPaneViewJob job = {args, 0};
    cli_comms_run(cli_comms_pane_view_job, &job);
    return job.out;
}

static void cli_comms_pane_choose_run(const CliCommsPaneCfg *args)
{
    if (args->view < CLI_COMMS_VIEWS)
    {
        s_pane.view = args->view;
    }
}

// One cli_comms_pane_choose as a job: what the caller asks
typedef struct
{
    const CliCommsPaneCfg *args;
} CliCommsPaneChooseJob;

static void cli_comms_pane_choose_job(void *context)
{
    const CliCommsPaneChooseJob *const job = context;
    cli_comms_pane_choose_run(job->args);
}

void cli_comms_pane_choose(const CliCommsPaneCfg *args)
{
    CliCommsPaneChooseJob job = {args};
    cli_comms_run(cli_comms_pane_choose_job, &job);
}

static void cli_comms_pane_end_run(void)
{
    if (s_pane.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_pane.cell, g_cli_comms_owner);
    }
    s_pane = (CommsPane){.current = COMMS_NONE, .current_row = -1};
}

// cli_comms_pane_end as a job, with no context
static void cli_comms_pane_end_job(void *context)
{
    (void)context;
    cli_comms_pane_end_run();
}

void cli_comms_pane_end(void)
{
    cli_comms_run(cli_comms_pane_end_job, NULL);
}

static const char *cli_comms_pane_summary_run(const CliCommsPaneCfg *args)
{
    *args->length_out = (s_pane.cell != NULL) ? s_pane.summary_length : 0ULL;
    return (s_pane.cell != NULL) ? s_pane.summary_text : "";
}

// One cli_comms_pane_summary as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliCommsPaneCfg *args;
    const char *out;
} CliCommsPaneSummaryJob;

static void cli_comms_pane_summary_job(void *context)
{
    CliCommsPaneSummaryJob *const job = context;
    job->out = cli_comms_pane_summary_run(job->args);
}

const char *cli_comms_pane_summary(const CliCommsPaneCfg *args)
{
    CliCommsPaneSummaryJob job = {args, NULL};
    cli_comms_run(cli_comms_pane_summary_job, &job);
    return job.out;
}

const char *cli_comms_pane_label(const CliCommsPaneCfg *args)
{
    static const char *const s_labels[CLI_COMMS_READ] = {"comms.channels", "comms.requests", "comms.network",
                                                         "comms.report", "comms.refresh"};
    const unsigned int place = args->at - CLI_COMMS_CHOOSE;
    const char *const label =
        ((args->at >= CLI_COMMS_CHOOSE) && (place < CLI_COMMS_READ)) ? cli_message(s_labels[place]) : "";
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 256ULL});
    return label;
}
