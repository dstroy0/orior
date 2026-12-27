// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_hands.c: the hands, their glides and the queue of the inputs that they make (window_hands.h)
#include "window_hands.h"
#include "../base/arith/arith.h"
#include "../base/system_calls/system_calls.h"
#include "stages.h"

static WindowHands s_hands;

typedef struct
{
    unsigned int hand;
    const Input *input;
} WindowHandsCtx;

const WindowHands *window_hands_state(void)
{
    return &s_hands;
}

void window_hands_begin(void)
{
    for (unsigned int at = 0u; at < WINDOW_HANDS; at += 1u)
    {
        s_hands.hands[at].used = 0;
        s_hands.hands[at].shown = 0;
        s_hands.hands[at].name[0] = '\0';
    }
    s_hands.driven_count = 0u;
    for (unsigned int at = 0u; at <= WINDOW_HANDS; at += 1u)
    {
        s_hands.glide[at].active = 0;
    }
}

unsigned int window_hands_named(const WindowHandsCfg *args)
{
    unsigned int free_hand = 0u;
    for (unsigned int at = 0u; at < WINDOW_HANDS; at += 1u)
    {
        const WindowHand *const hand = &s_hands.hands[at];
        if (hand->used && cellul.eq(&(CatenaFinitaCfg){.src = hand->name, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            return at + 1u;
        }
        if (!hand->used && (free_hand == 0u))
        {
            free_hand = at + 1u;
        }
    }
    if (!args->make || (free_hand == 0u))
    {
        return 0u;
    }
    WindowHand *const hand = &s_hands.hands[free_hand - 1u];
    VerbaLinea name = {hand->name, EMBED_SIZEOF(hand->name), 0ULL};
    mmgr_line_put(&name, args->name);
    if (mmgr_line_finish(&name) == 0ULL)
    {
        return 0u;
    }
    hand->used = 1;
    hand->shown = 0;
    hand->x = 0;
    hand->y = 0;
    hand->shape = POINTER_ARROW;
    return free_hand;
}

int window_hands_track(const WindowHandsCfg *args)
{
    if ((args->hand == 0u) || (args->hand > WINDOW_HANDS) || !s_hands.hands[args->hand - 1u].used)
    {
        return 0;
    }
    WindowHand *const hand = &s_hands.hands[args->hand - 1u];
    if (args->on)
    {
        hand->x = args->x;
        hand->y = args->y;
        hand->shape = args->shape;
    }
    hand->shown = args->on;
    return 1;
}

void window_hands_verb(const WindowHandsCfg *args)
{
    if (args->hand == 0u)
    {
        s_hands.own = args->pointed->verb != POINTER_DRIVE_OFF;
    }
    else if (args->pointed->verb == POINTER_DRIVE_OFF)
    {
        s_hands.hands[args->hand - 1u].used = 0;
        s_hands.hands[args->hand - 1u].shown = 0;
    }
}

// The input `input` of the pointer `hand` put last on the queue. The view's thread takes it as the system's own after
// the step. Returns 1, or 0 where the queue is full
static int window_hands_put(const WindowHandsCtx *args)
{
    if (s_hands.driven_count >= WINDOW_DRIVEN)
    {
        return 0;
    }
    s_hands.driven[s_hands.driven_count] = *args->input;
    s_hands.driven[s_hands.driven_count].hand = args->hand;
    s_hands.driven_count += 1u;
    return 1;
}

int window_hands_drive(const WindowHandsCfg *args)
{
    const PointerDrive *const pointed = args->pointed;
    const unsigned int hand = args->hand;
    // the pointer is where the last input on the queue puts it, as the view's thread has not taken it yet
    const Input *last = EMBED_NULL;
    for (unsigned int at = s_hands.driven_count; (at > 0u) && (last == EMBED_NULL); at -= 1u)
    {
        last = (s_hands.driven[at - 1u].hand == hand) ? &s_hands.driven[at - 1u] : EMBED_NULL;
    }
    // the place a hand is at where nothing drove it yet: the pointer's for the first hand, the hand's own for the rest
    const int resting_x = (hand == 0u) ? args->x : s_hands.hands[hand - 1u].x;
    const int resting_y = (hand == 0u) ? args->y : s_hands.hands[hand - 1u].y;
    const int x = (last != EMBED_NULL) ? last->x : resting_x;
    const int y = (last != EMBED_NULL) ? last->y : resting_y;
    if (pointed->verb == POINTER_DRIVE_TO)
    {
        if (pointed->speed == 0u)
        {
            return EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                              .input = &(Input){.type = INPUT_MOVED, .x = args->to_x, .y = args->to_y});
        }
        s_hands.glide[hand] =
            (WindowGlide){1, args->to_x, args->to_y, pointed->speed, clock_milliseconds(), (float)x, (float)y};
        return 1;
    }
    if (pointed->verb == POINTER_DRIVE_WHEEL)
    {
        return EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                          .input = WHEEL_INPUT(x, y, pointed->rows, pointed->rows * WHEEL_UNITS, 0));
    }
    if (pointed->verb == POINTER_DRIVE_MOVE)
    {
        return EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                          .input = &(Input){.type = INPUT_MOVED, .x = pointed->x[0], .y = pointed->y[0]});
    }
    // a press, a move to each place of a drag, a release, and the menu's gesture after a release of the right button
    const int drag = pointed->verb == POINTER_DRIVE_DRAG;
    const unsigned int button = drag ? BUTTON_LEFT : pointed->button;
    if ((s_hands.driven_count + (drag ? pointed->places + 2u : 3u)) > WINDOW_DRIVEN)
    {
        return 0;
    }
    int to_x = x;
    int to_y = y;
    if (pointed->verb != POINTER_DRIVE_RELEASE)
    {
        (void)EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                         .input = &(Input){.type = INPUT_DOWN, .x = x, .y = y, .button = button});
    }
    for (unsigned int place = 0u; drag && (place < pointed->places); place += 1u)
    {
        to_x = pointed->x[place];
        to_y = pointed->y[place];
        (void)EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                         .input = &(Input){.type = INPUT_MOVED, .x = to_x, .y = to_y});
    }
    if (pointed->verb == POINTER_DRIVE_PRESS)
    {
        return 1;
    }
    (void)EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                     .input = &(Input){.type = INPUT_UP, .x = to_x, .y = to_y, .button = button});
    if (button == BUTTON_RIGHT)
    {
        (void)EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                         .input = &(Input){.type = INPUT_MENU, .x = x, .y = y, .button = button});
    }
    return 1;
}

void window_hands_glide(void)
{
    const unsigned long long now_ms = clock_milliseconds();
    for (unsigned int hand = 0u; hand <= WINDOW_HANDS; hand += 1u)
    {
        WindowGlide *const glide = &s_hands.glide[hand];
        if (!glide->active)
        {
            continue;
        }
        const unsigned long long since_ms = (now_ms > glide->last_ms) ? (now_ms - glide->last_ms) : 0ULL;
        // A frame's milliseconds and a speed in pixels a second are small whole numbers.
        const float covered =
            ((float)glide->speed * (float)((since_ms < GLIDE_STALL_MS) ? since_ms : GLIDE_STALL_MS)) / 1000.0f;
        glide->last_ms = now_ms;
        // The glide's deadline brings the next step. A step owes a frame only where its move changes what shows
        if (covered <= 0.0f)
        {
            continue;
        }
        const float across = (float)glide->to_x - glide->x;
        const float down = (float)glide->to_y - glide->y;
        const float left = arith_hypot_f32(across, down);
        if (left <= covered)
        {
            glide->x = (float)glide->to_x;
            glide->y = (float)glide->to_y;
            glide->active = 0;
        }
        else
        {
            glide->x += (across * covered) / left;
            glide->y += (down * covered) / left;
        }
        // Round the place to the client's pixel.
        (void)EMBED_CALL(window_hands_put, WindowHandsCtx, .hand = hand,
                         .input =
                             &(Input){.type = INPUT_MOVED, .x = (int)(glide->x + 0.5f), .y = (int)(glide->y + 0.5f)});
    }
}

unsigned long long window_hands_due_ms(void)
{
    for (unsigned int hand = 0u; hand <= WINDOW_HANDS; hand += 1u)
    {
        if (s_hands.glide[hand].active)
        {
            return clock_milliseconds() + WINDOW_STAGE_MS;
        }
    }
    return 0ULL;
}

void window_hands_cut(const WindowHandsCfg *args)
{
    s_hands.driven_count = (args->count < s_hands.driven_count) ? args->count : s_hands.driven_count;
}

Color *window_hands_picture(const WindowHandsCfg *args)
{
    return s_hands.hands[args->hand - 1u].picture;
}
