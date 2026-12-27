// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_forms.c: the frame forms of a part's ruleset. The module reads the table of names, writes a form's line as
// the schema's form, and writes the lines. The ruleset's own line stays where the run passes none.
#include "frame_forms.h"
#include "../../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../text/parsers/line_read.h"
#include "../../krf/krf.h"
#include "fixed.h"
#include "krs_write_internal.h"
#include "verba_scribo/verba_scribo.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int frame_forms_text_order(const char *left, const char *right, embed_word cap)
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

// 1 where `relation` starts with the frame's name or the wide relations' name, as khw_write writes them
int krs_frame_relation(const char *relation)
{
    static const char *const s_named[] = {KRS_READS_FRAME, KRS_READS_WIDE};
    for (unsigned int each = 0u; each < (unsigned int)(EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0])); each += 1u)
    {
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = relation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = s_named[each], .ci = EMBED_FALSE))
        {
            return 1;
        }
    }
    return 0;
}

// The max rows the table contains, the max places a row gives a form's parameters, and the longest qualifiers that a
// row gives.
#define KRS_FRAME_ROWS 64u

#define KRS_FRAME_PLACES 8u

#define KRS_FRAME_QUALIFIERS 32u

// The max form lines a ruleset gives, and the longest line.
#define KRS_FRAME_GIVEN_MAX 256u

#define KRS_FRAME_LINE (KRS_FRAME_TEXT * 2u)

// One row of the table: the relation and the schema's form the writer writes it as. The row also holds the qualifiers
// that the mnemonic of the form holds past its first dot, `-` for any. It also holds the place of the relation's tuple
// that each of the form's parameters takes, in the parameters' order.
typedef struct
{
    char relation[KRS_FRAME_RELATION];
    char form[KRS_NAME];
    char qualifiers[KRS_FRAME_QUALIFIERS];
    unsigned int place[KRS_FRAME_PLACES];
    unsigned int places;
} KrsFrameRow;

static KrsFrameRow s_row[KRS_FRAME_ROWS];
static unsigned int s_rows;

// A form line the ruleset gave before this run: the form's name and the whole line.
typedef struct
{
    char name[KRS_NAME];
    char line[KRS_FRAME_LINE];
} KrsFrameGiven;

// The table's path if the caller passes none: frame_forms.tsv in this source's folder in the tree of the build.
static void frame_table_beside(char *path, embed_word room)
{
    const char *const file = __FILE__;
    const char *const forward =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = file, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = file, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const slash = (back == EMBED_NULL)                            ? forward
                              : ((forward == EMBED_NULL) || (back > forward)) ? back
                                                                              : forward;
    // The folder is __FILE__ up to and with its last slash. A file name with no folder is in this folder.
    const int folder = (slash != EMBED_NULL) ? (int)((slash - file) + 1) : 0;
    {
        VerbaLinea buffer_line = mmgr_line_over(path, room);
        mmgr_line_put_max(&buffer_line, file, (embed_word)(folder));
        mmgr_line_put(&buffer_line, "frame_forms.tsv");
        (void)mmgr_line_finish(&buffer_line);
    }
}

unsigned int krs_frame_read(const char *path)
{
    char beside[1024];
    if (path == EMBED_NULL)
    {
        frame_table_beside(beside, EMBED_SIZEOF(beside));
        path = beside;
    }
    s_rows = 0u;
    const unsigned char *file_bytes = EMBED_NULL;
    unsigned long long file_size = 0ULL;
    unsigned long long file_at = 0ULL;
    if (!qry_member_file_blob(path, &file_bytes, &file_size))
    {
        return 0u;
    }
    char line[1024];
    while (line_read(file_bytes, file_size, &file_at, line, EMBED_SIZEOF(line)))
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        if ((line[0] == '#') || (line[0] == '\0'))
        {
            continue;
        }
        // each tab reached through the line itself, which the loop writes
        const char *const form_found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        const char *const qualifiers_found = (form_found != EMBED_NULL)
                                                 ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = form_found + 1,
                                                              .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t')
                                                 : EMBED_NULL;
        if (qualifiers_found == EMBED_NULL)
        {
            continue;
        }
        char *const form = &line[form_found - line];
        char *const qualifiers = &line[qualifiers_found - line];
        *form = '\0';
        *qualifiers = '\0';
        // The places column can be empty, a form of no parameters, and a line can end before it.
        const char *const places_found = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = qualifiers + 1,
                                                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\t');
        char *const places = (places_found != EMBED_NULL) ? &line[places_found - line] : EMBED_NULL;
        if (places != EMBED_NULL)
        {
            *places = '\0';
        }
        // The head line names the columns.
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "relation",
                       .ci = EMBED_FALSE))
        {
            continue;
        }
        // The table refuses a row past its count, or a column past its bound, and reads no row.
        if ((s_rows == KRS_FRAME_ROWS) ||
            (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR) >=
             KRS_FRAME_RELATION) ||
            (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = form + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR) >=
             KRS_NAME) ||
            (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = qualifiers + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR) >=
             KRS_FRAME_QUALIFIERS))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_krs_write: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, ": the row of ");
            mmgr_line_put(output_line, line);
            mmgr_line_put(output_line,
                          (s_rows == KRS_FRAME_ROWS) ? " is past the count of rows" : " has a column past its bound");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
            s_rows = 0u;
            return 0u;
        }
        KrsFrameRow *const row = &s_row[s_rows];
        {
            VerbaLinea buffer_line = mmgr_line_over(row->relation, EMBED_SIZEOF(row->relation));
            mmgr_line_put(&buffer_line, line);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(row->form, EMBED_SIZEOF(row->form));
            mmgr_line_put(&buffer_line, form + 1);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(row->qualifiers, EMBED_SIZEOF(row->qualifiers));
            mmgr_line_put(&buffer_line, qualifiers + 1);
            (void)mmgr_line_finish(&buffer_line);
        }
        row->places = 0u;
        const char *rest = (places != EMBED_NULL) ? (places + 1) : "";
        unsigned long long place = 0ULL;
        while ((row->places < KRS_FRAME_PLACES) && line_number(&rest, 0, &place) && (place <= 0xffffffffULL))
        {
            // A place is a small number that an unsigned int represents.
            row->place[row->places] = (unsigned int)place;
            row->places += 1u;
        }
        s_rows += 1u;
    }
    return s_rows;
}

// Return how many places `text` contains, each {<place>} counted once.
static unsigned int frame_places_count(const char *text)
{
    unsigned int seen = 0u;
    // each open brace, where a place begins, reached from the one before it
    for (const char *walk =
             EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '{');
         walk != EMBED_NULL; walk = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = walk + 1,
                                               .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '{'))
    {
        unsigned int place = 0u;
        int length = 0;
        if (krs_place_read(walk, &place, &length) && (place < 32u))
        {
            seen |= 1u << place;
        }
    }
    unsigned int count = 0u;
    for (unsigned int bit = 0u; bit < 32u; bit += 1u)
    {
        count += (seen >> bit) & 1u;
    }
    return count;
}

// Return 1 if the qualifiers of `row` fit the mnemonic of `text`. The row's `-` fits each mnemonic. Other qualifiers
// fit where they are the same as the mnemonic past its first dot. A mnemonic with no dot has empty qualifiers. A guard
// before the mnemonic is not part of the mnemonic.
static int frame_qualifiers_fit(const KrsFrameRow *row, const char *text)
{
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->qualifiers, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "-",
                   .ci = EMBED_FALSE))
    {
        return 1;
    }
    const char *mnemonic = text;
    if (mnemonic[0] == '@')
    {
        const char *const space =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = mnemonic, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
        mnemonic = (space != EMBED_NULL) ? (space + 1) : "";
    }
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = mnemonic, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
    const char *const dot = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = mnemonic, .cap = length, .byte = '.');
    const char *const qualifiers = (dot != EMBED_NULL) ? (dot + 1) : &mnemonic[length];
    // the dot is inside the mnemonic, and the qualifiers end where the mnemonic ends
    const embed_word qualifiers_length = (embed_word)(&mnemonic[length] - qualifiers);
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->qualifiers, .cap = PLATFORM_TEXT_TO_TERMINATOR) !=
        qualifiers_length)
    {
        return 0;
    }
    return (qualifiers_length == 0u) ||
           (EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = qualifiers, .cap = qualifiers_length,
                       .other = row->qualifiers, .ci = EMBED_FALSE) >= qualifiers_length);
}

// Return 1 if `row` names `form`. The row is of the relation of the form, and its qualifiers fit the mnemonic of the
// form. Its places are as many as the text of the form contains.
static int frame_row_fits(const KrsFrameRow *row, const KrsFrameForm *form)
{
    return (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->relation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = form->relation, .ci = EMBED_FALSE)) &&
           frame_qualifiers_fit(row, form->text) && (row->places == frame_places_count(form->text));
}

// Return the first row that names `form`, or EMBED_NULL if none does.
static const KrsFrameRow *frame_row_of(const KrsFrameForm *form)
{
    for (unsigned int at = 0u; at < s_rows; at += 1u)
    {
        if (frame_row_fits(&s_row[at], form))
        {
            return &s_row[at];
        }
    }
    return EMBED_NULL;
}

// Write `form` without its guard into `bare` if its text opens with a placed guard, `@{<place>}`, and that is its
// one place. The vendor writes a guard at every predicate as none. The form read with its guard is then also the
// relation's form with no place, as exit_if's instruction is return's. Return 1 if `bare` holds the form.
static int frame_unguarded(const KrsFrameForm *form, KrsFrameForm *bare)
{
    unsigned int place = 0u;
    int length = 0;
    if ((form->text[0] != '@') || !krs_place_read(form->text + 1, &place, &length) || (form->text[length + 1] != ' ') ||
        (frame_places_count(form->text) != 1u))
    {
        return 0;
    }
    *bare = *form;
    {
        VerbaLinea buffer_line = mmgr_line_over(bare->text, EMBED_SIZEOF(bare->text));
        mmgr_line_put(&buffer_line, form->text + length + 2);
        (void)mmgr_line_finish(&buffer_line);
    }
    return 1;
}

// Write `form` into `line` as the schema's form `row` names. Return 1, or 0 if the row fits no parameters the
// ruleset names or the line does not fit.
static int frame_row_named(const KrsFrameRow *row, const KrsFrameForm *form, const char *named_ruleset, char *line,
                           embed_word room)
{
    if (row == EMBED_NULL)
    {
        return 0;
    }
    char parameter[KRS_PARAMETERS][KRS_NAME];
    const unsigned int parameters = krs_parameters_named(named_ruleset, row->form, parameter);
    if (parameters != row->places)
    {
        return 0;
    }
    // Write the text with each place as the parameter that takes it.
    char text[KRS_FRAME_LINE];
    embed_word at = 0u;
    for (const char *walk = form->text; *walk != '\0';)
    {
        unsigned int place = 0u;
        int length = 0;
        if (krs_place_read(walk, &place, &length))
        {
            unsigned int named = row->places;
            for (unsigned int each = 0u; each < row->places; each += 1u)
            {
                named = (row->place[each] == place) ? each : named;
            }
            if ((named == row->places) ||
                ((at +
                  EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = parameter[named], .cap = PLATFORM_TEXT_TO_TERMINATOR) +
                  3u) >= EMBED_SIZEOF(text)))
            {
                return 0;
            }
            VerbaLinea formed_line_1 = mmgr_line_over(text + at, EMBED_SIZEOF(text) - at);
            mmgr_line_put(&formed_line_1, "{");
            mmgr_line_put(&formed_line_1, parameter[named]);
            mmgr_line_put(&formed_line_1, "}");
            (void)mmgr_line_finish(&formed_line_1);
            at += (embed_word)(int)formed_line_1.at;
            walk += length;
            continue;
        }
        if ((at + 2u) >= EMBED_SIZEOF(text))
        {
            return 0;
        }
        text[at] = *walk;
        at += 1u;
        text[at] = '\0';
        walk += 1;
    }
    if (!krs_fixed_placed(text, EMBED_SIZEOF(text)))
    {
        return 0;
    }
    // The line is the form's name, its parameters, and the text as the ruleset reads a form's, with \n at its end.
    embed_word used = 0u;
    VerbaLinea formed_line_2 = mmgr_line_over(line, room);
    mmgr_line_put(&formed_line_2, "form ");
    mmgr_line_put(&formed_line_2, row->form);
    (void)mmgr_line_finish(&formed_line_2);
    int added = (int)formed_line_2.at;
    used += (added > 0) ? (embed_word)added : room;
    for (unsigned int each = 0u; (each < parameters) && (used < room); each += 1u)
    {
        VerbaLinea formed_line_3 = mmgr_line_over(line + used, room - used);
        mmgr_line_put(&formed_line_3, " ");
        mmgr_line_put(&formed_line_3, parameter[each]);
        (void)mmgr_line_finish(&formed_line_3);
        added = (int)formed_line_3.at;
        used += (added > 0) ? (embed_word)added : room;
    }
    if (used < room)
    {
        VerbaLinea formed_line_4 = mmgr_line_over(line + used, room - used);
        mmgr_line_put(&formed_line_4, " = ");
        mmgr_line_put(&formed_line_4, text);
        mmgr_line_put(&formed_line_4, "\\n\n");
        (void)mmgr_line_finish(&formed_line_4);
        added = (int)formed_line_4.at;
        used += (added > 0) ? (embed_word)added : room;
    }
    return (used < room) ? 1 : 0;
}

int krs_frame_named(const KrsFrameForm *form, const char *named_ruleset, char *line, embed_word room)
{
    return frame_row_named(frame_row_of(form), form, named_ruleset, line, room);
}

// Read every `form <name> ...` line the ruleset at `krs_path` gave into `given`, at max KRS_FRAME_GIVEN_MAX. Return
// the count, 0 if there is no path or no file.
static unsigned int frame_given_read(const char *krs_path, KrsFrameGiven *given)
{
    const unsigned char *file_bytes = EMBED_NULL;
    unsigned long long file_size = 0ULL;
    unsigned long long file_at = 0ULL;
    unsigned int count = 0u;
    if ((krs_path == EMBED_NULL) || !qry_member_file_blob(krs_path, &file_bytes, &file_size))
    {
        return 0u;
    }
    char line[KRS_FRAME_LINE];
    while (line_read(file_bytes, file_size, &file_at, line, EMBED_SIZEOF(line)) && (count < KRS_FRAME_GIVEN_MAX))
    {
        char type[KRS_NAME];
        char name[KRS_NAME];
        const char *at = line;
        if (!line_word(&at, type, EMBED_SIZEOF(type)) || !line_word(&at, name, EMBED_SIZEOF(name)) ||
            (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "form",
                         .ci = EMBED_FALSE)))
        {
            continue;
        }
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        {
            VerbaLinea buffer_line = mmgr_line_over(given[count].name, EMBED_SIZEOF(given[count].name));
            mmgr_line_put(&buffer_line, name);
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(given[count].line, EMBED_SIZEOF(given[count].line));
            mmgr_line_put(&buffer_line, line);
            (void)mmgr_line_finish(&buffer_line);
        }
        count += 1u;
    }
    return count;
}

// Return the line the ruleset gave the form `name` before this run, of the `count` lines in `given`. Return EMBED_NULL
// if it gave none.
static const char *frame_given_of(const KrsFrameGiven *given, unsigned int count, const char *name)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = given[at].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = name, .ci = EMBED_FALSE))
        {
            return given[at].line;
        }
    }
    return EMBED_NULL;
}

// Return 1 if `before`, a line with no newline, is `line` up to its newline.
static int frame_same_line(const char *before, const char *line)
{
    const embed_word length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "\n");
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = before, .cap = PLATFORM_TEXT_TO_TERMINATOR) == length) &&
           (frame_forms_text_order(before, line, (embed_word)(length)) == 0);
}

// Write `row` into `line` from the first of the `count` forms in `form` it fits. Return 1, or 0 if it names none.
static int frame_row_written(const KrsFrameRow *row, const KrsFrameForm *form, unsigned int count,
                             const char *named_ruleset, char *line, embed_word room)
{
    int named = 0;
    for (unsigned int each = 0u; (each < count) && !named; each += 1u)
    {
        named = frame_row_fits(row, &form[each]) && frame_row_named(row, &form[each], named_ruleset, line, room);
        // A form of the row's relation whose one place is a guard also writes a row of no places.
        KrsFrameForm bare;
        named = named || ((row->places == 0u) && frame_unguarded(&form[each], &bare) && frame_row_fits(row, &bare) &&
                          frame_row_named(row, &bare, named_ruleset, line, room));
    }
    return named;
}

// Return the first row of the table that writes the schema's form the row at `at` writes.
static unsigned int frame_form_first(unsigned int at)
{
    unsigned int first = 0u;
    while (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row[first].form, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = s_row[at].form, .ci = EMBED_FALSE))
    {
        first += 1u;
    }
    return first;
}

unsigned int krs_frame_written(char *out, embed_word cap, embed_word *at, const KrsFrameForm *form, unsigned int count,
                               const char *named_ruleset, const char *krs_path, const char *ksc_path)
{
    static KrsFrameGiven s_given[KRS_FRAME_GIVEN_MAX];
    const unsigned int givens = frame_given_read(krs_path, s_given);
    // The given lines a written line replaces with another text go into the .krf beside the .ksc.
    const char *removed[KRS_FRAME_ROWS];
    unsigned int removals = 0u;
    unsigned int written = 0u;
    for (unsigned int place = 0u; place < s_rows; place += 1u)
    {
        // A schema form that more than one row writes is one line at its first row. The rows are its relation's
        // own row and another relation's mirror row. The line comes from the first of its rows, in the table's
        // order, that a form names.
        if (frame_form_first(place) != place)
        {
            continue;
        }
        const KrsFrameRow *const row = &s_row[place];
        char line[KRS_FRAME_LINE];
        int named = 0;
        for (unsigned int other = place; (other < s_rows) && !named; other += 1u)
        {
            named = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row[other].form,
                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = row->form, .ci = EMBED_FALSE)) &&
                    frame_row_written(&s_row[other], form, count, named_ruleset, line, EMBED_SIZEOF(line));
        }
        const char *const before = frame_given_of(s_given, givens, row->form);
        if (named)
        {
            *at = verba_textus.put(&(VerbaTextusCfg){.out = out, .cap = cap, .at = *at, .text = line});
            written += 1u;
            if ((before != EMBED_NULL) && !frame_same_line(before, line))
            {
                removed[removals] = before;
                removals += 1u;
            }
            continue;
        }
        if (before != EMBED_NULL)
        {
            // Keep the line as the ruleset gave it. Each fixed register it names by its number gets its placeholder.
            char retained[KRS_FRAME_LINE];
            {
                VerbaLinea buffer_line = mmgr_line_over(retained, EMBED_SIZEOF(retained));
                mmgr_line_put(&buffer_line, before);
                (void)mmgr_line_finish(&buffer_line);
            }
            (void)krs_fixed_placed(retained, EMBED_SIZEOF(retained));
            *at = verba_textus.put(&(VerbaTextusCfg){.out = out, .cap = cap, .at = *at, .text = retained});
            *at = verba_littera.ch(&(VerbaLitteraCfg){.out = out, .cap = cap, .at = *at, .ch = '\n'});
            written += 1u;
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  orior_krs_write: no form answered for in this run writes ");
                mmgr_line_put(output_line, row->form);
                mmgr_line_put(output_line, "; the ruleset retains its form");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
    }
    if (removals != 0u)
    {
        char krf[1200];
        krf_path_beside(ksc_path, krf, EMBED_SIZEOF(krf));
        if (!krf_removed(krf, "krs", "replaced", removed, removals))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  orior_krs_write: ");
            mmgr_line_decimal(output_line, removals, 1u);
            mmgr_line_put(output_line, " frame lines a written one replaced could not be stored in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    return written;
}
