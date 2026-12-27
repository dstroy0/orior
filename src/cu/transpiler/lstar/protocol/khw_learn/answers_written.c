// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// answers_written.c: what the learner passes to the run (answers_written.h)
#include "answers_written.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "forms_read.h"
#include "verba_scribo/verba_scribo.h"

// the text that a writer here puts together: its bytes, the room that they have, and the offset of the write. The
// offset is the room once a write did not fit
static char *s_text_out;
static embed_word s_text_cap;
static embed_word s_text_at;

// the `room` bytes at `out` taken as the text, empty
static void text_begun(char *out, embed_word room)
{
    s_text_out = out;
    s_text_cap = room;
    s_text_at = 0u;
}

// `text` written after what the text contains
static void text_put(const char *text)
{
    s_text_at =
        verba_textus.put(&(VerbaTextusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .text = text});
}

// `character` written after what the text contains
static void text_character(char character)
{
    s_text_at =
        verba_littera.ch(&(VerbaLitteraCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .ch = character});
}

// `value` written in base ten after what the text contains
static void text_decimal(unsigned long long value)
{
    s_text_at =
        verba_numerus.u64(&(VerbaNumerusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .val = value});
}

// `value` written in base ten with its sign after what the text contains
static void text_signed(long long value)
{
    s_text_at =
        verba_numerus.i64(&(VerbaNumerusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .sval = value});
}

// `value` written in sixteen hex digits after what the text contains
static void text_hex(unsigned long long value)
{
    s_text_at = verba_numerus.hex(
        &(VerbaNumerusCfg){.out = s_text_out, .cap = s_text_cap, .at = s_text_at, .val = value, .min = 16u});
}

// the text passed to the run as the record `name`. 1, or 0 with the reason printed
static int khw_text_passed(const char *name)
{
    const int passed = verba_finis.ok(&(VerbaFinisCfg){.cap = s_text_cap, .at = s_text_at}) &&
                       (qry_member_append(name, s_text_out, s_text_at, QRY_ORDINARY) != 0);
    if (!passed)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " was not passed to the run's buffer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return passed;
}

// run `run` of `form`, written after what the text holds, as its first bit, its last and its place. The character of
// its type comes after the place, or KHW_PLACE_NONE_TEXT where it has none
static void khw_run_printed(const KhwAnswered *answered, unsigned int run)
{
    const unsigned int type = (answered->type[run] <= KHW_TYPE_QUALIFIER) ? answered->type[run] : KHW_TYPE_REGISTER;
    text_character(' ');
    text_decimal(answered->first[run]);
    text_character(' ');
    text_decimal(answered->last[run]);
    text_character(' ');
    if (answered->place[run] == KHW_PLACE_NONE)
    {
        // a run with no place carries its type's character after the none mark where it is not a register's
        text_put(KHW_PLACE_NONE_TEXT);
        if (type != KHW_TYPE_REGISTER)
        {
            text_character(KHW_TYPE_CHARACTERS[type]);
        }
        return;
    }
    text_decimal(answered->place[run]);
    text_character(KHW_TYPE_CHARACTERS[type]);
}

// the encoding `low`, `high` written after what the text contains as two words of sixteen hex digits, each after a
// space
static void khw_encoding_printed(unsigned long long low, unsigned long long high)
{
    text_character(' ');
    text_hex(low);
    text_character(' ');
    text_hex(high);
}

int khw_answers_written(const KhwAnswered *named, unsigned int count)
{
    static char s_forms_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    text_begun(s_forms_bytes, EMBED_SIZEOF(s_forms_bytes));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const KhwAnswered *const answered = &named[at];
        if ((answered->phase != KHW_PHASE_CLASSIFIED) || (answered->runs == 0u))
        {
            continue;
        }
        char relation[64];
        text_put(khw_relation_named(answered, 0, relation, EMBED_SIZEOF(relation)));
        text_character(' ');
        text_signed(answered->signed_read);
        text_character(' ');
        text_signed(answered->signedness_queried);
        khw_encoding_printed(answered->low, answered->high);
        text_character(' ');
        text_decimal(answered->runs);
        for (unsigned int run = 0u; run < answered->runs; run += 1u)
        {
            khw_run_printed(answered, run);
        }
        text_character('\n');
    }
    return khw_text_passed(KHW_FORMS_NAME);
}

int khw_forms_left_written(const KhwLeft *left, unsigned int count)
{
    static char s_left_bytes[KHW_FORMS * (EMBED_SIZEOF(left[0].relation) + 36u)];
    text_begun(s_left_bytes, EMBED_SIZEOF(s_left_bytes));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        text_put(left[at].relation);
        khw_encoding_printed(left[at].low, left[at].high);
        text_character('\n');
    }
    return khw_text_passed(KHW_LEFT_NAME);
}

int khw_forms_work_written(const KhwAnswered *named, unsigned int count)
{
    static char s_work_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    text_begun(s_work_bytes, EMBED_SIZEOF(s_work_bytes));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const KhwAnswered *const answered = &named[at];
        char relation[64];
        text_decimal(answered->phase);
        text_character(' ');
        text_signed(answered->swapped);
        text_character(' ');
        text_put(khw_relation_named(answered, 1, relation, EMBED_SIZEOF(relation)));
        text_character(' ');
        text_signed(answered->signed_read);
        text_character(' ');
        text_signed(answered->signedness_queried);
        khw_encoding_printed(answered->low, answered->high);
        text_character(' ');
        text_decimal(answered->runs);
        for (unsigned int run = 0u; run < answered->runs; run += 1u)
        {
            khw_run_printed(answered, run);
        }
        text_character('\n');
    }
    return khw_text_passed(KHW_WORK_NAME);
}
