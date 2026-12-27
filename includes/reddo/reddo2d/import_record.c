// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// import_record.c: the read of the last record, the three rules of a new import, and the write of the new record. One
// walk counts the files of the last record, one take holds them, and a second walk fills them. The table sorts once by
// path, and each find is a binary search. The text of the new record grows on the movable tier, as a text of a run
// does. A file on the disk goes into its digest in pieces through one temporary cell
#include "import_record.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the words that begin the two lines of a record, each with its blank, and the end of the name of a record
static const char s_head[] = "import ";
static const char s_file[] = "file ";
static const char s_record_end[] = ".import";

// the digits of a digest, and the slashes and the line ends of a path
static const char s_digits[] = "0123456789abcdef";
static const char s_slashes[] = "/\\";
static const char s_line_ends[] = "\r\n";

// the digits of a digest and the blank before them, at the end of each line
#define RECORD_DIGITS (2u * BLAKE3_BYTES)
#define RECORD_TAIL (RECORD_DIGITS + 1u)

// the bytes of a file that go into its digest at once
#define RECORD_PIECE 65536u

// the permission bits of each folder that an import makes
#define RECORD_FOLDER_MODE 0755u

// `folder`, a slash where `folder` holds bytes and ends in none, `name` and `end` put into `path` of REDDO2D_ART_PATH
// bytes. 1, or 0 where the path does not fit
static int record_joined(char *path, const char *folder, const char *name, const char *end)
{
    VerbaLinea line = mmgr_line_over(path, REDDO2D_ART_PATH);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = folder, .cap = REDDO2D_ART_PATH);
    const int slashed = (length == 0u) || (folder[length - 1u] == '/') || (folder[length - 1u] == '\\');
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, slashed ? "" : "/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) != 0u;
}

// the bytes of `path` before its name: up to its last slash, that slash among them, or 0 where it holds none
static embed_word record_name_at(const char *path, embed_word length)
{
    return length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = path, .cap = length, .other = s_slashes);
}

// whether the text `text` of `length` bytes holds a line end, which ends a line of the record
static int record_line_ends(const char *text, embed_word length)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length, .other = s_line_ends) != length;
}

// Whether the path `path` stays in the folder of the record. It has no root and no drive, and no part of it is `..`.
// The answer is REDDO2D_READ or REDDO2D_TEXT_LONG. It is REDDO2D_UNKNOWN for a path that leaves the folder, names no
// file, or holds a line end
static unsigned int record_path_read(const char *path)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
    if (length >= REDDO2D_ART_PATH)
    {
        return REDDO2D_TEXT_LONG;
    }
    int inside = (length != 0u) && (path[0] != '/') && (path[0] != '\\') && (path[1] != ':') &&
                 (record_name_at(path, length) != length) && !record_line_ends(path, length);
    embed_word at = 0u;
    while (inside && (at < length))
    {
        const embed_word part =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = path + at, .cap = length - at, .other = s_slashes);
        inside = (part != 2u) || (path[at] != '.') || (path[at + 1u] != '.');
        // the part ends at a slash or at the end of the path, and the step goes past the slash
        at += part + 1u;
    }
    return inside ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// the digits of the digest `digest` after a blank, and the end of the line
static void record_digest_put(VerbaLinea *line, const unsigned char *digest)
{
    mmgr_line_ch(line, ' ');
    for (unsigned int at = 0u; at < BLAKE3_BYTES; at += 1u)
    {
        mmgr_line_hex(line, digest[at], 2u);
    }
    mmgr_line_ch(line, '\n');
}

// the line of the file `path` with the digest `digest` put on the new record
static void record_file_put(Reddo2dImportRecord *record, const char *path, const unsigned char *digest)
{
    mmgr_line_put(&record->text.line, s_file);
    mmgr_line_put(&record->text.line, path);
    record_digest_put(&record->text.line, digest);
}

// The line `line`, which begins with the `begin_length` bytes of `begin`, split into the word between them and the
// digest, and the digest. 1, or 0 for a line of another form
static int record_line_split(StatementLine line, const char *begin, unsigned int begin_length, StatementWord *word,
                             unsigned char *digest)
{
    if ((line.length <= (begin_length + RECORD_TAIL)) ||
        !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line.text, .cap = begin_length, .other = begin))
    {
        return 0;
    }
    const char *const tail = line.text + line.length - RECORD_TAIL;
    if ((tail[0] != ' ') || (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = tail + 1, .cap = RECORD_DIGITS,
                                        .other = s_digits) != RECORD_DIGITS))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < BLAKE3_BYTES; at += 1u)
    {
        const char digits[3] = {tail[1u + (2u * at)], tail[2u + (2u * at)], '\0'};
        // two hex digits are one byte
        digest[at] = (unsigned char)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .base = 16u);
    }
    *word = (StatementWord){.text = line.text + begin_length, .length = line.length - begin_length - RECORD_TAIL};
    return 1;
}

// The files of the record in the `length` bytes at `text`, their count into `count`. They go into `files`, and
// EMBED_NULL counts them alone. 1, or 0 for a text that is no record
static int record_files_read(const char *text, unsigned int length, Reddo2dImportFile *files, unsigned int *count)
{
    *count = 0u;
    unsigned char digest[BLAKE3_BYTES];
    StatementWord word = {0};
    StatementLine line = statement_line(text, length, 0u);
    int whole = record_line_split(line, s_head, (unsigned int)EMBED_SIZEOF(s_head) - 1u, &word, digest);
    while (whole && (line.next < length))
    {
        line = statement_line(text, length, line.next);
        whole = record_line_split(line, s_file, (unsigned int)EMBED_SIZEOF(s_file) - 1u, &word, digest) &&
                (word.length < REDDO2D_ART_PATH);
        if (whole && (files != EMBED_NULL))
        {
            Reddo2dImportFile *const file = &files[*count];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .val = 0u, .bytes = EMBED_SIZEOF(*file));
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->path, .src = word.text, .bytes = word.length);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->digest, .src = digest, .bytes = BLAKE3_BYTES);
        }
        *count += whole ? 1u : 0u;
    }
    return whole;
}

// the order of two files by their paths, each with zeros after its end
static int record_file_order(const void *left, const void *right)
{
    // each pointer is a row of the table that the sort or the search has
    const Reddo2dImportFile *const one = (const Reddo2dImportFile *)left;
    const Reddo2dImportFile *const other = (const Reddo2dImportFile *)right;
    // the difference of two bytes fits an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->path, .other = other->path, .bytes = REDDO2D_ART_PATH);
}

// the file `path` of the last record, or EMBED_NULL where it has none
static Reddo2dImportFile *record_file_found(const Reddo2dImportRecord *record, const char *path)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
    if (length >= REDDO2D_ART_PATH)
    {
        return EMBED_NULL;
    }
    Reddo2dImportFile key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .val = 0u, .bytes = EMBED_SIZEOF(key));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.path, .src = path, .bytes = length);
    unsigned int low = 0u;
    unsigned int high = record->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = record_file_order(&record->files[middle], &key);
        if (order == 0)
        {
            return &record->files[middle];
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return EMBED_NULL;
}

// The last record in the file `path` read into `record`. No file, and a file that is no record, give no files. The
// answer is REDDO2D_READ, REDDO2D_UNREAD or REDDO2D_NO_CELL
static unsigned int record_last_read(Reddo2dImportRecord *record, const char *path, const CellOwner *owner)
{
    unsigned long long size = 0ULL;
    if (!platform_file_size(path, &size) || (size >= REDDO2D_FILE_BYTES))
    {
        return REDDO2D_READ;
    }
    // the record is below REDDO2D_FILE_BYTES, and its bytes fit a size
    char *const text = (char *)g_platform_guard->temporary_buf_alloc((embed_word)size + 1u, owner);
    record->text_cell = text;
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    if (!platform_file_read(path, text, size, &got) || (got != size))
    {
        return REDDO2D_UNREAD;
    }
    text[size] = '\0';
    // the record is below REDDO2D_FILE_BYTES, which an unsigned int holds
    const unsigned int length = (unsigned int)size;
    unsigned int count = 0u;
    if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = length) != length) ||
        !record_files_read(text, length, EMBED_NULL, &count) || (count == 0u))
    {
        return REDDO2D_READ;
    }
    record->cell = g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(Reddo2dImportFile), owner);
    if (record->cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    record->files = (Reddo2dImportFile *)record->cell;
    (void)record_files_read(text, length, record->files, &count);
    const unsigned int twice =
        statement_sorted(record->files, count, EMBED_SIZEOF(Reddo2dImportFile), record_file_order, owner);
    // a record with one path twice is no record
    record->count = (twice == 0u) ? count : 0u;
    return (twice == REDDO2D_NONE) ? REDDO2D_NO_CELL : REDDO2D_READ;
}

unsigned int reddo2d_import_record_begun(const Reddo2dImportRecordCfg *args)
{
    Reddo2dImportRecord *const record = args->record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .val = 0u, .bytes = EMBED_SIZEOF(*record));
    platform_text_begun(&record->text, REDDO2D_FILE_BYTES, args->text_place, PLATFORM_TIER_MOVABLE);
    VerbaLinea folder = mmgr_line_over(record->folder, EMBED_SIZEOF(record->folder));
    VerbaLinea name = mmgr_line_over(record->name, EMBED_SIZEOF(record->name));
    mmgr_line_put(&folder, args->folder);
    mmgr_line_put(&name, args->name);
    (void)mmgr_line_finish(&folder);
    (void)mmgr_line_finish(&name);
    char path[REDDO2D_ART_PATH];
    if (!mmgr_line_ok(&folder) || !mmgr_line_ok(&name) ||
        !record_joined(path, record->folder, record->name, s_record_end))
    {
        return REDDO2D_TEXT_LONG;
    }
    if (record_line_ends(args->kind,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->kind, .cap = REDDO2D_ART_PATH)) ||
        record_line_ends(args->source,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->source, .cap = REDDO2D_ART_PATH)))
    {
        return REDDO2D_UNKNOWN;
    }
    unsigned char digest[BLAKE3_BYTES];
    blake3(args->bytes, args->size, digest);
    mmgr_line_put(&record->text.line, s_head);
    mmgr_line_put(&record->text.line, args->kind);
    mmgr_line_ch(&record->text.line, ' ');
    mmgr_line_put(&record->text.line, args->source);
    record_digest_put(&record->text.line, digest);
    return record_last_read(record, path, args->owner);
}

// The digest of the file at the whole path `path` into `digest`, in pieces of RECORD_PIECE bytes. The answer is
// REDDO2D_READ, REDDO2D_UNREAD or REDDO2D_NO_CELL
static unsigned int record_file_digest(const char *path, unsigned char *digest, const CellOwner *owner)
{
    unsigned char *const piece = (unsigned char *)g_platform_guard->temporary_buf_alloc(RECORD_PIECE, owner);
    if (piece == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Blake3 hash;
    blake3_begun(&hash);
    unsigned long long from = 0ULL;
    unsigned long long got = RECORD_PIECE;
    int read = 1;
    while (read && (got == RECORD_PIECE))
    {
        read = platform_file_read_at(path, from, piece, RECORD_PIECE, &got);
        blake3_taken(&hash, piece, read ? got : 0ULL);
        from += got;
    }
    blake3_digest(&hash, digest);
    g_platform_guard->buf_release(piece, owner);
    return read ? REDDO2D_READ : REDDO2D_UNREAD;
}

// what the file on the disk is to the new import: it takes the new bytes, it already has them, or a person changed it
enum
{
    RECORD_FREE = 0,
    RECORD_SAME = 1,
    RECORD_CHANGED = 2
};

// 1 where the two digests are the same
static int record_digest_same(const unsigned char *one, const unsigned char *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = BLAKE3_BYTES) == 0;
}

// The state of the file of `args` on the disk into `state`. `file` is its line in the last record, and `fresh` is the
// digest of its new bytes. Each can be EMBED_NULL. The answer is REDDO2D_READ, or a refusal of the path or of the read
// of the file
static unsigned int record_state(const Reddo2dImportRecordCfg *args, const Reddo2dImportFile *file,
                                 const unsigned char *fresh, unsigned int *state)
{
    *state = RECORD_FREE;
    unsigned int answer = record_path_read(args->path);
    char path[REDDO2D_ART_PATH];
    answer = ((answer == REDDO2D_READ) && !record_joined(path, args->record->folder, args->path, ""))
                 ? REDDO2D_TEXT_LONG
                 : answer;
    unsigned long long size = 0ULL;
    if ((answer != REDDO2D_READ) || !platform_file_size(path, &size))
    {
        return answer;
    }
    unsigned char digest[BLAKE3_BYTES];
    answer = record_file_digest(path, digest, args->owner);
    if (answer == REDDO2D_READ)
    {
        *state = ((fresh != EMBED_NULL) && record_digest_same(digest, fresh))         ? RECORD_SAME
                 : ((file != EMBED_NULL) && record_digest_same(digest, file->digest)) ? RECORD_FREE
                                                                                      : RECORD_CHANGED;
    }
    return answer;
}

unsigned int reddo2d_import_record_changed(const Reddo2dImportRecordCfg *args)
{
    unsigned char fresh[BLAKE3_BYTES];
    if (args->bytes != EMBED_NULL)
    {
        blake3(args->bytes, args->size, fresh);
    }
    unsigned int state = RECORD_FREE;
    const unsigned int answer = record_state(args, record_file_found(args->record, args->path),
                                             (args->bytes != EMBED_NULL) ? fresh : EMBED_NULL, &state);
    return ((answer != REDDO2D_READ) || (state == RECORD_CHANGED)) ? 1u : 0u;
}

unsigned int reddo2d_import_record_lined(const Reddo2dImportRecordCfg *args)
{
    return (record_file_found(args->record, args->path) != EMBED_NULL) ? 1u : 0u;
}

// The path `path` with `.new` before the end of its name into `out` of REDDO2D_ART_PATH bytes. The end of a name begins
// at its last dot, where the name does not begin with that dot. 1, or 0 where the path does not fit
static int record_new_named(char *out, const char *path)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_ART_PATH);
    const char *const name = path + record_name_at(path, length);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name,
                                       .cap = length - (embed_word)(name - path), .byte = '.');
    // the dot and the name lie inside the path
    const embed_word stem = ((dot != EMBED_NULL) && (dot != name)) ? (embed_word)(dot - path) : length;
    VerbaLinea line = mmgr_line_over(out, REDDO2D_ART_PATH);
    mmgr_line_put_n(&line, path, stem);
    mmgr_line_put(&line, ".new");
    mmgr_line_put(&line, path + stem);
    return mmgr_line_finish(&line) != 0u;
}

// The bytes of `args` written to the file `path` from the folder of the record, with its folders made. The answer is
// REDDO2D_READ, REDDO2D_TEXT_LONG or REDDO2D_UNWRITTEN
static unsigned int record_bytes_written(const Reddo2dImportRecordCfg *args, const char *path)
{
    char whole[REDDO2D_ART_PATH];
    char folder[REDDO2D_ART_PATH];
    if (!record_joined(whole, args->record->folder, path, ""))
    {
        return REDDO2D_TEXT_LONG;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = whole, .cap = REDDO2D_ART_PATH);
    const embed_word name = record_name_at(whole, length);
    // the folder loses its last slash, and a root is that slash alone
    const embed_word folder_bytes = (name > 1u) ? (name - 1u) : name;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = whole, .bytes = folder_bytes);
    folder[folder_bytes] = '\0';
    const int made = (folder_bytes == 0u) || platform_folders_made(folder, RECORD_FOLDER_MODE);
    return (made && platform_file_written(whole, args->bytes, args->size)) ? REDDO2D_READ : REDDO2D_UNWRITTEN;
}

unsigned int reddo2d_import_record_renamed(const Reddo2dImportRecordCfg *args)
{
    return record_new_named(args->path_out, args->path) ? REDDO2D_READ : REDDO2D_TEXT_LONG;
}

// The bytes of `args` written beside a file that stays, to the path in `path_out`. The line of the file that stays
// keeps its digest, and the end of the record puts it. The answer is that of the write
static unsigned int record_beside(const Reddo2dImportRecordCfg *args)
{
    const unsigned int answer = record_bytes_written(args, args->path_out);
    args->record->kept += (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

unsigned int reddo2d_import_record_put(const Reddo2dImportRecordCfg *args)
{
    Reddo2dImportRecord *const record = args->record;
    Reddo2dImportFile *const file = record_file_found(record, args->path);
    unsigned char digest[BLAKE3_BYTES];
    blake3(args->bytes, args->size, digest);
    unsigned int state = RECORD_FREE;
    unsigned int answer =
        (args->against != EMBED_NULL) ? record_path_read(args->path) : record_state(args, file, digest, &state);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (state == RECORD_CHANGED)
    {
        return record_new_named(args->path_out, args->path) ? record_beside(args) : REDDO2D_TEXT_LONG;
    }
    // the path is below REDDO2D_ART_PATH bytes, as the read of the path tests
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->path_out, .src = args->path,
               .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->path, .cap = REDDO2D_ART_PATH) + 1u);
    if (args->against != EMBED_NULL)
    {
        return record_beside(args);
    }
    answer = (state == RECORD_SAME) ? REDDO2D_READ : record_bytes_written(args, args->path);
    if (answer == REDDO2D_READ)
    {
        record_file_put(record, args->path, digest);
        if (file != EMBED_NULL)
        {
            file->put = 1u;
        }
    }
    return answer;
}

// Each folder of the file `file` that has no entry left removed, from its own folder up. The last one is the folder
// `top`, a path from the folder of the record with a slash at its end
static void record_folders_cleared(const Reddo2dImportRecord *record, const char *file, const char *top)
{
    const embed_word least = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = top, .cap = REDDO2D_ART_PATH);
    char own[REDDO2D_ART_PATH];
    embed_word length = EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = own, .src = file, .cap = EMBED_SIZEOF(own));
    int removed = 1;
    while (removed)
    {
        char path[REDDO2D_ART_PATH];
        length = record_name_at(own, length);
        // the folder has its name with no slash at its end
        const int inside = (length > 1u) && (length >= least);
        length -= inside ? 1u : 0u;
        own[length] = '\0';
        removed = inside && record_joined(path, record->folder, own, "") && platform_folder_removed(path);
    }
}

void reddo2d_import_record_cleared(const Reddo2dImportRecordCfg *args)
{
    Reddo2dImportRecord *const record = args->record;
    for (unsigned int at = 0u; at < record->count; at += 1u)
    {
        Reddo2dImportFile *const file = &record->files[at];
        if ((file->put != 0u) || !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = file->path, .cap = REDDO2D_ART_PATH,
                                             .other = args->path))
        {
            continue;
        }
        Reddo2dImportRecordCfg own = *args;
        own.path = file->path;
        unsigned int state = RECORD_CHANGED;
        char path[REDDO2D_ART_PATH];
        if ((record_state(&own, file, EMBED_NULL, &state) == REDDO2D_READ) && (state == RECORD_FREE) &&
            record_joined(path, record->folder, file->path, ""))
        {
            // the line goes out, also where the disk has no such file
            (void)platform_file_removed(path);
            file->put = 1u;
            record_folders_cleared(record, file->path, args->path);
        }
    }
}

unsigned int reddo2d_import_record_ended(const Reddo2dImportRecordCfg *args)
{
    Reddo2dImportRecord *const record = args->record;
    unsigned int answer = REDDO2D_READ;
    if (args->path != EMBED_NULL)
    {
        for (unsigned int at = 0u; at < record->count; at += 1u)
        {
            if (record->files[at].put == 0u)
            {
                record_file_put(record, record->files[at].path, record->files[at].digest);
            }
        }
        // a line that filled holds a part of the text alone
        const char *const bytes = mmgr_line_ok(&record->text.line) ? platform_text_bytes(&record->text) : EMBED_NULL;
        const unsigned long long size = platform_text_size(&record->text);
        answer = (bytes == EMBED_NULL)                            ? REDDO2D_NO_CELL
                 : platform_file_written(args->path, bytes, size) ? REDDO2D_READ
                                                                  : REDDO2D_UNWRITTEN;
    }
    platform_text_ended(&record->text);
    if (record->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(record->cell, args->owner);
        record->cell = EMBED_NULL;
    }
    if (record->text_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(record->text_cell, args->owner);
        record->text_cell = EMBED_NULL;
    }
    record->files = EMBED_NULL;
    record->count = 0u;
    return answer;
}
