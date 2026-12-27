// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// target_rulesets.cu: rulesets read, loaded and written
#include "../../../../includes/base/error_frame/error_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "target_internal.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int target_rulesets_text_order(const char *left, const char *right, embed_word cap)
{
    const embed_word left_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = cap);
    const embed_word right_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = cap);
    const embed_word shorter = (left_length < right_length) ? left_length : right_length;
    const embed_word reach = (shorter < cap) ? (shorter + 1u) : cap;
    const embed_word differs =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .cap = reach, .other = right, .ci = EMBED_FALSE);
    if (differs >= reach)
    {
        return 0;
    }
    // a byte of a text read as unsigned, and its order as a signed count
    return (int)(unsigned char)left[differs] - (int)(unsigned char)right[differs];
}

// The ruleset at `path` read whole into `rules` against its schema. The answer is 1 where its first line is krs 1 and
// every entry is valid. Also every bank, fixed register and form that the code generator names must be there, with
// the ruleset's name, toolchain and header. Else the answer is 0 with the reason in rules->error. A line that begins
// with # is a comment, and a blank line is nothing
static int ruleset_read(Ruleset *rules, const char *path)
{
    PlatformText ruleset_text;
    ruleset_text_begun(&ruleset_text);
    if (ruleset_file(rules, path, &ruleset_text) == 0)
    {
        platform_text_ended(&ruleset_text);
        return 0;
    }
    // the file read by the core (ruleset_core.h) the device runs as well
    RulesetFlat flat;
    ruleset_flat_schema(rules->schema, &flat);
    RulesetCoreRead read{};
    read.schema = flat.schema;
    const char *const text = platform_text_bytes(&ruleset_text);
    read.text = (const unsigned char *)text;
    // ruleset_file holds a ruleset below RULESET_FILE_MAX characters
    read.text_length = (unsigned int)platform_text_size(&ruleset_text);
    ruleset_capacities(read.text_length, &read);
    RulesetMemory memory;
    if ((flat.cell == EMBED_NULL) || (ruleset_memory_size(&memory, &read) == 0))
    {
        VerbaLinea error = mmgr_line_over(rules->error, EMBED_SIZEOF(rules->error));
        mmgr_line_put(&error, "the pool cannot meet the read");
        (void)mmgr_line_finish(&error);
        ruleset_flat_ended(&flat);
        platform_text_ended(&ruleset_text);
        return 0;
    }
    ruleset_core_read(&read);
    ruleset_store(&read, text, rules);
    ruleset_memory_ended(&memory);
    ruleset_flat_ended(&flat);
    platform_text_ended(&ruleset_text);
    return (rules->error[0] == '\0') ? 1 : 0;
}

// the bytes of a scratch register's name, its terminator among them
#define RULESET_SCRATCH_NAME_BYTES 64u

// a scratch register that one writing took: what the writing knows it by, and its name as the writer gave it
struct RulesetScratchTaken
{
    unsigned int key;
    unsigned int number;
    char name[RULESET_SCRATCH_NAME_BYTES];
};

// the words of the `length` characters at `line`, cut at white space, into `words`, at max `max` of them. The answer is
// the count of words, which can pass `max`
static unsigned int ruleset_words(const char *line, embed_word length, RulesetCoreSpan *words, unsigned int max)
{
    unsigned int count = 0u;
    embed_word at = 0u;
    while (at < length)
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &line[at], .cap = length - at, .other = " \t\r\n");
        const embed_word first = at;
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &line[at], .cap = length - at, .other = " \t\r\n");
        if (at > first)
        {
            if (count < max)
            {
                // a line of a ruleset is below RULESET_FILE_MAX characters, which 32 bits count
                const RulesetCoreSpan word = {(unsigned int)first, (unsigned int)(at - first)};
                words[count] = word;
            }
            count += 1u;
        }
    }
    return count;
}

// 1 where the word `word` of `line` is the text `text`
static int ruleset_word_is(const char *line, RulesetCoreSpan word, const char *text)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR) == word.length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &line[word.first], .other = text, .bytes = word.length) == 0);
}

// the place of `needle` in the `length` characters at `text` from `from` on, or `length` where it is not there
static embed_word ruleset_span_find(const char *text, embed_word length, const char *needle, embed_word from)
{
    const embed_word needle_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = needle, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    for (embed_word at = from; (at + needle_length) <= length; at += 1u)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &text[at], .other = needle, .bytes = needle_length) == 0)
        {
            return at;
        }
    }
    return length;
}

// the most words of one line of a ruleset that a reader of its parameters reads
#define RULESET_LINE_WORDS 64u

unsigned int ruleset_parameter_place(const Ruleset *rules, const char *form, const char *parameter)
{
    PlatformText text;
    ruleset_text_begun(&text);
    char why[RULESET_ERROR_BYTES];
    VerbaLinea error = mmgr_line_over(why, EMBED_SIZEOF(why));
    (void)ruleset_text(rules->schema, rules->path, &text, &error);
    const char *const bytes = platform_text_bytes(&text);
    const embed_word size = (embed_word)platform_text_size(&text);
    unsigned int place = RULESET_NO_PARAMETER;
    embed_word at = 0u;
    while (at < size)
    {
        const char *const newline =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &bytes[at], .cap = size - at, .byte = '\n');
        // a line ends at or past its start
        const embed_word end = (newline != EMBED_NULL) ? (embed_word)(newline - bytes) : size;
        const char *const line = &bytes[at];
        RulesetCoreSpan words[RULESET_LINE_WORDS];
        const unsigned int counted = ruleset_words(line, end - at, words, RULESET_LINE_WORDS);
        const unsigned int count = (counted < RULESET_LINE_WORDS) ? counted : RULESET_LINE_WORDS;
        at = end + 1u;
        const int named = (count >= 2u) && ruleset_word_is(line, words[1], form) &&
                          (ruleset_word_is(line, words[0], "form") || ruleset_word_is(line, words[0], "err") ||
                           ruleset_word_is(line, words[0], "nop") || ruleset_word_is(line, words[0], "construct"));
        for (unsigned int word = 2u; (named != 0) && (word < count) && !ruleset_word_is(line, words[word], "=");
             word += 1u)
        {
            place = ((place == RULESET_NO_PARAMETER) && ruleset_word_is(line, words[word], parameter)) ? (word - 2u)
                                                                                                       : place;
        }
        if (named != 0)
        {
            break;
        }
    }
    platform_text_ended(&text);
    return place;
}

// the `length` characters at `bytes` copied into `out`, `bytes_out` of it, terminated: 1 where they fit
static int ruleset_span_copied(const char *bytes, embed_word length, char *out, embed_word bytes_out)
{
    VerbaLinea line = mmgr_line_over(out, bytes_out);
    (void)mmgr_line_put_n(&line, bytes, length);
    return (mmgr_line_finish(&line) == length) && (mmgr_line_ok(&line) != 0);
}

void ruleset_folds_read(Ruleset *rules)
{
    (void)platform_array_counted(&rules->folds, 0ULL);
    // the .ksc beside the ruleset as the run stores it (ruleset_bytes_read)
    char ksc_path[PLATFORM_PATH_BYTES];
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = rules->path, .cap = EMBED_SIZEOF(rules->path), .byte = '.');
    const embed_word stem = (dot != EMBED_NULL) ? (embed_word)(dot - rules->path)
                                                : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rules->path,
                                                             .cap = EMBED_SIZEOF(rules->path));
    VerbaLinea path_line = mmgr_line_over(ksc_path, EMBED_SIZEOF(ksc_path));
    (void)mmgr_line_put_n(&path_line, rules->path, stem);
    mmgr_line_put(&path_line, ".ksc");
    (void)mmgr_line_finish(&path_line);
    PlatformText ksc;
    ruleset_text_begun(&ksc);
    if (!ruleset_bytes_read(ksc_path, &ksc))
    {
        platform_text_ended(&ksc);
        return;
    }
    const char *const folds = "compile folds ";
    const char *const system = ": the system folds the ";
    const char *const put = " put for ";
    const embed_word folds_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = folds, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word system_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = system, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word put_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = put, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const bytes = platform_text_bytes(&ksc);
    const embed_word size = (embed_word)platform_text_size(&ksc);
    // The call counts the fold lines first, and the folds take their room once at that count. The ruleset holds them
    // for the whole process. An array that grows step by step leaves its old cells under the cells after it
    unsigned long long fold_lines = 0ULL;
    for (embed_word count_at = 0u; count_at < size;)
    {
        const char *const newline =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &bytes[count_at], .cap = size - count_at, .byte = '\n');
        // a line ends at or past its start
        const embed_word count_end = (newline != EMBED_NULL) ? (embed_word)(newline - bytes) : size;
        fold_lines +=
            (((count_end - count_at) >= folds_length) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &bytes[count_at], .other = folds, .bytes = folds_length) == 0))
                ? 1ULL
                : 0ULL;
        count_at = count_end + 1u;
    }
    (void)platform_array_counted(&rules->folds, fold_lines);
    (void)platform_array_counted(&rules->folds, 0ULL);
    embed_word line_at = 0u;
    while (line_at < size)
    {
        const char *const newline =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &bytes[line_at], .cap = size - line_at, .byte = '\n');
        // a line ends at or past its start
        const embed_word line_end = (newline != EMBED_NULL) ? (embed_word)(newline - bytes) : size;
        const char *const line = &bytes[line_at];
        const embed_word length = line_end - line_at;
        line_at = line_end + 1u;
        const embed_word colon = ruleset_span_find(line, length, system, 0u);
        const embed_word type_end =
            (colon < length) ? ruleset_span_find(line, length, put, colon + system_length) : length;
        if ((length < folds_length) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line, .other = folds, .bytes = folds_length) != 0) ||
            (colon == length) || (type_end == length))
        {
            continue;
        }
        RulesetCoreSpan head[5];
        const unsigned int head_count = ruleset_words(line, colon, head, 5u);
        RulesetCoreSpan role[2];
        const unsigned int role_count =
            ruleset_words(&line[type_end + put_length], length - (type_end + put_length), role, 2u);
        const RulesetSchema *const schema = rules->schema;
        const unsigned int form = (head_count == 4u) ? ruleset_find_span(schema->forms, schema->form_count,
                                                                         &line[head[3].first], head[3].length)
                                                     : schema->form_count;
        RulesetFold fold;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &fold, .bytes = EMBED_SIZEOF(fold), .val = 0);
        char role_name[RULESET_SCRATCH_NAME_BYTES];
        const int named = (form != schema->form_count) && (role_count == 1u) &&
                          ruleset_span_copied(&line[type_end + put_length + role[0].first], role[0].length, role_name,
                                              EMBED_SIZEOF(role_name)) &&
                          ruleset_span_copied(&line[colon + system_length], type_end - colon - system_length, fold.type,
                                              EMBED_SIZEOF(fold.type));
        const unsigned int place =
            (named != 0) ? ruleset_parameter_place(rules, schema->forms[form].text, role_name) : RULESET_NO_PARAMETER;
        if (place != RULESET_NO_PARAMETER)
        {
            fold.form = form;
            fold.parameter = place;
            (void)platform_array_appended(&rules->folds, &fold);
        }
    }
    platform_text_ended(&ksc);
}

// a ruleset read once a process into `rules` from its schema's file; EMBED_NULL where it errors. Where the schema names
// a toolchain and header, a ruleset naming others errors with the rest
static const Ruleset *ruleset_load(Ruleset *rules, const RulesetSchema *schema, int report)
{
    if (rules->tried != 0)
    {
        return (rules->ready != 0) ? rules : EMBED_NULL;
    }
    rules->tried = 1;
    rules->schema = schema;
    char folder[PLATFORM_PATH_BYTES];
    char path[PLATFORM_PATH_BYTES];
    VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
    if (ruleset_folder(folder, EMBED_SIZEOF(folder)) != 0)
    {
        mmgr_line_put(&path_line, folder);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, schema->file);
    }
    (void)mmgr_line_finish(&path_line);
    rules->ready = ruleset_read(rules, path);
    if ((rules->ready != 0) && (schema->toolchain != EMBED_NULL) &&
        ((target_rulesets_text_order(rules->toolchain, schema->toolchain, PLATFORM_TEXT_TO_TERMINATOR) != 0) ||
         (target_rulesets_text_order(rules->header, schema->header, PLATFORM_TEXT_TO_TERMINATOR) != 0)))
    {
        rules->ready = 0;
        VerbaLinea error = mmgr_line_over(rules->error, EMBED_SIZEOF(rules->error));
        mmgr_line_put(&error, "its path builds with ");
        mmgr_line_put(&error, schema->toolchain);
        mmgr_line_put(&error, " and takes its header from ");
        mmgr_line_put(&error, schema->header);
        (void)mmgr_line_finish(&error);
    }
    if (rules->ready != 0)
    {
        ruleset_folds_read(rules);
    }
    if ((report != 0) && (rules->ready != 0))
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  cycle: the ruleset ");
        mmgr_line_put(&engine_note.line, rules->name);
        mmgr_line_put(&engine_note.line, " read from ");
        mmgr_line_put(&engine_note.line, rules->path);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    else if (report != 0)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  cycle: the ruleset at ");
        mmgr_line_put(&engine_note.line, rules->path);
        mmgr_line_put(&engine_note.line, " errors (");
        mmgr_line_put(&engine_note.line, rules->error);
        mmgr_line_put(&engine_note.line, ")");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return (rules->ready != 0) ? rules : EMBED_NULL;
}

// The base retains its language's ruleset from construction, unread, in a cell of the pool, and reads it at the first
// call to ruleset(). A base whose cell the pool refused reads no ruleset
Target::Target(const RulesetSchema *schema)
    // the ruleset lasts as long as its base, past every call until its destructor: the persistent tier
    : rules((Ruleset *)platform_cell_cleared(1ULL, EMBED_SIZEOF(Ruleset), platform_place_g_program_owner,
                                             PLATFORM_TIER_PERSISTENT))
{
    if (rules != EMBED_NULL)
    {
        rules->schema = schema;
        // the folds live with the rules, until ruleset_released ends them: the persistent tier
        platform_array_begun(&rules->folds, EMBED_SIZEOF(RulesetFold), platform_place_g_program_owner,
                             PLATFORM_TIER_PERSISTENT);
        ruleset_released(rules);
    }
}

// The ruleset given back where the pool is there. A target that is a static ends after main returns. The pool gave
// its pages back by then, with every cell on them, and the target then reads none
void *Target::operator new(embed_word bytes, void *cell)
{
    (void)bytes;
    return cell;
}

void Target::operator delete(void *cell, void *place)
{
    (void)place;
    platform_cell_released(cell, platform_place_g_program_owner);
}

void Target::operator delete(void *cell)
{
    platform_cell_released(cell, platform_place_g_program_owner);
}

void *target_language_once(embed_atomic_word *word, unsigned long long bytes, void *(*made_in)(void *cell),
                           void (*given)(void *made))
{
    // Explicit cast reads the word as the address of the language that it holds
    void *const retained =
        (void *)(embed_address)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = word);
    if (retained != EMBED_NULL)
    {
        return retained;
    }
    // The process makes the language once and keeps it in the word to the end of the run. No call holds that life:
    // the persistent tier
    void *const cell = platform_cell_cleared(1ULL, bytes, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    void *const made = (cell != EMBED_NULL) ? made_in(cell) : EMBED_NULL;
    if (made == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    embed_atomic_word_value found = 0u;
    // Explicit cast carries the address of the language as the word
    if (EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = word, .expected = &found,
                   .value = (embed_atomic_word_value)(embed_address)made))
    {
        return made;
    }
    // another caller published its language first: that one serves, and this one goes back to the pool
    given(made);
    // Explicit cast reads the word that the swap found as the address of that language
    return (void *)(embed_address)found;
}

Target::~Target()
{
    if ((rules != EMBED_NULL) && platform_pool_placed())
    {
        ruleset_released(rules);
        platform_cell_released(rules, platform_place_g_program_owner);
    }
}

const Ruleset *Target::ruleset(int report)
{
    return ((rules != EMBED_NULL) && (rules->schema != EMBED_NULL)) ? ruleset_load(rules, rules->schema, report)
                                                                    : EMBED_NULL;
}

const RulesetSchema *Target::schema(void) const
{
    return (rules != EMBED_NULL) ? rules->schema : EMBED_NULL;
}

const Ruleset *Target::ready(void) const
{
    return ((rules != EMBED_NULL) && (rules->ready != 0)) ? rules : EMBED_NULL;
}

void Target::folds_read(void)
{
    if ((rules != EMBED_NULL) && (rules->ready != 0))
    {
        ruleset_folds_read(rules);
    }
}

// The scratch register that `taken` holds under `key` and `number`, or one taken of `scratch` and appended. EMBED_NULL
// where `scratch` gives none or the pool cannot meet it
static const char *ruleset_scratch_taken(PlatformArray *taken, unsigned int key, unsigned int number,
                                         const ScratchRegisters *scratch, unsigned int bank)
{
    for (unsigned long long at = 0ULL; at < taken->count; at += 1ULL)
    {
        const RulesetScratchTaken *const one = (const RulesetScratchTaken *)platform_array_at(taken, at);
        if ((one->key == key) && (one->number == number))
        {
            return one->name;
        }
    }
    RulesetScratchTaken made;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &made, .bytes = EMBED_SIZEOF(made), .val = 0);
    made.key = key;
    made.number = number;
    VerbaLinea name = mmgr_line_over(made.name, EMBED_SIZEOF(made.name));
    const int given = (scratch != EMBED_NULL) && (scratch->taken(scratch->context, bank, &name) != 0);
    const embed_word length = mmgr_line_finish(&name);
    if ((given == 0) || (length == 0u) || (mmgr_line_ok(&name) == 0) || (platform_array_appended(taken, &made) == 0))
    {
        return EMBED_NULL;
    }
    return ((const RulesetScratchTaken *)platform_array_at(taken, taken->count - 1ULL))->name;
}

// Form `name` of `rules` written onto `text`, with as many arguments in `argument` as it takes, in the order of its
// parameters. That is its text cut at them. Where the ruleset gives it as a construct, the call writes each line of
// the construct the same way. A scratch register comes from `scratch` the first time a writing names it. The call
// sets `broken` where it cannot take a scratch register
static void ruleset_opcode_text(const Ruleset *rules, VerbaLinea *text, unsigned int name, const char *const *argument,
                                const ScratchRegisters *scratch, int *broken)
{
    const Pseudo *const construct = &rules->constructs[name];
    PlatformArray taken;
    platform_array_begun(&taken, EMBED_SIZEOF(RulesetScratchTaken), platform_place_g_program_owner,
                         PLATFORM_TIER_TEMPORARY);
    if (construct->line_count == 0u)
    {
        const InstrTemplate *const form = &rules->forms[name];
        // An err says the operation is an error on this language: it writes nothing and breaks what it goes into. The
        // writer refuses a program that needs it, and never writes the program with a hole in it. A form the ruleset
        // does not give is open (P10) and breaks the writing the same way. A nop writes nothing and the writing goes
        // on
        if ((rules->form_given[name] == (unsigned char)RULESET_CORE_GIVEN_ERR) || (rules->form_given[name] == 0u))
        {
            *broken = 1;
            return;
        }
        // A scratch register that the text names comes from `scratch` the first time the writing names it. The order
        // is the order of the text, as the core counts them (ruleset_core_scratch)
        mmgr_line_put(text, form->pieces[0]);
        for (unsigned int at = 0u; at < form->placeholder_count; at += 1u)
        {
            const unsigned int placeholder = form->placeholders[at];
            if (RULESET_CORE_IS_SCRATCH(placeholder))
            {
                const char *const register_name =
                    ruleset_scratch_taken(&taken, placeholder, 0u, scratch, RULESET_CORE_SCRATCH_BANK(placeholder));
                *broken = *broken || (register_name == EMBED_NULL);
                mmgr_line_put(text, (register_name != EMBED_NULL) ? register_name : "");
            }
            else
            {
                mmgr_line_put(text, argument[placeholder]);
            }
            mmgr_line_put(text, form->pieces[at + 1u]);
        }
        platform_array_ended(&taken);
        return;
    }
    // the scratch registers that this writing took, each by its bank and number
    for (unsigned int line_at = 0u; line_at < construct->line_count; line_at += 1u)
    {
        const PseudoLine *const line = &construct->lines[line_at];
        // every scratch register of the line taken first, then the arguments named, and the names do not move under
        // them
        for (unsigned int given_at = 0u; given_at < line->argument_count; given_at += 1u)
        {
            const PseudoOperand *const given = &line->arguments[given_at];
            if (given->type == PSEUDO_SCRATCH)
            {
                *broken = *broken || (ruleset_scratch_taken(&taken, given->placeholder, given->number, scratch,
                                                            given->placeholder) == EMBED_NULL);
            }
        }
        const char **const arguments = (const char **)platform_cell_taken(
            ((unsigned long long)line->argument_count + 1ULL) * EMBED_SIZEOF(const char *),
            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (arguments == EMBED_NULL)
        {
            *broken = 1;
            break;
        }
        for (unsigned int given_at = 0u; given_at < line->argument_count; given_at += 1u)
        {
            const PseudoOperand *const given = &line->arguments[given_at];
            const char *const scratch_name =
                (given->type == PSEUDO_SCRATCH)
                    ? ruleset_scratch_taken(&taken, given->placeholder, given->number, EMBED_NULL, given->placeholder)
                    : EMBED_NULL;
            arguments[given_at] = (given->type == PSEUDO_TEXT)        ? given->text
                                  : (given->type == PSEUDO_PARAMETER) ? argument[given->placeholder]
                                  : (scratch_name != EMBED_NULL)      ? scratch_name
                                                                      : "";
        }
        ruleset_opcode_text(rules, text, line->form, arguments, scratch, broken);
        platform_cell_released(arguments, platform_place_g_program_owner);
    }
    platform_array_ended(&taken);
}

void ruleset_write_taking(const Ruleset *rules, VerbaLinea *text, unsigned int name, const char *const *arguments,
                          unsigned int count, const ScratchRegisters *scratch, int *broken)
{
    if (count != rules->schema->forms[name].parameters)
    {
        *broken = 1;
        return;
    }
    ruleset_opcode_text(rules, text, name, arguments, scratch, broken);
}

unsigned int *ruleset_scratch(const Ruleset *rules, const unsigned int *banks)
{
    // arranged by the core (ruleset_core_scratch.h) the device runs as well
    const unsigned int forms = rules->schema->form_count;
    RulesetFlatConstructs flat;
    if (ruleset_flat_constructs(rules, &flat) == 0)
    {
        return EMBED_NULL;
    }
    const unsigned long long arguments = (unsigned long long)flat.argument_count + 1ULL;
    unsigned int *const scratch = (unsigned int *)platform_cell_cleared(
        (4ULL * forms) + 1ULL, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const counted = (unsigned char *)platform_cell_cleared(
        (unsigned long long)forms + 1ULL, 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    RulesetCoreFrame *const frames =
        (RulesetCoreFrame *)platform_cell_cleared((unsigned long long)forms + 1ULL, EMBED_SIZEOF(RulesetCoreFrame),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const taken_bank = (unsigned int *)platform_cell_cleared(
        arguments, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const taken_number = (unsigned int *)platform_cell_cleared(
        arguments, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int ready = (scratch != EMBED_NULL) && (counted != EMBED_NULL) && (frames != EMBED_NULL) &&
                      (taken_bank != EMBED_NULL) && (taken_number != EMBED_NULL);
    if (ready != 0)
    {
        RulesetCoreScratch arranged{};
        ruleset_flat_constructs_at(&flat, (unsigned char *)flat.cell, &arranged);
        arranged.form_count = forms;
        arranged.banks[0] = banks[0];
        arranged.banks[1] = banks[1];
        arranged.banks[2] = banks[2];
        arranged.scratch = scratch;
        arranged.counted = counted;
        arranged.frames = frames;
        arranged.taken_bank = taken_bank;
        arranged.taken_number = taken_number;
        ruleset_core_scratch(&arranged);
    }
    platform_cell_released(taken_number, platform_place_g_program_owner);
    platform_cell_released(taken_bank, platform_place_g_program_owner);
    platform_cell_released(frames, platform_place_g_program_owner);
    platform_cell_released(counted, platform_place_g_program_owner);
    ruleset_flat_constructs_ended(&flat);
    if (ready == 0)
    {
        platform_cell_released(scratch, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return scratch;
}

// What a scratch register by its bank's name needs to answer one by the bank's place. That is the ruleset whose schema
// names the bank, and the scratch by name
struct RulesetNamedContext
{
    const RulesetSchema *schema;
    const RulesetNamedScratch *named;
};

static int ruleset_scratch_by_name(void *context, unsigned int bank, VerbaLinea *name)
{
    const RulesetNamedContext *const by_name = (const RulesetNamedContext *)context;
    return (by_name->named != EMBED_NULL) &&
           (by_name->named->taken(by_name->named->context, by_name->schema->banks[bank].text, name) != 0);
}

// A form written by the name its .krs file gives it, for a reader outside the code generator (target.h). A
// construct's scratch comes from `scratch` by its bank's name
int ruleset_form_written(const Ruleset *rules, const char *name, const char *const *arguments, unsigned int count,
                         const RulesetNamedScratch *scratch, VerbaLinea *text)
{
    const RulesetSchema *const schema = rules->schema;
    const unsigned int named = ruleset_find(schema->forms, schema->form_count, name);
    if ((named == schema->form_count) || (count != schema->forms[named].parameters))
    {
        return 0;
    }
    int broken = 0;
    RulesetNamedContext context = {schema, scratch};
    const ScratchRegisters by_place = {ruleset_scratch_by_name, &context};
    ruleset_opcode_text(rules, text, named, arguments, &by_place, &broken);
    return (broken == 0) ? 1 : 0;
}

int ruleset_register_written(const Ruleset *rules, const char *bank, unsigned int number, VerbaLinea *text)
{
    const RulesetSchema *const schema = rules->schema;
    const unsigned int named = ruleset_find(schema->banks, schema->bank_count, bank);
    if (named == schema->bank_count)
    {
        return 0;
    }
    // a bank's written form takes one parameter, the register's number, in every placeholder that cuts it
    const InstrTemplate *const form = &rules->banks[named];
    mmgr_line_put(text, form->pieces[0]);
    for (unsigned int at = 0u; at < form->placeholder_count; at += 1u)
    {
        mmgr_line_decimal(text, number, 1u);
        mmgr_line_put(text, form->pieces[at + 1u]);
    }
    return 1;
}

const char *ruleset_fixed_named(const Ruleset *rules, const char *name)
{
    const RulesetSchema *const schema = rules->schema;
    const unsigned int named = ruleset_find(schema->fixed, schema->fixed_count, name);
    return (named == schema->fixed_count) ? EMBED_NULL : rules->fixed[named];
}
