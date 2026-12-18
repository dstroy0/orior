// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gamepad.c: the mappings of pads and the fold of a raw state to the standard pad (gamepad.h). A line of a mapping
// goes field by field, each found by a jump to its comma. The names of the fields are a table in the order of their
// bytes, which a binary search finds. The mappings sort once through the sort of the decoder. Its scratch is a cell
// of the temporary tier, as for the regions of an atlas (atlas.c in includes/reddo/reddo2d)
#include "gamepad.h"
#include "../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the hex digits of a GUID and their count, the blanks at the ends of a field, and the most bytes of a field
static const char s_hex[] = "0123456789abcdefABCDEF";
#define GAMEPAD_GUID_DIGITS 32u
static const char s_blanks[] = " \t\r";
#define GAMEPAD_FIELD_BYTES 32u

// A field of SDL that the standard pad has: its name, 1 for an axis, and its place among the buttons or the axes
typedef struct
{
    const char *name;
    unsigned int axis;
    unsigned int place;
} GamepadField;

// the fields in the order of their bytes
#define GAMEPAD_FIELDS 21u
static const GamepadField s_fields[GAMEPAD_FIELDS] = {
    {"a", 0u, GUI_GAMEPAD_SOUTH},
    {"b", 0u, GUI_GAMEPAD_EAST},
    {"back", 0u, GUI_GAMEPAD_BACK},
    {"dpdown", 0u, GUI_GAMEPAD_DOWN},
    {"dpleft", 0u, GUI_GAMEPAD_LEFT},
    {"dpright", 0u, GUI_GAMEPAD_RIGHT},
    {"dpup", 0u, GUI_GAMEPAD_UP},
    {"guide", 0u, GUI_GAMEPAD_HOME},
    {"leftshoulder", 0u, GUI_GAMEPAD_LEFT_SHOULDER},
    {"leftstick", 0u, GUI_GAMEPAD_LEFT_STICK},
    {"lefttrigger", 0u, GUI_GAMEPAD_LEFT_TRIGGER},
    {"leftx", 1u, GUI_GAMEPAD_LEFT_X},
    {"lefty", 1u, GUI_GAMEPAD_LEFT_Y},
    {"rightshoulder", 0u, GUI_GAMEPAD_RIGHT_SHOULDER},
    {"rightstick", 0u, GUI_GAMEPAD_RIGHT_STICK},
    {"righttrigger", 0u, GUI_GAMEPAD_RIGHT_TRIGGER},
    {"rightx", 1u, GUI_GAMEPAD_RIGHT_X},
    {"righty", 1u, GUI_GAMEPAD_RIGHT_Y},
    {"start", 0u, GUI_GAMEPAD_START},
    {"x", 0u, GUI_GAMEPAD_WEST},
    {"y", 0u, GUI_GAMEPAD_NORTH},
};

// the order of the terminated `word` and the `length` bytes at `text`: the bytes first, then the shorter first
static int gamepad_order(const char *word, const char *text, unsigned int length)
{
    const size_t word_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = GAMEPAD_FIELD_BYTES);
    const size_t common = (word_length < length) ? word_length : length;
    // a compare gives its sign alone, which an int holds
    const int bytes =
        (common == 0u) ? 0 : (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = word, .other = text, .bytes = common);
    return (bytes != 0) ? bytes : ((word_length < length) ? -1 : ((word_length > length) ? 1 : 0));
}

// the field whose name is the `length` bytes at `text`, by a binary search, NULL where none has it
static const GamepadField *gamepad_field_found(const char *text, unsigned int length)
{
    unsigned int low = 0u;
    unsigned int high = GAMEPAD_FIELDS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = gamepad_order(s_fields[middle].name, text, length);
        if (order == 0)
        {
            return &s_fields[middle];
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return NULL;
}

unsigned int gui_gamepad_button_found(const GuiGamepadCfg *args)
{
    const GamepadField *const field = gamepad_field_found(args->text, args->length);
    return ((field == NULL) || (field->axis != 0u)) ? GUI_GAMEPAD_BUTTONS : field->place;
}

// The 16 bits of the GUID at the digit `at`, low byte first, as SDL writes them
static unsigned int gamepad_guid_word(const char *guid, unsigned int at)
{
    char digits[5] = {guid[at], guid[at + 1u], guid[at + 2u], guid[at + 3u], '\0'};
    // four hex digits are 16 bits, inside an unsigned int
    const unsigned int written =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = NULL, .base = 16u);
    return ((written & 0xffu) << 8u) | (written >> 8u);
}

// The raw control that the value of `length` bytes at `text` names into `source`. A `+` or a `-` names a half of an
// axis. Then `b`, `a` or `h` and a place name the control. The bits of a hat come after a dot. A `~` after an axis
// turns it the other way. The answer is 1, or 0 for a value that the syntax does not hold
static unsigned int gamepad_source_read(const char *text, unsigned int length, GuiGamepadSource *source)
{
    char field[GAMEPAD_FIELD_BYTES + 1u] = {0};
    if ((length == 0u) || (length > GAMEPAD_FIELD_BYTES))
    {
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = field, .src = text, .bytes = length);
    const unsigned int half = (field[0] == '+') || (field[0] == '-');
    const char *at = field + half;
    *source = (GuiGamepadSource){.part = (field[0] == '+')   ? GUI_GAMEPAD_ABOVE
                                         : (field[0] == '-') ? GUI_GAMEPAD_BELOW
                                                             : GUI_GAMEPAD_WHOLE};
    const char kind = *at;
    source->kind = (kind == 'b')   ? GUI_GAMEPAD_BUTTON
                   : (kind == 'a') ? GUI_GAMEPAD_AXIS
                   : (kind == 'h') ? GUI_GAMEPAD_HAT
                                   : GUI_GAMEPAD_NONE;
    const char *end = at + 1;
    const embed_word index = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at + 1, .end = &end, .base = 10u);
    const embed_word limit = (source->kind == GUI_GAMEPAD_BUTTON) ? GUI_GAMEPAD_RAW_BUTTONS
                             : (source->kind == GUI_GAMEPAD_AXIS) ? GUI_GAMEPAD_RAW_AXES
                                                                  : GUI_GAMEPAD_RAW_HATS;
    if ((source->kind == GUI_GAMEPAD_NONE) || (end == (at + 1)) || (index >= limit) ||
        ((half == 1u) && (source->kind != GUI_GAMEPAD_AXIS)))
    {
        return 0u;
    }
    // the place is below its limit, inside a byte
    source->index = (unsigned char)index;
    if (source->kind == GUI_GAMEPAD_HAT)
    {
        const char *bits_end = end;
        const embed_word bits = (*end == '.') ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = end + 1,
                                                           .end = &bits_end, .base = 10u)
                                              : 0u;
        // the bits of a hat are below 16, inside a byte
        source->part = (unsigned char)bits;
        end = bits_end;
        return ((bits != 0u) && (bits < 16u) && (*end == '\0')) ? 1u : 0u;
    }
    source->inverted = ((source->kind == GUI_GAMEPAD_AXIS) && (*end == '~')) ? 1u : 0u;
    end += source->inverted;
    return (*end == '\0') ? 1u : 0u;
}

// The field of `length` bytes at `text`, `name:value`, put in the mapping. The answer is GUI_GAMEPAD_READ,
// GUI_GAMEPAD_UNKNOWN, or GUI_GAMEPAD_OTHER for a platform that is not `platform`
static unsigned int gamepad_field_put(const GuiGamepadCfg *args, const char *text, unsigned int length,
                                      GuiGamepadMapping *mapping)
{
    const char *const colon = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = length, .byte = ':');
    if (colon == NULL)
    {
        return (length == 0u) ? GUI_GAMEPAD_READ : GUI_GAMEPAD_UNKNOWN;
    }
    // the colon lies inside the field
    const unsigned int name_length = (unsigned int)(colon - text);
    const char *const value = colon + 1;
    const unsigned int value_length = length - name_length - 1u;
    if (gamepad_order("platform", text, name_length) == 0)
    {
        const size_t platform =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->platform, .cap = GAMEPAD_FIELD_BYTES);
        return (gamepad_order(args->platform, value, value_length) == 0) && (platform != 0u) ? GUI_GAMEPAD_READ
                                                                                             : GUI_GAMEPAD_OTHER;
    }
    // a `+` or a `-` before the name of an axis names the half of the axis that the control drives
    const unsigned int half = (name_length > 1u) && ((text[0] == '+') || (text[0] == '-'));
    const GamepadField *const field = gamepad_field_found(text + half, name_length - half);
    if (field == NULL)
    {
        return GUI_GAMEPAD_READ;
    }
    GuiGamepadSource source;
    if ((gamepad_source_read(value, value_length, &source) == 0u) || ((half == 1u) && (field->axis == 0u)))
    {
        return GUI_GAMEPAD_UNKNOWN;
    }
    if (field->axis == 0u)
    {
        mapping->buttons[field->place] = source;
        return GUI_GAMEPAD_READ;
    }
    mapping->halves[field->place] = (half == 1u) ? 1u : mapping->halves[field->place];
    mapping->axes[field->place][((half == 1u) && (text[0] == '+')) ? 1u : 0u] = source;
    return GUI_GAMEPAD_READ;
}

unsigned int gui_gamepad_mapping_read(const GuiGamepadCfg *args)
{
    const char *const text = args->text;
    GuiGamepadMapping *const mapping = args->mapping_out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = mapping, .val = 0, .bytes = sizeof(*mapping));
    if ((args->length < GAMEPAD_GUID_DIGITS) ||
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = GAMEPAD_GUID_DIGITS, .other = s_hex) !=
         GAMEPAD_GUID_DIGITS))
    {
        return GUI_GAMEPAD_UNKNOWN;
    }
    // the GUID holds the bus and its check, then the vendor, the product and the version, each 16 bits apart
    mapping->vendor = gamepad_guid_word(text, 8u);
    mapping->product = gamepad_guid_word(text, 16u);
    mapping->version = gamepad_guid_word(text, 24u);
    unsigned int at = GAMEPAD_GUID_DIGITS;
    unsigned int field = 0u;
    unsigned int answer = GUI_GAMEPAD_READ;
    while ((answer == GUI_GAMEPAD_READ) && (at < args->length))
    {
        const char *const comma =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = args->length - at, .byte = ',');
        // the comma lies inside the line
        const unsigned int stop = (comma != NULL) ? (unsigned int)(comma - text) : args->length;
        const unsigned int front = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at,
                                                            .cap = stop - at, .other = s_blanks);
        const unsigned int back =
            ((at + front) == stop)
                ? 0u
                : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + at + front,
                                           .cap = stop - at - front, .other = s_blanks);
        // the GUID ends at the first comma, and the field after it is the name of the device, which the mapping does
        // not keep
        answer = ((field == 0u) && (stop != (at + front))) ? GUI_GAMEPAD_UNKNOWN : answer;
        answer = ((answer == GUI_GAMEPAD_READ) && (field > 1u))
                     ? gamepad_field_put(args, text + at + front, stop - at - front - back, mapping)
                     : answer;
        field += 1u;
        at = stop + 1u;
    }
    return answer;
}

// The next line of the file from `at`: its first byte and its length after the blanks round it, and the byte past its
// end into `next`. A comment is a line that begins with `#`
static unsigned int gamepad_line(const GuiGamepadCfg *args, unsigned int at, unsigned int *first, unsigned int *next)
{
    const char *const text = args->text;
    const char *const end =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = args->length - at, .byte = '\n');
    // the line end lies inside the file
    const unsigned int stop = (end != NULL) ? (unsigned int)(end - text) : args->length;
    const unsigned int front =
        (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = stop - at, .other = s_blanks);
    const unsigned int back =
        ((at + front) == stop) ? 0u
                               : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + at + front,
                                                          .cap = stop - at - front, .other = s_blanks);
    *first = at + front;
    *next = stop + 1u;
    const unsigned int length = stop - at - front - back;
    return ((length == 0u) || (text[at + front] == '#')) ? 0u : length;
}

unsigned int gui_gamepad_mappings_counted(const GuiGamepadCfg *args)
{
    unsigned int count = 0u;
    unsigned int at = 0u;
    while (at < args->length)
    {
        unsigned int first = 0u;
        count += (gamepad_line(args, at, &first, &at) != 0u) ? 1u : 0u;
    }
    return count;
}

// the order of two mappings: by vendor, by product, by version, then by line
static int gamepad_mapping_order(const void *left, const void *right)
{
    const GuiGamepadMapping *const one = (const GuiGamepadMapping *)left;
    const GuiGamepadMapping *const other = (const GuiGamepadMapping *)right;
    const unsigned int ones[4] = {one->vendor, one->product, one->version, one->line};
    const unsigned int others[4] = {other->vendor, other->product, other->version, other->line};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (ones[at] != others[at])
        {
            return (ones[at] < others[at]) ? -1 : 1;
        }
    }
    return 0;
}

unsigned int gui_gamepad_mappings_read(const GuiGamepadCfg *args)
{
    GuiGamepadMapping *const mappings = args->mappings;
    unsigned int count = 0u;
    unsigned int line = 0u;
    unsigned int at = 0u;
    *args->count_out = 0u;
    while (at < args->length)
    {
        unsigned int first = 0u;
        const unsigned int length = gamepad_line(args, at, &first, &at);
        line += 1u;
        if (length == 0u)
        {
            continue;
        }
        GuiGamepadMapping mapping;
        const unsigned int answer = EMBED_CALL(gui_gamepad_mapping_read, GuiGamepadCfg, .text = args->text + first,
                                               .length = length, .platform = args->platform, .mapping_out = &mapping);
        if (answer == GUI_GAMEPAD_UNKNOWN)
        {
            *args->line_out = line;
            return GUI_GAMEPAD_UNKNOWN;
        }
        if (answer == GUI_GAMEPAD_OTHER)
        {
            continue;
        }
        if (count >= args->room)
        {
            return GUI_GAMEPAD_FULL_TABLE;
        }
        mapping.line = line;
        mappings[count] = mapping;
        count += 1u;
    }
    if (count >= 2u)
    {
        void *const spare =
            g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(GuiGamepadMapping), args->owner);
        if (spare == NULL)
        {
            return GUI_GAMEPAD_NO_CELL;
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = mappings, .bytes = sizeof(GuiGamepadMapping), .scratch = spare,
                         .count = count, .order = gamepad_mapping_order);
        g_platform_guard->buf_release(spare, args->owner);
    }
    // the last line of each device stays, each in the place after the one before it
    unsigned int kept = 0u;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const GuiGamepadMapping *const next = (each + 1u < count) ? &mappings[each + 1u] : NULL;
        const unsigned int later = (next != NULL) && (next->vendor == mappings[each].vendor) &&
                                   (next->product == mappings[each].product) &&
                                   (next->version == mappings[each].version);
        if (later == 0u)
        {
            mappings[kept] = mappings[each];
            kept += 1u;
        }
    }
    *args->count_out = kept;
    return GUI_GAMEPAD_READ;
}

// the first place of the sorted mappings that does not go before `key`
static unsigned int gamepad_lower(const GuiGamepadCfg *args, const GuiGamepadMapping *key)
{
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int below = gamepad_mapping_order(&args->mappings_read[middle], key) < 0;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

const GuiGamepadMapping *gui_gamepad_mapping_found(const GuiGamepadCfg *args)
{
    GuiGamepadMapping key = {.vendor = args->vendor, .product = args->product, .version = args->version, .line = 0u};
    const GuiGamepadMapping *const mappings = args->mappings_read;
    unsigned int at = gamepad_lower(args, &key);
    if ((at < args->count) && (mappings[at].vendor == key.vendor) && (mappings[at].product == key.product) &&
        (mappings[at].version == key.version))
    {
        return &mappings[at];
    }
    key.version = 0u;
    at = gamepad_lower(args, &key);
    return ((at < args->count) && (mappings[at].vendor == key.vendor) && (mappings[at].product == key.product) &&
            (mappings[at].version == 0u))
               ? &mappings[at]
               : NULL;
}

// The value of the raw control from 0 to GUI_GAMEPAD_FULL. A button or a bit of a hat is full on or off. A whole
// axis runs from its least to its most, and a half of an axis from its middle out
static int gamepad_magnitude(const GuiGamepadSource *source, const GuiGamepadRaw *raw)
{
    if (source->kind == GUI_GAMEPAD_BUTTON)
    {
        return ((raw->buttons >> source->index) & 1u) ? GUI_GAMEPAD_FULL : 0;
    }
    if (source->kind == GUI_GAMEPAD_HAT)
    {
        return ((raw->hats[source->index] & source->part) != 0u) ? GUI_GAMEPAD_FULL : 0;
    }
    if (source->kind != GUI_GAMEPAD_AXIS)
    {
        return 0;
    }
    // an axis from -32768 to 32767 the other way is from -32767 to 32768, and its half from the middle is at most 32768
    const int axis = (source->inverted == 1u) ? (-1 - raw->axes[source->index]) : raw->axes[source->index];
    const int half =
        (source->part == GUI_GAMEPAD_ABOVE) ? axis : ((source->part == GUI_GAMEPAD_BELOW) ? (-1 - axis) : 0);
    const int value = (source->part == GUI_GAMEPAD_WHOLE) ? ((axis + 32768) / 2) : half;
    return (value < 0) ? 0 : ((value > GUI_GAMEPAD_FULL) ? GUI_GAMEPAD_FULL : value);
}

void gui_gamepad_mapped(const GuiGamepadCfg *args)
{
    const GuiGamepadMapping *const mapping = args->mapping;
    const GuiGamepadRaw *const raw = args->raw;
    GuiGamepadState *const state = args->state_out;
    for (unsigned int button = 0u; button < GUI_GAMEPAD_BUTTONS; button += 1u)
    {
        state->buttons[button] = gamepad_magnitude(&mapping->buttons[button], raw);
    }
    for (unsigned int axis = 0u; axis < GUI_GAMEPAD_AXES; axis += 1u)
    {
        const GuiGamepadSource *const sources = mapping->axes[axis];
        // a whole axis goes as it is, and a half of it, a button or a hat goes from the middle out
        const int whole =
            ((sources[0].kind == GUI_GAMEPAD_AXIS) && (sources[0].part == GUI_GAMEPAD_WHOLE))
                ? ((sources[0].inverted == 1u) ? (-1 - raw->axes[sources[0].index]) : raw->axes[sources[0].index])
                : ((2 * gamepad_magnitude(&sources[0], raw)) - GUI_GAMEPAD_FULL);
        const int split = gamepad_magnitude(&sources[1], raw) - gamepad_magnitude(&sources[0], raw);
        const int value = (mapping->halves[axis] == 1u) ? split : ((sources[0].kind == GUI_GAMEPAD_NONE) ? 0 : whole);
        state->axes[axis] =
            (value < -GUI_GAMEPAD_FULL) ? -GUI_GAMEPAD_FULL : ((value > GUI_GAMEPAD_FULL) ? GUI_GAMEPAD_FULL : value);
    }
}

void gui_gamepad_changed(const GuiGamepadCfg *args)
{
    const GuiGamepadState *const before = args->before;
    const GuiGamepadState *const state = args->state;
    for (unsigned int button = 0u; button < GUI_GAMEPAD_BUTTONS; button += 1u)
    {
        if (before->buttons[button] != state->buttons[button])
        {
            args->each(args->context, &(GuiInput){.type = GUI_INPUT_PAD_BUTTON,
                                                  .pad = args->pad,
                                                  .control = button,
                                                  .value = state->buttons[button]});
        }
    }
    for (unsigned int axis = 0u; axis < GUI_GAMEPAD_AXES; axis += 1u)
    {
        if (before->axes[axis] != state->axes[axis])
        {
            args->each(
                args->context,
                &(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = args->pad, .control = axis, .value = state->axes[axis]});
        }
    }
}
