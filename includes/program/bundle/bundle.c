// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bundle.c: the arrays of bundle.h. A text goes in a cell of the temporary tier, at the bytes that it encodes. The
// array of a large file goes through a line of fixed bytes, which puts its text on the file each time it fills.
#include "bundle.h"

#include "../../base/system_calls/command_line_base.h"
#include "../../text/messages/messages.h"

// the messages of a bundler itself, which runs before the file with the messages exists: none
static const MessagesBundled s_messages[1] = {{"", EMBED_NULL, 0ULL}};

const MessagesBundled *bundled_messages(void)
{
    return s_messages;
}

unsigned int bundled_messages_count(void)
{
    return 0u;
}

// the bytes of each byte's text in an array, and of each line's lead over a plain byte's
#define BUNDLE_BYTE_TEXT 6ULL

#define BUNDLE_LINE_LEAD 4ULL

#define BUNDLE_LINE_BYTES 24ULL

// the bytes of the line that an array goes through on its way to the file
#define BUNDLE_STAGE 65536u

// the bytes of the C text that writes `size` bytes as the array `name`
EMBED_INLINE unsigned long long bundle_array_text_bytes(const BundleCfg *args)
{
    const unsigned long long lines = (args->size / BUNDLE_LINE_BYTES) + 1ULL;
    return (args->size * BUNDLE_BYTE_TEXT) + (lines * BUNDLE_LINE_LEAD) +
           (6ULL * cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN})) + (2ULL * BUNDLE_ARRAY_MORE);
}

// the text of `out` put on the end of the file at `written`, or as its start where `fresh`. The call gives 1, or 0
// where the text overran its cell or the file refused it
int bundle_appended(const BundleCfg *args)
{
    return mmgr_line_ok(args->out) && EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->written,
                                                 .bytes = args->out->out, .size = args->out->at, .fresh = args->fresh);
}

// `size` bytes written as the array `prefix` and `at`, ended by a 0 its size leaves out
EMBED_INLINE void bundle_bytes_written(const BundleCfg *args)
{
    mmgr_line_put(args->out, "static const unsigned char ");
    mmgr_line_put(args->out, args->prefix);
    mmgr_line_decimal(args->out, args->at, 1u);
    mmgr_line_put(args->out, "[] = {");
    for (unsigned long long byte = 0ULL; byte < args->size; byte += 1ULL)
    {
        mmgr_line_put(args->out, ((byte % BUNDLE_LINE_BYTES) == 0ULL) ? "\n    0x" : " 0x");
        mmgr_line_hex(args->out, args->bytes[byte], 2u);
        mmgr_line_ch(args->out, ',');
    }
    mmgr_line_put(args->out, "\n    0x00};\n\n");
}

// the flush of an array's line: the `size` bytes of `bytes` put on the end of the file at `context`. 1, or 0 where the
// file refuses them
static int bundle_array_flushed(void *context, const char *bytes, embed_word size)
{
    return EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = (const char *)context, .bytes = bytes,
                      .size = size, .fresh = 0);
}

// the `size` bytes written as the array `prefix` and `at`, through a line of BUNDLE_STAGE bytes. The line puts its
// text on the end of the file at `written` each time it fills. The last flush puts the rest: 1, or 0 where the file
// refuses
int bundle_array_appended(const BundleCfg *args)
{
    char stage[BUNDLE_STAGE];
    // the line keeps the path as its context and only reads it, as the flush does
    VerbaLinea out = {.out = stage,
                      .capacity = EMBED_SIZEOF(stage),
                      .at = 0u,
                      .flush = bundle_array_flushed,
                      .context = (void *)(embed_word)args->written};
    EMBED_CALL(bundle_bytes_written, BundleCfg, .out = &out, .prefix = args->prefix, .at = args->at,
               .bytes = args->bytes, .size = args->size);
    return mmgr_line_flush(&out) ? 1 : 0;
}

// The `size` bytes at `bytes` written as the static array s_`name`, ended by a 0 that its size leaves out. Where
// `given`, the call `name` gives the array, and `name`_size gives its size. All go on the end of the file at
// `written`: 1, or 0 where the text has no cell or the file refused it
int bundle_bytes(const BundleCfg *args)
{
    const unsigned long long text_bytes =
        EMBED_CALL(bundle_array_text_bytes, BundleCfg, .size = args->size, .name = args->name);
    char *const text = g_platform_guard->temporary_buf_alloc(text_bytes, g_bundle_owner);
    if (text == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea out = {text, text_bytes, 0ULL};
    mmgr_line_put(&out, "static const unsigned char s_");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, "[] = {");
    for (unsigned long long byte = 0ULL; byte < args->size; byte += 1ULL)
    {
        mmgr_line_put(&out, ((byte % BUNDLE_LINE_BYTES) == 0ULL) ? "\n    0x" : " 0x");
        mmgr_line_hex(&out, args->bytes[byte], 2u);
        mmgr_line_ch(&out, ',');
    }
    mmgr_line_put(&out, "\n    0x00};\n");
    if (args->given)
    {
        mmgr_line_put(&out, "\nconst unsigned char *");
        mmgr_line_put(&out, args->name);
        mmgr_line_put(&out, "(void)\n{\n    return s_");
        mmgr_line_put(&out, args->name);
        mmgr_line_put(&out, ";\n}\n\nunsigned long long ");
        mmgr_line_put(&out, args->name);
        mmgr_line_put(&out, "_size(void)\n{\n    return ");
        mmgr_line_decimal(&out, args->size, 1u);
        mmgr_line_put(&out, "ull;\n}\n");
    }
    const int appended = EMBED_CALL(bundle_appended, BundleCfg, .out = &out, .written = args->written, .fresh = 0);
    g_platform_guard->buf_release(text, g_bundle_owner);
    return appended;
}

// The bytes of the file at `path_read` written as the array `name`, as bundle_bytes writes them. 1, or 0 where the
// code cannot read the file or the text refused
int bundle_file(const BundleCfg *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path_read,
                                                  .size_pointer = &size, .owner = g_bundle_owner);
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    const int appended = EMBED_CALL(bundle_bytes, BundleCfg, .bytes = bytes, .size = size, .name = args->name,
                                    .written = args->written, .given = 1) &&
                         EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->written, .bytes = "\n",
                                    .size = 1ULL, .fresh = 0);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_bundle_owner);
    return appended;
}
