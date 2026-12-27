// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_sass_probe_class.c: the classification of the system, written as <part>.ksc. Every other piece here learns
// what the system holds. This one records how the probe learned it: which channel each question went out on, and
// whether an answer, nothing, or a refusal came back. The pipes that the system writes on belong to the part, and the
// probe writes them into <part>.kdm
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "interface_sass_probe.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../../../includes/file_defs/kdm/kdm.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_scribo.h"

#include "../../../../../../includes/text/parsers/line_read.h"
#include "../../../../../../includes/text/parsers/who.h"

// the order of the texts `left` and `right`, each read to its terminator or to `cap`: below 0 where `left`
// comes first, 0 where they are the same, above 0 where `right` does
static inline int interface_sass_probe_class_text_order(const char *left, const char *right, embed_word cap)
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

// the max questions stored whole. The decode channel puts one for every bit of every form, far past this. The program
// counts those, and does not store them
#define SASS_CLASSED 512u

static const char *const s_channel_text[SASS_CHANNEL_COUNT] = {
#define SASS_CHANNEL_TEXT(name_, text_, why_) text_,
    SASS_CHANNELS(SASS_CHANNEL_TEXT)
#undef SASS_CHANNEL_TEXT
};

static const char *const s_channel_why[SASS_CHANNEL_COUNT] = {
#define SASS_CHANNEL_WHY(name_, text_, why_) why_,
    SASS_CHANNELS(SASS_CHANNEL_WHY)
#undef SASS_CHANNEL_WHY
};

static const char *const s_class_text[SASS_CLASS_COUNT] = {
#define SASS_CLASS_TEXT(name_, text_, why_) text_,
    SASS_CLASSES(SASS_CLASS_TEXT)
#undef SASS_CLASS_TEXT
};

static const char *const s_class_why[SASS_CLASS_COUNT] = {
#define SASS_CLASS_WHY(name_, text_, why_) why_,
    SASS_CLASSES(SASS_CLASS_WHY)
#undef SASS_CLASS_WHY
};

static SassClassed s_classed[SASS_CLASSED];
static unsigned int s_classed_count;
static unsigned int s_tally[SASS_CHANNEL_COUNT][SASS_CLASS_COUNT];

// the writings the system answers alike, two operations a side
#define SASS_EQUALS 256u
typedef struct
{
    char one[SASS_TEXT];
    char other[SASS_TEXT];
} SassEqual;
static SassEqual s_equal[SASS_EQUALS];
static unsigned int s_equal_count;

// the operations the system writes on the FMA pipe in place of the integer pipe, and the lane each moves in
#define SASS_PIPES 32u
typedef struct
{
    char operation[SASS_TEXT];
    char writing[SASS_TEXT];
    unsigned int least;
    unsigned int over;
} SassPipe;
static SassPipe s_pipe[SASS_PIPES];
static unsigned int s_pipe_count;

// The forms that the file holds, as a ruleset reads them, each line with its newline. They are what the system folds
// into one instruction, which the ruleset beside the file reads after its own lines. A rewrite writes them back as
// they were, because nothing here finds them
#define SASS_FORMS_MAX_LEN 16384u
static char s_forms[SASS_FORMS_MAX_LEN];
static embed_word s_forms_length;

// The field and container rows that the file holds, each line with its newline. They are the fields of an instruction
// that a question on the run channel turns, and the container that the system accepted. The program puts every such
// question in that container (cubin_write.h). A rewrite writes them back as they were, because nothing here finds
// them
static char s_containers[SASS_FORMS_MAX_LEN];
static embed_word s_containers_length;

static void sass_text_copy(char *into, const char *from)
{
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = from, .cap = SASS_TEXT, .dst = into);
}

int sass_equal_known(const char *one, const char *other)
{
    for (unsigned int number = 0u; number < s_equal_count; number += 1u)
    {
        const int straight = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_equal[number].one,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = one, .ci = EMBED_FALSE)) &&
                             (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_equal[number].other,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other, .ci = EMBED_FALSE));
        const int crossed = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_equal[number].one,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other, .ci = EMBED_FALSE)) &&
                            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_equal[number].other,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = one, .ci = EMBED_FALSE));
        if (straight || crossed)
        {
            return 1;
        }
    }
    return 0;
}

void sass_equal_take(const char *one, const char *other)
{
    if ((s_equal_count >= SASS_EQUALS) || sass_equal_known(one, other))
    {
        return;
    }
    sass_text_copy(s_equal[s_equal_count].one, one);
    sass_text_copy(s_equal[s_equal_count].other, other);
    s_equal_count += 1u;
}

int sass_pipe_found(const char *operation, char *writing, unsigned int *least, unsigned int *over)
{
    for (unsigned int number = 0u; number < s_pipe_count; number += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_pipe[number].operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = operation, .ci = EMBED_FALSE))
        {
            sass_text_copy(writing, s_pipe[number].writing);
            *least = s_pipe[number].least;
            *over = s_pipe[number].over;
            return 1;
        }
    }
    return 0;
}

void sass_pipe_take(const char *operation, const char *writing, unsigned int least, unsigned int over)
{
    unsigned int number = 0u;
    while ((number < s_pipe_count) &&
           (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_pipe[number].operation, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = operation, .ci = EMBED_FALSE)))
    {
        number += 1u;
    }
    if (number >= SASS_PIPES)
    {
        return;
    }
    sass_text_copy(s_pipe[number].operation, operation);
    sass_text_copy(s_pipe[number].writing, writing);
    s_pipe[number].least = least;
    s_pipe[number].over = over;
    s_pipe_count += (number == s_pipe_count) ? 1u : 0u;
}

void sass_class_count(unsigned int channel, unsigned int answered)
{
    if ((channel < SASS_CHANNEL_COUNT) && (answered < SASS_CLASS_COUNT))
    {
        s_tally[channel][answered] += 1u;
    }
}

void sass_class_take(unsigned int channel, unsigned int answered, const char *question, unsigned int word)
{
    sass_class_count(channel, answered);
    if ((s_classed_count >= SASS_CLASSED) || (channel >= SASS_CHANNEL_COUNT) || (answered >= SASS_CLASS_COUNT))
    {
        return;
    }
    SassClassed *const one = &s_classed[s_classed_count];
    one->channel = (unsigned char)channel;
    one->answered = (unsigned char)answered;
    one->word = word;
    // the program stores a question of more than one instruction on one line, with its instructions joined by a
    // semicolon
    unsigned int at = 0u;
    for (const char *walk = question; (*walk != '\0') && (at < (SASS_TEXT - 1u)); walk += 1)
    {
        one->question[at] = (*walk == '\n') ? ';' : *walk;
        at += 1u;
    }
    one->question[at] = '\0';
    s_classed_count += 1u;
}

void sass_class_drop(unsigned int channel, unsigned int answered, const char *opening)
{
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = opening, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    unsigned int retained = 0u;
    for (unsigned int number = 0u; number < s_classed_count; number += 1u)
    {
        const SassClassed *const one = &s_classed[number];
        const int dropped = (one->channel == channel) && (one->answered == answered) &&
                            (interface_sass_probe_class_text_order(one->question, opening, (embed_word)(length)) == 0);
        if (dropped != 0)
        {
            s_tally[channel][answered] -= (s_tally[channel][answered] != 0u) ? 1u : 0u;
            continue;
        }
        s_classed[retained] = *one;
        retained += 1u;
    }
    s_classed_count = retained;
}

// the channel or class named `text`, or the count where none names it
static unsigned int sass_channel_of(const char *text)
{
    for (unsigned int channel = 0u; channel < SASS_CHANNEL_COUNT; channel += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_channel_text[channel], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = text, .ci = EMBED_FALSE))
        {
            return channel;
        }
    }
    return SASS_CHANNEL_COUNT;
}

static unsigned int sass_class_of(const char *text)
{
    for (unsigned int answered = 0u; answered < SASS_CLASS_COUNT; answered += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_class_text[answered], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = text, .ci = EMBED_FALSE))
        {
            return answered;
        }
    }
    return SASS_CLASS_COUNT;
}

int sass_class_read(const char *machines, const char *part)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, machines);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, ".ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the .ksc as the run stores it (ksc.h)
    static KscFile s_file;
    if (!ksc_read(&s_file, path) || (s_file.lines == 0u))
    {
        ksc_free(&s_file);
        return 0;
    }
    // the file is the classification. What the program had before it reads the file is its own. The call keeps the
    // equal writings that a pass already took beside those that the file holds
    s_classed_count = 0u;
    s_forms_length = 0u;
    s_containers_length = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tally, .bytes = EMBED_SIZEOF(s_tally), .val = 0);
    char line[SASS_TEXT * 8u];
    // the forms are the text of the block of the file in the language of the ruleset (klang.h). They are the lines
    // between its opener and its closer, which the ruleset beside the file reads after its own
    unsigned int block = s_file.lines;
    unsigned int block_past = s_file.lines;
    if (!kfile_lines_block_lines(&s_file, "krs", 0u, &block, &block_past))
    {
        block = s_file.lines;
        block_past = s_file.lines;
    }
    // a line longer than the walk's room reads as empty
    KfileLinesWalk walk = {0};
    for (unsigned int at = block; at < block_past; at += 1u)
    {
        const char *const text = kfile_lines_line(&s_file, &walk, at);
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put(&buffer_line, (text != EMBED_NULL) ? text : "");
            mmgr_line_put(&buffer_line, "\n");
            (void)mmgr_line_finish(&buffer_line);
        }
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((s_forms_length + length) < EMBED_SIZEOF(s_forms))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_forms[s_forms_length], .src = line, .bytes = length);
            s_forms_length += length;
        }
    }
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        // each line with its end, as the classification keeps the lines that it carries whole. A who line belongs to
        // the file and not to the classification. The call read the block, its opener and its closer above
        const char *const text = kfile_lines_line(&s_file, &walk, at);
        {
            VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
            mmgr_line_put(&buffer_line, (text != EMBED_NULL) ? text : "");
            mmgr_line_put(&buffer_line, "\n");
            (void)mmgr_line_finish(&buffer_line);
        }
        const int blocked = (block != s_file.lines) && ((at + 1u) >= block) && (at <= block_past);
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "who ", .ci = EMBED_FALSE)) ||
            blocked)
        {
            continue;
        }
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if ((EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "container ", .ci = EMBED_FALSE)) ||
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "field ", .ci = EMBED_FALSE)))
        {
            if ((s_containers_length + length) < EMBED_SIZEOF(s_containers))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_containers[s_containers_length], .src = line,
                           .bytes = length);
                s_containers_length += length;
            }
            continue;
        }
        char channel_text[16];
        char class_text[16];
        char question[SASS_TEXT];
        char one[SASS_TEXT];
        char other[SASS_TEXT];
        unsigned int word = 0u;
        unsigned int tally = 0u;
        const char *read = line;
        if (line_characters(&read, "equal ") && line_word(&read, one, EMBED_SIZEOF(one)) &&
            line_word(&read, other, EMBED_SIZEOF(other)))
        {
            sass_equal_take(one, other);
            continue;
        }
        read = line;
        if (line_characters(&read, "count ") && line_word(&read, channel_text, EMBED_SIZEOF(channel_text)) &&
            line_word(&read, class_text, EMBED_SIZEOF(class_text)) && line_unsigned(&read, &tally))
        {
            const unsigned int channel = sass_channel_of(channel_text);
            const unsigned int answered = sass_class_of(class_text);
            // the call counts a fold as it reads its line back, one for each line
            if ((channel < SASS_CHANNEL_COUNT) && (answered < SASS_CLASS_COUNT) && (answered != SASS_CLASS_FOLDS))
            {
                s_tally[channel][answered] = tally;
            }
            continue;
        }
        unsigned long long word_read = 0ULL;
        read = line;
        const int answered_line = line_word(&read, channel_text, EMBED_SIZEOF(channel_text)) &&
                                  line_word(&read, class_text, EMBED_SIZEOF(class_text)) &&
                                  line_number(&read, 1, &word_read) && (word_read <= 0xffffffffULL);
        while (answered_line && ((*read == ' ') || (*read == '\t')))
        {
            read += 1;
        }
        // the test above bounds the word read inside 32 bits
        word = (unsigned int)word_read;
        if (answered_line && line_until(&read, '\n', question, EMBED_SIZEOF(question)))
        {
            const unsigned int channel = sass_channel_of(channel_text);
            const unsigned int answered = sass_class_of(class_text);
            if ((channel < SASS_CHANNEL_COUNT) && (answered == SASS_CLASS_FOLDS))
            {
                s_tally[channel][answered] += 1u;
            }
            if ((channel < SASS_CHANNEL_COUNT) && (answered < SASS_CLASS_COUNT) && (s_classed_count < SASS_CLASSED))
            {
                SassClassed *const classed = &s_classed[s_classed_count];
                classed->channel = (unsigned char)channel;
                classed->answered = (unsigned char)answered;
                classed->word = word;
                sass_text_copy(classed->question, question);
                s_classed_count += 1u;
            }
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return 1;
}

// the lines in memory that the call builds the text of a file from, each ended by a newline, `s_lines_at` bytes of
// them so far. Then the room, after a write did not fit
static char s_lines_bytes[QRY_WRITER_RING_BYTES / 2ULL];
static embed_word s_lines_at;

// `length` bytes of `text` written after the lines written
static void lines_counted(const char *text, embed_word length)
{
    s_lines_at = verba_textus.put_n(&(VerbaTextusCfg){
        .out = s_lines_bytes, .cap = EMBED_SIZEOF(s_lines_bytes), .at = s_lines_at, .text = text, .text_len = length});
}

// `text` written after the lines written
static void lines_text(const char *text)
{
    s_lines_at = verba_textus.put(
        &(VerbaTextusCfg){.out = s_lines_bytes, .cap = EMBED_SIZEOF(s_lines_bytes), .at = s_lines_at, .text = text});
}

// `text` written after the lines written, and spaces after it to `columns`
static void lines_columns(const char *text, embed_word columns)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = columns});
    lines_counted(text, length);
    for (embed_word pad = length; pad < columns; pad += 1u)
    {
        s_lines_at = verba_littera.ch(
            &(VerbaLitteraCfg){.out = s_lines_bytes, .cap = EMBED_SIZEOF(s_lines_bytes), .at = s_lines_at, .ch = ' '});
    }
}

// `value` written in base ten after the lines written
static void lines_number(unsigned long long value)
{
    s_lines_at = verba_numerus.u64(
        &(VerbaNumerusCfg){.out = s_lines_bytes, .cap = EMBED_SIZEOF(s_lines_bytes), .at = s_lines_at, .val = value});
}

// `value` written in lower case base sixteen after the lines written, `digits` digits at the fewest
static void lines_hex(unsigned long long value, unsigned int digits)
{
    s_lines_at = verba_numerus.hex(&(VerbaNumerusCfg){.out = s_lines_bytes,
                                                      .cap = EMBED_SIZEOF(s_lines_bytes),
                                                      .at = s_lines_at,
                                                      .val = value,
                                                      .min = (embed_u8)digits});
}

// the written lines, put by `who` into `file` after every line that it holds (kfile_lines.h). The return is 1, or 0
// where they did not fit or there was no memory for them
static int sass_class_lines_put(KscFile *file, Who who)
{
    const char **lines = EMBED_NULL;
    unsigned int count = 0u;
    const int put_ok = verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_lines_bytes), .at = s_lines_at}) &&
                       kfile_lines_cut(s_lines_bytes, s_lines_at, &lines, &count) &&
                       ((count == 0u) || (kfile_lines_put_by(file, file->lines, lines, count, who) != 0u));
    platform_cell_released(lines, platform_place_g_program_owner);
    return put_ok;
}

int sass_class_write_by(const char *machines, const char *part, Who who)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, machines);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, ".ksc");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the classification, built in memory: its first line, and then every line after it under a who line of `who`. The
    // call passes it whole to the writer of the run (ksc.h)
    s_lines_at = 0u;
    lines_text("# How the program queried this system, and what came back. A probe is not a thing of its own: it\n");
    lines_text("# is a question put on one of the channels below, and the answer read back. The SASS probe of the\n");
    lines_text("# interface wrote it. The system reported every line here, and nothing here is an assumption.\n\n");
    lines_text("# the channels this system answers on\n");
    for (unsigned int channel = 0u; channel < SASS_CHANNEL_COUNT; channel += 1u)
    {
        lines_text("channel ");
        lines_columns(s_channel_text[channel], 8u);
        lines_text(" ");
        lines_text(s_channel_why[channel]);
        lines_text("\n");
    }
    lines_text("\n# what an answer can be\n");
    for (unsigned int answered = 0u; answered < SASS_CLASS_COUNT; answered += 1u)
    {
        lines_text("class ");
        lines_columns(s_class_text[answered], 8u);
        lines_text(" ");
        lines_text(s_class_why[answered]);
        lines_text("\n");
    }
    lines_text("\n# every question put, counted by the channel it went out on and what came back\n");
    for (unsigned int channel = 0u; channel < SASS_CHANNEL_COUNT; channel += 1u)
    {
        for (unsigned int answered = 0u; answered < SASS_CLASS_COUNT; answered += 1u)
        {
            lines_text("count ");
            lines_columns(s_channel_text[channel], 8u);
            lines_text(" ");
            lines_columns(s_class_text[answered], 8u);
            lines_text(" ");
            lines_number(s_tally[channel][answered]);
            lines_text("\n");
        }
    }
    lines_text("\n# every question that the program put to the system in its own code, one to a line. Each line has\n");
    lines_text("# the channel, what came back, the word that it answered, and the question. These are the ones that\n");
    lines_text("# the system answered for itself, with no compiler and no disassembler between.\n");
    for (unsigned int number = 0u; number < s_classed_count; number += 1u)
    {
        const SassClassed *const one = &s_classed[number];
        lines_text(s_channel_text[one->channel]);
        lines_text(" ");
        lines_text(s_class_text[one->answered]);
        lines_text(" ");
        lines_hex(one->word, 8u);
        lines_text(" ");
        lines_text(one->question);
        lines_text("\n");
    }
    lines_text("\n# writings that the system answers alike: an operation written where the ruleset has the other.\n");
    lines_text("# Each gives the same machine code. A reading in one is the form of the ruleset in the other.\n");
    for (unsigned int number = 0u; number < s_equal_count; number += 1u)
    {
        lines_text("equal ");
        lines_text(s_equal[number].one);
        lines_text(" ");
        lines_text(s_equal[number].other);
        lines_text("\n");
    }
    if (s_forms_length != 0u)
    {
        lines_text(
            "\n# forms that the system folds into one instruction of its own, as the ruleset beside this file\n");
        lines_text("# reads them after its own lines and those of its part.\n");
        lines_text("__krs__(\n");
        lines_counted((const char *)s_forms, s_forms_length);
        lines_text(")__krs__\n");
    }
    if (s_containers_length != 0u)
    {
        lines_text("\n# the fields of an instruction that a question on the run channel turns, each its first bit\n");
        lines_text("# and its bits. A barrier field with all bits set sets none. Then the container that the\n");
        lines_text("# system accepted, which every such question goes in: the kernel where it enters, then its\n");
        lines_text("# bytes in hex, sixty-four to a row. The code, registers and exits of a question replace\n");
        lines_text("# those of the container.\n");
        lines_counted((const char *)s_containers, s_containers_length);
    }
    static KscFile s_file;
    char first[SASS_TEXT];
    {
        VerbaLinea buffer_line = mmgr_line_over(first, EMBED_SIZEOF(first));
        mmgr_line_put(&buffer_line, "ksc ");
        mmgr_line_put(&buffer_line, part);
        (void)mmgr_line_finish(&buffer_line);
    }
    const int written =
        ksc_line_add(&s_file, first) && sass_class_lines_put(&s_file, who) && ksc_write_by(&s_file, path, who);
    ksc_free(&s_file);
    if (!written)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "interface sass class: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass class: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " written, ");
        mmgr_line_decimal(output_line, s_classed_count, 1u);
        mmgr_line_put(output_line, " questions stored whole");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}

// the comment over the pipes in a .kdm, a line an entry
static const char *const s_pipe_comment[] = {
    "# the operations that the system writes on the FMA pipe in place of the integer pipe. Each is the",
    "# operation, its writing there, and the lane that it moves in. The integer pipe of that lane",
    "# holds the first number of operations or more, and the second more than its FMA pipe."};

int sass_pipe_read(const char *machines, const char *part)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, machines);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, ".kdm");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the .kdm as the run stores it (kdm.h)
    static KdmFile s_file;
    if (!kdm_read(&s_file, path) || (s_file.lines == 0u))
    {
        kdm_free(&s_file);
        return 0;
    }
    KfileLinesWalk walk = {0};
    for (unsigned int at = kdm_tail_at(&s_file); at < s_file.lines; at += 1u)
    {
        char one[SASS_TEXT];
        char other[SASS_TEXT];
        unsigned int least = 0u;
        unsigned int over = 0u;
        const char *read = kfile_lines_line(&s_file, &walk, at);
        if ((read != EMBED_NULL) && line_characters(&read, "pipe ") && line_word(&read, one, EMBED_SIZEOF(one)) &&
            line_word(&read, other, EMBED_SIZEOF(other)) && line_unsigned(&read, &least) && line_unsigned(&read, &over))
        {
            sass_pipe_take(one, other, least, over);
        }
    }
    kfile_lines_walk_end(&walk);
    kdm_free(&s_file);
    return 1;
}

int sass_pipe_write_by(const char *machines, const char *part, Who who)
{
    char path[1024];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, machines);
        mmgr_line_put(&buffer_line, "/");
        mmgr_line_put(&buffer_line, part);
        mmgr_line_put(&buffer_line, ".kdm");
        (void)mmgr_line_finish(&buffer_line);
    }
    // the .kdm as the run stores it, its pipes put in place of those it contained, at the end of its tail (kdm.h)
    static KdmFile s_file;
    s_lines_at = 0u;
    for (unsigned int number = 0u; number < s_pipe_count; number += 1u)
    {
        lines_text("pipe ");
        lines_text(s_pipe[number].operation);
        lines_text(" ");
        lines_text(s_pipe[number].writing);
        lines_text(" ");
        lines_number(s_pipe[number].least);
        lines_text(" ");
        lines_number(s_pipe[number].over);
        lines_text("\n");
    }
    const char **pipes = EMBED_NULL;
    unsigned int count = 0u;
    const unsigned int comments = (unsigned int)(EMBED_SIZEOF(s_pipe_comment) / EMBED_SIZEOF(s_pipe_comment[0]));
    const int written = verba_finis.ok(&(VerbaFinisCfg){.cap = EMBED_SIZEOF(s_lines_bytes), .at = s_lines_at}) &&
                        kfile_lines_cut(s_lines_bytes, s_lines_at, &pipes, &count) && (count == s_pipe_count) &&
                        kdm_read(&s_file, path) && (s_file.lines != 0u) &&
                        kdm_pipes_replaced_by(&s_file, s_pipe_comment, comments, pipes, count, who) &&
                        kdm_write_by(&s_file, path, who);
    platform_cell_released(pipes, platform_place_g_program_owner);
    kdm_free(&s_file);
    if (!written)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "interface sass class: ");
            mmgr_line_put(output_line, path);
            mmgr_line_put(output_line, " could not be written");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "interface sass class: ");
        mmgr_line_put(output_line, path);
        mmgr_line_put(output_line, " written, ");
        mmgr_line_decimal(output_line, s_pipe_count, 1u);
        mmgr_line_put(output_line, " pipes");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 1;
}
