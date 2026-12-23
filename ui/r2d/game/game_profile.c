// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_profile.c: the 2D profiler of the game editor (game_profile.h). The frames are a ring in a static table, at a
// bound that the build knows. A new frame takes the place of the oldest where the ring is full.
//
// The rows copy the rows of the light batches (game_batch.c). The times are in nanoseconds, and a row writes them in
// milliseconds with two digits of a fraction
#include "game_profile.h"

#include "../../../includes/messages/messages.h"

// the rows: each time of a profile, then each count
#define GAME_PROFILE_ROWS (REDDO2D_PROFILE_TIMES + REDDO2D_PROFILE_COUNTS)

// the nanoseconds of the last digit of a time, a hundredth of a millisecond, and the count of them in a millisecond
#define GAME_PROFILE_DIGIT_NS 10000ULL
#define GAME_PROFILE_DIGITS 100ULL

// the bytes of a time or a count as text: 20 digits at most, the point, two more digits and the 0 at the end
#define GAME_PROFILE_NUMBER_BYTES 24u

// The profiler. First whether it is open, and whether the Stats of the Game are on. Then the ring of the frames, the
// place of the next frame and the count of the frames in the ring. Then the frame that the steps and the draw fill.
// Last the selected row, R2D_GAME_EDITOR_NONE for none
typedef struct
{
    unsigned int open;
    unsigned int counting;
    Reddo2dProfile frame[R2D_GAME_EDITOR_SAMPLES];
    unsigned int next;
    unsigned int count;
    Reddo2dProfile filled;
    unsigned int selected;
} GameProfiler;

static GameProfiler s_profiler = {.selected = R2D_GAME_EDITOR_NONE};

// the message of the name of each row
static const char *const s_profile_names[] = {
    "r2d.profile-frame",
    "r2d.profile-physics",
    "r2d.profile-gather",
    "r2d.profile-planes",
    "r2d.profile-field",
    "r2d.profile-color",
    "r2d.profile-volume",
    "r2d.profile-lamps",
    "r2d.profile-edges",
    "r2d.profile-commands",
    "r2d.profile-sprites",
    "r2d.profile-atlases",
    "r2d.profile-sprites-rendered",
    "r2d.profile-atlases-rendered",
    "r2d.profile-tilemaps-rendered",
    "r2d.profile-normal-textures",
    "r2d.profile-light-textures",
    "r2d.profile-shadow-textures",
};
_Static_assert((sizeof(s_profile_names) / sizeof(s_profile_names[0])) == GAME_PROFILE_ROWS, "each row has its name");

void game_profile_turned(const GameProfileCfg *args)
{
    s_profiler.open = (s_profiler.open == 0u) ? 1u : 0u;
    game_profile_cleared(args);
}

int game_profile_open(const GameProfileCfg *args)
{
    (void)args;
    return s_profiler.open != 0u;
}

void game_profile_cleared(const GameProfileCfg *args)
{
    (void)args;
    s_profiler.next = 0u;
    s_profiler.count = 0u;
    s_profiler.selected = R2D_GAME_EDITOR_NONE;
}

void game_profile_begun(const GameProfileCfg *args)
{
    if ((s_profiler.open != 0u) || (s_profiler.counting != 0u))
    {
        s_profiler.filled = (Reddo2dProfile){.ns = {0ULL}, .count = {0u}};
        args->runner->profile = &s_profiler.filled;
    }
}

void game_profile_counting(const GameProfileCfg *args)
{
    s_profiler.counting = args->on ? 1u : 0u;
}

void game_profile_kept(const GameProfileCfg *args)
{
    if (args->runner->profile == NULL)
    {
        return;
    }
    args->runner->profile = NULL;
    s_profiler.frame[s_profiler.next] = s_profiler.filled;
    s_profiler.next = (s_profiler.next + 1u) % R2D_GAME_EDITOR_SAMPLES;
    s_profiler.count += (s_profiler.count < R2D_GAME_EDITOR_SAMPLES) ? 1u : 0u;
}

// the value of the row `row` in the frame `at` of the ring, where 0 is the oldest frame and `at` is below the count
static unsigned long long profile_value(unsigned int row, unsigned int at)
{
    const unsigned int place =
        (s_profiler.next + R2D_GAME_EDITOR_SAMPLES - s_profiler.count + at) % R2D_GAME_EDITOR_SAMPLES;
    const Reddo2dProfile *const frame = &s_profiler.frame[place];
    return (row < REDDO2D_PROFILE_TIMES) ? frame->ns[row] : frame->count[row - REDDO2D_PROFILE_TIMES];
}

// the greatest value of the row `row` in the frames of the ring, 0 where it has none
static unsigned long long profile_most(unsigned int row)
{
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < s_profiler.count; at += 1u)
    {
        const unsigned long long value = profile_value(row, at);
        most = (value > most) ? value : most;
    }
    return most;
}

// the row of the chart: the selected row, else the time of the frame
static unsigned int profile_charted(void)
{
    return (s_profiler.selected != R2D_GAME_EDITOR_NONE) ? s_profiler.selected : REDDO2D_PROFILE_FRAME;
}

// `value` of the row `row` as text into the GAME_PROFILE_NUMBER_BYTES of `text`: a time in milliseconds, or a count
static void profile_number(unsigned int row, unsigned long long value, char *text)
{
    VerbaLinea line = mmgr_line_over(text, GAME_PROFILE_NUMBER_BYTES);
    if (row < REDDO2D_PROFILE_TIMES)
    {
        const unsigned long long digits = value / GAME_PROFILE_DIGIT_NS;
        mmgr_line_decimal(&line, digits / GAME_PROFILE_DIGITS, 1u);
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, digits % GAME_PROFILE_DIGITS, 2u);
    }
    else
    {
        mmgr_line_decimal(&line, value, 1u);
    }
    (void)mmgr_line_finish(&line);
}

int game_profile_row(const GameProfileCfg *args)
{
    if (args->index >= GAME_PROFILE_ROWS)
    {
        return 0;
    }
    char last[GAME_PROFILE_NUMBER_BYTES];
    char most[GAME_PROFILE_NUMBER_BYTES];
    profile_number(args->index, (s_profiler.count != 0u) ? profile_value(args->index, s_profiler.count - 1u) : 0ULL,
                   last);
    profile_number(args->index, profile_most(args->index), most);
    R2dGameEditorRow *const out = args->row_out;
    *out = (R2dGameEditorRow){.key = command_line_message(s_profile_names[args->index]),
                              .kind = R2D_GAME_EDITOR_ROW_PROFILE};
    VerbaLinea line = mmgr_line_over(out->value, R2D_GAME_EDITOR_VALUE_BYTES);
    command_line_message_put(
        &(MessageCfg){.id = (args->index < REDDO2D_PROFILE_TIMES) ? "r2d.profile-time" : "r2d.profile-count",
                      .out = &line,
                      .names = (const char *const[]){"last", "most"},
                      .values = (const char *const[]){last, most},
                      .count = 2u});
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    out->length = (unsigned int)mmgr_line_finish(&line);
    return 1;
}

int game_profile_pressed(const GameProfileCfg *args)
{
    const unsigned int before = s_profiler.selected;
    const int other = (args->index < GAME_PROFILE_ROWS) && (args->index != before);
    s_profiler.selected = other ? args->index : R2D_GAME_EDITOR_NONE;
    return s_profiler.selected != before;
}

void game_profile_shown(const GameProfileCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    shown->profiling = s_profiler.open;
    shown->profile_row = s_profiler.selected;
    shown->samples = s_profiler.count;
    shown->sample_most = profile_most(profile_charted());
    if (s_profiler.open == 0u)
    {
        return;
    }
    shown->rows = GAME_PROFILE_ROWS;
    shown->editing = R2D_GAME_EDITOR_NONE;
    shown->field_length = 0u;
    shown->field_refusal = NULL;
}

void r2d_game_editor_counting(const R2dGameEditorCfg *args)
{
    game_profile_counting(&(GameProfileCfg){.on = args->on});
}

int r2d_game_editor_counted(const R2dGameEditorCfg *args)
{
    return (s_profiler.counting != 0u) &&
           game_profile_row(&(GameProfileCfg){.index = args->index, .row_out = args->row_out});
}

int r2d_game_editor_sample(const R2dGameEditorCfg *args)
{
    if (args->index >= s_profiler.count)
    {
        return 0;
    }
    *args->sample_out = profile_value(profile_charted(), args->index);
    return 1;
}
