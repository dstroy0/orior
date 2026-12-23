// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_value.c: the reads of the values of the JSON of Spine, and the writes of the words of the text. The read of a
// number takes the bytes of its token, an exponent among them. The write of a number gives a decimal with no exponent,
// as the read of a skeleton takes it (statement.c)
#include "../../arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_internal.h"

// the bytes that a number in quotes can begin with
static const char s_number_begins[] = "-.0123456789";

// the numbers on one line of a list
#define SPINE_LINE_NUMBERS 8u

// the significant digits of a number that the write gives in the plain form
#define SPINE_NUMBER_DIGITS 9u

// The size of a number at or past which the write gives its digits with no exponent. The size below which it does the
// same comes next. A number of SPINE_NUMBER_DIGITS significant digits between the two writes in the plain form
#define SPINE_NUMBER_LARGE 1.0e8
#define SPINE_NUMBER_SMALL 1.0e-4

// the decimals of a number that the write gives with no exponent
#define SPINE_NUMBER_DECIMALS 12u

unsigned int spine_member(const SpineImport *import, unsigned int node, const char *name)
{
    return cfg_json_member(import->text, import->tokens, node, name);
}

unsigned int spine_count(const SpineImport *import, unsigned int node)
{
    const CfgJsonType type = import->tokens[node].type;
    const embed_bool listed = (type == CFG_JSON_ARRAY) || (type == CFG_JSON_OBJECT);
    return ((node != 0u) && listed) ? import->tokens[node].count : 0u;
}

unsigned int spine_number(SpineImport *import, unsigned int node, const char *name, double *value)
{
    const unsigned int found = (name == NULL) ? node : spine_member(import, node, name);
    if (found == 0u)
    {
        return REDDO2D_READ;
    }
    import->node = found;
    const CfgJsonToken *const token = &import->tokens[found];
    const char *const first = import->text + token->start;
    // The read of a double skips a blank and takes a sign of its own, and so the first byte decides. A text with no
    // byte begins with its last quote
    const embed_bool begins =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = first, .cap = 1u, .other = s_number_begins) != 0u;
    if (((token->type != CFG_JSON_NUMBER) && (token->type != CFG_JSON_STRING)) || !begins)
    {
        return REDDO2D_NUMBER;
    }
    const char *end = NULL;
    // The node stands inside the object of the file. Thus a quote, a comma, a blank or a bracket comes after it, and
    // the read of the digits stops there
    const double read_value = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = first, .end = &end);
    if ((end != (import->text + token->end)) || !arith_finite(read_value))
    {
        return REDDO2D_NUMBER;
    }
    *value = read_value;
    return REDDO2D_READ;
}

unsigned int spine_truth(SpineImport *import, unsigned int node, const char *name, embed_bool *value)
{
    const unsigned int found = (name == NULL) ? node : spine_member(import, node, name);
    if (found == 0u)
    {
        return REDDO2D_READ;
    }
    import->node = found;
    const CfgJsonToken *const token = &import->tokens[found];
    // cfg_json_names takes a text alone. A word with no quotes has a type of its own
    const embed_bool truth = (token->type == CFG_JSON_TRUE) || cfg_json_names(import->text, token, "true");
    if (!truth && (token->type != CFG_JSON_FALSE) && !cfg_json_names(import->text, token, "false"))
    {
        return REDDO2D_NUMBER;
    }
    *value = truth;
    return REDDO2D_READ;
}

unsigned int spine_text(SpineImport *import, unsigned int node, const char *name, unsigned int kind, char *out,
                        unsigned int room)
{
    static const char *const s_refused[SPINE_LINK + 1u] = {"\"\r\n", "\" \t\r\n()", "\" \t\r\n()."};
    const unsigned int found = (name == NULL) ? node : spine_member(import, node, name);
    out[0] = '\0';
    if ((found == 0u) || (import->tokens[found].type == CFG_JSON_NULL))
    {
        return REDDO2D_READ;
    }
    import->node = found;
    if (import->tokens[found].type != CFG_JSON_STRING)
    {
        return REDDO2D_UNKNOWN;
    }
    if (!cfg_json_string(import->text, &import->tokens[found], out, room))
    {
        out[0] = '\0';
        return REDDO2D_TEXT_LONG;
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = out, .cap = room);
    const size_t held =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = out, .cap = length, .other = s_refused[kind]);
    return (held == length) ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

unsigned int spine_found(const SpineRecord *table, unsigned int count, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const embed_iword order =
            EMBED_CALL(memor.cmp, MemoriaCfg, .src = table[middle].name, .other = name, .bytes = REDDO2D_CHAIN_BYTES);
        if (order == 0)
        {
            return middle;
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return REDDO2D_NONE;
}

unsigned int spine_record_named(SpineImport *import, unsigned int node, const char *name, unsigned int table,
                                unsigned int *place)
{
    char key[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .val = 0u, .bytes = REDDO2D_CHAIN_BYTES);
    const unsigned int answer = spine_text(import, node, name, SPINE_NAME, key, REDDO2D_CHAIN_BYTES);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    *place = spine_found(import->records[table], import->counts[table], key);
    return (*place == REDDO2D_NONE) ? REDDO2D_NAME_UNKNOWN : REDDO2D_READ;
}

// The chains of the bones that the array `array` names put on the line, each after a space. The answer is
// REDDO2D_READ, or a refusal of spine_record_named
static unsigned int spine_bones_put(SpineImport *import, unsigned int array)
{
    const SpineRecord *const bones = import->records[SPINE_BONES];
    unsigned int element = array + 1u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < spine_count(import, array)); at += 1u)
    {
        unsigned int place = 0u;
        answer = spine_record_named(import, element, NULL, SPINE_BONES, &place);
        spine_word_put(import->out, (answer == REDDO2D_READ) ? bones[place].chain : "");
        element = import->tokens[element].next;
    }
    return answer;
}

// The row `row` of the object `node` put on the line, where the object gives its member or the row has the mark
// SPINE_ROW_ALWAYS. A member of the value null puts nothing. The answer is REDDO2D_READ, or a refusal of a read
static unsigned int spine_row_put(SpineImport *import, unsigned int node, const SpineRow *row)
{
    const unsigned int found = spine_member(import, node, row->member);
    const embed_bool forced = (row->marks & SPINE_ROW_ALWAYS) != 0u;
    const embed_bool negated = (row->marks & SPINE_ROW_NEGATE) != 0u;
    if (((found == 0u) && !forced) || ((found != 0u) && (import->tokens[found].type == CFG_JSON_NULL)))
    {
        return REDDO2D_READ;
    }
    const SpineRecord *const table = import->records[(row->kind == SPINE_ROW_SLOT) ? SPINE_SLOTS : SPINE_BONES];
    char text[REDDO2D_CHAIN_BYTES];
    double number = row->fallback;
    embed_bool truth = row->fallback != 0.0;
    unsigned int place = 0u;
    unsigned int answer = REDDO2D_READ;
    switch (row->kind)
    {
    case SPINE_ROW_NUMBER:
        answer = spine_number(import, found, NULL, &number);
        break;
    case SPINE_ROW_TRUTH:
        answer = spine_truth(import, found, NULL, &truth);
        break;
    case SPINE_ROW_WORD:
    case SPINE_ROW_TEXT:
        answer = spine_text(import, found, NULL, (row->kind == SPINE_ROW_WORD) ? SPINE_NAME : SPINE_TEXT, text,
                            REDDO2D_CHAIN_BYTES);
        break;
    case SPINE_ROW_BONE:
    case SPINE_ROW_SLOT:
        answer =
            spine_record_named(import, found, NULL, (row->kind == SPINE_ROW_SLOT) ? SPINE_SLOTS : SPINE_BONES, &place);
        break;
    default:
        break;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    mmgr_line_ch(import->out, ' ');
    mmgr_line_put(import->out, row->word);
    switch (row->kind)
    {
    case SPINE_ROW_NUMBER:
        spine_number_put(import->out, negated ? -number : number);
        break;
    case SPINE_ROW_TRUTH:
        spine_word_put(import->out, (truth != negated) ? "true" : "false");
        break;
    case SPINE_ROW_WORD:
    case SPINE_ROW_TEXT:
        spine_word_put(import->out, text);
        break;
    case SPINE_ROW_BONE:
    case SPINE_ROW_SLOT:
        spine_word_put(import->out, table[place].chain);
        break;
    default:
        answer = spine_bones_put(import, found);
        break;
    }
    return answer;
}

unsigned int spine_rows_put(SpineImport *import, unsigned int node, const SpineRow *rows, unsigned int count)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        answer = spine_row_put(import, node, &rows[at]);
    }
    return answer;
}

void spine_number_put(VerbaLinea *out, double number)
{
    // a sum with 0 gives a zero with no sign
    const double kept = number + 0.0;
    const double size = (kept < 0.0) ? -kept : kept;
    mmgr_line_ch(out, ' ');
    if ((size != 0.0) && ((size < SPINE_NUMBER_SMALL) || (size >= SPINE_NUMBER_LARGE)))
    {
        mmgr_line_fixed(out, kept, SPINE_NUMBER_DECIMALS, 0u, EMBED_FALSE);
        return;
    }
    mmgr_line_general(out, kept, SPINE_NUMBER_DIGITS, 0u, EMBED_FALSE);
}

void spine_word_put(VerbaLinea *out, const char *word)
{
    mmgr_line_ch(out, ' ');
    statement_name_put(out, word);
}

unsigned int spine_list_put(SpineImport *import, const char *word, unsigned int array, unsigned int first,
                            unsigned int count, unsigned int flip)
{
    if ((first + count) > spine_count(import, array))
    {
        import->node = array;
        return REDDO2D_RANGE;
    }
    unsigned int element = array + 1u;
    for (unsigned int at = 0u; at < first; at += 1u)
    {
        element = import->tokens[element].next;
    }
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < count); at += 1u)
    {
        mmgr_line_put(import->out, ((at % SPINE_LINE_NUMBERS) == 0u) ? word : "");
        double number = 0.0;
        answer = spine_number(import, element, NULL, &number);
        number *= (flip == SPINE_FLIP_HALF) ? 0.5 : 1.0;
        spine_number_put(import->out, ((at & 1u) == flip) ? -number : number);
        const embed_bool ended = (((at + 1u) % SPINE_LINE_NUMBERS) == 0u) || ((at + 1u) == count);
        mmgr_line_put(import->out, ended ? "\n" : "");
        element = import->tokens[element].next;
    }
    return answer;
}
