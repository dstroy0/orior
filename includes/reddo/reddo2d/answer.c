// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// answer.c: the reasons of the answers, a static table in the order of their codes
#include "answer.h"

// the reason of each answer, at the place of its code
static const char *const s_reasons[] = {
    "the file reads whole",
    "the pool has no cell",
    "the file passes 64 MiB",
    "the file holds a 0 byte",
    "a statement comes before `skeleton`, a key before `time`, or a shape before its attachment",
    "a statement, a key, a word or a timeline has no meaning here",
    "a statement or a key has too many or too few words",
    "a word is not a number, a truth or a color",
    "a number is past its range, or a time comes before the time before it",
    "a line, a name or a chain passes its bound",
    "a name, or an attachment of a `slot` in a skin, comes twice",
    "a chain or a name names nothing, or a bone comes before its parent",
    "a block stays open, or `end` comes at the top",
    "a result passes its budget",
    "the records of a table pass its bound",
    "markup does not close, or an end tag names another element",
    "a file does not write",
    "a file does not read",
    ("a sound is not a WAV file of PCM in 8 or 16 bits, an MP3 file or an OGG file of Vorbis, in 1 or 2 channels, from "
     "8000 to 192000 frames a second"),
    "the caller stopped the bake",
};

_Static_assert((EMBED_SIZEOF(s_reasons) / EMBED_SIZEOF(s_reasons[0])) == (REDDO2D_STOPPED + 1u),
               "each answer of reddo2d.h must have its reason");

// The reason of each answer of the read of a game, as the answers table of game_format.md gives it. EMBED_NULL is an
// answer that the table does not hold, which takes its reason from the first table
static const char *const s_game_reasons[] = {
    "the file reads whole",
    "the pool has no cell",
    "the file passes 64 MiB",
    "the file holds a 0 byte",
    "a statement comes before `game`",
    "a statement, a key, an event, a verb or a word has no meaning here",
    "a statement, a key or a chain has too many or too few words",
    "a word is not a number or a truth",
    "a number is past its range",
    "a line, a name or a chain passes its bound",
    "a name comes twice",
    "a chain or a name names nothing, or an object comes before its parent",
    EMBED_NULL,
    EMBED_NULL,
    "the records of a table pass its bound",
    EMBED_NULL,
    EMBED_NULL,
    "a file does not read",
    EMBED_NULL,
    EMBED_NULL,
};

_Static_assert((EMBED_SIZEOF(s_game_reasons) / EMBED_SIZEOF(s_game_reasons[0])) == (REDDO2D_STOPPED + 1u),
               "each answer of reddo2d.h must have its place in the reasons of a game");

const char *reddo2d_answer_reason(const Reddo2dAnswerCfg *args)
{
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_reasons) / EMBED_SIZEOF(s_reasons[0]));
    const unsigned int answer = (args->answer < count) ? args->answer : REDDO2D_UNKNOWN;
    const char *const game = (args->game != 0u) ? s_game_reasons[answer] : EMBED_NULL;
    return (game != EMBED_NULL) ? game : s_reasons[answer];
}
