// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_rate.c: the Timeline FPS of Spine changed in the text of a skeleton. The statement `fps` takes the new
// value, and each key stays on its frame. A time in the text is in seconds, and so it changes with the fps. The times
// are those of the keys, of the start of an animation, and of the handles of a bezier.
//
// A key close to a whole frame goes to that frame, and a key between two frames keeps its place between them. Each
// other line of the text stays as it is
#include "dopesheet_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "statement.h"

// the seconds that a key can be off its frame, as a text can round a time to a thousandth
#define RATE_NEAR 0.0006
// the words before the first handle of a bezier: `curve` and `bezier`
#define RATE_HANDLES 2u

// the fps of the text and the new one, and the line that takes the text
typedef struct
{
    double from;
    double to;
    VerbaLinea *out;
} DopesheetRate;

// the thousandths of a second that a time of three places can be off a whole count of them
#define RATE_ROUGH 0.001

unsigned int reddo2d_dopesheet_placed(const Reddo2dDopesheetCfg *args)
{
    const double time = (args->seconds > 0.0) ? args->seconds : 0.0;
    const double frames = time * args->fps;
    // a time of an animation is a few minutes at most, and its frames and its thousandths are far inside a long long
    const long long whole = (long long)(frames + 0.5);
    const double off = frames - (double)whole;
    const double thousandths = time * 1000.0;
    const double rough = thousandths - (double)(long long)(thousandths + 0.5);
    const double near = RATE_NEAR * args->fps;
    const int snaps = (rough < RATE_ROUGH) && (rough > -RATE_ROUGH) && (off < near) && (off > -near);
    const long long parts = (long long)((frames * (double)REDDO2D_DOPESHEET_PARTS) + 0.5);
    // the frames of an animation are a few thousand at most, and their parts are far inside an unsigned int
    return (unsigned int)(snaps ? (whole * (long long)REDDO2D_DOPESHEET_PARTS) : parts);
}

// The time `time` in seconds at the new fps. With `snaps`, a time close to a whole frame goes to that frame
static double rate_time(const DopesheetRate *rate, double time, int snaps)
{
    const double frames = time * rate->from;
    // a frame of an animation is far inside a long long, and a time in the text is 0 at least where it snaps
    const double whole = (double)(long long)(frames + 0.5);
    const double off = frames - whole;
    const double near = RATE_NEAR * rate->from;
    return ((snaps && (off < near) && (off > -near)) ? whole : frames) / rate->to;
}

// The bytes from `from` to the word `word` put onto the text, and then the word at the new fps. The answer is the end
// of the word, or `from` where the word is no number
static const char *rate_word_put(const DopesheetRate *rate, const char *from, StatementWord word, int snaps)
{
    double time = 0.0;
    if (statement_number(word, &time) != REDDO2D_READ)
    {
        return from;
    }
    // the word lies after `from` in the same line
    (void)mmgr_line_put_n(rate->out, from, (embed_word)(word.text - from));
    dopesheet_number_put(rate->out, rate_time(rate, time, snaps));
    return word.text + word.length;
}

// The times of the line `line` at the new fps, put with the bytes before them. The answer is the end of the last one,
// or `from` where the line has none
static const char *rate_line_put(const DopesheetRate *rate, StatementLine line, const char *from)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    const char *const close =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = ')');
    if (close != EMBED_NULL)
    {
        // The words after the brackets of a key are its curve. The first and the third number of each four are times.
        // The brackets lie inside the line, far inside an unsigned int
        const unsigned int rest = (unsigned int)(close - line.text) + 1u;
        const int curved = (statement_words_split(close + 1, line.length - rest, words, &count) == REDDO2D_READ) &&
                           (count > RATE_HANDLES) && statement_word_is(words[0], "curve") &&
                           statement_word_is(words[1], "bezier");
        const char *at = from;
        // a word after the handles is no number, and it stays
        for (unsigned int word = RATE_HANDLES; curved && (word < count); word += 2u)
        {
            at = rate_word_put(rate, at, words[word], 0);
        }
        return at;
    }
    const int timed = statement_begins(line, "time");
    const int animates = statement_begins(line, "animation");
    if ((!timed && !animates) || (statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ))
    {
        return from;
    }
    unsigned int word = 1u;
    while (animates && (word < count) && !statement_word_is(words[word], "start"))
    {
        word += 1u;
    }
    word += animates ? 1u : 0u;
    return (word < count) ? rate_word_put(rate, from, words[word], 1) : from;
}

int reddo2d_dopesheet_rated(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (!(skeleton->fps > 0.0) || !(args->fps > 0.0))
    {
        return 0;
    }
    const DopesheetRate rate = {.from = skeleton->fps, .to = args->fps, .out = args->out};
    // the statement of the fps, and that of the name, which a new statement of the fps follows
    unsigned int own = 0u;
    unsigned int named = 0u;
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        lines += 1u;
        own = ((own == 0u) && statement_begins(line, "fps")) ? lines : own;
        named = ((named == 0u) && statement_begins(line, "skeleton")) ? lines : named;
        at = line.next;
    }
    unsigned int number = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        const char *from = args->text + at;
        number += 1u;
        if (number == own)
        {
            (void)mmgr_line_put_n(args->out, from, (embed_word)(line.text - from));
            mmgr_line_put(args->out, "fps ");
            dopesheet_number_put(args->out, args->fps);
            from = line.text + line.length;
        }
        else
        {
            from = rate_line_put(&rate, line, from);
        }
        // the rest of the line lies inside the text
        (void)mmgr_line_put_n(args->out, from, (embed_word)((args->text + line.next) - from));
        if ((own == 0u) && (number == named))
        {
            mmgr_line_put(args->out, "fps ");
            dopesheet_number_put(args->out, args->fps);
            mmgr_line_ch(args->out, '\n');
        }
        at = line.next;
    }
    args->lines_out[0] = 1u;
    args->lines_out[1] = lines + 1u;
    return ((own != 0u) || (named != 0u)) && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
