// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_binary.c: the reads of the values of the binary of Spine, and the writes of the JSON (spine_binary_internal.h).
// Each element of a list takes a byte of the file at least. Thus one cell of as many elements as the file has bytes
// holds every list
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_binary_internal.h"

// the bytes of the hash at the start of a file of version 4.0 and later
#define SPINE_HASH_BYTES 8u

// the bytes of an int of 7 bits in each byte, at most
#define SPINE_COUNT_BYTES 5u

// The fewest and the most significant digits of a number of the JSON. A float reads back whole from 9 digits
#define SPINE_DIGITS_LEAST 6u
#define SPINE_DIGITS_MOST 9u

// the bytes of a number of the JSON at most, with its end
#define SPINE_DIGITS_BYTES 48u

// the passes of the read over the file
#define SPINE_PASSES 2u

void spine_binary_refused(SpineBinary *binary, embed_bool refused, unsigned int answer)
{
    const embed_bool first = refused && (binary->answer == REDDO2D_READ);
    binary->refused_at = first ? binary->at : binary->refused_at;
    binary->answer = first ? answer : binary->answer;
}

unsigned int spine_binary_byte(SpineBinary *binary)
{
    spine_binary_refused(binary, binary->at >= binary->length, REDDO2D_UNREAD);
    if (binary->answer != REDDO2D_READ)
    {
        return 0u;
    }
    const unsigned int value = binary->bytes[binary->at];
    binary->at += 1u;
    return value;
}

embed_bool spine_binary_truth(SpineBinary *binary)
{
    return spine_binary_byte(binary) != 0u;
}

unsigned int spine_binary_word(SpineBinary *binary)
{
    unsigned int value = 0u;
    for (unsigned int at = 0u; at < sizeof(value); at += 1u)
    {
        value = (value << 8u) | spine_binary_byte(binary);
    }
    return value;
}

double spine_binary_float(SpineBinary *binary)
{
    const unsigned int bits = spine_binary_word(binary);
    // the exponent of an infinity and of a NaN has each bit set
    if ((bits & 0x7f800000u) == 0x7f800000u)
    {
        spine_binary_refused(binary, EMBED_TRUE, REDDO2D_RANGE);
        return 0.0;
    }
    float value = 0.0f;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &value, .src = &bits, .bytes = sizeof(value));
    return (double)value;
}

unsigned int spine_binary_count(SpineBinary *binary)
{
    unsigned int value = 0u;
    unsigned int byte = 0x80u;
    for (unsigned int at = 0u; (at < SPINE_COUNT_BYTES) && ((byte & 0x80u) != 0u); at += 1u)
    {
        byte = spine_binary_byte(binary);
        // the last byte gives 4 bits, and the shift drops the bits above them
        value |= (byte & 0x7fu) << (7u * at);
    }
    return value;
}

embed_i32 spine_binary_signed(SpineBinary *binary)
{
    const unsigned int value = spine_binary_count(binary);
    // the bits of the unsigned int are the bits of the int of two's complement that the file holds
    return (embed_i32)((value >> 1u) ^ (0u - (value & 1u)));
}

unsigned int spine_binary_text(SpineBinary *binary)
{
    const unsigned int place = binary->at;
    const unsigned int count = spine_binary_count(binary);
    // the count of a text is one more than its bytes, and 0 is no text
    const unsigned int bytes = (count == 0u) ? 0u : (count - 1u);
    spine_binary_refused(binary, bytes > (binary->length - binary->at), REDDO2D_UNREAD);
    binary->at += (binary->answer == REDDO2D_READ) ? bytes : 0u;
    return (binary->answer == REDDO2D_READ) ? place : 0u;
}

unsigned int spine_binary_reference(SpineBinary *binary)
{
    if (binary->version < SPINE_VERSION(3u, 8u))
    {
        const unsigned int place = spine_binary_text(binary);
        return spine_binary_held(binary, place) ? place : 0u;
    }
    const unsigned int index = spine_binary_count(binary);
    return (index == 0u) ? 0u : spine_binary_found(binary, SPINE_LIST_STRINGS, index - 1u);
}

embed_bool spine_binary_held(const SpineBinary *binary, unsigned int place)
{
    // the count of a text of no byte is 1 and of no text 0, each in one byte
    return (place == SPINE_PLACE_DEFAULT) || ((place != 0u) && (binary->bytes[place] > 1u));
}

void spine_binary_grown(SpineBinary *binary, unsigned int list, unsigned int count)
{
    spine_binary_refused(binary, count > (binary->length - binary->used), REDDO2D_UNREAD);
    if (binary->answer != REDDO2D_READ)
    {
        return;
    }
    binary->starts[list] = (binary->counts[list] == 0u) ? binary->used : binary->starts[list];
    binary->counts[list] += count;
    binary->used += count;
}

void spine_binary_listed(SpineBinary *binary, unsigned int list, unsigned int index, unsigned int place)
{
    if ((binary->answer == REDDO2D_READ) && (index < binary->counts[list]))
    {
        binary->places[binary->starts[list] + index] = place;
    }
}

unsigned int spine_binary_found(SpineBinary *binary, unsigned int list, unsigned int index)
{
    spine_binary_refused(binary, index >= binary->counts[list], REDDO2D_RANGE);
    return (binary->answer == REDDO2D_READ) ? binary->places[binary->starts[list] + index] : 0u;
}

// the comma before the next member or element, where another comes before it in its bracket
static void binary_parted(SpineBinary *binary)
{
    mmgr_line_put(binary->out, binary->first ? "" : ",");
    binary->first = EMBED_FALSE;
}

// the start of the member `name`, or of an element where `name` is NULL
static void binary_member(SpineBinary *binary, const char *name)
{
    binary_parted(binary);
    if (name != NULL)
    {
        mmgr_line_ch(binary->out, '"');
        mmgr_line_put(binary->out, name);
        mmgr_line_put(binary->out, "\":");
    }
}

// The text at `place` of the file put in double quotes. A quote, a backslash and a control byte go out as escapes
static void binary_quoted(SpineBinary *binary, unsigned int place)
{
    // the bytes that a JSON text does not hold as they are, but the zero, which ends each run
    static const char s_escaped[] = "\"\\\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f\x10\x11\x12\x13"
                                    "\x14\x15\x16\x17\x18\x19\x1a\x1b\x1c\x1d\x1e\x1f";
    mmgr_line_ch(binary->out, '"');
    if (place == SPINE_PLACE_DEFAULT)
    {
        mmgr_line_put(binary->out, "default");
    }
    else if (place != 0u)
    {
        const unsigned int kept = binary->at;
        binary->at = place;
        const unsigned int count = spine_binary_count(binary);
        // a char holds each byte of the file, and the read of the text left its end inside the file
        const char *text = (const char *)&binary->bytes[binary->at];
        size_t left = (count == 0u) ? 0u : (count - 1u);
        while (left != 0u)
        {
            const size_t run =
                EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = left, .other = s_escaped);
            (void)mmgr_line_put_n(binary->out, text, run);
            if (run < left)
            {
                mmgr_line_put(binary->out, "\\u");
                // the byte widens with no sign
                mmgr_line_hex(binary->out, (unsigned char)text[run], 4u);
            }
            const size_t taken = (run < left) ? (run + 1u) : run;
            text += taken;
            left -= taken;
        }
        binary->at = kept;
    }
    mmgr_line_ch(binary->out, '"');
}

void spine_binary_opened(SpineBinary *binary, const char *name, char bracket)
{
    binary_member(binary, name);
    mmgr_line_ch(binary->out, bracket);
    binary->first = EMBED_TRUE;
}

void spine_binary_closed(SpineBinary *binary, char bracket)
{
    mmgr_line_ch(binary->out, bracket);
    binary->first = EMBED_FALSE;
}

void spine_binary_opened_at(SpineBinary *binary, unsigned int place, char bracket)
{
    binary_parted(binary);
    binary_quoted(binary, place);
    mmgr_line_ch(binary->out, ':');
    mmgr_line_ch(binary->out, bracket);
    binary->first = EMBED_TRUE;
}

void spine_binary_number_put(SpineBinary *binary, const char *name, double value)
{
    char digits[SPINE_DIGITS_BYTES];
    embed_bool whole = EMBED_FALSE;
    // the fewest digits that read back as the same float, as the JSON of Spine gives a number
    for (unsigned int count = SPINE_DIGITS_LEAST; !whole && (count <= SPINE_DIGITS_MOST); count += 1u)
    {
        VerbaLinea line = mmgr_line_over(digits, sizeof(digits));
        mmgr_line_general(&line, value, count, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&line);
        const char *end = NULL;
        // each value of the file is a float, and so the narrow of the read is the test of the digits
        whole = (float)EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = digits, .end = &end) == (float)value;
    }
    binary_member(binary, name);
    mmgr_line_put(binary->out, digits);
}

void spine_binary_truth_put(SpineBinary *binary, const char *name, embed_bool value)
{
    binary_member(binary, name);
    mmgr_line_put(binary->out, value ? "true" : "false");
}

void spine_binary_word_put(SpineBinary *binary, const char *name, const char *word)
{
    binary_member(binary, name);
    mmgr_line_ch(binary->out, '"');
    mmgr_line_put(binary->out, word);
    mmgr_line_ch(binary->out, '"');
}

void spine_binary_code_put(SpineBinary *binary, const char *name, const char *const *words, unsigned int count,
                           unsigned int code)
{
    spine_binary_refused(binary, code >= count, REDDO2D_UNKNOWN);
    spine_binary_word_put(binary, name, (code < count) ? words[code] : "");
}

void spine_binary_text_put(SpineBinary *binary, const char *name, unsigned int place)
{
    binary_member(binary, name);
    binary_quoted(binary, place);
}

void spine_binary_color_put(SpineBinary *binary, const char *name, unsigned int value, unsigned int digits,
                            unsigned int fallback)
{
    if (value == fallback)
    {
        return;
    }
    binary_member(binary, name);
    mmgr_line_ch(binary->out, '"');
    mmgr_line_hex(binary->out, value, digits);
    mmgr_line_ch(binary->out, '"');
}

void spine_binary_float_put(SpineBinary *binary, const char *name, double fallback)
{
    const double value = spine_binary_float(binary);
    if (value != fallback)
    {
        spine_binary_number_put(binary, name, value);
    }
}

void spine_binary_floats_put(SpineBinary *binary, const char *name, unsigned int count)
{
    spine_binary_opened(binary, name, '[');
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_number_put(binary, NULL, spine_binary_float(binary));
    }
    spine_binary_closed(binary, ']');
}

void spine_binary_mark_put(SpineBinary *binary, const char *name, embed_bool value, embed_bool fallback)
{
    // a truth of the platform is any value but 0
    if ((value != 0) != (fallback != 0))
    {
        spine_binary_truth_put(binary, name, value);
    }
}

// the digits of a version, and the blanks of a JSON
static const char s_version_digits[] = "0123456789";
static const char s_blanks[] = " \t\r\n";

// The number of the one or two digits at the terminated `text`, and their count into `digits`. The answer is
// SPINE_VERSION_NONE where no digit or more than two are there
#define SPINE_VERSION_NONE 100u
static unsigned int binary_digits(const char *text, size_t *digits)
{
    // the read of a number skips a blank and takes a sign, and so the span of the digits comes first
    *digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = 3u, .other = s_version_digits);
    // two digits are far inside an unsigned int
    return ((*digits == 1u) || (*digits == 2u)) ? (unsigned int)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = text)
                                                : SPINE_VERSION_NONE;
}

// The version of the text whose count is the byte at `at`, 0 where no version from the major version `first` to `last`
// is there. The count is one more than the bytes, and a version takes 3 bytes at least: a digit, a dot and a digit
static unsigned int binary_version_at(const unsigned char *bytes, unsigned int length, unsigned int at,
                                      unsigned int first, unsigned int last)
{
    if ((at >= length) || (bytes[at] < 4u) || (bytes[at] >= 0x80u) || ((bytes[at] - 1u) > (length - at - 1u)))
    {
        return 0u;
    }
    // a count below 0x80 is 126 bytes at most
    char text[128];
    const unsigned int count = bytes[at] - 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = &bytes[at + 1u], .bytes = count);
    text[count] = '\0';
    size_t digits = 0u;
    const unsigned int major = binary_digits(text, &digits);
    if ((major < first) || (major > last) || (text[digits] != '.'))
    {
        return 0u;
    }
    const char *const second = &text[digits + 1u];
    const unsigned int minor = binary_digits(second, &digits);
    // a version goes on with a dot or with the mark of a beta, or it ends
    const embed_bool ends = (second[digits] == '.') || (second[digits] == '-') || (second[digits] == '\0');
    return ((minor < SPINE_VERSION_NONE) && ends) ? SPINE_VERSION(major, minor) : 0u;
}

// Whether the file begins as a JSON does: a bracket and then a quote, with blanks around the bracket
static embed_bool binary_is_json(const unsigned char *bytes, unsigned int length)
{
    // a char holds each byte of the file
    const char *const text = (const char *)bytes;
    const size_t bracket = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = s_blanks);
    if ((bracket >= length) || (text[bracket] != '{'))
    {
        return EMBED_FALSE;
    }
    const size_t from = bracket + 1u;
    const size_t quote =
        from + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + from, .cap = length - from, .other = s_blanks);
    return (quote < length) && (text[quote] == '"');
}

unsigned int spine_binary_version(const unsigned char *bytes, unsigned int length)
{
    // From version 4.0 the hash is SPINE_HASH_BYTES bytes, which can have any value. Thus its version comes before the
    // test of a JSON. Up to version 3.8 the hash is a text of fewer than 127 bytes, which holds no quote
    const unsigned int late = binary_version_at(bytes, length, SPINE_HASH_BYTES, 4u, SPINE_VERSION_NONE - 1u);
    if ((late != 0u) || (length == 0u) || (bytes[0] >= 0x80u) || binary_is_json(bytes, length))
    {
        return late;
    }
    return binary_version_at(bytes, length, (bytes[0] == 0u) ? 1u : bytes[0], 3u, 3u);
}

// The next text put as the member `name`, where it has a byte. The answer is its place, 0 where it has none
static unsigned int binary_held_put(SpineBinary *binary, const char *name)
{
    const unsigned int place = spine_binary_text(binary);
    if (!spine_binary_held(binary, place))
    {
        return 0u;
    }
    spine_binary_text_put(binary, name, place);
    return place;
}

// The head `skeleton` of the JSON, and the table of texts after it
static void binary_head_put(SpineBinary *binary)
{
    spine_binary_opened(binary, "skeleton", '{');
    if (binary->version < SPINE_VERSION(4u, 0u))
    {
        (void)spine_binary_text(binary);
    }
    else
    {
        binary->at += SPINE_HASH_BYTES;
    }
    spine_binary_text_put(binary, "spine", spine_binary_text(binary));
    if (binary->version >= SPINE_VERSION(3u, 8u))
    {
        spine_binary_float_put(binary, "x", 0.0);
        spine_binary_float_put(binary, "y", 0.0);
    }
    spine_binary_float_put(binary, "width", 0.0);
    spine_binary_float_put(binary, "height", 0.0);
    if (binary->version >= SPINE_VERSION(4u, 2u))
    {
        spine_binary_float_put(binary, "referenceScale", 100.0);
    }
    binary->extra = spine_binary_truth(binary);
    if (binary->extra)
    {
        spine_binary_float_put(binary, "fps", 30.0);
        binary->images = binary_held_put(binary, "images");
    }
    if (binary->extra && (binary->version >= SPINE_VERSION(3u, 7u)))
    {
        (void)binary_held_put(binary, "audio");
    }
    spine_binary_closed(binary, '}');
    const unsigned int count = (binary->version >= SPINE_VERSION(3u, 8u)) ? spine_binary_count(binary) : 0u;
    spine_binary_grown(binary, SPINE_LIST_STRINGS, count);
    for (unsigned int at = 0u; (binary->answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        spine_binary_listed(binary, SPINE_LIST_STRINGS, at, spine_binary_text(binary));
    }
}

// The text `images` of the head of the refused read `binary` put into `images_out` of the call. It stays empty for a
// head with none, for a text past its room, and for a text that the import of a JSON refuses
static void binary_images_kept(const Reddo2dSpineCfg *args, SpineBinary *binary)
{
    if (binary->images == 0u)
    {
        return;
    }
    binary->at = binary->images;
    binary->answer = REDDO2D_READ;
    // the text has a byte at least, and its count is one more than its bytes
    const unsigned int length = spine_binary_count(binary) - 1u;
    // a char holds each byte of the file, and the read of the text left its end inside the file
    const char *const text = (const char *)&binary->bytes[binary->at];
    static const char s_refused[] = "\"\r\n";
    const size_t read = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length, .other = s_refused);
    if ((read == length) && (length < REDDO2D_CHAIN_BYTES))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->images_out, .src = text, .bytes = length);
        args->images_out[length] = '\0';
    }
}

unsigned int spine_binary_written(const Reddo2dSpineCfg *args, PlatformText *json)
{
    // the bytes of the file read with no sign, which each char of the text holds the same
    const unsigned char *const bytes = (const unsigned char *)(const void *)args->text;
    const unsigned int given = spine_binary_version(bytes, args->length);
    if (given < SPINE_VERSION_FIRST)
    {
        return REDDO2D_UNKNOWN;
    }
    // a version after the last one takes the shape of the last one, and the read of its JSON puts the note
    const unsigned int version = (given > SPINE_VERSION_LAST) ? SPINE_VERSION_LAST : given;
    // a file is below REDDO2D_FILE_BYTES, and so the bytes of a list of its length fit a size
    const size_t room = (size_t)args->length * sizeof(unsigned int);
    unsigned int *const places = g_platform_guard->temporary_buf_alloc(room, args->owner);
    if (places == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = places, .val = 0u, .bytes = room);
    unsigned int answer = REDDO2D_READ;
    // A linked mesh names its skin by the place of that skin, which can come later in the file. The first pass fills
    // the lists, and the second pass writes the JSON again with every name
    for (unsigned int pass = 0u; (answer == REDDO2D_READ) && (pass < SPINE_PASSES); pass += 1u)
    {
        platform_text_cut(json, 0ULL);
        SpineBinary binary;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &binary, .val = 0u, .bytes = sizeof(binary));
        binary.bytes = bytes;
        binary.length = args->length;
        binary.version = version;
        binary.out = &json->line;
        binary.first = EMBED_TRUE;
        binary.places = places;
        binary.answer = REDDO2D_READ;
        spine_binary_opened(&binary, NULL, '{');
        binary_head_put(&binary);
        spine_binary_records_put(&binary);
        spine_binary_skins_put(&binary);
        spine_binary_events_put(&binary);
        spine_binary_animations_put(&binary);
        spine_binary_closed(&binary, '}');
        answer = binary.answer;
        if ((answer != REDDO2D_READ) && (args->byte_out != NULL))
        {
            *args->byte_out = binary.refused_at;
        }
        if ((answer != REDDO2D_READ) && (args->images_out != NULL))
        {
            binary_images_kept(args, &binary);
        }
    }
    g_platform_guard->buf_release(places, args->owner);
    // the line of a text past its bound fills, and its bytes are then not whole
    return ((answer == REDDO2D_READ) && !mmgr_line_ok(&json->line)) ? REDDO2D_TOO_LARGE : answer;
}
