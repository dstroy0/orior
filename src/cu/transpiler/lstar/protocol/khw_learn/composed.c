// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// composed.c: the forms of a ruleset filled from their arguments into the texts of a composed question. The vendor's
// writer then assembles those texts
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// The line of `text`, `size` bytes, that begins with `head`, `head_length` bytes, at the start of a line. The length
// of the line, to its newline or the end of the text, goes in `*length`. The result is EMBED_NULL where no line begins
// so
static const char *khw_krs_line(const char *text, embed_word size, const char *head, embed_word head_length,
                                embed_word *length)
{
    embed_word at = 0u;
    while (at < size)
    {
        const char *const found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &text[at], .cap = size - at,
                                             .other = head, .other_cap = head_length, .ci = EMBED_FALSE);
        if (found == EMBED_NULL)
        {
            return EMBED_NULL;
        }
        // a found head lies at or past `at`, inside the text
        const embed_word place = (embed_word)(found - text);
        if ((place == 0u) || (text[place - 1u] == '\n'))
        {
            const char *const newline =
                (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = found, .bytes = size - place, .val = '\n');
            // a found newline lies at or past the head
            *length = (newline != EMBED_NULL) ? (embed_word)(newline - found) : (size - place);
            return found;
        }
        at = place + 1u;
    }
    return EMBED_NULL;
}

// The bytes `from` to `past` added to `line`. A written `\n` adds a newline, and a written `\t` adds a tab
static void khw_krs_piece_added(const char *from, const char *past, VerbaLinea *line)
{
    const char *at = from;
    while (at < past)
    {
        const char *const slash =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .bytes = (embed_word)(past - at), .val = '\\');
        if ((slash == EMBED_NULL) || ((slash + 1) >= past))
        {
            mmgr_line_put_max(line, at, (embed_word)(past - at));
            return;
        }
        mmgr_line_put_max(line, at, (embed_word)(slash - at));
        if (slash[1] == 'n')
        {
            mmgr_line_ch(line, '\n');
        }
        else if (slash[1] == 't')
        {
            mmgr_line_ch(line, '\t');
        }
        else
        {
            mmgr_line_put_max(line, slash, 2u);
        }
        at = slash + 2;
    }
}

// The fixed register `name`, `length` bytes, of the schema text `fixed`, `fixed_size` bytes, added to `line`. Its
// line is `fixed <name> = <register>`. The result is 1, or 0 where the schema gives no such register
static int khw_krs_fixed_added(const char *fixed, embed_word fixed_size, const char *name, embed_word length,
                               VerbaLinea *line)
{
    char head[96];
    VerbaLinea head_line = mmgr_line_over(head, EMBED_SIZEOF(head));
    mmgr_line_put(&head_line, "fixed ");
    mmgr_line_put_max(&head_line, name, length);
    mmgr_line_put(&head_line, " = ");
    const embed_word head_length = head_line.at;
    if (!mmgr_line_ok(&head_line))
    {
        return 0;
    }
    (void)mmgr_line_finish(&head_line);
    embed_word line_length = 0u;
    const char *const found = khw_krs_line(fixed, fixed_size, head, head_length, &line_length);
    if ((found == EMBED_NULL) || (line_length <= head_length))
    {
        return 0;
    }
    const char *const value = &found[head_length];
    const embed_word value_length = line_length - head_length;
    const embed_word written =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = value, .cap = value_length, .other = " \t\r");
    mmgr_line_put_max(line, value, written);
    return written != 0u;
}

int khw_krs_form_added(const char *ruleset, embed_word size, const char *fixed, embed_word fixed_size, const char *name,
                       const char *const *arguments, unsigned int count, VerbaLinea *line)
{
    char head[96];
    VerbaLinea head_line = mmgr_line_over(head, EMBED_SIZEOF(head));
    mmgr_line_put(&head_line, "form ");
    mmgr_line_put(&head_line, name);
    mmgr_line_ch(&head_line, ' ');
    const embed_word head_length = head_line.at;
    if (!mmgr_line_ok(&head_line))
    {
        return 0;
    }
    (void)mmgr_line_finish(&head_line);
    embed_word length = 0u;
    const char *const found = khw_krs_line(ruleset, size, head, head_length, &length);
    const char *const equals =
        (found != EMBED_NULL) ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = found, .cap = length, .other = " = ",
                                           .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
                              : EMBED_NULL;
    if ((equals == EMBED_NULL) || ((embed_word)(equals - found) < (head_length - 1u)))
    {
        return 0;
    }
    // the parameters, each a word between the head and the ` = `
    const char *parameter[KHW_COMPOSED_ARGUMENTS];
    embed_word parameter_length[KHW_COMPOSED_ARGUMENTS];
    unsigned int parameters = 0u;
    const char *at = &found[head_length - 1u];
    while (at < equals)
    {
        at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = (embed_word)(equals - at), .other = " ");
        const embed_word word =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = (embed_word)(equals - at), .other = " ");
        if (word == 0u)
        {
            break;
        }
        if (parameters == KHW_COMPOSED_ARGUMENTS)
        {
            return 0;
        }
        parameter[parameters] = at;
        parameter_length[parameters] = word;
        parameters += 1u;
        at += word;
    }
    if (parameters != count)
    {
        return 0;
    }
    // the text, a piece before each placeholder and the piece after the last
    const char *const past = &found[length];
    const char *piece = equals + 3;
    while (piece < past)
    {
        const char *const open = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = piece,
                                                          .bytes = (embed_word)(past - piece), .val = '{');
        if (open == EMBED_NULL)
        {
            khw_krs_piece_added(piece, past, line);
            break;
        }
        khw_krs_piece_added(piece, open, line);
        const char *const close = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = open + 1,
                                                           .bytes = (embed_word)(past - (open + 1)), .val = '}');
        if (close == EMBED_NULL)
        {
            return 0;
        }
        const embed_word named = (embed_word)(close - (open + 1));
        unsigned int place = 0u;
        while ((place < parameters) &&
               ((parameter_length[place] != named) ||
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = parameter[place], .other = open + 1, .bytes = named) != 0)))
        {
            place += 1u;
        }
        if (place < parameters)
        {
            mmgr_line_put(line, arguments[place]);
        }
        else if (!khw_krs_fixed_added(fixed, fixed_size, open + 1, named, line))
        {
            return 0;
        }
        piece = close + 1;
    }
    return mmgr_line_ok(line);
}

int khw_forms_composed(const char *ruleset, embed_word size, const char *fixed, embed_word fixed_size,
                       const KhwComposedForm *forms, unsigned int form_count, char (*texts)[KHW_COMPOSED_TEXT_BYTES],
                       unsigned int text_count)
{
    static VerbaLinea s_line[KHW_COMPOSED_TEXTS];
    if (text_count > KHW_COMPOSED_TEXTS)
    {
        return 0;
    }
    for (unsigned int text = 0u; text < text_count; text += 1u)
    {
        s_line[text] = mmgr_line_over(texts[text], KHW_COMPOSED_TEXT_BYTES);
    }
    int composed = 1;
    for (unsigned int at = 0u; composed && (at < form_count); at += 1u)
    {
        const KhwComposedForm *const form = &forms[at];
        composed = (form->text < text_count) && khw_krs_form_added(ruleset, size, fixed, fixed_size, form->name,
                                                                   form->arguments, form->count, &s_line[form->text]);
    }
    for (unsigned int text = 0u; text < text_count; text += 1u)
    {
        composed = composed && mmgr_line_ok(&s_line[text]);
        (void)mmgr_line_finish(&s_line[text]);
    }
    return composed;
}

int khw_texts_assembled(const KhwVendorWriter *writer, char (*texts)[KHW_COMPOSED_TEXT_BYTES], unsigned int count,
                        unsigned char (*pieces)[KHW_COMPOSED_PLACES * KHW_INSTRUCTION], unsigned int *places)
{
    static unsigned long long s_call = 0ULL;
    static char s_passed[(KHW_COMPOSED_TEXTS * KHW_COMPOSED_TEXT_BYTES) + 64u];
    if (count > KHW_COMPOSED_TEXTS)
    {
        return 0;
    }
    s_call += 1ULL;
    VerbaLinea passed = mmgr_line_over(s_passed, EMBED_SIZEOF(s_passed));
    mmgr_line_put(&passed, "call ");
    mmgr_line_decimal(&passed, s_call, 1u);
    mmgr_line_ch(&passed, '\n');
    for (unsigned int text = 0u; text < count; text += 1u)
    {
        mmgr_line_put(&passed, texts[text]);
        mmgr_line_put(&passed, "\f\n");
    }
    const embed_word passed_size = passed.at;
    const int fits = mmgr_line_ok(&passed);
    (void)mmgr_line_finish(&passed);
    if (!fits ||
        (qry_member_append(ASSEMBLED_BLOB_TEXTS_NAME, s_passed, (unsigned long long)passed_size, QRY_ORDINARY) ==
         0ULL) ||
        !khw_vendor_run(writer, "assemble", ASSEMBLED_BLOB_TEXTS_NAME))
    {
        return 0;
    }
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    unsigned long long call = 0ULL;
    unsigned int assembled = 0u;
    if (!qry_member_blob(ASSEMBLED_BLOB_NAME, &bytes, &size, EMBED_NULL) || (size < ASSEMBLED_BLOB_HEAD_BYTES))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &call, .src = bytes, .bytes = EMBED_SIZEOF(call));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &assembled, .src = bytes + EMBED_SIZEOF(call),
               .bytes = EMBED_SIZEOF(assembled));
    if ((call != s_call) || (assembled != count))
    {
        return 0;
    }
    unsigned long long at = ASSEMBLED_BLOB_HEAD_BYTES;
    for (unsigned int text = 0u; text < count; text += 1u)
    {
        unsigned int text_places = 0u;
        if ((at + ASSEMBLED_BLOB_COUNT_BYTES) > size)
        {
            return 0;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &text_places, .src = bytes + at, .bytes = EMBED_SIZEOF(text_places));
        at += ASSEMBLED_BLOB_COUNT_BYTES;
        const unsigned long long length = (unsigned long long)text_places * KHW_INSTRUCTION;
        if ((text_places == 0u) || (text_places > KHW_COMPOSED_PLACES) || ((at + length) > size))
        {
            return 0;
        }
        // a text's code is at max KHW_COMPOSED_PLACES instructions, which an embed_word counts
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pieces[text], .src = bytes + at, .bytes = (embed_word)length);
        places[text] = text_places;
        at += length;
    }
    return 1;
}
