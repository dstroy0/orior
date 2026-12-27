// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// version_catalog_read.c: a version catalog read. It holds each `[section]` and the entries under it: a key, bare or
// quoted, its parts joined by dots, `=` and a value, one entry a line. It passes over comments and blank lines. It also
// holds the errors of the read, each with its span.
//
// The call passes over a line whose entry it could not read, and reads the line after it as its own. It does not store
// parts of the catalog past what its storage holds, and marks the catalog full.
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "version_catalog_internal.h"

// A reader of a catalog: its text and the byte it is at
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long at;
} CliVersionsReader;

// no character, past the text's end
#define CLI_VERSIONS_END 0xffffffffu

typedef struct
{
    const CliVersionsReader *read_read;
    unsigned long long *length;
    const char *bytes;
    unsigned long long size;
    unsigned long long from;
    unsigned long long to;
    const char *message;
    const char *stops;
    CliVersionsReader *read;
    char quote;
    VerbaLinea *out;
    unsigned long long *from_pointer;
    unsigned long long *to_pointer;
    unsigned int character;
    unsigned int *first;
    unsigned int *last;
    unsigned int *count;
    unsigned int field_u32;
    CliVersionsField *field;
    CliVersionsRead *versions;
} VersionCatalogReadCtx;
// the character the reader is at and the bytes it takes, CLI_VERSIONS_END past the text's end
EMBED_INLINE unsigned int read_peek(const VersionCatalogReadCtx *args)
{
    unsigned long long *length = args->length;
    if (args->read_read->at >= args->read_read->size)
    {
        *length = 0ULL;
        return CLI_VERSIONS_END;
    }
    return EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->read_read->text,
                      .size = args->read_read->size, .at = args->read_read->at, .length = length);
}

// `size` bytes of `bytes` stored in the pool: where they start, CLI_VERSIONS_POOL where they do not fit
EMBED_INLINE unsigned int read_text_store(const VersionCatalogReadCtx *args)
{
    const char *bytes = args->bytes;
    CliVersionsParsed *const parsed = &args->versions->parsed;
    if (args->size + 1u > parsed->pool_capacity - parsed->used)
    {
        parsed->full = 1;
        return CLI_VERSIONS_POOL;
    }
    const unsigned int at = parsed->used;
    memor.cpy(&(MemoriaCfg){.dst = parsed->pool + at, .src = bytes, .bytes = (embed_word)args->size});
    parsed->pool[at + args->size] = '\0';
    parsed->used += (unsigned int)args->size + 1u;
    return at;
}

// what prevented the catalog from reading put with its span
EMBED_INLINE void read_error(const VersionCatalogReadCtx *args)
{
    CliVersionsParsed *const parsed = &args->versions->parsed;
    const unsigned int at = read_text_store(args);
    if ((parsed->errors == parsed->errors_capacity) || (at == CLI_VERSIONS_POOL))
    {
        parsed->full = 1;
        return;
    }
    parsed->error[parsed->errors] = (CliVersionsError){args->from, args->to, at, (unsigned int)args->size};
    parsed->errors += 1u;
}

// what prevented the catalog from reading, a text, put with its span
EMBED_INLINE void read_error_text(const VersionCatalogReadCtx *args)
{
    EMBED_CALL(read_error, VersionCatalogReadCtx, .versions = args->versions, .from = args->from, .to = args->to,
               .bytes = args->message, .size = cellul.len(&(CatenaFinitaCfg){.src = args->message, .cap = POOL_BYTES}));
}

// the byte of the first of `stops` from the reader's place, the text's end where there is none
EMBED_INLINE unsigned long long read_find(const VersionCatalogReadCtx *args)
{
    for (unsigned long long at = args->read_read->at; at < args->read_read->size; at += 1u)
    {
        if (cellul.chr(&(CatenaFinitaCfg){.src = args->stops, .cap = POOL_BYTES, .byte = args->read_read->text[at]}) !=
            EMBED_NULL)
        {
            return at;
        }
    }
    return args->read_read->size;
}

// spaces passed, and blank lines and comments with them
EMBED_INLINE void read_blank(const VersionCatalogReadCtx *args)
{
    for (;;)
    {
        unsigned long long length = 0ULL;
        const unsigned int character = EMBED_CALL(read_peek, VersionCatalogReadCtx, .versions = args->versions,
                                                  .read_read = args->read, .length = &length);
        if (character == '#')
        {
            const unsigned long long end = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                                      .read_read = args->read, .stops = "\n");
            args->read->at = (end < args->read->size) ? end + 1u : end;
        }
        else if ((character != CLI_VERSIONS_END) && EMBED_CALL(text_table.white, TextCfg, .character = character))
        {
            args->read->at += length;
        }
        else
        {
            return;
        }
    }
}

// spaces and tabs on the line passed
EMBED_INLINE void read_spaces(const VersionCatalogReadCtx *args)
{
    args->read->at = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->read->text,
                                .at = args->read->at, .size = args->read->size, .set = " \t");
}

// the rest of the line passed
EMBED_INLINE void read_skip_line(const VersionCatalogReadCtx *args)
{
    const unsigned long long end = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                              .read_read = args->read, .stops = "\n");
    args->read->at = (end < args->read->size) ? end + 1u : end;
}

// what follows a value on its line, a comment or nothing, passed with the line
EMBED_INLINE void read_remainder_of_line(const VersionCatalogReadCtx *args)
{
    read_spaces(args);
    if (args->read->at < args->read->size)
    {
        const char here = args->read->text[args->read->at];
        if ((here != '\n') && (here != '\r') && (here != '#'))
        {
            EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions, .from = args->read->at,
                       .to = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                        .read_read = args->read, .stops = "\n"),
                       .message = command_line_message("version-catalog-read.one-entry-per-line"));
        }
    }
    read_skip_line(args);
}

// a string in `quote`s, with its text written into `out`, and the span inside its quotes into `from` and `to`. 1, or 0
// where it does not close on its line
EMBED_INLINE int read_string(const VersionCatalogReadCtx *args)
{
    unsigned long long *from = args->from_pointer;
    unsigned long long *to = args->to_pointer;
    const unsigned long long start = args->read->at;
    args->read->at += 1u;
    *from = args->read->at;
    for (;;)
    {
        unsigned long long length = 0ULL;
        const unsigned int character = EMBED_CALL(read_peek, VersionCatalogReadCtx, .versions = args->versions,
                                                  .read_read = args->read, .length = &length);
        if ((character == CLI_VERSIONS_END) || (character == '\n'))
        {
            break;
        }
        if (character == (unsigned char)args->quote)
        {
            *to = args->read->at;
            args->read->at += 1u;
            return 1;
        }
        if ((character == '\\') && (args->quote == '"'))
        {
            args->read->at += 1u;
            if (EMBED_CALL(read_peek, VersionCatalogReadCtx, .versions = args->versions, .read_read = args->read,
                           .length = &length) != CLI_VERSIONS_END)
            {
                mmgr_line_put_n(args->out, args->read->text + args->read->at, length);
                args->read->at += length;
            }
            continue;
        }
        mmgr_line_put_n(args->out, args->read->text + args->read->at, length);
        args->read->at += length;
    }
    EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions, .from = start, .to = args->read->at,
               .message = command_line_message("version-catalog-read.string-not-closed"));
    return 0;
}

// whether a character goes in a bare key
EMBED_INLINE int read_bare_character(const VersionCatalogReadCtx *args)
{
    unsigned int character = args->character;
    return (character != CLI_VERSIONS_END) && (EMBED_CALL(text_table.alphanumeric, TextCfg, .character = character) ||
                                               (character == '_') || (character == '-'));
}

// a key, bare or quoted, its parts joined by dots, into `out`: 1, or 0 where none is there
EMBED_INLINE int read_key(const VersionCatalogReadCtx *args)
{
    for (;;)
    {
        unsigned long long length = 0ULL;
        const unsigned int character = EMBED_CALL(read_peek, VersionCatalogReadCtx, .versions = args->versions,
                                                  .read_read = args->read, .length = &length);
        if ((character == '"') || (character == '\''))
        {
            unsigned long long from = 0ULL;
            unsigned long long to = 0ULL;
            if (!EMBED_CALL(read_string, VersionCatalogReadCtx, .versions = args->versions, .read = args->read,
                            .quote = (char)character, .out = args->out, .from_pointer = &from, .to_pointer = &to))
            {
                return 0;
            }
        }
        else if (EMBED_CALL(read_bare_character, VersionCatalogReadCtx, .versions = args->versions,
                            .character = character))
        {
            const unsigned long long start = args->read->at;
            while (EMBED_CALL(read_bare_character, VersionCatalogReadCtx, .versions = args->versions,
                              .character = EMBED_CALL(read_peek, VersionCatalogReadCtx, .versions = args->versions,
                                                      .read_read = args->read, .length = &length)))
            {
                args->read->at += length;
            }
            mmgr_line_put_n(args->out, args->read->text + start, args->read->at - start);
        }
        else
        {
            const unsigned long long line_end = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                                           .read_read = args->read, .stops = "\n");
            const unsigned long long end = (line_end > args->read->at + 1u) ? line_end : args->read->at + 1u;
            EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions, .from = args->read->at,
                       .to = (end < args->read->size) ? end : args->read->size,
                       .message = command_line_message("version-catalog-read.entry-name-expected"));
            return 0;
        }
        read_spaces(args);
        if ((args->read->at >= args->read->size) || (args->read->text[args->read->at] != '.'))
        {
            return 1;
        }
        args->read->at += 1u;
        read_spaces(args);
        mmgr_line_ch(args->out, '.');
    }
}

static unsigned int read_field(const VersionCatalogReadCtx *args);

// a field linked after the last of a table's or a section's fields
EMBED_INLINE void read_link(const VersionCatalogReadCtx *args)
{
    unsigned int *first = args->first;
    unsigned int *last = args->last;
    unsigned int *count = args->count;
    if (*first == CLI_VERSIONS_NONE)
    {
        *first = args->field_u32;
    }
    else
    {
        args->versions->parsed.field[*last].next = args->field_u32;
    }
    *last = args->field_u32;
    *count += 1u;
}

// a table of fields read into the field at `field`. 1, or 0 where the call could not read a field of it
static int read_table(const VersionCatalogReadCtx *args)
{
    args->read->at += 1u;
    args->field->shape = CLI_VERSIONS_TABLE;
    unsigned int last = CLI_VERSIONS_NONE;
    for (;;)
    {
        read_spaces(args);
        const char here = (args->read->at < args->read->size) ? args->read->text[args->read->at] : '\n';
        if (here == '}')
        {
            args->read->at += 1u;
            return 1;
        }
        if (here == ',')
        {
            args->read->at += 1u;
            continue;
        }
        if (here == '\n')
        {
            EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions,
                       .from = (args->read->at > 0u) ? args->read->at - 1u : 0u, .to = args->read->at,
                       .message = command_line_message("version-catalog-read.table-not-closed"));
            return 1;
        }
        const unsigned int child = read_field(args);
        if (child == CLI_VERSIONS_NONE)
        {
            return 0;
        }
        EMBED_CALL(read_link, VersionCatalogReadCtx, .versions = args->versions, .first = &args->field->first,
                   .last = &last, .count = &args->field->count, .field_u32 = child);
    }
}

// a list of strings read into the field at `field`. 1, or 0 where a string of it does not close
EMBED_INLINE int read_list(const VersionCatalogReadCtx *args)
{
    CliVersionsParsed *const parsed = &args->versions->parsed;
    const unsigned long long start = args->read->at;
    args->read->at += 1u;
    args->field->shape = CLI_VERSIONS_LIST;
    args->field->first = parsed->items;
    for (;;)
    {
        read_blank(args);
        if (args->read->at >= args->read->size)
        {
            EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions, .from = start,
                       .to = start + 1u, .message = command_line_message("version-catalog-read.array-not-closed"));
            return 1;
        }
        const char here = args->read->text[args->read->at];
        if (here == ']')
        {
            args->read->at += 1u;
            return 1;
        }
        if (here == ',')
        {
            args->read->at += 1u;
            continue;
        }
        if ((here == '"') || (here == '\''))
        {
            VerbaLinea text = {parsed->line, parsed->longest + 1u, 0ULL};
            unsigned long long from = 0ULL;
            unsigned long long to = 0ULL;
            if (!EMBED_CALL(read_string, VersionCatalogReadCtx, .versions = args->versions, .read = args->read,
                            .quote = here, .out = &text, .from_pointer = &from, .to_pointer = &to))
            {
                return 0;
            }
            const unsigned int at = EMBED_CALL(read_text_store, VersionCatalogReadCtx, .versions = args->versions,
                                               .bytes = parsed->line, .size = text.at);
            if ((parsed->items < parsed->items_capacity) && (at != CLI_VERSIONS_POOL) &&
                (parsed->items == args->field->first + args->field->count))
            {
                parsed->item[parsed->items] = (CliVersionsItem){at, (unsigned int)text.at, from, to};
                parsed->items += 1u;
                args->field->count += 1u;
            }
            continue;
        }
        const unsigned long long end = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                                  .read_read = args->read, .stops = ",]\n");
        EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions, .from = args->read->at,
                   .to = end, .message = command_line_message("version-catalog-read.bundle-not-strings"));
        args->read->at = end;
    }
}

// a value read into the field at `field`. 1, or 0 where the call could read none
static int read_value(const VersionCatalogReadCtx *args)
{
    if (args->read->at >= args->read->size)
    {
        return 0;
    }
    const char here = args->read->text[args->read->at];
    if ((here == '"') || (here == '\''))
    {
        VerbaLinea text = {args->versions->parsed.line, args->versions->parsed.longest + 1u, 0ULL};
        if (!EMBED_CALL(read_string, VersionCatalogReadCtx, .versions = args->versions, .read = args->read,
                        .quote = here, .out = &text, .from_pointer = &args->field->value_from,
                        .to_pointer = &args->field->value_to))
        {
            return 0;
        }
        args->field->shape = CLI_VERSIONS_TEXT;
        args->field->text_at = EMBED_CALL(read_text_store, VersionCatalogReadCtx, .versions = args->versions,
                                          .bytes = args->versions->parsed.line, .size = text.at);
        args->field->text_size = (unsigned int)text.at;
        return 1;
    }
    if (here == '{')
    {
        return read_table(args);
    }
    if (here == '[')
    {
        return read_list(args);
    }
    const unsigned long long start = args->read->at;
    const unsigned long long end = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                              .read_read = args->read, .stops = ",}]\n#");
    args->read->at = end;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = args->read->text + start, .size = end - start,
               .from_u64s = &from, .to_u64s = &to);
    args->field->shape = CLI_VERSIONS_BARE;
    args->field->text_at = EMBED_CALL(read_text_store, VersionCatalogReadCtx, .versions = args->versions,
                                      .bytes = args->read->text + start + from, .size = to - from);
    args->field->text_size = (unsigned int)(to - from);
    return 1;
}

// a key, `=`, and a value: the field's place, CLI_VERSIONS_NONE where the call could not read it
static unsigned int read_field(const VersionCatalogReadCtx *args)
{
    CliVersionsParsed *const parsed = &args->versions->parsed;
    const unsigned long long from = args->read->at;
    // the key in the line's cell, and a message naming it after
    VerbaLinea key = {parsed->line, parsed->longest + 1u, 0ULL};
    if (!EMBED_CALL(read_key, VersionCatalogReadCtx, .versions = args->versions, .read = args->read, .out = &key))
    {
        return CLI_VERSIONS_NONE;
    }
    const unsigned long long to = args->read->at;
    read_spaces(args);
    if ((args->read->at >= args->read->size) || (args->read->text[args->read->at] != '='))
    {
        const unsigned long long end = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                                  .read_read = args->read, .stops = "\n");
        VerbaLinea msg = {parsed->line + parsed->longest + 1u, parsed->longest + CLI_VERSIONS_MSG_MAX_LEN, 0ULL};
        command_line_message_put(&(MessageCfg){.id = "version-catalog-read.given-value",
                                               .out = &msg,
                                               .names = (const char *const[]){"line"},
                                               .values = (const char *const[]){parsed->line},
                                               .sizes = (const unsigned long long[]){(unsigned long long)(key.at)},
                                               .count = 1u});
        EMBED_CALL(read_error, VersionCatalogReadCtx, .versions = args->versions, .from = from,
                   .to = (end > to) ? end : to, .bytes = msg.out, .size = msg.at);
        return CLI_VERSIONS_NONE;
    }
    args->read->at += 1u;
    read_spaces(args);
    if (parsed->fields == parsed->fields_capacity)
    {
        parsed->full = 1;
        return CLI_VERSIONS_NONE;
    }
    const unsigned int at = parsed->fields;
    parsed->fields += 1u;
    CliVersionsField *const field = &parsed->field[at];
    memor.set(&(MemoriaCfg){.dst = field, .val = 0, .bytes = EMBED_SIZEOF(*field)});
    field->key_at = EMBED_CALL(read_text_store, VersionCatalogReadCtx, .versions = args->versions,
                               .bytes = parsed->line, .size = key.at);
    field->key_size = (unsigned int)key.at;
    field->from = from;
    field->to = to;
    field->first = CLI_VERSIONS_NONE;
    field->next = CLI_VERSIONS_NONE;
    return EMBED_CALL(read_value, VersionCatalogReadCtx, .versions = args->versions, .read = args->read, .field = field)
               ? at
               : CLI_VERSIONS_NONE;
}

// a section's name read from `[`
EMBED_INLINE void read_section(const VersionCatalogReadCtx *args)
{
    CliVersionsParsed *const parsed = &args->versions->parsed;
    const unsigned long long from = args->read->at + 1u;
    const unsigned long long end = EMBED_CALL(read_find, VersionCatalogReadCtx, .versions = args->versions,
                                              .read_read = args->read, .stops = "\n]");
    if ((end < args->read->size) && (args->read->text[end] == ']'))
    {
        unsigned long long name_from = 0ULL;
        unsigned long long name_to = 0ULL;
        EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = args->read->text + from, .size = end - from,
                   .from_u64s = &name_from, .to_u64s = &name_to);
        if (parsed->sections < parsed->sections_capacity)
        {
            const unsigned int name =
                EMBED_CALL(read_text_store, VersionCatalogReadCtx, .versions = args->versions,
                           .bytes = args->read->text + from + name_from, .size = name_to - name_from);
            parsed->section[parsed->sections] = (CliVersionsSection){
                name, (unsigned int)(name_to - name_from), from, end, CLI_VERSIONS_NONE, CLI_VERSIONS_NONE, 0u};
            parsed->sections += 1u;
        }
        else
        {
            parsed->full = 1;
        }
        args->read->at = end + 1u;
        return;
    }
    EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions, .from = args->read->at, .to = end,
               .message = command_line_message("version-catalog-read.table-header-not-closed"));
    args->read->at = end;
}

void cli_versions_free(CliVersionsRead *versions)
{
    g_platform_guard->buf_release(versions->libraries.text, g_versions_owner);
    g_platform_guard->buf_release(versions->libraries.at, g_versions_owner);
    versions->libraries.at = EMBED_NULL;
    versions->libraries.size = EMBED_NULL;
    versions->libraries.text = EMBED_NULL;
    versions->libraries.count = 0u;
    versions->libraries.max = 0u;
    versions->libraries.used = 0u;
    versions->libraries.capacity = 0u;
    g_platform_guard->buf_release(versions->known.text, g_versions_owner);
    g_platform_guard->buf_release(versions->known.at, g_versions_owner);
    versions->known.at = EMBED_NULL;
    versions->known.size = EMBED_NULL;
    versions->known.text = EMBED_NULL;
    versions->known.count = 0u;
    versions->known.max = 0u;
    versions->known.used = 0u;
    versions->known.capacity = 0u;
    CliVersionsParsed *const parsed = &versions->parsed;
    g_platform_guard->buf_release(parsed->line, g_versions_owner);
    g_platform_guard->buf_release(parsed->pool, g_versions_owner);
    g_platform_guard->buf_release(parsed->error, g_versions_owner);
    g_platform_guard->buf_release(parsed->item, g_versions_owner);
    g_platform_guard->buf_release(parsed->field, g_versions_owner);
    g_platform_guard->buf_release(parsed->section, g_versions_owner);
    parsed->line = EMBED_NULL;
    parsed->pool = EMBED_NULL;
    parsed->error = EMBED_NULL;
    parsed->item = EMBED_NULL;
    parsed->field = EMBED_NULL;
    parsed->section = EMBED_NULL;
    parsed->sections = 0u;
    parsed->sections_capacity = 0u;
    parsed->fields = 0u;
    parsed->fields_capacity = 0u;
    parsed->items = 0u;
    parsed->items_capacity = 0u;
    parsed->errors = 0u;
    parsed->errors_capacity = 0u;
    parsed->used = 0u;
    parsed->pool_capacity = 0u;
    parsed->longest = 0ULL;
}

int cli_versions_parse(const CliVersionCatalogTextCtx *args)
{
    CliVersionsParsed *const parsed = &args->versions->parsed;
    parsed->sections = 0u;
    parsed->fields = 0u;
    parsed->items = 0u;
    parsed->errors = 0u;
    parsed->used = 0u;
    parsed->full = 0;
    if (!cli_version_catalog_text_internal.versions_alloc(args))
    {
        parsed->full = 1;
        return 0;
    }
    CliVersionsReader read = {args->text, args->size, 0ULL};
    for (;;)
    {
        EMBED_CALL(read_blank, VersionCatalogReadCtx, .versions = args->versions, .read = &read);
        if (read.at >= args->size)
        {
            return 1;
        }
        if (args->text[read.at] == '[')
        {
            EMBED_CALL(read_section, VersionCatalogReadCtx, .versions = args->versions, .read = &read);
            EMBED_CALL(read_remainder_of_line, VersionCatalogReadCtx, .versions = args->versions, .read = &read);
            continue;
        }
        const unsigned long long start = read.at;
        const unsigned int field =
            EMBED_CALL(read_field, VersionCatalogReadCtx, .versions = args->versions, .read = &read);
        if (field == CLI_VERSIONS_NONE)
        {
            EMBED_CALL(read_skip_line, VersionCatalogReadCtx, .versions = args->versions, .read = &read);
            continue;
        }
        if (parsed->sections == 0u)
        {
            EMBED_CALL(read_error_text, VersionCatalogReadCtx, .versions = args->versions, .from = start, .to = read.at,
                       .message = command_line_message("version-catalog-read.entry-outside-table"));
        }
        else
        {
            CliVersionsSection *const section = &parsed->section[parsed->sections - 1u];
            EMBED_CALL(read_link, VersionCatalogReadCtx, .versions = args->versions, .first = &section->first,
                       .last = &section->last, .count = &section->count, .field_u32 = field);
        }
        EMBED_CALL(read_remainder_of_line, VersionCatalogReadCtx, .versions = args->versions, .read = &read);
    }
}
