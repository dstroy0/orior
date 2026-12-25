// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_row.c: the write of the rows of a ruleset as members of a JSON. A row names a key of reddo2d, and the
// source of the record holds the value of that key. The sign, the scale and the default of the row then give the
// member. The brackets and the commas go as in the JSON that the import makes from a binary (spine_binary.c)
#include "cellularum_laboro/cellularum_laboro.h"
#include "spine_write_internal.h"

// the least and the most significant digits of a number, which a float reads back whole, and the bytes of its text
#define SPINE_WRITE_DIGITS_LEAST 6u
#define SPINE_WRITE_DIGITS_MOST 9u
#define SPINE_WRITE_DIGITS_BYTES 48u

// the numbers of a bone of a vertex with weights: its x, its y and its weight
#define SPINE_WRITE_WEIGHT 3u

void spine_write_refused(SpineWrite *write, int refused, unsigned int answer)
{
    write->answer = (refused && (write->answer == REDDO2D_READ)) ? answer : write->answer;
}

// the bytes that a JSON text does not hold as they are, but the zero, which ends each run
static const char s_escaped[] = "\"\\\x01\x02\x03\x04\x05\x06\x07\x08\x09\x0a\x0b\x0c\x0d\x0e\x0f\x10\x11\x12\x13"
                                "\x14\x15\x16\x17\x18\x19\x1a\x1b\x1c\x1d\x1e\x1f";

// whether none of the `length` bytes at `text` is a byte of the terminated `others`
static int spine_write_free(const char *text, unsigned int length, const char *others)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length, .other = others) == length;
}

// whether the `length` bytes at `text` hold the two bytes at `mark`, which begin a comment
static int spine_write_noted(const char *text, unsigned int length, const char *mark)
{
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = text, .cap = length, .other = mark, .other_len = 2u) ? 1 : 0;
}

// Whether the `length` bytes at `text` go out with no quotes in the format of `write`. `named` is 1 for the name of a
// member. JavaScript takes a name of letters, digits, `_` and `$` that no digit begins. Minimal takes each text that
// its parser reads up to the end of the name or of the value. A text that needs an escape has its quotes, and so has a
// value that reads as a truth or as `null`
static int spine_write_bare(const SpineWrite *write, const char *text, unsigned int length, int named)
{
    static const char s_named[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$0123456789";
    static const char *const s_words[] = {"true", "false", "null"};
    if ((write->data_format == REDDO2D_DATA_JSON) || (length == 0u))
    {
        return 0;
    }
    const int script =
        named && ((text[0] < '0') || (text[0] > '9')) &&
        (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = s_named) == length);
    if (script || (write->data_format == REDDO2D_DATA_JAVASCRIPT))
    {
        return script;
    }
    int bare = spine_write_free(text, 1u, named ? ":,}/ " : ":,{}[]/ ") &&
               spine_write_free(text, length, named ? ":" : "}],") && spine_write_free(text, length, s_escaped) &&
               (text[length - 1u] != ' ') && !spine_write_noted(text, length, "//") &&
               !spine_write_noted(text, length, "/*");
    const StatementWord word = {text, length};
    for (unsigned int at = 0u; !named && (at < (sizeof(s_words) / sizeof(s_words[0]))); at += 1u)
    {
        bare = bare && !statement_word_is(word, s_words[at]);
    }
    return bare;
}

// The `length` bytes at `text` as a name where `named` is 1, or as a value
static void spine_write_put(SpineWrite *write, const char *text, unsigned int length, int named)
{
    if (spine_write_bare(write, text, length, named))
    {
        (void)mmgr_line_put_n(write->out, text, length);
        return;
    }
    mmgr_line_ch(write->out, '"');
    unsigned int at = 0u;
    while (at < length)
    {
        // a run is no longer than the text
        const unsigned int run = (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                          .cap = length - at, .other = s_escaped);
        (void)mmgr_line_put_n(write->out, text + at, run);
        at += run;
        if (at < length)
        {
            mmgr_line_put(write->out, "\\u");
            // the byte widens with no sign
            mmgr_line_hex(write->out, (unsigned char)text[at], 4u);
            at += 1u;
        }
    }
    mmgr_line_ch(write->out, '"');
}

void spine_write_string(SpineWrite *write, const char *text, unsigned int length)
{
    spine_write_put(write, text, length, 0);
}

// a new line with a tab for each open bracket, where the write is pretty
static void spine_write_broken(SpineWrite *write)
{
    if (write->pretty)
    {
        mmgr_line_ch(write->out, '\n');
        for (unsigned int at = 0u; at < write->depth; at += 1u)
        {
            mmgr_line_ch(write->out, '\t');
        }
    }
}

void spine_write_member(SpineWrite *write, const char *name, unsigned int length)
{
    mmgr_line_put(write->out, write->first ? "" : ((write->pretty && (name == NULL)) ? ", " : ","));
    write->first = 0;
    if (name != NULL)
    {
        spine_write_broken(write);
        spine_write_put(write, name, length, 1);
        mmgr_line_put(write->out, write->pretty ? ": " : ":");
    }
}

// the length of the terminated word `word` of a ruleset or of a name
static unsigned int spine_write_length(const char *word)
{
    // a name is below REDDO2D_CHAIN_BYTES bytes
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES);
}

void spine_write_opened(SpineWrite *write, const char *name, char bracket)
{
    if ((name == NULL) && (write->depth != 0u))
    {
        mmgr_line_put(write->out, write->first ? "" : ",");
        write->first = 1;
        spine_write_broken(write);
    }
    spine_write_member(write, name, (name == NULL) ? 0u : spine_write_length(name));
    mmgr_line_ch(write->out, bracket);
    write->first = 1;
    write->nested = 0;
    write->depth += 1u;
}

void spine_write_closed(SpineWrite *write, char bracket)
{
    // each close comes after its open, and the depth is above 0
    write->depth -= 1u;
    if (!write->first && (write->nested || (bracket == '}')))
    {
        spine_write_broken(write);
    }
    mmgr_line_ch(write->out, bracket);
    write->first = 0;
    write->nested = 1;
}

void spine_write_number(SpineWrite *write, double number)
{
    char digits[SPINE_WRITE_DIGITS_BYTES];
    int whole = 0;
    // the fewest digits that read back as the same float, as the JSON of Spine gives a number
    for (unsigned int count = SPINE_WRITE_DIGITS_LEAST; !whole && (count <= SPINE_WRITE_DIGITS_MOST); count += 1u)
    {
        VerbaLinea line = mmgr_line_over(digits, sizeof(digits));
        // a sum with 0 gives a zero with no sign
        mmgr_line_general(&line, number + 0.0, count, 0u, EMBED_FALSE);
        (void)mmgr_line_finish(&line);
        const char *end = NULL;
        // Spine holds each number as a float, and so the narrow of the read is the test of the digits
        whole = (float)EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = digits, .end = &end) == (float)number;
    }
    mmgr_line_put(write->out, digits);
}

// whether the terminated words `one` and `other` are the same
static int spine_write_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) ? 1 : 0;
}

unsigned int spine_write_record(SpineWrite *write, const char *name, const char *at, const char *type)
{
    const unsigned int record = EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = write->rules,
                                           .name = name, .at = at, .type = type);
    if (record == REDDO2D_NONE)
    {
        spine_write_lost(write, "record", (type != NULL) ? type : name);
    }
    return record;
}

// The key of the word `word` among the keys of `source`, NULL where none has it
static const StatementKey *spine_write_key(const SpineSource *source, const char *word)
{
    for (unsigned int at = 0u; at < source->keys_count; at += 1u)
    {
        if (spine_write_same(source->keys[at].word, word))
        {
            return &source->keys[at];
        }
    }
    return NULL;
}

// The number of the key `word` of `source` into `value`, and whether the source gives it into `given`. The answer is 1,
// or 0 where the source has no such number
static int spine_write_value(const SpineSource *source, const char *word, double *value, int *given)
{
    if ((source->extra_key != NULL) && spine_write_same(source->extra_key, word))
    {
        *value = source->extra;
        *given = 1;
        return 1;
    }
    const StatementKey *const key = spine_write_key(source, word);
    const int digit = (word[0] >= '0') && (word[0] < (char)('0' + REDDO2D_KEY_VALUES)) && (word[1] == '\0');
    if ((source->value == NULL) || ((key == NULL) && !digit))
    {
        return 0;
    }
    // a digit is far inside an unsigned int
    const unsigned int place = (key != NULL) ? key->place : (unsigned int)(word[0] - '0');
    *value = source->value[place];
    *given = (source->given & (1u << place)) != 0u;
    return 1;
}

double spine_write_turned(const Reddo2dRule *rule, double value)
{
    const int negated = rule->negate == REDDO2D_RULE_NEGATED;
    if (rule->kind == REDDO2D_RULE_TRUTH)
    {
        return ((value != 0.0) != (negated != 0)) ? 1.0 : 0.0;
    }
    return (negated ? -value : value) * rule->scale;
}

// Whether the rule `at` has the member of the row before it, from `first` on. An older version has one member for two
// values of reddo2d. It takes the first of the two, and two values that differ are a thing that it does not hold
static int spine_write_twin(SpineWrite *write, unsigned int first, unsigned int at, const SpineSource *source)
{
    const Reddo2dRule *const rule = &write->rules->rules[at];
    const Reddo2dRule *const before = (at > first) ? (rule - 1) : rule;
    if ((before == rule) || (before->statement != REDDO2D_RULE_ROW) || !spine_write_same(before->member, rule->member))
    {
        return 0;
    }
    double values[2] = {0.0, 0.0};
    int given = 0;
    const int valued = spine_write_value(source, before->key, &values[0], &given) &&
                       spine_write_value(source, rule->key, &values[1], &given);
    if (valued && (values[0] != values[1]))
    {
        spine_write_lost(write, "twin", rule->member);
    }
    return 1;
}

// The text of the key `word` of `source`, NULL where it has none
static const SpineWriteText *spine_write_text(const SpineSource *source, const char *word)
{
    for (unsigned int at = 0u; at < SPINE_WRITE_TEXTS; at += 1u)
    {
        const SpineWriteText *const text = &source->texts[at];
        if ((text->key != NULL) && spine_write_same(text->key, word))
        {
            return text;
        }
    }
    return NULL;
}

// The row `rule` whose value is a word or a text. The value of a key with a table of words is a code of that table
static void spine_write_word_put(SpineWrite *write, const Reddo2dRule *rule, const SpineSource *source)
{
    const SpineWriteText *const text = spine_write_text(source, rule->key);
    const StatementKey *const key = spine_write_key(source, rule->key);
    const int coded = (text == NULL) && (key != NULL) && (key->type == STATEMENT_WORD) && (source->value != NULL);
    // the read of the skeleton gives each code from its table
    const char *const word = coded ? skeleton_words()[key->words].words[(unsigned int)source->value[key->place]]
                                   : ((text != NULL) ? text->text : NULL);
    if (word == NULL)
    {
        return;
    }
    const unsigned int length = coded ? spine_write_length(word) : text->length;
    const StatementWord given = {word, length};
    if ((length == 0u) || ((rule->defaulted != 0u) && statement_word_is(given, rule->fallback_word)))
    {
        return;
    }
    spine_write_member(write, rule->member, spine_write_length(rule->member));
    spine_write_string(write, word, length);
}

// The row `rule` whose value is a number, a truth or a color. `first` and `count` are the rules of its record, for the
// member of its `from`
static void spine_write_number_put(SpineWrite *write, const Reddo2dRule *rule, unsigned int first, unsigned int count,
                                   const SpineSource *source)
{
    double value = 0.0;
    int given = 0;
    if (!spine_write_value(source, rule->key, &value, &given))
    {
        return;
    }
    const int colored = (rule->kind == REDDO2D_RULE_COLOR) || (rule->kind == REDDO2D_RULE_DARK);
    double fallback = rule->fallback;
    int defaulted = rule->defaulted != 0u;
    for (unsigned int at = first; (rule->from[0] != '\0') && (at < (first + count)); at += 1u)
    {
        const Reddo2dRule *const other = &write->rules->rules[at];
        double from = 0.0;
        int from_given = 0;
        if ((other->statement == REDDO2D_RULE_ROW) && spine_write_same(other->member, rule->from) &&
            spine_write_value(source, other->key, &from, &from_given))
        {
            fallback = spine_write_turned(other, from);
            defaulted = 1;
        }
    }
    const double turned = spine_write_turned(rule, value);
    const int left_out = ((colored || !defaulted) && !given) || (defaulted && (turned == fallback));
    if ((rule->always == 0u) && left_out)
    {
        return;
    }
    spine_write_member(write, rule->member, spine_write_length(rule->member));
    if (rule->kind == REDDO2D_RULE_TRUTH)
    {
        mmgr_line_put(write->out, (turned != 0.0) ? "true" : "false");
        return;
    }
    if (colored)
    {
        char digits[SPINE_WRITE_DIGITS_BYTES];
        const unsigned int length = (rule->kind == REDDO2D_RULE_COLOR) ? 8u : 6u;
        VerbaLinea line = mmgr_line_over(digits, sizeof(digits));
        // a color is 32 bits, which the read of the skeleton holds
        mmgr_line_hex(&line, (unsigned int)value, length);
        (void)mmgr_line_finish(&line);
        spine_write_string(write, digits, length);
        return;
    }
    spine_write_number(write, turned);
}

// The names of the links of `source` under the key of `rule`, as an array. A record with no such link puts none
static void spine_write_links_put(SpineWrite *write, const Reddo2dRule *rule, const SpineSource *source)
{
    static const char *const s_kinds[] = {"ik", "transform", "path", "physics"};
    const Reddo2dSkeleton *const skeleton = write->skeleton;
    for (unsigned int list = 0u; list < SPINE_WRITE_LINKS; list += 1u)
    {
        const SpineWriteLinks *const links = &source->links[list];
        if ((links->key == NULL) || !spine_write_same(links->key, rule->key))
        {
            continue;
        }
        int open = 0;
        for (unsigned int at = 0u; at < links->count; at += 1u)
        {
            const unsigned int index = REDDO2D_SKELETON_INDEX(links->links[at]);
            const int bone = REDDO2D_SKELETON_KIND(links->links[at]) == REDDO2D_SKELETON_BONE;
            // the links of a skin hold its bones and its constraints of each kind, and a row takes one kind of them
            const int taken = (rule->kind == REDDO2D_RULE_BONES)
                                  ? bone
                                  : (!bone && spine_write_same(s_kinds[skeleton->constraints[index].kind], rule->key));
            if (!taken)
            {
                continue;
            }
            if (!open)
            {
                spine_write_opened(write, rule->member, '[');
                open = 1;
            }
            const char *const name = bone ? write->bones[index].name : skeleton->constraints[index].name;
            spine_write_member(write, NULL, 0u);
            spine_write_string(write, name, spine_write_length(name));
        }
        if (open)
        {
            spine_write_closed(write, ']');
        }
        return;
    }
}

// The vertices of an attachment with weights. Each is the count of its bones, then the place, x, y and the weight of
// each bone. The list of links holds the bone of each weight
static void spine_write_weights_put(SpineWrite *write, const Reddo2dAttachment *attachment)
{
    const Reddo2dSkeleton *const skeleton = write->skeleton;
    const float *number = &skeleton->numbers[attachment->first_number];
    const unsigned int *link = &skeleton->links[attachment->first_link];
    for (unsigned int vertex = 0u; vertex < attachment->vertices; vertex += 1u)
    {
        // the read holds the count of the bones to REDDO2D_VERTEX_BONES
        const unsigned int bones = (unsigned int)number[0];
        number += 1;
        spine_write_member(write, NULL, 0u);
        spine_write_number(write, (double)bones);
        for (unsigned int bone = 0u; bone < bones; bone += 1u)
        {
            const double values[SPINE_WRITE_WEIGHT + 1u] = {(double)REDDO2D_SKELETON_INDEX(*link), (double)number[0],
                                                            -(double)number[1], (double)number[2]};
            for (unsigned int at = 0u; at < (SPINE_WRITE_WEIGHT + 1u); at += 1u)
            {
                spine_write_member(write, NULL, 0u);
                spine_write_number(write, values[at]);
            }
            number += SPINE_WRITE_WEIGHT;
            link += 1;
        }
    }
}

// The list of the rule `rule` as an array. A list that the source does not have puts none
static void spine_write_list_put(SpineWrite *write, const Reddo2dRule *rule, const SpineSource *source)
{
    for (unsigned int at = 0u; at < SPINE_WRITE_LISTS; at += 1u)
    {
        const SpineWriteList *const list = &source->lists[at];
        if ((list->key == NULL) || !spine_write_same(list->key, rule->key))
        {
            continue;
        }
        spine_write_opened(write, rule->member, '[');
        if ((source->weighted != NULL) && (list->numbers == NULL))
        {
            spine_write_weights_put(write, source->weighted);
        }
        for (unsigned int number = 0u; (list->numbers != NULL) && (number < list->count); number += 1u)
        {
            const int odd = ((list->skipped + number) & 1u) != 0u;
            const int negated = odd && (rule->negate == REDDO2D_RULE_NEGATED_ODD);
            // a float widens to a double with no loss
            const double value = (double)list->numbers[number] * rule->scale;
            spine_write_member(write, NULL, 0u);
            spine_write_number(write, negated ? -value : value);
        }
        spine_write_closed(write, ']');
        return;
    }
}

void spine_write_rows(SpineWrite *write, unsigned int first, unsigned int count, const SpineSource *source)
{
    for (unsigned int at = first; (write->answer == REDDO2D_READ) && (at < (first + count)); at += 1u)
    {
        const Reddo2dRule *const rule = &write->rules->rules[at];
        if (write->essential && (rule->nonessential != 0u))
        {
            continue;
        }
        if (rule->statement == REDDO2D_RULE_LIST)
        {
            spine_write_list_put(write, rule, source);
            continue;
        }
        if (rule->statement == REDDO2D_RULE_ERR)
        {
            double value = 0.0;
            int given = 0;
            const int valued = spine_write_value(source, rule->key, &value, &given) && given;
            const int held = (source->held != NULL) && spine_write_same(source->held, rule->key);
            spine_write_refused(write, valued || held, REDDO2D_UNKNOWN);
            continue;
        }
        if ((rule->statement != REDDO2D_RULE_ROW) || spine_write_twin(write, first, at, source))
        {
            continue;
        }
        switch (rule->kind)
        {
        case REDDO2D_RULE_NUMBER:
        case REDDO2D_RULE_TRUTH:
        case REDDO2D_RULE_COLOR:
        case REDDO2D_RULE_DARK:
            spine_write_number_put(write, rule, first, count, source);
            break;
        case REDDO2D_RULE_BONES:
        case REDDO2D_RULE_NAMES:
            spine_write_links_put(write, rule, source);
            break;
        default:
            spine_write_word_put(write, rule, source);
            break;
        }
    }
}

// Each value that the source gives checked against the record `record`. Two keys can name one value, such as `inherit`
// and `transform`, and a rule for one of them is enough. A value with no rule is open in the ruleset, and the export
// leaves it out as spine_write_lost gives it
static void spine_write_open_checked(SpineWrite *write, unsigned int record, const SpineSource *source)
{
    unsigned int valued = 0u;
    unsigned int ruled = 0u;
    for (unsigned int at = 0u; at < source->keys_count; at += 1u)
    {
        const StatementKey *const key = &source->keys[at];
        if (key->type <= STATEMENT_WORD)
        {
            const unsigned int rule = EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = write->rules,
                                                 .record = record, .key = key->word);
            const int sequence = (key->place >= REDDO2D_ATTACHMENT_SEQUENCE_COUNT) && (source->held != NULL) &&
                                 spine_write_same(source->held, "sequence");
            valued |= 1u << key->place;
            ruled |= ((rule != REDDO2D_NONE) || sequence) ? (1u << key->place) : 0u;
        }
    }
    unsigned int open = source->given & valued & ~ruled;
    for (unsigned int at = 0u; (open != 0u) && (at < source->keys_count); at += 1u)
    {
        const StatementKey *const key = &source->keys[at];
        const unsigned int bit = (key->type <= STATEMENT_WORD) ? (1u << key->place) : 0u;
        const int rested = ((open & bit) != 0u) && (write->notes != NULL) &&
                           spine_write_rested(write, record, key->word, source->value[key->place]);
        if (((open & bit) != 0u) && !rested)
        {
            spine_write_lost(write, write->rules->records[record].name, key->word);
        }
        open &= ~bit;
    }
}

void spine_write_record_put(SpineWrite *write, unsigned int record, const SpineSource *source)
{
    if (write->answer != REDDO2D_READ)
    {
        return;
    }
    const Reddo2dRuleRecord *const rows = &write->rules->records[record];
    unsigned int count = 0u;
    // the rows after a timeline are the rows of its keys
    while ((count < rows->rules) && (write->rules->rules[rows->first_rule + count].statement != REDDO2D_RULE_TIMELINE))
    {
        count += 1u;
    }
    spine_write_open_checked(write, record, source);
    spine_write_texts_checked(write, record, source);
    spine_write_rows(write, rows->first_rule, count, source);
}

int spine_write_flipped(const SpineWrite *write, unsigned int first, unsigned int count, unsigned int channel)
{
    // the rows of a timeline of numbers go in the order of its curves, and a color has no sign
    const Reddo2dRule *const rule = (channel < count) ? &write->rules->rules[first + channel] : NULL;
    return (rule != NULL) && (rule->statement == REDDO2D_RULE_ROW) && (rule->kind == REDDO2D_RULE_NUMBER) &&
           (rule->negate == REDDO2D_RULE_NEGATED);
}
