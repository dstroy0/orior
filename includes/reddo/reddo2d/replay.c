// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// replay.c: the record of a play and its play again. A digest goes as four runs of 16 hex digits, each 8 bytes with
// the high byte first. The read takes the lines of its file in two passes: the first counts them, and the second reads
// each into its record
#include "replay.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the bytes of a run of the digest, and its hex digits
#define REPLAY_RUN_BYTES 8u
#define REPLAY_RUN_DIGITS 16u

// the words of the types of the input of a pad, in the order of their types from INPUT_PAD_BUTTON on
static const char *const s_pad_types[4] = {"button", "axis", "joined", "left"};

// the words of a key that goes down and of a key that comes up
static const char s_pressed[] = "pressed";
static const char s_released[] = "released";

void reddo2d_replay_begun(const Reddo2dReplayCfg *args)
{
    Reddo2dReplay *const replay = args->replay;
    platform_text_begun(&replay->text, REDDO2D_REPLAY_BYTES, platform_owner_place(args->owner), PLATFORM_TIER_MOVABLE);
    mmgr_line_put(&replay->text.line, "replay ");
    mmgr_line_put(&replay->text.line, args->game_read->name);
    mmgr_line_ch(&replay->text.line, '\n');
}

void reddo2d_replay_input_put(const Reddo2dReplayCfg *args)
{
    const Input *const input = args->input;
    VerbaLinea *const line = &args->replay->text.line;
    const int key =
        ((input->type == INPUT_KEY_PRESSED) && (input->repeat == 0u)) || (input->type == INPUT_KEY_RELEASED);
    const int pad = (input->type >= INPUT_PAD_BUTTON) && (input->type <= INPUT_PAD_LEFT);
    const int blur = input->type == INPUT_BLUR;
    if (!key && !pad && !blur)
    {
        return;
    }
    mmgr_line_decimal(line, args->step, 1u);
    if (blur)
    {
        mmgr_line_put(line, " blur");
    }
    else if (key)
    {
        mmgr_line_put(line, " key ");
        mmgr_line_put(line, input->name);
        mmgr_line_ch(line, ' ');
        mmgr_line_put(line, (input->type == INPUT_KEY_PRESSED) ? s_pressed : s_released);
    }
    else
    {
        mmgr_line_put(line, " pad ");
        mmgr_line_decimal(line, input->pad, 1u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put(line, s_pad_types[input->type - INPUT_PAD_BUTTON]);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, input->control, 1u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_signed(line, input->value);
    }
    mmgr_line_ch(line, '\n');
}

void reddo2d_replay_digest_put(const Reddo2dReplayCfg *args)
{
    VerbaLinea *const line = &args->replay->text.line;
    mmgr_line_decimal(line, args->step, 1u);
    mmgr_line_put(line, " digest ");
    for (unsigned int run = 0u; run < (REDDO2D_DIGEST_BYTES / REPLAY_RUN_BYTES); run += 1u)
    {
        embed_u64 value = 0u;
        for (unsigned int at = 0u; at < REPLAY_RUN_BYTES; at += 1u)
        {
            value = (value << 8u) | args->digest[(run * REPLAY_RUN_BYTES) + at];
        }
        mmgr_line_hex(line, value, REPLAY_RUN_DIGITS);
    }
    mmgr_line_ch(line, '\n');
}

unsigned int reddo2d_replay_written(const Reddo2dReplayCfg *args)
{
    PlatformText *const text = &args->replay->text;
    const unsigned long long size = platform_text_size(text);
    const char *const bytes = platform_text_bytes(text);
    const unsigned int answer =
        (bytes == EMBED_NULL) ? REDDO2D_NO_CELL
                              : (platform_file_written(args->path, bytes, size) ? REDDO2D_READ : REDDO2D_UNWRITTEN);
    platform_text_ended(text);
    return answer;
}

// The 16 hex digits of `word` from `from` read into the 8 bytes at `out`, the high byte first. The answer is
// REDDO2D_READ, or REDDO2D_NUMBER for a digit that is not hex
static unsigned int replay_run_read(StatementWord word, unsigned int from, unsigned char *out)
{
    char digits[REPLAY_RUN_DIGITS + 1u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = word.text + from, .bytes = REPLAY_RUN_DIGITS);
    digits[REPLAY_RUN_DIGITS] = '\0';
    const char *end = EMBED_NULL;
    const embed_u64 value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = digits, .end = &end, .base = 16u);
    for (unsigned int at = 0u; at < REPLAY_RUN_BYTES; at += 1u)
    {
        out[at] = (unsigned char)(value >> (8u * (REPLAY_RUN_BYTES - 1u - at)));
    }
    return (end == (digits + REPLAY_RUN_DIGITS)) ? REDDO2D_READ : REDDO2D_NUMBER;
}

// The words of an input after its step read into `made`. The answer is REDDO2D_READ, or a refusal of the read
static unsigned int replay_input_read(const StatementWord *words, unsigned int count, Reddo2dReplayLine *made)
{
    made->kind = REDDO2D_REPLAY_INPUT;
    if (statement_word_is(words[1], "blur"))
    {
        made->type = INPUT_BLUR;
        return (count == 2u) ? REDDO2D_READ : REDDO2D_UNKNOWN;
    }
    if (statement_word_is(words[1], "key"))
    {
        // a key reads its name and its state only from a line of its four words
        if (count != 4u)
        {
            return REDDO2D_UNKNOWN;
        }
        const int pressed = statement_word_is(words[3], s_pressed);
        made->type = pressed ? INPUT_KEY_PRESSED : INPUT_KEY_RELEASED;
        const unsigned int answer = statement_name_set(made->name, words[2]);
        return ((answer == REDDO2D_READ) && !pressed && !statement_word_is(words[3], s_released)) ? REDDO2D_UNKNOWN
                                                                                                  : answer;
    }
    unsigned int type = 4u;
    for (unsigned int at = 0u; (count == 6u) && (at < 4u); at += 1u)
    {
        type = statement_word_is(words[3], s_pad_types[at]) ? at : type;
    }
    double numbers[3] = {0.0, 0.0, 0.0};
    if (!statement_word_is(words[1], "pad") || (type == 4u))
    {
        return REDDO2D_UNKNOWN;
    }
    if ((statement_number(words[2], &numbers[0]) != REDDO2D_READ) ||
        (statement_number(words[4], &numbers[1]) != REDDO2D_READ) ||
        (statement_number(words[5], &numbers[2]) != REDDO2D_READ))
    {
        return REDDO2D_NUMBER;
    }
    made->type = INPUT_PAD_BUTTON + type;
    // a pad, a control and a value of the window fit their fields, and a number past them reads as its own bits
    made->pad = (unsigned int)numbers[0];
    made->control = (unsigned int)numbers[1];
    made->value = (int)numbers[2];
    return REDDO2D_READ;
}

// The line `line` of a record read into `made`. The answer is REDDO2D_READ, or a refusal of the read
static unsigned int replay_line_read(StatementLine line, Reddo2dReplayLine *made)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    unsigned int answer = statement_words_split(line.text, line.length, words, &count);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = made, .val = 0, .bytes = EMBED_SIZEOF(Reddo2dReplayLine));
    double step = 0.0;
    answer = (answer != REDDO2D_READ) ? answer : ((count < 2u) ? REDDO2D_UNKNOWN : statement_number(words[0], &step));
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // a step of a record reads as a whole number, far below 2 to the 53
    made->step = (unsigned long long)step;
    if (!statement_word_is(words[1], "digest"))
    {
        return replay_input_read(words, count, made);
    }
    made->kind = REDDO2D_REPLAY_DIGEST;
    const unsigned int digits = REDDO2D_DIGEST_BYTES * 2u;
    for (unsigned int run = 0u; (answer == REDDO2D_READ) && (run < (REDDO2D_DIGEST_BYTES / REPLAY_RUN_BYTES));
         run += 1u)
    {
        answer = ((count == 3u) && (words[2].length == digits))
                     ? replay_run_read(words[2], run * REPLAY_RUN_DIGITS, made->digest + (run * REPLAY_RUN_BYTES))
                     : REDDO2D_NUMBER;
    }
    return answer;
}

// The lines of the record of `length` bytes at `text` after its head read into `replay`, whose cell holds them. The
// answer is REDDO2D_READ, or a refusal at the line in `line_out`
static unsigned int replay_lines_read(Reddo2dReplay *replay, const char *text, unsigned int length, unsigned int first,
                                      unsigned int *line_out)
{
    unsigned int number = 2u;
    for (unsigned int at = first; at < length; number += 1u)
    {
        const StatementLine line = statement_line(text, length, at);
        at = line.next;
        if (line.length == 0u)
        {
            continue;
        }
        Reddo2dReplayLine *const made = &replay->lines[replay->count];
        const unsigned int answer = replay_line_read(line, made);
        const int back = (replay->count > 0u) && (made->step < replay->lines[replay->count - 1u].step);
        if ((answer != REDDO2D_READ) || back)
        {
            *line_out = number;
            return (answer != REDDO2D_READ) ? answer : REDDO2D_RANGE;
        }
        replay->last = made->step;
        replay->digests += (made->kind == REDDO2D_REPLAY_DIGEST) ? 1u : 0u;
        replay->count += 1u;
    }
    return REDDO2D_READ;
}

// The head of the record of `length` bytes at `text`: REDDO2D_READ where it names the game `game`, else
// REDDO2D_NO_HEAD. The place after the head goes into `next`
static unsigned int replay_head_read(const char *text, unsigned int length, const Reddo2dGame *game, unsigned int *next)
{
    const StatementLine head = statement_line(text, length, 0u);
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    *next = head.next;
    const int read = statement_words_split(head.text, head.length, words, &count) == REDDO2D_READ;
    return (read && (count == 2u) && statement_word_is(words[0], "replay") && statement_word_is(words[1], game->name))
               ? REDDO2D_READ
               : REDDO2D_NO_HEAD;
}

unsigned int reddo2d_replay_read(const Reddo2dReplayCfg *args)
{
    Reddo2dReplay *const replay = args->replay;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = replay, .val = 0, .bytes = EMBED_SIZEOF(Reddo2dReplay));
    *args->line_out = 0u;
    unsigned long long size = 0ULL;
    if (!platform_file_size(args->path, &size))
    {
        return REDDO2D_UNREAD;
    }
    if (size > REDDO2D_REPLAY_BYTES)
    {
        return REDDO2D_TOO_LARGE;
    }
    char *const text = (char *)g_platform_guard->temporary_buf_alloc(size + 1ULL, args->owner);
    unsigned long long got = 0ULL;
    if ((text == EMBED_NULL) || !platform_file_read(args->path, text, size, &got) || (got != size))
    {
        g_platform_guard->buf_release(text, args->owner);
        return (text == EMBED_NULL) ? REDDO2D_NO_CELL : REDDO2D_UNREAD;
    }
    // a record is 256 MiB at most, which an unsigned int holds
    const unsigned int length = (unsigned int)size;
    unsigned int first = 0u;
    unsigned int answer = replay_head_read(text, length, args->game_read, &first);
    *args->line_out = (answer == REDDO2D_READ) ? 0u : 1u;
    unsigned int lines = 0u;
    for (unsigned int at = first; (answer == REDDO2D_READ) && (at < length); lines += 1u)
    {
        at = statement_line(text, length, at).next;
    }
    replay->lines = (answer == REDDO2D_READ)
                        ? (Reddo2dReplayLine *)g_platform_guard->persistent_buf_alloc(
                              ((embed_word)lines + 1u) * EMBED_SIZEOF(Reddo2dReplayLine), args->owner)
                        : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (replay->lines == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    answer = (answer == REDDO2D_READ) ? replay_lines_read(replay, text, length, first, args->line_out) : answer;
    g_platform_guard->buf_release(text, args->owner);
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_replay.ended, Reddo2dReplayCfg, .replay = replay, .owner = args->owner);
    }
    return answer;
}

unsigned int reddo2d_replay_given(const Reddo2dReplayCfg *args)
{
    Reddo2dReplay *const replay = args->replay;
    while ((replay->at < replay->count) && (replay->lines[replay->at].step < args->step))
    {
        replay->at += 1u;
    }
    unsigned int given = 0u;
    for (; (replay->at < replay->count) && (replay->lines[replay->at].step == args->step) &&
           (replay->lines[replay->at].kind == REDDO2D_REPLAY_INPUT);
         replay->at += 1u)
    {
        const Reddo2dReplayLine *const line = &replay->lines[replay->at];
        const Input input = {
            .type = line->type, .name = line->name, .pad = line->pad, .control = line->control, .value = line->value};
        args->input_put(args->context, &input);
        given += 1u;
    }
    return given;
}

unsigned int reddo2d_replay_checked(const Reddo2dReplayCfg *args)
{
    Reddo2dReplay *const replay = args->replay;
    const int here = (replay->at < replay->count) && (replay->lines[replay->at].step == args->step) &&
                     (replay->lines[replay->at].kind == REDDO2D_REPLAY_DIGEST);
    if (!here)
    {
        return 1u;
    }
    const Reddo2dReplayLine *const line = &replay->lines[replay->at];
    replay->at += 1u;
    return (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line->digest, .other = args->digest,
                       .bytes = REDDO2D_DIGEST_BYTES) == 0)
               ? 1u
               : 0u;
}

void reddo2d_replay_ended(const Reddo2dReplayCfg *args)
{
    g_platform_guard->buf_release(args->replay->lines, args->owner);
    args->replay->lines = EMBED_NULL;
    args->replay->count = 0u;
    args->replay->at = 0u;
}
