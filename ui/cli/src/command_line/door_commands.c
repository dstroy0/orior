// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// door_commands.c: the commands that act on the window through its door. The sessions and the door macros gather their
// answers as the window steps. This module holds one command of each until its answer is whole
#include "door_commands.h"

#include "../comms/macro.h"
#include "../comms/sessions.h"

#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/machine/reach.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/window/input_event.h"

// a command that waits for its answer: whether one waits, and whether it came through the door
typedef struct
{
    int waits;
    int door;
} DoorHeld;

static struct
{
    // whether the command that runs came through the door
    int door;
    DoorHeld macro;
    DoorHeld sessions;
    DoorHeld motion;
    CliDoorInput input;
    long long moved_x;
    long long moved_y;
    int telemetry;
    CliDoorPointer pointer;
    int pointed;
    CliDoorAsk ask;
    int asked;
} s_door;

static int door_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the words that the command needs named, for a person to type or for the door to read
static int door_words_ask(const CliViewCommandsCfg *args)
{
    return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
}

// the notice of the message `id`. Always 0, for the command that refused
static int door_refused(const char *id)
{
    notice_post(&(NoticesCfg){.text = command_line_message(id), .failed = 1});
    return 0;
}

// the command holds its answer in `held`. The door waits for it, and a person does not
static int door_holds(DoorHeld *held)
{
    *held = (DoorHeld){1, s_door.door};
    return s_door.door ? REACH_HOLD : 1;
}

// the answer `text` of the command that `held` holds, which waits no more
static void door_answered(DoorHeld *held, int done, const char *text)
{
    held->waits = 0;
    if (held->door)
    {
        reach_held_answer(&(ReachCfg){.done = done, .text = text});
        return;
    }
    notice_post(&(NoticesCfg){.text = text, .failed = !done});
}

// The whole number that `word` writes into `number_out`. 1, or 0 where the word is no number or an int cannot hold it
static int door_number(const char *word, int *number_out)
{
    const unsigned long long size =
        (word != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = word, .cap = NAME_MAX_LEN}) : 0ULL;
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

// ---- the door macros ----

// the answer of a door macro command put to wait: the text of `line`, or the message `id` with the macro's name
static int macro_answered(const char *name, int ok, const char *id, VerbaLinea *line)
{
    if (ok && (id != NULL))
    {
        command_line_message_put(&(MessageCfg){.id = id,
                                               .out = line,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
    }
    EMBED_CALL(cli_door_macro.answered, CliDoorMacroCfg, .out = line, .ok = ok);
    return door_holds(&s_door.macro);
}

static int macro_record(const CliViewCommandsCfg *args)
{
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    const int ok = EMBED_CALL(cli_door_macro.record, CliDoorMacroCfg, .name = args->words[0], .err_msg = &line);
    return macro_answered(args->words[0], ok, "macro.recording-name", &line);
}

static int macro_stop(const CliViewCommandsCfg *args)
{
    (void)args;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    const int ok = EMBED_CALL(cli_door_macro.stop, CliDoorMacroCfg, .out = &line, .err_msg = &line);
    return macro_answered(NULL, ok, NULL, &line);
}

static int macro_forget(const CliViewCommandsCfg *args)
{
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    const int ok = EMBED_CALL(cli_door_macro.forget, CliDoorMacroCfg, .name = args->words[0], .err_msg = &line);
    return macro_answered(args->words[0], ok, "macro.forgot-name", &line);
}

static int macro_list(const CliViewCommandsCfg *args)
{
    (void)args;
    EMBED_CALL(cli_door_macro.list, CliDoorMacroCfg, .out = NULL);
    return door_holds(&s_door.macro);
}

// The macro sent. After its name, a number is the times that it goes, and `--as` and a name give the sender
static int macro_send(const CliViewCommandsCfg *args)
{
    int times = 1;
    const char *sender = NULL;
    for (unsigned int at = 1u; at < args->count; at += 1u)
    {
        if (door_is(args->words[at], "--as") && (at + 1u < args->count))
        {
            sender = args->words[at + 1u];
            at += 1u;
        }
        else if (!door_number(args->words[at], &times))
        {
            return door_words_ask(args);
        }
    }
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    // door_number gives no number less than 0
    const int ok = EMBED_CALL(cli_door_macro.send, CliDoorMacroCfg, .name = args->words[0],
                              .times = (unsigned long long)times, .sender = sender, .err_msg = &line);
    return ok ? door_holds(&s_door.macro) : macro_answered(NULL, 0, NULL, &line);
}

// ---- the sessions ----

// the answer of a sessions command put to wait, with the reason in `err_msg` where it did not begin
static int sessions_begun(int begun, VerbaLinea *err_msg)
{
    if (!begun)
    {
        EMBED_CALL(cli_sessions.refused, CliSessionsCfg, .err_msg = err_msg);
    }
    return door_holds(&s_door.sessions);
}

static int sessions_join(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = EMBED_CALL(cli_sessions.join, CliSessionsCfg, .address = args->words[0], .root = args->root,
                                 .request = (args->count > 1u) ? args->words + 1 : NULL, .count = args->count - 1u,
                                 .err_msg = &err_msg);
    return sessions_begun(begun, &err_msg);
}

static int sessions_leave(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = EMBED_CALL(cli_sessions.leave, CliSessionsCfg, .address = args->words[0], .err_msg = &err_msg);
    return sessions_begun(begun, &err_msg);
}

static int sessions_send(const CliViewCommandsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int begun = EMBED_CALL(cli_sessions.send, CliSessionsCfg, .menu = args->words[0], .command = args->words[1],
                                 .request = (args->count > 2u) ? args->words + 2 : NULL, .count = args->count - 2u,
                                 .err_msg = &err_msg);
    return sessions_begun(begun, &err_msg);
}

static int sessions_list(const CliViewCommandsCfg *args)
{
    (void)args;
    EMBED_CALL(cli_sessions.list, CliSessionsCfg, .out = NULL);
    return sessions_begun(1, NULL);
}

// ---- the inputs, the dialog and the telemetry ----

// The raw input of the mouse. `on` and `off` turn it, and `lock` and `free` hold the pointer and let it go. `read`
// answers the counts of the motion since the last read, and the counts start again
static int door_raw(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *word;
        int lock;
        int on;
    } s_words[4] = {{"free", 1, 0}, {"lock", 1, 1}, {"off", 0, 0}, {"on", 0, 1}};
    if (door_is(args->words[0], "read"))
    {
        return s_door.motion.waits ? 0 : door_holds(&s_door.motion);
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (door_is(args->words[0], s_words[at].word))
        {
            *(s_words[at].lock ? &s_door.input.lock : &s_door.input.raw) = s_words[at].on;
            return 1;
        }
    }
    return door_words_ask(args);
}

// The telemetry lines to the error stream. The memory tick writes the cells' log, and the view's thread writes the line
// of the frames. Each step of the walk and each frame that a view takes writes a line too
static int door_telemetry(const CliViewCommandsCfg *args)
{
    const int on = door_is(args->words[0], "on");
    if (!on && !door_is(args->words[0], "off"))
    {
        return door_words_ask(args);
    }
    s_door.telemetry = on;
    if (on)
    {
        document_telemetry_on();
    }
    else
    {
        document_telemetry_off();
    }
    return 1;
}

// the question in the dialog: `--error` first where it tells of an error, then a title, a body and the buttons
static int door_ask(const CliViewCommandsCfg *args)
{
    const int error = door_is(args->words[0], "--error");
    const unsigned int first = error ? 1u : 0u;
    if (args->count < first + 3u)
    {
        return door_words_ask(args);
    }
    s_door.ask = (CliDoorAsk){.title = args->words[first],
                              .body = args->words[first + 1u],
                              .labels = args->words + first + 2u,
                              .count = args->count - first - 2u,
                              .error = error};
    s_door.asked = 1;
    return 1;
}

// ---- the pointer ----

// the button that `word` names: the middle, the right, or the left for any other word and for none
static unsigned int pointer_button(const char *word)
{
    if (word == NULL)
    {
        return BUTTON_LEFT;
    }
    return door_is(word, "middle") ? BUTTON_MIDDLE : (door_is(word, "right") ? BUTTON_RIGHT : BUTTON_LEFT);
}

// The places of the `count` `words`, two words each. 1, or 0 where a word is no number or the count is odd. It is also
// 0 where there are more places than the queue of the window holds
static int pointer_places(CliDoorPointer *pointer, const char *const *words, unsigned int count)
{
    pointer->places = count / 2u;
    if ((count == 0u) || ((count % 2u) != 0u) || (pointer->places > WINDOW_DRIVEN))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < pointer->places; at += 1u)
    {
        if (!door_number(words[2u * at], &pointer->x[at]) || !door_number(words[(2u * at) + 1u], &pointer->y[at]))
        {
            return 0;
        }
    }
    return 1;
}

// The control of the `count` `words`: its type, its name of one word or more, and `--speed` with a number after it. 1,
// or 0 where the type or the name is not there or does not fit
static int pointer_control(CliDoorPointer *pointer, const char *const *words, unsigned int count)
{
    VerbaLinea line = {pointer->name, sizeof(pointer->name), 0ULL};
    pointer->type = (count != 0u) ? words[0] : NULL;
    pointer->speed = GLIDE_SPEED;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        if (door_is(words[at], "--speed"))
        {
            int speed = 0;
            if (!door_number((at + 1u < count) ? words[at + 1u] : NULL, &speed))
            {
                return 0;
            }
            // door_number gives no number less than 0
            pointer->speed = (unsigned int)speed;
            break;
        }
        mmgr_line_put(&line, (at > 1u) ? " " : "");
        mmgr_line_put(&line, words[at]);
    }
    // the grip has no name
    return (pointer->type != NULL) && ((mmgr_line_finish(&line) != 0ULL) || door_is(pointer->type, "grip"));
}

// The wheel, up or down, and its notches, one where no word gives them. 1, or 0 where the words say no such turn
static int pointer_wheel(CliDoorPointer *pointer, const char *const *words, unsigned int count)
{
    const int up = (count != 0u) && door_is(words[0], "up");
    int notches = 1;
    if ((!up && ((count == 0u) || !door_is(words[0], "down"))) || ((count > 1u) && !door_number(words[1], &notches)))
    {
        return 0;
    }
    pointer->rows = up ? -notches : notches;
    return 1;
}

// The words of the `pointer` command read. `--as` and a name first give the hand. The rest is a verb with its words, or
// a place
static int door_pointer(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *word;
        unsigned int verb;
    } s_verbs[7] = {{"click", CLI_DOOR_POINTER_CLICK},     {"drag", CLI_DOOR_POINTER_DRAG},
                    {"off", CLI_DOOR_POINTER_OFF},         {"press", CLI_DOOR_POINTER_PRESS},
                    {"release", CLI_DOOR_POINTER_RELEASE}, {"to", CLI_DOOR_POINTER_TO},
                    {"wheel", CLI_DOOR_POINTER_WHEEL}};
    CliDoorPointer *const pointer = &s_door.pointer;
    const int handed = (args->count > 2u) && door_is(args->words[0], "--as");
    const char *const *words = args->words + (handed ? 2u : 0u);
    unsigned int count = args->count - (handed ? 2u : 0u);
    *pointer = (CliDoorPointer){.verb = CLI_DOOR_POINTER_MOVE, .hand = handed ? args->words[1] : NULL};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        if (door_is(words[0], s_verbs[at].word))
        {
            pointer->verb = s_verbs[at].verb;
            words += 1;
            count -= 1u;
            break;
        }
    }
    int fits = 1;
    if ((pointer->verb == CLI_DOOR_POINTER_MOVE) || (pointer->verb == CLI_DOOR_POINTER_DRAG))
    {
        // a move has one place
        fits = pointer_places(pointer, words, count) &&
               ((pointer->verb == CLI_DOOR_POINTER_DRAG) || (pointer->places == 1u));
    }
    else if (pointer->verb == CLI_DOOR_POINTER_TO)
    {
        fits = pointer_control(pointer, words, count);
    }
    else if (pointer->verb == CLI_DOOR_POINTER_WHEEL)
    {
        fits = pointer_wheel(pointer, words, count);
    }
    else
    {
        pointer->button = pointer_button((count != 0u) ? words[0] : NULL);
    }
    if (!fits)
    {
        return door_words_ask(args);
    }
    s_door.pointed = 1;
    return 1;
}

// ---- the module ----

void cli_door_commands_begin(void)
{
    s_door.door = 0;
    s_door.macro = (DoorHeld){0, 0};
    s_door.sessions = (DoorHeld){0, 0};
    s_door.motion = (DoorHeld){0, 0};
    s_door.input = (CliDoorInput){0, 0};
    s_door.moved_x = 0LL;
    s_door.moved_y = 0LL;
    s_door.telemetry = 0;
    s_door.pointed = 0;
    s_door.asked = 0;
}

// `held` is the wait that the command joins, or NULL. `least` is the count of the words that the command needs
typedef struct
{
    const char *name;
    unsigned int least;
    DoorHeld *held;
    int (*run)(const CliViewCommandsCfg *args);
} DoorCommand;

static const DoorCommand s_commands[] = {
    {"ask", 3u, NULL, door_ask},
    {"door-forget", 1u, &s_door.macro, macro_forget},
    {"door-macros", 0u, &s_door.macro, macro_list},
    {"door-record", 1u, &s_door.macro, macro_record},
    {"door-send", 1u, &s_door.macro, macro_send},
    {"door-stop", 0u, &s_door.macro, macro_stop},
    {"pointer", 1u, NULL, door_pointer},
    {"raw", 1u, NULL, door_raw},
    {"session-join", 1u, &s_door.sessions, sessions_join},
    {"session-leave", 1u, &s_door.sessions, sessions_leave},
    {"session-send", 2u, &s_door.sessions, sessions_send},
    {"sessions", 0u, &s_door.sessions, sessions_list},
    {"telemetry", 1u, NULL, door_telemetry},
};

#define DOOR_COMMANDS (sizeof(s_commands) / sizeof(s_commands[0]))

// the row of the command `name`, or NULL
static const DoorCommand *door_named(const char *name)
{
    for (unsigned int at = 0u; at < DOOR_COMMANDS; at += 1u)
    {
        if (door_is(name, s_commands[at].name))
        {
            return &s_commands[at];
        }
    }
    return NULL;
}

int cli_door_commands_command(const CliViewCommandsCfg *args)
{
    const DoorCommand *const row = door_named(args->name);
    if (row == NULL)
    {
        return 0;
    }
    if (args->count < row->least)
    {
        *args->ran_out = door_words_ask(args);
    }
    else if ((row->held == &s_door.macro) && (s_door.macro.waits || cli_door_macro_pending()))
    {
        *args->ran_out = door_refused("macro.macro-sent-already");
    }
    else if ((row->held == &s_door.sessions) && (s_door.sessions.waits || cli_sessions_pending()))
    {
        *args->ran_out = door_refused("sessions.answer-still-gathered");
    }
    else
    {
        *args->ran_out = row->run(args);
    }
    return 1;
}

void cli_door_commands_came(const CliViewCommandsCfg *args)
{
    s_door.door = 1;
    const DoorCommand *const row = door_named(args->name);
    // a macro takes no command that acts on the macros
    if (cli_door_macro_recording() && ((row == NULL) || (row->held != &s_door.macro)))
    {
        (void)EMBED_CALL(cli_door_macro.recorded, CliDoorMacroCfg, .command = args->name, .request = args->words,
                         .count = args->count);
    }
}

void cli_door_commands_went(void)
{
    s_door.door = 0;
}

int cli_door_commands_step(void)
{
    const int again = s_door.macro.waits || s_door.sessions.waits;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    int done = 0;
    if (s_door.motion.waits)
    {
        mmgr_line_decimal_signed(&line, s_door.moved_x);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal_signed(&line, s_door.moved_y);
        (void)mmgr_line_finish(&line);
        s_door.moved_x = 0LL;
        s_door.moved_y = 0LL;
        door_answered(&s_door.motion, 1, text);
    }
    line = (VerbaLinea){text, sizeof(text), 0ULL};
    if (s_door.macro.waits && EMBED_CALL(cli_door_macro.step, CliDoorMacroCfg, .out = &line, .done = &done))
    {
        (void)mmgr_line_finish(&line);
        door_answered(&s_door.macro, done, text);
    }
    line = (VerbaLinea){text, sizeof(text), 0ULL};
    if (s_door.sessions.waits && EMBED_CALL(cli_sessions.step, CliSessionsCfg, .out = &line, .done = &done))
    {
        (void)mmgr_line_finish(&line);
        door_answered(&s_door.sessions, done, text);
    }
    return again;
}

const CliDoorPointer *cli_door_commands_pointer_taken(void)
{
    const int pointed = s_door.pointed;
    s_door.pointed = 0;
    return pointed ? &s_door.pointer : NULL;
}

const CliDoorAsk *cli_door_commands_ask_taken(void)
{
    const int asked = s_door.asked;
    s_door.asked = 0;
    return asked ? &s_door.ask : NULL;
}

const CliDoorInput *cli_door_commands_input(void)
{
    return &s_door.input;
}

void cli_door_commands_moved(int x, int y)
{
    s_door.moved_x += x;
    s_door.moved_y += y;
}

int cli_door_commands_telemetry(void)
{
    return s_door.telemetry;
}
