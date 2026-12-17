// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// nvidia_read.c: the vendor's instruction set read: each CLASS with its opcode, its fields by name and its
// constant-bank operand
#include "../../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "read.h"

#include "../../../../../../includes/parsers/line_read.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int read_text_order(const char *left, const char *right, size_t cap)
{
    const size_t left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const size_t right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const size_t shorter = (left_length < right_length) ? left_length : right_length;
    const size_t reach = (shorter < cap) ? (shorter + 1u) : cap;
    const size_t differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

static const char *tables_past_spaces(const char *at)
{
    return at + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t");
}

// the characters of a name of the vendor's text: a list, a table, an operand or a choice
#define TABLES_NAME_CHARACTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_"

// the characters of a name that can hold a dot: a list, `F64.F16ONLY`, an operand, `dstfmt.srcfmt`, and a choice in a
// condition, `LODLC@LC.FDV`
#define TABLES_DOTTED_CHARACTERS "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_."

// What a line gave to a part of the reader. The line holds nothing of that part, the part read, or a part past a bound.
// A part past a bound refuses the text
typedef enum
{
    TABLES_LINE_NONE,
    TABLES_LINE_READ,
    TABLES_LINE_PAST
} TablesLineRead;

// `CLASS "<name>"` or `ALTERNATE CLASS "<name>"`: the name into `name`, `room` long. The line is no class head, a head
// read, or a head whose name passes `room`. An alternate class is a class of its own, with its own FORMAT, OPCODES
// and ENCODING
static TablesLineRead tables_class_head(const char *line, char *name, size_t room)
{
    const char *const head = (read_text_order(line, "ALTERNATE ", (size_t)(10u)) == 0) ? (line + 10) : line;
    if (read_text_order(head, "CLASS \"", (size_t)(7u)) != 0)
    {
        return TABLES_LINE_NONE;
    }
    const char *const end =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = head + 7, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
    if (end == NULL)
    {
        return TABLES_LINE_NONE;
    }
    // the quote that closes the name lies past the one that opens it
    const size_t length = (size_t)(end - (head + 7));
    if (length >= room)
    {
        return TABLES_LINE_PAST;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = head + 7, .bytes = length);
    name[length] = '\0';
    return TABLES_LINE_READ;
}

// The opcode of an OPCODES line, `<name> = 0b<bits>;`, the bits read as they are. The line holds no opcode, an opcode
// read, or more bits than an opcode holds
static TablesLineRead tables_opcode_read(const char *line, unsigned long long *opcode)
{
    const char *const at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = "0b", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (at == NULL)
    {
        return TABLES_LINE_NONE;
    }
    const size_t bits =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at + 2, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "01");
    if (bits > 64u)
    {
        return TABLES_LINE_PAST;
    }
    // each bit is a step of the value, the high bit first
    unsigned long long value = 0ULL;
    for (size_t bit = 0u; bit < bits; bit += 1u)
    {
        value = (value << 1u) | (unsigned long long)(at[2u + bit] - '0');
    }
    *opcode = value;
    return TABLES_LINE_READ;
}

// The commas in the `length` bytes at `from`. The walk jumps from one comma to the next
static unsigned int tables_commas(const char *from, size_t length)
{
    unsigned int commas = 0u;
    const char *const end = from + length;
    for (const char *comma = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = from, .cap = length, .byte = ',');
         comma != NULL; comma = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = comma + 1,
                                           .cap = (size_t)(end - (comma + 1)), .byte = ','))
    {
        commas += 1u;
    }
    return commas;
}

// The fields that an ENCODING line names on the left of its equals sign: one, and one more for each comma. 0 where
// the line names no field
static unsigned int tables_line_fields(const char *line)
{
    const char *const equals =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '=');
    if ((equals == NULL) || !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .other = "BITS_", .ci = EMBED_FALSE))
    {
        return 0u;
    }
    // the equals sign lies inside the line, past its start
    return 1u + tables_commas(line, (size_t)(equals - line));
}

// One field, `BITS_<n>_<hi>_<lo>..._<name>`, the bytes from `part` to `part_end`, that writes from the `length`
// bytes at `operand`, into `field`. The part is no field, a field read, or a field past a bound. Its runs, its name,
// its operand and the call of its operand each have a room. A field past one passes a bound. A width that is not the
// width of its runs also passes a bound. A field of no bits, `BITS_0_Sb`, writes nothing and is no field
static TablesLineRead tables_field_line(const char *part, const char *part_end, const char *operand, size_t length,
                                        TablesField *field)
{
    // the end of the part lies past its start
    const size_t part_length = (size_t)(part_end - part);
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = part, .cap = part_length, .other = "BITS_",
                    .ci = EMBED_FALSE))
    {
        return TABLES_LINE_NONE;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = field, .bytes = sizeof(*field), .val = 0);
    const char *at = part + 5;
    const char *end = NULL;
    // the count, then pairs of numbers while a number follows the underscore
    const unsigned long count = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 10);
    if ((end == at) || (*end != '_'))
    {
        return TABLES_LINE_NONE;
    }
    at = end + 1;
    // The loop ends on its condition, and each early end clears its flag.
    int going = 1;
    while (going)
    {
        const char *high_end = NULL;
        const unsigned long high =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &high_end, .base = 10);
        if ((high_end == at) || (*high_end != '_'))
        {
            going = 0;
            continue;
        }
        const char *low_end = NULL;
        const unsigned long low =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = high_end + 1, .end = &low_end, .base = 10);
        if ((low_end == high_end + 1) || (*low_end != '_') || (low > high) || (high > 127UL))
        {
            going = 0;
            continue;
        }
        if (field->runs == TABLES_FIELD_RUNS)
        {
            return TABLES_LINE_PAST;
        }
        // the bits are below 128, which an unsigned int stores
        field->run[field->runs].first = (unsigned int)low;
        field->run[field->runs].last = (unsigned int)high;
        field->width += (unsigned int)(high - low + 1UL);
        field->runs += 1u;
        at = low_end + 1;
    }
    if (field->runs == 0u)
    {
        return (count == 0UL) ? TABLES_LINE_NONE : TABLES_LINE_PAST;
    }
    if ((unsigned long)field->width != count)
    {
        return TABLES_LINE_PAST;
    }
    // the name runs to the end of the part, spaces before it dropped. The name lies inside the part
    size_t name = (size_t)(part_end - at);
    name -= EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = at, .cap = name, .other = " ");
    length -= EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = operand, .cap = length, .other = " ");
    if ((name >= TABLES_NAME) || (length >= TABLES_FIELD_OPERAND))
    {
        return TABLES_LINE_PAST;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = field->name, .src = at, .bytes = name);
    field->name[name] = '\0';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = field->operand, .src = operand, .bytes = length);
    field->operand[length] = '\0';
    if (operand[0] == '*')
    {
        field->fixed = 1;
        field->value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = operand + 1, .end = NULL, .base = 0);
        return TABLES_LINE_READ;
    }
    // the name of a call is the name of a table that the reader looks for among the lists and the tables
    const char *const open = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field->operand, .cap = length, .byte = '(');
    return ((open != NULL) && ((size_t)(open - field->operand) >= TABLES_LIST_NAME)) ? TABLES_LINE_PAST
                                                                                     : TABLES_LINE_READ;
}

// The fields of an ENCODING line, written into `into` from its start, and their count through `made`. The caller gives
// room for tables_line_fields of the line. The line names one field, or several joined by commas on the left of the
// line and written from one operand, as
// `BITS_5_58_54_Sc_bank,BITS_14_53_40_Sc_addr=ConstBankAddress2(Sb_bank,Sb_addr)`. There, each field takes the argument
// of the operand in its place, and the whole operand where it has none to give. The line names no field, the call
// reads its fields, or a field passes a bound
static TablesLineRead tables_fields_line(const char *line, TablesField *into, unsigned int *made)
{
    *made = 0u;
    const unsigned int parts = tables_line_fields(line);
    if (parts == 0u)
    {
        return TABLES_LINE_NONE;
    }
    const char *const equals =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '=');
    const char *const operand = tables_past_spaces(equals + 1);
    const size_t operand_length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ";");
    // the operand's arguments, where it is a call: the text between its parentheses, split on commas
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = operand, .cap = operand_length, .byte = '(');
    const char *const close = (open != NULL) ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = operand,
                                                          .cap = operand_length, .byte = ')')
                                             : NULL;
    const int arguments = (parts > 1u) && (open != NULL) && (close != NULL) && (close > open);
    const char *part = line;
    for (unsigned int index = 0u; index < parts; index += 1u)
    {
        // the part ends at its comma, the last at the equals sign. Each comma lies between the start and the sign
        const char *const comma =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = part, .cap = (size_t)(equals - part), .byte = ',');
        const char *const part_end = (comma != NULL) ? comma : equals;
        // the argument in this field's place, or the whole operand
        const char *argument = operand;
        size_t argument_length = operand_length;
        if (arguments)
        {
            const char *at = open + 1;
            for (unsigned int skipped = 0u; (skipped < index) && (at < close); skipped += 1u)
            {
                const char *const next =
                    EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = (size_t)(close - at), .byte = ',');
                at = (next != NULL) ? (next + 1) : close;
            }
            const char *const next =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = (size_t)(close - at), .byte = ',');
            argument = at;
            argument_length = (size_t)(((next != NULL) ? next : close) - at);
        }
        const TablesLineRead read = tables_field_line(part, part_end, argument, argument_length, &into[*made]);
        if (read == TABLES_LINE_PAST)
        {
            return TABLES_LINE_PAST;
        }
        // `ConstBankAddress<n>(bank,address)` writes the address with its low n bits dropped
        if (arguments && (read == TABLES_LINE_READ) && (index == parts - 1u) &&
            EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = operand, .cap = operand_length,
                       .other = "ConstBankAddress", .ci = EMBED_FALSE) &&
            EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)operand[16]))
        {
            into[*made].shift = (unsigned int)(operand[16] - '0');
        }
        *made += (read == TABLES_LINE_READ) ? 1u : 0u;
        part = part_end + 1;
    }
    return TABLES_LINE_READ;
}

// the `length` bytes at `from` copied into `list`, the name of a list, with its terminator: 1, or 0 where they pass the
// bound of the name of a list
static int tables_list_copied(char *list, const char *from, size_t length)
{
    if (length >= TABLES_LIST_NAME)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = list, .src = from, .bytes = length);
    list[length] = '\0';
    return 1;
}

// the `length` bytes at `from` copied into `name`, with its terminator: 1, or 0 where they pass the bound of a name
static int tables_name_copied(char *name, const char *from, size_t length)
{
    if (length >= TABLES_NAME)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = from, .bytes = length);
    name[length] = '\0';
    return 1;
}

// The name after the last ':' before `end` in `text`, into `name`. The text holds no colon, a name read, or a name
// past the room of a name
static TablesLineRead tables_name_before(const char *text, const char *end, char *name)
{
    name[0] = '\0';
    // the end lies past the text, and the colon before the end
    const char *const colon =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = text, .cap = (size_t)(end - text), .byte = ':');
    if (colon == NULL)
    {
        return TABLES_LINE_NONE;
    }
    const size_t length = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = colon + 1, .cap = (size_t)(end - (colon + 1)),
                                     .other = TABLES_DOTTED_CHARACTERS);
    return tables_name_copied(name, colon + 1, length) ? TABLES_LINE_READ : TABLES_LINE_PAST;
}

// the width of the immediate written before `end` inside a FORMAT bracket, `SImm(17/0)*:Ra_offset` or
// `UImm(5/0*):Sa_bank`, read off the digits after `Imm(`; 0 where the bracket contains none
static unsigned int tables_immediate_bits(const char *open, const char *end)
{
    // the end lies past the open bracket
    const char *const immediate =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = open, .cap = (size_t)(end - open), .other = "Imm(",
                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    return (immediate != NULL) ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = immediate + 4,
                                                          .end = NULL, .base = 10)
                               : 0u;
}

// The bits of one choice of a size list, the `length` bytes at `choice`: its digits past the letters before them. A
// count after an `x` multiplies them. `F16x2RN`, two halves of 16 bits, holds 32
static unsigned long tables_choice_bits(const char *choice, size_t length)
{
    const char *const digits =
        choice + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = choice, .cap = length, .other = "0123456789");
    const char *after = NULL;
    const unsigned long bits = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = &after, .base = 10);
    if ((after >= choice + length) || (*after != 'x'))
    {
        return bits;
    }
    return bits * EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = after + 1, .end = NULL, .base = 10);
}

// A FORMAT line that holds a size operand, `/SZ_U8_S8_U16_S16_32_64("32"):sz`. It has the choices between `SZ_` and
// the parenthesis, each a width in bits after any characters, in the order that the field counts them. Then the name
// of the operand after the colon. The line holds no size operand, a size operand read, or one that passes a bound. The
// bounds are the room of a list name, the room of the choices and the room of a name
static TablesLineRead tables_size_read(const char *line, TablesClass *class_)
{
    const char *const size = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .other = "/SZ_", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    const char *const open = (size != NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = size,
                                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '(')
                                            : NULL;
    const char *const close = (open != NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = open,
                                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ')')
                                             : NULL;
    if ((close == NULL) || (close[1] != ':'))
    {
        return TABLES_LINE_NONE;
    }
    class_->sizes = 0u;
    // the list's name, from the slash to the parenthesis, which a condition's constant names a choice under. The
    // parenthesis lies past the slash
    if (!tables_list_copied(class_->size_list, size + 1, (size_t)(open - (size + 1))))
    {
        return TABLES_LINE_PAST;
    }
    for (const char *at = size + 4; at < open;)
    {
        if (class_->sizes == TABLES_SIZES)
        {
            return TABLES_LINE_PAST;
        }
        // the choice up to its underscore. Explicit casts take the bytes before the parenthesis and before the
        // underscore as counts, which never run back
        const char *const end =
            at + EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = (size_t)(open - at), .other = "_");
        class_->size_bytes[class_->sizes] = (unsigned int)(tables_choice_bits(at, (size_t)(end - at)) / 8UL);
        class_->sizes += 1u;
        at = end + 1;
    }
    // the size's name up to its space or its semicolon
    const size_t length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = close + 2,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ;");
    return tables_name_copied(class_->size, close + 2, length) ? TABLES_LINE_READ : TABLES_LINE_PAST;
}

unsigned long long tables_class_offset(const TablesClass *class_, unsigned long long low, unsigned long long high)
{
    const TablesField *const offset =
        (class_->offset[0] != '\0') ? tables_field_by_operand(class_, class_->offset) : NULL;
    if (offset == NULL)
    {
        return 0ULL;
    }
    const unsigned int magnitude = (class_->offset_bits != 0u) ? (class_->offset_bits - 1u) : offset->width;
    const unsigned int dropped = (magnitude > offset->width) ? (magnitude - offset->width) : 0u;
    return tables_field_read(offset, low, high) << dropped;
}

int tables_class_described(const TablesSet *set, unsigned long long low, unsigned long long high, char *text,
                           size_t room)
{
    const TablesClass *const class_ = tables_class_of(set, low, high);
    if (class_ == NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, room);
            mmgr_line_hex(&buffer_line, low, 16u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_hex(&buffer_line, high, 16u);
            mmgr_line_put(&buffer_line, " -");
            (void)mmgr_line_finish(&buffer_line);
        }
        return 0;
    }
    const TablesField *const bank = (class_->bank[0] != '\0') ? tables_field_by_operand(class_, class_->bank) : NULL;
    if (bank == NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(text, room);
            mmgr_line_hex(&buffer_line, low, 16u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_hex(&buffer_line, high, 16u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put(&buffer_line, class_->name);
            (void)mmgr_line_finish(&buffer_line);
        }
        return 1;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(text, room);
        mmgr_line_hex(&buffer_line, low, 16u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_hex(&buffer_line, high, 16u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_put(&buffer_line, class_->name);
        mmgr_line_put(&buffer_line, " bank ");
        mmgr_line_decimal(&buffer_line, tables_field_read(bank, low, high), 1u);
        mmgr_line_put(&buffer_line, " offset 0x");
        mmgr_line_hex(&buffer_line, tables_class_offset(class_, low, high), 1u);
        mmgr_line_put(&buffer_line, " reads ");
        mmgr_line_decimal(&buffer_line, tables_class_bytes(class_, low, high), 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    return 1;
}

unsigned int tables_class_bytes(const TablesClass *class_, unsigned long long low, unsigned long long high)
{
    const TablesField *const field = (class_->size[0] != '\0') ? tables_field_by_operand(class_, class_->size) : NULL;
    if (field == NULL)
    {
        return 4u;
    }
    const unsigned long long choice = tables_field_read(field, low, high);
    return (choice < class_->sizes) ? class_->size_bytes[choice] : 4u;
}

// A FORMAT line that holds a constant-bank operand, `C:<name>[...:<bank>]...[...:<offset>]`. The bank is the name after
// the last colon of the first bracket. The offset is the name after the last colon of the last bracket. The width of
// the offset operand is that of the immediate inside that bracket. The line holds no constant-bank operand, one read,
// or a bank or an offset name past the room of a name
static TablesLineRead tables_constant_read(const char *line, TablesClass *class_)
{
    const char *const constant =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "C:", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if ((constant == NULL) ||
        (constant != line && (constant[-1] != '\'') && (constant[-1] != ' ') && (constant[-1] != ',')))
    {
        return TABLES_LINE_NONE;
    }
    const char *const first_open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = constant, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '[');
    const char *const first_close = (first_open != NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = first_open,
                                                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']')
                                                         : NULL;
    if (first_close == NULL)
    {
        return TABLES_LINE_NONE;
    }
    if (tables_name_before(first_open, first_close, class_->bank) == TABLES_LINE_PAST)
    {
        return TABLES_LINE_PAST;
    }
    const char *const last_close = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = first_close,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']');
    // the last bracket opens after the first closes, and closes at the last close
    const char *const last_open = (last_close != NULL)
                                      ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = first_close,
                                                   .cap = (size_t)(last_close - first_close), .byte = '[')
                                      : NULL;
    if (last_open == NULL)
    {
        return TABLES_LINE_READ;
    }
    class_->offset_bits = tables_immediate_bits(last_open, last_close);
    return (tables_name_before(last_open, last_close, class_->offset) == TABLES_LINE_PAST) ? TABLES_LINE_PAST
                                                                                           : TABLES_LINE_READ;
}

// the line `line` put in `set->refused` as the reason that the reader refused the text. The return is 0, the return of
// a refused read
static int tables_refused(TablesSet *set, const char *line)
{
    VerbaLinea refused = mmgr_line_over(set->refused, sizeof(set->refused));
    mmgr_line_put(&refused, line);
    (void)mmgr_line_finish(&refused);
    return 0;
}

// The default that the text of a FORMAT's parentheses gives, `length` bytes at `text`, into `standing`. It is the text
// after the slash with no star after it, a quoted name with its quotes, or a bare name. It is empty where the text
// gives a width alone or where `text` is NULL. 1, or 0 where the default passes the bound of a name
static int tables_standing_copied(char *standing, const char *text, size_t length)
{
    standing[0] = '\0';
    if ((text == NULL) || (length == 0u))
    {
        return 1;
    }
    const char *const slash = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = length, .byte = '/');
    if (slash != NULL)
    {
        // the slash lies inside the text, before its end
        size_t kept = length - (size_t)((slash + 1) - text);
        kept -= ((kept != 0u) && (slash[kept] == '*')) ? 1u : 0u;
        return tables_name_copied(standing, slash + 1, kept);
    }
    // Explicit cast reads the byte as its code point
    if ((text[0] == '"') || EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_ALPHA, .byte = (embed_u8)text[0]))
    {
        return tables_name_copied(standing, text, length);
    }
    return 1;
}

// The operands of a FORMAT line that name their list, `Register:Rd` or `UImm(3/0x7):src_rel_sb`, added to `class_`
// with their defaults. The walk jumps from one name to the next. A name with a colon after it, past its parentheses and
// a star, is the list of the operand that the colon names. 1, or 0 where a name passes its bound or the class has more
// operands than its room
static int tables_format_operands_read(const char *line, TablesClass *class_)
{
    const char *at = line;
    for (;;)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                         .other = TABLES_DOTTED_CHARACTERS);
        if (*at == '\0')
        {
            return 1;
        }
        const size_t list = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = TABLES_DOTTED_CHARACTERS);
        const char *after = at + list;
        const char *standing = NULL;
        size_t standing_length = 0u;
        if (*after == '(')
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = after, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ')');
            if (close == NULL)
            {
                return 1;
            }
            standing = after + 1;
            // the parenthesis that closes lies past the one that opens
            standing_length = (size_t)(close - standing);
            after = close + 1;
        }
        after += (*after == '*') ? 1 : 0;
        if (*after != ':')
        {
            at = after;
            continue;
        }
        const size_t operand = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = after + 1,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = TABLES_DOTTED_CHARACTERS);
        if (operand != 0u)
        {
            if (class_->format_operands >= TABLES_FORMAT_OPERANDS)
            {
                return 0;
            }
            TablesQualifier *const kept = &class_->format_operand[class_->format_operands];
            if (!tables_list_copied(kept->list, at, list) || !tables_name_copied(kept->operand, after + 1, operand) ||
                !tables_standing_copied(kept->standing, standing, standing_length))
            {
                return 0;
            }
            class_->format_operands += 1u;
        }
        at = after + 1 + operand;
    }
}

// The slash operands of a FORMAT line after the opcode, `/SEM("WEAK"):sem`, into `class_`. The reader stops at the
// first word after the opcode that is no slash operand. 1, or 0 where a name passes its bound or the class has more
// slash operands than its room
static int tables_qualifiers_read(const char *line, TablesClass *class_)
{
    const char *at = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = "Opcode", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (at == NULL)
    {
        return 1;
    }
    at += 6;
    for (;;)
    {
        at = tables_past_spaces(at);
        if (*at != '/')
        {
            return 1;
        }
        if (class_->qualifiers >= TABLES_QUALIFIERS)
        {
            return 0;
        }
        TablesQualifier *const qualifier = &class_->qualifier[class_->qualifiers];
        at += 1;
        const size_t list = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = TABLES_DOTTED_CHARACTERS);
        if (!tables_list_copied(qualifier->list, at, list))
        {
            return 0;
        }
        at += list;
        qualifier->standing[0] = '\0';
        // the default, a name in quotes between parentheses
        if ((at[0] == '(') && (at[1] == '"'))
        {
            const char *const close =
                EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at + 2, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
            // the quote that closes the default lies past the one that opens it
            if ((close == NULL) || !tables_name_copied(qualifier->standing, at + 2, (size_t)(close - (at + 2))))
            {
                return 0;
            }
            at = close + 1;
            at += (*at == ')') ? 1 : 0;
        }
        if (*at != ':')
        {
            return 1;
        }
        at += 1;
        const size_t operand = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                          .other = TABLES_DOTTED_CHARACTERS);
        if (!tables_name_copied(qualifier->operand, at, operand))
        {
            return 0;
        }
        at += operand;
        class_->qualifiers += 1u;
    }
}

// The FORMAT line `line` added to the FORMAT text of `class_`. The line that opens the FORMAT adds the text past
// `FORMAT `. A space goes before each run of text, and the call leaves out each `$( ... )$` group. The call gives
// TABLES_LINE_READ, or TABLES_LINE_PAST where the text passes the room of the FORMAT text
static TablesLineRead tables_format_kept(const char *line, TablesClass *class_)
{
    const char *at = tables_past_spaces(line);
    at += (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "FORMAT ",
                      .ci = EMBED_FALSE))
              ? 7
              : 0;
    size_t kept = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = class_->format, .cap = TABLES_FORMAT_TEXT);
    while (*at != '\0')
    {
        const char *const group =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "$(",
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        // the group lies past the place of the walk
        const size_t length =
            (group != NULL) ? (size_t)(group - at)
                            : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((kept + 1u + length) >= TABLES_FORMAT_TEXT)
        {
            return TABLES_LINE_PAST;
        }
        class_->format[kept] = ' ';
        kept += (kept != 0u) ? 1u : 0u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = class_->format + kept, .src = at, .bytes = length);
        kept += length;
        class_->format[kept] = '\0';
        if (group == NULL)
        {
            break;
        }
        const char *const close =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = group, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ")$",
                       .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        at = (close != NULL)
                 ? (close + 2)
                 : (group + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = group, .cap = PLATFORM_TEXT_TO_TERMINATOR));
    }
    return TABLES_LINE_READ;
}

// The name of an OPCODES line, `IMAD =  0b...;`, into the mnemonic of `class_`. The call gives TABLES_LINE_READ, or
// TABLES_LINE_PAST where its name passes the bound of a name
static TablesLineRead tables_mnemonic_read(const char *line, TablesClass *class_)
{
    const char *const at = tables_past_spaces(line);
    // the name runs to its space or its `=`, and holds a dot where the vendor prints one, `UIADD3.64`
    const size_t length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t=");
    return tables_name_copied(class_->mnemonic, at, length) ? TABLES_LINE_READ : TABLES_LINE_PAST;
}

// A line of PROPERTIES or PREDICATES. `SIDL_NAME = `SIDL_NAMES@IMAD_Imm_Rc ;` gives the SIDL name of `class_`, the name
// past the `@`. `MASK_INSTR_PREDICATE = (1);` gives its mask, the text past the `=` and short of the `;`. The line
// holds neither, one of them read, or one past its bound
static TablesLineRead tables_property_read(const char *line, TablesClass *class_)
{
    const char *const at = tables_past_spaces(line);
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "SIDL_NAME",
                   .ci = EMBED_FALSE) &&
        ((at[9] == ' ') || (at[9] == '=')))
    {
        const char *const sign =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '@');
        if (sign == NULL)
        {
            return TABLES_LINE_NONE;
        }
        const size_t length = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = sign + 1,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = TABLES_NAME_CHARACTERS);
        return tables_name_copied(class_->sidl, sign + 1, length) ? TABLES_LINE_READ : TABLES_LINE_PAST;
    }
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "MASK_INSTR_PREDICATE", .ci = EMBED_FALSE))
    {
        return TABLES_LINE_NONE;
    }
    const char *const sign =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '=');
    if (sign == NULL)
    {
        return TABLES_LINE_NONE;
    }
    const char *const expression = tables_past_spaces(sign + 1);
    const size_t before = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = expression,
                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ";");
    const size_t length =
        before - EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = expression, .cap = before, .other = " \t");
    if (length >= TABLES_MASK_TEXT)
    {
        return TABLES_LINE_PAST;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = class_->mask, .src = expression, .bytes = length);
    class_->mask[length] = '\0';
    return TABLES_LINE_READ;
}

static unsigned int tables_argument_place(const char *open, const char *operand);

// The place of `operand` among the arguments of the call that `field` writes from, `TABLES_mem_1(sem,sco,private)`.
// Also the length of the name of the table of the call, through `table_length`. TABLES_ROW_VALUES where the field
// writes from no call of a table, or where the call does not take `operand`
static unsigned int tables_call_place(const TablesField *field, const char *operand, size_t *table_length)
{
    if (field->fixed || !EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = field->operand,
                                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "TABLES_", .ci = EMBED_FALSE))
    {
        return TABLES_ROW_VALUES;
    }
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field->operand, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '(');
    if (open == NULL)
    {
        return TABLES_ROW_VALUES;
    }
    // the name of the table lies before the parenthesis
    *table_length = (size_t)(open - field->operand);
    return tables_argument_place(open, operand);
}

// The place of `operand` among the arguments of the call whose parenthesis opens at `open`, `(sem,sco,private)`.
// TABLES_ROW_VALUES where the call does not take it
static unsigned int tables_argument_place(const char *open, const char *operand)
{
    const size_t operand_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *at = open + 1;
    for (unsigned int place = 0u; place < TABLES_ROW_VALUES; place += 1u)
    {
        const size_t argument =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",)");
        if ((argument == operand_length) && (argument != 0u) && (read_text_order(at, operand, argument) == 0))
        {
            return place;
        }
        if (at[argument] != ',')
        {
            return TABLES_ROW_VALUES;
        }
        at += argument + 1u;
    }
    return TABLES_ROW_VALUES;
}

// a name that a class gives, of a list or of a table. The walk over the lists and the tables finds it by a binary
// search
typedef struct
{
    char name[TABLES_LIST_NAME];
} TablesNamed;

// the length of the name of the call that `field` writes from, `TABLES_opex_0(batch_t,usched_info)`; 0 where the field
// holds a fixed value or writes from no call
static size_t tables_call_length(const TablesField *field)
{
    const char *const open = field->fixed ? NULL
                                          : EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field->operand,
                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '(');
    // the parenthesis lies inside the operand, past its start
    return (open != NULL) ? (size_t)(open - field->operand) : 0u;
}

// The names that the classes of `set` give, written into `named` where it is not NULL. They are the list of each
// operand of a FORMAT and the table of each call that a field writes from. The return is the count of them. A name past
// the bound of a name names nothing
static unsigned int tables_names_given(const TablesSet *set, TablesNamed *named)
{
    unsigned int count = 0u;
    for (unsigned int each = 0u; each < set->count; each += 1u)
    {
        const TablesClass *const class_ = &set->class_[each];
        for (unsigned int operand = 0u; operand < class_->format_operands; operand += 1u)
        {
            if (named != NULL)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named[count].name, .src = class_->format_operand[operand].list,
                           .bytes = TABLES_LIST_NAME);
            }
            count += 1u;
        }
        for (unsigned int field = 0u; field < class_->fields; field += 1u)
        {
            const size_t call = tables_call_length(&class_->field[field]);
            if (call == 0u)
            {
                continue;
            }
            if (named != NULL)
            {
                (void)tables_list_copied(named[count].name, class_->field[field].operand, call);
            }
            count += 1u;
        }
    }
    return count;
}

static int tables_named_order(const void *left, const void *right)
{
    return read_text_order(((const TablesNamed *)left)->name, ((const TablesNamed *)right)->name, TABLES_LIST_NAME);
}

// 1 where the sorted names `named`, `count` of them, hold the `length` bytes at `name`
static int tables_named_holds(const TablesNamed *named, unsigned int count, const char *name, size_t length)
{
    TablesNamed key = {{0}};
    if (!tables_list_copied(key.name, name, length))
    {
        return 0;
    }
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (tables_named_order(&named[middle], &key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return (low < count) && (tables_named_order(&named[low], &key) == 0);
}

// The choices of a list line, `SEM "CONSTANT"=0 , "WEAK"=1;`, its name `list` bytes long, counted into `set->choices`.
// A choice with no value, `"REL"`, takes the value after the choice before it, and the first choice takes 0. Where
// `fill` is 1, the call also writes them into `set->choice`. 1, or 0 where a name passes its bound or a value is no
// number
static int tables_choices_read(TablesSet *set, const char *line, size_t list, int fill)
{
    const char *at = line + list;
    unsigned long long next = 0ULL;
    for (;;)
    {
        at = tables_past_spaces(at);
        if (*at != '"')
        {
            return 1;
        }
        const char *const close =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"');
        TablesChoice choice = {{0}, {0}, next};
        // the quote that closes the name lies past the one that opens it
        if ((close == NULL) || !tables_list_copied(choice.list, line, list) ||
            !tables_name_copied(choice.name, at + 1, (size_t)(close - (at + 1))))
        {
            return 0;
        }
        const char *end = close + 1;
        if (close[1] == '=')
        {
            choice.value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = close + 2, .end = &end, .base = 10);
            if (end == close + 2)
            {
                return 0;
            }
        }
        next = choice.value + 1ULL;
        if (fill)
        {
            set->choice[set->choices] = choice;
        }
        set->choices += 1u;
        at = tables_past_spaces(end);
        at += (*at == ',') ? 1 : 0;
    }
}

// The row of a table, `0 0 0 -> 4`, of the table `table`, counted into `set->rows`. Where `fill` is 1, the call also
// writes it into `set->row`. The return is 1. It is 0 where the name of the table passes the bound of a name. It is
// also 0 where the row holds more values than its room, or a value that is no number
static int tables_row_read(TablesSet *set, const char *line, const char *table, int fill)
{
    TablesRow row;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &row, .bytes = sizeof(row), .val = 0);
    if (!tables_name_copied(row.table, table,
                            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = table, .cap = TABLES_LIST_NAME)))
    {
        return 0;
    }
    const char *at = tables_past_spaces(line);
    while (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "->",
                       .ci = EMBED_FALSE))
    {
        // a value is decimal, or hexadecimal after 0x, `0xffff -> 7`
        const char *end = NULL;
        const unsigned long long value =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = at, .end = &end, .base = 0);
        if ((end == at) || (row.values >= TABLES_ROW_VALUES))
        {
            return 0;
        }
        row.value[row.values] = value;
        row.values += 1u;
        at = tables_past_spaces(end);
    }
    const char *const result = tables_past_spaces(at + 2);
    const char *end = NULL;
    row.result = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = result, .end = &end, .base = 0);
    if (end == result)
    {
        return 0;
    }
    if (fill)
    {
        set->row[set->rows] = row;
    }
    set->rows += 1u;
    return 1;
}

// One choice of a list that takes a line for each choice, `DRAIN *= 0,`, of the list `list`, counted into
// `set->choices`. The star before the equals sign marks nothing that the reader keeps. Where `fill` is 1, the call
// also writes the choice into `set->choice`. A choice that ends with a semicolon is the last of its list, and the call
// then sets `*more` to 0. 1, or 0 where the name passes its bound or the value is no number
static int tables_choice_line_read(TablesSet *set, const char *line, const char list[TABLES_LIST_NAME], int fill,
                                   int *more)
{
    const size_t name = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = TABLES_NAME_CHARACTERS);
    const char *at = tables_past_spaces(line + name);
    at += (*at == '*') ? 1 : 0;
    TablesChoice choice = {{0}, {0}, 0ULL};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = choice.list, .src = list, .bytes = TABLES_LIST_NAME);
    if ((name == 0u) || (*at != '=') || !tables_name_copied(choice.name, line, name))
    {
        return 0;
    }
    const char *const value = tables_past_spaces(at + 1);
    const char *end = NULL;
    choice.value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = value, .end = &end, .base = 0);
    if (end == value)
    {
        return 0;
    }
    if (fill)
    {
        set->choice[set->choices] = choice;
    }
    set->choices += 1u;
    *more = (*tables_past_spaces(end) != ';');
    return 1;
}

// The text that the reader reads, `size` bytes at `text`, and the cell that takes each of its lines whole. The cell has
// room for the longest line of the text and its terminator
typedef struct
{
    const unsigned char *text;
    size_t size;
    char *line;
    size_t room;
} TablesLines;

// The choices and the rows that the names `named`, `count` of them, need. They come from the lines of the text before
// the first class, `lines->size` long. A list line is a name, a space and its choices in quotes, `RelOpt "REL";`.
//
// A name alone on its line, indented or not, opens a table or a list. Each line after it with an arrow is a row. Each
// other line is a choice, `W1EG=1,`. A line that opens with a semicolon or a choice that ends with one closes it.
//
// The call counts them into `set->choices` and `set->rows`. Where `fill` is 1, it also writes them into the cells of
// the set. 1, or 0 where a name or a row passes its bound, with the line in `set->refused`
static int tables_named_walk(TablesSet *set, const TablesLines *lines, const TablesNamed *named, unsigned int count,
                             int fill)
{
    char *const line = lines->line;
    char table[TABLES_LIST_NAME] = {0};
    int rows = 0;
    unsigned long long at = 0ULL;
    set->choices = 0u;
    set->rows = 0u;
    while (line_read(lines->text, lines->size, &at, line, lines->room))
    {
        const char *const start = tables_past_spaces(line);
        if (rows)
        {
            rows = (start[0] != ';');
            if (!rows || (start[0] == '\0'))
            {
                continue;
            }
            const int row =
                EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = start, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "->", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != NULL;
            if (row ? !tables_row_read(set, line, table, fill)
                    : !tables_choice_line_read(set, start, table, fill, &rows))
            {
                return tables_refused(set, line);
            }
            continue;
        }
        const size_t name = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = start, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = TABLES_DOTTED_CHARACTERS);
        if ((name == 0u) || !tables_named_holds(named, count, start, name))
        {
            continue;
        }
        if (start[name] == '\0')
        {
            // the head of a table that a field writes through, or of a list of a choice a line
            (void)tables_list_copied(table, start, name);
            rows = 1;
        }
        else if ((start[name] == ' ') && (start[name + 1u] == '"') && !tables_choices_read(set, start, name, fill))
        {
            return tables_refused(set, line);
        }
    }
    return 1;
}

// a cell of `count` elements of `size` bytes on the tier `tier`, at least one [RETURNS OWNERSHIP]; NULL where the pool
// cannot meet it (decoder_internal.h's decoder_cell)
static void *tables_cell(unsigned long long count, unsigned long long size, int tier)
{
    return platform_cell_cleared((count != 0ULL) ? count : 1ULL, size, platform_place_g_program_owner, tier);
}

// the `count` elements of `size` bytes at `elements` put in the order of `order`, stable, through a spare cell of the
// temporary tier (decoder_internal.h's decoder_sorted). 1, or 0 where the pool cannot meet the spare
static int tables_sorted(void *elements, unsigned long long count, unsigned long long size,
                         int (*order)(const void *left, const void *right))
{
    if (count < 2ULL)
    {
        return 1;
    }
    void *const spare = tables_cell(count, size, PLATFORM_TIER_TEMPORARY);
    if (spare == NULL)
    {
        return 0;
    }
    // the elements of one cell are far below what a size_t counts
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = elements, .bytes = (size_t)size, .scratch = spare,
                     .count = (size_t)count, .order = order);
    platform_cell_released(spare, platform_place_g_program_owner);
    return 1;
}

static int tables_choice_order(const void *left, const void *right)
{
    const TablesChoice *const one = (const TablesChoice *)left;
    const TablesChoice *const other = (const TablesChoice *)right;
    const int list = read_text_order(one->list, other->list, TABLES_LIST_NAME);
    return (list != 0) ? list : ((one->value < other->value) ? -1 : ((one->value > other->value) ? 1 : 0));
}

static int tables_row_order(const void *left, const void *right)
{
    const TablesRow *const one = (const TablesRow *)left;
    const TablesRow *const other = (const TablesRow *)right;
    const int table = read_text_order(one->table, other->table, TABLES_NAME);
    return (table != 0) ? table : ((one->result < other->result) ? -1 : ((one->result > other->result) ? 1 : 0));
}

// The order of two opcodes: the runs of their fields, then the opcode, then the place of the class. The opcodes whose
// fields have the same runs are one layout, and one run of the sorted opcodes
static int tables_opcode_order(const void *left, const void *right)
{
    const TablesOpcode *const one = (const TablesOpcode *)left;
    const TablesOpcode *const other = (const TablesOpcode *)right;
    if (one->field->runs != other->field->runs)
    {
        return (one->field->runs < other->field->runs) ? -1 : 1;
    }
    // the sign of the first difference of the runs, which a TablesBits array of TABLES_FIELD_RUNS bounds
    const int layout = (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->field->run, .other = other->field->run,
                                       .bytes = one->field->runs * sizeof(TablesBits));
    if (layout != 0)
    {
        return layout;
    }
    if (one->value != other->value)
    {
        return (one->value < other->value) ? -1 : 1;
    }
    return (one->place < other->place) ? -1 : ((one->place > other->place) ? 1 : 0);
}

// The choices and the rows that the operands and fields of the classes of `set` need, out of the lines of `lines`
// before the first class. The call counts them, takes one persistent cell for each kind, fills it and sorts it once.
// The set holds them for as long as it holds its classes. The names that the classes give are on a temporary cell that
// the call gives back. 1, or 0 where there was no memory or the reader refused the text
static int tables_qualifiers_kept(TablesSet *set, const TablesLines *lines)
{
    const unsigned int count = tables_names_given(set, NULL);
    TablesNamed *const named = (TablesNamed *)tables_cell(count, sizeof(TablesNamed), PLATFORM_TIER_TEMPORARY);
    if (named == NULL)
    {
        return 0;
    }
    (void)tables_names_given(set, named);
    int kept = tables_sorted(named, count, sizeof(TablesNamed), tables_named_order) &&
               tables_named_walk(set, lines, named, count, 0);
    if (kept)
    {
        set->choice = (TablesChoice *)tables_cell(set->choices, sizeof(TablesChoice), PLATFORM_TIER_PERSISTENT);
        set->row = (TablesRow *)tables_cell(set->rows, sizeof(TablesRow), PLATFORM_TIER_PERSISTENT);
        kept = (set->choice != NULL) && (set->row != NULL) && tables_named_walk(set, lines, named, count, 1) &&
               tables_sorted(set->choice, set->choices, sizeof(TablesChoice), tables_choice_order) &&
               tables_sorted(set->row, set->rows, sizeof(TablesRow), tables_row_order);
    }
    platform_cell_released(named, platform_place_g_program_owner);
    if (!kept)
    {
        // a refused read keeps no choice and no row. Then no count names elements that no cell holds
        platform_cell_released(set->choice, platform_place_g_program_owner);
        platform_cell_released(set->row, platform_place_g_program_owner);
        set->choice = NULL;
        set->choices = 0u;
        set->row = NULL;
        set->rows = 0u;
    }
    return kept;
}

// The name of the mask of the unused bits of one class, and the place of the class in its set
typedef struct
{
    char name[TABLES_NAME + 24u];
    unsigned int place;
} TablesUnusedNamed;

static int tables_unused_order(const void *left, const void *right)
{
    return read_text_order(((const TablesUnusedNamed *)left)->name, ((const TablesUnusedNamed *)right)->name,
                           TABLES_NAME + 24u);
}

// The mask of the unused bits of each class of `set` that names one, read off the lines of `lines` before the first
// class. A mask line is the name, a space and 128 marks in single quotes, `imad__RRR_RRR_unused 'XXX....X'`. The first
// mark is bit 127 and the last is bit 0. An X marks a bit that the class does not use. The names of the classes are
// on a temporary cell, sorted once, that the call gives back. 1, or 0 where there was no memory
static int tables_unused_kept(TablesSet *set, const TablesLines *lines)
{
    unsigned int count = 0u;
    for (unsigned int each = 0u; each < set->count; each += 1u)
    {
        count += (set->class_[each].unused[0] != '\0') ? 1u : 0u;
    }
    if (count == 0u)
    {
        return 1;
    }
    TablesUnusedNamed *const named =
        (TablesUnusedNamed *)tables_cell(count, sizeof(TablesUnusedNamed), PLATFORM_TIER_TEMPORARY);
    if (named == NULL)
    {
        return 0;
    }
    unsigned int filled = 0u;
    for (unsigned int each = 0u; each < set->count; each += 1u)
    {
        if (set->class_[each].unused[0] != '\0')
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named[filled].name, .src = set->class_[each].unused,
                       .bytes = sizeof(named[filled].name));
            named[filled].place = each;
            filled += 1u;
        }
    }
    int kept = tables_sorted(named, count, sizeof(TablesUnusedNamed), tables_unused_order);
    unsigned long long at = 0ULL;
    while (kept && line_read(lines->text, lines->size, &at, lines->line, lines->room))
    {
        const char *const start = tables_past_spaces(lines->line);
        const size_t name = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = start, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = TABLES_NAME_CHARACTERS);
        if ((name == 0u) || (name >= sizeof(named[0].name)) || (start[name] != ' ') || (start[name + 1u] != '\''))
        {
            continue;
        }
        TablesUnusedNamed key;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .bytes = sizeof(key), .val = 0);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.name, .src = start, .bytes = name);
        unsigned int low = 0u;
        unsigned int high = count;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            if (tables_unused_order(&named[middle], &key) < 0)
            {
                low = middle + 1u;
            }
            else
            {
                high = middle;
            }
        }
        // several classes can name one mask, and each takes it
        const char *const marks = start + name + 2u;
        const size_t marked = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = marks,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "'");
        unsigned long long mask_low = 0ULL;
        unsigned long long mask_high = 0ULL;
        // each X is one unused bit, and the walk jumps from one X to the next
        const char *mark =
            (marked == 128u) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = marks, .cap = marked, .byte = 'X') : NULL;
        while (mark != NULL)
        {
            // the mark lies inside the 128 marks. Thus its bit is below 128
            const unsigned int bit = 127u - (unsigned int)(mark - marks);
            mask_low |= (bit < 64u) ? (1ULL << bit) : 0ULL;
            mask_high |= (bit >= 64u) ? (1ULL << (bit - 64u)) : 0ULL;
            const size_t past = (size_t)(mark - marks) + 1u;
            mark = (past < marked)
                       ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = mark + 1, .cap = marked - past, .byte = 'X')
                       : NULL;
        }
        for (unsigned int each = low; (each < count) && (tables_unused_order(&named[each], &key) == 0); each += 1u)
        {
            set->class_[named[each].place].unused_low = mask_low;
            set->class_[named[each].place].unused_high = mask_high;
        }
    }
    platform_cell_released(named, platform_place_g_program_owner);
    return kept;
}

// The place of a walk in the CONDITIONS of a class. `within` is 1 where the line is inside them. `kept_type` is 1 where
// the conditions after the last type are on the registers, under OOR_REG_ERROR or MISALIGNED_REG_ERROR. It is 2 where
// they are on the encoding, under ILLEGAL_INSTR_ENCODING_ERROR or ILLEGAL_INSTR_ENCODING_SASS_ONLY_ERROR. It is 0
// under every other type
typedef struct
{
    int within;
    int kept_type;
} TablesConditionsPlace;

#define TABLES_KEPT_REGISTER 1
#define TABLES_KEPT_ENCODING 2

// The length of the kept condition that `line` holds, through `text`, with no closing colon and no spaces before it.
// A condition is a line that ends in a colon, under a type that the reader keeps. The line after it, in quotes, is its
// message. `encoding` is 1 where the type is on the encoding and 0 where it is on the registers. The return is 0
// where the line holds no such condition. The call moves `place` past the line.
//
// Both walks of the classes read the conditions through this call. The count of the first walk is then the fill of
// the second
static size_t tables_register_condition(const char *line, TablesConditionsPlace *place, const char **text,
                                        int *encoding)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "CONDITIONS",
                   .ci = EMBED_FALSE))
    {
        place->within = 1;
        place->kept_type = 0;
        return 0u;
    }
    // Explicit cast reads the byte as its code point
    if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_UPPER, .byte = (embed_u8)line[0]) &&
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZ_") == length))
    {
        // within CONDITIONS, a type of error the conditions after it are under; elsewhere another part's head,
        // OPCODES, PROPERTIES: capitals and underscores alone
        if (place->within && (length > 6u) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line + length - 6u, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "_ERROR", .ci = EMBED_FALSE))
        {
            const int on_registers =
                EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "REG_ERROR", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
            const int on_encoding =
                EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "ILLEGAL_INSTR_ENCODING_", .ci = EMBED_FALSE);
            place->kept_type = on_registers ? TABLES_KEPT_REGISTER : (on_encoding ? TABLES_KEPT_ENCODING : 0);
        }
        else
        {
            place->within = 0;
        }
        return 0u;
    }
    if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "FORMAT",
                   .ci = EMBED_FALSE))
    {
        place->within = 0;
        return 0u;
    }
    if (!place->within || (place->kept_type == 0) || (length == 0u) || (line[length - 1u] != ':'))
    {
        return 0u;
    }
    *encoding = (place->kept_type == TABLES_KEPT_ENCODING);
    *text = tables_past_spaces(line);
    const size_t rest = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = *text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return rest - EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = *text, .cap = rest, .other = " :");
}

// The classes of the text of `lines` read into `set`, then the choices and the rows that they need. The set holds what
// the call reads. 1, or 0 where there was no memory or the reader refused the text
static int tables_set_lines_read(TablesSet *set, const TablesLines *lines)
{
    const unsigned char *const text = lines->text;
    const size_t size = lines->size;
    char *const line = lines->line;
    const size_t room = lines->room;
    unsigned long long at = 0ULL;
    TablesClass *class_ = NULL;
    enum
    {
        ELSEWHERE,
        FORMAT,
        OPCODES,
        ENCODING
    } part = ELSEWHERE;
    TablesConditionsPlace place = {0, 0};
    // the place of the first class in the text, where the lists and the tables end
    size_t classes_at = size;
    tables_set_freed(set);
    set->refused[0] = '\0';
    // The classes, their conditions and their fields counted first, and the cell of each taken once at its count. The
    // set holds them until tables_set_freed. The fields counted are those that the lines name, which bound those read
    unsigned int condition_room = 0u;
    unsigned int field_room = 0u;
    {
        char name[TABLES_NAME + 16u];
        unsigned int classes = 0u;
        const char *condition_text = NULL;
        int encoding = 0;
        while (line_read(text, size, &at, line, room))
        {
            if (tables_class_head(line, name, sizeof(name)) != TABLES_LINE_NONE)
            {
                classes += 1u;
                place.within = 0;
                continue;
            }
            if (classes == 0u)
            {
                continue;
            }
            field_room += tables_line_fields(line);
            condition_room += (tables_register_condition(line, &place, &condition_text, &encoding) != 0u) ? 1u : 0u;
        }
        at = 0ULL;
        place.within = 0;
        set->class_ = (TablesClass *)tables_cell(classes, sizeof(TablesClass), PLATFORM_TIER_PERSISTENT);
        set->condition =
            (TablesClassCondition *)tables_cell(condition_room, sizeof(TablesClassCondition), PLATFORM_TIER_PERSISTENT);
        set->field = (TablesField *)tables_cell(field_room, sizeof(TablesField), PLATFORM_TIER_PERSISTENT);
        if ((set->class_ == NULL) || (set->condition == NULL) || (set->field == NULL))
        {
            return 0;
        }
        set->room = classes;
    }
    unsigned long long line_at = at;
    while (line_read(text, size, &at, line, room))
    {
        char name[TABLES_NAME + 16u];
        const TablesLineRead head = tables_class_head(line, name, sizeof(name));
        if (head == TABLES_LINE_PAST)
        {
            return tables_refused(set, line);
        }
        if (head == TABLES_LINE_READ)
        {
            // the count of the first walk bounds the second, over the same text
            if (set->count >= set->room)
            {
                return 0;
            }
            // a place in the text is below its size, which a size_t counts
            classes_at = (classes_at < size) ? classes_at : (size_t)line_at;
            line_at = at;
            class_ = &set->class_[set->count];
            set->count += 1u;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = class_, .bytes = sizeof(*class_), .val = 0);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = class_->name, .src = name, .bytes = sizeof(name));
            class_->alternate = (read_text_order(line, "ALTERNATE ", (size_t)(10u)) == 0);
            class_->condition_first = set->conditions;
            class_->field = &set->field[set->fields];
            part = ELSEWHERE;
            place.within = 0;
            continue;
        }
        line_at = at;
        if (class_ == NULL)
        {
            continue;
        }
        const char *condition_text = NULL;
        int encoding = 0;
        const size_t condition_length = tables_register_condition(line, &place, &condition_text, &encoding);
        if (condition_length != 0u)
        {
            // the count of the first walk bounds the second, over the same text
            if (set->conditions >= condition_room)
            {
                return 0;
            }
            if (condition_length >= TABLES_CONDITION_TEXT)
            {
                return tables_refused(set, line);
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = set->condition[set->conditions].text, .src = condition_text,
                       .bytes = condition_length);
            set->condition[set->conditions].text[condition_length] = '\0';
            set->condition[set->conditions].encoding = encoding;
            set->conditions += 1u;
            class_->conditions += 1u;
            continue;
        }
        const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "FORMAT", .ci = EMBED_FALSE))
        {
            part = FORMAT;
            // the slash operands of the class, on the line that opens its FORMAT
            if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "FORMAT ", .ci = EMBED_FALSE) &&
                !tables_qualifiers_read(line, class_))
            {
                return tables_refused(set, line);
            }
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "OPCODES", .ci = EMBED_FALSE))
        {
            part = OPCODES;
            continue;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "ENCODING", .ci = EMBED_FALSE))
        {
            part = ENCODING;
            continue;
        }
        // Explicit cast reads the byte as its code point
        else if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_UPPER, .byte = (embed_u8)line[0]) &&
                 (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZ_") == length))
        {
            // another part's head, CONDITIONS, PROPERTIES, PREDICATES or a type of error: capitals and underscores
            // alone. tables_register_condition reads the conditions
            part = ELSEWHERE;
            continue;
        }
        if (part == ELSEWHERE)
        {
            if (tables_property_read(line, class_) == TABLES_LINE_PAST)
            {
                return tables_refused(set, line);
            }
        }
        else if (part == FORMAT)
        {
            // FORMAT_ALIAS names the choice of a pseudo opcode, and is no part of the FORMAT text
            const int alias =
                EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "FORMAT_ALIAS", .ci = EMBED_FALSE);
            if ((tables_constant_read(line, class_) == TABLES_LINE_PAST) ||
                (tables_size_read(line, class_) == TABLES_LINE_PAST) || !tables_format_operands_read(line, class_) ||
                (!alias && (tables_format_kept(line, class_) == TABLES_LINE_PAST)))
            {
                return tables_refused(set, line);
            }
            if (line[EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR) -
                     ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR) != 0u)
                          ? 1u
                          : 0u)] == ';')
            {
                part = ELSEWHERE;
            }
        }
        else if (part == OPCODES)
        {
            unsigned long long opcode = 0ULL;
            const TablesLineRead read = tables_opcode_read(line, &opcode);
            if ((read == TABLES_LINE_PAST) ||
                ((read == TABLES_LINE_READ) && (tables_mnemonic_read(line, class_) == TABLES_LINE_PAST)))
            {
                return tables_refused(set, line);
            }
            class_->opcode = (read == TABLES_LINE_READ) ? opcode : class_->opcode;
        }
        else if ((part == ENCODING) && (line[0] == '!'))
        {
            // the name of the mask of the unused bits, `!imad__RRR_RRR_unused;`, which tables_unused_kept reads
            const size_t name = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line + 1,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = TABLES_NAME_CHARACTERS);
            if (name >= sizeof(class_->unused))
            {
                return tables_refused(set, line);
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = class_->unused, .src = line + 1, .bytes = name);
            class_->unused[name] = '\0';
        }
        else if (part == ENCODING)
        {
            // the count of the first walk bounds the second, over the same text
            if (set->fields + tables_line_fields(line) > field_room)
            {
                return 0;
            }
            unsigned int made = 0u;
            if (tables_fields_line(line, &set->field[set->fields], &made) == TABLES_LINE_PAST)
            {
                return tables_refused(set, line);
            }
            set->fields += made;
            class_->fields += made;
        }
    }
    const TablesLines head = {text, classes_at, line, room};
    return tables_unused_kept(set, &head) && tables_qualifiers_kept(set, &head);
}

// The opcodes of the classes of `set` that have an opcode field. The call takes one persistent cell at the count of the
// classes, fills it, and sorts it once by tables_opcode_order. Then it gives each opcode the end of its layout. The set
// holds the cell for as long as it holds its classes. 1, or 0 where there was no memory
static int tables_opcodes_kept(TablesSet *set)
{
    set->opcode = (TablesOpcode *)tables_cell(set->count, sizeof(TablesOpcode), PLATFORM_TIER_PERSISTENT);
    if (set->opcode == NULL)
    {
        return 0;
    }
    for (unsigned int place = 0u; place < set->count; place += 1u)
    {
        const TablesField *const field = tables_field_named(&set->class_[place], "opcode");
        if (field != NULL)
        {
            set->opcode[set->opcodes].field = field;
            set->opcode[set->opcodes].value = set->class_[place].opcode;
            set->opcode[set->opcodes].place = place;
            set->opcodes += 1u;
        }
    }
    if (!tables_sorted(set->opcode, set->opcodes, sizeof(TablesOpcode), tables_opcode_order))
    {
        return 0;
    }
    // the last opcode of a layout ends it, and each opcode before it in the layout takes the same end
    unsigned int end = set->opcodes;
    for (unsigned int each = set->opcodes; each != 0u; each -= 1u)
    {
        TablesOpcode *const opcode = &set->opcode[each - 1u];
        const int layout_ends =
            (each == set->opcodes) || (opcode->field->runs != set->opcode[each].field->runs) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = opcode->field->run, .other = set->opcode[each].field->run,
                        .bytes = opcode->field->runs * sizeof(TablesBits)) != 0);
        end = layout_ends ? each : end;
        opcode->layout_end = end;
    }
    return 1;
}

static int tables_steps_kept(TablesSet *set);

int tables_set_read(TablesSet *set, const unsigned char *text, size_t size)
{
    // one line cell for the whole read, at the longest line of the text and its terminator. The read gives it back
    // before it returns
    const unsigned long long room = line_longest(text, size) + 1ULL;
    char *const line = (char *)tables_cell(room, 1ULL, PLATFORM_TIER_TEMPORARY);
    if (line == NULL)
    {
        tables_set_freed(set);
        return 0;
    }
    // the room of a line is below the size of the text, which a size_t counts
    const TablesLines lines = {text, size, line, (size_t)room};
    const int read = tables_set_lines_read(set, &lines);
    platform_cell_released(line, platform_place_g_program_owner);
    // A refused read keeps the opcodes and the steps of the classes that it read. Then tables_class_of finds those
    // classes, and the judgments of them read their steps
    const int kept = tables_opcodes_kept(set);
    const int compiled = tables_steps_kept(set);
    return read && kept && compiled;
}

void tables_set_freed(TablesSet *set)
{
    platform_cell_released(set->class_, platform_place_g_program_owner);
    platform_cell_released(set->choice, platform_place_g_program_owner);
    platform_cell_released(set->row, platform_place_g_program_owner);
    platform_cell_released(set->condition, platform_place_g_program_owner);
    platform_cell_released(set->field, platform_place_g_program_owner);
    platform_cell_released(set->opcode, platform_place_g_program_owner);
    platform_cell_released(set->step, platform_place_g_program_owner);
    set->step = NULL;
    set->steps = 0u;
    set->opcode = NULL;
    set->opcodes = 0u;
    set->condition = NULL;
    set->conditions = 0u;
    set->field = NULL;
    set->fields = 0u;
    set->class_ = NULL;
    set->count = 0u;
    set->room = 0u;
    set->choice = NULL;
    set->choices = 0u;
    set->row = NULL;
    set->rows = 0u;
}

// The choice of the list of `qualifier` that the value `value` names, the last of the names of the value in the order
// of the text. NULL where the list names no choice of the value, or where a name of the value is the default
static const TablesChoice *tables_choice_named(const TablesSet *set, const TablesQualifier *qualifier,
                                               unsigned long long value)
{
    TablesChoice key = {{0}, {0}, value};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.list, .src = qualifier->list, .bytes = sizeof(key.list));
    unsigned int low = 0u;
    unsigned int high = set->choices;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (tables_choice_order(&set->choice[middle], &key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    const TablesChoice *named = NULL;
    for (unsigned int each = low; (each < set->choices) && (tables_choice_order(&set->choice[each], &key) == 0);
         each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = set->choice[each].name, .cap = TABLES_NAME,
                       .other = qualifier->standing, .ci = EMBED_FALSE))
        {
            return NULL;
        }
        named = &set->choice[each];
    }
    return named;
}

// the first row, in the order of the text, of the table named by the `length` bytes at `table` that gives `result`;
// NULL where the table has none
static const TablesRow *tables_row_first(const TablesSet *set, const char *table, size_t length,
                                         unsigned long long result)
{
    TablesRow key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .bytes = sizeof(key), .val = 0);
    key.result = result;
    if (!tables_name_copied(key.table, table, length))
    {
        return NULL;
    }
    unsigned int low = 0u;
    unsigned int high = set->rows;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (tables_row_order(&set->row[middle], &key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < set->rows) && (tables_row_order(&set->row[low], &key) == 0)) ? &set->row[low] : NULL;
}

// The value of the slash operand `qualifier` of `class_` in the encoding `low` and `high`, through `value`. 1, or 0
// where nothing gives it.
//
// It comes from the field of the operand. Or it comes from the first row of the table that a field writes the operand
// through. The value in that row is at the place of the operand among the arguments of the call. Where no field gives
// it and the operand has no default, the class fixes it. It is then the value of the one choice of its list,
// `WIDEONLY "WIDE"=1`
// The field of `class_` starred at the operand `operand`, `BITS_8_31_24_Ra=*Ra`, or NULL. Such a field holds the
// operand where no other field gives it
static const TablesField *tables_field_starred(const TablesClass *class_, const char *operand)
{
    for (unsigned int each = 0u; each < class_->fields; each += 1u)
    {
        const TablesField *const starred = &class_->field[each];
        if (starred->fixed && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = tables_past_spaces(starred->operand + 1),
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operand, .ci = EMBED_FALSE))
        {
            return starred;
        }
    }
    return NULL;
}

static int tables_qualifier_value(const TablesSet *set, const TablesClass *class_, const TablesQualifier *qualifier,
                                  unsigned long long low, unsigned long long high, unsigned long long *value)
{
    const char *const operand = qualifier->operand;
    const TablesField *const field = tables_field_by_operand(class_, operand);
    if (field != NULL)
    {
        *value = tables_field_read(field, low, high);
        return 1;
    }
    for (unsigned int each = 0u; each < class_->fields; each += 1u)
    {
        size_t table_length = 0u;
        const unsigned int place = tables_call_place(&class_->field[each], operand, &table_length);
        if (place == TABLES_ROW_VALUES)
        {
            continue;
        }
        const TablesRow *const row = tables_row_first(set, class_->field[each].operand, table_length,
                                                      tables_field_read(&class_->field[each], low, high));
        if ((row == NULL) || (place >= row->values))
        {
            return 0;
        }
        *value = row->value[place];
        return 1;
    }
    const TablesField *const starred = tables_field_starred(class_, operand);
    if (starred != NULL)
    {
        *value = tables_field_read(starred, low, high);
        return 1;
    }
    if (qualifier->standing[0] != '\0')
    {
        return 0;
    }
    // the choices of the list begin at the first choice of the list at value 0 or above, by the order of the choices
    TablesChoice key = {{0}, {0}, 0ULL};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.list, .src = qualifier->list, .bytes = sizeof(key.list));
    unsigned int first = 0u;
    unsigned int past = set->choices;
    while (first < past)
    {
        const unsigned int middle = first + ((past - first) / 2u);
        if (tables_choice_order(&set->choice[middle], &key) < 0)
        {
            first = middle + 1u;
        }
        else
        {
            past = middle;
        }
    }
    if ((first >= set->choices) || (read_text_order(set->choice[first].list, key.list, TABLES_LIST_NAME) != 0))
    {
        return 0;
    }
    // the list holds one value where each of its choices names it, `ONLY64 "_64"=1, "64"=1`
    unsigned int past_value = first + 1u;
    while ((past_value < set->choices) && (set->choice[past_value].value == set->choice[first].value) &&
           (read_text_order(set->choice[past_value].list, key.list, TABLES_LIST_NAME) == 0))
    {
        past_value += 1u;
    }
    const int one = (past_value == set->choices) ||
                    (read_text_order(set->choice[past_value].list, key.list, TABLES_LIST_NAME) != 0);
    if (one)
    {
        *value = set->choice[first].value;
    }
    return one;
}

unsigned int tables_class_qualified(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                                    unsigned long long high, char *text, size_t room)
{
    VerbaLinea line = mmgr_line_over(text, room);
    unsigned int written = 0u;
    for (unsigned int each = 0u; each < class_->qualifiers; each += 1u)
    {
        const char *const name = tables_qualifier_named(set, class_, &class_->qualifier[each], low, high);
        if (name == NULL)
        {
            continue;
        }
        mmgr_line_ch(&line, '.');
        mmgr_line_put(&line, name);
        written += 1u;
    }
    (void)mmgr_line_finish(&line);
    return written;
}

const char *tables_qualifier_named(const TablesSet *set, const TablesClass *class_, const TablesQualifier *qualifier,
                                   unsigned long long low, unsigned long long high)
{
    unsigned long long value = 0ULL;
    const TablesChoice *const choice = tables_qualifier_value(set, class_, qualifier, low, high, &value)
                                           ? tables_choice_named(set, qualifier, value)
                                           : NULL;
    return (choice != NULL) ? choice->name : NULL;
}

const TablesField *tables_field_named(const TablesClass *class_, const char *name)
{
    for (unsigned int field = 0u; field < class_->fields; field += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = class_->field[field].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return &class_->field[field];
        }
    }
    return NULL;
}

const TablesField *tables_field_by_operand(const TablesClass *class_, const char *operand)
{
    for (unsigned int field = 0u; field < class_->fields; field += 1u)
    {
        if (!class_->field[field].fixed &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = class_->field[field].operand,
                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operand, .ci = EMBED_FALSE)))
        {
            return &class_->field[field];
        }
    }
    return NULL;
}

static unsigned long long tables_bits_read(unsigned long long low, unsigned long long high, unsigned int first,
                                           unsigned int last)
{
    const unsigned int width = last - first + 1u;
    const unsigned long long width_mask = (width >= 64u) ? ~0ULL : ((1ULL << width) - 1ULL);
    if (last < 64u)
    {
        return (low >> first) & width_mask;
    }
    if (first >= 64u)
    {
        return (high >> (first - 64u)) & width_mask;
    }
    // a run across the words: the low word's part under the high word's
    const unsigned int low_width = 64u - first;
    return ((low >> first) | (high << low_width)) & width_mask;
}

static void tables_bits_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                              unsigned long long value)
{
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        const unsigned long long one = (value >> (bit - first)) & 1ULL;
        if (bit < 64u)
        {
            *low = (*low & ~(1ULL << bit)) | (one << bit);
        }
        else
        {
            *high = (*high & ~(1ULL << (bit - 64u))) | (one << (bit - 64u));
        }
    }
}

unsigned long long tables_field_read(const TablesField *field, unsigned long long low, unsigned long long high)
{
    unsigned long long value = 0ULL;
    for (unsigned int run = 0u; run < field->runs; run += 1u)
    {
        const unsigned int width = field->run[run].last - field->run[run].first + 1u;
        value = (value << width) | tables_bits_read(low, high, field->run[run].first, field->run[run].last);
    }
    return value;
}

void tables_field_write(const TablesField *field, unsigned long long *low, unsigned long long *high,
                        unsigned long long value)
{
    // the low run takes the low bits of the value, because the table writes the runs last first
    unsigned int run = field->runs;
    while (run != 0u)
    {
        run -= 1u;
        const unsigned int width = field->run[run].last - field->run[run].first + 1u;
        const unsigned long long width_mask = (width >= 64u) ? ~0ULL : ((1ULL << width) - 1ULL);
        tables_bits_write(low, high, field->run[run].first, field->run[run].last, value & width_mask);
        value >>= width;
    }
}

// The kinds of a step. The first five push a value. That is a number, a field read and moved by its shift, or a field
// read bare. It is also the value at a place of the row that a field calls, or whether that row is there. The next two
// take one value and push one. The rest take two values and push one
#define TABLES_STEP_NUMBER 1u
#define TABLES_STEP_FIELD 2u
#define TABLES_STEP_FIELD_BARE 3u
#define TABLES_STEP_ROW_VALUE 4u
#define TABLES_STEP_DEFINED 5u
#define TABLES_STEP_NOT 6u
#define TABLES_STEP_NEGATED 7u
#define TABLES_STEP_PRODUCT 8u
#define TABLES_STEP_REMAINDER 9u
#define TABLES_STEP_QUOTIENT 10u
#define TABLES_STEP_SUM 11u
#define TABLES_STEP_DIFFERENCE 12u
#define TABLES_STEP_EQUAL 13u
#define TABLES_STEP_NOT_EQUAL 14u
#define TABLES_STEP_AT_MOST 15u
#define TABLES_STEP_AT_LEAST 16u
#define TABLES_STEP_BELOW 17u
#define TABLES_STEP_ABOVE 18u
#define TABLES_STEP_BOTH 19u
#define TABLES_STEP_EITHER 20u
#define TABLES_STEP_IMPLIES 21u

// The deepest stack of values that the steps of one expression need. The read refuses an expression that needs more
#define TABLES_STEP_DEPTH 64u

// A condition compiled: the text walked, and the class that the reader compiles it for. The steps go to `step`, and
// `step` is NULL in the pass that counts them. `depth` is the depth of the stack after the last step, and `deepest`
// is the most that it was. Then whether a thing that the text names is past the judgment of this reader. The reader
// does not judge a condition that names one such thing
typedef struct
{
    const char *at;
    const TablesSet *set;
    const TablesClass *class_;
    TablesStep *step;
    unsigned int steps;
    unsigned int depth;
    unsigned int deepest;
    int unjudged;
} TablesCondition;

static int tables_choice_value(const TablesSet *set, const char *list, const char *name, size_t length,
                               unsigned long long *value);

// The value that the step `step` pushes, over the encoding `low` and `high`. `*judged` goes to 0 where the step reads
// a row that the table does not hold
static long long tables_step_value(const TablesSet *set, const TablesStep *step, unsigned long long low,
                                   unsigned long long high, int *judged)
{
    switch (step->kind)
    {
    case TABLES_STEP_FIELD:
        // a field stores at max 64 bits, read as the operand it stores
        return (long long)(tables_field_read(step->field, low, high) << step->field->shift);
    case TABLES_STEP_FIELD_BARE:
        // a field stores at max 64 bits, read as the operand it stores
        return (long long)tables_field_read(step->field, low, high);
    case TABLES_STEP_ROW_VALUE: {
        const TablesRow *const row =
            tables_row_first(set, step->field->operand, step->length, tables_field_read(step->field, low, high));
        if ((row == NULL) || (step->place >= row->values))
        {
            *judged = 0;
            return 0LL;
        }
        // a value of a row is a small number, which a long long represents
        return (long long)row->value[step->place];
    }
    case TABLES_STEP_DEFINED:
        return (tables_row_first(set, step->field->operand, step->length, tables_field_read(step->field, low, high)) !=
                NULL)
                   ? 1LL
                   : 0LL;
    default:
        return step->number;
    }
}

// How a field of `class_` gives the operand `operand`, where no field stores the operand by its name. Each argument of
// `IDENTICAL(Rb,Rc)` holds the value of the field, TABLES_STEP_FIELD_BARE. Or the field writes the operand through
// the call of a table, `TABLES_opex_3(batch_t,usched_info,...)`, TABLES_STEP_ROW_VALUE. The row for the value of the
// field holds the operand at `*place`, and `*length` is the length of the name of the table.
// The first field that gives the operand is `*source`. 0 where no field gives the operand
static unsigned int tables_operand_source(const TablesClass *class_, const char *operand, const TablesField **source,
                                          unsigned int *place, size_t *length)
{
    for (unsigned int each = 0u; each < class_->fields; each += 1u)
    {
        const char *const field_operand = class_->field[each].operand;
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = field_operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "IDENTICAL(", .ci = EMBED_FALSE) &&
            (tables_argument_place(field_operand + 9, operand) != TABLES_ROW_VALUES))
        {
            *source = &class_->field[each];
            return TABLES_STEP_FIELD_BARE;
        }
        size_t table_length = 0u;
        const unsigned int at = tables_call_place(&class_->field[each], operand, &table_length);
        if (at != TABLES_ROW_VALUES)
        {
            *source = &class_->field[each];
            *place = at;
            *length = table_length;
            return TABLES_STEP_ROW_VALUE;
        }
    }
    return 0u;
}

// The value of the operand `operand` of `class_` in the encoding `low` and `high`, as tables_operand_source gives it.
// 1, or 0 where no field gives the operand or the table has no row for the value of the field
static int tables_operand_called(const TablesSet *set, const TablesClass *class_, const char *operand,
                                 unsigned long long low, unsigned long long high, unsigned long long *value)
{
    TablesStep step = {0u, 0u, 0LL, NULL, 0u};
    step.kind = tables_operand_source(class_, operand, &step.field, &step.place, &step.length);
    int judged = (step.kind != 0u);
    const long long read = judged ? tables_step_value(set, &step, low, high, &judged) : 0LL;
    if (judged)
    {
        // Explicit cast gives back the bits of the field or the row that tables_step_value read
        *value = (unsigned long long)read;
    }
    return judged;
}

int tables_operand_read(const TablesSet *set, const TablesClass *class_, const char *operand, unsigned long long low,
                        unsigned long long high, unsigned long long *value)
{
    const TablesField *const field = tables_field_by_operand(class_, operand);
    if (field != NULL)
    {
        *value = tables_field_read(field, low, high) << field->shift;
        return 1;
    }
    if (tables_operand_called(set, class_, operand, low, high, value))
    {
        return 1;
    }
    const TablesField *const starred = tables_field_starred(class_, operand);
    if (starred != NULL)
    {
        *value = tables_field_read(starred, low, high);
        return 1;
    }
    return 0;
}

// The field of `class_` that writes through the call of the table named by the `length` bytes at `table`, or NULL
static const TablesField *tables_field_calling(const TablesClass *class_, const char *table, size_t length)
{
    for (unsigned int each = 0u; each < class_->fields; each += 1u)
    {
        const TablesField *const field = &class_->field[each];
        if ((tables_call_length(field) == length) && (read_text_order(field->operand, table, length) == 0))
        {
            return field;
        }
    }
    return NULL;
}

// the registers' own constants, as a condition names them after the backquote: RZ, R<n>, URZ, UR<n>, PT and UPT
#define TABLES_REGISTER_ZERO 255LL
#define TABLES_UNIFORM_ZERO 63LL
#define TABLES_PREDICATE_TRUE 7LL
#define TABLES_REGISTER_COUNT 256LL
#define TABLES_UNIFORM_COUNT 64LL

static void tables_condition_spaces(TablesCondition *condition)
{
    while (*condition->at == ' ')
    {
        condition->at += 1;
    }
}

// 1 where the text at the place of the condition starts with `word`, and the call then steps over it
static int tables_condition_word(TablesCondition *condition, const char *word)
{
    tables_condition_spaces(condition);
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (read_text_order(condition->at, word, (size_t)(length)) != 0)
    {
        return 0;
    }
    condition->at += length;
    return 1;
}

// the bytes of a name at the place of `condition`, of TABLES_DOTTED_CHARACTERS
static size_t tables_condition_name_length(const TablesCondition *condition)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = condition->at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = TABLES_DOTTED_CHARACTERS);
}

// The `length` bytes at the place of `condition` copied into `text`, with room for `room`, and the place moved past
// them. 1, or 0 where they pass the room, with `text` then empty
static int tables_condition_copied(TablesCondition *condition, size_t length, char *text, size_t room)
{
    const int fits = (length < room);
    const size_t copied = fits ? length : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = condition->at, .bytes = copied);
    text[copied] = '\0';
    condition->at += length;
    return fits;
}

// a constant after the backquote, `` `Register@RZ ``, `` `SZ_U8_S8_U16_S16_32_64@"64" ``. It is the own constant of the
// registers by name, or the value of a choice of a list. The reader leaves all else undecided, a list or a value past
// its room too
static long long tables_condition_constant(TablesCondition *condition)
{
    char list[TABLES_LIST_NAME];
    char value[TABLES_NAME];
    if (!tables_condition_copied(condition, tables_condition_name_length(condition), list, sizeof(list)) ||
        (*condition->at != '@'))
    {
        condition->unjudged = 1;
        return 0LL;
    }
    condition->at += 1;
    const int quoted = (*condition->at == '"');
    condition->at += quoted ? 1 : 0;
    // a quoted value runs to its quote, a parenthesis or a space, and a bare value is a name
    const size_t length = quoted ? EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = condition->at,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\") ")
                                 : tables_condition_name_length(condition);
    if (!tables_condition_copied(condition, length, value, sizeof(value)))
    {
        condition->unjudged = 1;
        return 0LL;
    }
    condition->at += (quoted && (*condition->at == '"')) ? 1 : 0;
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = list, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "Register",
                   .ci = EMBED_FALSE))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "RZ",
                       .ci = EMBED_FALSE))
        {
            return TABLES_REGISTER_ZERO;
        }
        if (value[0] == 'R')
        {
            // Explicit cast widens the signed word of the read to the long long of the constant
            return (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = value + 1, .end = NULL);
        }
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = list, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = "UniformRegister", .ci = EMBED_FALSE))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "URZ",
                       .ci = EMBED_FALSE))
        {
            return TABLES_UNIFORM_ZERO;
        }
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "UR",
                       .ci = EMBED_FALSE))
        {
            // Explicit cast widens the signed word of the read to the long long of the constant
            return (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = value + 2, .end = NULL);
        }
    }
    if (((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = list, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "Predicate",
                     .ci = EMBED_FALSE)) &&
         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "PT",
                     .ci = EMBED_FALSE))) ||
        ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = list, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                     .other = "UniformPredicate", .ci = EMBED_FALSE)) &&
         (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "UPT",
                     .ci = EMBED_FALSE))))
    {
        return TABLES_PREDICATE_TRUE;
    }
    // any other list, by the value that the list line of the head gives its choice of that name. The name of a list
    // does not give the values: SZ_U32_32_S32_U64_64_S64_F32FTZRN_F16x2RN_F64RN gives U64 the value 2, not 3
    unsigned long long chosen = 0ULL;
    if (tables_choice_value(condition->set, list, value,
                            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                            &chosen))
    {
        // a choice's value is a small number, which a long long represents
        return (long long)chosen;
    }
    condition->unjudged = 1;
    return 0LL;
}

static void tables_condition_implies(TablesCondition *condition);

// One step of `kind` put after the steps of `condition`. The pass that counts the steps only counts it. A step of a
// value adds one to the depth of the stack, and a step of two values takes one off it
static void tables_condition_step(TablesCondition *condition, unsigned int kind, long long number,
                                  const TablesField *field, unsigned int place, size_t length)
{
    if (condition->step != NULL)
    {
        TablesStep *const step = &condition->step[condition->steps];
        step->kind = kind;
        step->place = place;
        step->number = number;
        step->field = field;
        step->length = length;
    }
    condition->steps += 1u;
    if (kind <= TABLES_STEP_DEFINED)
    {
        condition->depth += 1u;
    }
    else if (kind > TABLES_STEP_NEGATED)
    {
        condition->depth -= 1u;
    }
    condition->deepest = (condition->depth > condition->deepest) ? condition->depth : condition->deepest;
}

// a number pushed, the value of a primary that the text gives whole
static void tables_condition_number(TablesCondition *condition, long long number)
{
    tables_condition_step(condition, TABLES_STEP_NUMBER, number, NULL, 0u, 0u);
}

// a primary that is past the judgment of this reader. Its zero holds the place of the value on the stack
static void tables_condition_unread(TablesCondition *condition)
{
    condition->unjudged = 1;
    tables_condition_number(condition, 0LL);
}

// An operand of the class by name. A field of the class stores it, or a field gives it through IDENTICAL or the call
// of a table, as tables_operand_source gives it. The reader leaves all else undecided
static void tables_condition_operand(TablesCondition *condition)
{
    char operand[TABLES_NAME];
    const size_t length = tables_condition_name_length(condition);
    const int fits = tables_condition_copied(condition, length, operand, sizeof(operand));
    const TablesField *const field =
        (fits && (length != 0u)) ? tables_field_by_operand(condition->class_, operand) : NULL;
    if (field != NULL)
    {
        tables_condition_step(condition, TABLES_STEP_FIELD, 0LL, field, 0u, 0u);
        return;
    }
    const TablesField *source = NULL;
    unsigned int place = 0u;
    size_t table_length = 0u;
    const unsigned int kind = (fits && (length != 0u))
                                  ? tables_operand_source(condition->class_, operand, &source, &place, &table_length)
                                  : 0u;
    if (kind != 0u)
    {
        tables_condition_step(condition, kind, 0LL, source, place, table_length);
        return;
    }
    // a name that no field of the class comes from, a name past its room, or no name where the line must have one
    condition->at += (length == 0u && *condition->at != '\0') ? 1 : 0;
    tables_condition_unread(condition);
}

// A primary: a parenthesized condition, a number, a constant after a backquote, or a register count after a percent.
// It can also be `DEFINED` and the call of a table. That is 1 where a row of the table gives the value of the field
// that writes through the call. Else it is an operand of the class, read from the encoding
static void tables_condition_primary(TablesCondition *condition)
{
    tables_condition_spaces(condition);
    if (tables_condition_word(condition, "DEFINED "))
    {
        tables_condition_spaces(condition);
        const char *const table = condition->at;
        const size_t length = tables_condition_name_length(condition);
        const char *const close = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = table + length,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ')');
        const TablesField *const field = ((length != 0u) && (table[length] == '(') && (close != NULL))
                                             ? tables_field_calling(condition->class_, table, length)
                                             : NULL;
        condition->at = (close != NULL) ? (close + 1) : (table + length);
        if (field == NULL)
        {
            tables_condition_unread(condition);
            return;
        }
        tables_condition_step(condition, TABLES_STEP_DEFINED, 0LL, field, 0u, length);
        return;
    }
    if (*condition->at == '(')
    {
        condition->at += 1;
        tables_condition_implies(condition);
        tables_condition_spaces(condition);
        if (*condition->at == ')')
        {
            condition->at += 1;
        }
        else
        {
            condition->unjudged = 1;
        }
        return;
    }
    // Explicit cast reads the byte as its code point
    if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)*condition->at))
    {
        const char *end = NULL;
        // The text opens with a digit, and so the read has no sign. Explicit cast carries the unsigned word to the
        // long long of the constant
        const long long value =
            (long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = condition->at, .end = &end, .base = 0u);
        condition->at = end;
        tables_condition_number(condition, value);
        return;
    }
    if (*condition->at == '`')
    {
        condition->at += 1;
        tables_condition_number(condition, tables_condition_constant(condition));
        return;
    }
    if (*condition->at == '%')
    {
        condition->at += 1;
        if (tables_condition_word(condition, "MAX_REG_COUNT"))
        {
            tables_condition_number(condition, TABLES_REGISTER_COUNT);
            return;
        }
        if (tables_condition_word(condition, "MAX_UNIFORM_REG_COUNT"))
        {
            tables_condition_number(condition, TABLES_UNIFORM_COUNT);
            return;
        }
        condition->at += tables_condition_name_length(condition);
        tables_condition_unread(condition);
        return;
    }
    tables_condition_operand(condition);
}

static void tables_condition_unary(TablesCondition *condition)
{
    tables_condition_spaces(condition);
    if ((*condition->at == '!') && (condition->at[1] != '='))
    {
        condition->at += 1;
        tables_condition_unary(condition);
        tables_condition_step(condition, TABLES_STEP_NOT, 0LL, NULL, 0u, 0u);
        return;
    }
    if (*condition->at == '-')
    {
        condition->at += 1;
        tables_condition_unary(condition);
        tables_condition_step(condition, TABLES_STEP_NEGATED, 0LL, NULL, 0u, 0u);
        return;
    }
    tables_condition_primary(condition);
}

static void tables_condition_product(TablesCondition *condition)
{
    tables_condition_unary(condition);
    for (;;)
    {
        tables_condition_spaces(condition);
        unsigned int kind = 0u;
        if (*condition->at == '*')
        {
            kind = TABLES_STEP_PRODUCT;
        }
        else if ((*condition->at == '%') && (condition->at[1] != 'M'))
        {
            kind = TABLES_STEP_REMAINDER;
        }
        else if (*condition->at == '/')
        {
            kind = TABLES_STEP_QUOTIENT;
        }
        else
        {
            return;
        }
        condition->at += 1;
        tables_condition_unary(condition);
        tables_condition_step(condition, kind, 0LL, NULL, 0u, 0u);
    }
}

static void tables_condition_sum(TablesCondition *condition)
{
    tables_condition_product(condition);
    for (;;)
    {
        tables_condition_spaces(condition);
        unsigned int kind = 0u;
        if (*condition->at == '+')
        {
            kind = TABLES_STEP_SUM;
        }
        else if ((*condition->at == '-') && (condition->at[1] != '>'))
        {
            kind = TABLES_STEP_DIFFERENCE;
        }
        else
        {
            return;
        }
        condition->at += 1;
        tables_condition_product(condition);
        tables_condition_step(condition, kind, 0LL, NULL, 0u, 0u);
    }
}

// The comparison operators in the order that the reader tries them, and the step of each. A two-byte operator comes
// before the one-byte operator that it starts with
static const struct
{
    const char *word;
    unsigned int kind;
} s_tables_compared[] = {
    {"==", TABLES_STEP_EQUAL},    {"!=", TABLES_STEP_NOT_EQUAL}, {"<=", TABLES_STEP_AT_MOST},
    {">=", TABLES_STEP_AT_LEAST}, {"<", TABLES_STEP_BELOW},      {">", TABLES_STEP_ABOVE},
};

static void tables_condition_compared(TablesCondition *condition)
{
    tables_condition_sum(condition);
    tables_condition_spaces(condition);
    for (unsigned int each = 0u; each < (sizeof(s_tables_compared) / sizeof(s_tables_compared[0])); each += 1u)
    {
        // a one-byte operator is not the first byte of a shift, `<<` or `>>`
        const int shift = (s_tables_compared[each].word[1] == '\0') && (condition->at[1] == condition->at[0]);
        if (!shift && tables_condition_word(condition, s_tables_compared[each].word))
        {
            tables_condition_sum(condition);
            tables_condition_step(condition, s_tables_compared[each].kind, 0LL, NULL, 0u, 0u);
            return;
        }
    }
}

static void tables_condition_both(TablesCondition *condition)
{
    tables_condition_compared(condition);
    while (tables_condition_word(condition, "&&"))
    {
        tables_condition_compared(condition);
        tables_condition_step(condition, TABLES_STEP_BOTH, 0LL, NULL, 0u, 0u);
    }
}

static void tables_condition_either(TablesCondition *condition)
{
    tables_condition_both(condition);
    while (tables_condition_word(condition, "||"))
    {
        tables_condition_both(condition);
        tables_condition_step(condition, TABLES_STEP_EITHER, 0LL, NULL, 0u, 0u);
    }
}

// `left -> right`: the right is true where the left is, and the whole is true where the left is not
static void tables_condition_implies(TablesCondition *condition)
{
    tables_condition_either(condition);
    if (tables_condition_word(condition, "->"))
    {
        tables_condition_implies(condition);
        tables_condition_step(condition, TABLES_STEP_IMPLIES, 0LL, NULL, 0u, 0u);
    }
}

// The value of the step `kind` of two values over `left` and `right`. `*judged` goes to 0 on a division by zero
static long long tables_step_joined(unsigned int kind, long long left, long long right, int *judged)
{
    switch (kind)
    {
    case TABLES_STEP_PRODUCT:
        return left * right;
    case TABLES_STEP_REMAINDER:
        *judged = *judged && (right != 0LL);
        return (right != 0LL) ? (left % right) : 0LL;
    case TABLES_STEP_QUOTIENT:
        *judged = *judged && (right != 0LL);
        return (right != 0LL) ? (left / right) : 0LL;
    case TABLES_STEP_SUM:
        return left + right;
    case TABLES_STEP_DIFFERENCE:
        return left - right;
    case TABLES_STEP_EQUAL:
        return (left == right) ? 1LL : 0LL;
    case TABLES_STEP_NOT_EQUAL:
        return (left != right) ? 1LL : 0LL;
    case TABLES_STEP_AT_MOST:
        return (left <= right) ? 1LL : 0LL;
    case TABLES_STEP_AT_LEAST:
        return (left >= right) ? 1LL : 0LL;
    case TABLES_STEP_BELOW:
        return (left < right) ? 1LL : 0LL;
    case TABLES_STEP_ABOVE:
        return (left > right) ? 1LL : 0LL;
    case TABLES_STEP_BOTH:
        return ((left != 0LL) && (right != 0LL)) ? 1LL : 0LL;
    case TABLES_STEP_EITHER:
        return ((left != 0LL) || (right != 0LL)) ? 1LL : 0LL;
    default:
        return ((left == 0LL) || (right != 0LL)) ? 1LL : 0LL;
    }
}

// The value of the run of `count` steps of `set` from `first`, over the encoding `low` and `high`, into `*value`. 1,
// or 0 where the reader does not judge the expression. That is a run of no steps, a row that a table does not hold,
// or a division by zero
static int tables_steps_run(const TablesSet *set, unsigned int first, unsigned int count, unsigned long long low,
                            unsigned long long high, long long *value)
{
    long long stack[TABLES_STEP_DEPTH];
    unsigned int depth = 0u;
    int judged = (count != 0u);
    const TablesStep *const step = &set->step[first];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int kind = step[at].kind;
        if (kind <= TABLES_STEP_DEFINED)
        {
            stack[depth] = tables_step_value(set, &step[at], low, high, &judged);
            depth += 1u;
        }
        else if (kind == TABLES_STEP_NOT)
        {
            stack[depth - 1u] = (stack[depth - 1u] == 0LL) ? 1LL : 0LL;
        }
        else if (kind == TABLES_STEP_NEGATED)
        {
            stack[depth - 1u] = -stack[depth - 1u];
        }
        else
        {
            depth -= 1u;
            stack[depth - 1u] = tables_step_joined(kind, stack[depth - 1u], stack[depth], &judged);
        }
    }
    *value = (depth != 0u) ? stack[0] : 0LL;
    return judged;
}

// The steps of the expression `text` of `class_`, put at `step` + `*steps`, where `step` is not NULL. The call adds
// the count of them to `*steps`, and gives the run through `*first` and `*count`. The count is 0 where the reader does
// not judge the expression, though the steps keep their room. 1, or 0 where the expression needs a stack deeper than
// TABLES_STEP_DEPTH
static int tables_expression_compiled(const TablesSet *set, const TablesClass *class_, const char *text,
                                      TablesStep *step, unsigned int *steps, unsigned int *first, unsigned int *count)
{
    TablesCondition condition = {text, set, class_, (step != NULL) ? (step + *steps) : NULL, 0u, 0u, 0u, 0};
    tables_condition_implies(&condition);
    tables_condition_spaces(&condition);
    // text left over is a condition this reader did not read whole, and does not judge
    condition.unjudged = condition.unjudged || (*condition.at != '\0');
    *first = *steps;
    *count = condition.unjudged ? 0u : condition.steps;
    *steps += condition.steps;
    return condition.deepest <= TABLES_STEP_DEPTH;
}

// The steps of every condition and every mask of `set`. The call counts them in one pass, takes one persistent cell at
// the count, and fills it in a second pass, as tables_opcodes_kept does. The set holds the cell for as long as it
// holds its classes. 1, or 0 where there was no memory or an expression needs a stack deeper than TABLES_STEP_DEPTH
static int tables_steps_kept(TablesSet *set)
{
    unsigned int counted = 0u;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        if (pass == 1u)
        {
            set->step = (TablesStep *)tables_cell(counted, sizeof(TablesStep), PLATFORM_TIER_PERSISTENT);
            if (set->step == NULL)
            {
                return 0;
            }
            set->steps = counted;
        }
        TablesStep *const step = (pass == 1u) ? set->step : NULL;
        unsigned int steps = 0u;
        for (unsigned int place = 0u; place < set->count; place += 1u)
        {
            TablesClass *const class_ = &set->class_[place];
            for (unsigned int at = 0u; at < class_->conditions; at += 1u)
            {
                TablesClassCondition *const kept = &set->condition[class_->condition_first + at];
                if (!tables_expression_compiled(set, class_, kept->text, step, &steps, &kept->step_first, &kept->steps))
                {
                    return tables_refused(set, kept->text);
                }
            }
            class_->mask_step_first = steps;
            class_->mask_steps = 0u;
            if ((class_->mask[0] != '\0') && !tables_expression_compiled(set, class_, class_->mask, step, &steps,
                                                                         &class_->mask_step_first, &class_->mask_steps))
            {
                return tables_refused(set, class_->mask);
            }
        }
        counted = steps;
    }
    return 1;
}

int tables_class_legal(const TablesSet *set, const TablesClass *class_, unsigned long long low, unsigned long long high,
                       const char **failed)
{
    for (unsigned int at = 0u; at < class_->conditions; at += 1u)
    {
        const TablesClassCondition *const kept = &set->condition[class_->condition_first + at];
        if (kept->encoding)
        {
            continue;
        }
        long long implied = 0LL;
        if (tables_steps_run(set, kept->step_first, kept->steps, low, high, &implied) && (implied == 0LL))
        {
            if (failed != NULL)
            {
                *failed = kept->text;
            }
            return 0;
        }
    }
    return 1;
}

// the list that the FORMAT of `class_` names for the operand `operand`, `Register:Rd` or `/FMT("S32"):fmt`, or NULL
static const char *tables_operand_list(const TablesClass *class_, const char *operand)
{
    for (unsigned int each = 0u; each < class_->format_operands; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = class_->format_operand[each].operand,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operand, .ci = EMBED_FALSE))
        {
            return class_->format_operand[each].list;
        }
    }
    for (unsigned int each = 0u; each < class_->qualifiers; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = class_->qualifier[each].operand,
                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = operand, .ci = EMBED_FALSE))
        {
            return class_->qualifier[each].list;
        }
    }
    return NULL;
}

// the place of the first choice of `set` at or past the list `list` and the value `value`, by tables_choice_order
static unsigned int tables_choice_from(const TablesSet *set, const char *list, unsigned long long value)
{
    TablesChoice key = {{0}, {0}, value};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.list, .src = list, .bytes = sizeof(key.list));
    unsigned int low = 0u;
    unsigned int high = set->choices;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (tables_choice_order(&set->choice[middle], &key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// 1 where the list `list` names a choice of the value `value`, or where the set holds no choice of the list
static int tables_list_holds(const TablesSet *set, const char *list, unsigned long long value)
{
    const unsigned int first = tables_choice_from(set, list, 0ULL);
    if ((first >= set->choices) || (read_text_order(set->choice[first].list, list, TABLES_LIST_NAME) != 0))
    {
        return 1;
    }
    const unsigned int at = tables_choice_from(set, list, value);
    return (at < set->choices) && (read_text_order(set->choice[at].list, list, TABLES_LIST_NAME) == 0) &&
           (set->choice[at].value == value);
}

unsigned int tables_choices_of(const TablesSet *set, const char *list, const TablesChoice **first)
{
    const unsigned int start = tables_choice_from(set, list, 0ULL);
    unsigned int end = start;
    while ((end < set->choices) && (read_text_order(set->choice[end].list, list, TABLES_LIST_NAME) == 0))
    {
        end += 1u;
    }
    *first = (start < set->choices) ? &set->choice[start] : NULL;
    return end - start;
}

const char *tables_choice_name(const TablesSet *set, const char *list, unsigned long long value)
{
    const char *name = NULL;
    for (unsigned int at = tables_choice_from(set, list, value);
         (at < set->choices) && (read_text_order(set->choice[at].list, list, TABLES_LIST_NAME) == 0) &&
         (set->choice[at].value == value);
         at += 1u)
    {
        name = set->choice[at].name;
    }
    return name;
}

int tables_choice_valued(const TablesSet *set, const char *list, const char *name, size_t length,
                         unsigned long long *value)
{
    return tables_choice_value(set, list, name, length, value);
}

unsigned int tables_rows_of(const TablesSet *set, const char *table, size_t length, const TablesRow **first)
{
    *first = NULL;
    TablesRow key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .bytes = sizeof(key), .val = 0);
    if (!tables_name_copied(key.table, table, length))
    {
        return 0u;
    }
    // the first row of the table, the one of the lowest result, by tables_row_order
    unsigned int start = 0u;
    unsigned int above = set->rows;
    while (start < above)
    {
        const unsigned int middle = start + ((above - start) / 2u);
        if (read_text_order(set->row[middle].table, key.table, TABLES_NAME) < 0)
        {
            start = middle + 1u;
        }
        else
        {
            above = middle;
        }
    }
    unsigned int end = start;
    while ((end < set->rows) && (read_text_order(set->row[end].table, key.table, TABLES_NAME) == 0))
    {
        end += 1u;
    }
    *first = (end != start) ? &set->row[start] : NULL;
    return end - start;
}

int tables_class_masked(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                        unsigned long long high)
{
    long long masked = 0LL;
    return tables_steps_run(set, class_->mask_step_first, class_->mask_steps, low, high, &masked) && (masked != 0LL);
}

// The rule that `field` of `class_` breaks in the encoding `low` and `high`, one TABLES_RULE_ bit. It is 0 where the
// field breaks none, or where the reader cannot read what the field must hold
static unsigned int tables_field_broken(const TablesSet *set, const TablesClass *class_, const TablesField *field,
                                        unsigned long long low, unsigned long long high)
{
    const unsigned long long value = tables_field_read(field, low, high);
    const char *const operand = field->operand;
    // Explicit cast reads the byte as its code point
    if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)operand[0]))
    {
        const unsigned long long fixed =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = operand, .end = NULL, .base = 0);
        return (value != fixed) ? TABLES_RULE_FIXED : 0u;
    }
    if (field->fixed)
    {
        const char *const starred = tables_past_spaces(operand + 1);
        unsigned long long wanted = 0ULL;
        // Explicit cast reads the byte as its code point
        if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)starred[0]))
        {
            wanted = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = starred, .end = NULL, .base = 0);
            return (value != wanted) ? TABLES_RULE_DEFAULT : 0u;
        }
        else
        {
            // a starred operand with a list holds a value that its list names, as /HIONLY_lea:hilo holds 1 only
            const char *const list = tables_operand_list(class_, starred);
            if ((list != NULL) && !tables_list_holds(set, list, value))
            {
                return TABLES_RULE_STARRED;
            }
            const TablesField *const source = tables_field_by_operand(class_, starred);
            if (source != NULL)
            {
                wanted = tables_field_read(source, low, high);
            }
            else if (!tables_operand_called(set, class_, starred, low, high, &wanted))
            {
                return 0u;
            }
        }
        return (value != wanted) ? TABLES_RULE_STARRED : 0u;
    }
    const size_t call = tables_call_length(field);
    if (call != 0u)
    {
        const int table = EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = "TABLES_", .ci = EMBED_FALSE);
        return (table && (tables_row_first(set, operand, call, value) == NULL)) ? TABLES_RULE_ROW : 0u;
    }
    const char *const list = tables_operand_list(class_, operand);
    return ((list != NULL) && !tables_list_holds(set, list, value)) ? TABLES_RULE_CHOICE : 0u;
}

// The REGISTER and ENCODING bits that the encoding `low` and `high` breaks under the conditions of `class_`. The call
// counts the conditions that it cannot judge into `judgment->unjudged`. It names the first condition that broke a rule
// through `judgment->failed`, where that is NULL
static unsigned int tables_conditions_broken(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                                             unsigned long long high, TablesJudgment *judgment)
{
    unsigned int broken = 0u;
    for (unsigned int at = 0u; at < class_->conditions; at += 1u)
    {
        const TablesClassCondition *const kept = &set->condition[class_->condition_first + at];
        long long implied = 0LL;
        if (!tables_steps_run(set, kept->step_first, kept->steps, low, high, &implied))
        {
            judgment->unjudged += 1u;
            continue;
        }
        if (implied == 0LL)
        {
            broken |= kept->encoding ? TABLES_RULE_ENCODING : TABLES_RULE_REGISTER;
            judgment->failed = (judgment->failed == NULL) ? kept->text : judgment->failed;
        }
    }
    return broken;
}

// The TABLES_RULE_ bits that the encoding `low` and `high` breaks under `class_`. The call counts the conditions that
// it cannot judge into `judgment->unjudged`, and names the first field or condition that broke a rule through
// `judgment->failed`. The call judges the conditions only where `rules` holds REGISTER or ENCODING, because no other
// rule comes from a condition
static unsigned int tables_class_broken(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                                        unsigned long long high, unsigned int rules, TablesJudgment *judgment)
{
    unsigned int broken = 0u;
    judgment->unjudged = 0u;
    judgment->failed = NULL;
    for (unsigned int each = 0u; each < class_->fields; each += 1u)
    {
        const unsigned int field = tables_field_broken(set, class_, &class_->field[each], low, high);
        if ((field != 0u) && (judgment->failed == NULL))
        {
            judgment->failed = class_->field[each].name;
        }
        broken |= field;
    }
    if ((rules & (TABLES_RULE_REGISTER | TABLES_RULE_ENCODING)) != 0u)
    {
        broken |= tables_conditions_broken(set, class_, low, high, judgment);
    }
    if (((low & class_->unused_low) != 0ULL) || ((high & class_->unused_high) != 0ULL))
    {
        broken |= TABLES_RULE_UNUSED;
        judgment->failed = (judgment->failed == NULL) ? class_->unused : judgment->failed;
    }
    return broken;
}

// the count of the bits set in `bits`
static unsigned int tables_bits_counted(unsigned int bits)
{
    unsigned int count = 0u;
    while (bits != 0u)
    {
        bits &= bits - 1u;
        count += 1u;
    }
    return count;
}

// The rank of the rules `broken` under the rules `rules` that make an encoding illegal: each rule of `rules` weighs
// more than all the other rules together
static unsigned int tables_rules_ranked(unsigned int broken, unsigned int rules)
{
    return (tables_bits_counted(broken & rules) * 16u) + tables_bits_counted(broken & ~rules);
}

int tables_class_judged(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                        unsigned long long high, TablesJudgment *judgment)
{
    for (unsigned int each = 0u; each < class_->fields; each += 1u)
    {
        const TablesField *const field = &class_->field[each];
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = field->operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "Opcode", .ci = EMBED_FALSE) &&
            (tables_field_read(field, low, high) == class_->opcode))
        {
            judgment->class_ = class_;
            judgment->unjudged = 0u;
            judgment->failed = NULL;
            judgment->broken = tables_class_broken(set, class_, low, high, TABLES_RULES_EVERY, judgment);
            return 1;
        }
    }
    return 0;
}

void tables_encoding_judged(const TablesSet *set, unsigned long long low, unsigned long long high, unsigned int rules,
                            TablesJudgment *judgment)
{
    judgment->class_ = NULL;
    judgment->broken = TABLES_RULE_NO_CLASS;
    judgment->unjudged = 0u;
    judgment->failed = NULL;
    // the class with the lowest place that keeps `rules`
    TablesJudgment kept = {NULL, 0u, 0u, NULL};
    unsigned int kept_place = set->count;
    unsigned int layout = 0u;
    while (layout < set->opcodes)
    {
        const TablesOpcode *const head = &set->opcode[layout];
        const TablesOpcode key = {head->field, tables_field_read(head->field, low, high), 0u, 0u};
        unsigned int below = layout;
        unsigned int above = head->layout_end;
        while (below < above)
        {
            const unsigned int middle = below + ((above - below) / 2u);
            if (tables_opcode_order(&set->opcode[middle], &key) < 0)
            {
                below = middle + 1u;
            }
            else
            {
                above = middle;
            }
        }
        // every class of the layout with this opcode, in the order of their places
        for (unsigned int at = below; (at < head->layout_end) && (set->opcode[at].value == key.value); at += 1u)
        {
            const unsigned int place = set->opcode[at].place;
            if (place >= kept_place)
            {
                break;
            }
            const TablesClass *const class_ = &set->class_[place];
            // the vendor's disassembler reads no encoding by an alternate class
            if (class_->alternate)
            {
                continue;
            }
            TablesJudgment judged = {class_, 0u, 0u, NULL};
            judged.broken = tables_class_broken(set, class_, low, high, rules, &judged);
            if ((judged.broken & rules) == 0u)
            {
                kept = judged;
                kept_place = place;
                break;
            }
            if ((judgment->class_ == NULL) ||
                (tables_rules_ranked(judged.broken, rules) < tables_rules_ranked(judgment->broken, rules)))
            {
                *judgment = judged;
            }
        }
        layout = head->layout_end;
    }
    if (kept.class_ != NULL)
    {
        *judgment = kept;
    }
}

// 1 where a run of `field` holds a bit of `first` to `last`
static int tables_field_over(const TablesField *field, unsigned int first, unsigned int last)
{
    for (unsigned int run = 0u; run < field->runs; run += 1u)
    {
        if ((field->run[run].first <= last) && (field->run[run].last >= first))
        {
            return 1;
        }
    }
    return 0;
}

// The values of the run `first` to `last` under which `class_` breaks none of `rules` in the encoding `low` and
// `high`, one bit each. A field outside the run that reads only its own bits gives the same rule for each value. The
// call judges such a field once. It judges each other field, the conditions and the unused bits for each value
static unsigned long long tables_class_values(const TablesSet *set, const TablesClass *class_, unsigned long long low,
                                              unsigned long long high, unsigned int first, unsigned int last,
                                              unsigned int rules)
{
    for (unsigned int each = 0u; each < class_->fields; each += 1u)
    {
        const TablesField *const field = &class_->field[each];
        if (!field->fixed && !tables_field_over(field, first, last) &&
            ((tables_field_broken(set, class_, field, low, high) & rules) != 0u))
        {
            return 0ULL;
        }
    }
    const unsigned long long values = 1ULL << (last - first + 1u);
    unsigned long long legal = 0ULL;
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        unsigned long long value_low = low;
        unsigned long long value_high = high;
        tables_bits_write(&value_low, &value_high, first, last, value);
        unsigned int broken = 0u;
        for (unsigned int each = 0u; (each < class_->fields) && ((broken & rules) == 0u); each += 1u)
        {
            const TablesField *const field = &class_->field[each];
            if (field->fixed || tables_field_over(field, first, last))
            {
                broken |= tables_field_broken(set, class_, field, value_low, value_high);
            }
        }
        if (((broken & rules) == 0u) && ((rules & (TABLES_RULE_REGISTER | TABLES_RULE_ENCODING)) != 0u))
        {
            TablesJudgment judgment = {class_, 0u, 0u, NULL};
            broken |= tables_conditions_broken(set, class_, value_low, value_high, &judgment);
        }
        if (((value_low & class_->unused_low) != 0ULL) || ((value_high & class_->unused_high) != 0ULL))
        {
            broken |= TABLES_RULE_UNUSED;
        }
        legal |= ((broken & rules) == 0u) ? (1ULL << value) : 0ULL;
    }
    return legal;
}

// tables_encoding_judged reads an encoding legal where a class that is not an alternate breaks none of the rules. Thus
// a value is legal where any such class reads it legal. Where an opcode field holds a bit of the run, the classes
// differ by value, and the call judges each value whole
unsigned long long tables_values_legal(const TablesSet *set, unsigned long long low, unsigned long long high,
                                       unsigned int first, unsigned int width, unsigned int rules)
{
    const unsigned int last = first + width - 1u;
    const unsigned long long values = 1ULL << width;
    const unsigned long long every = (width >= 6u) ? ~0ULL : ((1ULL << values) - 1ULL);
    unsigned long long legal = 0ULL;
    for (unsigned int layout = 0u; layout < set->opcodes; layout = set->opcode[layout].layout_end)
    {
        if (tables_field_over(set->opcode[layout].field, first, last))
        {
            for (unsigned long long value = 0ULL; value < values; value += 1ULL)
            {
                unsigned long long value_low = low;
                unsigned long long value_high = high;
                tables_bits_write(&value_low, &value_high, first, last, value);
                TablesJudgment judgment;
                tables_encoding_judged(set, value_low, value_high, rules, &judgment);
                legal |= ((judgment.class_ != NULL) && ((judgment.broken & rules) == 0u)) ? (1ULL << value) : 0ULL;
            }
            return legal;
        }
    }
    unsigned int layout = 0u;
    while ((layout < set->opcodes) && (legal != every))
    {
        const TablesOpcode *const head = &set->opcode[layout];
        const TablesOpcode key = {head->field, tables_field_read(head->field, low, high), 0u, 0u};
        unsigned int below = layout;
        unsigned int above = head->layout_end;
        while (below < above)
        {
            const unsigned int middle = below + ((above - below) / 2u);
            if (tables_opcode_order(&set->opcode[middle], &key) < 0)
            {
                below = middle + 1u;
            }
            else
            {
                above = middle;
            }
        }
        // every class of the layout with this opcode. The vendor's disassembler reads no encoding by an alternate class
        for (unsigned int at = below;
             (at < head->layout_end) && (set->opcode[at].value == key.value) && (legal != every); at += 1u)
        {
            const TablesClass *const class_ = &set->class_[set->opcode[at].place];
            if (!class_->alternate)
            {
                legal |= tables_class_values(set, class_, low, high, first, last, rules);
            }
        }
        layout = head->layout_end;
    }
    return legal;
}

// For each layout, the call reads the opcode of the encoding and searches the layout's opcodes for the first equal one.
// The first equal one has the lowest place, and the lowest place of all layouts is the first class in the text
const TablesClass *tables_class_of(const TablesSet *set, unsigned long long low, unsigned long long high)
{
    unsigned int first = set->count;
    unsigned int layout = 0u;
    while (layout < set->opcodes)
    {
        const TablesOpcode *const head = &set->opcode[layout];
        const TablesOpcode key = {head->field, tables_field_read(head->field, low, high), 0u, 0u};
        unsigned int below = layout;
        unsigned int above = head->layout_end;
        while (below < above)
        {
            const unsigned int middle = below + ((above - below) / 2u);
            if (tables_opcode_order(&set->opcode[middle], &key) < 0)
            {
                below = middle + 1u;
            }
            else
            {
                above = middle;
            }
        }
        if ((below < head->layout_end) && (set->opcode[below].value == key.value) && (set->opcode[below].place < first))
        {
            first = set->opcode[below].place;
        }
        layout = head->layout_end;
    }
    return (first < set->count) ? &set->class_[first] : NULL;
}

const TablesClass *tables_class_named(const TablesSet *set, const char *name)
{
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = set->class_[at].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return &set->class_[at];
        }
    }
    return NULL;
}

// 1 where the name `name`, read to its terminator, is the `length` bytes at `text`
static int tables_name_is(const char *name, const char *text, size_t length)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR) == length) &&
           (read_text_order(name, text, length) == 0);
}

// the value of the choice of the list `list` named by the `length` bytes at `name`, through `value`: 1, or 0 where the
// list names no such choice. The choices of the list begin at its first choice at value 0 or above
static int tables_choice_value(const TablesSet *set, const char *list, const char *name, size_t length,
                               unsigned long long *value)
{
    TablesChoice key = {{0}, {0}, 0ULL};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key.list, .src = list, .bytes = sizeof(key.list));
    unsigned int low = 0u;
    unsigned int high = set->choices;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (tables_choice_order(&set->choice[middle], &key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low;
         (each < set->choices) && (read_text_order(set->choice[each].list, key.list, TABLES_LIST_NAME) == 0);
         each += 1u)
    {
        if (tables_name_is(set->choice[each].name, name, length))
        {
            *value = set->choice[each].value;
            return 1;
        }
    }
    return 0;
}

// The result of the row of the table named by the `length` bytes at `table` whose values are `value`, `values` of
// them, through `result`. The first such row in the order of the rows gives it. 1, or 0 where the table has no such
// row
static int tables_row_given(const TablesSet *set, const char *table, size_t length, const unsigned long long *value,
                            unsigned int values, unsigned long long *result)
{
    TablesRow key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &key, .bytes = sizeof(key), .val = 0);
    if (!tables_name_copied(key.table, table, length))
    {
        return 0;
    }
    unsigned int low = 0u;
    unsigned int high = set->rows;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (tables_row_order(&set->row[middle], &key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int each = low;
         (each < set->rows) && (read_text_order(set->row[each].table, key.table, TABLES_NAME) == 0); each += 1u)
    {
        const TablesRow *const row = &set->row[each];
        if ((row->values == values) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = row->value, .other = value,
                                                   .bytes = (size_t)values * sizeof(value[0])) == 0))
        {
            *result = row->result;
            return 1;
        }
    }
    return 0;
}

// The givens of an encoding, and the class and the set that it encodes
typedef struct
{
    const TablesSet *set;
    const TablesClass *class_;
    const TablesGiven *given;
    unsigned int givens;
} TablesEncoding;

// The value of the operand that the `length` bytes at `operand` name, through `value`. It is the value that the caller
// gives. Where the caller gives none, a modifier, `Pg@not`, takes 0, which the FORMAT writes as no mark. Else it is the
// default of the FORMAT. That is a number, or the choice of the operand's list that the default names, quoted or bare.
// 1, or 0 where none gives it
static int tables_operand_value(const TablesEncoding *encoding, const char *operand, size_t length,
                                unsigned long long *value)
{
    for (unsigned int at = 0u; at < encoding->givens; at += 1u)
    {
        if (tables_name_is(encoding->given[at].operand, operand, length))
        {
            *value = encoding->given[at].value;
            return 1;
        }
    }
    if (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = operand, .cap = length, .byte = '@') != NULL)
    {
        *value = 0ULL;
        return 1;
    }
    const TablesClass *const class_ = encoding->class_;
    for (unsigned int at = 0u; at < class_->format_operands; at += 1u)
    {
        const TablesQualifier *const format = &class_->format_operand[at];
        if (!tables_name_is(format->operand, operand, length) || (format->standing[0] == '\0'))
        {
            continue;
        }
        // Explicit cast reads the byte as its code point
        if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)format->standing[0]))
        {
            *value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = format->standing, .end = NULL, .base = 0);
            return 1;
        }
        // a quoted name is the text between its quotes
        const int quoted = (format->standing[0] == '"');
        const char *const name = format->standing + (quoted ? 1 : 0);
        const size_t name_length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name,
                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\"");
        return tables_choice_value(encoding->set, format->list, name, name_length, value);
    }
    return 0;
}

// The value of a call that a field writes from, `TABLES_opex_0(batch_t,usched_info)`, its parenthesis at `open`,
// through `value`. It is the result of the row of the table of the call that holds the value of each argument. 1, or
// 0 where an argument has no value, the call has more arguments than a row holds, or no row holds them
static int tables_call_value(const TablesEncoding *encoding, const char *operand, const char *open,
                             unsigned long long *value)
{
    unsigned long long argument[TABLES_ROW_VALUES];
    unsigned int arguments = 0u;
    const char *at = open + 1;
    for (;;)
    {
        at = tables_past_spaces(at);
        const size_t length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",) ");
        if ((arguments == TABLES_ROW_VALUES) || !tables_operand_value(encoding, at, length, &argument[arguments]))
        {
            return 0;
        }
        arguments += 1u;
        const char *const after = tables_past_spaces(at + length);
        if (*after != ',')
        {
            break;
        }
        at = after + 1;
    }
    // the parenthesis lies inside the operand, past its start
    return tables_row_given(encoding->set, operand, (size_t)(open - operand), argument, arguments, value);
}

// The value of `field` in the encoding `encoding`, through `value`. The opcode field takes the opcode, and a field
// fixed at a number takes the number. A field fixed at an operand, `*Ra`, takes the value of the operand. A field of a
// call takes the row of its table. The field of a constant operand's offset takes the offset without the low bits
// that the field does not store, and these must be 0. 1, or 0 where nothing gives the value
static int tables_field_value(const TablesEncoding *encoding, const TablesField *field, unsigned long long *value)
{
    const TablesClass *const class_ = encoding->class_;
    const char *const operand = field->operand;
    if (field->fixed)
    {
        // the name past the star
        const char *const fixed = operand + 1;
        // Explicit cast reads the byte as its code point
        if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)fixed[0]))
        {
            *value = field->value;
            return 1;
        }
        return tables_operand_value(
            encoding, fixed, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = fixed, .cap = PLATFORM_TEXT_TO_TERMINATOR),
            value);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "Opcode",
                   .ci = EMBED_FALSE))
    {
        *value = class_->opcode;
        return 1;
    }
    const char *const open =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '(');
    if (open != NULL)
    {
        return tables_call_value(encoding, operand, open, value);
    }
    if (!tables_operand_value(
            encoding, operand,
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR), value))
    {
        return 0;
    }
    if ((class_->offset[0] == '\0') ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = operand, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = class_->offset, .ci = EMBED_FALSE))
    {
        return 1;
    }
    // the bits below the field that tables_class_offset puts back
    const unsigned int magnitude = (class_->offset_bits != 0u) ? (class_->offset_bits - 1u) : field->width;
    const unsigned int dropped = (magnitude > field->width) ? (magnitude - field->width) : 0u;
    if ((*value & ((1ULL << dropped) - 1ULL)) != 0ULL)
    {
        return 0;
    }
    *value >>= dropped;
    return 1;
}

int tables_class_encoded(const TablesSet *set, const TablesClass *class_, const TablesGiven *given, unsigned int givens,
                         unsigned long long *low, unsigned long long *high, const char **failed)
{
    const TablesEncoding encoding = {set, class_, given, givens};
    unsigned long long built_low = 0ULL;
    unsigned long long built_high = 0ULL;
    for (unsigned int at = 0u; at < class_->fields; at += 1u)
    {
        const TablesField *const field = &class_->field[at];
        unsigned long long value = 0ULL;
        if (!tables_field_value(&encoding, field, &value) ||
            ((field->width < 64u) && ((value >> field->width) != 0ULL)))
        {
            if (failed != NULL)
            {
                *failed = field->name;
            }
            return 0;
        }
        tables_field_write(field, &built_low, &built_high, value);
    }
    if (!tables_class_legal(set, class_, built_low, built_high, failed))
    {
        return 0;
    }
    *low = built_low;
    *high = built_high;
    return 1;
}
