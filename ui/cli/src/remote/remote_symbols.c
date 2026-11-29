// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// remote_symbols.c: the asks of the far tree's symbols. The near end sends each ask and waits for its answer. The far
// end reads its own tree on a thread of its servers and answers (remote_symbols.h)
#include "../command_line/serial.h"
#include "remote_symbols.h"
#include "../servers/servers_internal.h"
#include "remote_internal.h"
#include "remote_mode.h"
#include "remote_programs.h"
#include "remote_views.h"

// the kinds of a message of the symbols: the three asks, and an answer
#define SYMBOLS_DECLARATIONS 1u
#define SYMBOLS_NAMES 2u
#define SYMBOLS_SIGNATURE 3u
#define SYMBOLS_ANSWER 4u
// the bytes before a message's fields: its kind and its number
#define SYMBOLS_HEAD 5ULL
// the asks that wait at once, and the most bytes of an answer of declarations or of names
#define SYMBOLS_ASKS_MAX 16u
#define SYMBOLS_ANSWER_MAX (1ULL << 20u)

// One ask that waits: its number, 0 for a free place, whether its answer came, and the answer in a movable cell
typedef struct
{
    unsigned int number;
    int came;
    const CarcerMovableEntry *cell;
    unsigned long long size;
} SymbolsAsk;

// The asks that wait and the number of the last one. The gate of the mode holds them
static struct
{
    SymbolsAsk asks[SYMBOLS_ASKS_MAX];
    unsigned int last;
} s_symbols;

// the ask `ask` freed, its answer with it, under the gate
static void symbols_ask_freed(SymbolsAsk *ask)
{
    if (ask->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(ask->cell, g_cli_remote_owner);
    }
    memor.set(&(MemoriaCfg){.dst = ask, .val = 0, .bytes = sizeof(*ask)});
}

// One ask of the symbols on the owner of the remote mode: its kind and its message. Then its place and its number,
// and whether the link took it. A wait reads the answer into the copy, its bytes into `size`
typedef struct
{
    unsigned int kind;
    unsigned char *message;
    const unsigned char *field;
    unsigned long long field_size;
    SymbolsAsk *ask;
    unsigned int number;
    int sent;
    int waiting;
    unsigned long long until;
    unsigned char *answer;
    unsigned long long size;
} SymbolsOwn;

// a free place taken for the ask and its message sent on the link, on the thread of the owner
static void symbols_sent_owned(void *context)
{
    // Explicit cast reads the context as the ask that the caller gave
    SymbolsOwn *const own = (SymbolsOwn *)context;
    unsigned char *const message = own->message;
    SymbolsAsk *ask = NULL;
    for (unsigned int at = 0u; (ask == NULL) && (at < SYMBOLS_ASKS_MAX); at += 1u)
    {
        ask = (s_symbols.asks[at].number == 0u) ? &s_symbols.asks[at] : NULL;
    }
    own->ask = ask;
    if (ask == NULL)
    {
        return;
    }
    // a number of 0 marks a free place, and so the numbers skip it
    s_symbols.last = (s_symbols.last == 0xFFFFFFFFu) ? 1u : (s_symbols.last + 1u);
    own->number = s_symbols.last;
    ask->number = own->number;
    // a kind is one byte
    message[0] = (unsigned char)own->kind;
    remote_number_put(&message[1], own->number, 4u);
    memor.cpy(&(MemoriaCfg){.dst = message + SYMBOLS_HEAD, .src = own->field, .bytes = own->field_size});
    char why[128];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliRemoteLink *const link = cli_remote_mode_link();
    own->sent = (link != NULL) && (EMBED_CALL(cli_remote.sent, CliRemoteCfg, .link = link,
                                              .channel = CLI_REMOTE_SYMBOLS, .bytes = message,
                                              .size = SYMBOLS_HEAD + own->field_size,
                                              .err_msg = &err_msg) == CLI_REMOTE_QUEUED);
    if (!own->sent)
    {
        symbols_ask_freed(ask);
    }
}

// One look at the ask, on the thread of the owner. The answer that came goes into a copy. The ask ends where its
// answer came, where the link went down, or where its time ran out
static void symbols_looked_owned(void *context)
{
    // Explicit cast reads the context as the ask that the caller gave
    SymbolsOwn *const own = (SymbolsOwn *)context;
    SymbolsAsk *const ask = own->ask;
    const int came = (ask->number == own->number) && ask->came;
    if (came)
    {
        own->size = ask->size;
        own->answer = g_platform_guard->temporary_buf_alloc(ask->size + 1ULL, g_cli_remote_owner);
        if (own->answer != NULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = ask->cell, .offset = 0ULL, .dst = own->answer, .bytes = ask->size});
            own->answer[ask->size] = 0u;
        }
    }
    const unsigned int state = cli_remote_mode_state();
    own->waiting = !came && ((state == CLI_REMOTE_UP) || (state == CLI_REMOTE_JOINING)) &&
                   (cli_clock_milliseconds() < own->until);
    if (!own->waiting && (ask->number == own->number))
    {
        symbols_ask_freed(ask);
    }
}

// An ask of `kind` with `field_size` bytes of `field` sent to the far imp, and its answer waited for. The answer is in
// a temporary cell of the caller's with its bytes in `answer_size`. It is NULL where none came in the wait, or where
// the link is not up
static unsigned char *symbols_asked(unsigned int kind, const unsigned char *field, unsigned long long field_size,
                                    unsigned long long *answer_size)
{
    unsigned char *const message =
        g_platform_guard->temporary_buf_alloc(SYMBOLS_HEAD + field_size, g_cli_remote_owner);
    if (message == NULL)
    {
        return NULL;
    }
    SymbolsOwn own = {kind, message, field, field_size, NULL, 0u, 0, 1, 0ULL, NULL, 0ULL};
    cli_serial_run(cli_remote_owner(), symbols_sent_owned, &own);
    g_platform_guard->persistent_buf_release(message, g_cli_remote_owner);
    if (!own.sent)
    {
        return NULL;
    }
    // The wait ends as the answer comes, as the link goes down, or as its time runs out
    own.until = cli_clock_milliseconds() + CLI_REMOTE_SYMBOLS_WAIT_MS;
    while (own.waiting)
    {
        cli_serial_run(cli_remote_owner(), symbols_looked_owned, &own);
        if (own.waiting)
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
        }
    }
    *answer_size = own.size;
    return own.answer;
}

// the text that ends at the first 0 from `*at` inside `size` bytes of `bytes`, `*at` moved past its 0: the text, or
// NULL where no 0 ends it
static const char *symbols_text_read(const unsigned char *bytes, unsigned long long size, unsigned long long *at,
                                     unsigned long long *length)
{
    if (*at >= size)
    {
        return NULL;
    }
    const char *const text = (const char *)&bytes[*at];
    const unsigned long long measured = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = size - *at});
    if ((*at + measured) >= size)
    {
        return NULL;
    }
    *length = measured;
    *at += measured + 1ULL;
    return text;
}

int cli_remote_symbols_declarations(const CliSymbolsQueryMaxCfg *args)
{
    const unsigned long long query_bytes =
        cellul.len(&(CatenaFinitaCfg){.src = args->query, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
    unsigned char field[4u + CLI_PATH_MAX_LEN + 1u];
    remote_number_put(field, args->max, 4u);
    memor.cpy(&(MemoriaCfg){.dst = field + 4, .src = args->query, .bytes = query_bytes});
    unsigned long long size = 0ULL;
    unsigned char *const answer = symbols_asked(SYMBOLS_DECLARATIONS, field, 4ULL + query_bytes, &size);
    if (answer == NULL)
    {
        return 0;
    }
    // the answer's first byte is 1 where the far tree's first read still runs
    const int reading = (size > 0ULL) && (answer[0] != 0u);
    unsigned long long at = 1ULL;
    int whole = 1;
    while (whole && ((at + 4ULL) < size))
    {
        // a line is four bytes, which an unsigned int holds
        const unsigned int line = (unsigned int)remote_number_read(&answer[at], 4u);
        at += 4ULL;
        unsigned long long name_length = 0ULL;
        unsigned long long type_length = 0ULL;
        unsigned long long path_length = 0ULL;
        unsigned long long text_length = 0ULL;
        const char *const name = symbols_text_read(answer, size, &at, &name_length);
        const char *const type = symbols_text_read(answer, size, &at, &type_length);
        const char *const path = symbols_text_read(answer, size, &at, &path_length);
        const char *const text = symbols_text_read(answer, size, &at, &text_length);
        whole = (name != NULL) && (type != NULL) && (path != NULL) && (text != NULL);
        if (whole)
        {
            args->each(&(CliEachFoundCfg){.context = args->context,
                                          .name = name,
                                          .name_length = name_length,
                                          .type = type,
                                          .path = path,
                                          .text = text,
                                          .text_length = text_length,
                                          .line = line});
        }
    }
    g_platform_guard->persistent_buf_release(answer, g_cli_remote_owner);
    return reading;
}

int cli_remote_symbols_names(const CliSymbolsPathEachCfg *args)
{
    const unsigned long long path_bytes =
        cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
    unsigned long long size = 0ULL;
    unsigned char *const answer =
        symbols_asked(SYMBOLS_NAMES, (const unsigned char *)args->path, path_bytes, &size);
    if (answer == NULL)
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    const char *name = symbols_text_read(answer, size, &at, &length);
    while (name != NULL)
    {
        args->each(&(CliEachTextLengthCfg){.context = args->context, .text = name, .length = length});
        name = symbols_text_read(answer, size, &at, &length);
    }
    g_platform_guard->persistent_buf_release(answer, g_cli_remote_owner);
    return 1;
}

int cli_remote_symbols_signature(const CliSymbolsPathTextSizeOutCfg *args)
{
    const char *const state = (args->state != NULL) ? args->state : "";
    const unsigned long long path_bytes =
        cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
    const unsigned long long state_bytes = cellul.len(&(CatenaFinitaCfg){.src = state, .cap = CLI_NAME_MAX_LEN}) + 1ULL;
    const unsigned long long field_size = 8ULL + path_bytes + state_bytes + args->size;
    unsigned char *const field = g_platform_guard->temporary_buf_alloc(field_size, g_cli_remote_owner);
    if (field == NULL)
    {
        return 0;
    }
    remote_number_put(field, args->line, 4u);
    remote_number_put(field + 4, args->col, 4u);
    memor.cpy(&(MemoriaCfg){.dst = field + 8, .src = args->path, .bytes = path_bytes});
    memor.cpy(&(MemoriaCfg){.dst = field + 8ULL + path_bytes, .src = state, .bytes = state_bytes});
    memor.cpy(&(MemoriaCfg){.dst = field + 8ULL + path_bytes + state_bytes, .src = args->text, .bytes = args->size});
    unsigned long long size = 0ULL;
    unsigned char *const answer = symbols_asked(SYMBOLS_SIGNATURE, field, field_size, &size);
    g_platform_guard->persistent_buf_release(field, g_cli_remote_owner);
    if (answer == NULL)
    {
        return 0;
    }
    const int found = (size == (1ULL + sizeof(CliSignatureStore))) && (answer[0] != 0u) && (args->store != NULL);
    if (found)
    {
        // The store's panel points into its own arrays, and so each pointer goes to the arrays of this store
        CliSignatureStore *const store = args->store;
        memor.cpy(&(MemoriaCfg){.dst = store, .src = answer + 1, .bytes = sizeof(*store)});
        store->panel.label = store->label;
        store->panel.parameter = store->parameter;
        store->panel.differs = store->differs;
        store->panel.doc = store->doc;
    }
    g_platform_guard->persistent_buf_release(answer, g_cli_remote_owner);
    return found;
}

void cli_remote_symbols_taken(const unsigned char *bytes, unsigned long long size)
{
    if ((size < SYMBOLS_HEAD) || (bytes[0] != SYMBOLS_ANSWER))
    {
        return;
    }
    // a number is four bytes, which an unsigned int holds
    const unsigned int number = (unsigned int)remote_number_read(&bytes[1], 4u);
    for (unsigned int at = 0u; at < SYMBOLS_ASKS_MAX; at += 1u)
    {
        SymbolsAsk *const ask = &s_symbols.asks[at];
        if ((number == 0u) || (ask->number != number) || ask->came)
        {
            continue;
        }
        const unsigned long long answer_size = size - SYMBOLS_HEAD;
        ask->cell = g_platform_guard->movable_buf_alloc(answer_size + 1ULL, g_cli_remote_owner);
        if (ask->cell != NULL)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = ask->cell, .offset = 0ULL, .src = bytes + SYMBOLS_HEAD, .bytes = answer_size});
        }
        ask->size = (ask->cell != NULL) ? answer_size : 0ULL;
        ask->came = 1;
    }
}

void cli_remote_symbols_ended(void)
{
    for (unsigned int at = 0u; at < SYMBOLS_ASKS_MAX; at += 1u)
    {
        symbols_ask_freed(&s_symbols.asks[at]);
    }
}

// The head of a far ask on the jobs' ring: the link of its answer, and its kind and number. Then the bytes of its
// fields after the head
typedef struct
{
    CliRemoteLink *link;
    unsigned int kind;
    unsigned int number;
    unsigned long long size;
} SymbolsFarJob;

// one declaration of the far tree written to the answer that `context` names
static void symbols_far_found(const CliEachFoundCfg *args)
{
    VerbaLinea *const out = args->context;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        // a line is four bytes, each a byte of it from the lowest
        mmgr_line_ch(out, (char)((args->line >> (8u * at)) & 0xFFu));
    }
    mmgr_line_put_n(out, args->name, args->name_length);
    mmgr_line_ch(out, '\0');
    mmgr_line_put(out, (args->type != NULL) ? args->type : "");
    mmgr_line_ch(out, '\0');
    mmgr_line_put(out, (args->path != NULL) ? args->path : "");
    mmgr_line_ch(out, '\0');
    mmgr_line_put_n(out, args->text, args->text_length);
    mmgr_line_ch(out, '\0');
}

// one name of the far tree written to the answer that `context` names
static void symbols_far_named(const CliEachTextLengthCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put_n(out, args->text, args->length);
    mmgr_line_ch(out, '\0');
}

// The far ask of the job read on a thread of the servers, and its answer kept for the far end's step. An answer past
// SYMBOLS_ANSWER_MAX goes as far as it fits
static void symbols_far_job(const CliServersJobCfg *args)
{
    if (args->size < sizeof(SymbolsFarJob))
    {
        return;
    }
    // the call reads the job's bytes where the jobs ring hands them, for as long as it runs
    const SymbolsFarJob *const job = (const SymbolsFarJob *)args->job;
    const unsigned char *const field = (const unsigned char *)(job + 1);
    const unsigned long long room = SYMBOLS_HEAD + ((job->kind == SYMBOLS_SIGNATURE)
                                                        ? (1ULL + sizeof(CliSignatureStore))
                                                        : SYMBOLS_ANSWER_MAX);
    unsigned char *const message = g_platform_guard->temporary_buf_alloc(room, g_cli_remote_owner);
    if (message == NULL)
    {
        return;
    }
    message[0] = (unsigned char)SYMBOLS_ANSWER;
    remote_number_put(&message[1], job->number, 4u);
    VerbaLinea out = mmgr_line_over((char *)message + SYMBOLS_HEAD, room - SYMBOLS_HEAD);
    const char *const root = cli_remote_host_tree();
    if ((job->kind == SYMBOLS_DECLARATIONS) && (job->size > 4ULL))
    {
        EMBED_CALL(cli_symbols_root.tree_walk, CliSymbolsRootCfg, .root = root);
        mmgr_line_ch(&out, '\0');
        const int reading = EMBED_CALL(cli_symbols_query_max.tree_declarations_each, CliSymbolsQueryMaxCfg,
                                       .query = (const char *)field + 4,
                                       // a max is four bytes, which an unsigned int holds
                                       .max = (unsigned int)remote_number_read(field, 4u), .each = symbols_far_found,
                                       .context = &out);
        message[SYMBOLS_HEAD] = reading ? 1u : 0u;
    }
    else if (job->kind == SYMBOLS_NAMES)
    {
        EMBED_CALL(cli_symbols_root.tree_walk, CliSymbolsRootCfg, .root = root);
        (void)EMBED_CALL(cli_symbols_path_each.names_each, CliSymbolsPathEachCfg, .path = (const char *)field,
                         .each = symbols_far_named, .context = &out);
    }
    else if ((job->kind == SYMBOLS_SIGNATURE) && (job->size > 8ULL))
    {
        const char *const path = (const char *)field + 8;
        const unsigned long long path_bytes =
            cellul.len(&(CatenaFinitaCfg){.src = path, .cap = job->size - 8ULL}) + 1ULL;
        const char *const state = path + path_bytes;
        const unsigned long long state_bytes =
            cellul.len(&(CatenaFinitaCfg){.src = state, .cap = job->size - 8ULL - path_bytes}) + 1ULL;
        const unsigned long long text_at = 8ULL + path_bytes + state_bytes;
        // the store holds pointers, and so it lies in a cell of its own, aligned there, and goes into the message after
        CliSignatureStore *const store =
            g_platform_guard->temporary_buf_alloc(sizeof(CliSignatureStore), g_cli_remote_owner);
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea ignored = {why, sizeof(why), 0ULL};
        const int found =
            (store != NULL) && (text_at <= job->size) &&
            EMBED_CALL(cli_symbols_path_text_size_out.signature_read, CliSymbolsPathTextSizeOutCfg, .path = path,
                       .text = (const char *)field + text_at, .size = job->size - text_at,
                       .state = (state[0] != '\0') ? state : "root",
                       // a line and a column are four bytes, which an unsigned int holds
                       .line = (unsigned int)remote_number_read(field, 4u),
                       .col = (unsigned int)remote_number_read(field + 4, 4u), .err_msg = &ignored, .store = store);
        message[SYMBOLS_HEAD] = found ? 1u : 0u;
        if (found)
        {
            memor.cpy(&(MemoriaCfg){.dst = message + SYMBOLS_HEAD + 1, .src = store, .bytes = sizeof(*store)});
        }
        g_platform_guard->persistent_buf_release(store, g_cli_remote_owner);
        out.at = found ? (1ULL + sizeof(CliSignatureStore)) : 1ULL;
    }
    cli_remote_far_queued(job->link, CLI_REMOTE_SYMBOLS, message, SYMBOLS_HEAD + out.at);
    g_platform_guard->persistent_buf_release(message, g_cli_remote_owner);
}

void cli_remote_symbols_far_taken(CliRemoteLink *link, const unsigned char *bytes, unsigned long long size)
{
    if (size < SYMBOLS_HEAD)
    {
        return;
    }
    const unsigned long long field_size = size - SYMBOLS_HEAD;
    unsigned char *const job_bytes =
        g_platform_guard->temporary_buf_alloc(sizeof(SymbolsFarJob) + field_size + 1ULL, g_cli_remote_owner);
    if (job_bytes == NULL)
    {
        return;
    }
    // the job's head lies first in its cell, aligned there, and the fields after it with a 0 that ends the last text
    SymbolsFarJob *const job = (SymbolsFarJob *)(void *)job_bytes;
    // a number is four bytes, which an unsigned int holds
    *job = (SymbolsFarJob){link, bytes[0], (unsigned int)remote_number_read(&bytes[1], 4u), field_size};
    memor.cpy(&(MemoriaCfg){.dst = job + 1, .src = bytes + SYMBOLS_HEAD, .bytes = field_size});
    job_bytes[sizeof(SymbolsFarJob) + field_size] = 0u;
    (void)EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = symbols_far_job, .job = job_bytes,
                     .size = sizeof(SymbolsFarJob) + field_size + 1ULL);
    g_platform_guard->persistent_buf_release(job_bytes, g_cli_remote_owner);
}
