// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// messages.c: the catalog of the program's messages. It reads en.json once into a table of each ID and its English
// text, sorted by ID, and a binary search finds an ID. The texts of another locale are a column beside the table, one
// text for each ID, English where the locale has none. The code reads a locale the first time that the program takes
// it, and keeps it. A change of locale then moves the column that a read takes, and no text that a reader holds goes
// away.
//
// A catalog comes with the program, or is a file <tag>.json in the folder messages beside the program, or both. The
// file adds its texts over those of the catalog that comes with the program. A file of a tag that no catalog has adds
// a locale. The code lists the locales once, at the first read, and sorts them by tag.
//
// The read of a catalog runs on a job ring of its own. Thus two threads never read one at once. A read of a text takes
// no job once the table is whole
#include "messages.h"

#include "../../base/job_ring/job_ring.h"
#include "../../formats/cfg_json/cfg_json.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "../utf8/utf8.h"
#include "embed_atomic.h"
#include "verbum_scrutor/verbum_scrutor.h"

// the locales that the program reads at max, those that come with it and those beside it together
#define MESSAGES_LOCALES 32u
// no place in a table
#define MESSAGES_NONE 0xffffffffu

// an ID and its English text, both in the catalog's text cell
typedef struct
{
    const char *id;
    const char *english;
} MessageEntry;

// A locale: its tag in lower case, which orders the table, and its name as the name of its catalog has it. Then the
// catalog that comes with the program, EMBED_NULL for none, and 1 where the folder beside the program holds a file of
// the locale. Last, its column, EMBED_NULL until the code reads it, and EMBED_NULL for English where the entries hold
// every text
typedef struct
{
    char tag[MESSAGES_TAG];
    char name[MESSAGES_TAG];
    const MessagesBundled *bundled;
    int on_disk;
    const char **column;
} MessagesLocale;

// The catalog: the entries in the order of their IDs, and how many there are. Then the locales in the order of their
// tags, how many there are, and the place of English. Then the folder of the catalogs beside the program, and the
// separator of its path. Last, the place of the locale that the reads take, and 1 once the entries are whole
static struct
{
    MessageEntry *entry;
    unsigned int count;
    MessagesLocale locale[MESSAGES_LOCALES];
    unsigned int locales;
    unsigned int english;
    char folder[PATH_MAX_LEN];
    char separator;
    embed_atomic_u32 taken;
    embed_atomic_u32 ready;
} s_messages = {.english = MESSAGES_NONE, .taken = EMBED_ATOMIC_INIT(MESSAGES_NONE), .ready = EMBED_ATOMIC_INIT(0u)};

static JobRing s_messages_jobs = JOB_RING_INIT(s_messages_jobs);

// What a read of a catalog works with: the place of its locale, and an ID or a tag that a search finds. Also the text
// of a catalog with its size. Then the column that the catalog's texts go in, EMBED_NULL where they make the entries,
// and what the read reports on
typedef struct
{
    unsigned int at;
    const char *id;
    const char *tag;
    unsigned long long size;
    const char *text;
    const char **column;
    VerbaLinea *err_msg;
} MessagesCtx;

// The order of two texts: -1, 0 or 1. The shorter text with its terminator holds the first difference at the latest.
// The compare thus reads no byte past the end of either text
static int messages_text_order(const char *one, const char *other)
{
    const embed_word one_length = cellul.len(&(CatenaFinitaCfg){.src = one, .cap = PLATFORM_TEXT_TO_TERMINATOR});
    const embed_word other_length = cellul.len(&(CatenaFinitaCfg){.src = other, .cap = PLATFORM_TEXT_TO_TERMINATOR});
    const embed_word length = ((one_length < other_length) ? one_length : other_length) + 1u;
    const embed_iword order = memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = length});
    return (order > 0) - (order < 0);
}

// the `size` bytes at `text` with each ASCII capital made its small letter, a word at a time
static void messages_text_lowered(char *text, unsigned long long size)
{
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const embed_word bytes = ((size - at) < MMGR_SWAR_BYTES) ? (embed_word)(size - at) : MMGR_SWAR_BYTES;
        embed_word loaded = 0u;
        memor.cpy(&(MemoriaCfg){.dst = &loaded, .src = text + at, .bytes = bytes});
        const embed_word folded = verbum.fold_lower(&(ScrutWordCfg){.word = loaded});
        memor.cpy(&(MemoriaCfg){.dst = text + at, .src = &folded, .bytes = bytes});
        at += bytes;
    }
}

// The `count` elements of `size` bytes at `base` put in the order of `order`. The room of the sort comes from the
// temporary tier, and goes back as the sort ends
static void messages_sorted(void *base, unsigned long long count, unsigned long long size,
                            int (*order)(const void *left, const void *right))
{
    void *const sort_room = g_platform_guard->temporary_buf_alloc(count * size, g_messages_owner);
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = base, .bytes = (embed_word)size, .scratch = sort_room,
                     .count = (embed_word)count, .order = order);
    g_platform_guard->buf_release(sort_room, g_messages_owner);
}

static int messages_entry_order(const void *one, const void *other)
{
    return messages_text_order(((const MessageEntry *)one)->id, ((const MessageEntry *)other)->id);
}

static int messages_locale_order(const void *one, const void *other)
{
    return messages_text_order(((const MessagesLocale *)one)->tag, ((const MessagesLocale *)other)->tag);
}

// the place of the entry whose ID is `id`, MESSAGES_NONE where the table holds none
EMBED_INLINE unsigned int messages_found(const MessagesCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = s_messages.count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = messages_text_order(args->id, s_messages.entry[middle].id);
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
    return MESSAGES_NONE;
}

// the place of the locale whose tag is the first `size` bytes of `tag`, ASCII's case aside. MESSAGES_NONE where the
// table holds none, or where the tag passes its bound
EMBED_INLINE unsigned int messages_tagged(const MessagesCtx *args)
{
    if (args->size >= MESSAGES_TAG)
    {
        return MESSAGES_NONE;
    }
    char lowered[MESSAGES_TAG];
    memor.cpy(&(MemoriaCfg){.dst = lowered, .src = args->tag, .bytes = (embed_word)args->size});
    lowered[args->size] = '\0';
    messages_text_lowered(lowered, args->size);
    unsigned int low = 0u;
    unsigned int high = s_messages.locales;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = messages_text_order(lowered, s_messages.locale[middle].tag);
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
    return MESSAGES_NONE;
}

// The `size` bytes of the catalog `text` read, `tag` its locale. Its tokens go in a cell of the temporary tier for this
// call alone. The IDs and the texts go in one cell of the persistent tier, which lasts as long as the program runs.
// Where `column` is EMBED_NULL, the call makes the entries and sorts them once. Otherwise each text of an ID that the
// entries hold goes in its place in `column`. 1, or 0 with why put on `err_msg`
EMBED_INLINE int messages_text_read(const MessagesCtx *args)
{
    const unsigned int tokens = cfg_json_tokens_counted(args->text, (embed_word)args->size) + 1u;
    CfgJsonToken *const token =
        g_platform_guard->temporary_buf_alloc((unsigned long long)tokens * EMBED_SIZEOF(*token), g_messages_owner);
    CfgJsonParse parse;
    // a catalog far below what an embed_word counts
    if ((token == EMBED_NULL) || !cfg_json_parse_metadata(args->text, (embed_word)args->size, token, tokens, &parse))
    {
        mmgr_line_put(args->err_msg, "The message catalog ");
        mmgr_line_put(args->err_msg, args->tag);
        mmgr_line_put(args->err_msg, ".json is not valid JSON.");
        g_platform_guard->buf_release(token, g_messages_owner);
        return 0;
    }
    const unsigned int messages = cfg_json_member(args->text, token, 0u, "messages");
    const unsigned int count =
        ((messages != 0u) && (token[messages].type == CFG_JSON_OBJECT)) ? token[messages].count : 0u;
    const int english = (args->column == EMBED_NULL);
    // each ID and each text decoded is no longer than its JSON, and has an end of its own
    const unsigned long long text_bytes = args->size + (2ULL * count);
    char *const decoded = g_platform_guard->persistent_buf_alloc(text_bytes, g_messages_owner);
    MessageEntry *const entry = english ? g_platform_guard->persistent_buf_alloc(
                                              (unsigned long long)count * EMBED_SIZEOF(MessageEntry), g_messages_owner)
                                        : EMBED_NULL;
    if ((decoded == EMBED_NULL) || (english && (entry == EMBED_NULL) && (count != 0u)))
    {
        mmgr_line_put(args->err_msg, "Not enough memory for the message catalog ");
        mmgr_line_put(args->err_msg, args->tag);
        mmgr_line_put(args->err_msg, ".json.");
        g_platform_guard->buf_release(entry, g_messages_owner);
        g_platform_guard->buf_release(decoded, g_messages_owner);
        g_platform_guard->buf_release(token, g_messages_owner);
        return 0;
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
            (void)cfg_json_string(args->text, &token[key], id, (embed_word)left);
            const unsigned long long id_used = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = left}) + 1ULL;
            char *const said = id + id_used;
            (void)cfg_json_string(args->text, &token[value], said, (embed_word)(left - id_used));
            const unsigned long long said_used =
                cellul.len(&(CatenaFinitaCfg){.src = said, .cap = left - id_used}) + 1ULL;
            at_text = said + said_used;
            left -= id_used + said_used;
            if (english)
            {
                entry[kept] = (MessageEntry){id, said};
                kept += 1u;
            }
            else
            {
                const unsigned int found = EMBED_CALL(messages_found, MessagesCtx, .id = id);
                if (found != MESSAGES_NONE)
                {
                    args->column[found] = said;
                }
            }
        }
        key = token[value].next;
    }
    g_platform_guard->buf_release(token, g_messages_owner);
    if (english)
    {
        messages_sorted(entry, kept, EMBED_SIZEOF(MessageEntry), messages_entry_order);
        s_messages.entry = entry;
        s_messages.count = kept;
    }
    return 1;
}

// The file of the locale at `at` in the folder beside the program read into `column`. The read maps the file's bytes
// for this call alone. 1, or 0 with why put on `err_msg`
EMBED_INLINE int messages_file_read(const MessagesCtx *args)
{
    const MessagesLocale *const locale = &s_messages.locale[args->at];
    char path[PATH_MAX_LEN];
    VerbaLinea path_line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&path_line, s_messages.folder);
    mmgr_line_ch(&path_line, s_messages.separator);
    mmgr_line_put(&path_line, locale->name);
    mmgr_line_put(&path_line, ".json");
    unsigned long long size = 0ULL;
    const unsigned char *const text =
        (mmgr_line_finish(&path_line) != 0ULL) ? platform_file_mapped(path, &size) : EMBED_NULL;
    if (text == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "Cannot read the message catalog ");
        mmgr_line_put(args->err_msg, path);
        mmgr_line_ch(args->err_msg, '.');
        return 0;
    }
    const int read = EMBED_CALL(messages_text_read, MessagesCtx, .text = (const char *)text, .size = size,
                                .tag = locale->name, .column = args->column, .err_msg = args->err_msg);
    platform_file_unmapped(text, size);
    return read;
}

// The column of the locale at `at` made. English goes in each place first. Then come the texts of the catalog that
// comes with the program, then those of the file beside it. 1, or 0 with why put on `err_msg`
EMBED_INLINE int messages_column_made(const MessagesCtx *args)
{
    MessagesLocale *const locale = &s_messages.locale[args->at];
    // The process keeps the column of each locale that it reads: the persistent tier
    const char **const column = g_platform_guard->persistent_buf_alloc(
        ((unsigned long long)s_messages.count + 1ULL) * EMBED_SIZEOF(const char *), g_messages_owner);
    if (column == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "Not enough memory for the message catalog ");
        mmgr_line_put(args->err_msg, locale->name);
        mmgr_line_put(args->err_msg, ".json.");
        return 0;
    }
    for (unsigned int at = 0u; at < s_messages.count; at += 1u)
    {
        column[at] = s_messages.entry[at].english;
    }
    const int bundled =
        (locale->bundled == EMBED_NULL) || (args->at == s_messages.english) ||
        EMBED_CALL(messages_text_read, MessagesCtx, .text = (const char *)locale->bundled->text,
                   .size = locale->bundled->size, .tag = locale->name, .column = column, .err_msg = args->err_msg);
    // a file beside the program that does not read leaves the texts that came with the program, and reports why
    const int filed =
        !bundled || !locale->on_disk ||
        EMBED_CALL(messages_file_read, MessagesCtx, .at = args->at, .column = column, .err_msg = args->err_msg);
    locale->column = column;
    return bundled && filed;
}

// The locale `name` put on the end of the table, with the catalog `bundled` that comes with the program. Where
// `bundled` is EMBED_NULL, the locale has its file beside the program. A name past its bound, or a locale past the
// table's, stays out
EMBED_INLINE void messages_locale_put(const char *name, unsigned long long size, const MessagesBundled *bundled)
{
    if ((size == 0ULL) || (size >= MESSAGES_TAG) || (s_messages.locales >= MESSAGES_LOCALES))
    {
        return;
    }
    MessagesLocale *const locale = &s_messages.locale[s_messages.locales];
    memor.cpy(&(MemoriaCfg){.dst = locale->name, .src = name, .bytes = (embed_word)size});
    locale->name[size] = '\0';
    memor.cpy(&(MemoriaCfg){.dst = locale->tag, .src = locale->name, .bytes = (embed_word)size + 1u});
    messages_text_lowered(locale->tag, size);
    locale->bundled = bundled;
    locale->on_disk = (bundled == EMBED_NULL);
    locale->column = EMBED_NULL;
    s_messages.locales += 1u;
}

// each file of the folder beside the program that ends in .json, put in the table as a locale
static void messages_file_each(void *context, const char *name, int folder)
{
    (void)context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = PATH_MAX_LEN});
    if (!folder && (length > 5ULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = name + length - 5ULL, .other = ".json", .cap = 6ULL}))
    {
        messages_locale_put(name, length - 5ULL, EMBED_NULL);
    }
}

// The table of locales made once: those that come with the program, then the files beside it, sorted by tag. Where
// both have a tag, the two become one locale with the catalog and the file
EMBED_INLINE void messages_locales_made(void)
{
    for (unsigned int at = 0u; at < bundled_messages_count(); at += 1u)
    {
        messages_locale_put(bundled_messages()[at].tag,
                            cellul.len(&(CatenaFinitaCfg){.src = bundled_messages()[at].tag, .cap = MESSAGES_TAG}),
                            &bundled_messages()[at]);
    }
    char program[PATH_MAX_LEN];
    if (platform_program_path(program, EMBED_SIZEOF(program)) != 0u)
    {
        const unsigned long long separator = EMBED_CALL(
            utf8_set.back_any, Utf8SetCfg, .text = program,
            .at = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = EMBED_SIZEOF(program)}), .set = "/\\");
        // the folder and each path in it take the separator of the program's own path
        s_messages.separator = (separator != 0ULL) ? program[separator - 1ULL] : '/';
        VerbaLinea folder = {s_messages.folder, EMBED_SIZEOF(s_messages.folder), 0ULL};
        (void)mmgr_line_put_n(&folder, program, (embed_word)separator);
        mmgr_line_put(&folder, "messages");
        if (mmgr_line_finish(&folder) != 0ULL)
        {
            (void)platform_folder_listed(s_messages.folder, messages_file_each, EMBED_NULL);
        }
    }
    messages_sorted(s_messages.locale, s_messages.locales, EMBED_SIZEOF(MessagesLocale), messages_locale_order);
    // the locales of one tag, next to each other once sorted, made one
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < s_messages.locales; at += 1u)
    {
        MessagesLocale *const before = (kept != 0u) ? &s_messages.locale[kept - 1u] : EMBED_NULL;
        const MessagesLocale *const locale = &s_messages.locale[at];
        if ((before != EMBED_NULL) && (messages_text_order(before->tag, locale->tag) == 0))
        {
            before->bundled = (before->bundled != EMBED_NULL) ? before->bundled : locale->bundled;
            if (locale->on_disk)
            {
                before->on_disk = 1;
                memor.cpy(&(MemoriaCfg){.dst = before->name, .src = locale->name, .bytes = MESSAGES_TAG});
            }
        }
        else
        {
            s_messages.locale[kept] = *locale;
            kept += 1u;
        }
    }
    s_messages.locales = kept;
}

// the entries read from en.json where they are not yet, and the locales listed. 1, or 0 with why put on `err_msg`
EMBED_INLINE int messages_english_read(const MessagesCtx *args)
{
    if (EMBED_ATOMIC_LOAD(&s_messages.ready) != 0u)
    {
        return 1;
    }
    if (s_messages.locales == 0u)
    {
        messages_locales_made();
    }
    s_messages.english = EMBED_CALL(messages_tagged, MessagesCtx, .tag = "en", .size = 2ULL);
    const MessagesBundled *const english =
        (s_messages.english != MESSAGES_NONE) ? s_messages.locale[s_messages.english].bundled : EMBED_NULL;
    if (english == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "The program has no message catalog en.json.");
        return 0;
    }
    if (!EMBED_CALL(messages_text_read, MessagesCtx, .text = (const char *)english->text, .size = english->size,
                    .tag = "en", .column = EMBED_NULL, .err_msg = args->err_msg))
    {
        return 0;
    }
    // an en.json beside the program changes the English texts
    if (s_messages.locale[s_messages.english].on_disk)
    {
        (void)EMBED_CALL(messages_column_made, MessagesCtx, .at = s_messages.english, .err_msg = args->err_msg);
    }
    EMBED_ATOMIC_STORE(&s_messages.taken, s_messages.english);
    EMBED_ATOMIC_STORE(&s_messages.ready, 1u);
    return 1;
}

// What a job of the catalog asks and what it gives back: the locale's tag, EMBED_NULL for none, and why it failed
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
    char system_tag[MESSAGES_TAG];
    const char *tag = job->tag;
    if ((tag == EMBED_NULL) || cellul.eq(&(CatenaFinitaCfg){.src = tag, .other = "system", .cap = MESSAGES_TAG}))
    {
        tag = (platform_locale(system_tag, EMBED_SIZEOF(system_tag)) != 0ULL) ? system_tag : "en";
    }
    job->out = EMBED_CALL(messages_english_read, MessagesCtx, .err_msg = job->err_msg);
    if (!job->out)
    {
        return;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = tag, .cap = MESSAGES_TAG});
    // the whole tag, then its language alone, the part before its first hyphen, then English
    unsigned int at = EMBED_CALL(messages_tagged, MessagesCtx, .tag = tag, .size = size);
    if (at == MESSAGES_NONE)
    {
        at = EMBED_CALL(messages_tagged, MessagesCtx, .tag = tag,
                        .size = cellul.span_not(&(CatenaFinitaCfg){.src = tag, .other = "-", .cap = size}));
    }
    at = (at == MESSAGES_NONE) ? s_messages.english : at;
    if ((at != s_messages.english) && (s_messages.locale[at].column == EMBED_NULL))
    {
        job->out = EMBED_CALL(messages_column_made, MessagesCtx, .at = at, .err_msg = job->err_msg);
    }
    EMBED_ATOMIC_STORE(&s_messages.taken, at);
}

// the entries whole, read on the catalog's job ring where they are not yet
EMBED_INLINE void messages_ready(void)
{
    if (EMBED_ATOMIC_LOAD(&s_messages.ready) == 0u)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        MessagesJob job = {EMBED_NULL, &err_msg, 0};
        job_ring_run(&s_messages_jobs, messages_english_job, &job);
    }
}

const char *command_line_message(const char *id)
{
    messages_ready();
    const unsigned int found = EMBED_CALL(messages_found, MessagesCtx, .id = id);
    if (found == MESSAGES_NONE)
    {
        return id;
    }
    const unsigned int taken = EMBED_ATOMIC_LOAD(&s_messages.taken);
    const char **const column = (taken < s_messages.locales) ? s_messages.locale[taken].column : EMBED_NULL;
    return (column != EMBED_NULL) ? column[found] : s_messages.entry[found].english;
}

// A name in braces, `size` bytes at `name`, and the names that a call gives, `count` of them
typedef struct
{
    const char *name;
    unsigned long long size;
    const char *const *names;
    unsigned int count;
} MessagesNameCtx;

// the place of the name in `names`, `count` where `names` does not hold it
EMBED_INLINE unsigned int messages_named(const MessagesNameCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = args->names[at], .cap = args->size + 1ULL}) == args->size) &&
            (cellul.diff(
                 &(CatenaFinitaCfg){.src = args->name, .other = args->names[at], .cap = (embed_word)args->size}) ==
             (embed_word)args->size))
        {
            return at;
        }
    }
    return args->count;
}

void command_line_message_put(const MessageCfg *args)
{
    const char *text = command_line_message(args->id);
    const char *const open = "{";
    while (text[0] != '\0')
    {
        const char *const brace =
            cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '{'});
        if (brace == EMBED_NULL)
        {
            mmgr_line_put(args->out, text);
            return;
        }
        (void)mmgr_line_put_n(args->out, text, (embed_word)(brace - text));
        const char *const name = brace + 1;
        const unsigned long long name_size =
            cellul.span_not(&(CatenaFinitaCfg){.src = name, .other = "{}", .cap = PLATFORM_TEXT_TO_TERMINATOR});
        const int closed = (name[name_size] == '}');
        const unsigned int named = closed ? EMBED_CALL(messages_named, MessagesNameCtx, .name = name, .size = name_size,
                                                       .names = args->names, .count = args->count)
                                          : args->count;
        const unsigned int numbered = (closed && (named == args->count))
                                          ? EMBED_CALL(messages_named, MessagesNameCtx, .name = name, .size = name_size,
                                                       .names = args->number_names, .count = args->number_count)
                                          : args->number_count;
        if ((named != args->count) && (args->sizes != EMBED_NULL) && (args->sizes[named] != MESSAGE_WHOLE))
        {
            (void)mmgr_line_put_n(args->out, args->values[named], (embed_word)args->sizes[named]);
            text = name + name_size + 1;
        }
        else if (named != args->count)
        {
            mmgr_line_put(args->out, args->values[named]);
            text = name + name_size + 1;
        }
        else if (numbered != args->number_count)
        {
            mmgr_line_decimal(args->out, args->numbers[numbered], 1u);
            text = name + name_size + 1;
        }
        else
        {
            mmgr_line_put(args->out, open);
            text = name;
        }
    }
}

int messages_locale(const MessageCfg *args)
{
    MessagesJob job = {args->tag, args->err_msg, 0};
    job_ring_run(&s_messages_jobs, messages_locale_job, &job);
    return job.out;
}

const char *messages_tag(void)
{
    messages_ready();
    const unsigned int taken = EMBED_ATOMIC_LOAD(&s_messages.taken);
    return (taken < s_messages.locales) ? s_messages.locale[taken].name : "en";
}
