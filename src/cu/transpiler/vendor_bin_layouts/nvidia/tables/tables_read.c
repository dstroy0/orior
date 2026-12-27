// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tables_read.c: the instruction set of the vendor, read for the command line. The program names each encoding given by
// its class. With it go the bank, byte offset and bytes read of its constant operand, and the verdict of rule 13
// against a bank size. Or the program counts the spans of the constant address fields that every class of the set uses.
//
//     orior_tables_read <instructions.txt> class [--bank <size>] <low> <high>...
//     orior_tables_read <instructions.txt> spans
//
// `class` prints one line for each encoding:
// `<low> <high> <class> [bank <n> offset 0x<bytes> reads <bytes> <verdict>]`. The verdict is `gated` where rule 13
// blocks the read against the bank of `--bank` bytes, and `passes` where it does not. It is `unknown` where the caller
// gives no size, and the program then checks against the bank alone (cubin_safe/constant.c).
//
// `judge` reads a file of encodings, one `<low> <high>` line each, and prints the judgment of each by the whole tables
// (judged_printed). `<rules>` is a mask in hexadecimal of the TABLES_RULE_ bits that make an encoding illegal, and
// every rule where the caller gives none.
//
// `spans` prints each distinct pair of the span of a bank field and the span of an offset field. With it goes the count
// of classes that put their constant operand so: `bank <first>..<last> offset <first>..<last> <count>`. Exit 0, 2 where
// the words are not as above, and 1 where the program could not read the instruction set
#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "../cubin_safe.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "read.h"

static int spans_printed(const TablesSet *set)
{
    unsigned int bank_first[256];
    unsigned int bank_last[256];
    unsigned int offset_first[256];
    unsigned int offset_last[256];
    unsigned int counted[256];
    unsigned int spans = 0u;
    for (unsigned int at = 0u; at < set->count; at += 1u)
    {
        const TablesClass *const class_ = &set->class_[at];
        const TablesField *const bank =
            (class_->bank[0] != '\0') ? tables_field_by_operand(class_, class_->bank) : EMBED_NULL;
        const TablesField *const offset =
            (class_->offset[0] != '\0') ? tables_field_by_operand(class_, class_->offset) : EMBED_NULL;
        if ((bank == EMBED_NULL) || (offset == EMBED_NULL))
        {
            continue;
        }
        // the lowest bit of every run and the highest, the fields' spans
        unsigned int span[4] = {bank->run[0].first, bank->run[0].last, offset->run[0].first, offset->run[0].last};
        for (unsigned int run = 1u; run < bank->runs; run += 1u)
        {
            span[0] = (bank->run[run].first < span[0]) ? bank->run[run].first : span[0];
            span[1] = (bank->run[run].last > span[1]) ? bank->run[run].last : span[1];
        }
        for (unsigned int run = 1u; run < offset->runs; run += 1u)
        {
            span[2] = (offset->run[run].first < span[2]) ? offset->run[run].first : span[2];
            span[3] = (offset->run[run].last > span[3]) ? offset->run[run].last : span[3];
        }
        unsigned int found = spans;
        for (unsigned int each = 0u; (each < spans) && (found == spans); each += 1u)
        {
            found = ((bank_first[each] == span[0]) && (bank_last[each] == span[1]) && (offset_first[each] == span[2]) &&
                     (offset_last[each] == span[3]))
                        ? each
                        : found;
        }
        if ((found == spans) && (spans < 256u))
        {
            bank_first[spans] = span[0];
            bank_last[spans] = span[1];
            offset_first[spans] = span[2];
            offset_last[spans] = span[3];
            counted[spans] = 0u;
            spans += 1u;
        }
        if (found < 256u)
        {
            counted[found] += 1u;
        }
    }
    for (unsigned int each = 0u; each < spans; each += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "bank ");
        mmgr_line_decimal(output_line, bank_first[each], 1u);
        mmgr_line_put(output_line, "..");
        mmgr_line_decimal(output_line, bank_last[each], 1u);
        mmgr_line_put(output_line, " offset ");
        mmgr_line_decimal(output_line, offset_first[each], 1u);
        mmgr_line_put(output_line, "..");
        mmgr_line_decimal(output_line, offset_last[each], 1u);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, counted[each], 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}

// the names of the rules of the tables, in the order of their bits
static const char *const s_rule_names[9] = {"unused",   "fixed",    "starred",  "choice", "row",
                                            "register", "encoding", "no_class", "default"};

// The judgment `judgment` of the encoding `low` and `high` printed in one line:
// `<low> <high> <class> <verdict> <rules> unjudged <n> [<failed>]`. The verdict is `legal` where the class breaks none
// of `rules`, and `illegal` where it breaks one. The rules are `none`, or the names of the rules broken joined by
// commas. The line keeps 160 bytes of the failed text at most
static void judgment_put(unsigned long long low, unsigned long long high, const TablesJudgment *judgment,
                         unsigned int rules)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_hex(output_line, low, 16u);
    mmgr_line_ch(output_line, ' ');
    mmgr_line_hex(output_line, high, 16u);
    mmgr_line_ch(output_line, ' ');
    mmgr_line_put(output_line, (judgment->class_ != EMBED_NULL) ? judgment->class_->name : "-");
    mmgr_line_put(output_line, ((judgment->broken & rules) == 0u) ? " legal " : " illegal ");
    if (judgment->broken == 0u)
    {
        mmgr_line_put(output_line, "none");
    }
    int first = 1;
    for (unsigned int rule = 0u; rule < (EMBED_SIZEOF(s_rule_names) / EMBED_SIZEOF(s_rule_names[0])); rule += 1u)
    {
        if ((judgment->broken & (1u << rule)) != 0u)
        {
            if (!first)
            {
                mmgr_line_ch(output_line, ',');
            }
            mmgr_line_put(output_line, s_rule_names[rule]);
            first = 0;
        }
    }
    mmgr_line_put(output_line, " unjudged ");
    mmgr_line_decimal(output_line, judgment->unjudged, 1u);
    if (judgment->failed != EMBED_NULL)
    {
        char failed[161];
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = judgment->failed, .cap = EMBED_SIZEOF(failed) - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = failed, .src = judgment->failed, .bytes = length);
        failed[length] = '\0';
        mmgr_line_ch(output_line, ' ');
        mmgr_line_put(output_line, failed);
    }
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The judgment of each encoding of the text `pairs`, `size` bytes, one line `<low> <high>` in hexadecimal each, under
// the rules `rules`, printed by judgment_put. Where `every` is 0, the line is the judgment of
// tables_encoding_judged. Where it is 1, each class whose opcode reads the encoding prints its own line, in the order
// of the text. 0, or 1 where there was no memory
static int judged_printed(const TablesSet *set, const unsigned char *pairs, unsigned long long size, unsigned int rules,
                          int every)
{
    const unsigned long long room = line_longest(pairs, size) + 1ULL;
    char *const line =
        (char *)platform_cell_cleared(room, 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (line == EMBED_NULL)
    {
        return 1;
    }
    unsigned long long at = 0ULL;
    // the room of a line is below the size of the text, which an embed_word counts
    while (line_read(pairs, size, &at, line, (embed_word)room))
    {
        const char *end = EMBED_NULL;
        const unsigned long long low =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line, .end = &end, .base = 16);
        if (end == line)
        {
            continue;
        }
        const unsigned long long high =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = end, .end = EMBED_NULL, .base = 16);
        if (every)
        {
            // each class whose opcode reads the encoding, in the order of the text
            for (unsigned int place = 0u; place < set->count; place += 1u)
            {
                TablesJudgment judgment;
                if (tables_class_judged(set, &set->class_[place], low, high, &judgment))
                {
                    judgment_put(low, high, &judgment, rules);
                }
            }
            continue;
        }
        TablesJudgment judgment;
        tables_encoding_judged(set, low, high, rules, &judgment);
        judgment_put(low, high, &judgment, rules);
    }
    platform_cell_released(line, platform_place_g_program_owner);
    return 0;
}

// Each encoding of the text `pairs`, `size` bytes, one line `<low> <high>` in hexadecimal each, printed by
// tables_encoding_printed. Each prints one line: `<low> <high> <text>`, or `silent` or `illegal` in place of the text.
// 0, or 1 where there was no memory
static int encodings_printed(const TablesSet *set, const unsigned char *pairs, unsigned long long size)
{
    const unsigned long long room = line_longest(pairs, size) + 1ULL;
    char *const line =
        (char *)platform_cell_cleared(room, 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (line == EMBED_NULL)
    {
        return 1;
    }
    unsigned long long at = 0ULL;
    // the room of a line is below the size of the text, which an embed_word counts
    while (line_read(pairs, size, &at, line, (embed_word)room))
    {
        const char *end = EMBED_NULL;
        const unsigned long long low =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = line, .end = &end, .base = 16);
        if (end == line)
        {
            continue;
        }
        const unsigned long long high =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = end, .end = EMBED_NULL, .base = 16);
        char text[512];
        const TablesPrinted printed = tables_encoding_printed(set, low, high, text, EMBED_SIZEOF(text));
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_hex(output_line, low, 16u);
        mmgr_line_ch(output_line, ' ');
        mmgr_line_hex(output_line, high, 16u);
        mmgr_line_ch(output_line, ' ');
        mmgr_line_put(output_line, (printed == TABLES_PRINTED_TEXT)      ? text
                                   : (printed == TABLES_PRINTED_SILENT)  ? "silent"
                                   : (printed == TABLES_PRINTED_ILLEGAL) ? "illegal"
                                                                         : "past");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(line, platform_place_g_program_owner);
    return 0;
}

// The encodings of the known-answer check, `variants` tried for each class of `set`, one line `<low> <high>` each in
// hexadecimal. The legal ones and the illegal ones both print. A class with no opcode field prints no line. 0
static int known_printed(const TablesSet *set, unsigned int variants)
{
    for (unsigned int place = 0u; place < set->count; place += 1u)
    {
        for (unsigned int variant = 0u; variant < variants; variant += 1u)
        {
            unsigned long long low = 0ULL;
            unsigned long long high = 0ULL;
            if (!tables_known_answer_encoded(set, place, variant, &low, &high))
            {
                continue;
            }
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_hex(output_line, low, 16u);
            mmgr_line_ch(output_line, ' ');
            mmgr_line_hex(output_line, high, 16u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    return 0;
}

// 1 where `word` is `name`
static int word_is(const char *word, const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name,
                      .ci = EMBED_FALSE);
}

int program_main(int count, char **words)
{
    const int needs_more = (count > 2) && (word_is(words[2], "judge") || word_is(words[2], "classes") ||
                                           word_is(words[2], "print") || word_is(words[2], "known"));
    if ((count < 3) ||
        (!word_is(words[2], "class") && !word_is(words[2], "spans") && !word_is(words[2], "judge") &&
         !word_is(words[2], "classes") && !word_is(words[2], "print") && !word_is(words[2], "known")) ||
        (needs_more && (count < 4)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_tables_read <instructions.txt> class [--bank <size>] <low> "
                                             "<high>...\norior_tables_read <instructions.txt> spans\n"
                                             "orior_tables_read <instructions.txt> judge <pairs.txt> [<rules>]\n"
                                             "orior_tables_read <instructions.txt> classes <pairs.txt> [<rules>]\n"
                                             "orior_tables_read <instructions.txt> print <pairs.txt>\n"
                                             "orior_tables_read <instructions.txt> known <variants>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    // the instruction set read once, through the run where the run holds it, as measuring_stick_query.c reads
    // it. A file that the process holds in one cell has a size that an embed_word counts
    const unsigned char *text = EMBED_NULL;
    unsigned long long size = 0ULL;
    TablesSet set = {EMBED_NULL, 0u, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u,         {0},
                     EMBED_NULL, 0u, EMBED_NULL, 0u,         EMBED_NULL, 0u,         EMBED_NULL, 0u};
    if (!qry_member_file_blob(words[1], &text, &size) || !tables_set_read(&set, text, (embed_word)size) ||
        (set.count == 0u))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "orior_tables_read: ");
            mmgr_line_put(&engine_note.line, words[1]);
            mmgr_line_put(&engine_note.line, " contains no instruction set");
            // the line of the text that passed a bound, where the reader refused the text
            if (set.refused[0] != '\0')
            {
                mmgr_line_put(&engine_note.line, ": ");
                mmgr_line_put(&engine_note.line, set.refused);
            }
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[2], .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "spans",
                   .ci = EMBED_FALSE))
    {
        const int code = spans_printed(&set);
        tables_set_freed(&set);
        return code;
    }
    if (word_is(words[2], "judge") || word_is(words[2], "classes"))
    {
        const unsigned char *pairs = EMBED_NULL;
        unsigned long long pairs_size = 0ULL;
        // without a mask, every rule makes an encoding illegal
        const unsigned int rules = (count > 4)
                                       ? (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[4],
                                                                  .end = EMBED_NULL, .base = 16)
                                       : TABLES_RULES_EVERY;
        const int code = qry_member_file_blob(words[3], &pairs, &pairs_size)
                             ? judged_printed(&set, pairs, pairs_size, rules, word_is(words[2], "classes"))
                             : 1;
        tables_set_freed(&set);
        return code;
    }
    if (word_is(words[2], "print"))
    {
        const unsigned char *pairs = EMBED_NULL;
        unsigned long long pairs_size = 0ULL;
        const int code =
            qry_member_file_blob(words[3], &pairs, &pairs_size) ? encodings_printed(&set, pairs, pairs_size) : 1;
        tables_set_freed(&set);
        return code;
    }
    if (word_is(words[2], "known"))
    {
        // a count of variants is small, which an unsigned int holds
        const int code = known_printed(&set, (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                      .src = words[3], .end = EMBED_NULL, .base = 10));
        tables_set_freed(&set);
        return code;
    }
    int given = 3;
    unsigned long long bank_size = 0ULL;
    if (((given + 1) < count) && (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[given],
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--bank", .ci = EMBED_FALSE)))
    {
        bank_size =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[given + 1], .end = EMBED_NULL, .base = 0);
        given += 2;
    }
    for (; (given + 1) < count; given += 2)
    {
        const unsigned long long low =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[given], .end = EMBED_NULL, .base = 16);
        const unsigned long long high =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[given + 1], .end = EMBED_NULL, .base = 16);
        char line[256];
        const int classed = tables_class_described(&set, low, high, line, EMBED_SIZEOF(line));
        const TablesClass *const class_ = classed ? tables_class_of(&set, low, high) : EMBED_NULL;
        const int constant = (class_ != EMBED_NULL) && (class_->bank[0] != '\0');
        const char *verdict = "";
        if (constant)
        {
            verdict = (bank_size == 0ULL)                                 ? " unknown"
                      : cubin_constant_unsafe(&set, low, high, bank_size) ? " gated"
                                                                          : " passes";
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, line);
            mmgr_line_put(output_line, verdict);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    tables_set_freed(&set);
    return 0;
}
