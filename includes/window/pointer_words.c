// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pointer_words.c: the read of the words of a command that drives a pointer (pointer_words.h)
#include "pointer_words.h"
#include "../text/text.h"
#include "input_event.h"

static int word_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = NAME_MAX_LEN});
}

// The whole number that `word` writes into `number_out`. 1, or 0 where the word is no number or an int cannot hold it
int pointer_words_number(const char *word, int *number_out)
{
    const unsigned long long size =
        (word != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN}) : 0ULL;
    unsigned long long end = 0ULL;
    const unsigned long long number = (size != 0ULL) ? EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = word,
                                                                  .at = 0ULL, .size = size, .end = &end)
                                                     : 0ULL;
    if ((size == 0ULL) || (end != size) || (number > 0x7fffffffULL))
    {
        return 0;
    }
    // the number is no more than an int holds
    *number_out = (int)number;
    return 1;
}

// the button that `word` names: the middle, the right, or the left for any other word and for none
static unsigned int pointer_button(const char *word)
{
    if (word == EMBED_NULL)
    {
        return BUTTON_LEFT;
    }
    return word_is(word, "middle") ? BUTTON_MIDDLE : (word_is(word, "right") ? BUTTON_RIGHT : BUTTON_LEFT);
}

// The places of the `count` `words`, two words each. 1, or 0 where a word is no number or the count is odd. It is also
// 0 where there are more places than the queue of the window holds
static int pointer_places(PointerDrive *pointer, const char *const *words, unsigned int count)
{
    pointer->places = count / 2u;
    if ((count == 0u) || ((count % 2u) != 0u) || (pointer->places > WINDOW_DRIVEN))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < pointer->places; at += 1u)
    {
        if (!pointer_words_number(words[2u * at], &pointer->x[at]) ||
            !pointer_words_number(words[(2u * at) + 1u], &pointer->y[at]))
        {
            return 0;
        }
    }
    return 1;
}

// The control of the `count` `words`: its type, its name of one word or more, and `--speed` with a number after it. 1,
// or 0 where the type or the name is not there or does not fit
static int pointer_control(PointerDrive *pointer, const char *const *words, unsigned int count)
{
    VerbaLinea line = {pointer->name, EMBED_SIZEOF(pointer->name), 0ULL};
    pointer->type = (count != 0u) ? words[0] : EMBED_NULL;
    pointer->speed = GLIDE_SPEED;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        if (word_is(words[at], "--speed"))
        {
            int speed = 0;
            if (!pointer_words_number((at + 1u < count) ? words[at + 1u] : EMBED_NULL, &speed))
            {
                return 0;
            }
            // pointer_words_number gives no number less than 0
            pointer->speed = (unsigned int)speed;
            break;
        }
        mmgr_line_put(&line, (at > 1u) ? " " : "");
        mmgr_line_put(&line, words[at]);
    }
    // the grip has no name
    return (pointer->type != EMBED_NULL) && ((mmgr_line_finish(&line) != 0ULL) || word_is(pointer->type, "grip"));
}

// The wheel, up or down, and its notches, one where no word gives them. 1, or 0 where the words say no such turn
static int pointer_wheel(PointerDrive *pointer, const char *const *words, unsigned int count)
{
    const int up = (count != 0u) && word_is(words[0], "up");
    int notches = 1;
    if ((!up && ((count == 0u) || !word_is(words[0], "down"))) ||
        ((count > 1u) && !pointer_words_number(words[1], &notches)))
    {
        return 0;
    }
    pointer->rows = up ? -notches : notches;
    return 1;
}

// The words of the `pointer` command read. `--as` and a name first give the hand. The rest is a verb with its words, or
// a place
int pointer_words_read(const PointerWordsCfg *args)
{
    static const struct
    {
        const char *word;
        unsigned int verb;
    } s_verbs[7] = {{"click", POINTER_DRIVE_CLICK}, {"drag", POINTER_DRIVE_DRAG},       {"off", POINTER_DRIVE_OFF},
                    {"press", POINTER_DRIVE_PRESS}, {"release", POINTER_DRIVE_RELEASE}, {"to", POINTER_DRIVE_TO},
                    {"wheel", POINTER_DRIVE_WHEEL}};
    PointerDrive *const pointer = args->drive;
    const int handed = (args->count > 2u) && word_is(args->words[0], "--as");
    const char *const *words = args->words + (handed ? 2u : 0u);
    unsigned int count = args->count - (handed ? 2u : 0u);
    *pointer = (PointerDrive){.verb = POINTER_DRIVE_MOVE, .hand = handed ? args->words[1] : EMBED_NULL};
    if (count == 0u)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        if (word_is(words[0], s_verbs[at].word))
        {
            pointer->verb = s_verbs[at].verb;
            words += 1;
            count -= 1u;
            break;
        }
    }
    int fits = 1;
    if ((pointer->verb == POINTER_DRIVE_MOVE) || (pointer->verb == POINTER_DRIVE_DRAG))
    {
        // a move has one place
        fits =
            pointer_places(pointer, words, count) && ((pointer->verb == POINTER_DRIVE_DRAG) || (pointer->places == 1u));
    }
    else if (pointer->verb == POINTER_DRIVE_TO)
    {
        fits = pointer_control(pointer, words, count);
    }
    else if (pointer->verb == POINTER_DRIVE_WHEEL)
    {
        fits = pointer_wheel(pointer, words, count);
    }
    else
    {
        pointer->button = pointer_button((count != 0u) ? words[0] : EMBED_NULL);
    }
    return fits;
}
