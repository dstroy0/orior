// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_file.c: a file as a stream, over the calls of the system that platform_windows.c and platform_posix.c give.
// A file written goes through a line of MMgr over its buffer, and the line passes the buffer to the system as it fills.
// A file read holds the bytes of its last read in the same buffer. Each call answers as the call of the C library that
// its comment in platform.h names
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform_internal.h"

// a text file writes a line's end as two bytes on Windows, and on no other system, as the C library does
#if defined(_WIN32)
#define PLATFORM_FILE_TEXT_ENDS 1
#else
#define PLATFORM_FILE_TEXT_ENDS 0
#endif

// the bytes of the line passed to the system, each line's end of a text file as two bytes: 1 where every byte went
static int platform_file_passed(void *context, const char *bytes, embed_word size)
{
    PlatformFile *const file = (PlatformFile *)context;
    embed_word from = 0u;
    int went = 1;
    for (embed_word at = 0u; went && (file->text != 0) && (at < size); at += 1u)
    {
        if (bytes[at] == '\n')
        {
            const unsigned long long piece = (unsigned long long)(at - from);
            went = (platform_stream_put(file->handle, bytes + from, piece) == piece) &&
                   (platform_stream_put(file->handle, "\r\n", 2ULL) == 2ULL);
            from = at + 1u;
        }
    }
    const unsigned long long rest = (unsigned long long)(size - from);
    went = went && (platform_stream_put(file->handle, bytes + from, rest) == rest);
    file->failed = file->failed || !went;
    return went;
}

// the line of a file written, over its buffer
static VerbaLinea platform_file_written_line(PlatformFile *file)
{
    return (VerbaLinea){file->buffer, EMBED_SIZEOF(file->buffer), 0u, platform_file_passed, file, 0u};
}

// A file on `handle` in a cell of the pool, of `type` as platform_stream_opened takes it, its bytes as they are where
// `binary` is 1. A file for update opens as a file written, except for an r, which opens as a file read. The answer
// is EMBED_NULL where the pool cannot meet the cell, and the handle stays open then
static PlatformFile *platform_file_over(unsigned long long handle, int type, int binary)
{
    // A file stays open across its holder's calls until platform_file_close, as a log does for a whole run. The file
    // thus goes on the persistent tier
    PlatformFile *const file = (PlatformFile *)platform_cell_taken(
        EMBED_SIZEOF(PlatformFile), (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (file == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    file->handle = handle;
    file->update = (type >= PLATFORM_STREAM_UPDATE) ? 1 : 0;
    file->writing = ((type != 0) && (type != PLATFORM_STREAM_UPDATE)) ? 1 : 0;
    file->text = ((binary == 0) && (PLATFORM_FILE_TEXT_ENDS != 0)) ? 1 : 0;
    file->failed = 0;
    file->ended = 0;
    file->held = 0u;
    file->taken = 0u;
    file->through = EMBED_NULL;
    // A file read holds a line of one byte, with room for the terminator alone. A write to it fills the line, and
    // platform_file_failed then answers 1, as ferror does after a write to a file that the C library reads
    file->line = (file->writing != 0) ? platform_file_written_line(file)
                                      : mmgr_line_over(file->refused, EMBED_SIZEOF(file->refused));
    return file;
}

// A file for update turned to a file written. The bytes of its buffer that the program has not taken go back to the
// system's place. The line then writes over the buffer
static void platform_file_turned_to_write(PlatformFile *file)
{
    if ((file->update == 0) || (file->writing != 0))
    {
        return;
    }
    // Explicit cast takes a count of at max the buffer's bytes
    const long long unread = (long long)(file->held - file->taken);
    if ((unread != 0LL) && (platform_stream_placed(file->handle, -unread, 1) < 0))
    {
        file->failed = 1;
    }
    file->held = 0u;
    file->taken = 0u;
    file->ended = 0;
    file->writing = 1;
    file->line = platform_file_written_line(file);
}

// A file for update turned to a file read: the line passes its bytes to the system, and the buffer then holds reads
static void platform_file_turned_to_read(PlatformFile *file)
{
    if ((file->update == 0) || (file->writing == 0))
    {
        return;
    }
    if ((file->line.at != 0u) && !mmgr_line_flush(&file->line))
    {
        file->failed = 1;
    }
    file->writing = 0;
    file->held = 0u;
    file->taken = 0u;
    file->line = mmgr_line_over(file->refused, EMBED_SIZEOF(file->refused));
}

PlatformFile *platform_file_open(const char *path, const char *mode)
{
    const int type = (mode[0] == 'r') ? 0 : ((mode[0] == 'w') ? 1 : ((mode[0] == 'a') ? 2 : -1));
    // a + and a b follow the letter in either order, each at most once, and the mode ends after them
    int update = 0;
    int binary = 0;
    embed_word at = (type >= 0) ? 1u : 0u;
    while ((type >= 0) && (at < 3u) && ((mode[at] == '+') || (mode[at] == 'b')))
    {
        const int plus = mode[at] == '+';
        if ((plus && (update != 0)) || (!plus && (binary != 0)))
        {
            return EMBED_NULL;
        }
        update = plus ? 1 : update;
        binary = plus ? binary : 1;
        at += 1u;
    }
    if ((type < 0) || (mode[at] != '\0'))
    {
        return EMBED_NULL;
    }
    const int opened = (update != 0) ? (type + PLATFORM_STREAM_UPDATE) : type;
    const unsigned long long handle = platform_stream_opened(path, opened);
    if (handle == 0ULL)
    {
        return EMBED_NULL;
    }
    // a file written after its end tells its end before the first write, as the C library places it
    if ((type == 2) && (platform_stream_placed(handle, 0LL, 2) < 0))
    {
        (void)platform_stream_shut(handle);
        return EMBED_NULL;
    }
    PlatformFile *const file = platform_file_over(handle, opened, binary);
    if (file == EMBED_NULL)
    {
        (void)platform_stream_shut(handle);
    }
    return file;
}

PlatformFile *platform_file_input(int binary)
{
    const unsigned long long handle = platform_stream_input();
    return (handle == 0ULL) ? EMBED_NULL : platform_file_over(handle, 0, binary);
}

// the file of the output stream, one for the process, and 1 once it holds its line
static PlatformFile s_output_file;
static int s_output_open;

PlatformFile *platform_file_output(void)
{
    if (s_output_open == 0)
    {
        s_output_file.writing = 1;
        s_output_file.through = platform_line_out();
        s_output_open = 1;
    }
    return &s_output_file;
}

int platform_file_flush(PlatformFile *file)
{
    if (file->through != EMBED_NULL)
    {
        platform_line_flushed();
        return 0;
    }
    if ((file->writing != 0) && (file->line.at != 0u) && !mmgr_line_flush(&file->line))
    {
        file->failed = 1;
    }
    return (platform_file_failed(file) != 0) ? PLATFORM_FILE_END : 0;
}

int platform_file_close(PlatformFile *file)
{
    if (file == EMBED_NULL)
    {
        return PLATFORM_FILE_END;
    }
    int answer = (file->writing != 0) ? platform_file_flush(file) : 0;
    // the file of the output stream is the process's, and stays with its stream
    if (file->through != EMBED_NULL)
    {
        return answer;
    }
    if (!platform_stream_shut(file->handle))
    {
        answer = PLATFORM_FILE_END;
    }
    platform_cell_released(file, (unsigned int)platform_place_g_program_owner);
    return answer;
}

VerbaLinea *platform_file_line(PlatformFile *file)
{
    // each write goes through the line, and a file for update turns to a file written here
    platform_file_turned_to_write(file);
    return (file->through != EMBED_NULL) ? file->through : &file->line;
}

embed_word platform_file_write_items(const void *bytes, embed_word size, embed_word count, PlatformFile *file)
{
    if ((size == 0u) || (count == 0u))
    {
        return 0u;
    }
    const embed_word total = size * count;
    // Explicit cast reads the source as its bytes
    const embed_word taken = mmgr_line_put_n(platform_file_line(file), (const char *)bytes, total);
    if (taken < total)
    {
        file->failed = 1;
    }
    return taken / size;
}

int platform_file_text_put(const char *text, PlatformFile *file)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (platform_file_write_items(text, 1u, length, file) == length) ? 0 : PLATFORM_FILE_END;
}

int platform_file_char_put(int character, PlatformFile *file)
{
    // Explicit casts take the low byte of the character, as fputc writes it, and answer it as unsigned
    const char byte = (char)(unsigned char)character;
    return (platform_file_write_items(&byte, 1u, 1u, file) == 1u) ? (int)(unsigned char)character : PLATFORM_FILE_END;
}

// the buffer of a file read holds a byte that the program has not taken: 1, or 0 at the end of the file
static int platform_file_refilled(PlatformFile *file)
{
    // each read comes through here, and a file for update turns to a file read here
    platform_file_turned_to_read(file);
    if (file->taken < file->held)
    {
        return 1;
    }
    if ((file->ended != 0) || (file->failed != 0) || (file->writing != 0))
    {
        return 0;
    }
    // Explicit cast takes a count of at max the buffer's bytes
    const embed_word got = (embed_word)platform_stream_got(file->handle, file->buffer, EMBED_SIZEOF(file->buffer));
    file->held = got;
    file->taken = 0u;
    file->ended = (got == 0u) ? 1 : 0;
    return got != 0u;
}

// the next byte of a file read, a line's end of a text file as one byte, or PLATFORM_FILE_END at the end of the file
static int platform_file_byte(PlatformFile *file)
{
    if (!platform_file_refilled(file))
    {
        return PLATFORM_FILE_END;
    }
    // Explicit cast reads the byte as unsigned, as fgetc answers it
    const int byte = (int)(unsigned char)file->buffer[file->taken];
    file->taken += 1u;
    if ((file->text != 0) && (byte == '\r') && platform_file_refilled(file) && (file->buffer[file->taken] == '\n'))
    {
        file->taken += 1u;
        return '\n';
    }
    return byte;
}

int platform_file_char_get(PlatformFile *file)
{
    return platform_file_byte(file);
}

unsigned long long platform_file_mark(PlatformFile *file)
{
    // Explicit casts widen the two counts of the line to the width of the mark. The mark reads the line and writes
    // nothing. A file for update thus keeps its turn
    const VerbaLinea *const line = (file->through != EMBED_NULL) ? file->through : &file->line;
    return (unsigned long long)line->flushed + (unsigned long long)line->at;
}

int platform_file_written_since(PlatformFile *file, unsigned long long mark)
{
    // Explicit cast narrows a count of the bytes of one call, which an int holds as fprintf answers it
    return (platform_file_failed(file) != 0) ? -1 : (int)(platform_file_mark(file) - mark);
}

embed_word platform_file_read_items(void *out, embed_word size, embed_word count, PlatformFile *file)
{
    if ((size == 0u) || (count == 0u))
    {
        return 0u;
    }
    const embed_word total = size * count;
    // Explicit cast writes the destination as its bytes
    char *const into = (char *)out;
    embed_word got = 0u;
    while ((got < total) && (file->text == 0) && platform_file_refilled(file))
    {
        const embed_word left = file->held - file->taken;
        const embed_word piece = ((total - got) < left) ? (total - got) : left;
        (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into + got, .src = file->buffer + file->taken, .bytes = piece);
        file->taken += piece;
        got += piece;
    }
    while ((got < total) && (file->text != 0))
    {
        const int byte = platform_file_byte(file);
        if (byte == PLATFORM_FILE_END)
        {
            break;
        }
        // Explicit cast stores the byte that platform_file_byte read as unsigned
        into[got] = (char)byte;
        got += 1u;
    }
    return got / size;
}

char *platform_file_text_read(char *out, int capacity, PlatformFile *file)
{
    if (capacity <= 0)
    {
        return EMBED_NULL;
    }
    int byte = 0;
    int at = 0;
    // the line ends at the end of the file, and after its line break
    int more = 1;
    while (more && (at < (capacity - 1)))
    {
        byte = platform_file_byte(file);
        more = byte != PLATFORM_FILE_END;
        if (more)
        {
            // Explicit cast stores the byte that platform_file_byte read as unsigned
            out[at] = (char)byte;
            at += 1;
            more = byte != '\n';
        }
    }
    out[at] = '\0';
    return ((at == 0) && (byte == PLATFORM_FILE_END)) ? EMBED_NULL : out;
}

int platform_file_seek(PlatformFile *file, long long offset, int whence)
{
    long long distance = offset;
    if (file->writing != 0)
    {
        (void)platform_file_flush(file);
    }
    else
    {
        // the buffer holds bytes that the program has not taken. They lie after the place that the program sees
        // Explicit cast takes a count of at max the buffer's bytes
        distance -= (whence == 1) ? (long long)(file->held - file->taken) : 0LL;
        file->held = 0u;
        file->taken = 0u;
    }
    file->ended = 0;
    return (platform_stream_placed(file->handle, distance, whence) < 0) ? -1 : 0;
}

long long platform_file_tell(const PlatformFile *file)
{
    const long long place = platform_stream_placed(file->handle, 0LL, 1);
    if (place < 0)
    {
        return -1LL;
    }
    if (file->writing == 0)
    {
        // Explicit cast takes a count of at max the buffer's bytes
        return place - (long long)(file->held - file->taken);
    }
    // what the line holds and has not passed to the system, each line's end of a text file as two bytes
    long long pending = 0LL;
    for (embed_word at = 0u; at < file->line.at; at += 1u)
    {
        pending += ((file->text != 0) && (file->buffer[at] == '\n')) ? 2LL : 1LL;
    }
    return place + pending;
}

int platform_file_failed(const PlatformFile *file)
{
    // a write to a file read fills its line of one byte, and the line then holds its one byte
    const int refused = (file->writing == 0) && (file->through == EMBED_NULL) && (file->line.at != 0u);
    return ((file->failed != 0) || refused) ? 1 : 0;
}

int platform_file_ended(const PlatformFile *file)
{
    return file->ended;
}

// ---- the fields of a text or of a file ----

// the bytes that a field reads as whitespace, those that cellul.ws reads so
static const char s_field_spaces[] = " \t\n\v\f\r";

// the whitespace at the start of `text`, as a count of bytes
static embed_word platform_field_spaces(const char *text)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = s_field_spaces);
}

// The next run of the file in `fields->run`: the whitespace before it skipped, and the run up to the whitespace after
// it, or the end. 1, or 0 where the file ends before a run or the run does not fit
static int platform_field_run(PlatformFields *fields)
{
    int byte = platform_file_char_get(fields->file);
    // Each byte of a stream comes alone, and each one is a step of the skip. Explicit casts keep each byte that the
    // read gave, from 0 to 255, as a char for the class test
    while ((byte != PLATFORM_FILE_END) &&
           EMBED_CALL(cellul.ws, CatenaFinitaCfg, .src = (const char[1]){(char)byte}, .cap = 1u, .at = 0u))
    {
        byte = platform_file_char_get(fields->file);
    }
    embed_word length = 0u;
    while ((byte != PLATFORM_FILE_END) &&
           !EMBED_CALL(cellul.ws, CatenaFinitaCfg, .src = (const char[1]){(char)byte}, .cap = 1u, .at = 0u))
    {
        if (length == (PLATFORM_FIELD_BYTES - 1u))
        {
            return 0;
        }
        // Explicit cast keeps the byte that the read gave, from 0 to 255
        fields->run[length] = (char)byte;
        length += 1u;
        byte = platform_file_char_get(fields->file);
    }
    fields->run[length] = '\0';
    return length > 0u;
}

// The text that the next field reads: the place of the text after its whitespace, or the next run of the file.
// EMBED_NULL where a file has no next run
static const char *platform_field_next(PlatformFields *fields)
{
    if (fields->file != EMBED_NULL)
    {
        return platform_field_run(fields) ? fields->run : EMBED_NULL;
    }
    fields->at += platform_field_spaces(fields->at);
    return fields->at;
}

// The read of a field over the bytes from `begun` to `end`. A text goes on after them. A run of a file holds no byte
// after them. 1, or 0 where the read took no byte or left a byte of a run
static int platform_field_taken(PlatformFields *fields, const char *begun, const char *end)
{
    if (end == begun)
    {
        return 0;
    }
    if (fields->file != EMBED_NULL)
    {
        return *end == '\0';
    }
    fields->at = end;
    return 1;
}

int platform_fields_text(PlatformFields *fields, const char *text)
{
    fields->at = text;
    fields->file = EMBED_NULL;
    fields->run[0] = '\0';
    return 1;
}

int platform_fields_file(PlatformFields *fields, PlatformFile *file)
{
    fields->at = EMBED_NULL;
    fields->file = file;
    fields->run[0] = '\0';
    return 1;
}

int platform_field_word(PlatformFields *fields, char *word, embed_word room)
{
    const char *const begun = platform_field_next(fields);
    if (begun == EMBED_NULL)
    {
        return 0;
    }
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = begun,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_field_spaces);
    if ((length == 0u) || ((word != EMBED_NULL) && (length >= room)))
    {
        return 0;
    }
    if (word != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = word, .src = begun, .bytes = length);
        word[length] = '\0';
    }
    return platform_field_taken(fields, begun, begun + length);
}

// The next signed number of base 10, from `low` to `high`, in `*value`. 1, or 0 where none comes or it passes them
static int platform_field_signed(PlatformFields *fields, long long low, long long high, long long *value)
{
    const char *const begun = platform_field_next(fields);
    if (begun == EMBED_NULL)
    {
        return 0;
    }
    const char *end = begun;
    // Explicit cast takes the word of MMgr, which holds 64 bits on a host, as long long
    const long long read = (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = begun, .end = &end);
    if ((read < low) || (read > high))
    {
        return 0;
    }
    *value = read;
    return platform_field_taken(fields, begun, end);
}

// The next unsigned number of base `base`, at max `high`, in `*value`. A sign before it is no part of it. 1, or 0
// where none comes or it passes `high`
static int platform_field_unsigned(PlatformFields *fields, unsigned int base, unsigned long long high,
                                   unsigned long long *value)
{
    const char *const begun = platform_field_next(fields);
    if ((begun == EMBED_NULL) || (*begun == '-') || (*begun == '+'))
    {
        return 0;
    }
    const char *end = begun;
    const unsigned long long read =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = begun, .end = &end, .base = base);
    if (read > high)
    {
        return 0;
    }
    *value = read;
    return platform_field_taken(fields, begun, end);
}

int platform_field_i32(PlatformFields *fields, int *value)
{
    long long read = 0LL;
    const int got = platform_field_signed(fields, -2147483648LL, 2147483647LL, &read);
    if (got && (value != EMBED_NULL))
    {
        // Explicit cast narrows a number that the read bounds to the range of int
        *value = (int)read;
    }
    return got;
}

int platform_field_u32(PlatformFields *fields, unsigned int *value)
{
    unsigned long long read = 0ULL;
    const int got = platform_field_unsigned(fields, 10u, 0xFFFFFFFFULL, &read);
    if (got && (value != EMBED_NULL))
    {
        // Explicit cast narrows a number that the read bounds to 32 bits
        *value = (unsigned int)read;
    }
    return got;
}

int platform_field_i64(PlatformFields *fields, long long *value)
{
    long long read = 0LL;
    const int got = platform_field_signed(fields, -9223372036854775807LL - 1LL, 9223372036854775807LL, &read);
    if (got && (value != EMBED_NULL))
    {
        *value = read;
    }
    return got;
}

int platform_field_u64(PlatformFields *fields, unsigned long long *value)
{
    unsigned long long read = 0ULL;
    const int got = platform_field_unsigned(fields, 10u, ~0ULL, &read);
    if (got && (value != EMBED_NULL))
    {
        *value = read;
    }
    return got;
}

int platform_field_hex(PlatformFields *fields, unsigned int *value, unsigned int digits_most)
{
    if (digits_most == 0u)
    {
        unsigned long long read = 0ULL;
        const int got = platform_field_unsigned(fields, 16u, 0xFFFFFFFFULL, &read);
        if (got && (value != EMBED_NULL))
        {
            // Explicit cast narrows a number that the read bounds to 32 bits
            *value = (unsigned int)read;
        }
        return got;
    }
    // at max eight digits: the digits of the field, cut at the count, go to a text of their own
    const char *const begun = platform_field_next(fields);
    if ((begun == EMBED_NULL) || (digits_most > 8u))
    {
        return 0;
    }
    const embed_word length = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = begun, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "0123456789abcdefABCDEF");
    const embed_word taken = (length < digits_most) ? length : digits_most;
    char digits[9];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = begun, .bytes = taken);
    digits[taken] = '\0';
    // Explicit cast narrows at max eight digits of base 16, which 32 bits hold
    const unsigned int read =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = EMBED_NULL, .base = 16u);
    if ((taken > 0u) && (value != EMBED_NULL))
    {
        *value = read;
    }
    return platform_field_taken(fields, begun, begun + taken);
}

int platform_field_double(PlatformFields *fields, double *value)
{
    const char *const begun = platform_field_next(fields);
    if (begun == EMBED_NULL)
    {
        return 0;
    }
    const char *end = begun;
    const double read = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = begun, .end = &end);
    if ((end != begun) && (value != EMBED_NULL))
    {
        *value = read;
    }
    return platform_field_taken(fields, begun, end);
}

int platform_field_text(PlatformFields *fields, const char *text)
{
    const char *want = text;
    if (fields->file != EMBED_NULL)
    {
        // each word of the text is the next run of the file
        want += platform_field_spaces(want);
        while (*want != '\0')
        {
            const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = want,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_field_spaces);
            if (!platform_field_run(fields) ||
                (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = fields->run, .cap = PLATFORM_FIELD_BYTES) != length) ||
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = fields->run, .other = want, .bytes = length) != 0))
            {
                return 0;
            }
            want += length;
            want += platform_field_spaces(want);
        }
        return 1;
    }
    while (*want != '\0')
    {
        const embed_word spaces = platform_field_spaces(want);
        if (spaces > 0u)
        {
            // whitespace of the text matches any whitespace, or none
            want += spaces;
            fields->at += platform_field_spaces(fields->at);
            continue;
        }
        // the bytes of the text up to its next whitespace match the bytes that come
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = want,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_field_spaces);
        if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = fields->at, .cap = length) != length) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = fields->at, .other = want, .bytes = length) != 0))
        {
            return 0;
        }
        want += length;
        fields->at += length;
    }
    return 1;
}

int platform_fields_ended(const PlatformFields *fields)
{
    return (fields->file == EMBED_NULL) && (*fields->at == '\0');
}
