// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ruleset_core_read.h: a ruleset's entries, constructs' lines and file read (ruleset_core.h includes the parts in
// order)
#ifndef RULESET_CORE_READ_H
#define RULESET_CORE_READ_H

#include "ruleset_core_words.h"

// the read ended with `end`, naming the bank, register or form `at` and the file's span `word`; 0 returned
CODEGEN_CORE int ruleset_core_ended(RulesetCoreRead *read, unsigned int end, unsigned int at, RulesetCoreSpan word)
{
    read->end = end;
    read->at = at;
    read->word = word;
    return 0;
}

// one entry of a ruleset, read against the schema of the ruleset, as ruleset_entry reads it. `type` is the first word
// of its line, and `rest` is the rest of the line. The result is 1 where the entry is valid, else 0 with the reason in
// the end of the read
CODEGEN_CORE int ruleset_core_entry(RulesetCoreRead *read, RulesetCoreSpan type, RulesetCoreSpan rest)
{
    const RulesetCoreSchema *const schema = &read->schema;
    // a named entry's head is its name and parameters, and its text follows the head's "= "
    const unsigned int equals = ruleset_core_find_character(read, rest, (unsigned char)'=', 0u);
    const int has_equals = equals != rest.length;
    const unsigned int head_count = ruleset_core_words(read, ruleset_core_part(rest, 0u, equals));
    const unsigned int text_at =
        (has_equals == 0)
            ? rest.length
            : ((((equals + 1u) < rest.length) && (read->text[rest.first + equals + 1u] == ' ')) ? (equals + 2u)
                                                                                                : (equals + 1u));
    const RulesetCoreSpan text = ruleset_core_part(rest, text_at, rest.length);
    const RulesetCoreSpan none = {0u, 0u};
    const RulesetCoreSpan name = (head_count == 0u) ? none : read->words[0];
    const RulesetCoreSpan *const parameters = &read->words[1];
    const unsigned int parameter_count = (head_count == 0u) ? 0u : (head_count - 1u);
    RulesetCoreTemplate form = {0u, 0u, 0u};
    // the head: the name of the ruleset, the toolchain that builds its text, and where its header comes from. Then the
    // four values that a file can leave out:
    //   - shared, 1 where the lane stores the file and its signs in shared memory.
    //   - write_ports, the memory writes that its text can make in one state.
    //   - scalars, 1 where each register is a variable of its own, which its declare form writes alone.
    //   - part, the part whose .krs and .kdm the read takes after the file.
    if (ruleset_core_is(read, type, "ruleset") || ruleset_core_is(read, type, "toolchain") ||
        ruleset_core_is(read, type, "header") || ruleset_core_is(read, type, "shared") ||
        ruleset_core_is(read, type, "write_ports") || ruleset_core_is(read, type, "scalars") ||
        ruleset_core_is(read, type, "part"))
    {
        RulesetCoreSpan *const value = ruleset_core_is(read, type, "ruleset")       ? &read->name
                                       : ruleset_core_is(read, type, "toolchain")   ? &read->toolchain
                                       : ruleset_core_is(read, type, "header")      ? &read->header
                                       : ruleset_core_is(read, type, "shared")      ? &read->shared
                                       : ruleset_core_is(read, type, "write_ports") ? &read->write_ports
                                       : ruleset_core_is(read, type, "scalars")     ? &read->scalars
                                                                                    : &read->part;
        if ((has_equals != 0) || (head_count != 1u) || (value->length != 0u))
        {
            return ruleset_core_ended(read, RULESET_CORE_NOT_ONE_WORD, 0u, type);
        }
        *value = name;
        return 1;
    }
    if (ruleset_core_is(read, type, "bank"))
    {
        const unsigned int bank = ruleset_core_find(read, schema->banks, schema->bank_count, name);
        const RulesetCoreSpan bank_parameter = {0u, 1u};
        if ((has_equals == 0) || (bank == schema->bank_count) || (parameter_count != 0u) ||
            (read->bank_given[bank] != 0u) ||
            !ruleset_core_split(read, text, (const unsigned char *)RULESET_CORE_BANK_PARAMETER, &bank_parameter, 1u, 0,
                                &form))
        {
            return ruleset_core_ended(read, RULESET_CORE_BANK_WRONG, 0u, name);
        }
        read->banks[bank] = form;
        read->bank_given[bank] = 1u;
        return 1;
    }
    if (ruleset_core_is(read, type, "fixed"))
    {
        const unsigned int fixed = ruleset_core_find(read, schema->fixed, schema->fixed_count, name);
        if ((has_equals == 0) || (fixed == schema->fixed_count) || (parameter_count != 0u) ||
            (read->fixed_given[fixed] != 0u) || !ruleset_core_split(read, text, read->text, parameters, 0u, 0, &form))
        {
            return ruleset_core_ended(read, RULESET_CORE_REGISTER_WRONG, 0u, name);
        }
        read->fixed[fixed] = read->pieces[form.piece_first];
        read->fixed_given[fixed] = 1u;
        return 1;
    }
    if (ruleset_core_is(read, type, "form"))
    {
        const unsigned int named = ruleset_core_find(read, schema->forms, schema->form_count, name);
        // a form with nothing after its equals has not specified whether it is a nop or an error, and is neither
        if ((has_equals == 0) || (text.length == 0u) || (named == schema->form_count) ||
            (parameter_count != schema->form_parameters[named]) || (read->form_given[named] != 0u) ||
            !ruleset_core_split(read, text, read->text, parameters, parameter_count, 1, &form))
        {
            return ruleset_core_ended(read, RULESET_CORE_FORM_WRONG, 0u, name);
        }
        read->forms[named] = form;
        read->form_given[named] = (unsigned char)RULESET_CORE_GIVEN;
        return 1;
    }
    // a nop and an err are the head of a form with no equals and no text. Both write nothing. A lane that decides an
    // err gets a refusal. A lane that decides a nop gets its text without it
    if (ruleset_core_is(read, type, "nop") || ruleset_core_is(read, type, "err"))
    {
        const unsigned int named = ruleset_core_find(read, schema->forms, schema->form_count, name);
        if ((has_equals != 0) || (named == schema->form_count) || (parameter_count != schema->form_parameters[named]) ||
            (read->form_given[named] != 0u) || !ruleset_core_split(read, text, read->text, parameters, 0u, 0, &form))
        {
            return ruleset_core_ended(read, RULESET_CORE_FORM_WRONG, 0u, name);
        }
        read->forms[named] = form;
        read->form_given[named] =
            (unsigned char)(ruleset_core_is(read, type, "nop") ? RULESET_CORE_GIVEN_NOP : RULESET_CORE_GIVEN_ERR);
        return 1;
    }
    if (ruleset_core_is(read, type, "construct"))
    {
        // a construct's head is its name and parameters as a form's is, with no text: its lines follow, to `end`
        const unsigned int named = ruleset_core_find(read, schema->forms, schema->form_count, name);
        if ((has_equals != 0) || (named == schema->form_count) || (parameter_count != schema->form_parameters[named]) ||
            (read->form_given[named] != 0u))
        {
            return ruleset_core_ended(read, RULESET_CORE_CONSTRUCT_WRONG, 0u, name);
        }
        read->building = named;
        for (unsigned int parameter = 0u; parameter < parameter_count; parameter += 1u)
        {
            read->building_parameters[parameter] = parameters[parameter];
        }
        read->building_parameter_count = parameter_count;
        read->constructs[named].line_first = read->line_count;
        read->constructs[named].line_count = 0u;
        return 1;
    }
    return ruleset_core_ended(read, RULESET_CORE_NO_TYPE, 0u, type);
}

// one line of the construct in the read, as ruleset_pseudo_line reads it. `end` closes it. Any other line is a form,
// or a construct that the file gives before it, and its arguments, split at spaces. The result is 1 where the line is
// valid, else 0 with the reason in the end of the read
CODEGEN_CORE int ruleset_core_pseudo_line(RulesetCoreRead *read, RulesetCoreSpan line)
{
    const RulesetCoreSchema *const schema = &read->schema;
    RulesetCoreConstruct *const construct = &read->constructs[read->building];
    const RulesetCoreSpan none = {0u, 0u};
    if (ruleset_core_is(read, line, "end"))
    {
        if (construct->line_count == 0u)
        {
            return ruleset_core_ended(read, RULESET_CORE_NO_LINES, read->building, none);
        }
        read->form_given[read->building] = 1u;
        read->building = schema->form_count;
        return 1;
    }
    const unsigned int word_count = ruleset_core_words(read, line);
    const unsigned int named = (word_count == 0u)
                                   ? schema->form_count
                                   : ruleset_core_find(read, schema->forms, schema->form_count, read->words[0]);
    // a form or construct that the file gave before. A later one, or the construct itself, makes a loop
    if ((named == schema->form_count) || (read->form_given[named] == 0u) ||
        ((word_count - 1u) != schema->form_parameters[named]))
    {
        return ruleset_core_ended(read, RULESET_CORE_LINE_FORM, read->building,
                                  (word_count == 0u) ? none : read->words[0]);
    }
    RulesetCoreLine written = {named, read->argument_count, 0u};
    for (unsigned int at = 1u; at < word_count; at += 1u)
    {
        const RulesetCoreSpan word = read->words[at];
        RulesetCoreArgument argument = {RULESET_CORE_TEXT, 0u, 0u, word};
        for (unsigned int parameter = 0u; parameter < read->building_parameter_count; parameter += 1u)
        {
            if (ruleset_core_equal(&read->text[word.first], word.length,
                                   &read->text[read->building_parameters[parameter].first],
                                   read->building_parameters[parameter].length))
            {
                argument.type = RULESET_CORE_PARAMETER;
                argument.placeholder = parameter;
            }
        }
        const unsigned int colon = ruleset_core_find_character(read, word, (unsigned char)':', 0u);
        const int braced = (word.length > 4u) && (read->text[word.first] == '{') &&
                           (read->text[word.first + word.length - 1u] == '}') && (colon != word.length);
        if (braced)
        {
            unsigned int bank = 0u;
            unsigned int number = 0u;
            if (!ruleset_core_scratch_word(read, ruleset_core_part(word, 1u, word.length - 2u), &bank, &number))
            {
                return ruleset_core_ended(read, RULESET_CORE_SCRATCH_WORD, read->building, word);
            }
            argument.type = RULESET_CORE_SCRATCH;
            argument.placeholder = bank;
            argument.number = number;
        }
        read->arguments[read->argument_count] = argument;
        read->argument_count += 1u;
    }
    written.argument_count = read->argument_count - written.argument_first;
    read->lines[read->line_count] = written;
    read->line_count += 1u;
    construct->line_count += 1u;
    return 1;
}

// Each place of a given form that names a fixed register, written as the text of the register. This runs once the file
// gives each fixed register.
//
// The piece before the place, the register and the piece after it become one piece, written past the read characters.
// The pieces of one form fold into the piece in the write while it ends the characters. The code copies them only
// where it does not. The result is 0 where the characters of the read cannot hold them
CODEGEN_CORE int ruleset_core_fixed_folded(RulesetCoreRead *read)
{
    for (unsigned int named = 0u; named < read->schema.form_count; named += 1u)
    {
        RulesetCoreTemplate *const form = &read->forms[named];
        if (read->form_given[named] != (unsigned char)RULESET_CORE_GIVEN)
        {
            continue;
        }
        unsigned int written = 0u;
        unsigned int remaining = 0u;
        for (unsigned int at = 0u; (at + 1u) < form->piece_count; at += 1u)
        {
            const unsigned int value = read->placeholders[form->placeholder_first + at];
            const RulesetCoreSpan after = read->pieces[form->piece_first + at + 1u];
            if (value < RULESET_CORE_FIXED_PLACE)
            {
                read->placeholders[form->placeholder_first + remaining] = value;
                remaining += 1u;
                written += 1u;
                read->pieces[form->piece_first + written] = after;
                continue;
            }
            RulesetCoreSpan *const piece = &read->pieces[form->piece_first + written];
            const RulesetCoreSpan fixed = read->fixed[value - RULESET_CORE_FIXED_PLACE];
            const int ends = (piece->first + piece->length) == read->character_count;
            const unsigned int needed = (ends ? 0u : piece->length) + fixed.length + after.length;
            if ((read->character_capacity - read->character_count) < needed)
            {
                return 0;
            }
            if (!ends)
            {
                const unsigned int first = read->character_count;
                for (unsigned int character = 0u; character < piece->length; character += 1u)
                {
                    read->characters[read->character_count] = read->characters[piece->first + character];
                    read->character_count += 1u;
                }
                piece->first = first;
            }
            for (unsigned int character = 0u; character < fixed.length; character += 1u)
            {
                read->characters[read->character_count] = read->characters[fixed.first + character];
                read->character_count += 1u;
            }
            for (unsigned int character = 0u; character < after.length; character += 1u)
            {
                read->characters[read->character_count] = read->characters[after.first + character];
                read->character_count += 1u;
            }
            piece->length += fixed.length + after.length;
        }
        form->piece_count = written + 1u;
    }
    return 1;
}

// the file, read into the read against its schema, as ruleset_read reads it after it opens the file. Its first line
// is krs 1, and each entry is valid.
//
// The file gives each bank, fixed register and form that the code generator names, with the name, toolchain and header
// of the ruleset. Else the read ends with the reason. A line that begins with # is a comment, and a blank line is
// nothing
CODEGEN_CORE void ruleset_core_read(RulesetCoreRead *read)
{
    const RulesetCoreSchema *const schema = &read->schema;
    const RulesetCoreSpan none = {0u, 0u};
    const RulesetCoreTemplate empty = {0u, 0u, 0u};
    read->character_count = 0u;
    read->piece_count = 0u;
    read->placeholder_count = 0u;
    read->line_count = 0u;
    read->argument_count = 0u;
    read->name = none;
    read->toolchain = none;
    read->header = none;
    read->shared = none;
    read->write_ports = none;
    read->scalars = none;
    read->part = none;
    read->building = schema->form_count;
    read->building_parameter_count = 0u;
    read->end = RULESET_CORE_OK;
    read->line = 0u;
    read->at = 0u;
    read->word = none;
    for (unsigned int bank = 0u; bank < schema->bank_count; bank += 1u)
    {
        read->banks[bank] = empty;
        read->bank_given[bank] = 0u;
    }
    for (unsigned int fixed = 0u; fixed < schema->fixed_count; fixed += 1u)
    {
        read->fixed[fixed] = none;
        read->fixed_given[fixed] = 0u;
    }
    for (unsigned int form = 0u; form < schema->form_count; form += 1u)
    {
        read->forms[form] = empty;
        read->form_given[form] = 0u;
        read->constructs[form].line_first = 0u;
        read->constructs[form].line_count = 0u;
    }
    const RulesetCoreSpan file = {0u, read->text_length};
    unsigned int number = 0u;
    unsigned int at = 0u;
    int ok = 1;
    while ((at < read->text_length) && (ok != 0))
    {
        const unsigned int end = ruleset_core_find_character(read, file, (unsigned char)'\n', at);
        // a checkout that also ends its lines with a carriage return keeps each line as its writer wrote it
        const unsigned int line_end = ((end > at) && (read->text[end - 1u] == '\r')) ? (end - 1u) : end;
        const RulesetCoreSpan line = {at, line_end - at};
        number += 1u;
        at = end + 1u;
        const unsigned int space = ruleset_core_find_character(read, line, (unsigned char)' ', 0u);
        const int constructing = read->building != schema->form_count;
        read->line = number;
        if (number == 1u)
        {
            ok = ruleset_core_is(read, line, "krs 1") ? 1 : ruleset_core_ended(read, RULESET_CORE_NOT_KRS, 0u, none);
        }
        else if ((line.length == 0u) || (read->text[line.first] == '#'))
        {
            ok = 1;
        }
        else if (constructing)
        {
            ok = ruleset_core_pseudo_line(read, line);
        }
        else
        {
            const RulesetCoreSpan rest =
                (space == line.length) ? none : ruleset_core_part(line, space + 1u, line.length);
            ok = ruleset_core_entry(read, ruleset_core_part(line, 0u, space), rest);
        }
    }
    if (ok == 0)
    {
        return;
    }
    read->line = 0u;
    if (read->building != schema->form_count)
    {
        ruleset_core_ended(read, RULESET_CORE_NO_END, read->building, none);
        return;
    }
    for (unsigned int bank = 0u; bank < schema->bank_count; bank += 1u)
    {
        if (read->bank_given[bank] == 0u)
        {
            ruleset_core_ended(read, RULESET_CORE_BANK_MISSING, bank, none);
            return;
        }
    }
    for (unsigned int fixed = 0u; fixed < schema->fixed_count; fixed += 1u)
    {
        if (read->fixed_given[fixed] == 0u)
        {
            ruleset_core_ended(read, RULESET_CORE_REGISTER_MISSING, fixed, none);
            return;
        }
    }
    // a form of the schema that the file does not give is open (P10). Its mark stays 0, and the file reads. A lane that
    // decides the form gets a refusal where the code writes it (ruleset_opcode_text), as a lane that decides an err does
    if (!ruleset_core_fixed_folded(read))
    {
        ruleset_core_ended(read, RULESET_CORE_FORM_WRONG, 0u, none);
        return;
    }
    if ((read->name.length == 0u) || (read->toolchain.length == 0u) || (read->header.length == 0u))
    {
        ruleset_core_ended(read, RULESET_CORE_UNNAMED, 0u, none);
    }
}

#endif
