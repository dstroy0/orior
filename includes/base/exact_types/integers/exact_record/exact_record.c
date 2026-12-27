// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "exact_record.h"

#include "../exact_cells.h"

// the rows of a nibble's table, and the squares that raise a power to the 16th
#define EXACT_RECORD_NIBBLE_BITS 4u
#define EXACT_RECORD_NIBBLE_ROWS 16u

// the room an array grows to, at least `needed`, at twice the room each time
static unsigned int exact_record_room(unsigned int room, unsigned int needed)
{
    unsigned int grown = (room == 0u) ? 16u : room;
    while (grown < needed)
    {
        grown *= 2u;
    }
    return grown;
}

// An array grown to room for `needed` entries of `size` bytes. A cell of the grown room comes from the pool, the
// entries so far go into it, and the old cell goes back. 1, or 0 where the pool cannot meet the grown room. A 0 leaves
// the array as it was
static int exact_record_grow(void **array, unsigned int *room, unsigned int needed, embed_word size)
{
    if (needed <= *room)
    {
        return 1;
    }
    const unsigned int grown = exact_record_room(*room, needed);
    void *const moved = exact_record_cell_taken((embed_word)grown * size, 0);
    if (moved == EMBED_NULL)
    {
        return 0;
    }
    if (*array != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = moved, .src = *array, .bytes = (embed_word)*room * size});
    }
    exact_record_cell_released(*array);
    *array = moved;
    *room = grown;
    return 1;
}

void exact_record_open(ExactRecordProgram *program)
{
    memor.set(&(MemoriaCfg){.dst = program, .bytes = EMBED_SIZEOF(*program), .val = 0u});
}

void exact_record_close(ExactRecordProgram *program)
{
    for (unsigned int at = 0u; at < program->table_count; at += 1u)
    {
        exact_record_cell_released(program->table_values[at]);
    }
    exact_record_cell_released(program->steps);
    exact_record_cell_released(program->field_bits);
    exact_record_cell_released(program->field_offset);
    exact_record_cell_released(program->tables);
    exact_record_cell_released(program->table_values);
    exact_record_cell_released(program->values);
    exact_record_cell_released(program->known);
    memor.set(&(MemoriaCfg){.dst = program, .bytes = EMBED_SIZEOF(*program), .val = 0u});
}

// a step written as given, its value known or not; the steps, values and flags grow to one room together
static unsigned int exact_record_append(ExactRecordProgram *program, EngineRecordOperation operation, unsigned int left,
                                        unsigned int right, unsigned int member, int known, long long value)
{
    const unsigned int needed = program->count + 1u;
    unsigned int values_room = program->step_room;
    unsigned int known_room = program->step_room;
    if ((program->failed != 0) ||
        (exact_record_grow((void **)&program->values, &values_room, needed, EMBED_SIZEOF(long long)) == 0) ||
        (exact_record_grow((void **)&program->known, &known_room, needed, EMBED_SIZEOF(unsigned char)) == 0) ||
        (exact_record_grow((void **)&program->steps, &program->step_room, needed, EMBED_SIZEOF(EngineRecordStep)) == 0))
    {
        program->failed = 1;
        return 0u;
    }
    EngineRecordStep *const step = &program->steps[program->count];
    step->operation = operation;
    step->left = left;
    step->right = right;
    step->member = member;
    program->known[program->count] = (unsigned char)(known != 0);
    program->values[program->count] = known ? value : 0LL;
    program->count += 1u;
    return program->count - 1u;
}

// the bound a known value lies within
#define EXACT_RECORD_KNOWN_BOUND (1LL << 62)

static int exact_record_small(long long value)
{
    return (value > -EXACT_RECORD_KNOWN_BOUND) && (value < EXACT_RECORD_KNOWN_BOUND);
}

// a known value as steps: its constant, or 0 less its magnitude below zero
static unsigned int exact_record_fold(ExactRecordProgram *program, long long value)
{
    if (value >= 0LL)
    {
        return exact_record_append(program, ENGINE_RECORD_CONSTANT,
                                   (unsigned int)((unsigned long long)value & 0xFFFFFFFFULL),
                                   (unsigned int)((unsigned long long)value >> 32u), 0u, 1, value);
    }
    const unsigned int zero = exact_record_append(program, ENGINE_RECORD_CONSTANT, 0u, 0u, 0u, 1, 0LL);
    const unsigned long long magnitude = (unsigned long long)(-value);
    const unsigned int constant_reg =
        exact_record_append(program, ENGINE_RECORD_CONSTANT, (unsigned int)(magnitude & 0xFFFFFFFFULL),
                            (unsigned int)(magnitude >> 32u), 0u, 1, -value);
    return exact_record_append(program, ENGINE_RECORD_DIFFERENCE, zero, constant_reg, 0u, 1, value);
}

int exact_record_known(const ExactRecordProgram *program, unsigned int value, long long *out)
{
    if ((program->failed != 0) || (value >= program->count) || (program->known[value] == 0u))
    {
        return 0;
    }
    *out = program->values[value];
    return 1;
}

// the value of a step over known operands, 1 where it is a known value too
static int exact_record_value(EngineRecordOperation operation, long long a, long long b, unsigned int right,
                              long long *out)
{
    switch (operation)
    {
    case ENGINE_RECORD_SUM:
        *out = a + b;
        return exact_record_small(*out);
    case ENGINE_RECORD_DIFFERENCE:
        *out = a - b;
        return exact_record_small(*out);
    case ENGINE_RECORD_PRODUCT: {
        const long long size_a = (a < 0LL) ? -a : a;
        const long long size_b = (b < 0LL) ? -b : b;
        if ((size_a != 0LL) && (size_b >= EXACT_RECORD_KNOWN_BOUND / size_a))
        {
            return 0;
        }
        *out = a * b;
        return 1;
    }
    case ENGINE_RECORD_QUOTIENT:
        *out = (b != 0LL) ? a / b : 0LL;
        return b != 0LL;
    case ENGINE_RECORD_REMAINDER:
        *out = (b != 0LL) ? a % b : 0LL;
        return b != 0LL;
    case ENGINE_RECORD_EXACT_QUOTIENT:
        *out = (b != 0LL) ? a / b : 0LL;
        return (b != 0LL) && ((a % b) == 0LL);
    case ENGINE_RECORD_COMPARE:
        *out = (long long)(a > b) - (long long)(a < b);
        return 1;
    case ENGINE_RECORD_ABSOLUTE:
        *out = (a < 0LL) ? -a : a;
        return 1;
    case ENGINE_RECORD_AND:
        *out = a & b;
        return 1;
    case ENGINE_RECORD_XOR:
        *out = a ^ b;
        return 1;
    case ENGINE_RECORD_WRAP: {
        if (right >= 63u)
        {
            *out = a;
            return 1;
        }
        const long long whole = 1LL << right;
        long long residue = a % whole;
        residue += (residue < 0LL) ? whole : 0LL;
        *out = (residue >= (whole >> 1u)) ? residue - whole : residue;
        return 1;
    }
    default:
        return 0;
    }
}

unsigned int exact_record_step(ExactRecordProgram *program, EngineRecordOperation operation, unsigned int left,
                               unsigned int right, unsigned int member)
{
    // The engine encodes no wrap narrower than ENGINE_RECORD_WRAP_BITS_LEAST. Such a wrap fails the program, and the
    // fold never gives it a value
    if ((operation == ENGINE_RECORD_WRAP) && (right < ENGINE_RECORD_WRAP_BITS_LEAST))
    {
        program->failed = 1;
        return 0u;
    }
    const int two = (operation == ENGINE_RECORD_SUM) || (operation == ENGINE_RECORD_DIFFERENCE) ||
                    (operation == ENGINE_RECORD_PRODUCT) || (operation == ENGINE_RECORD_QUOTIENT) ||
                    (operation == ENGINE_RECORD_REMAINDER) || (operation == ENGINE_RECORD_EXACT_QUOTIENT) ||
                    (operation == ENGINE_RECORD_COMPARE) || (operation == ENGINE_RECORD_AND) ||
                    (operation == ENGINE_RECORD_XOR);
    const int one = (operation == ENGINE_RECORD_ABSOLUTE) || (operation == ENGINE_RECORD_WRAP);
    long long a = 0LL;
    long long b = 0LL;
    const int left_known = (two || one) && exact_record_known(program, left, &a);
    const int right_known = two && exact_record_known(program, right, &b);
    long long value = 0LL;
    if ((left_known && (one || right_known)) && exact_record_value(operation, a, b, right, &value) &&
        exact_record_small(value))
    {
        return exact_record_fold(program, value);
    }
    // a sum with 0, a product with 1 or 0, a quotient by 1
    if (((operation == ENGINE_RECORD_SUM) || (operation == ENGINE_RECORD_DIFFERENCE)) && right_known && (b == 0LL))
    {
        return left;
    }
    if ((operation == ENGINE_RECORD_SUM) && left_known && (a == 0LL))
    {
        return right;
    }
    if ((operation == ENGINE_RECORD_PRODUCT) && ((left_known && (a == 0LL)) || (right_known && (b == 0LL))))
    {
        return exact_record_fold(program, 0LL);
    }
    if ((operation == ENGINE_RECORD_PRODUCT) && left_known && (a == 1LL))
    {
        return right;
    }
    if (((operation == ENGINE_RECORD_PRODUCT) || (operation == ENGINE_RECORD_QUOTIENT) ||
         (operation == ENGINE_RECORD_EXACT_QUOTIENT)) &&
        right_known && (b == 1LL))
    {
        return left;
    }
    return exact_record_append(program, operation, left, right, member, 0, 0LL);
}

unsigned int exact_record_constant(ExactRecordProgram *program, unsigned long long value)
{
    const int known = value < (unsigned long long)EXACT_RECORD_KNOWN_BOUND;
    return exact_record_append(program, ENGINE_RECORD_CONSTANT, (unsigned int)(value & 0xFFFFFFFFULL),
                               (unsigned int)(value >> 32u), 0u, known, known ? (long long)value : 0LL);
}

unsigned int exact_record_signed(ExactRecordProgram *program, long long value)
{
    if (exact_record_small(value))
    {
        return exact_record_fold(program, value);
    }
    const unsigned long long magnitude = (value < 0LL) ? (0ULL - (unsigned long long)value) : (unsigned long long)value;
    const unsigned int constant_reg = exact_record_constant(program, magnitude);
    return (value < 0LL) ? exact_record_negate(program, constant_reg) : constant_reg;
}

unsigned int exact_record_power_two(ExactRecordProgram *program, unsigned int bits)
{
    unsigned int out = exact_record_constant(program, 1ULL << (bits % 63u));
    for (unsigned int at = 0u; at < bits / 63u; at += 1u)
    {
        out = exact_record_product(program, out, exact_record_constant(program, 1ULL << 63u));
    }
    return out;
}

unsigned int exact_record_mask(ExactRecordProgram *program, unsigned int bits)
{
    if (bits < 64u)
    {
        return exact_record_constant(program, (bits == 0u) ? 0ULL : (~0ULL >> (64u - bits)));
    }
    return exact_record_difference(program, exact_record_power_two(program, bits),
                                   exact_record_constant(program, 1ULL));
}

static unsigned int exact_record_field_at(ExactRecordProgram *program, unsigned int bits, unsigned int offset)
{
    const unsigned int needed = program->fields + 1u;
    unsigned int bits_room = program->field_room;
    if ((program->failed != 0) ||
        (exact_record_grow((void **)&program->field_bits, &bits_room, needed, EMBED_SIZEOF(unsigned int)) == 0) ||
        (exact_record_grow((void **)&program->field_offset, &program->field_room, needed, EMBED_SIZEOF(unsigned int)) ==
         0))
    {
        program->failed = 1;
        return 0u;
    }
    program->field_bits[program->fields] = bits;
    program->field_offset[program->fields] = offset;
    program->fields += 1u;
    return program->fields - 1u;
}

unsigned int exact_record_field(ExactRecordProgram *program, unsigned int bits)
{
    const unsigned int field = exact_record_field_at(program, bits, program->shared_bits);
    program->shared_bits += (program->failed == 0) ? bits : 0u;
    return field;
}

unsigned int exact_record_member_field(ExactRecordProgram *program, unsigned int bits, unsigned int offset)
{
    return exact_record_field_at(program, bits, offset);
}

unsigned int exact_record_read(ExactRecordProgram *program, unsigned int field, unsigned int member)
{
    return exact_record_step(program, ENGINE_RECORD_FIELD_SIGNED, field, 0u, member);
}

unsigned int exact_record_read_unsigned(ExactRecordProgram *program, unsigned int field, unsigned int member)
{
    return exact_record_step(program, ENGINE_RECORD_FIELD, field, 0u, member);
}

unsigned int exact_record_lane_below(ExactRecordProgram *program, unsigned int bits)
{
    return exact_record_narrow(program, exact_record_step(program, ENGINE_RECORD_LANE, 0u, 0u, 0u), bits);
}

unsigned int exact_record_sum(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_step(program, ENGINE_RECORD_SUM, left, right, 0u);
}

unsigned int exact_record_difference(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_step(program, ENGINE_RECORD_DIFFERENCE, left, right, 0u);
}

unsigned int exact_record_product(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_step(program, ENGINE_RECORD_PRODUCT, left, right, 0u);
}

unsigned int exact_record_quotient(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_step(program, ENGINE_RECORD_QUOTIENT, left, right, 0u);
}

unsigned int exact_record_remainder(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_step(program, ENGINE_RECORD_REMAINDER, left, right, 0u);
}

unsigned int exact_record_exact_quotient(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_step(program, ENGINE_RECORD_EXACT_QUOTIENT, left, right, 0u);
}

unsigned int exact_record_negate(ExactRecordProgram *program, unsigned int value)
{
    return exact_record_difference(program, exact_record_constant(program, 0ULL), value);
}

unsigned int exact_record_absolute(ExactRecordProgram *program, unsigned int value)
{
    return exact_record_step(program, ENGINE_RECORD_ABSOLUTE, value, 0u, 0u);
}

unsigned int exact_record_down(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_difference(program, exact_record_quotient(program, left, right),
                                   exact_record_constant(program, 1ULL));
}

unsigned int exact_record_up(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_sum(program, exact_record_quotient(program, left, right), exact_record_constant(program, 1ULL));
}

unsigned int exact_record_wrap(ExactRecordProgram *program, unsigned int value, unsigned int bits)
{
    return exact_record_step(program, ENGINE_RECORD_WRAP, value, bits, 0u);
}

unsigned int exact_record_narrow(ExactRecordProgram *program, unsigned int value, unsigned int bits)
{
    return exact_record_step(program, ENGINE_RECORD_AND, value, exact_record_mask(program, bits), 0u);
}

// the and with 2^bit is 2^bit or 0 on two's complement whatever the value's sign, and its quotient by 2^bit the bit
unsigned int exact_record_bit(ExactRecordProgram *program, unsigned int value, unsigned int bit)
{
    const unsigned int place = exact_record_power_two(program, bit);
    return exact_record_quotient(program, exact_record_step(program, ENGINE_RECORD_AND, value, place, 0u), place);
}

// (c + |c|) / 2 with c = compare(left, right)
unsigned int exact_record_above(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    const unsigned int c = exact_record_step(program, ENGINE_RECORD_COMPARE, left, right, 0u);
    return exact_record_quotient(program, exact_record_sum(program, c, exact_record_absolute(program, c)),
                                 exact_record_constant(program, 2ULL));
}

// 1 - [left > right] - [right > left]
unsigned int exact_record_equal(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    const unsigned int once = exact_record_difference(program, exact_record_constant(program, 1ULL),
                                                      exact_record_above(program, left, right));
    // the second term of the identity, [right > left], reads the pair the other way round
    return exact_record_difference(program, once, exact_record_above(program, right, left)); // NOSONAR
}

unsigned int exact_record_select(ExactRecordProgram *program, unsigned int flag, unsigned int if_one,
                                 unsigned int if_zero)
{
    long long known = 0LL;
    if (exact_record_known(program, flag, &known))
    {
        return (known != 0LL) ? if_one : if_zero;
    }
    return exact_record_sum(program, if_zero,
                            exact_record_product(program, flag, exact_record_difference(program, if_one, if_zero)));
}

unsigned int exact_record_min(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_select(program, exact_record_above(program, left, right), right, left);
}

unsigned int exact_record_max(ExactRecordProgram *program, unsigned int left, unsigned int right)
{
    return exact_record_select(program, exact_record_above(program, left, right), left, right);
}

unsigned int exact_record_table(ExactRecordProgram *program, unsigned int index_bits, unsigned int out_bits,
                                const unsigned int *values)
{
    const unsigned int needed = program->table_count + 1u;
    unsigned int values_room = program->table_room;
    if ((program->failed != 0) ||
        (exact_record_grow((void **)&program->table_values, &values_room, needed, EMBED_SIZEOF(unsigned int *)) == 0) ||
        (exact_record_grow((void **)&program->tables, &program->table_room, needed, EMBED_SIZEOF(EngineRecordTable)) ==
         0))
    {
        program->failed = 1;
        return 0u;
    }
    const embed_word words = ((embed_word)1u << index_bits) * (embed_word)((out_bits + 31u) / 32u);
    unsigned int *const copy = (unsigned int *)exact_record_cell_taken(words * EMBED_SIZEOF(unsigned int), 0);
    if (copy == EMBED_NULL)
    {
        program->failed = 1;
        return 0u;
    }
    memor.cpy(&(MemoriaCfg){.dst = copy, .src = values, .bytes = words * EMBED_SIZEOF(unsigned int)});
    program->table_values[program->table_count] = copy;
    program->tables[program->table_count].index_bits = index_bits;
    program->tables[program->table_count].out_bits = out_bits;
    program->tables[program->table_count].values = copy;
    program->table_count += 1u;
    return program->table_count - 1u;
}

unsigned int exact_record_lookup(ExactRecordProgram *program, unsigned int index, unsigned int table)
{
    return exact_record_step(program, ENGINE_RECORD_TABLE, index, table, 0u);
}

unsigned int exact_record_power(ExactRecordProgram *program, unsigned int base, unsigned int exponent,
                                unsigned int exponent_bits)
{
    const unsigned int one = exact_record_constant(program, 1ULL);
    unsigned int power = one;
    for (unsigned int bit = exponent_bits; bit > 0u; bit -= 1u)
    {
        if (bit < exponent_bits)
        {
            power = exact_record_product(program, power, power);
        }
        const unsigned int set = exact_record_bit(program, exponent, bit - 1u);
        power = exact_record_product(program, power, exact_record_select(program, set, base, one));
    }
    return power;
}

// value *= factor over `limbs` limbs, a table row arranged on the host: the factor's two limbs, a row each as the long
// multiplication takes them. 1 where the product passes the limbs or the pool cannot meet its room
static unsigned int exact_record_limbs_times(unsigned int *value, unsigned int limbs, unsigned long long factor)
{
    unsigned int *const product =
        (unsigned int *)exact_record_cell_taken(((embed_word)limbs + 2u) * EMBED_SIZEOF(unsigned int), 1);
    if (product == EMBED_NULL)
    {
        return 1u;
    }
    const unsigned long long part[2] = {factor & 0xFFFFFFFFULL, factor >> 32u};
    for (unsigned int row = 0u; row < 2u; row += 1u)
    {
        unsigned long long carry = 0ULL;
        for (unsigned int at = 0u; at < limbs; at += 1u)
        {
            // (2^32 - 1)^2 + 2 (2^32 - 1) is 2^64 - 1, and the total fits the word
            const unsigned long long total = ((unsigned long long)value[at] * part[row]) + product[at + row] + carry;
            product[at + row] = (unsigned int)total;
            carry = total >> 32u;
        }
        product[limbs + row] = (unsigned int)carry;
    }
    const unsigned int over = (unsigned int)((product[limbs] != 0u) || (product[limbs + 1u] != 0u));
    memor.cpy(&(MemoriaCfg){.dst = value, .src = product, .bytes = (embed_word)limbs * EMBED_SIZEOF(unsigned int)});
    exact_record_cell_released(product);
    return over;
}

unsigned int exact_record_power_of(ExactRecordProgram *program, unsigned long long base, unsigned int exponent,
                                   unsigned int exponent_bits)
{
    // a known exponent by squares: the program knows its bits, and the index of the table would be a constant narrower
    // than it
    long long known = 0LL;
    if (exact_record_known(program, exponent, &known))
    {
        return exact_record_power(program, exact_record_constant(program, base), exponent, exponent_bits);
    }
    // the rows of the table, base^v for v below 16. Each row has limbs enough for base^15, at 15 times the bits of
    // base. The arrangement then makes each row as wide as the widest row, which is base^15 for a base past 1
    const unsigned int bound_limbs = ((exact_record_bits_of(base) * (EXACT_RECORD_NIBBLE_ROWS - 1u)) / 32u) + 1u;
    unsigned int *const rows = (unsigned int *)exact_record_cell_taken(
        ((embed_word)EXACT_RECORD_NIBBLE_ROWS * bound_limbs) * EMBED_SIZEOF(unsigned int), 1);
    if (rows == EMBED_NULL)
    {
        program->failed = 1;
        return 0u;
    }
    rows[0] = 1u;
    for (unsigned int row = 1u; row < EXACT_RECORD_NIBBLE_ROWS; row += 1u)
    {
        unsigned int *const entry = &rows[(embed_word)row * bound_limbs];
        memor.cpy(&(MemoriaCfg){.dst = entry,
                                .src = &rows[(embed_word)(row - 1u) * bound_limbs],
                                .bytes = (embed_word)bound_limbs * EMBED_SIZEOF(unsigned int)});
        if (exact_record_limbs_times(entry, bound_limbs, base) != 0u)
        {
            program->failed = 1;
        }
    }
    unsigned int out_bits = 1u;
    for (unsigned int row = 0u; row < EXACT_RECORD_NIBBLE_ROWS; row += 1u)
    {
        for (unsigned int limb = bound_limbs; limb > 0u; limb -= 1u)
        {
            const unsigned int word = rows[((embed_word)row * bound_limbs) + limb - 1u];
            if (word != 0u)
            {
                const unsigned int bits = ((limb - 1u) * 32u) + exact_record_bits_of(word);
                out_bits = (bits > out_bits) ? bits : out_bits;
                break;
            }
        }
    }
    const unsigned int row_limbs = (out_bits + 31u) / 32u;
    unsigned int *const values = (unsigned int *)exact_record_cell_taken(
        ((embed_word)EXACT_RECORD_NIBBLE_ROWS * row_limbs) * EMBED_SIZEOF(unsigned int), 1);
    if (values == EMBED_NULL)
    {
        exact_record_cell_released(rows);
        program->failed = 1;
        return 0u;
    }
    for (unsigned int row = 0u; row < EXACT_RECORD_NIBBLE_ROWS; row += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = &values[(embed_word)row * row_limbs],
                                .src = &rows[(embed_word)row * bound_limbs],
                                .bytes = (embed_word)row_limbs * EMBED_SIZEOF(unsigned int)});
    }
    exact_record_cell_released(rows);
    const unsigned int table = exact_record_table(program, EXACT_RECORD_NIBBLE_BITS, out_bits, values);
    exact_record_cell_released(values);
    const unsigned int nibbles = (exponent_bits + EXACT_RECORD_NIBBLE_BITS - 1u) / EXACT_RECORD_NIBBLE_BITS;
    // 16^nibbles is above every exponent. Added, it leaves the bits of each nibble as they are. A quotient by any lower
    // power of 16 then leaves a whole nibble for the index of the table
    const unsigned int guarded =
        exact_record_sum(program, exponent, exact_record_power_two(program, EXACT_RECORD_NIBBLE_BITS * nibbles));
    unsigned int power = 0u;
    for (unsigned int nibble = nibbles; nibble > 0u; nibble -= 1u)
    {
        const unsigned int place = exact_record_power_two(program, EXACT_RECORD_NIBBLE_BITS * (nibble - 1u));
        const unsigned int row = exact_record_lookup(program, exact_record_quotient(program, guarded, place), table);
        if (nibble == nibbles)
        {
            power = row;
            continue;
        }
        for (unsigned int square = 0u; square < EXACT_RECORD_NIBBLE_BITS; square += 1u)
        {
            power = exact_record_product(program, power, power);
        }
        power = exact_record_product(program, power, row);
    }
    return (nibbles == 0u) ? exact_record_constant(program, 1ULL) : power;
}

unsigned int exact_record_two_to(ExactRecordProgram *program, unsigned int exponent, unsigned int exponent_bits)
{
    // Each factor is 2^(1u << bit). C defines the shift only below 32 bits. A wider exponent fails the program
    if (exponent_bits > 32u)
    {
        program->failed = 1;
        return 0u;
    }
    const unsigned int one = exact_record_constant(program, 1ULL);
    unsigned int power = one;
    for (unsigned int bit = 0u; bit < exponent_bits; bit += 1u)
    {
        const unsigned int set = exact_record_bit(program, exponent, bit);
        const unsigned int factor = exact_record_select(program, set, exact_record_power_two(program, 1u << bit), one);
        power = (bit == 0u) ? factor : exact_record_product(program, power, factor);
    }
    return power;
}

unsigned int exact_record_bits_of(unsigned long long value)
{
    unsigned int bits = 0u;
    while ((bits < 64u) && ((value >> bits) != 0ULL))
    {
        bits += 1u;
    }
    return bits;
}
