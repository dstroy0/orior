// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// messages.c: the catalog of the program's messages. It reads en.json once into a table of each ID and its English
// text, sorted by ID, and a binary search finds an ID. The texts of another locale are a column beside the table, one
// text for each ID, English where the locale has none. The code reads a locale the first time that the program takes
// it, and keeps it. A change of locale then moves the column that a read takes, and no text that a reader holds goes
// away.
//
// The read of a catalog runs on a job ring of its own. Thus two threads never read one at once. A read of a text takes
// no job once the table is whole
#include "messages.h"

#include "../../../../includes/formats/cfg_json/cfg_json.h"
#include "../../../../includes/platform/platform.h"
#include "../command_line/cli_internal.h"
#include "../command_line/job_ring.h"
#include "../text/json_tree.h"
#include "../text/sort.h"
#include "../text/text.h"
#include "embed_atomic.h"

// the locales that the program reads at max, past the catalogs that come with it
#define CLI_MESSAGES_LOCALES 32u
// no catalog: the locale of no text column, which reads English
#define CLI_MESSAGES_NONE 0xffffffffu

// an ID and its English text, both in the catalog's text cell
typedef struct
{
    const char *id;
    const char *english;
} CliMessageEntry;

// The catalog: the entries in the order of their IDs, and how many there are. Then the text column of each bundled
// catalog in the order of g_cli_messages, NULL until the code reads it. The column of en.json stays NULL, since the
// entries hold its texts. Last, the place of en.json, the catalog that the reads take, and 1 once the entries are whole
static struct
{
    CliMessageEntry *entry;
    unsigned int count;
    const char **column[CLI_MESSAGES_LOCALES];
    unsigned int english;
    embed_atomic_u32 taken;
    embed_atomic_u32 ready;
} s_messages = {NULL, 0u, {NULL}, CLI_MESSAGES_NONE, EMBED_ATOMIC_INIT(CLI_MESSAGES_NONE), EMBED_ATOMIC_INIT(0u)};

static CliJobRing s_messages_jobs = CLI_JOB_RING_INIT(s_messages_jobs);

// what a read of a catalog works with: the catalog's place in g_cli_messages, and what it reports on
typedef struct
{
    unsigned int at;
    const char *id;
    const char *tag;
    unsigned long long size;
    VerbaLinea *err_msg;
} MessagesCtx;

static int messages_entry_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = ((const CliMessageEntry *)one)->id,
                      .other_pointer = ((const CliMessageEntry *)other)->id);
}

// the place of the entry whose ID is `id`, CLI_MESSAGES_NONE where the table holds none
EMBED_INLINE unsigned int messages_found(const MessagesCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = s_messages.count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = args->id,
                                     .other_pointer = s_messages.entry[middle].id);
        if (order == 0)
        {
            return middle;
        }
        if (order < 0)
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return CLI_MESSAGES_NONE;
}

// The catalog at `at` of g_cli_messages read. Its tokens go in a cell of the temporary tier for this call alone. The
// IDs and the texts go in one cell of the persistent tier, which lasts as long as the program runs. For en.json the
// call makes the entries and sorts them once. For another locale it makes the locale's column, English in each place
// that the locale does not translate. 1, or 0 with why put on `err_msg`
EMBED_INLINE int messages_catalog_read(const MessagesCtx *args)
{
    const CliMessagesBundled *const catalog = &g_cli_messages[args->at];
    const char *const text = (const char *)catalog->text;
    const unsigned int tokens =
        EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg, .text = text, .size = catalog->size) + 1u;
    CfgJsonToken *const token =
        g_platform_guard->temporary_buf_alloc((unsigned long long)tokens * sizeof(*token), g_cli_messages_owner);
    CfgJsonParse parse;
    // a catalog far below what an embed_word counts
    if ((token == NULL) || !cfg_json_parse_metadata(text, (embed_word)catalog->size, token, tokens, &parse))
    {
        mmgr_line_put(args->err_msg, "The message catalog ");
        mmgr_line_put(args->err_msg, catalog->tag);
        mmgr_line_put(args->err_msg, ".json does not read.");
        g_platform_guard->persistent_buf_release(token, g_cli_messages_owner);
        return 0;
    }
    const unsigned int messages = cfg_json_member(text, token, 0u, "messages");
    const unsigned int count =
        ((messages != 0u) && (token[messages].type == CFG_JSON_OBJECT)) ? token[messages].count : 0u;
    const int english = (args->at == s_messages.english);
    // each ID and each text decoded is no longer than its JSON, and has an end of its own
    const unsigned long long text_bytes = catalog->size + (2ULL * count);
    char *const decoded = g_platform_guard->persistent_buf_alloc(text_bytes, g_cli_messages_owner);
    void *const table =
        english ? g_platform_guard->persistent_buf_alloc((unsigned long long)count * sizeof(CliMessageEntry),
                                                         g_cli_messages_owner)
                : g_platform_guard->persistent_buf_alloc((unsigned long long)s_messages.count * sizeof(const char *),
                                                         g_cli_messages_owner);
    if ((decoded == NULL) || ((table == NULL) && ((count != 0u) || !english)))
    {
        mmgr_line_put(args->err_msg, "The message catalog ");
        mmgr_line_put(args->err_msg, catalog->tag);
        mmgr_line_put(args->err_msg, ".json has no room in memory.");
        g_platform_guard->persistent_buf_release(table, g_cli_messages_owner);
        g_platform_guard->persistent_buf_release(decoded, g_cli_messages_owner);
        g_platform_guard->persistent_buf_release(token, g_cli_messages_owner);
        return 0;
    }
    CliMessageEntry *const entry = english ? table : NULL;
    const char **const column = english ? NULL : table;
    for (unsigned int at = 0u; !english && (at < s_messages.count); at += 1u)
    {
        column[at] = s_messages.entry[at].english;
    }
    char *at_text = decoded;
    unsigned long long left = text_bytes;
    unsigned int kept = 0u;
    unsigned int key = messages + 1u;
    for (unsigned int member = 0u; member < count; member += 1u)
    {
        const unsigned int value = key + 1u;
        if (token[value].type == CFG_JSON_STRING)
        {
            char *const id = at_text;
            (void)cfg_json_string(text, &token[key], id, (embed_word)left);
            const unsigned long long id_used = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = left}) + 1ULL;
            char *const said = id + id_used;
            (void)cfg_json_string(text, &token[value], said, (embed_word)(left - id_used));
            const unsigned long long said_used =
                cellul.len(&(CatenaFinitaCfg){.src = said, .cap = left - id_used}) + 1ULL;
            at_text = said + said_used;
            left -= id_used + said_used;
            if (english)
            {
                entry[kept] = (CliMessageEntry){id, said};
                kept += 1u;
            }
            else
            {
                const unsigned int found = EMBED_CALL(messages_found, MessagesCtx, .id = id);
                if (found != CLI_MESSAGES_NONE)
                {
                    column[found] = said;
                }
            }
        }
        key = token[value].next;
    }
    g_platform_guard->persistent_buf_release(token, g_cli_messages_owner);
    if (english)
    {
        EMBED_CALL(cli_sort, CliSortCfg, .base = entry, .count = kept, .size = sizeof(CliMessageEntry),
                   .order = messages_entry_order);
        s_messages.entry = entry;
        s_messages.count = kept;
        return 1;
    }
    s_messages.column[args->at] = column;
    return 1;
}

// the place in g_cli_messages of the catalog whose tag is the first `size` bytes of `tag`, ASCII's case aside.
// CLI_MESSAGES_NONE where none is
EMBED_INLINE unsigned int messages_tagged(const MessagesCtx *args)
{
    for (unsigned int at = 0u; at < g_cli_messages_count; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = g_cli_messages[at].tag, .cap = CLI_MESSAGES_TAG}) == args->size) &&
            EMBED_CALL(cli_text_size_one.same_folded, CliTextSizeOneCfg, .one = args->tag, .size = args->size,
                       .other_pointer = g_cli_messages[at].tag))
        {
            return at;
        }
    }
    return CLI_MESSAGES_NONE;
}

// the entries read from en.json where they are not yet. 1, or 0 with why put on `err_msg`
EMBED_INLINE int messages_english_read(const MessagesCtx *args)
{
    if (EMBED_ATOMIC_LOAD(&s_messages.ready) != 0u)
    {
        return 1;
    }
    s_messages.english = EMBED_CALL(messages_tagged, MessagesCtx, .tag = "en", .size = 2ULL);
    if (s_messages.english == CLI_MESSAGES_NONE)
    {
        mmgr_line_put(args->err_msg, "The program holds no message catalog en.json.");
        return 0;
    }
    if (!EMBED_CALL(messages_catalog_read, MessagesCtx, .at = s_messages.english, .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_ATOMIC_STORE(&s_messages.taken, s_messages.english);
    EMBED_ATOMIC_STORE(&s_messages.ready, 1u);
    return 1;
}

// What a job of the catalog asks and what it gives back: the locale's tag, NULL for none, and why it failed
typedef struct
{
    const char *tag;
    VerbaLinea *err_msg;
    int out;
} MessagesJob;

static void messages_english_job(void *context)
{
    MessagesJob *const job = context;
    job->out = EMBED_CALL(messages_english_read, MessagesCtx, .err_msg = job->err_msg);
}

static void messages_locale_job(void *context)
{
    MessagesJob *const job = context;
    char system_tag[CLI_MESSAGES_TAG];
    const char *tag = job->tag;
    if ((tag == NULL) || cellul.eq(&(CatenaFinitaCfg){.src = tag, .other = "system", .cap = CLI_MESSAGES_TAG}))
    {
        tag = (platform_locale(system_tag, sizeof(system_tag)) != 0ULL) ? system_tag : "en";
    }
    job->out = EMBED_CALL(messages_english_read, MessagesCtx, .err_msg = job->err_msg);
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = tag, .cap = CLI_MESSAGES_TAG});
    // the whole tag, then its language alone, the part before its first hyphen, then English
    unsigned int at = EMBED_CALL(messages_tagged, MessagesCtx, .tag = tag, .size = size);
    if (at == CLI_MESSAGES_NONE)
    {
        at = EMBED_CALL(messages_tagged, MessagesCtx, .tag = tag,
                        .size = cellul.span_not(&(CatenaFinitaCfg){.src = tag, .other = "-", .cap = size}));
    }
    at = (at == CLI_MESSAGES_NONE) ? s_messages.english : at;
    if (job->out && (at != s_messages.english) && (at < CLI_MESSAGES_LOCALES) && (s_messages.column[at] == NULL))
    {
        job->out = EMBED_CALL(messages_catalog_read, MessagesCtx, .at = at, .err_msg = job->err_msg);
    }
    if (job->out && ((at == s_messages.english) || ((at < CLI_MESSAGES_LOCALES) && (s_messages.column[at] != NULL))))
    {
        EMBED_ATOMIC_STORE(&s_messages.taken, at);
    }
}

// the entries whole, read on the catalog's job ring where they are not yet
EMBED_INLINE void messages_ready(void)
{
    if (EMBED_ATOMIC_LOAD(&s_messages.ready) == 0u)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        MessagesJob job = {NULL, &err_msg, 0};
        cli_job_ring_run(&s_messages_jobs, messages_english_job, &job);
    }
}

const char *cli_message(const char *id)
{
    messages_ready();
    const unsigned int found = EMBED_CALL(messages_found, MessagesCtx, .id = id);
    if (found == CLI_MESSAGES_NONE)
    {
        return id;
    }
    const unsigned int taken = EMBED_ATOMIC_LOAD(&s_messages.taken);
    const char **const column =
        ((taken != s_messages.english) && (taken < CLI_MESSAGES_LOCALES)) ? s_messages.column[taken] : NULL;
    return (column != NULL) ? column[found] : s_messages.entry[found].english;
}

void cli_message_put(const CliMessageCfg *args)
{
    const char *text = cli_message(args->id);
    const char *const open = "{";
    while (text[0] != '\0')
    {
        const char *const brace = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES, .byte = '{'});
        if (brace == NULL)
        {
            mmgr_line_put(args->out, text);
            return;
        }
        (void)mmgr_line_put_n(args->out, text, (size_t)(brace - text));
        const char *const name = brace + 1;
        const unsigned long long name_size =
            cellul.span_not(&(CatenaFinitaCfg){.src = name, .other = "{}", .cap = CLI_POOL_BYTES});
        unsigned int named = args->count;
        for (unsigned int at = 0u; (name[name_size] == '}') && (at < args->count) && (named == args->count); at += 1u)
        {
            if ((cellul.len(&(CatenaFinitaCfg){.src = args->names[at], .cap = name_size + 1ULL}) == name_size) &&
                EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = name, .size = name_size,
                           .other_pointer = args->names[at]))
            {
                named = at;
            }
        }
        if (named != args->count)
        {
            mmgr_line_put(args->out, args->values[named]);
            text = name + name_size + 1;
        }
        else
        {
            mmgr_line_put(args->out, open);
            text = name;
        }
    }
}

int cli_messages_locale(const CliMessageCfg *args)
{
    MessagesJob job = {args->tag, args->err_msg, 0};
    cli_job_ring_run(&s_messages_jobs, messages_locale_job, &job);
    return job.out;
}

const char *cli_messages_tag(void)
{
    messages_ready();
    const unsigned int taken = EMBED_ATOMIC_LOAD(&s_messages.taken);
    return (taken < g_cli_messages_count) ? g_cli_messages[taken].tag : "en";
}
