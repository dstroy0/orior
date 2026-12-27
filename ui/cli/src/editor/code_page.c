// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// code_page.c: a code page read from the system's own file, once for the run, and bytes decoded through it. A Windows
// page file gives a table for the first byte and a table for each lead byte. A charmap gives one line for each code,
// and the call sorts the codes once and makes the blocks from them
#include "code_page.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "archive_internal.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// A page that the run keeps: the word that named it, and its blocks. The blocks are in a cell of the persistent tier,
// as each listing of the zip reads them until the run ends
typedef struct
{
    char word[CLI_CODE_PAGE_WORD_MAX];
    const unsigned int *blocks;
} CliCodePageKept;

static CliCodePageKept s_pages[CLI_CODE_PAGES_MAX];

static unsigned int s_page_count;

// A code of a charmap: its bytes, how many, and the character that they give
typedef struct
{
    unsigned char bytes[CLI_CODE_PAGE_CODE_MAX];
    unsigned int length;
    unsigned int character;
} CliCodePageCode;

// A word that names a page in other ways. Each has its Windows page number, 0 where Windows has none, and the name of
// the C library's charmap
typedef struct
{
    const char *word;
    unsigned int windows;
    const char *charmap;
} CliCodePageName;

static const CliCodePageName s_names[] = {{"shift_jis", 932u, "SHIFT_JIS"}, {"sjis", 932u, "SHIFT_JIS"},
                                          {"cp932", 932u, "WINDOWS-31J"},   {"windows-31j", 932u, "WINDOWS-31J"},
                                          {"euc-jp", 20932u, "EUC-JP"},     {"gbk", 936u, "GBK"},
                                          {"cp936", 936u, "GBK"},           {"gb2312", 936u, "GB2312"},
                                          {"gb18030", 54936u, "GB18030"},   {"big5", 950u, "BIG5"},
                                          {"cp950", 950u, "BIG5"},          {"euc-kr", 949u, "EUC-KR"},
                                          {"cp949", 949u, "CP949"},         {"uhc", 949u, "CP949"},
                                          {"koi8-r", 20866u, "KOI8-R"},     {"koi8-u", 21866u, "KOI8-U"},
                                          {"latin1", 28591u, "ISO-8859-1"}, {"dos", 437u, "IBM437"}};

typedef struct
{
    const char *word;
    const unsigned char *bytes;
    unsigned long long size;
    const char *path;
    unsigned int at;
    unsigned int count;
    unsigned int *windows;
    char *charmap;
    char *path_out;
    const char *folder;
    const char *file;
    const CliCodePageCode *codes;
    VerbaLinea *err_msg;
} CodePageCtx;

// the 16-bit word at `at` of the page file's words, low byte first
EMBED_INLINE unsigned int code_page_word(const CodePageCtx *args)
{
    const unsigned long long place = 2ULL * args->at;
    return (unsigned int)args->bytes[place] | ((unsigned int)args->bytes[place + 1ULL] << 8u);
}

// the number that the digits of `word` give, 0 where `word` is empty or holds another byte
EMBED_INLINE unsigned int code_page_number(const CodePageCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->word, .cap = CLI_CODE_PAGE_WORD_MAX});
    const unsigned long long digits =
        cellul.span(&(CatenaFinitaCfg){.src = args->word, .cap = length, .other = "0123456789"});
    if ((length == 0ULL) || (digits != length) || (length > 6ULL))
    {
        return 0u;
    }
    unsigned int number = 0u;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        // the digit's value is below 10
        number = (number * 10u) + (unsigned int)(args->word[at] - '0');
    }
    return number;
}

// The Windows page number and the charmap's name of `word`. A word of the names table gives its row. A word that is
// `cp`, `windows-` or `ibm` before digits, or digits alone, gives that number and the charmap CP or IBM with it.
// `iso-8859-` before digits gives the Windows page 28590 and more. Any other word is a charmap's own name
EMBED_INLINE void code_page_named(const CodePageCtx *args)
{
    *args->windows = 0u;
    VerbaLinea charmap = {args->charmap, CLI_CODE_PAGE_WORD_MAX, 0ULL};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_names) / EMBED_SIZEOF(s_names[0])); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->word, .other = s_names[at].word, .cap = 32ULL, .ci = 1}))
        {
            *args->windows = s_names[at].windows;
            mmgr_line_put(&charmap, s_names[at].charmap);
            (void)mmgr_line_finish(&charmap);
            return;
        }
    }
    static const char *const s_starts[] = {"windows-", "cp", "ibm", "iso-8859-"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_starts) / EMBED_SIZEOF(s_starts[0])); at += 1u)
    {
        const unsigned long long start = cellul.len(&(CatenaFinitaCfg){.src = s_starts[at], .cap = 16ULL});
        if (cellul.starts(&(CatenaFinitaCfg){.src = args->word, .other = s_starts[at], .cap = 32ULL, .ci = 1}))
        {
            const unsigned int number = EMBED_CALL(code_page_number, CodePageCtx, .word = args->word + start);
            if (number != 0u)
            {
                const int iso = at == 3u;
                *args->windows = iso ? (28590u + number) : number;
                mmgr_line_put(&charmap, iso ? "ISO-8859-" : ((at == 2u) ? "IBM" : "CP"));
                mmgr_line_put(&charmap, args->word + start);
                (void)mmgr_line_finish(&charmap);
                return;
            }
        }
    }
    const unsigned int number = EMBED_CALL(code_page_number, CodePageCtx, .word = args->word);
    *args->windows = number;
    mmgr_line_put(&charmap, (number != 0u) ? "CP" : "");
    mmgr_line_put(&charmap, args->word);
    (void)mmgr_line_finish(&charmap);
    for (unsigned long long at = 0ULL; args->charmap[at] != '\0'; at += 1ULL)
    {
        // the letter folded to its capital, as the charmaps' names are
        args->charmap[at] = (char)ascii.upper(&(AsciiCfg){.byte = (embed_u8)args->charmap[at]});
    }
}

// `file` in `folder` into `path_out`, sized PATH_MAX_LEN: 1 where it is a file there
EMBED_INLINE int code_page_found(const CodePageCtx *args)
{
    VerbaLinea line = {args->path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->file);
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->path_out);
}

// the page's blocks in a cell of the persistent tier, `count` blocks, each entry nothing: the blocks, or EMBED_NULL
// with why given
EMBED_INLINE unsigned int *code_page_blocks_taken(const CodePageCtx *args)
{
    const unsigned long long bytes = (unsigned long long)args->count * CLI_CODE_PAGE_BLOCK * EMBED_SIZEOF(unsigned int);
    unsigned int *const blocks = g_platform_guard->persistent_buf_alloc(bytes, g_editor_owner);
    if (blocks == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return EMBED_NULL;
    }
    memor.set(&(MemoriaCfg){.dst = blocks, .val = 0, .bytes = bytes});
    return blocks;
}

// The blocks of a Windows page file, in the layout that RtlInitCodePageTable reads. Its words are the header, the
// header's size first, and then the offset of the table that encodes. Then come the 256 characters of the first byte,
// and the count of a table of glyphs, with its 256 words where it has one. Then the count of lead byte ranges, and the
// 256 offsets of the lead bytes. An offset not 0 leads to 256 characters, one for each second byte, from the offsets'
// start. The blocks, or EMBED_NULL with why given
EMBED_INLINE unsigned int *code_page_nls(const CodePageCtx *args)
{
    const unsigned long long words = args->size / 2ULL;
    const unsigned int header = (words > 0ULL) ? EMBED_CALL(code_page_word, CodePageCtx, .bytes = args->bytes) : 0u;
    const unsigned int first = header + 1u;
    const int sized = (words > ((unsigned long long)first + 257ULL));
    const unsigned int glyphs =
        sized ? EMBED_CALL(code_page_word, CodePageCtx, .bytes = args->bytes, .at = first + 256u) : 0u;
    const unsigned int ranges = first + 257u + ((glyphs != 0u) ? 256u : 0u);
    const unsigned int offsets = ranges + 1u;
    const int whole = sized && (words >= ((unsigned long long)offsets + 256ULL));
    const unsigned int lead = whole ? EMBED_CALL(code_page_word, CodePageCtx, .bytes = args->bytes, .at = ranges) : 0u;
    // the lead bytes counted, and each one's table checked inside the file
    unsigned int leads = 0u;
    int inside = whole;
    for (unsigned int byte = 0u; inside && (lead != 0u) && (byte < CLI_CODE_PAGE_BLOCK); byte += 1u)
    {
        const unsigned int offset = EMBED_CALL(code_page_word, CodePageCtx, .bytes = args->bytes, .at = offsets + byte);
        leads += (offset != 0u) ? 1u : 0u;
        inside = (offset == 0u) || (((unsigned long long)offsets + offset + 256ULL) <= words);
    }
    if (!inside)
    {
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return EMBED_NULL;
    }
    unsigned int *const blocks = EMBED_CALL(code_page_blocks_taken, CodePageCtx, .count = 1u + leads,
                                            .path = args->path, .err_msg = args->err_msg);
    unsigned int next = 1u;
    for (unsigned int byte = 0u; (blocks != EMBED_NULL) && (byte < CLI_CODE_PAGE_BLOCK); byte += 1u)
    {
        const unsigned int offset =
            (lead != 0u) ? EMBED_CALL(code_page_word, CodePageCtx, .bytes = args->bytes, .at = offsets + byte) : 0u;
        if (offset == 0u)
        {
            blocks[byte] =
                CLI_CODE_PAGE_HAS | EMBED_CALL(code_page_word, CodePageCtx, .bytes = args->bytes, .at = first + byte);
            continue;
        }
        blocks[byte] = CLI_CODE_PAGE_NEXT | next;
        for (unsigned int second = 0u; second < CLI_CODE_PAGE_BLOCK; second += 1u)
        {
            blocks[(next * CLI_CODE_PAGE_BLOCK) + second] =
                CLI_CODE_PAGE_HAS |
                EMBED_CALL(code_page_word, CodePageCtx, .bytes = args->bytes, .at = offsets + offset + second);
        }
        next += 1u;
    }
    return blocks;
}

// the hex digits of `bytes` from `at`, as far as the first byte that is not one, into `*windows`: their count
EMBED_INLINE unsigned int code_page_hex(const CodePageCtx *args)
{
    unsigned int value = 0u;
    unsigned int count = 0u;
    while (((args->at + count) < args->size) && (count < 8u))
    {
        const unsigned int digit =
            EMBED_CALL(text_byte.hex_digit, TextByteCfg, .byte = (char)args->bytes[args->at + count]);
        if (digit >= 16u)
        {
            break;
        }
        value = (value << 4u) | digit;
        count += 1u;
    }
    *args->windows = value;
    return count;
}

// The charmap line `bytes`, `size` of them: `<Uxxxx> /xNN...` or `<Uxxxx>..<Uyyyy> /xNN...`. The line's first code
// goes into `code` and the count of its range into `*count`. 1, or 0 where the line is not a code's
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    CliCodePageCode *code;
    unsigned int *count;
} CodePageLineCtx;

EMBED_INLINE int code_page_line(const CodePageLineCtx *args)
{
    const unsigned char *const bytes = args->bytes;
    const unsigned long long size = args->size;
    if ((size < 4ULL) || (bytes[0] != '<') || (bytes[1] != 'U'))
    {
        return 0;
    }
    unsigned int character = 0u;
    unsigned int at =
        2u + EMBED_CALL(code_page_hex, CodePageCtx, .bytes = bytes, .size = size, .at = 2u, .windows = &character);
    if ((at >= size) || (bytes[at] != '>'))
    {
        return 0;
    }
    at += 1u;
    unsigned int last = character;
    if (((at + 4ULL) < size) && (bytes[at] == '.') && (bytes[at + 1u] == '.') && (bytes[at + 2u] == '<') &&
        (bytes[at + 3u] == 'U'))
    {
        at += 4u;
        at += EMBED_CALL(code_page_hex, CodePageCtx, .bytes = bytes, .size = size, .at = at, .windows = &last);
        if ((at >= size) || (bytes[at] != '>') || (last < character))
        {
            return 0;
        }
        at += 1u;
    }
    // the code's bytes after the blanks, each `/x` and two hex digits
    // a line is shorter than a cell's count, which an unsigned int holds
    at += (unsigned int)cellul.span(
        &(CatenaFinitaCfg){.src = (const char *)bytes + at, .cap = size - at, .other = " \t"});
    unsigned int length = 0u;
    while (((at + 3ULL) < size) && (bytes[at] == '/') && (bytes[at + 1u] == 'x') && (length <= CLI_CODE_PAGE_CODE_MAX))
    {
        unsigned int value = 0u;
        const unsigned int digits =
            EMBED_CALL(code_page_hex, CodePageCtx, .bytes = bytes, .size = at + 4ULL, .at = at + 2u, .windows = &value);
        if (digits != 2u)
        {
            return 0;
        }
        if (length < CLI_CODE_PAGE_CODE_MAX)
        {
            // two hex digits make a byte
            args->code->bytes[length] = (unsigned char)value;
        }
        length += 1u;
        at += 4u;
    }
    args->code->length = length;
    args->code->character = character;
    *args->count = last - character + 1u;
    return (length != 0u) && (length <= CLI_CODE_PAGE_CODE_MAX) && (character <= CLI_CODE_PAGE_VALUE);
}

// the code `code` moved on by `step`, its bytes read as one number, the last byte lowest
EMBED_INLINE void code_page_code_moved(CliCodePageCode *code, unsigned int step)
{
    unsigned int carry = step;
    for (unsigned int at = code->length; (carry != 0u) && (at > 0u); at -= 1u)
    {
        const unsigned int sum = code->bytes[at - 1u] + carry;
        // the low eight bits of the sum are the byte
        code->bytes[at - 1u] = (unsigned char)(sum & 0xffu);
        carry = sum >> 8u;
    }
    code->character += step;
}

// the order of two codes: byte by byte, and the shorter first where one starts the other
static int code_page_code_order(const void *left, const void *right)
{
    const CliCodePageCode *const one = (const CliCodePageCode *)left;
    const CliCodePageCode *const other = (const CliCodePageCode *)right;
    const unsigned int shorter = (one->length < other->length) ? one->length : other->length;
    const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = one->bytes, .other = other->bytes, .bytes = shorter});
    if (bytes != 0L)
    {
        return (bytes < 0L) ? -1 : 1;
    }
    return (one->length < other->length) ? -1 : ((one->length > other->length) ? 1 : 0);
}

// The lines of the charmap's text between CHARMAP and END CHARMAP, read once to count the codes, or again with
// `codes` to fill them. The count of the codes, or POOL_BYTES where a code line is past what the call reads
typedef struct
{
    const unsigned char *text;
    unsigned long long size;
    CliCodePageCode *codes;
} CodePageCodesCtx;

EMBED_INLINE unsigned long long code_page_codes(const CodePageCodesCtx *args)
{
    unsigned long long count = 0ULL;
    int inside = 0;
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        const unsigned char *const end =
            memor.chr(&(MemoriaCfg){.src = args->text + at, .val = '\n', .bytes = args->size - at});
        const unsigned long long length =
            (end != EMBED_NULL) ? (unsigned long long)(end - (args->text + at)) : (args->size - at);
        const char *const line = (const char *)args->text + at;
        if (cellul.starts(&(CatenaFinitaCfg){.src = line, .other = "END CHARMAP", .cap = length}))
        {
            inside = 0;
        }
        else if (cellul.starts(&(CatenaFinitaCfg){.src = line, .other = "CHARMAP", .cap = length}))
        {
            inside = 1;
        }
        else if (inside && (length > 1ULL) && (line[0] == '<'))
        {
            CliCodePageCode code = {0};
            unsigned int span = 0u;
            if (!EMBED_CALL(code_page_line, CodePageLineCtx, .bytes = args->text + at, .size = length, .code = &code,
                            .count = &span))
            {
                return POOL_BYTES;
            }
            for (unsigned int step = 0u; (args->codes != EMBED_NULL) && (step < span); step += 1u)
            {
                args->codes[count + step] = code;
                code_page_code_moved(&code, 1u);
            }
            count += span;
        }
        at += length + 1ULL;
    }
    return count;
}

// The blocks of a charmap's `count` codes, sorted. A code's first bytes each lead to a block of their own, and the
// sorted codes give each new run of first bytes in turn. A code that another code starts gives way to that one, as a
// byte that leads reads the byte after it. The blocks, or EMBED_NULL with why given
EMBED_INLINE unsigned int *code_page_charmap_blocks(const CodePageCtx *args)
{
    const CliCodePageCode *const codes = args->codes;
    unsigned int count = 1u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        for (unsigned int depth = 1u; depth < codes[at].length; depth += 1u)
        {
            const int shared =
                (at > 0u) && (codes[at - 1u].length > depth) &&
                (memor.cmp(&(MemoriaCfg){.src = codes[at - 1u].bytes, .other = codes[at].bytes, .bytes = depth}) == 0);
            count += shared ? 0u : 1u;
        }
    }
    unsigned int *const blocks =
        EMBED_CALL(code_page_blocks_taken, CodePageCtx, .count = count, .path = args->path, .err_msg = args->err_msg);
    unsigned int next = 1u;
    for (unsigned int at = 0u; (blocks != EMBED_NULL) && (at < args->count); at += 1u)
    {
        unsigned int block = 0u;
        const CliCodePageCode *const code = &codes[at];
        for (unsigned int depth = 0u; (depth + 1u) < code->length; depth += 1u)
        {
            unsigned int *const entry = &blocks[(block * CLI_CODE_PAGE_BLOCK) + code->bytes[depth]];
            if ((*entry & CLI_CODE_PAGE_NEXT) == 0u)
            {
                *entry = CLI_CODE_PAGE_NEXT | next;
                next += 1u;
            }
            block = *entry & CLI_CODE_PAGE_VALUE;
        }
        unsigned int *const entry = &blocks[(block * CLI_CODE_PAGE_BLOCK) + code->bytes[code->length - 1u]];
        *entry = ((*entry & CLI_CODE_PAGE_NEXT) != 0u) ? *entry : (CLI_CODE_PAGE_HAS | code->character);
    }
    return blocks;
}

// The blocks of a charmap, gzipped where its name ends in `.gz`. The call counts its codes, takes a cell for them and
// fills it, then sorts them once and makes the blocks. The blocks, or EMBED_NULL with why given
EMBED_INLINE unsigned int *code_page_charmap(const CodePageCtx *args)
{
    const unsigned long long name = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    const int gzipped =
        (name > 3ULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->path + name - 3ULL, .other = ".gz", .cap = 4ULL});
    const unsigned char *text = args->bytes;
    unsigned long long size = args->size;
    unsigned char *unpacked = EMBED_NULL;
    unsigned long long whole = 0ULL;
    // a gzipped file's last 4 bytes hold its size, and the file holds at least 18 bytes
    int unzipped = !gzipped;
    if (gzipped && (args->size >= 18ULL) &&
        EMBED_CALL(cli_archive_bytes_size_at_internal.number, CliArchiveBytesSizeAtCtx, .bytes = args->bytes,
                   .size = args->size, .at = args->size - 4ULL, .width = 4u, .value = &whole, .err_msg = args->err_msg))
    {
        unpacked = g_platform_guard->temporary_buf_alloc(whole + 1ULL, g_editor_owner);
    }
    if (unpacked != EMBED_NULL)
    {
        unzipped = EMBED_CALL(cli_archive_bytes.gunzip, CliArchiveBytesCfg, .bytes = args->bytes, .size = args->size,
                              .out = unpacked, .capacity = whole + 1ULL, .out_size = &size, .err_msg = args->err_msg);
    }
    if (!unzipped)
    {
        if (unpacked != EMBED_NULL)
        {
            g_platform_guard->buf_release(unpacked, g_editor_owner);
        }
        return EMBED_NULL;
    }
    text = gzipped ? unpacked : text;
    const unsigned long long count = EMBED_CALL(code_page_codes, CodePageCodesCtx, .text = text, .size = size);
    const unsigned long long bytes = count * EMBED_SIZEOF(CliCodePageCode);
    CliCodePageCode *const codes = ((count != 0ULL) && (count < POOL_BYTES))
                                       ? g_platform_guard->temporary_buf_alloc(2ULL * bytes, g_editor_owner)
                                       : EMBED_NULL;
    unsigned int *blocks = EMBED_NULL;
    if (codes != EMBED_NULL)
    {
        (void)EMBED_CALL(code_page_codes, CodePageCodesCtx, .text = text, .size = size, .codes = codes);
        (void)memor.sort(&(MemoriaCfg){.dst = codes,
                                       .scratch = codes + count,
                                       .count = count,
                                       .bytes = EMBED_SIZEOF(CliCodePageCode),
                                       .order = code_page_code_order});
        // the codes of one page are far fewer than an unsigned int counts
        blocks = EMBED_CALL(code_page_charmap_blocks, CodePageCtx, .count = (unsigned int)count, .codes = codes,
                            .path = args->path, .err_msg = args->err_msg);
        g_platform_guard->buf_release(codes, g_editor_owner);
    }
    else
    {
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
    }
    if (unpacked != EMBED_NULL)
    {
        g_platform_guard->buf_release(unpacked, g_editor_owner);
    }
    return blocks;
}

// The file of the page that `word` names, into `path_out`: C_<number>.NLS, else the charmap gzipped, else the charmap
// as text. The folder of ORIOR_CODE_PAGES comes first, then System32, then the C library's charmaps. 1 where one is
// a file, else 0 with the last path into `path_out`
EMBED_INLINE int code_page_file(const CodePageCtx *args)
{
    unsigned int windows = 0u;
    char charmap[CLI_CODE_PAGE_WORD_MAX];
    EMBED_CALL(code_page_named, CodePageCtx, .word = args->word, .windows = &windows, .charmap = charmap);
    char nls[NAME_MAX_LEN];
    VerbaLinea nls_line = {nls, EMBED_SIZEOF(nls), 0ULL};
    mmgr_line_put(&nls_line, "C_");
    mmgr_line_decimal(&nls_line, windows, 1u);
    mmgr_line_put(&nls_line, ".NLS");
    (void)mmgr_line_finish(&nls_line);
    char gzipped[NAME_MAX_LEN];
    VerbaLinea gz_line = {gzipped, EMBED_SIZEOF(gzipped), 0ULL};
    mmgr_line_put(&gz_line, charmap);
    mmgr_line_put(&gz_line, ".gz");
    (void)mmgr_line_finish(&gz_line);
    char folders[3][PATH_MAX_LEN] = {{0}, {0}, {0}};
    (void)EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_CODE_PAGES",
                     .value_out = folders[0], .capacity = PATH_MAX_LEN);
    char windows_folder[PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "SystemRoot",
                   .value_out = windows_folder, .capacity = EMBED_SIZEOF(windows_folder)))
    {
        VerbaLinea line = {folders[1], PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, windows_folder);
        mmgr_line_put(&line, "/System32");
        (void)mmgr_line_finish(&line);
    }
    VerbaLinea charmaps = {folders[2], PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&charmaps, "/usr/share/i18n/charmaps");
    (void)mmgr_line_finish(&charmaps);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const int named = folders[at][0] != '\0';
        if (named && (windows != 0u) && (at < 2u) &&
            EMBED_CALL(code_page_found, CodePageCtx, .folder = folders[at], .file = nls, .path_out = args->path_out))
        {
            return 1;
        }
        if (named && (at != 1u) && (charmap[0] != '\0') &&
            (EMBED_CALL(code_page_found, CodePageCtx, .folder = folders[at], .file = gzipped,
                        .path_out = args->path_out) ||
             EMBED_CALL(code_page_found, CodePageCtx, .folder = folders[at], .file = charmap,
                        .path_out = args->path_out)))
        {
            return 1;
        }
    }
    return 0;
}

unsigned int cli_code_page_read(const CliCodePageCfg *args)
{
    for (unsigned int at = 0u; at < s_page_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = s_pages[at].word, .other = args->word, .cap = CLI_CODE_PAGE_WORD_MAX, .ci = 1}))
        {
            return at + 1u;
        }
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->word, .cap = POOL_BYTES});
    if ((length == 0ULL) || (length >= CLI_CODE_PAGE_WORD_MAX) || (s_page_count == CLI_CODE_PAGES_MAX))
    {
        command_line_message_put(
            &(MessageCfg){.id = "scripts-calls.member-too-many",
                          .out = args->err_msg,
                          .names = (const char *const[]){"member"},
                          .values = (const char *const[]){command_line_message("code-page.code-pages")},
                          .count = 1u});
        return 0u;
    }
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(code_page_file, CodePageCtx, .word = args->word, .path_out = path))
    {
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0u;
    }
    unsigned long long size = 0ULL;
    unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                            .size_pointer = &size, .owner = g_editor_owner);
    if (bytes == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "devcontainer-plan.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
        return 0u;
    }
    const unsigned long long name = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
    const int nls =
        (name > 4ULL) && cellul.eq(&(CatenaFinitaCfg){.src = path + name - 4ULL, .other = ".NLS", .cap = 5ULL});
    const unsigned int *const blocks = nls ? EMBED_CALL(code_page_nls, CodePageCtx, .bytes = bytes, .size = size,
                                                        .path = path, .err_msg = args->err_msg)
                                           : EMBED_CALL(code_page_charmap, CodePageCtx, .bytes = bytes, .size = size,
                                                        .path = path, .err_msg = args->err_msg);
    g_platform_guard->buf_release(bytes, g_editor_owner);
    if (blocks == EMBED_NULL)
    {
        return 0u;
    }
    CliCodePageKept *const kept = &s_pages[s_page_count];
    memor.cpy(&(MemoriaCfg){.dst = kept->word, .src = args->word, .bytes = length + 1ULL});
    kept->blocks = blocks;
    s_page_count += 1u;
    return s_page_count;
}

void cli_code_page_decode(const CliCodePageTextCfg *args)
{
    if ((args->page == 0u) || (args->page > s_page_count))
    {
        return;
    }
    const unsigned int *const blocks = s_pages[args->page - 1u].blocks;
    unsigned long long at = 0ULL;
    while (at < args->size)
    {
        // each byte steps through the blocks, until an entry holds a character or nothing
        const unsigned long long start = at;
        unsigned int entry = CLI_CODE_PAGE_NEXT;
        unsigned int block = 0u;
        while (((entry & CLI_CODE_PAGE_NEXT) != 0u) && (at < args->size))
        {
            entry = blocks[(block * CLI_CODE_PAGE_BLOCK) + args->bytes[at]];
            block = entry & CLI_CODE_PAGE_VALUE;
            at += 1ULL;
        }
        const int has = ((entry & CLI_CODE_PAGE_NEXT) == 0u) && ((entry & CLI_CODE_PAGE_HAS) != 0u);
        EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = args->out,
                   .character = has ? (entry & CLI_CODE_PAGE_VALUE) : 0xfffdu);
        at = has ? at : (start + 1ULL);
    }
}
