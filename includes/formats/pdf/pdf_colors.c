// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_colors.c: the color spaces and the functions of a PDF file, as sections 7.10 and 8.6 of ISO 32000 give them. A
// space of an ICC profile takes the device space of its count of components. A tint of one or more inks goes through
// its function into the space under it. A function samples a table, raises a power, joins other functions, or runs a
// small program on a stack
#include "pdf_internal.h"

#include "../../base/arith/arith.h"

// the most numbers of a function's stack, the deepest blocks of its program, and the most inputs of a table
#define COLOR_STACK 100u
#define COLOR_BLOCKS 32u
#define COLOR_INPUTS 4u
#define COLOR_FUNCTIONS 8u

// ---- the functions ----

// `value` from the bounds `from` to the bounds `to`, each a least and a most
static float mapped(float value, float from_least, float from_most, float to_least, float to_most)
{
    const float span = from_most - from_least;
    return (span == 0.0f) ? to_least : to_least + (((value - from_least) * (to_most - to_least)) / span);
}

// the sample `at` of `bits` bits in the `size` bytes of `bytes`, from 0 to 1
static float table_sample(const unsigned char *bytes, unsigned long long size, unsigned long long at, unsigned int bits)
{
    const unsigned long long first = at * bits;
    unsigned long long value = 0ULL;
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned long long place = first + bit;
        const unsigned int one = ((place >> 3u) < size)
                                     ? (((unsigned int)bytes[place >> 3u] >> (7u - (unsigned int)(place & 7ULL))) & 1u)
                                     : 0u;
        value = (value << 1u) | one;
    }
    // a sample is at most 32 bits
    return (float)((double)value / (double)((1ULL << bits) - 1ULL));
}

// a table of samples: the value between the samples about the inputs, each input's two weighed by its place
static unsigned int function_table(PdfDocument *document, PdfValue function, const float *in, const float *domain,
                                   unsigned int inputs, const float *range, unsigned int outputs, float *out)
{
    const unsigned int cells = document->cells;
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    const long long depth = pdf_whole(pdf_key(document, function, "BitsPerSample"), 8LL);
    float counts[COLOR_INPUTS] = {0.0f};
    if ((inputs > COLOR_INPUTS) || (depth < 1LL) || (depth > 32LL) ||
        (pdf_numbers(document, pdf_key(document, function, "Size"), counts, inputs) != inputs) ||
        (pdf_stream(document, function, &bytes, &size) != PDF_STREAM_BYTES))
    {
        return 0u;
    }
    float encode[2u * COLOR_INPUTS];
    float decode[2u * PDF_COMPONENTS];
    const unsigned int encoded = pdf_numbers(document, pdf_key(document, function, "Encode"), encode, 2u * inputs);
    const unsigned int decoded = pdf_numbers(document, pdf_key(document, function, "Decode"), decode, 2u * outputs);
    unsigned long long low[COLOR_INPUTS];
    float share[COLOR_INPUTS];
    for (unsigned int input = 0u; input < inputs; input += 1u)
    {
        const float last = arith_max_f32(counts[input] - 1.0f, 0.0f);
        const float least = (encoded == (2u * inputs)) ? encode[2u * input] : 0.0f;
        const float most = (encoded == (2u * inputs)) ? encode[(2u * input) + 1u] : last;
        const float place =
            arith_clamp_f32(mapped(in[input], domain[2u * input], domain[(2u * input) + 1u], least, most), 0.0f, last);
        // the clamp keeps the place among the samples
        low[input] = (unsigned long long)place;
        share[input] = place - (float)low[input];
    }
    for (unsigned int output = 0u; output < outputs; output += 1u)
    {
        float sum = 0.0f;
        for (unsigned int corner = 0u; corner < (1u << inputs); corner += 1u)
        {
            float weight = 1.0f;
            unsigned long long at = 0ULL;
            unsigned long long stride = 1ULL;
            for (unsigned int input = 0u; input < inputs; input += 1u)
            {
                const unsigned int upper = (corner >> input) & 1u;
                weight *= (upper != 0u) ? share[input] : (1.0f - share[input]);
                at += (low[input] + upper) * stride;
                // a count of samples is a small whole number
                stride *= (unsigned long long)arith_max_f32(counts[input], 1.0f);
            }
            sum += (weight > 0.0f) ? weight * table_sample(bytes, size, (at * outputs) + output, (unsigned int)depth)
                                   : 0.0f;
        }
        const float least = (decoded == (2u * outputs)) ? decode[2u * output] : range[2u * output];
        const float most = (decoded == (2u * outputs)) ? decode[(2u * output) + 1u] : range[(2u * output) + 1u];
        out[output] = least + (sum * (most - least));
    }
    pdf_let(document, cells);
    return outputs;
}

// the function joined of others: the one whose bounds hold the input takes it
static unsigned int function_joined(PdfDocument *document, PdfValue function, float in, const float *domain, float *out,
                                    unsigned int capacity)
{
    const PdfValue parts = pdf_key(document, function, "Functions");
    const unsigned int count = pdf_count(parts);
    float bounds[PDF_COMPONENTS] = {0.0f};
    float encode[2u * PDF_COMPONENTS] = {0.0f};
    if ((count == 0u) || (count > PDF_COMPONENTS))
    {
        return 0u;
    }
    (void)pdf_numbers(document, pdf_key(document, function, "Bounds"), bounds, count - 1u);
    (void)pdf_numbers(document, pdf_key(document, function, "Encode"), encode, 2u * count);
    unsigned int part = 0u;
    while (((part + 1u) < count) && (in >= bounds[part]))
    {
        part += 1u;
    }
    const float least = (part == 0u) ? domain[0] : bounds[part - 1u];
    const float most = ((part + 1u) == count) ? domain[1] : bounds[part];
    const float inside = mapped(in, least, most, encode[2u * part], encode[(2u * part) + 1u]);
    return pdf_function(document, pdf_item(document, parts, part), &inside, 1u, out, capacity);
}

// The words of a function's program, in the order of their bytes for a search by halves
static const char *const s_words[] = {"abs",   "add",   "and", "atan", "bitshift", "ceiling", "copy",     "cos",
                                      "cvi",   "cvr",   "div", "dup",  "eq",       "exch",    "exp",      "false",
                                      "floor", "ge",    "gt",  "idiv", "index",    "le",      "ln",       "log",
                                      "lt",    "mod",   "mul", "ne",   "neg",      "not",     "or",       "pop",
                                      "roll",  "round", "sin", "sqrt", "sub",      "true",    "truncate", "xor"};
enum
{
    WORD_ABS,
    WORD_ADD,
    WORD_AND,
    WORD_ATAN,
    WORD_BITSHIFT,
    WORD_CEILING,
    WORD_COPY,
    WORD_COS,
    WORD_CVI,
    WORD_CVR,
    WORD_DIV,
    WORD_DUP,
    WORD_EQ,
    WORD_EXCH,
    WORD_EXP,
    WORD_FALSE,
    WORD_FLOOR,
    WORD_GE,
    WORD_GT,
    WORD_IDIV,
    WORD_INDEX,
    WORD_LE,
    WORD_LN,
    WORD_LOG,
    WORD_LT,
    WORD_MOD,
    WORD_MUL,
    WORD_NE,
    WORD_NEG,
    WORD_NOT,
    WORD_OR,
    WORD_POP,
    WORD_ROLL,
    WORD_ROUND,
    WORD_SIN,
    WORD_SQRT,
    WORD_SUB,
    WORD_TRUE,
    WORD_TRUNCATE,
    WORD_XOR,
    WORDS
};

// the place of the word `word` in s_words, WORDS where it is none of them
static unsigned int word_found(PdfValue word)
{
    unsigned int low = 0u;
    unsigned int high = WORDS;
    const unsigned long long length = word.end - word.at;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const unsigned long long known = cellul.len(&(CatenaFinitaCfg){.src = s_words[middle], .cap = 16u});
        const embed_iword order = memor.cmp(&(MemoriaCfg){
            .src = s_words[middle], .other = word.bytes + word.at, .bytes = (known < length) ? known : length});
        if ((order == 0) && (known == length))
        {
            return middle;
        }
        if ((order < 0) || ((order == 0) && (known < length)))
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return WORDS;
}

// the stack of a function's program
typedef struct
{
    float value[COLOR_STACK];
    unsigned int count;
} ColorStack;

static void stack_put(ColorStack *stack, float value)
{
    if (stack->count < COLOR_STACK)
    {
        stack->value[stack->count] = value;
        stack->count += 1u;
    }
}

static float stack_taken(ColorStack *stack)
{
    if (stack->count == 0u)
    {
        return 0.0f;
    }
    stack->count -= 1u;
    return stack->value[stack->count];
}

// the last `count` numbers of the stack moved up by `by` places, round
static void stack_rolled(ColorStack *stack, long long count, long long by)
{
    float moved[COLOR_STACK];
    if ((count <= 0LL) || (count > (long long)stack->count))
    {
        return;
    }
    float *const from = stack->value + (stack->count - (unsigned int)count);
    for (long long at = 0LL; at < count; at += 1LL)
    {
        moved[(((at + by) % count) + count) % count] = from[at];
    }
    memor.cpy(&(MemoriaCfg){.dst = from, .src = moved, .bytes = (unsigned long long)count * EMBED_SIZEOF(float)});
}

// the word `word` run on the stack
static void word_run(ColorStack *stack, unsigned int word)
{
    static const float s_degree = 0.017453293f;
    // a word that takes two numbers takes the second first
    const int single = (word == WORD_ABS) || (word == WORD_CEILING) || (word == WORD_COPY) || (word == WORD_COS) ||
                       (word == WORD_CVI) || (word == WORD_CVR) || (word == WORD_DUP) || (word == WORD_FLOOR) ||
                       (word == WORD_INDEX) || (word == WORD_LN) || (word == WORD_LOG) || (word == WORD_NEG) ||
                       (word == WORD_NOT) || (word == WORD_POP) || (word == WORD_ROUND) || (word == WORD_SIN) ||
                       (word == WORD_SQRT) || (word == WORD_TRUNCATE);
    if ((word == WORD_TRUE) || (word == WORD_FALSE))
    {
        stack_put(stack, (word == WORD_TRUE) ? 1.0f : 0.0f);
        return;
    }
    const float last = stack_taken(stack);
    const float first = single ? 0.0f : stack_taken(stack);
    // the whole numbers of a program are small
    const long long last_whole = (long long)last;
    const long long first_whole = (long long)first;
    switch (word)
    {
    case WORD_ABS:
        stack_put(stack, arith_abs_f32(last));
        break;
    case WORD_ADD:
        stack_put(stack, first + last);
        break;
    case WORD_AND:
        stack_put(stack, (float)(first_whole & last_whole));
        break;
    case WORD_ATAN: {
        const float angle = arith_atan2_f32(first, last) / s_degree;
        stack_put(stack, (angle < 0.0f) ? angle + 360.0f : angle);
        break;
    }
    case WORD_BITSHIFT: {
        const long long by = (last_whole > 31LL) ? 31LL : ((last_whole < -31LL) ? -31LL : last_whole);
        stack_put(stack, (float)((by >= 0LL) ? first_whole * (1LL << by) : first_whole / (1LL << -by)));
        break;
    }
    case WORD_CEILING:
        stack_put(stack, arith_ceil_f32(last));
        break;
    case WORD_COPY:
        if ((last_whole > 0LL) && (last_whole <= (long long)stack->count))
        {
            const unsigned int from = stack->count - (unsigned int)last_whole;
            for (unsigned int at = 0u; at < (unsigned int)last_whole; at += 1u)
            {
                stack_put(stack, stack->value[from + at]);
            }
        }
        break;
    case WORD_COS:
        stack_put(stack, arith_cos_f32(last * s_degree));
        break;
    case WORD_CVI:
    case WORD_TRUNCATE:
        stack_put(stack, (float)last_whole);
        break;
    case WORD_CVR:
        stack_put(stack, last);
        break;
    case WORD_DIV:
        stack_put(stack, (last != 0.0f) ? first / last : 0.0f);
        break;
    case WORD_DUP:
        stack_put(stack, last);
        stack_put(stack, last);
        break;
    case WORD_EQ:
        stack_put(stack, (first == last) ? 1.0f : 0.0f);
        break;
    case WORD_EXCH:
        stack_put(stack, last);
        stack_put(stack, first);
        break;
    case WORD_EXP:
        stack_put(stack, arith_pow_f32(first, last));
        break;
    case WORD_FLOOR:
        stack_put(stack, arith_floor_f32(last));
        break;
    case WORD_GE:
        stack_put(stack, (first >= last) ? 1.0f : 0.0f);
        break;
    case WORD_GT:
        stack_put(stack, (first > last) ? 1.0f : 0.0f);
        break;
    case WORD_IDIV:
        stack_put(stack, (last_whole != 0LL) ? (float)(first_whole / last_whole) : 0.0f);
        break;
    case WORD_INDEX:
        stack_put(stack, ((last_whole >= 0LL) && (last_whole < (long long)stack->count))
                             ? stack->value[stack->count - 1u - (unsigned int)last_whole]
                             : 0.0f);
        break;
    case WORD_LE:
        stack_put(stack, (first <= last) ? 1.0f : 0.0f);
        break;
    case WORD_LN:
        stack_put(stack, (last > 0.0f) ? arith_log_f32(last) : 0.0f);
        break;
    case WORD_LOG:
        stack_put(stack, (last > 0.0f) ? arith_log_f32(last) / 2.30258509f : 0.0f);
        break;
    case WORD_LT:
        stack_put(stack, (first < last) ? 1.0f : 0.0f);
        break;
    case WORD_MOD:
        stack_put(stack, (last_whole != 0LL) ? (float)(first_whole % last_whole) : 0.0f);
        break;
    case WORD_MUL:
        stack_put(stack, first * last);
        break;
    case WORD_NE:
        stack_put(stack, (first != last) ? 1.0f : 0.0f);
        break;
    case WORD_NEG:
        stack_put(stack, -last);
        break;
    case WORD_NOT:
        stack_put(stack, (last == 0.0f) ? 1.0f : 0.0f);
        break;
    case WORD_OR:
        stack_put(stack, (float)(first_whole | last_whole));
        break;
    case WORD_POP:
        break;
    case WORD_ROLL:
        stack_rolled(stack, first_whole, last_whole);
        break;
    case WORD_ROUND:
        stack_put(stack, arith_floor_f32(last + 0.5f));
        break;
    case WORD_SIN:
        stack_put(stack, arith_sin_f32(last * s_degree));
        break;
    case WORD_SQRT:
        stack_put(stack, (last > 0.0f) ? arith_root_f32(last) : 0.0f);
        break;
    case WORD_SUB:
        stack_put(stack, first - last);
        break;
    default:
        stack_put(stack, (float)(first_whole ^ last_whole));
        break;
    }
}

// the block of a program whose brace opens at `cursor` passed, and its inside given
static PdfValue block_passed(PdfValue *cursor)
{
    PdfValue token;
    PdfValue inside = *cursor;
    unsigned int depth = 1u;
    while ((depth != 0u) && (pdf_token(cursor, 0, &token) != PDF_TOKEN_END))
    {
        const unsigned int byte = token.bytes[token.at];
        depth += (byte == '{') ? 1u : 0u;
        depth -= (byte == '}') ? 1u : 0u;
        inside.end = token.at;
    }
    return inside;
}

// the program `block` run on the stack, `depth` blocks deep
static void block_run(ColorStack *stack, PdfValue block, unsigned int depth)
{
    PdfValue token;
    // the last two blocks that no word took yet
    PdfValue held[2] = {{0}, {0}};
    unsigned int kind = pdf_token(&block, 0, &token);
    for (; kind != PDF_TOKEN_END; kind = pdf_token(&block, 0, &token))
    {
        if (kind == PDF_TOKEN_NUMBER)
        {
            stack_put(stack, pdf_number(token, 0.0f));
        }
        else if (token.bytes[token.at] == '{')
        {
            held[0] = held[1];
            held[1] = block_passed(&block);
        }
        else if (pdf_worded(token, "if") || pdf_worded(token, "ifelse"))
        {
            const int both = pdf_worded(token, "ifelse");
            const int holds = stack_taken(stack) != 0.0f;
            const PdfValue chosen = holds ? held[both ? 0 : 1] : (both ? held[1] : (PdfValue){0});
            if ((chosen.bytes != EMBED_NULL) && (depth < COLOR_BLOCKS))
            {
                block_run(stack, chosen, depth + 1u);
            }
        }
        else
        {
            const unsigned int word = word_found(token);
            if (word != WORDS)
            {
                word_run(stack, word);
            }
        }
    }
}

// a function that a program gives: the inputs on the stack, and the last numbers of the stack after it
static unsigned int function_program(PdfDocument *document, PdfValue function, const float *in, unsigned int inputs,
                                     unsigned int outputs, float *out)
{
    const unsigned int cells = document->cells;
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (pdf_stream(document, function, &bytes, &size) != PDF_STREAM_BYTES)
    {
        return 0u;
    }
    ColorStack stack = {.count = 0u};
    for (unsigned int input = 0u; input < inputs; input += 1u)
    {
        stack_put(&stack, in[input]);
    }
    PdfValue cursor = {bytes, 0ULL, size};
    PdfValue token;
    (void)pdf_token(&cursor, 0, &token);
    block_run(&stack, block_passed(&cursor), 0u);
    for (unsigned int output = outputs; output > 0u; output -= 1u)
    {
        out[output - 1u] = stack_taken(&stack);
    }
    pdf_let(document, cells);
    return outputs;
}

unsigned int pdf_function(PdfDocument *document, PdfValue function, const float *in, unsigned int inputs, float *out,
                          unsigned int capacity)
{
    if (pdf_kind(function) == PDF_TOKEN_ARRAY)
    {
        // each function of the array gives one number
        const unsigned int count = pdf_count(function);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            float one[PDF_COMPONENTS];
            if ((at >= capacity) ||
                (pdf_function(document, pdf_item(document, function, at), in, inputs, one, PDF_COMPONENTS) == 0u))
            {
                return at;
            }
            out[at] = one[0];
        }
        return count;
    }
    float domain[2u * PDF_COMPONENTS] = {0.0f, 1.0f};
    float range[2u * PDF_COMPONENTS] = {0.0f};
    float inside[PDF_COMPONENTS];
    const unsigned int domains =
        pdf_numbers(document, pdf_key(document, function, "Domain"), domain, 2u * PDF_COMPONENTS) / 2u;
    const unsigned int ranges =
        pdf_numbers(document, pdf_key(document, function, "Range"), range, 2u * PDF_COMPONENTS) / 2u;
    if ((inputs == 0u) || (domains < inputs) || (ranges > capacity))
    {
        return 0u;
    }
    for (unsigned int input = 0u; input < inputs; input += 1u)
    {
        inside[input] = arith_clamp_f32(in[input], domain[2u * input], domain[(2u * input) + 1u]);
    }
    unsigned int count = 0u;
    switch (pdf_whole(pdf_key(document, function, "FunctionType"), -1LL))
    {
    case 0LL:
        count = function_table(document, function, inside, domain, inputs, range, ranges, out);
        break;
    case 2LL: {
        float from[PDF_COMPONENTS] = {0.0f};
        float to[PDF_COMPONENTS] = {1.0f};
        const unsigned int starts = pdf_numbers(document, pdf_key(document, function, "C0"), from, PDF_COMPONENTS);
        const unsigned int ends = pdf_numbers(document, pdf_key(document, function, "C1"), to, PDF_COMPONENTS);
        const float power = pdf_number(pdf_key(document, function, "N"), 1.0f);
        const float share = (power == 1.0f) ? inside[0] : ((inside[0] > 0.0f) ? arith_pow_f32(inside[0], power) : 0.0f);
        count = (starts > ends) ? starts : ends;
        count = (count == 0u) ? 1u : count;
        count = (count > capacity) ? capacity : count;
        for (unsigned int output = 0u; output < count; output += 1u)
        {
            out[output] = from[output] + (share * (to[output] - from[output]));
        }
        break;
    }
    case 3LL:
        count = function_joined(document, function, inside[0], domain, out, capacity);
        break;
    case 4LL:
        count = function_program(document, function, inside, inputs, ranges, out);
        break;
    default:
        break;
    }
    for (unsigned int output = 0u; (output < count) && (output < ranges); output += 1u)
    {
        out[output] = arith_clamp_f32(out[output], range[2u * output], range[(2u * output) + 1u]);
    }
    return count;
}

// ---- the spaces ----

// the device space of `count` components
static PdfSpace space_device(unsigned int count)
{
    const unsigned int kind = (count == 4u) ? PDF_SPACE_CMYK : ((count == 3u) ? PDF_SPACE_RGB : PDF_SPACE_GRAY);
    return (PdfSpace){.kind = kind, .components = (count == 4u) ? 4u : ((count == 3u) ? 3u : 1u)};
}

// the table of the indexed space `array` over `base`
static PdfSpace space_indexed(PdfDocument *document, PdfValue array, const PdfSpace *base)
{
    PdfSpace space = {.kind = PDF_SPACE_INDEXED,
                      .components = 1u,
                      .base = base->kind,
                      .base_components = base->components,
                      .function = base->function};
    const long long high = pdf_whole(pdf_item(document, array, 2u), 0LL);
    const PdfValue table = pdf_item(document, array, 3u);
    // the highest place of a table is 255 at most
    space.high = (high < 0LL) ? 0u : ((high > 255LL) ? 255u : (unsigned int)high);
    if (pdf_kind(table) == PDF_TOKEN_DICTIONARY)
    {
        (void)pdf_stream(document, table, &space.table, &space.table_size);
    }
    else
    {
        const unsigned long long room = 256ULL * PDF_COMPONENTS;
        unsigned char *const bytes = pdf_taken(document, room);
        space.table_size = (bytes != EMBED_NULL) ? pdf_string(table, bytes, room) : 0ULL;
        space.table = bytes;
    }
    return space;
}

PdfSpace pdf_space(PdfDocument *document, PdfValue resources, PdfValue value)
{
    PdfValue array = value;
    if (pdf_kind(value) == PDF_TOKEN_NAME)
    {
        if (pdf_named(value, "DeviceGray") || pdf_named(value, "G") || pdf_named(value, "CalGray"))
        {
            return space_device(1u);
        }
        if (pdf_named(value, "DeviceRGB") || pdf_named(value, "RGB") || pdf_named(value, "CalRGB"))
        {
            return space_device(3u);
        }
        if (pdf_named(value, "DeviceCMYK") || pdf_named(value, "CMYK"))
        {
            return space_device(4u);
        }
        if (pdf_named(value, "Pattern"))
        {
            return (PdfSpace){.kind = PDF_SPACE_PATTERN};
        }
        // the name stands for a space among the resources
        PdfValue cursor = pdf_walk(pdf_key(document, resources, "ColorSpace"));
        PdfValue key;
        PdfValue found;
        array = (PdfValue){0};
        while ((array.bytes == EMBED_NULL) && pdf_pair_next(&cursor, &key, &found))
        {
            const unsigned long long length = value.end - value.at;
            if (((key.end - key.at) == length) &&
                (memor.cmp(
                     &(MemoriaCfg){.src = key.bytes + key.at, .other = value.bytes + value.at, .bytes = length}) == 0))
            {
                array = pdf_resolved(document, found);
            }
        }
        if (pdf_kind(array) == PDF_TOKEN_NAME)
        {
            return pdf_space(document, (PdfValue){0}, array);
        }
    }
    if (pdf_kind(array) != PDF_TOKEN_ARRAY)
    {
        return space_device(1u);
    }
    const PdfValue name = pdf_item(document, array, 0u);
    if (pdf_named(name, "ICCBased"))
    {
        const long long count = pdf_whole(pdf_key(document, pdf_item(document, array, 1u), "N"), 3LL);
        return space_device((count == 4LL) ? 4u : ((count == 3LL) ? 3u : 1u));
    }
    if (pdf_named(name, "Lab"))
    {
        PdfSpace space = {.kind = PDF_SPACE_LAB,
                          .components = 3u,
                          .range = {-100.0f, 100.0f, -100.0f, 100.0f},
                          .white = {0.9505f, 1.0f, 1.089f}};
        const PdfValue options = pdf_item(document, array, 1u);
        (void)pdf_numbers(document, pdf_key(document, options, "Range"), space.range, 4u);
        (void)pdf_numbers(document, pdf_key(document, options, "WhitePoint"), space.white, 3u);
        return space;
    }
    if (pdf_named(name, "Indexed") || pdf_named(name, "I"))
    {
        const PdfSpace base = pdf_space(document, resources, pdf_item(document, array, 1u));
        return space_indexed(document, array, &base);
    }
    if (pdf_named(name, "Separation") || pdf_named(name, "DeviceN"))
    {
        const PdfSpace base = pdf_space(document, resources, pdf_item(document, array, 2u));
        const unsigned int inks = pdf_named(name, "DeviceN") ? pdf_count(pdf_item(document, array, 1u)) : 1u;
        return (PdfSpace){.kind = PDF_SPACE_TINT,
                          .components = (inks > PDF_COMPONENTS) ? PDF_COMPONENTS : inks,
                          .base = base.kind,
                          .base_components = base.components,
                          .function = pdf_item(document, array, 3u)};
    }
    if (pdf_named(name, "Pattern"))
    {
        return (PdfSpace){.kind = PDF_SPACE_PATTERN, .function = pdf_item(document, array, 1u)};
    }
    // an array that holds a device space alone, and the calibrated spaces, which take the device space of their count
    return pdf_space(document, (PdfValue){0}, name);
}

void pdf_space_begun(const PdfSpace *space, float *value)
{
    memor.set(&(MemoriaCfg){.dst = value, .val = 0, .bytes = PDF_COMPONENTS * EMBED_SIZEOF(float)});
    // the first color of CMYK is black, and that of a tint is its full inks
    value[3] = (space->kind == PDF_SPACE_CMYK) ? 1.0f : 0.0f;
    for (unsigned int ink = 0u; (space->kind == PDF_SPACE_TINT) && (ink < space->components); ink += 1u)
    {
        value[ink] = 1.0f;
    }
}

// `value`, 0 to 1, as a byte
static unsigned int color_byte(float value)
{
    // the clamp keeps a byte
    return (unsigned int)((arith_clamp_f32(value, 0.0f, 1.0f) * 255.0f) + 0.5f);
}

// the color of a space of the kind `kind` with nothing under it
static Color color_plain(unsigned int kind, const float *value, const PdfSpace *space)
{
    if (kind == PDF_SPACE_RGB)
    {
        return FORMATS_RGB(color_byte(value[0]), color_byte(value[1]), color_byte(value[2]));
    }
    if (kind == PDF_SPACE_CMYK)
    {
        const float light = 1.0f - arith_clamp_f32(value[3], 0.0f, 1.0f);
        return FORMATS_RGB(color_byte((1.0f - arith_clamp_f32(value[0], 0.0f, 1.0f)) * light),
                           color_byte((1.0f - arith_clamp_f32(value[1], 0.0f, 1.0f)) * light),
                           color_byte((1.0f - arith_clamp_f32(value[2], 0.0f, 1.0f)) * light));
    }
    if (kind == PDF_SPACE_LAB)
    {
        // the light of CIE L*a*b* over the white of the space, then the primaries and the curve of sRGB
        static const float s_red[3][3] = {
            {3.2406f, -1.5372f, -0.4986f}, {-0.9689f, 1.8758f, 0.0415f}, {0.0557f, -0.2040f, 1.0570f}};
        static const float s_day[3] = {0.9505f, 1.0f, 1.089f};
        const float middle = (value[0] + 16.0f) / 116.0f;
        const float part[3] = {middle + (value[1] / 500.0f), middle, middle - (value[2] / 200.0f)};
        float light[3];
        for (unsigned int axis = 0u; axis < 3u; axis += 1u)
        {
            const float one = (part[axis] >= (6.0f / 29.0f)) ? part[axis] * part[axis] * part[axis]
                                                             : (108.0f / 841.0f) * (part[axis] - (4.0f / 29.0f));
            // the white of the space takes the place of that of daylight
            light[axis] = one * ((space->white[axis] > 0.0f) ? s_day[axis] : 0.0f);
        }
        unsigned int byte[3];
        for (unsigned int row = 0u; row < 3u; row += 1u)
        {
            const float line = (s_red[row][0] * light[0]) + (s_red[row][1] * light[1]) + (s_red[row][2] * light[2]);
            byte[row] =
                color_byte((line <= 0.0031308f) ? 12.92f * line : (1.055f * arith_pow_f32(line, 1.0f / 2.4f)) - 0.055f);
        }
        return FORMATS_RGB(byte[0], byte[1], byte[2]);
    }
    return FORMATS_RGB(color_byte(value[0]), color_byte(value[0]), color_byte(value[0]));
}

Color pdf_color(PdfDocument *document, const PdfSpace *space, const float *value)
{
    float under[PDF_COMPONENTS] = {0.0f};
    if (space->kind == PDF_SPACE_TINT)
    {
        return (pdf_function(document, space->function, value, space->components, under, PDF_COMPONENTS) != 0u)
                   ? color_plain(space->base, under, space)
                   : color_plain(PDF_SPACE_GRAY, under, space);
    }
    if (space->kind == PDF_SPACE_INDEXED)
    {
        const float place = arith_clamp_f32(value[0], 0.0f, (float)space->high);
        // the clamp keeps the place in the table
        const unsigned long long at = (unsigned long long)((unsigned int)place) * space->base_components;
        for (unsigned int part = 0u; part < space->base_components; part += 1u)
        {
            under[part] = ((at + part) < space->table_size) ? (float)space->table[at + part] / 255.0f : 0.0f;
        }
        if (space->base == PDF_SPACE_LAB)
        {
            under[0] *= 100.0f;
            under[1] = (under[1] * 200.0f) - 100.0f;
            under[2] = (under[2] * 200.0f) - 100.0f;
        }
        if (space->base == PDF_SPACE_TINT)
        {
            float tint[PDF_COMPONENTS] = {0.0f};
            const unsigned int count =
                pdf_function(document, space->function, under, space->base_components, tint, PDF_COMPONENTS);
            return color_plain((count == 4u) ? PDF_SPACE_CMYK : ((count == 3u) ? PDF_SPACE_RGB : PDF_SPACE_GRAY), tint,
                               space);
        }
        return color_plain(space->base, under, space);
    }
    return color_plain(space->kind, value, space);
}
