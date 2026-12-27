// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// library_bundle.c: the program that builds into a program what the code of includes reads. It writes one C file. That
// is first the list of the toolchains, the bytes of toolchains.json as bundled_toolchains_json. Then come the menus and
// the words of the program, the bytes of its commands.json as bundled_commands_json. Then come the notes of the
// release, the bytes of release_notes.md as bundled_release_notes. Then comes a table for each `--files`: the bytes of
// each file of its folder with its end (bundled_file.h).
//
// Last come the message catalogs, one for each locale's file in the first messages' folder, with the table
// bundled_messages of their tags. A later messages' folder, as the folder of a program of its own, joins its members to
// the catalog of each locale.
//
// Run it as `library_bundle <toolchains.json> <commands.json> <release_notes.md> [--files <name> <end> <folder>]...
// <messages>... <out.c>`. The name of a table is a word of C, as `rulesets`, and its end has the dot, as `.rrs`
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/sort/sort.h"
#include "../../base/system_calls/command_line_base.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "bundle.h"

typedef struct
{
    const char *folder;
    const char *end;
    const char *id;
    const char *name;
    const char *written;
    char *const *folders;
    unsigned int folders_count;
    unsigned long long *size_out;
} LibraryBundleCtx;

// The message catalogs found: the tag of each, the name of its file without .json, and how many. The bound is the
// locales that the program reads at max
#define BUNDLE_LOCALES 32u
typedef struct
{
    char tag[BUNDLE_LOCALES][MESSAGES_TAG];
    unsigned int count;
    int refused;
} BundleLocales;

// Each file of the messages' folder that ends in .json taken as a locale's catalog. A tag past its bound, or a locale
// past the table's, stops the build
static void bundle_locale_each(const EachNameIsFolderCfg *args)
{
    BundleLocales *const locales = args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    if (args->is_folder || (length <= 5ULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - 5ULL, .other = ".json", .cap = 6ULL}))
    {
        return;
    }
    if (((length - 5ULL) >= MESSAGES_TAG) || (locales->count >= BUNDLE_LOCALES))
    {
        locales->refused = 1;
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = locales->tag[locales->count], .src = args->name, .bytes = length - 5ULL});
    locales->tag[locales->count][length - 5ULL] = '\0';
    locales->count += 1u;
}

static int bundle_locale_order(const void *one, const void *other)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = (const char *)one,
                      .other_pointer = (const char *)other);
}

// The files of a table found: the name of each without its end, and how many. The bounds are the files that one table
// holds at max, and the bytes of a name
#define BUNDLE_FILES 64u
#define BUNDLE_FILE_NAME 64u
typedef struct
{
    char name[BUNDLE_FILES][BUNDLE_FILE_NAME];
    unsigned int count;
    int refused;
    const char *end;
} BundleFiles;

// Each file of the folder that ends in the end of the table taken. A name past its bound, or a file past the table,
// stops the build
static void bundle_file_each(const EachNameIsFolderCfg *args)
{
    BundleFiles *const files = args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    const unsigned long long end = cellul.len(&(CatenaFinitaCfg){.src = files->end, .cap = BUNDLE_FILE_NAME});
    if (args->is_folder || (length <= end) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - end, .other = files->end, .cap = end + 1ULL}))
    {
        return;
    }
    if (((length - end) >= BUNDLE_FILE_NAME) || (files->count >= BUNDLE_FILES))
    {
        files->refused = 1;
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = files->name[files->count], .src = args->name, .bytes = length - end});
    files->name[files->count][length - end] = '\0';
    files->count += 1u;
}

// Each file of the folder `folder` that ends in `end` bundled on the end of the file at `written`, as the array
// bundled_`name`_ and its place. Then the table `name` of them, in the order of their names, with its two calls. 1, or
// 0 where a file does not read or does not fit, or the folder holds none
EMBED_INLINE int bundle_files(const LibraryBundleCtx *args)
{
    static BundleFiles s_files;
    memor.set(&(MemoriaCfg){.dst = &s_files, .val = 0, .bytes = EMBED_SIZEOF(s_files)});
    s_files.end = args->end;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = bundle_file_each, .context_bytess = &s_files);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_files.name, .count = s_files.count, .size = BUNDLE_FILE_NAME,
               .order = bundle_locale_order);
    if (s_files.refused || (s_files.count == 0u))
    {
        return 0;
    }
    char table[(BUNDLE_FILES + 4u) * (BUNDLE_FILE_NAME + BUNDLE_ARRAY_MORE)];
    VerbaLinea out = mmgr_line_over(table, EMBED_SIZEOF(table));
    mmgr_line_put(&out, "\nstatic const BundledFile s_");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, "[] = {\n");
    for (unsigned int at = 0u; at < s_files.count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&path_line, args->folder);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, s_files.name[at]);
        mmgr_line_put(&path_line, args->end);
        char name[NAME_MAX_LEN];
        VerbaLinea name_line = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&name_line, "bundled_");
        mmgr_line_put(&name_line, args->name);
        mmgr_line_ch(&name_line, '_');
        mmgr_line_decimal(&name_line, at, 1u);
        unsigned long long size = 0ULL;
        const unsigned char *const bytes =
            ((mmgr_line_finish(&path_line) != 0ULL) && (mmgr_line_finish(&name_line) != 0ULL))
                ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path, .size_pointer = &size,
                             .owner = g_bundle_owner)
                : EMBED_NULL;
        const int bundled = (bytes != EMBED_NULL) && EMBED_CALL(bundle_bytes, BundleCfg, .bytes = bytes, .size = size,
                                                                .name = name, .written = args->written);
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_bundle_owner);
        if (!bundled)
        {
            return 0;
        }
        mmgr_line_put(&out, "    {\"");
        mmgr_line_put(&out, s_files.name[at]);
        mmgr_line_put(&out, "\", s_");
        mmgr_line_put(&out, name);
        mmgr_line_put(&out, ", ");
        mmgr_line_decimal(&out, size, 1u);
        mmgr_line_put(&out, "ull},\n");
    }
    mmgr_line_put(&out, "};\n\nconst BundledFile *bundled_");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, "(void)\n{\n    return s_");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, ";\n}\n\nunsigned int bundled_");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, "_count(void)\n{\n    return ");
    mmgr_line_decimal(&out, s_files.count, 1u);
    mmgr_line_put(&out, "u;\n}\n\n");
    return EMBED_CALL(bundle_appended, BundleCfg, .out = &out, .written = args->written, .fresh = 0);
}

// the message folders that one bundle joins at max: the folder of the library, and the folder of a program of its own
#define BUNDLE_FOLDERS 4u

// The members of the object "messages" of the catalog `bytes`, `size` bytes, between the braces of the object. Their
// first byte goes into `from_out` and their count into `length_out`. Each catalog of orior ends with that object. 1, or
// 0 where the catalog holds no such object
static int bundle_members_found(const unsigned char *bytes, unsigned long long size, unsigned long long *from_out,
                                unsigned long long *length_out)
{
    // Explicit cast reads the bytes of the catalog as its text
    const char *const text = (const char *)bytes;
    const char *const named = cellul.find(&(CatenaFinitaCfg){
        .src = text, .cap = size, .other = "\"messages\"", .other_len = EMBED_SIZEOF("\"messages\"") - 1u});
    // the name is inside the text, at or after its start
    const char *const open = (named != EMBED_NULL)
                                 ? cellul.chr(&(CatenaFinitaCfg){
                                       .src = named, .cap = size - (unsigned long long)(named - text), .byte = '{'})
                                 : EMBED_NULL;
    const char *const outer = cellul.chr_last(&(CatenaFinitaCfg){.src = text, .cap = size, .byte = '}'});
    // the brace of the object is before the brace that ends the catalog, as tested
    const char *const close =
        ((open != EMBED_NULL) && (outer != EMBED_NULL) && (outer > open))
            ? cellul.chr_last(&(CatenaFinitaCfg){.src = open, .cap = (unsigned long long)(outer - open), .byte = '}'})
            : EMBED_NULL;
    if ((close == EMBED_NULL) || (close <= open))
    {
        return 0;
    }
    // both braces are inside the text, the close after the open, as tested
    *from_out = (unsigned long long)(open - text) + 1ULL;
    *length_out = (unsigned long long)(close - open) - 1ULL;
    return 1;
}

// The catalog of the locale `id` in each of the `folders_count` folders `folders`, bundled as the array `name` on the
// end of the file at `written`. Its size goes into `size_out`. The first folder holds the catalog, and a later folder
// that holds none adds nothing. One catalog goes as its file is. More go as one catalog that holds the members of each,
// in the order of the folders. 1, or 0 where a catalog does not read or has no object "messages"
EMBED_INLINE int bundle_catalog_joined(const LibraryBundleCtx *args)
{
    const unsigned char *bytes[BUNDLE_FOLDERS] = {EMBED_NULL};
    unsigned long long sizes[BUNDLE_FOLDERS] = {0ULL};
    unsigned long long froms[BUNDLE_FOLDERS] = {0ULL};
    unsigned long long lengths[BUNDLE_FOLDERS] = {0ULL};
    unsigned long long total = 64ULL;
    int read = 1;
    for (unsigned int folder = 0u; folder < args->folders_count; folder += 1u)
    {
        char path[PATH_MAX_LEN];
        VerbaLinea path_line = {path, EMBED_SIZEOF(path), 0ULL};
        mmgr_line_put(&path_line, args->folders[folder]);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, args->id);
        mmgr_line_put(&path_line, ".json");
        bytes[folder] = (mmgr_line_finish(&path_line) != 0ULL)
                            ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                         .size_pointer = &sizes[folder], .owner = g_bundle_owner)
                            : EMBED_NULL;
        read = read && ((folder != 0u) || (bytes[0] != EMBED_NULL)) &&
               ((bytes[folder] == EMBED_NULL) ||
                bundle_members_found(bytes[folder], sizes[folder], &froms[folder], &lengths[folder]));
        total += lengths[folder] + 1ULL;
    }
    int bundled = 0;
    if (read && (args->folders_count == 1u))
    {
        *args->size_out = sizes[0];
        bundled = EMBED_CALL(bundle_bytes, BundleCfg, .bytes = bytes[0], .size = sizes[0], .name = args->name,
                             .written = args->written);
    }
    else if (read)
    {
        char *const joined = g_platform_guard->temporary_buf_alloc(total, g_bundle_owner);
        VerbaLinea out = {joined, (joined != EMBED_NULL) ? total : 0ULL, 0ULL};
        mmgr_line_put(&out, "{\"messages\": {");
        int members = 0;
        for (unsigned int folder = 0u; folder < args->folders_count; folder += 1u)
        {
            // Explicit cast reads the bytes of the catalog as its text
            const char *const inside = (const char *)bytes[folder] + froms[folder];
            // a catalog with no member holds no quote between its braces, and adds nothing
            if ((bytes[folder] != EMBED_NULL) &&
                (cellul.chr(&(CatenaFinitaCfg){.src = inside, .cap = lengths[folder], .byte = '"'}) != EMBED_NULL))
            {
                mmgr_line_put(&out, members ? "," : "");
                (void)mmgr_line_put_n(&out, inside, (embed_word)lengths[folder]);
                members = 1;
            }
        }
        mmgr_line_put(&out, "}}");
        *args->size_out = out.at;
        // Explicit cast reads the joined text as the bytes of the array
        bundled = mmgr_line_ok(&out) && (joined != EMBED_NULL) &&
                  EMBED_CALL(bundle_bytes, BundleCfg, .bytes = (const unsigned char *)joined, .size = out.at,
                             .name = args->name, .written = args->written);
        g_platform_guard->buf_release(joined, g_bundle_owner);
    }
    for (unsigned int folder = 0u; folder < args->folders_count; folder += 1u)
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes[folder], g_bundle_owner);
    }
    return bundled;
}

// The catalog of each locale of the first folder of `folders` bundled on the end of the file at `written`, as the
// array messages_text_ and its place. The catalog of a locale joins its catalogs in each folder. Then the table
// bundled_messages of each one's tag, in the order of the tags, and its count. 1, or 0 where a catalog does not read, a
// tag does not fit, or the first folder holds no en.json
EMBED_INLINE int bundle_messages(const LibraryBundleCtx *args)
{
    static BundleLocales s_locales;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folders[0],
               .each = bundle_locale_each, .context_bytess = &s_locales);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = s_locales.tag, .count = s_locales.count, .size = MESSAGES_TAG,
               .order = bundle_locale_order);
    int english = 0;
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        english = english || cellul.eq(&(CatenaFinitaCfg){.src = s_locales.tag[at], .other = "en", .cap = 3ULL});
    }
    if (s_locales.refused || !english)
    {
        return 0;
    }
    char name[NAME_MAX_LEN];
    unsigned long long sizes[BUNDLE_LOCALES] = {0ULL};
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&name_line, "messages_text_");
        mmgr_line_decimal(&name_line, at, 1u);
        if ((mmgr_line_finish(&name_line) == 0ULL) ||
            !EMBED_CALL(bundle_catalog_joined, LibraryBundleCtx, .folders = args->folders,
                        .folders_count = args->folders_count, .id = s_locales.tag[at], .name = name,
                        .written = args->written, .size_out = &sizes[at]) ||
            !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->written, .bytes = "\n",
                        .size = 1ULL, .fresh = 0))
        {
            return 0;
        }
    }
    char table[(BUNDLE_LOCALES + 4u) * (MESSAGES_TAG + BUNDLE_ARRAY_MORE)];
    VerbaLinea out = {table, EMBED_SIZEOF(table), 0ULL};
    mmgr_line_put(&out, "static const MessagesBundled s_messages[] = {\n");
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        // the size as a number, since an initializer of the table takes no other object
        const unsigned long long size = sizes[at];
        mmgr_line_put(&out, "    {\"");
        mmgr_line_put(&out, s_locales.tag[at]);
        mmgr_line_put(&out, "\", s_messages_text_");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_put(&out, ", ");
        mmgr_line_decimal(&out, size, 1u);
        mmgr_line_put(&out, "ull},\n");
    }
    mmgr_line_put(&out, "};\n\nconst MessagesBundled *bundled_messages(void)\n{\n    return s_messages;\n}\n\n"
                        "unsigned int bundled_messages_count(void)\n{\n    return ");
    mmgr_line_decimal(&out, s_locales.count, 1u);
    mmgr_line_put(&out, "u;\n}\n");
    return EMBED_CALL(bundle_appended, BundleCfg, .out = &out, .written = args->written, .fresh = 0);
}

int program_main(int count, char **words)
{
    static const char s_head[] =
        "// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR "
        "LicenseRef-Educational\n"
        "// what the code of includes reads from the program that holds it: the toolchains, the commands, the notes of "
        "the\n// release, the tables of files and the messages. program/bundle/library_bundle.c writes it as the "
        "program is "
        "built\n"
        "#include \"../../../includes/develop/toolchains/toolchains.h\"\n"
        "#include \"../../../includes/program/command_line/commands.h\"\n"
        "#include \"../../../includes/program/bundle/bundled_file.h\"\n"
        "#include \"../../../includes/text/messages/messages.h\"\n\n";
    (void)pool_made(POOL_BYTES);
    // the tables of files come after the notes, each with its word and three more
    unsigned int messages = 4u;
    // Explicit casts read the count of the words, which is not below 0
    while (((messages + 3u) < (unsigned int)count) &&
           cellul.eq(&(CatenaFinitaCfg){.src = words[messages], .other = "--files", .cap = 8ULL}))
    {
        messages += 4u;
    }
    // the words of the folders of the messages, one or more, are between the tables and the output
    if (((unsigned int)count < (messages + 2u)) || ((unsigned int)count > (messages + 1u + BUNDLE_FOLDERS)))
    {
        return 2;
    }
    const unsigned int folders_count = (unsigned int)count - messages - 1u;
    const char *const written = words[count - 1];
    int done =
        EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = written, .bytes = s_head,
                   .size = EMBED_SIZEOF(s_head) - 1ULL, .fresh = 1) &&
        EMBED_CALL(bundle_file, BundleCfg, .path_read = words[1], .name = "bundled_toolchains_json",
                   .written = written) &&
        EMBED_CALL(bundle_file, BundleCfg, .path_read = words[2], .name = "bundled_commands_json",
                   .written = written) &&
        EMBED_CALL(bundle_file, BundleCfg, .path_read = words[3], .name = "bundled_release_notes", .written = written);
    for (unsigned int at = 4u; done && (at < messages); at += 4u)
    {
        done = EMBED_CALL(bundle_files, LibraryBundleCtx, .name = words[at + 1u], .end = words[at + 2u],
                          .folder = words[at + 3u], .written = written);
    }
    done = done && EMBED_CALL(bundle_messages, LibraryBundleCtx, .folders = words + messages,
                              .folders_count = folders_count, .written = written);
    return done ? 0 : 1;
}
