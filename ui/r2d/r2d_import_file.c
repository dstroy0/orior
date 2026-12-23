// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_import_file.c: the import of the files of Import Spine Skeleton (r2d_import.c). Each is a JSON or a binary of
// Spine at its path from the top of the tree. Each import writes the text of a skeleton (spine.h) beside its file, with
// .skeleton in place of the end of its name. The atlases beside the file cut into the folder of the art. They cut
// before the write, as a skeleton with no folder of images gets the name of that folder.
//
// Each file goes through the record `<name>.import` beside the export (import_record.h). Thus a second import writes
// over the files of the last one. A file that a person changed stays, and the new one goes beside it.
//
// A refusal names the file, the line and the reason, and a refusal of a binary names the byte. A skeleton that does not
// read does not stop the cut of its atlas, and a file does not stop the next one. A note of the import goes to the
// standard error and to the Console in the same form, as the import then goes on.
//
// A binary of a version after 4.3 that does not read gives its place to the JSON of its name beside it. Where the file
// has no place or no size for the head, the box of the setup pose gives both
#include "../../includes/reddo/reddo2d/answer.h"
#include "../../includes/reddo/reddo2d/art.h"
#include "../../includes/reddo/reddo2d/import_record.h"
#include "../../includes/reddo/reddo2d/spine.h"
#include "../cli/src/editor/files.h"
#include "console.h"
#include "r2d.h"

// The ends of the names of a binary, of a JSON, of a skeleton and of a record, and the bytes of the first two
static const char s_binary_end[] = ".skel";
static const char s_json_end[] = ".json";
static const char s_skeleton_end[] = ".skeleton";
static const char s_record_end[] = ".import";
#define R2D_SPINE_END_BYTES 5u
_Static_assert(((sizeof(s_binary_end) - 1u) == R2D_SPINE_END_BYTES) && (sizeof(s_json_end) == sizeof(s_binary_end)),
               "the ends of a binary and of a JSON of Spine must have as many bytes");
_Static_assert(PATH_MAX_LEN == REDDO2D_ART_PATH, "a path of r2d must fit a path of the art");

// the name of the importer in a record, and the folder of the art of a file whose head names none
static const char s_kind[] = "spine";
static const char s_images[] = "./images/";

// The bytes of a note at most, but its path and its line
#define R2D_NOTE_BYTES (ERR_MSG_MAX_LEN - PATH_MAX_LEN - 64u)

// the texts of an import
#define R2D_IMPORT_TEXTS 4u

// An import of one file. It holds the path of the file from the top of the tree, and its whole path. Then come the
// folder of the file, from the top of the tree with a slash at its end, and as a whole path. Then come the name of the
// file with no end, and the bytes of the file.
//
// The texts are the skeleton, the notes, the images that the skeleton names, and the refusals of the cut (spine.h).
// Each of them grows across many writes, and so each takes the movable tier, as a text of a run does.
//
// Then come the folder of the art, and the line and the byte of a refusal. Then come whether the version is after 4.3,
// and whether the head has its place and its size. Last is the record of the import
typedef struct
{
    char source[PATH_MAX_LEN];
    char whole[PATH_MAX_LEN];
    char beside[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char name[REDDO2D_CHAIN_BYTES];
    char *bytes;
    unsigned long long size;
    PlatformText text;
    PlatformText notes;
    PlatformText parts;
    PlatformText errors;
    char images[REDDO2D_CHAIN_BYTES];
    unsigned int line;
    unsigned int byte;
    unsigned int late;
    unsigned int boxed;
    Reddo2dImportRecord record;
} R2dImport;

// the terminated line `line` of `length` bytes said, and put into the Console as a log
static void r2d_import_log_said(const char *line, size_t length)
{
    EMBED_CALL(r2d_said, R2dCfg, .text = line);
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = line, .length = length, .type = R2D_CONSOLE_LOG);
}

// the message `message` said on a line of its own, and put into the Console as a log
static void r2d_import_message_said(const MessageCfg *message)
{
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea line = mmgr_line_over(said, sizeof(said));
    MessageCfg put = *message;
    put.out = &line;
    command_line_message_put(&put);
    mmgr_line_ch(&line, '\n');
    const size_t length = mmgr_line_finish(&line);
    r2d_import_log_said(said, length);
}

// The refusal `answer` of the file `path` at the line `line`, or at the byte `byte`. A line and a byte of 0 are none.
// The answer is 0
static int r2d_import_refused(R2d *r2d, const char *path, unsigned int line, unsigned int byte, unsigned int answer)
{
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea out = mmgr_line_over(said, sizeof(said));
    const char *const reason = EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer);
    if (answer == REDDO2D_UNWRITTEN)
    {
        command_line_message_put(&(MessageCfg){.id = "command-line-files.cannot-write",
                                               .out = &out,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
    }
    else if (byte != 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "r2d.import-spine-byte",
                                               .out = &out,
                                               .names = (const char *const[]){"file", "reason"},
                                               .values = (const char *const[]){path, reason},
                                               .count = 2u,
                                               .number_names = (const char *const[]){"byte"},
                                               .numbers = (const unsigned long long[]){byte},
                                               .number_count = 1u});
    }
    else
    {
        // the form of a checker: the path, the line where it is not 0, and the reason
        mmgr_line_put(&out, path);
        if (line != 0u)
        {
            mmgr_line_ch(&out, ':');
            mmgr_line_decimal(&out, line, 1u);
        }
        mmgr_line_put(&out, ": ");
        mmgr_line_put(&out, reason);
    }
    (void)mmgr_line_finish(&out);
    return EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = said) == 0;
}

// The note `text` of `length` bytes on the file `path` at the line of the `line_length` digits at `line` said, and put
// into the Console as a log. A line of 0 names no line. A note past R2D_NOTE_BYTES ends with three dots
static void r2d_import_note_said(const char *path, const char *line, size_t line_length, const char *text,
                                 size_t length)
{
    char said[ERR_MSG_MAX_LEN];
    VerbaLinea out = mmgr_line_over(said, sizeof(said));
    const embed_bool lined = (line_length != 1u) || (line[0] != '0');
    const embed_bool whole = length <= R2D_NOTE_BYTES;
    mmgr_line_put(&out, path);
    mmgr_line_put(&out, lined ? ":" : "");
    (void)mmgr_line_put_n(&out, line, lined ? line_length : 0u);
    mmgr_line_put(&out, ": note: ");
    (void)mmgr_line_put_n(&out, text, whole ? length : R2D_NOTE_BYTES);
    mmgr_line_put(&out, whole ? "\n" : "...\n");
    const size_t said_length = mmgr_line_finish(&out);
    r2d_import_log_said(said, said_length);
}

// The line of `size` bytes at `text` that begins at `at`: its length with no line end
static size_t r2d_import_line_length(const char *text, size_t size, size_t at)
{
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = size - at, .byte = '\n');
    // the end lies inside the text, at or after the start of the line
    return (end != NULL) ? (size_t)(end - (text + at)) : (size - at);
}

// Each note of the import on the text `notes` said for the file `path`, and the text emptied. A note is a line
// `<line>: <text>` (spine.h)
static void r2d_import_notes_said(const char *path, PlatformText *notes)
{
    // the notes come from the pool, and with no room for their copy they stay unsaid but for this one refusal
    const char *const bytes = platform_text_bytes(notes);
    if (bytes == NULL)
    {
        const char *const reason = EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_NO_CELL);
        r2d_import_note_said(path, "0", 1u, reason,
                             EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason, .cap = ERR_MSG_MAX_LEN));
        platform_text_reset(notes);
        return;
    }
    // the notes are below REDDO2D_FILE_BYTES, which a size holds
    const size_t size = (size_t)platform_text_size(notes);
    size_t at = 0u;
    while (at < size)
    {
        const char *const note = bytes + at;
        const size_t length = r2d_import_line_length(bytes, size, at);
        const size_t digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = note, .cap = length, .other = "0123456789");
        // each note has a colon and a blank after its line
        const size_t start = ((digits + 2u) < length) ? (digits + 2u) : length;
        r2d_import_note_said(path, note, digits, note + start, length - start);
        at += length + 1u;
    }
    platform_text_reset(notes);
}

// Each refusal of the cut said, a line each. `answer` is the first one, at the file `path` and the line `line`. It goes
// alone where the text of the refusals does not read, or holds none
static void r2d_import_errors_said(R2d *r2d, R2dImport *import, const char *path, unsigned int line,
                                   unsigned int answer)
{
    const char *const bytes = platform_text_bytes(&import->errors);
    // the refusals are below REDDO2D_FILE_BYTES, which a size holds
    const size_t size = (bytes != NULL) ? (size_t)platform_text_size(&import->errors) : 0u;
    if (size == 0u)
    {
        (void)r2d_import_refused(r2d, (path[0] != '\0') ? path : import->source, line, 0u, answer);
    }
    size_t at = 0u;
    while (at < size)
    {
        char said[ERR_MSG_MAX_LEN];
        VerbaLinea out = mmgr_line_over(said, sizeof(said));
        const size_t length = r2d_import_line_length(bytes, size, at);
        // a path, a line and a reason are far below ERR_MSG_MAX_LEN bytes
        (void)mmgr_line_put_n(&out, bytes + at, length);
        (void)mmgr_line_finish(&out);
        (void)EMBED_CALL(r2d_refused, R2dCfg, .r2d = r2d, .text = said);
        at += length + 1u;
    }
}

// The file at the whole path of `import`, a JSON or a binary, imported into its texts. The file goes once into a
// temporary cell at its size, as the bake reads a file (r2d_bake.c). That cell stays, as the record takes its digest.
// The answer is that of the import, or REDDO2D_UNREAD, REDDO2D_TOO_LARGE or REDDO2D_NO_CELL where the file does not
// read. The import then has no bytes
static unsigned int r2d_import_read(R2dImport *import)
{
    unsigned long long size = 0ULL;
    // a file that does not read has no line and no byte, and a binary before it can have one
    import->line = 0u;
    import->byte = 0u;
    unsigned int answer = !platform_file_size(import->whole, &size) ? REDDO2D_UNREAD
                          : (size >= REDDO2D_FILE_BYTES)            ? REDDO2D_TOO_LARGE
                                                                    : REDDO2D_READ;
    // a file below REDDO2D_FILE_BYTES has a size that a size_t holds
    import->bytes =
        (answer == REDDO2D_READ) ? (char *)g_platform_guard->temporary_buf_alloc((size_t)size + 1u, g_r2d_owner) : NULL;
    if (import->bytes == NULL)
    {
        return (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
    }
    if (!platform_file_read(import->whole, import->bytes, size, &import->size))
    {
        g_platform_guard->buf_release(import->bytes, g_r2d_owner);
        import->bytes = NULL;
        return REDDO2D_UNREAD;
    }
    // the text is below REDDO2D_FILE_BYTES, which an unsigned int holds
    return EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = import->bytes,
                      .length = (unsigned int)import->size, .name = import->name, .text_out = &import->text,
                      .owner = g_skeleton_owner, .line_out = &import->line, .byte_out = &import->byte,
                      .images_out = import->images, .notes_out = &import->notes, .parts = &import->parts,
                      .late_out = &import->late, .boxed_out = &import->boxed);
}

// The file of `import` imported as r2d_import_read gives it, and its notes said. A binary of a version after 4.3 that
// does not read takes the JSON of its name beside it, where that file is there. A note then names the reason and the
// JSON. The paths of `import` become those of that JSON
static unsigned int r2d_import_found(R2dImport *import)
{
    unsigned int answer = r2d_import_read(import);
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = import->source, .cap = PATH_MAX_LEN);
    const size_t whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = import->whole, .cap = PATH_MAX_LEN);
    if ((answer != REDDO2D_READ) && (import->late != 0u) && (length > R2D_SPINE_END_BYTES) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = import->source + length - R2D_SPINE_END_BYTES,
                   .other = s_binary_end, .cap = sizeof(s_binary_end)))
    {
        char binary[PATH_MAX_LEN];
        char json[PATH_MAX_LEN];
        unsigned long long size = 0ULL;
        // each path ends in the 5 bytes of a binary, and a JSON has as many in their place
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = binary, .src = import->source, .bytes = length + 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = json, .src = import->whole, .bytes = whole + 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = json + whole - R2D_SPINE_END_BYTES, .src = s_json_end,
                   .bytes = R2D_SPINE_END_BYTES);
        if (platform_file_size(json, &size))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = import->whole, .src = json, .bytes = whole + 1u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = import->source + length - R2D_SPINE_END_BYTES, .src = s_json_end,
                       .bytes = R2D_SPINE_END_BYTES);
            char instead[ERR_MSG_MAX_LEN];
            VerbaLinea line = mmgr_line_over(instead, sizeof(instead));
            mmgr_line_put(&line, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer));
            mmgr_line_put(&line, ", and the import takes ");
            mmgr_line_put(&line, import->source);
            r2d_import_note_said(binary, "0", 1u, instead, mmgr_line_finish(&line));
            platform_text_cut(&import->notes, 0ULL);
            // the read of a version gave these bytes, and thus they are there
            g_platform_guard->buf_release(import->bytes, g_r2d_owner);
            answer = r2d_import_read(import);
        }
    }
    r2d_import_notes_said(import->source, &import->notes);
    return answer;
}

// The paths of the import of the file `path` from the top of the tree of `r2d`. The end of the name begins at its last
// dot, and a name with no dot has none. 1, or 0 where one of them does not fit
static int r2d_import_paths_laid(const R2d *r2d, const char *path, R2dImport *import)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    const size_t start =
        length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = path, .cap = length, .other = "/\\");
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path + start, .cap = length - start, .byte = '.');
    // the dot lies inside the name
    const size_t end = ((dot != NULL) && (dot > (path + start))) ? (size_t)(dot - path) : length;
    VerbaLinea source = mmgr_line_over(import->source, sizeof(import->source));
    VerbaLinea beside = mmgr_line_over(import->beside, sizeof(import->beside));
    VerbaLinea name = mmgr_line_over(import->name, sizeof(import->name));
    mmgr_line_put(&source, path);
    (void)mmgr_line_put_n(&beside, path, start);
    (void)mmgr_line_put_n(&name, path + start, end - start);
    (void)mmgr_line_finish(&beside);
    if ((mmgr_line_finish(&source) == 0u) || (mmgr_line_finish(&name) == 0u) || !mmgr_line_ok(&beside))
    {
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = r2d->root, .relative = path, .joined = import->whole);
    const size_t whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = import->whole, .cap = PATH_MAX_LEN);
    const size_t named =
        EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = import->whole, .cap = whole, .other = "/\\");
    // the whole path has the slash of the top of the tree before its name
    const size_t folder = ((named + 1u) < whole) ? (whole - named - 1u) : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = import->folder, .src = import->whole, .bytes = folder);
    import->folder[folder] = '\0';
    return folder != 0u;
}

// the path `file` of the folder of the import, with `end` after it, from the folder `folder`, into `out` of
// PATH_MAX_LEN bytes. 1, or 0 where it does not fit
static int r2d_import_joined(char *out, const char *folder, const char *parting, const char *file, const char *end)
{
    VerbaLinea line = mmgr_line_over(out, PATH_MAX_LEN);
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, parting);
    mmgr_line_put(&line, file);
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) != 0u;
}

// The atlases beside the file of the import cut, and their notes and refusals said. A skeleton that does not read,
// where `read` is 0, names no images, and thus the cut takes no list of them. The count of the images that the cut put
// goes into `images`. 1, or 0 with each reason said
static int r2d_import_cut(R2d *r2d, R2dImport *import, int read, unsigned int *images)
{
    char refused[REDDO2D_ART_PATH] = {'\0'};
    unsigned int line = 0u;
    unsigned int written = 0u;
    unsigned int kept = 0u;
    const char *const folder = (read || (import->images[0] != '\0')) ? import->images : s_images;
    const unsigned int answer = EMBED_CALL(reddo2d_spine.cut, Reddo2dSpineCfg, .path = import->whole, .images = folder,
                                           .text_out = read ? &import->text : NULL, .notes_out = &import->notes,
                                           .parts = read ? &import->parts : NULL, .owner = g_skeleton_owner,
                                           .line_out = &line, .path_out = refused, .errors_out = &import->errors,
                                           .record = &import->record, .written_out = &written, .kept_out = &kept);
    r2d_import_notes_said(import->source, &import->notes);
    if (answer != REDDO2D_READ)
    {
        r2d_import_errors_said(r2d, import, refused, line, answer);
    }
    *images = written + kept;
    if (*images != 0u)
    {
        r2d_import_message_said(&(MessageCfg){.id = "r2d.import-spine-images",
                                              .number_names = (const char *const[]){"written", "kept"},
                                              .numbers = (const unsigned long long[]){written, kept},
                                              .number_count = 2u});
    }
    return answer == REDDO2D_READ;
}

// The text of the skeleton put through the record, and the files named. The path of the skeleton from the top of the
// tree goes into `opened`, PATH_MAX_LEN bytes. It is empty where the text does not go. 1, or 0 with the reason said
static int r2d_import_put(R2d *r2d, R2dImport *import, char *opened)
{
    char file[PATH_MAX_LEN];
    char relative[PATH_MAX_LEN];
    char put[REDDO2D_ART_PATH];
    char other[PATH_MAX_LEN];
    const int fits = r2d_import_joined(file, "", "", import->name, s_skeleton_end) &&
                     r2d_import_joined(relative, import->beside, "", file, "");
    const char *const bytes = fits ? platform_text_bytes(&import->text) : NULL;
    const unsigned int kept = import->record.kept;
    const unsigned int answer =
        !fits             ? REDDO2D_TEXT_LONG
        : (bytes == NULL) ? REDDO2D_NO_CELL
                          : EMBED_CALL(reddo2d_import_record.put, Reddo2dImportRecordCfg, .record = &import->record,
                                       .bytes = bytes, .size = platform_text_size(&import->text), .path = file,
                                       .owner = g_skeleton_owner, .path_out = put);
    if (answer != REDDO2D_READ)
    {
        return r2d_import_refused(r2d, fits ? relative : import->source, 0u, 0u, answer);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = opened, .src = relative, .bytes = sizeof(relative));
    if (import->record.kept == kept)
    {
        r2d_import_message_said(&(MessageCfg){.id = "r2d.import-spine-written",
                                              .names = (const char *const[]){"file"},
                                              .values = (const char *const[]){relative},
                                              .count = 1u});
        return 1;
    }
    // the put wrote that file, and thus its path from the top of the tree fits but for the `.new` in it
    const int named = r2d_import_joined(other, import->beside, "", put, "");
    r2d_import_message_said(&(MessageCfg){.id = "r2d.import-spine-kept",
                                          .names = (const char *const[]){"file", "other"},
                                          .values = (const char *const[]){relative, named ? other : put},
                                          .count = 2u});
    return 1;
}

// The import of the file of `import`, whose texts are empty, into its folder. The path of a skeleton that went goes
// into `opened`. 1, or 0 with each reason said
static int r2d_import_done(R2d *r2d, R2dImport *import, char *opened)
{
    const unsigned int answer = r2d_import_found(import);
    const int read = answer == REDDO2D_READ;
    int whole = read;
    if (!read)
    {
        (void)r2d_import_refused(r2d, import->source, import->line, import->byte, answer);
    }
    if (import->bytes == NULL)
    {
        // a file that is not there names no atlas
        return 0;
    }
    char record[PATH_MAX_LEN];
    const int fits = r2d_import_joined(record, import->folder, "/", import->name, s_record_end);
    const unsigned int begun = EMBED_CALL(
        reddo2d_import_record.begun, Reddo2dImportRecordCfg, .record = &import->record, .folder = import->folder,
        .name = import->name, .kind = s_kind, .source = import->source, .bytes = import->bytes, .size = import->size,
        .owner = g_skeleton_owner, .text_place = platform_place_g_skeleton_owner);
    unsigned int files = 0u;
    if (begun == REDDO2D_READ)
    {
        // a text that the box refuses still goes out, and the refusal names its line
        unsigned int line = 0u;
        const unsigned int boxed = (read && (import->boxed == 0u))
                                       ? EMBED_CALL(reddo2d_spine.boxed, Reddo2dSpineCfg, .text_out = &import->text,
                                                    .owner = g_skeleton_owner, .line_out = &line)
                                       : REDDO2D_READ;
        const int cut = r2d_import_cut(r2d, import, read, &files);
        const int put = read && r2d_import_put(r2d, import, opened);
        files += put ? 1u : 0u;
        whole = cut && put && (boxed == REDDO2D_READ);
        if (boxed != REDDO2D_READ)
        {
            (void)r2d_import_refused(r2d, put ? opened : import->source, put ? line : 0u, 0u, boxed);
        }
    }
    // an import that wrote no file leaves no record
    const unsigned int ended =
        EMBED_CALL(reddo2d_import_record.ended, Reddo2dImportRecordCfg, .record = &import->record,
                   .path = (fits && (files != 0u)) ? record : NULL, .owner = g_skeleton_owner);
    const unsigned int recorded = (begun != REDDO2D_READ) ? begun : ended;
    if (recorded != REDDO2D_READ)
    {
        return r2d_import_refused(r2d, fits ? record : import->source, 0u, 0u, recorded);
    }
    return whole;
}

// The file `path` from the top of the tree imported. The path of a skeleton that went goes into `opened`, which stays
// empty where none does. 1, or 0 with each reason said
static int r2d_import_file(R2d *r2d, const char *path, char *opened)
{
    opened[0] = '\0';
    R2dImport import;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &import, .val = 0u, .bytes = sizeof(import));
    if (!r2d_import_paths_laid(r2d, path, &import))
    {
        return r2d_import_refused(r2d, path, 0u, 0u, REDDO2D_TEXT_LONG);
    }
    PlatformText *const texts[R2D_IMPORT_TEXTS] = {&import.text, &import.notes, &import.parts, &import.errors};
    for (unsigned int at = 0u; at < R2D_IMPORT_TEXTS; at += 1u)
    {
        platform_text_begun(texts[at], REDDO2D_FILE_BYTES, platform_place_g_skeleton_owner, PLATFORM_TIER_MOVABLE);
    }
    const int whole = r2d_import_done(r2d, &import, opened);
    for (unsigned int at = R2D_IMPORT_TEXTS; at > 0u; at -= 1u)
    {
        platform_text_ended(texts[at - 1u]);
    }
    if (import.bytes != NULL)
    {
        g_platform_guard->buf_release(import.bytes, g_r2d_owner);
    }
    return whole;
}

int r2d_import_files(const R2dCfg *args)
{
    char first[PATH_MAX_LEN] = {'\0'};
    char opened[PATH_MAX_LEN];
    int whole = 1;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        whole = r2d_import_file(args->r2d, args->words[at], opened) && whole;
        if (first[0] == '\0')
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first, .src = opened,
                       .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = opened, .cap = PATH_MAX_LEN) + 1u);
        }
    }
    cli_files_explorer_refresh();
    return ((first[0] == '\0') || r2d_file_opened(&(R2dCfg){.r2d = args->r2d, .text = first})) && whole;
}
