// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vim.c: Vim's state and its entries. The views with Vim's keys are records of one movable cell, in the order of their
// keys, and a binary search finds them. Every text, the registers' and each view's, is a part. Its bytes are a movable
// cell of its own with their size. The call takes it as the part gets a write, and gives it back at the next write or
// as it empties. The call takes the views' and the parts' cells once each, at their max, as Vim begins.
//
// A typed key or character becomes a token, a code point. The keys that no character carries become their chords'
// control bytes. The typed tokens of a command are a part, and the call reads them as a command each time one comes. A
// whole command runs, and the call keeps its keys for `.` where it changes the text.
#include "vim.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/text/text.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

typedef struct CliVimCtx CliVimCtx;

// the registers: " first, then 0, then a to z
#define CLI_VIM_REGISTERS 28u
#define CLI_VIM_REGISTER_UNNAMED 0u
#define CLI_VIM_REGISTER_YANKED 1u
#define CLI_VIM_REGISTER_CHARACTERS 2u
// a view's texts among the parts, after the registers' and in the order of the views. That is its key, the keys typed
// of the command so far, the label, the prompt's text, and the last search's text. Also the last change's keys and the
// input typed in insert mode after them, and those of the change under way
#define CLI_VIM_PART_KEY 0u
#define CLI_VIM_PART_TYPED 1u
#define CLI_VIM_PART_LABEL 2u
#define CLI_VIM_PART_PROMPT 3u
#define CLI_VIM_PART_SEARCH 4u
#define CLI_VIM_PART_LAST_KEYS 5u
#define CLI_VIM_PART_LAST_INSERT 6u
#define CLI_VIM_PART_TAKING_KEYS 7u
#define CLI_VIM_PART_TAKING_INSERT 8u
#define CLI_VIM_VIEW_PARTS 9u
// a key typed in insert mode among the input a change takes is as its name between these two bytes, which no
// text typed carries
#define CLI_VIM_KEY_OPEN '\x01'
#define CLI_VIM_KEY_CLOSE '\x02'
// the keys that no character carries, as the control bytes that their chords type: Escape, Ctrl+R, Ctrl+D and Ctrl+U.
// Also gg among the motions, past every character of the basic plane
#define CLI_VIM_ESCAPE 0x1bu
#define CLI_VIM_REDO 0x12u
#define CLI_VIM_DOWN 0x04u
#define CLI_VIM_UP 0x15u
#define CLI_VIM_TOP 0x10000u
// the character a place past a line's end reads as
#define CLI_VIM_LINE_END 0x0au
// the max bytes that the keys of one command take, past which the code drops them
#define CLI_VIM_TYPED_MAX 64ULL

// A text: its movable cell, sized to its bytes, EMBED_NULL where it is empty; and its bytes
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long length;
} CliVimPart;

// A view with Vim's keys: whether they are on, and its mode. Also the column that moves up and down go back to, where
// it has one. Also visual mode's anchor and head, and whether the prompt is open and searches back. Also whether a
// search is under way, back, and as a whole word. Also the last f F t T with its character, 0 for none. Also whether
// the code takes a change for `.`, and whether `.` replays one
typedef struct
{
    int on;
    unsigned int mode;
    int goal_set;
    unsigned long long goal;
    Position visual_anchor;
    Position visual_head;
    int prompt_open;
    int prompt_back;
    int searched;
    int searched_back;
    int searched_word;
    unsigned int found_how;
    unsigned int found_character;
    int taking;
    int replaying;
} CliVimView;

// the state's max sizes, each of one movable cell taken once when Vim begins. That is the views with Vim's keys, and
// the parts, the registers' and every view's. Also the bytes that the shape's label and prompt take with their ends
#define CLI_VIM_VIEWS 64u
#define CLI_VIM_PARTS (CLI_VIM_REGISTERS + (CLI_VIM_VIEWS * CLI_VIM_VIEW_PARTS))
#define CLI_VIM_LABEL_MAX 96u
#define CLI_VIM_PROMPT_MAX 256u

// The module's state: the parts' cell and how many parts there are, the registers' then each view's. Each part's text
// is a cell of its own. Also the views' cell, in the order of their keys, and how many. Also whether each register
// takes whole lines, the setting, and the label's and the prompt's bytes that the shape points into. Also the shape
// that the window reads. The code reads a view or a part whole into a copy and writes a field back alone, and copies a
// text out
typedef struct
{
    const CarcerMovableEntry *part;
    unsigned int parts;
    const CarcerMovableEntry *view;
    unsigned int views;
    unsigned char register_lines[CLI_VIM_REGISTERS];
    int on;
    char label_text[CLI_VIM_LABEL_MAX];
    char prompt_text[CLI_VIM_PROMPT_MAX];
    CliVimShape shape;
} CliVimState;

// A command parsed from the keys typed: whether it is none, waits for more keys or is whole, and its register's
// character, 0 for none. Also whether the reader typed a count, and the count. Also its command or operator's
// character, 0 for a motion alone, and its motion's character, CLI_VIM_TOP for gg. Also the character after f F t T or
// r, and the text object's i or a and the character after it. Also whether a doubled operator takes whole lines, and
// whether it acts on visual mode's selection
#define CLI_VIM_PARSE_NONE 0u
#define CLI_VIM_PARSE_WAIT 1u
#define CLI_VIM_PARSE_WHOLE 2u
typedef struct
{
    unsigned int status;
    unsigned int register_name;
    int counted;
    unsigned long long count;
    unsigned int name;
    unsigned int motion;
    unsigned int character;
    unsigned int object_type;
    unsigned int object_of;
    int lines;
    int chosen;
} CliVimCommand;

// Where a motion goes: whether it goes anywhere, the place, whether it takes the character that it ends on, and whether
// it takes whole lines. Also whether the column that moves go back to exists, and where an inclusive motion's span ends
// where it ends past the character
typedef struct
{
    int found;
    Position to;
    int inclusive;
    int linewise;
    int goal_stays;
    int has_end;
    Position end;
} CliVimFound;

// A span of the text: whether one is, its start, the place after it, and whether it takes whole lines
typedef struct
{
    int found;
    Position start;
    Position end;
    int lines;
} CliVimSpan;

struct CliVimCtx
{
    unsigned int at;
    const char *key;
    unsigned int part;
    int on;
    const char *required;
    char *bytes_out;
    const char *text;
    unsigned long long length;
    unsigned long long *length_out;
    unsigned long long line;
    unsigned long long count;
    int counted;
    Position place;
    Position from;
    Position to;
    Position *place_out;
    unsigned int character;
    unsigned int how;
    unsigned int name;
    unsigned int mode;
    unsigned int register_name;
    int big;
    int back;
    int lines;
    int yanked;
    int goal_stays;
    int word_text;
    const CliVimCommand *command;
    CliVimCommand *command_out;
    CliVimFound *found;
    CliVimSpan *span;
    const CliVimSpan *span_read;
    VerbaLinea *err_msg;
    const unsigned short *units;
};

// the part `part` written again with `length` bytes of `text` in a cell of its own, and its old cell given back.
// Returns 1, or 0 where the cells cannot meet the text, with the part as it was (vim.c)
static int cli_vim_part_put(const CliVimCtx *args);
// the part's bytes copied out into `bytes_out` of `length` bytes, with their end. Returns how many it copied (vim.c)
static unsigned long long cli_vim_part_copy(const CliVimCtx *args);
// the part's bytes copied out whole, with their end, into a cell of the temporary tier that the caller gives back.
// Their count goes into `length_out`. Returns the cell, or EMBED_NULL where the cells cannot meet it (vim.c)
static char *cli_vim_part_alloc(const CliVimCtx *args);
// the place of the view `at`'s part `part` among the parts (vim.c)
static unsigned int cli_vim_part_of(const CliVimCtx *args);
// the view `at`'s mode set to `mode`, and the label to match (vim.c)
static void cli_vim_mode_set(const CliVimCtx *args);
// the label written again from the mode and the keys typed (vim.c)
static void cli_vim_label_settled(const CliVimCtx *args);
// the code point `character` written as UTF-8 into `bytes_out`, four bytes at max. Returns how many (vim.c)
static unsigned long long cli_vim_character_written(const CliVimCtx *args);
// the keys typed `length` bytes of `text`, read as a command, into `command_out` (vim.c)
static void cli_vim_parse(const CliVimCtx *args);
// how many lines the text read through the view `key` has (vim.c)
static unsigned long long cli_vim_lines(const CliVimCtx *args);
// the units of the line `line`, with their count into `length_out` (vim.c)
static const unsigned short *cli_vim_line(const CliVimCtx *args);
// the copy of a line's units that cli_vim_line took, given back to the view (vim.c)
static void cli_vim_line_end(const CliVimCtx *args);
// the character at `place`, CLI_VIM_LINE_END past its line's end (vim.c)
static unsigned int cli_vim_character_at(const CliVimCtx *args);
// the place a character on from `place`, across a line's end: 1 with it into `place_out`, or 0 at the text's end
// (vim.c)
static int cli_vim_forward(const CliVimCtx *args);
// the place a character back from `place`, across a line's end: 1 with it into `place_out`, or 0 at the text's start
// (vim.c)
static int cli_vim_backward(const CliVimCtx *args);
// a character's type: 0 for a blank or a line's end, 1 for a word's character and 2 for any other. With `big`, 1 is for
// every character but a blank (vim.c)
static unsigned int cli_vim_type(const CliVimCtx *args);
// a line's first character that is not blank, or its last character where all are (vim.c)
static unsigned long long cli_vim_first_character(const CliVimCtx *args);
// a line's last character (vim.c)
static unsigned long long cli_vim_last_col(const CliVimCtx *args);
// the place that Vim's cursor is at, the selection's head in visual mode (vim.c)
static Position cli_vim_head(const CliVimCtx *args);
// the cursor put at `place`, with the line and the column cut to the text, on a character outside insert mode. The code
// lets go the column that moves go back to, unless `goal_stays` (vim.c)
static void cli_vim_put(const CliVimCtx *args);
// where the motion `name` with `character`, counted `count` times where `counted`, goes from `from`, into `found`
// (vim.c)
static void cli_vim_motion(const CliVimCtx *args);
// the cursor or visual mode's head, moved by that motion (vim.c)
static void cli_vim_move_by(const CliVimCtx *args);
// the span the text object `how`, i or a, with the character `character` takes about `from`, `count` levels out for a
// bracket, into `span` (vim.c)
static void cli_vim_object(const CliVimCtx *args);
// the operator `name` applied to the span `span_read` with the register `register_name` (vim.c)
static void cli_vim_apply(const CliVimCtx *args);
// a command with an operator applied to its motion, its object or its lines (vim.c)
static void cli_vim_operate(const CliVimCtx *args);
// the text, `length` bytes of `text`, stored in the register `register_name`. Where `yanked` is 0, the register `"`
// takes it too, and a capital adds to its character's register (vim.c)
static void cli_vim_store(const CliVimCtx *args);
// insert mode entered at `place` (vim.c)
static void cli_vim_insert_at(const CliVimCtx *args);
// insert mode left, with the cursor a character back (vim.c)
static void cli_vim_insert_left(const CliVimCtx *args);
// the case of each character from `from` to `to`, turned (vim.c)
static void cli_vim_case_turned(const CliVimCtx *args);
// the `count` lines from `line`, joined (vim.c)
static void cli_vim_join(const CliVimCtx *args);
// a command run (vim.c)
static void cli_vim_command_run(const CliVimCtx *args);
// the search for `length` bytes of `text`, back where `back`, as a whole word where `word_text`, with the cursor put
// where it finds it (vim.c)
static void cli_vim_search(const CliVimCtx *args);
// the span that the selection takes, into `span`. That is whole lines in visual line mode, and from one end's character
// to the other's, both taken, in visual mode (vim.c)
static void cli_vim_visual_span(const CliVimCtx *args);
// the view's selection set to that span (vim.c)
static void cli_vim_chosen_drawn(const CliVimCtx *args);
// visual mode left, with the cursor at `place` (vim.c)
static void cli_vim_visual_left(const CliVimCtx *args);
// a command that acts on the selection, run (vim.c)
static void cli_vim_chosen_run(const CliVimCtx *args);

// the state's steps and the reading of the keys typed (vim.c)
typedef struct
{
    int (*part_put)(const CliVimCtx *args);
    unsigned long long (*part_copy)(const CliVimCtx *args);
    char *(*part_alloc)(const CliVimCtx *args);
    unsigned int (*part_of)(const CliVimCtx *args);
    void (*mode_set)(const CliVimCtx *args);
    void (*label_settled)(const CliVimCtx *args);
    unsigned long long (*character_written)(const CliVimCtx *args);
    void (*parse)(const CliVimCtx *args);
} CliVimNsInternal;
EMBED_TABLE_LAYOUT(CliVimNsInternal, part_put, part_copy, part_alloc, part_of, mode_set, label_settled,
                   character_written, parse);
EMBED_TABLE_STORAGE CliVimNsInternal cli_vim_internal EMBED_UNUSED = {
    .part_put = cli_vim_part_put,
    .part_copy = cli_vim_part_copy,
    .part_alloc = cli_vim_part_alloc,
    .part_of = cli_vim_part_of,
    .mode_set = cli_vim_mode_set,
    .label_settled = cli_vim_label_settled,
    .character_written = cli_vim_character_written,
    .parse = cli_vim_parse,
};

// the text as Vim reads it, the motions and the objects (vim.c)
typedef struct
{
    unsigned long long (*lines)(const CliVimCtx *args);
    const unsigned short *(*line)(const CliVimCtx *args);
    void (*line_end)(const CliVimCtx *args);
    unsigned int (*character_at)(const CliVimCtx *args);
    int (*forward)(const CliVimCtx *args);
    int (*backward)(const CliVimCtx *args);
    unsigned int (*type)(const CliVimCtx *args);
    unsigned long long (*first_character)(const CliVimCtx *args);
    unsigned long long (*last_col)(const CliVimCtx *args);
    Position (*head)(const CliVimCtx *args);
    void (*put)(const CliVimCtx *args);
    void (*motion)(const CliVimCtx *args);
    void (*move_by)(const CliVimCtx *args);
    void (*object)(const CliVimCtx *args);
} CliVimMotionsNsInternal;
EMBED_TABLE_LAYOUT(CliVimMotionsNsInternal, lines, line, line_end, character_at, forward, backward, type,
                   first_character, last_col, head, put, motion, move_by, object);
EMBED_TABLE_STORAGE CliVimMotionsNsInternal cli_vim_motions_internal EMBED_UNUSED = {
    .lines = cli_vim_lines,
    .line = cli_vim_line,
    .line_end = cli_vim_line_end,
    .character_at = cli_vim_character_at,
    .forward = cli_vim_forward,
    .backward = cli_vim_backward,
    .type = cli_vim_type,
    .first_character = cli_vim_first_character,
    .last_col = cli_vim_last_col,
    .head = cli_vim_head,
    .put = cli_vim_put,
    .motion = cli_vim_motion,
    .move_by = cli_vim_move_by,
    .object = cli_vim_object,
};

// the operators, the commands and visual mode (vim.c)
typedef struct
{
    void (*apply)(const CliVimCtx *args);
    void (*operate)(const CliVimCtx *args);
    void (*store)(const CliVimCtx *args);
    void (*insert_at)(const CliVimCtx *args);
    void (*insert_left)(const CliVimCtx *args);
    void (*case_turned)(const CliVimCtx *args);
    void (*join)(const CliVimCtx *args);
    void (*command_run)(const CliVimCtx *args);
    void (*search)(const CliVimCtx *args);
    void (*visual_span)(const CliVimCtx *args);
    void (*chosen_drawn)(const CliVimCtx *args);
    void (*visual_left)(const CliVimCtx *args);
    void (*chosen_run)(const CliVimCtx *args);
} CliVimCommandsNsInternal;
EMBED_TABLE_LAYOUT(CliVimCommandsNsInternal, apply, operate, store, insert_at, insert_left, case_turned, join,
                   command_run, search, visual_span, chosen_drawn, visual_left, chosen_run);
EMBED_TABLE_STORAGE CliVimCommandsNsInternal cli_vim_commands_internal EMBED_UNUSED = {
    .apply = cli_vim_apply,
    .operate = cli_vim_operate,
    .store = cli_vim_store,
    .insert_at = cli_vim_insert_at,
    .insert_left = cli_vim_insert_left,
    .case_turned = cli_vim_case_turned,
    .join = cli_vim_join,
    .command_run = cli_vim_command_run,
    .search = cli_vim_search,
    .visual_span = cli_vim_visual_span,
    .chosen_drawn = cli_vim_chosen_drawn,
    .visual_left = cli_vim_visual_left,
    .chosen_run = cli_vim_chosen_run,
};

static CliVimState s_cli_vim_state;

// each mode's label and its bytes; and the value the setting vim reads as on
static const char *const s_mode_label[4] = {"NORMAL", "INSERT", "VISUAL", "VISUAL LINE"};
static const unsigned long long s_mode_label_bytes[4] = {6ULL, 6ULL, 6ULL, 11ULL};
static const char s_setting_on[] = "true";

// the commands that change the text, which `.` does again, `y` among the operators aside
static const char s_changes[] = "dc><xXDCsSJ~rpPiaIAoO";

// the two cells taken once at their max, where they are not there, with the registers' parts each empty. 1, or 0 where
// the cells cannot meet them, with those taken given back
EMBED_INLINE int vim_begun(const CliVimCtx *args)
{
    (void)args;
    CliVimState *const state = &s_cli_vim_state;
    if (state->part != EMBED_NULL)
    {
        return 1;
    }
    state->part = g_platform_guard->movable_buf_alloc(CLI_VIM_PARTS * EMBED_SIZEOF(CliVimPart), g_vim_owner);
    state->view = g_platform_guard->movable_buf_alloc(CLI_VIM_VIEWS * EMBED_SIZEOF(CliVimView), g_vim_owner);
    if ((state->part == EMBED_NULL) || (state->view == EMBED_NULL))
    {
        (void)g_platform_guard->movable_buf_release(state->part, g_vim_owner);
        (void)g_platform_guard->movable_buf_release(state->view, g_vim_owner);
        state->part = EMBED_NULL;
        state->view = EMBED_NULL;
        return 0;
    }
    const CliVimPart empty = {EMBED_NULL, 0ULL};
    for (unsigned int at = 0u; at < CLI_VIM_REGISTERS; at += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(CliVimPart),
                                .src = &empty,
                                .bytes = EMBED_SIZEOF(CliVimPart)});
    }
    state->parts = CLI_VIM_REGISTERS;
    state->views = 0u;
    return 1;
}

static int cli_vim_part_put(const CliVimCtx *args)
{
    CliVimPart was;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * EMBED_SIZEOF(CliVimPart),
                            .dst = &was,
                            .bytes = EMBED_SIZEOF(CliVimPart)});
    // the call takes the text's new cell before it gives the old one back. Thus a refusal leaves the part as it was
    const CarcerMovableEntry *const cell =
        (args->length != 0ULL) ? g_platform_guard->movable_buf_alloc(args->length, g_vim_owner) : EMBED_NULL;
    if ((args->length != 0ULL) && (cell == EMBED_NULL))
    {
        return 0;
    }
    if (args->length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = args->text, .bytes = args->length});
    }
    (void)g_platform_guard->movable_buf_release(was.cell, g_vim_owner);
    const CliVimPart put = {cell, args->length};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * EMBED_SIZEOF(CliVimPart),
                            .src = &put,
                            .bytes = EMBED_SIZEOF(CliVimPart)});
    return 1;
}

static unsigned long long cli_vim_part_copy(const CliVimCtx *args)
{
    CliVimPart part;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * EMBED_SIZEOF(CliVimPart),
                            .dst = &part,
                            .bytes = EMBED_SIZEOF(CliVimPart)});
    const unsigned long long copied = (part.length < args->length) ? part.length : args->length - 1ULL;
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = part.cell, .offset = 0ULL, .dst = args->bytes_out, .bytes = copied});
    }
    args->bytes_out[copied] = '\0';
    return copied;
}

static char *cli_vim_part_alloc(const CliVimCtx *args)
{
    CliVimPart part;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)(args->part) * EMBED_SIZEOF(CliVimPart),
                            .dst = &part,
                            .bytes = EMBED_SIZEOF(CliVimPart)});
    char *const copy = g_platform_guard->temporary_buf_alloc(part.length + 1ULL, g_vim_owner);
    if (copy == EMBED_NULL)
    {
        *args->length_out = 0ULL;
        return EMBED_NULL;
    }
    if (part.length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = part.cell, .offset = 0ULL, .dst = copy, .bytes = part.length});
    }
    copy[part.length] = '\0';
    *args->length_out = part.length;
    return copy;
}

static unsigned int cli_vim_part_of(const CliVimCtx *args)
{
    return CLI_VIM_REGISTERS + (args->at * CLI_VIM_VIEW_PARTS) + args->part;
}

static void cli_vim_label_settled(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    // the keys typed copied out, at max CLI_VIM_TYPED_MAX bytes, and the label positioned in the call's own bytes
    char typed[CLI_VIM_TYPED_MAX + 8ULL];
    const unsigned long long typed_length =
        EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx,
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TYPED),
                   .bytes_out = typed, .length = EMBED_SIZEOF(typed));
    char label[CLI_VIM_LABEL_MAX];
    VerbaLinea line = {label, EMBED_SIZEOF(label), 0ULL};
    if (view.on)
    {
        mmgr_line_put(&line, s_mode_label[view.mode]);
        if (typed_length != 0ULL)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put_n(&line, typed, typed_length);
        }
    }
    const unsigned long long written = mmgr_line_finish(&line);
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part =
                         EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LABEL),
                     .text = label, .length = written);
}

static void cli_vim_mode_set(const CliVimCtx *args)
{
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, mode),
        .src = &(unsigned int){args->mode},
        .bytes = EMBED_SIZEOF(unsigned int)});
    EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
}

// whether the key's own name `text` is `required`
EMBED_INLINE int vim_named(const CliVimCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = args->required, .cap = NAME_MAX_LEN});
}

// whether the key's name `text` starts with `required`
EMBED_INLINE int vim_starts(const CliVimCtx *args)
{
    return cellul.starts(&(CatenaFinitaCfg){.src = args->text, .other = args->required, .cap = NAME_MAX_LEN});
}

// the order of the key `key` against the view `at`'s: below 0 before it, 0 the same, above 0 after it
EMBED_INLINE int vim_key_compared(const CliVimCtx *args)
{
    char own[NAME_MAX_LEN];
    const unsigned long long length =
        EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .bytes_out = own, .length = EMBED_SIZEOF(own),
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_KEY));
    const unsigned long long key_length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = NAME_MAX_LEN});
    const unsigned long long shorter = (key_length < length) ? key_length : length;
    const long long compared =
        (shorter != 0ULL) ? (long long)memor.cmp(&(MemoriaCfg){.src = args->key, .other = own, .bytes = shorter}) : 0LL;
    if (compared != 0LL)
    {
        return (compared < 0LL) ? -1 : 1;
    }
    if (key_length == length)
    {
        return 0;
    }
    return (key_length < length) ? -1 : 1;
}

// the view under `key` among the views, by a binary search in the order of their keys. 1 with its place into
// `length_out`, or 0 with the place it would be at
EMBED_INLINE int vim_view_found(const CliVimCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = s_cli_vim_state.views;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(vim_key_compared, CliVimCtx, .key = args->key, .at = middle) > 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    *args->length_out = low;
    return (low < s_cli_vim_state.views) && (EMBED_CALL(vim_key_compared, CliVimCtx, .key = args->key, .at = low) == 0);
}

// a view under `key` put among the views at `at`, with the views after it one record down. Its parts are empty, and go
// among the parts the same way. The call writes its key, sets Vim's keys `on`, and sets normal mode. 1, or 0 where the
// views are at their max, with the views as they were
EMBED_INLINE int vim_view_added(const CliVimCtx *args)
{
    CliVimState *const state = &s_cli_vim_state;
    if (state->views == CLI_VIM_VIEWS)
    {
        return 0;
    }
    for (unsigned int from = state->views; from > args->at; from -= 1u)
    {
        CliVimView moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = (unsigned long long)(from - 1u) * EMBED_SIZEOF(CliVimView),
                                .dst = &moved,
                                .bytes = EMBED_SIZEOF(CliVimView)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = (unsigned long long)from * EMBED_SIZEOF(CliVimView),
                                .src = &moved,
                                .bytes = EMBED_SIZEOF(CliVimView)});
    }
    const CliVimView added = {.on = args->on};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .src = &added,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const unsigned int first = CLI_VIM_REGISTERS + (args->at * CLI_VIM_VIEW_PARTS);
    for (unsigned int from = state->parts; from > first; from -= 1u)
    {
        CliVimPart moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                                .offset = (unsigned long long)(from - 1u) * EMBED_SIZEOF(CliVimPart),
                                .dst = &moved,
                                .bytes = EMBED_SIZEOF(CliVimPart)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_cli_vim_state.part,
            .offset = (unsigned long long)(from - 1u + CLI_VIM_VIEW_PARTS) * EMBED_SIZEOF(CliVimPart),
            .src = &moved,
            .bytes = EMBED_SIZEOF(CliVimPart)});
    }
    const CliVimPart empty = {EMBED_NULL, 0ULL};
    for (unsigned int each = 0u; each < CLI_VIM_VIEW_PARTS; each += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                                .offset = (unsigned long long)(first + each) * EMBED_SIZEOF(CliVimPart),
                                .src = &empty,
                                .bytes = EMBED_SIZEOF(CliVimPart)});
    }
    state->views += 1u;
    state->parts += CLI_VIM_VIEW_PARTS;
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_KEY),
                     .text = args->key,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = NAME_MAX_LEN}));
    EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
    return 1;
}

// the view `at` taken out of the views, its parts emptied first, the views and the parts after it moved up
EMBED_INLINE void vim_view_removed(const CliVimCtx *args)
{
    CliVimState *const state = &s_cli_vim_state;
    for (unsigned int each = 0u; each < CLI_VIM_VIEW_PARTS; each += 1u)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                         .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = each),
                         .text = "", .length = 0ULL);
    }
    const unsigned int first = CLI_VIM_REGISTERS + (args->at * CLI_VIM_VIEW_PARTS);
    for (unsigned int from = args->at + 1u; from < state->views; from += 1u)
    {
        CliVimView moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = (unsigned long long)from * EMBED_SIZEOF(CliVimView),
                                .dst = &moved,
                                .bytes = EMBED_SIZEOF(CliVimView)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = (unsigned long long)(from - 1u) * EMBED_SIZEOF(CliVimView),
                                .src = &moved,
                                .bytes = EMBED_SIZEOF(CliVimView)});
    }
    for (unsigned int from = first + CLI_VIM_VIEW_PARTS; from < state->parts; from += 1u)
    {
        CliVimPart moved;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                                .offset = (unsigned long long)from * EMBED_SIZEOF(CliVimPart),
                                .dst = &moved,
                                .bytes = EMBED_SIZEOF(CliVimPart)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                                .offset = (unsigned long long)(from - CLI_VIM_VIEW_PARTS) * EMBED_SIZEOF(CliVimPart),
                                .src = &moved,
                                .bytes = EMBED_SIZEOF(CliVimPart)});
    }
    state->views -= 1u;
    state->parts -= CLI_VIM_VIEW_PARTS;
}

// the view `at` set back to normal mode with Vim's keys `on`. The call lets go of the typed keys, the prompt, and the
// change in progress
EMBED_INLINE void vim_view_reset(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    view.on = args->on;
    view.prompt_open = 0;
    view.goal_set = 0;
    view.taking = 0;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .src = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part =
                         EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TYPED),
                     .text = "", .length = 0ULL);
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part =
                         EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_PROMPT),
                     .text = "", .length = 0ULL);
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_NORMAL);
}

// the view under `key` with Vim's keys on. 1 with its place into `length_out`, and a view that the setting turns on
// goes among the views as it first comes. Or 0 where its keys are off
EMBED_INLINE int vim_view_on(const CliVimCtx *args)
{
    unsigned long long place = 0ULL;
    if ((args->key == EMBED_NULL) || !EMBED_CALL(vim_begun, CliVimCtx, .at = 0u))
    {
        return 0;
    }
    // the place is among the views, or where the call puts one, fewer than an unsigned int counts
    if (!EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place) &&
        (!s_cli_vim_state.on ||
         !EMBED_CALL(vim_view_added, CliVimCtx, .key = args->key, .at = (unsigned int)place, .on = 1)))
    {
        return 0;
    }
    *args->length_out = place;
    // the place is among the views, fewer than an unsigned int counts
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)((unsigned int)place) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    return view.on;
}

// `length` bytes of `text` put after the part `part`'s bytes, joined in a cell of the call's own: 1, or 0 where the
// cells cannot meet it
EMBED_INLINE int vim_part_added(const CliVimCtx *args)
{
    CliVimPart part = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)args->part * EMBED_SIZEOF(part),
                            .dst = &part,
                            .bytes = EMBED_SIZEOF(part)});
    const unsigned long long length = part.length;
    char *const joined = g_platform_guard->temporary_buf_alloc(length + args->length + 1ULL, g_vim_owner);
    if (joined == EMBED_NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = args->part, .bytes_out = joined,
                     .length = length + 1ULL);
    if (args->length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = joined + length, .src = args->text, .bytes = args->length});
    }
    const int put = EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = args->part, .text = joined,
                               .length = length + args->length);
    g_platform_guard->buf_release(joined, g_vim_owner);
    return put;
}

// the part `part` of the view `at` written as its part `how`'s bytes, copied out of the cell first
EMBED_INLINE void vim_part_copied(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    char *const from =
        EMBED_CALL(cli_vim_internal.part_alloc, CliVimCtx, .length_out = &length,
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = args->how));
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                     .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = args->part),
                     .text = (from != EMBED_NULL) ? from : "", .length = length);
    g_platform_guard->buf_release(from, g_vim_owner);
}

// whether the command `name` changes the text, so that `.` does it again
EMBED_INLINE int vim_changes(const CliVimCtx *args)
{
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_changes) - 1u; at += 1u)
    {
        // a byte of the commands' text is a character of the basic Latin
        if ((unsigned int)(unsigned char)s_changes[at] == args->name)
        {
            return 1;
        }
    }
    return 0;
}

// whether the command `name` is an operator
EMBED_INLINE int vim_operator(const CliVimCtx *args)
{
    return (args->name == 'd') || (args->name == 'c') || (args->name == 'y') || (args->name == '>') ||
           (args->name == '<');
}

// the parsed command run on the view `at`, with its keys kept as the typed keys. The call keeps them for `.` where the
// command changes the text, and `.` is not the one that runs it again. The change ends where the command leaves a mode
// other than insert
EMBED_INLINE void vim_run(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const CliVimCommand *const command = args->command;
    const int changes = !view.replaying && !command->chosen && (command->name != 'y') &&
                        EMBED_CALL(vim_changes, CliVimCtx, .name = command->name);
    if (changes)
    {
        EMBED_CALL(vim_part_copied, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TAKING_KEYS,
                   .how = CLI_VIM_PART_TYPED);
        (void)EMBED_CALL(
            cli_vim_internal.part_put, CliVimCtx,
            .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TAKING_INSERT),
            .text = "", .length = 0ULL);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, taking),
            .src = &(int){1},
            .bytes = EMBED_SIZEOF(int)});
    }
    if (command->chosen || ((command->object_type != 0u) && (command->name == 0u)))
    {
        EMBED_CALL(cli_vim_commands_internal.chosen_run, CliVimCtx, .at = args->at, .key = args->key,
                   .command = command, .err_msg = args->err_msg);
    }
    else if ((command->motion != 0u) && (command->name == 0u))
    {
        EMBED_CALL(cli_vim_motions_internal.move_by, CliVimCtx, .at = args->at, .key = args->key,
                   .name = command->motion, .character = command->character, .count = command->count,
                   .counted = command->counted);
    }
    else if (EMBED_CALL(vim_operator, CliVimCtx, .name = command->name))
    {
        EMBED_CALL(cli_vim_commands_internal.operate, CliVimCtx, .at = args->at, .key = args->key, .command = command,
                   .err_msg = args->err_msg);
    }
    else
    {
        EMBED_CALL(cli_vim_commands_internal.command_run, CliVimCtx, .at = args->at, .key = args->key,
                   .command = command, .err_msg = args->err_msg);
    }
    // the call reads the view again after the command, which can change its mode or end the change
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    if (changes && view.taking && (view.mode != CLI_VIM_INSERT))
    {
        EMBED_CALL(vim_part_copied, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_KEYS,
                   .how = CLI_VIM_PART_TAKING_KEYS);
        EMBED_CALL(vim_part_copied, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_INSERT,
                   .how = CLI_VIM_PART_TAKING_INSERT);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_cli_vim_state.view,
            .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, taking),
            .src = &(int){0},
            .bytes = EMBED_SIZEOF(int)});
    }
}

// the input, `length` bytes of `text` taken in insert mode, played into the view as the reader typed it. A key between
// CLI_VIM_KEY_OPEN and CLI_VIM_KEY_CLOSE goes as a key, and the rest as text
EMBED_INLINE void vim_played(const CliVimCtx *args)
{
    const char *const text = args->text;
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        const int keyed = text[at] == CLI_VIM_KEY_OPEN;
        const unsigned long long start = keyed ? at + 1ULL : at;
        // the mark that closes a key, or opens the next one, else the end of the text
        const char *const ended =
            (const char *)memor.chr(&(MemoriaCfg){.src = text + start,
                                                  .bytes = (args->length > start) ? (args->length - start) : 0ULL,
                                                  .val = (embed_u8)(keyed ? CLI_VIM_KEY_CLOSE : CLI_VIM_KEY_OPEN)});
        const unsigned long long end = (ended != EMBED_NULL) ? (unsigned long long)(ended - text) : args->length;
        char name[NAME_MAX_LEN];
        VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put_n(&named, keyed ? text + start : "", keyed ? end - start : 0ULL);
        (void)mmgr_line_finish(&named);
        const ViewInput input = {
            .type = keyed ? EDITOR_VIEW_KEY : VIEW_TEXT, .name = name, .text = text + start, .length = end - start};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &input,
                         .err_msg = args->err_msg);
        at = keyed ? end + 1ULL : end;
    }
}

// `.`: the last change's keys read again and run. While `.` runs them again, the call keeps nothing. Where they leave
// insert mode, the call plays the input typed after them and leaves insert mode
EMBED_INLINE void vim_repeated(const CliVimCtx *args)
{
    const unsigned int keys_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_KEYS);
    const unsigned int insert_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_LAST_INSERT);
    CliVimPart keys_read = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)keys_part * EMBED_SIZEOF(keys_read),
                            .dst = &keys_read,
                            .bytes = EMBED_SIZEOF(keys_read)});
    const unsigned long long keys_length = keys_read.length;
    CliVimPart insert_read = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)insert_part * EMBED_SIZEOF(insert_read),
                            .dst = &insert_read,
                            .bytes = EMBED_SIZEOF(insert_read)});
    const unsigned long long insert_length = insert_read.length;
    if (keys_length == 0ULL)
    {
        return;
    }
    // the keys and the input copied out of the text cell, side by side, which the run writes anew
    char *const copied = g_platform_guard->temporary_buf_alloc(keys_length + insert_length + 2ULL, g_vim_owner);
    if (copied == EMBED_NULL)
    {
        return;
    }
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = keys_part, .bytes_out = copied,
                     .length = keys_length + 1ULL);
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = insert_part, .bytes_out = copied + keys_length,
                     .length = insert_length + 1ULL);
    CliVimCommand command;
    EMBED_CALL(cli_vim_internal.parse, CliVimCtx, .at = args->at, .text = copied, .length = keys_length,
               .command_out = &command);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, replaying),
        .src = &(int){1},
        .bytes = EMBED_SIZEOF(int)});
    if (command.status == CLI_VIM_PARSE_WHOLE)
    {
        EMBED_CALL(vim_run, CliVimCtx, .at = args->at, .key = args->key, .command = &command, .err_msg = args->err_msg);
    }
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    if (view.mode == CLI_VIM_INSERT)
    {
        EMBED_CALL(vim_played, CliVimCtx, .key = args->key, .text = copied + keys_length, .length = insert_length,
                   .err_msg = args->err_msg);
        EMBED_CALL(cli_vim_commands_internal.insert_left, CliVimCtx, .at = args->at, .key = args->key);
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, replaying),
        .src = &(int){0},
        .bytes = EMBED_SIZEOF(int)});
    g_platform_guard->buf_release(copied, g_vim_owner);
}

static unsigned long long cli_vim_character_written(const CliVimCtx *args)
{
    char *const bytes = args->bytes_out;
    const unsigned int character = args->character;
    // each byte written is a code point's bits under its marks, which a byte carries
    if (character < 0x80u)
    {
        bytes[0] = (char)character;
        return 1ULL;
    }
    if (character < 0x800u)
    {
        bytes[0] = (char)(0xc0u | (character >> 6u));
        bytes[1] = (char)(0x80u | (character & 0x3fu));
        return 2ULL;
    }
    if (character < 0x10000u)
    {
        bytes[0] = (char)(0xe0u | (character >> 12u));
        bytes[1] = (char)(0x80u | ((character >> 6u) & 0x3fu));
        bytes[2] = (char)(0x80u | (character & 0x3fu));
        return 3ULL;
    }
    bytes[0] = (char)(0xf0u | (character >> 18u));
    bytes[1] = (char)(0x80u | ((character >> 12u) & 0x3fu));
    bytes[2] = (char)(0x80u | ((character >> 6u) & 0x3fu));
    bytes[3] = (char)(0x80u | (character & 0x3fu));
    return 4ULL;
}

// the token `character` taken by the view `at`. Escape lets the typed keys go and ends visual mode. Another token goes
// after the typed keys, which run as a command once they are whole, and go where they are none
EMBED_INLINE void vim_taken(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const unsigned int typed_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_TYPED);
    if (args->character == CLI_VIM_ESCAPE)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
        if ((view.mode == CLI_VIM_VISUAL) || (view.mode == CLI_VIM_LINE))
        {
            EMBED_CALL(cli_vim_commands_internal.visual_left, CliVimCtx, .at = args->at, .key = args->key,
                       .place = view.visual_head);
        }
        EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
        return;
    }
    CliVimPart part_next = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                            .offset = (unsigned long long)typed_part * EMBED_SIZEOF(part_next),
                            .dst = &part_next,
                            .bytes = EMBED_SIZEOF(part_next)});
    if (part_next.length + 4ULL > CLI_VIM_TYPED_MAX)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
    }
    char bytes[4];
    const unsigned long long length =
        EMBED_CALL(cli_vim_internal.character_written, CliVimCtx, .character = args->character, .bytes_out = bytes);
    (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = typed_part, .text = bytes, .length = length);
    CliVimCommand command;
    char typed[CLI_VIM_TYPED_MAX + 8ULL];
    const unsigned long long typed_length = EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = typed_part,
                                                       .bytes_out = typed, .length = EMBED_SIZEOF(typed));
    EMBED_CALL(cli_vim_internal.parse, CliVimCtx, .at = args->at, .text = typed, .length = typed_length,
               .command_out = &command);
    if (command.status == CLI_VIM_PARSE_WAIT)
    {
        EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
        return;
    }
    if ((command.status == CLI_VIM_PARSE_WHOLE) && (command.name == '.'))
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
        EMBED_CALL(vim_repeated, CliVimCtx, .at = args->at, .key = args->key, .err_msg = args->err_msg);
    }
    else if (command.status == CLI_VIM_PARSE_WHOLE)
    {
        EMBED_CALL(vim_run, CliVimCtx, .at = args->at, .key = args->key, .command = &command, .err_msg = args->err_msg);
    }
    // the keys typed let go once a command ran or none is to come
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = typed_part, .text = "", .length = 0ULL);
    EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = args->at);
}

// the token that a key's own name `text` reads as, a chord with Ctrl where `on`. 0 for a key that the typed text
// carries or that does nothing, and CLI_VIM_LINE_END for a key that is the view's
EMBED_INLINE unsigned int vim_token(const CliVimCtx *args)
{
    static const struct
    {
        const char *name;
        unsigned int token;
    } s_keys[] = {{"Escape", CLI_VIM_ESCAPE},
                  {"Left", 'h'},
                  {"Right", 'l'},
                  {"Up", 'k'},
                  {"Down", 'j'},
                  {"Home", '0'},
                  {"End", '$'},
                  {"Delete", 'x'},
                  {"Enter", 'j'},
                  {"Tab", 0u},
                  {"Backspace", 0u},
                  {"Space", 0u}};
    static const struct
    {
        const char *name;
        unsigned int token;
    } s_chords[] = {{"[", CLI_VIM_ESCAPE}, {"R", CLI_VIM_REDO}, {"D", CLI_VIM_DOWN}, {"U", CLI_VIM_UP}};
    if (args->on)
    {
        for (unsigned int at = 0u; at < EMBED_SIZEOF(s_chords) / EMBED_SIZEOF(s_chords[0]); at += 1u)
        {
            if (EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = s_chords[at].name))
            {
                return s_chords[at].token;
            }
        }
        return CLI_VIM_LINE_END;
    }
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_keys) / EMBED_SIZEOF(s_keys[0]); at += 1u)
    {
        if (EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = s_keys[at].name))
        {
            return s_keys[at].token;
        }
    }
    // a key of one character types it, and the text carries it
    return (cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = NAME_MAX_LEN}) == 1ULL) ? 0u : CLI_VIM_LINE_END;
}

// a key while the prompt is open on the view `at`. Escape closes it, and Enter closes it and searches for its text.
// Backspace takes its last character out, and every other key does nothing
EMBED_INLINE void vim_prompt_key(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const unsigned int prompt_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_PROMPT);
    // the prompt's text copied out of the cell for the call
    unsigned long long length = 0ULL;
    char *const prompt = EMBED_CALL(cli_vim_internal.part_alloc, CliVimCtx, .part = prompt_part, .length_out = &length);
    if (prompt == EMBED_NULL)
    {
        return;
    }
    if (EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = "Backspace"))
    {
        unsigned long long cut = length;
        while ((cut > 0ULL) && ((((unsigned char)prompt[cut - 1ULL]) & 0xc0u) == 0x80u))
        {
            cut -= 1ULL;
        }
        cut -= (cut > 0ULL) ? 1ULL : 0ULL;
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = prompt_part, .text = prompt, .length = cut);
        g_platform_guard->buf_release(prompt, g_vim_owner);
        return;
    }
    const int entered = EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = "Enter");
    if (!entered && !EMBED_CALL(vim_named, CliVimCtx, .text = args->text, .required = "Escape"))
    {
        g_platform_guard->buf_release(prompt, g_vim_owner);
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, prompt_open),
        .src = &(int){0},
        .bytes = EMBED_SIZEOF(int)});
    if (entered && (length != 0ULL))
    {
        EMBED_CALL(cli_vim_commands_internal.search, CliVimCtx, .at = args->at, .key = args->key, .text = prompt,
                   .length = length, .back = view.prompt_back, .word_text = 0);
    }
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = prompt_part, .text = "", .length = 0ULL);
    g_platform_guard->buf_release(prompt, g_vim_owner);
}

void cli_vim_begin(const CliVimCfg *args)
{
    char value_text[16];
    const char *const value = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = "vim", .out = value_text, .capacity = EMBED_SIZEOF(value_text)});
    s_cli_vim_state.on =
        (value != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = value, .other = s_setting_on, .cap = 8u});
}

void cli_vim_set(const CliVimCfg *args)
{
    if (!EMBED_CALL(vim_begun, CliVimCtx, .at = 0u))
    {
        return;
    }
    if (args->key == EMBED_NULL)
    {
        s_cli_vim_state.on = args->on;
        for (unsigned int at = 0u; at < s_cli_vim_state.views; at += 1u)
        {
            EMBED_CALL(vim_view_reset, CliVimCtx, .at = at, .on = args->on);
        }
        return;
    }
    unsigned long long place = 0ULL;
    // the place is among the views, or where the call puts one, fewer than an unsigned int counts
    if (!EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place) &&
        !EMBED_CALL(vim_view_added, CliVimCtx, .key = args->key, .at = (unsigned int)place, .on = args->on))
    {
        return;
    }
    EMBED_CALL(vim_view_reset, CliVimCtx, .at = (unsigned int)place, .on = args->on);
}

void cli_vim_close(const CliVimCfg *args)
{
    unsigned long long place = 0ULL;
    if ((args->key == EMBED_NULL) || (s_cli_vim_state.part == EMBED_NULL) ||
        !EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place))
    {
        return;
    }
    // the place is among the views, fewer than an unsigned int counts
    EMBED_CALL(vim_view_removed, CliVimCtx, .at = (unsigned int)place);
}

int cli_vim_key(const CliVimCfg *args)
{
    unsigned long long place = 0ULL;
    if (!EMBED_CALL(vim_view_on, CliVimCtx, .key = args->key, .length_out = &place))
    {
        return 0;
    }
    // the place is among the views, fewer than an unsigned int counts
    const unsigned int at = (unsigned int)place;
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    // the modifier keys read off the key's name, Mod and Ctrl the same
    const char *name = args->name;
    int chord = 0;
    int alt = 0;
    for (int reading = 1; reading;)
    {
        if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Mod+"))
        {
            chord = 1;
            name += 4;
        }
        else if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Ctrl+"))
        {
            chord = 1;
            name += 5;
        }
        else if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Alt+"))
        {
            alt = 1;
            name += 4;
        }
        else if (EMBED_CALL(vim_starts, CliVimCtx, .text = name, .required = "Shift+"))
        {
            name += 6;
        }
        else
        {
            reading = 0;
        }
    }
    if (view.mode == CLI_VIM_INSERT)
    {
        const int leaves = !alt && ((!chord && EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Escape")) ||
                                    (chord && EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "[")));
        if (leaves)
        {
            EMBED_CALL(cli_vim_commands_internal.insert_left, CliVimCtx, .at = at, .key = args->key);
            EMBED_CALL(cli_vim_internal.label_settled, CliVimCtx, .at = at);
            return 1;
        }
        const int edits = !chord && !alt &&
                          (EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Enter") ||
                           EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Backspace") ||
                           EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Delete") ||
                           EMBED_CALL(vim_named, CliVimCtx, .text = name, .required = "Tab"));
        if (edits && view.taking && !view.replaying)
        {
            const unsigned int taking =
                EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_TAKING_INSERT);
            const char open = CLI_VIM_KEY_OPEN;
            const char close = CLI_VIM_KEY_CLOSE;
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = taking, .text = &open, .length = 1ULL);
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = taking, .text = name,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN}));
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = taking, .text = &close, .length = 1ULL);
        }
        return 0;
    }
    if (view.prompt_open)
    {
        EMBED_CALL(vim_prompt_key, CliVimCtx, .at = at, .key = args->key, .text = name);
        return 1;
    }
    if (alt)
    {
        return 0;
    }
    const unsigned int token = EMBED_CALL(vim_token, CliVimCtx, .text = name, .on = chord);
    if (token == CLI_VIM_LINE_END)
    {
        return 0;
    }
    if (token != 0u)
    {
        EMBED_CALL(vim_taken, CliVimCtx, .at = at, .key = args->key, .character = token, .err_msg = args->err_msg);
    }
    return 1;
}

int cli_vim_text(const CliVimCfg *args)
{
    unsigned long long place = 0ULL;
    if (!EMBED_CALL(vim_view_on, CliVimCtx, .key = args->key, .length_out = &place))
    {
        return 0;
    }
    // the place is among the views, fewer than an unsigned int counts
    const unsigned int at = (unsigned int)place;
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    if (view.mode == CLI_VIM_INSERT)
    {
        if (view.taking && !view.replaying)
        {
            (void)EMBED_CALL(
                vim_part_added, CliVimCtx,
                .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_TAKING_INSERT),
                .text = args->text, .length = args->length);
        }
        return 0;
    }
    const unsigned int prompt_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_PROMPT);
    // each character a token. What follows a character that opens insert mode or the prompt goes into the view or the
    // prompt. The call reads the view again after each token
    for (unsigned long long read = 0ULL; read < args->length;)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(CliVimView),
                                .dst = &view,
                                .bytes = EMBED_SIZEOF(CliVimView)});
        if (view.prompt_open)
        {
            (void)EMBED_CALL(vim_part_added, CliVimCtx, .part = prompt_part, .text = args->text + read,
                             .length = args->length - read);
            break;
        }
        if (view.mode == CLI_VIM_INSERT)
        {
            const ViewInput rest = {.type = VIEW_TEXT, .text = args->text + read, .length = args->length - read};
            (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &rest,
                             .err_msg = args->err_msg);
            break;
        }
        unsigned long long bytes = 0ULL;
        const unsigned int character = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->text,
                                                  .size = args->length, .at = read, .length = &bytes);
        read += (bytes != 0ULL) ? bytes : 1ULL;
        EMBED_CALL(vim_taken, CliVimCtx, .at = at, .key = args->key, .character = character, .err_msg = args->err_msg);
    }
    return 1;
}

const CliVimShape *cli_vim_shape(const CliVimCfg *args)
{
    CliVimState *const state = &s_cli_vim_state;
    state->shape = (CliVimShape){0, CLI_VIM_NORMAL, 0, "", 0ULL, 0, 0, "", 0ULL};
    unsigned long long place = 0ULL;
    if ((args->key == EMBED_NULL) || (state->part == EMBED_NULL) ||
        !EMBED_CALL(vim_view_found, CliVimCtx, .key = args->key, .length_out = &place))
    {
        // a view not yet among the views takes the setting, in normal mode
        state->shape.on = (args->key != EMBED_NULL) && state->on;
        state->shape.block = state->shape.on;
        state->shape.label = state->shape.on ? s_mode_label[CLI_VIM_NORMAL] : "";
        state->shape.label_length = state->shape.on ? s_mode_label_bytes[CLI_VIM_NORMAL] : 0ULL;
        return &state->shape;
    }
    // the place is among the views, fewer than an unsigned int counts
    const unsigned int at = (unsigned int)place;
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    if (!view.on)
    {
        return &state->shape;
    }
    // the label and the prompt copied out of the text cell into the state's own bytes, which the shape points into
    state->shape.on = 1;
    state->shape.mode = view.mode;
    state->shape.block = view.mode != CLI_VIM_INSERT;
    state->shape.label_length =
        EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .bytes_out = state->label_text,
                   .length = EMBED_SIZEOF(state->label_text),
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_LABEL));
    state->shape.label = state->label_text;
    state->shape.prompt_open = view.prompt_open;
    state->shape.prompt_back = view.prompt_back;
    state->shape.prompt_length =
        EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .bytes_out = state->prompt_text,
                   .length = EMBED_SIZEOF(state->prompt_text),
                   .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = at, .part = CLI_VIM_PART_PROMPT));
    state->shape.prompt = state->prompt_text;
    return &state->shape;
}

// The typed keys of a command, read as one. That is "x and its register, a count, the operator or the
// command, and a second count after an operator. Also the motion with the character that f F t T take, and the text
// object after i or a. Then an operator doubled for whole lines, r and its character, and gg. A command that is not
// whole yet waits, and keys that make no command go

// the motions and the commands a command starts with, as their tokens
static const unsigned int s_motions[] = {'h', 'j', 'k', 'l', 'w', 'W', 'b', 'B', 'e', 'E',          '0',       '^',
                                         '$', 'G', ';', ',', '%', '{', '}', 'n', 'N', CLI_VIM_DOWN, CLI_VIM_UP};
static const unsigned int s_commands[] = {'x', 'X', 'D', 'C', 'Y', 's', 'S', 'J', '~', 'p', 'P', 'u', CLI_VIM_REDO,
                                          '.', 'i', 'a', 'I', 'A', 'o', 'O', 'v', 'V', '/', '?', '*', '#'};
// the commands that act on visual mode's selection besides the operators
static const unsigned int s_chosen[] = {'~', 'J', 'p', 'P', 'x', 's', 'o'};

// The tokens read: the code points of the keys typed, how many, and where the reading is
typedef struct
{
    unsigned int token[CLI_VIM_TYPED_MAX];
    unsigned int count;
    unsigned int at;
} VimTokens;

typedef struct
{
    VimTokens *tokens;
    unsigned int character;
    const unsigned int *among;
    unsigned int among_count;
    CliVimCommand *command_out;
} VimParseCtx;

// whether `character` is among the `among_count` tokens of `among`
EMBED_INLINE int parse_among(const VimParseCtx *args)
{
    for (unsigned int at = 0u; at < args->among_count; at += 1u)
    {
        if (args->among[at] == args->character)
        {
            return 1;
        }
    }
    return 0;
}

// whether `character` is an operator
EMBED_INLINE int parse_operator(const VimParseCtx *args)
{
    return (args->character == 'd') || (args->character == 'c') || (args->character == 'y') ||
           (args->character == '>') || (args->character == '<');
}

// a count read where the tokens are, with its digits taken. A 0 first is no count. The count, 0 where none is
EMBED_INLINE unsigned long long parse_count(const VimParseCtx *args)
{
    VimTokens *const tokens = args->tokens;
    unsigned long long count = 0ULL;
    // Explicit cast reads the byte as its code point
    while ((tokens->at < tokens->count) &&
           ((tokens->token[tokens->at] < 0x80u) &&
            ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)tokens->token[tokens->at]})) &&
           ((count != 0ULL) || (tokens->token[tokens->at] != '0')))
    {
        count = (count * 10ULL) + (unsigned long long)(tokens->token[tokens->at] - '0');
        tokens->at += 1u;
    }
    return count;
}

// the motion `character` read into `command_out`, the character after it taken: CLI_VIM_PARSE_WHOLE, CLI_VIM_PARSE_WAIT
// where it waits for that character, or CLI_VIM_PARSE_NONE where `character` is no motion
EMBED_INLINE unsigned int parse_motion(const VimParseCtx *args)
{
    VimTokens *const tokens = args->tokens;
    CliVimCommand *const command = args->command_out;
    if (args->character == 'g')
    {
        if (tokens->at >= tokens->count)
        {
            return CLI_VIM_PARSE_WAIT;
        }
        const unsigned int next = tokens->token[tokens->at];
        tokens->at += 1u;
        command->motion = (next == 'g') ? CLI_VIM_TOP : 0u;
        return (next == 'g') ? CLI_VIM_PARSE_WHOLE : CLI_VIM_PARSE_NONE;
    }
    if ((args->character == 'f') || (args->character == 'F') || (args->character == 't') || (args->character == 'T'))
    {
        if (tokens->at >= tokens->count)
        {
            return CLI_VIM_PARSE_WAIT;
        }
        command->motion = args->character;
        command->character = tokens->token[tokens->at];
        tokens->at += 1u;
        return CLI_VIM_PARSE_WHOLE;
    }
    if (EMBED_CALL(parse_among, VimParseCtx, .character = args->character, .among = s_motions,
                   .among_count = EMBED_SIZEOF(s_motions) / EMBED_SIZEOF(s_motions[0])))
    {
        command->motion = args->character;
        return CLI_VIM_PARSE_WHOLE;
    }
    return CLI_VIM_PARSE_NONE;
}

// the keys after an operator `character` read: a second count, then the operator again for whole lines, a text object
// or a motion, the counts multiplied
EMBED_INLINE void parse_operated(const VimParseCtx *args)
{
    VimTokens *const tokens = args->tokens;
    CliVimCommand *const command = args->command_out;
    command->name = args->character;
    const unsigned long long inner = EMBED_CALL(parse_count, VimParseCtx, .tokens = tokens);
    if (tokens->at >= tokens->count)
    {
        command->status = CLI_VIM_PARSE_WAIT;
        return;
    }
    if (command->counted || (inner != 0ULL))
    {
        command->count = (command->counted ? command->count : 1ULL) * ((inner != 0ULL) ? inner : 1ULL);
        command->counted = 1;
    }
    const unsigned int target = tokens->token[tokens->at];
    tokens->at += 1u;
    if (target == args->character)
    {
        command->lines = 1;
        command->status = CLI_VIM_PARSE_WHOLE;
        return;
    }
    if ((target == 'i') || (target == 'a'))
    {
        if (tokens->at >= tokens->count)
        {
            command->status = CLI_VIM_PARSE_WAIT;
            return;
        }
        command->object_type = target;
        command->object_of = tokens->token[tokens->at];
        tokens->at += 1u;
        command->status = CLI_VIM_PARSE_WHOLE;
        return;
    }
    command->status =
        EMBED_CALL(parse_motion, VimParseCtx, .tokens = tokens, .character = target, .command_out = command);
}

static void cli_vim_parse(const CliVimCtx *args)
{
    CliVimCommand *const command = args->command_out;
    memor.set(&(MemoriaCfg){.dst = command, .val = 0u, .bytes = EMBED_SIZEOF(*command)});
    VimTokens tokens;
    tokens.count = 0u;
    tokens.at = 0u;
    for (unsigned long long read = 0ULL; (read < args->length) && (tokens.count < CLI_VIM_TYPED_MAX);)
    {
        unsigned long long bytes = 0ULL;
        tokens.token[tokens.count] = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->text,
                                                .size = args->length, .at = read, .length = &bytes);
        read += (bytes != 0ULL) ? bytes : 1ULL;
        tokens.count += 1u;
    }
    command->status = CLI_VIM_PARSE_WAIT;
    if ((tokens.count != 0u) && (tokens.token[0] == '"'))
    {
        if (tokens.count < 2u)
        {
            return;
        }
        command->register_name = tokens.token[1];
        tokens.at = 2u;
    }
    const unsigned long long first = EMBED_CALL(parse_count, VimParseCtx, .tokens = &tokens);
    command->counted = first != 0ULL;
    command->count = first;
    if (tokens.at >= tokens.count)
    {
        return;
    }
    const unsigned int name = tokens.token[tokens.at];
    tokens.at += 1u;
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const unsigned int mode = view.mode;
    const int visual = (mode == CLI_VIM_VISUAL) || (mode == CLI_VIM_LINE);
    if (visual && (EMBED_CALL(parse_operator, VimParseCtx, .character = name) ||
                   EMBED_CALL(parse_among, VimParseCtx, .character = name, .among = s_chosen,
                              .among_count = EMBED_SIZEOF(s_chosen) / EMBED_SIZEOF(s_chosen[0]))))
    {
        command->name = name;
        command->chosen = 1;
        command->status = CLI_VIM_PARSE_WHOLE;
        return;
    }
    if (visual && ((name == 'i') || (name == 'a')))
    {
        if (tokens.at >= tokens.count)
        {
            return;
        }
        command->object_type = name;
        command->object_of = tokens.token[tokens.at];
        command->status = CLI_VIM_PARSE_WHOLE;
        return;
    }
    if (EMBED_CALL(parse_operator, VimParseCtx, .character = name))
    {
        EMBED_CALL(parse_operated, VimParseCtx, .tokens = &tokens, .character = name, .command_out = command);
        return;
    }
    if (name == 'r')
    {
        if (tokens.at >= tokens.count)
        {
            return;
        }
        command->name = name;
        command->character = tokens.token[tokens.at];
        command->status = CLI_VIM_PARSE_WHOLE;
        return;
    }
    const unsigned int motion =
        EMBED_CALL(parse_motion, VimParseCtx, .tokens = &tokens, .character = name, .command_out = command);
    if (motion != CLI_VIM_PARSE_NONE)
    {
        command->status = motion;
        return;
    }
    const int known = EMBED_CALL(parse_among, VimParseCtx, .character = name, .among = s_commands,
                                 .among_count = EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]));
    command->name = known ? name : 0u;
    command->status = known ? CLI_VIM_PARSE_WHOLE : CLI_VIM_PARSE_NONE;
}

// The text as Vim reads it through the view, a character a unit. Also where each motion goes from a
// place: whether it takes the character it ends on, and whether it takes whole lines. The call reads a line's units
// through the view one line at a time. They stay until the call reads the next line. Thus the call never holds two
// lines' units at once.

static unsigned long long cli_vim_lines(const CliVimCtx *args)
{
    return EMBED_CALL(cli_view_vim.lines, CliViewVimCfg, .key = args->key);
}

static const unsigned short *cli_vim_line(const CliVimCtx *args)
{
    unsigned long long count = 0ULL;
    const unsigned short *const units =
        EMBED_CALL(cli_view_vim.line, CliViewVimCfg, .key = args->key, .line = args->line, .count = &count);
    *args->length_out = count;
    return units;
}

static void cli_vim_line_end(const CliVimCtx *args)
{
    EMBED_CALL(cli_view_vim.line_end, CliViewVimCfg, .units = args->units);
}

// the units the line `line` takes
EMBED_INLINE unsigned long long motions_length(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->line, .length_out = &length);
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    return length;
}

static unsigned int cli_vim_character_at(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->place.line, .length_out = &length);
    const unsigned int character =
        ((units != EMBED_NULL) && (args->place.col < length)) ? units[args->place.col] : CLI_VIM_LINE_END;
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    return character;
}

static int cli_vim_forward(const CliVimCtx *args)
{
    if (args->place.col < EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = args->place.line))
    {
        *args->place_out = (Position){args->place.line, args->place.col + 1ULL};
        return 1;
    }
    if (args->place.line + 1ULL < EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key))
    {
        *args->place_out = (Position){args->place.line + 1ULL, 0ULL};
        return 1;
    }
    return 0;
}

static int cli_vim_backward(const CliVimCtx *args)
{
    if (args->place.col > 0ULL)
    {
        *args->place_out = (Position){args->place.line, args->place.col - 1ULL};
        return 1;
    }
    if (args->place.line > 0ULL)
    {
        const unsigned long long line = args->place.line - 1ULL;
        *args->place_out = (Position){line, EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = line)};
        return 1;
    }
    return 0;
}

static unsigned int cli_vim_type(const CliVimCtx *args)
{
    if ((args->character == CLI_VIM_LINE_END) || EMBED_CALL(text_table.white, TextCfg, .character = args->character))
    {
        return 0u;
    }
    return (args->big || (args->character == '_') ||
            EMBED_CALL(text_table.alphanumeric, TextCfg, .character = args->character))
               ? 1u
               : 2u;
}

static unsigned long long cli_vim_first_character(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->line, .length_out = &length);
    unsigned long long first = (length > 0ULL) ? length - 1ULL : 0ULL;
    int found = 0;
    for (unsigned long long col = 0ULL; !found && (units != EMBED_NULL) && (col < length); col += 1ULL)
    {
        found = !EMBED_CALL(text_table.white, TextCfg, .character = units[col]);
        first = found ? col : first;
    }
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    return first;
}

static unsigned long long cli_vim_last_col(const CliVimCtx *args)
{
    const unsigned long long length = EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = args->line);
    return (length > 0ULL) ? length - 1ULL : 0ULL;
}

static Position cli_vim_head(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    if ((view.mode == CLI_VIM_VISUAL) || (view.mode == CLI_VIM_LINE))
    {
        return view.visual_head;
    }
    Position cursor = {0ULL, 0ULL};
    Position anchor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->key, .cursor = &cursor, .anchor = &anchor);
    return cursor;
}

static void cli_vim_put(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const unsigned long long lines = EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
    const unsigned long long last = (lines > 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long line = (args->place.line < last) ? args->place.line : last;
    const unsigned long long length = EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = line);
    const unsigned long long max = (view.mode == CLI_VIM_INSERT) ? length : ((length > 0ULL) ? length - 1ULL : 0ULL);
    const Position place = {line, (args->place.col < max) ? args->place.col : max};
    if (!args->goal_stays)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, goal_set),
                                .src = &(int){0},
                                .bytes = EMBED_SIZEOF(int)});
    }
    EMBED_CALL(cli_view_vim.place, CliViewVimCfg, .key = args->key, .cursor = place, .anchor = place);
}

// the place a word starts after `place`, a `big` word with every character but a blank; an empty line stops it
EMBED_INLINE Position motions_word_start(const CliVimCtx *args)
{
    Position at = args->place;
    const unsigned int start = EMBED_CALL(
        cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
        .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key, .place = at));
    while ((start != 0u) && (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
                                        .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx,
                                                                .key = args->key, .place = at)) == start))
    {
        if (!EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = at, .place_out = &at))
        {
            return args->place;
        }
    }
    while (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
                      .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key,
                                              .place = at)) == 0u)
    {
        Position next = at;
        if (!EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = at, .place_out = &next))
        {
            return at;
        }
        at = next;
        if ((at.col == 0ULL) && (EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = at.line) == 0ULL))
        {
            return at;
        }
    }
    return at;
}

// the last character of the word that ends after `place`
EMBED_INLINE Position motions_word_end(const CliVimCtx *args)
{
    Position at = args->place;
    int more = EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = args->place,
                          .place_out = &at);
    while (more && (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
                               .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx,
                                                       .key = args->key, .place = at)) == 0u))
    {
        more = EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = at, .place_out = &at);
    }
    if (!more)
    {
        return args->place;
    }
    const unsigned int type = EMBED_CALL(
        cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
        .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key, .place = at));
    Position next = at;
    while (EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = at, .place_out = &next) &&
           (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
                       .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key,
                                               .place = next)) == type))
    {
        at = next;
    }
    return at;
}

// the first character of the word that starts before `place`. An empty line stops it
EMBED_INLINE Position motions_word_back(const CliVimCtx *args)
{
    Position at = args->place;
    int more = EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key, .place = args->place,
                          .place_out = &at);
    while (more &&
           (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
                       .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key,
                                               .place = at)) == 0u) &&
           !((at.col == 0ULL) && (EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = at.line) == 0ULL)))
    {
        more =
            EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key, .place = at, .place_out = &at);
    }
    if (!more)
    {
        return (Position){0ULL, 0ULL};
    }
    const unsigned int type = EMBED_CALL(
        cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
        .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key, .place = at));
    Position back = at;
    while (
        (type != 0u) &&
        EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key, .place = at, .place_out = &back) &&
        (back.line == at.line) &&
        (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .big = args->big,
                    .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key,
                                            .place = back)) == type))
    {
        at = back;
    }
    return at;
}

// the character `character` on the line of `from`, `count` times over: after it for f and t, and before it for F and T.
// The place is on it for f and F, and a character short of it for t and T. It goes into `found`
EMBED_INLINE void motions_to_character(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->from.line, .length_out = &length);
    const unsigned int how = args->how;
    const int ahead = (how == 'f') || (how == 't');
    const unsigned long long short_of = ((how == 't') || (how == 'T')) ? 1ULL : 0ULL;
    unsigned long long col = args->from.col;
    for (unsigned long long time = 0ULL; time < args->count; time += 1ULL)
    {
        int seen = 0;
        if (ahead)
        {
            for (unsigned long long at = col + 1ULL + short_of; (units != EMBED_NULL) && (at < length); at += 1ULL)
            {
                if (units[at] == args->character)
                {
                    col = at - short_of;
                    seen = 1;
                    break;
                }
            }
        }
        else
        {
            for (unsigned long long at = col; (units != EMBED_NULL) && (at > short_of); at -= 1ULL)
            {
                if (units[at - 1ULL - short_of] == args->character)
                {
                    col = at - 1ULL;
                    seen = 1;
                    break;
                }
            }
        }
        if (!seen)
        {
            args->found->found = 0;
            EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
            return;
        }
    }
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    args->found->found = 1;
    args->found->to = (Position){args->from.line, col};
    args->found->inclusive = ahead;
}

// the bracket that pairs with the first one at or after `from` on its line, into `found`
EMBED_INLINE void motions_pair_of(const CliVimCtx *args)
{
    static const char s_brackets[] = "()[]{}";
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->from.line, .length_out = &length);
    unsigned long long col = args->from.col;
    unsigned int at_bracket = 6u;
    while ((units != EMBED_NULL) && (col < length) && (at_bracket == 6u))
    {
        for (unsigned int each = 0u; each < 6u; each += 1u)
        {
            at_bracket = (units[col] == (unsigned int)(unsigned char)s_brackets[each]) ? each : at_bracket;
        }
        col += (at_bracket == 6u) ? 1ULL : 0ULL;
    }
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    if (at_bracket == 6u)
    {
        return;
    }
    // a bracket of the six and the one it pairs with, a byte of the basic Latin each
    const unsigned int character = (unsigned int)(unsigned char)s_brackets[at_bracket];
    const unsigned int pair = (unsigned int)(unsigned char)s_brackets[at_bracket ^ 1u];
    const int opens = (at_bracket & 1u) == 0u;
    unsigned long long depth = 0ULL;
    Position at = {args->from.line, col};
    for (int more = 1; more;)
    {
        const unsigned int here =
            EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key, .place = at);
        if (here == character)
        {
            depth += 1ULL;
        }
        else if ((here == pair) && (depth > 0ULL))
        {
            depth -= 1ULL;
            if (depth == 0ULL)
            {
                args->found->found = 1;
                args->found->to = at;
                args->found->inclusive = 1;
                return;
            }
        }
        more = opens ? EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = at,
                                  .place_out = &at)
                     : EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key, .place = at,
                                  .place_out = &at);
    }
}

// the empty line before `from`, or after it where `back` is 0, `count` times over, the text's ends past the last
EMBED_INLINE Position motions_paragraph(const CliVimCtx *args)
{
    const long long lines = (long long)EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
    const long long step = args->back ? -1LL : 1LL;
    // a line's place is far inside what a long long counts
    long long line = (long long)args->from.line;
    for (unsigned long long time = 0ULL; time < args->count; time += 1ULL)
    {
        // the line is among the text's lines, which an unsigned long long counts
        while ((line + step >= 0LL) && (line + step < lines) &&
               (EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = (unsigned long long)line) == 0ULL))
        {
            line += step;
        }
        while ((line + step >= 0LL) && (line + step < lines) &&
               (EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = (unsigned long long)(line + step)) !=
                0ULL))
        {
            line += step;
        }
        line += step;
    }
    if (line < 0LL)
    {
        return (Position){0ULL, 0ULL};
    }
    if (line >= lines)
    {
        // a text has a line at the least. Thus its last is not negative
        const unsigned long long last = (lines > 0LL) ? (unsigned long long)(lines - 1LL) : 0ULL;
        return (Position){last, EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = last)};
    }
    // the line is among the text's lines here
    return (Position){(unsigned long long)line, 0ULL};
}

// the next place the last search finds from `from`, back where `back`: 1 with it into `place_out`, or 0
EMBED_INLINE int motions_searched(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    // the search's text copied out of the cell for the find
    unsigned long long length = 0ULL;
    char *const text = EMBED_CALL(
        cli_vim_internal.part_alloc, CliVimCtx, .length_out = &length,
        .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_SEARCH));
    const int found =
        (text != EMBED_NULL) && (length != 0ULL) &&
        EMBED_CALL(cli_view_vim.find, CliViewVimCfg, .key = args->key, .text = text, .length = length,
                   .from = args->from, .back = args->back, .word_text = view.searched_word, .place = args->place_out);
    g_platform_guard->buf_release(text, g_vim_owner);
    return found;
}

static void cli_vim_motion(const CliVimCtx *args)
{
    CliVimView view_copy;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view_copy,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const CliVimView *const view = &view_copy;
    CliVimFound *const found = args->found;
    *found = (CliVimFound){0, args->from, 0, 0, 0, 0, args->from};
    const unsigned long long times = args->counted ? args->count : 1ULL;
    const Position from = args->from;
    const unsigned long long lines = EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
    const unsigned long long last_line = (lines > 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long length = EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = from.line);
    const unsigned int name = args->name;
    found->found = 1;
    if (name == 'h')
    {
        found->to = (Position){from.line, (from.col > times) ? from.col - times : 0ULL};
    }
    else if (name == 'l')
    {
        found->to = (Position){from.line, (from.col + times < length) ? from.col + times : length};
    }
    else if ((name == 'j') || (name == 'k') || (name == CLI_VIM_DOWN) || (name == CLI_VIM_UP))
    {
        const unsigned int rows = EMBED_CALL(cli_view_vim.rows, CliViewVimCfg, .key = args->key);
        const unsigned long long half = ((rows / 2u) > 1u) ? (unsigned long long)(rows / 2u) : 1ULL;
        const unsigned long long by = ((name == CLI_VIM_DOWN) || (name == CLI_VIM_UP)) ? half * times : times;
        const int down = (name == 'j') || (name == CLI_VIM_DOWN);
        unsigned long long line;
        if (down)
        {
            line = ((last_line - from.line) > by) ? from.line + by : last_line;
        }
        else
        {
            line = (from.line > by) ? from.line - by : 0ULL;
        }
        if (!view->goal_set)
        {
            view_copy.goal = from.col;
            view_copy.goal_set = 1;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = s_cli_vim_state.view,
                .offset = ((unsigned long long)args->at * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, goal),
                .src = &view_copy.goal,
                .bytes = EMBED_SIZEOF(view_copy.goal)});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                    .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                              EMBED_OFFSETOF(CliVimView, goal_set),
                                    .src = &(int){1},
                                    .bytes = EMBED_SIZEOF(int)});
        }
        found->to = (Position){line, view->goal};
        found->linewise = 1;
        found->goal_stays = 1;
    }
    else if ((name == 'w') || (name == 'W'))
    {
        Position at = from;
        for (unsigned long long time = 0ULL; time < times; time += 1ULL)
        {
            at = EMBED_CALL(motions_word_start, CliVimCtx, .key = args->key, .place = at, .big = name == 'W');
        }
        found->to = at;
    }
    else if ((name == 'b') || (name == 'B'))
    {
        Position at = from;
        for (unsigned long long time = 0ULL; time < times; time += 1ULL)
        {
            at = EMBED_CALL(motions_word_back, CliVimCtx, .key = args->key, .place = at, .big = name == 'B');
        }
        found->to = at;
    }
    else if ((name == 'e') || (name == 'E'))
    {
        Position at = from;
        for (unsigned long long time = 0ULL; time < times; time += 1ULL)
        {
            at = EMBED_CALL(motions_word_end, CliVimCtx, .key = args->key, .place = at, .big = name == 'E');
        }
        found->to = at;
        found->inclusive = 1;
    }
    else if (name == '0')
    {
        found->to = (Position){from.line, 0ULL};
    }
    else if (name == '^')
    {
        found->to = (Position){from.line, EMBED_CALL(cli_vim_motions_internal.first_character, CliVimCtx,
                                                     .key = args->key, .line = from.line)};
    }
    else if (name == '$')
    {
        const unsigned long long line =
            ((last_line - from.line) > (times - 1ULL)) ? from.line + times - 1ULL : last_line;
        const unsigned long long end = EMBED_CALL(motions_length, CliVimCtx, .key = args->key, .line = line);
        found->to = (Position){line, (end > 0ULL) ? end - 1ULL : 0ULL};
        found->inclusive = end > 0ULL;
        found->has_end = 1;
        found->end = (Position){line, end};
    }
    else if ((name == CLI_VIM_TOP) || (name == 'G'))
    {
        unsigned long long line = (name == CLI_VIM_TOP) ? 0ULL : last_line;
        if (args->counted)
        {
            line = (args->count - 1ULL < last_line) ? args->count - 1ULL : last_line;
        }
        found->to = (Position){
            line, EMBED_CALL(cli_vim_motions_internal.first_character, CliVimCtx, .key = args->key, .line = line)};
        found->linewise = 1;
    }
    else if ((name == 'f') || (name == 'F') || (name == 't') || (name == 'T'))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, found_how),
                                .src = &(unsigned int){name},
                                .bytes = EMBED_SIZEOF(unsigned int)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, found_character),
                                .src = &(unsigned int){args->character},
                                .bytes = EMBED_SIZEOF(unsigned int)});
        EMBED_CALL(motions_to_character, CliVimCtx, .key = args->key, .from = from, .how = name,
                   .character = args->character, .count = times, .found = found);
    }
    else if ((name == ';') || (name == ','))
    {
        unsigned int how = view->found_how;
        if (name == ',')
        {
            how = (how == 'f') ? 'F' : ((how == 'F') ? 'f' : ((how == 't') ? 'T' : ((how == 'T') ? 't' : 0u)));
        }
        found->found = 0;
        if (how != 0u)
        {
            EMBED_CALL(motions_to_character, CliVimCtx, .key = args->key, .from = from, .how = how,
                       .character = view->found_character, .count = times, .found = found);
        }
    }
    else if (name == '%')
    {
        found->found = 0;
        EMBED_CALL(motions_pair_of, CliVimCtx, .key = args->key, .from = from, .found = found);
    }
    else if ((name == '{') || (name == '}'))
    {
        found->to = EMBED_CALL(motions_paragraph, CliVimCtx, .key = args->key, .from = from, .back = name == '{',
                               .count = times);
    }
    else if ((name == 'n') || (name == 'N'))
    {
        Position at = from;
        int seen = view->searched;
        for (unsigned long long time = 0ULL; seen && (time < times); time += 1ULL)
        {
            seen = EMBED_CALL(motions_searched, CliVimCtx, .at = args->at, .key = args->key, .from = at,
                              .back = view->searched_back != (name == 'N'), .place_out = &at);
        }
        found->found = seen;
        found->to = at;
    }
    else
    {
        found->found = 0;
    }
}

static void cli_vim_move_by(const CliVimCtx *args)
{
    CliVimFound found;
    EMBED_CALL(cli_vim_motions_internal.motion, CliVimCtx, .at = args->at, .key = args->key, .name = args->name,
               .character = args->character, .count = args->count, .counted = args->counted,
               .from = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key),
               .found = &found);
    if (!found.found)
    {
        return;
    }
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    if ((view.mode == CLI_VIM_VISUAL) || (view.mode == CLI_VIM_LINE))
    {
        const unsigned long long last =
            EMBED_CALL(cli_vim_motions_internal.last_col, CliVimCtx, .key = args->key, .line = found.to.line);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_cli_vim_state.view,
            .offset =
                ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, visual_head),
            .src = &(Position){((Position){found.to.line, (found.to.col < last) ? found.to.col : last}).line,
                               ((Position){found.to.line, (found.to.col < last) ? found.to.col : last}).col},
            .bytes = EMBED_SIZEOF(Position)});
        EMBED_CALL(cli_vim_commands_internal.chosen_drawn, CliVimCtx, .at = args->at, .key = args->key);
        if (!found.goal_stays)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                    .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                              EMBED_OFFSETOF(CliVimView, goal_set),
                                    .src = &(int){0},
                                    .bytes = EMBED_SIZEOF(int)});
        }
        return;
    }
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = found.to,
               .goal_stays = found.goal_stays);
}

// Vim's text objects, the span that each takes about a place. That is a word, or a word of every
// character but a blank, on the line. Also a quoted text on the line, or a bracketed text across the lines. Each is
// inside its marks for i, and with them for a. For a, a word or a quote takes the blanks after it, or those before it
// where none follow

// the brackets each object's character takes, the opener then the closer, and the quotes
static const struct
{
    unsigned int of;
    unsigned int open;
    unsigned int close;
} s_pairs[] = {{'(', '(', ')'}, {')', '(', ')'}, {'b', '(', ')'}, {'[', '[', ']'}, {']', '[', ']'},
               {'{', '{', '}'}, {'}', '{', '}'}, {'B', '{', '}'}, {'<', '<', '>'}, {'>', '<', '>'}};

// whether a unit is a blank
EMBED_INLINE int objects_blank(const CliVimCtx *args)
{
    return EMBED_CALL(text_table.white, TextCfg, .character = args->character);
}

// the word at `from`, a `big` one with every character but a blank, on its line, into `span`
EMBED_INLINE void objects_word(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->from.line, .length_out = &length);
    if ((units == EMBED_NULL) || (length == 0ULL))
    {
        EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
        return;
    }
    const unsigned long long at = (args->from.col < length - 1ULL) ? args->from.col : length - 1ULL;
    const unsigned int sort =
        EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .character = units[at], .big = args->big);
    unsigned long long start = at;
    unsigned long long end = at + 1ULL;
    while ((start > 0ULL) && (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .character = units[start - 1ULL],
                                         .big = args->big) == sort))
    {
        start -= 1ULL;
    }
    while ((end < length) &&
           (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .character = units[end], .big = args->big) == sort))
    {
        end += 1ULL;
    }
    if (args->how == 'a')
    {
        unsigned long long after = end;
        while ((after < length) && EMBED_CALL(objects_blank, CliVimCtx, .character = units[after]))
        {
            after += 1ULL;
        }
        if (after > end)
        {
            end = after;
        }
        else
        {
            while ((start > 0ULL) && EMBED_CALL(objects_blank, CliVimCtx, .character = units[start - 1ULL]))
            {
                start -= 1ULL;
            }
        }
    }
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    *args->span = (CliVimSpan){1, {args->from.line, start}, {args->from.line, end}, 0};
}

// the text the quote `character` marks about `from` on its line, a quote after a backslash not one, into `span`
EMBED_INLINE void objects_quoted(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->from.line, .length_out = &length);
    int opened = 0;
    unsigned long long open = 0ULL;
    for (unsigned long long at = 0ULL; (units != EMBED_NULL) && (at < length); at += 1ULL)
    {
        if ((units[at] != args->character) || ((at > 0ULL) && (units[at - 1ULL] == '\\')))
        {
            continue;
        }
        if (!opened)
        {
            opened = 1;
            open = at;
            continue;
        }
        opened = 0;
        if (args->from.col > at)
        {
            continue;
        }
        if (args->how == 'i')
        {
            *args->span = (CliVimSpan){1, {args->from.line, open + 1ULL}, {args->from.line, at}, 0};
            break;
        }
        unsigned long long start = open;
        unsigned long long end = at + 1ULL;
        while ((end < length) && EMBED_CALL(objects_blank, CliVimCtx, .character = units[end]))
        {
            end += 1ULL;
        }
        if (end == at + 1ULL)
        {
            while ((start > 0ULL) && EMBED_CALL(objects_blank, CliVimCtx, .character = units[start - 1ULL]))
            {
                start -= 1ULL;
            }
        }
        *args->span = (CliVimSpan){1, {args->from.line, start}, {args->from.line, end}, 0};
        break;
    }
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
}

// the opener `character` that holds `place`, the one at it where it is there and `on`, a closer `how` at `place`
// itself counted out where `on` is 0: 1 with it into `place_out`, or 0
EMBED_INLINE int objects_opener(const CliVimCtx *args)
{
    Position back = args->place;
    int more = 1;
    if (!(args->on && (EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key,
                                  .place = args->place) == args->character)))
    {
        more = EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key, .place = args->place,
                          .place_out = &back);
    }
    unsigned long long depth = 0ULL;
    while (more)
    {
        const unsigned int character =
            EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key, .place = back);
        const int at_from = (back.line == args->from.line) && (back.col == args->from.col);
        if ((character == args->how) && !(args->on && at_from))
        {
            depth += 1ULL;
        }
        else if (character == args->character)
        {
            if (depth == 0ULL)
            {
                *args->place_out = back;
                return 1;
            }
            depth -= 1ULL;
        }
        more = EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key, .place = back,
                          .place_out = &back);
    }
    return 0;
}

// the text the brackets of `character` hold about `from`, `count` levels out, into `span`
EMBED_INLINE void objects_bracketed(const CliVimCtx *args)
{
    unsigned int open_character = 0u;
    unsigned int close_character = 0u;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_pairs) / EMBED_SIZEOF(s_pairs[0]); at += 1u)
    {
        if (s_pairs[at].of == args->character)
        {
            open_character = s_pairs[at].open;
            close_character = s_pairs[at].close;
        }
    }
    if (open_character == 0u)
    {
        return;
    }
    const unsigned long long levels = args->counted ? args->count : 1ULL;
    Position at = args->from;
    Position open = args->from;
    for (unsigned long long level = 0ULL; level < levels; level += 1ULL)
    {
        if (!EMBED_CALL(objects_opener, CliVimCtx, .key = args->key, .place = at, .from = args->from,
                        .character = open_character, .how = close_character, .on = level == 0ULL, .place_out = &open))
        {
            return;
        }
        at = open;
        if ((level + 1ULL < levels) && !EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key,
                                                   .place = open, .place_out = &at))
        {
            at = open;
        }
    }
    unsigned long long depth = 0ULL;
    Position ahead = open;
    int more =
        EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = open, .place_out = &ahead);
    while (more)
    {
        const unsigned int character =
            EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key, .place = ahead);
        if (character == open_character)
        {
            depth += 1ULL;
        }
        else if ((character == close_character) && (depth == 0ULL))
        {
            break;
        }
        else if (character == close_character)
        {
            depth -= 1ULL;
        }
        more = EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = ahead,
                          .place_out = &ahead);
    }
    if (!more)
    {
        return;
    }
    Position inside = open;
    (void)EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = open,
                     .place_out = &inside);
    Position past = ahead;
    (void)EMBED_CALL(cli_vim_motions_internal.forward, CliVimCtx, .key = args->key, .place = ahead, .place_out = &past);
    *args->span = (args->how == 'i') ? (CliVimSpan){1, inside, ahead, 0} : (CliVimSpan){1, open, past, 0};
}

static void cli_vim_object(const CliVimCtx *args)
{
    *args->span = (CliVimSpan){0, args->from, args->from, 0};
    const unsigned int of = args->character;
    if ((of == 'w') || (of == 'W'))
    {
        EMBED_CALL(objects_word, CliVimCtx, .key = args->key, .from = args->from, .how = args->how, .big = of == 'W',
                   .span = args->span);
        return;
    }
    if ((of == '"') || (of == '\'') || (of == '`'))
    {
        EMBED_CALL(objects_quoted, CliVimCtx, .key = args->key, .from = args->from, .how = args->how, .character = of,
                   .span = args->span);
        return;
    }
    EMBED_CALL(objects_bracketed, CliVimCtx, .key = args->key, .from = args->from, .how = args->how, .character = of,
               .count = args->count, .counted = args->counted, .span = args->span);
}

// Visual mode and visual line mode. The selection goes from the anchor to the head, both characters
// taken, or their lines whole, and it becomes the view's selection. Also a text object taken as the selection, the ends
// swapped, and the commands that act on the chosen text

static void cli_vim_visual_span(const CliVimCtx *args)
{
    CliVimView view_copy;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view_copy,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const CliVimView *const view = &view_copy;
    const Position anchor = view->visual_anchor;
    const Position head = view->visual_head;
    const int ahead = (anchor.line < head.line) || ((anchor.line == head.line) && (anchor.col <= head.col));
    const Position first = ahead ? anchor : head;
    const Position second = ahead ? head : anchor;
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = second.line, .length_out = &length);
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    if (view->mode == CLI_VIM_LINE)
    {
        *args->span = (CliVimSpan){1, {first.line, 0ULL}, {second.line, length}, 1};
        return;
    }
    *args->span = (CliVimSpan){1, first, {second.line, (second.col + 1ULL < length) ? second.col + 1ULL : length}, 0};
}

static void cli_vim_chosen_drawn(const CliVimCtx *args)
{
    CliVimView view_copy;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view_copy,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const CliVimView *const view = &view_copy;
    CliVimSpan span;
    EMBED_CALL(cli_vim_commands_internal.visual_span, CliVimCtx, .at = args->at, .key = args->key, .span = &span);
    const int ahead =
        (view->visual_anchor.line < view->visual_head.line) ||
        ((view->visual_anchor.line == view->visual_head.line) && (view->visual_anchor.col <= view->visual_head.col));
    EMBED_CALL(cli_view_vim.place, CliViewVimCfg, .key = args->key, .anchor = ahead ? span.start : span.end,
               .cursor = ahead ? span.end : span.start);
}

static void cli_vim_visual_left(const CliVimCtx *args)
{
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_NORMAL);
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = args->place);
}

// p and P over the selection: what it holds goes into the register ", and the register that the command names goes in
// its place. The cursor goes to its start
EMBED_INLINE void visual_pasted(const CliVimCtx *args)
{
    const CliVimSpan *const span = args->span_read;
    const unsigned int name = args->register_name;
    unsigned int at = CLI_VIM_REGISTERS;
    at = ((name == 0u) || (name == '"')) ? CLI_VIM_REGISTER_UNNAMED : at;
    at = (name == '0') ? CLI_VIM_REGISTER_YANKED : at;
    // Explicit cast reads the byte as its code point
    at = ((name < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)name}))
             ? CLI_VIM_REGISTER_CHARACTERS + (name - 'a')
             : at;
    // Explicit cast reads the byte as its code point
    at = ((name < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)name}))
             ? CLI_VIM_REGISTER_CHARACTERS + (name - 'A')
             : at;
    CliVimPart part = {0};
    if (at < CLI_VIM_REGISTERS)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(part),
                                .dst = &part,
                                .bytes = EMBED_SIZEOF(part)});
    }
    const unsigned long long retained_length = part.length;
    if (retained_length == 0ULL)
    {
        return;
    }
    const unsigned long long bytes =
        EMBED_CALL(cli_view_vim.span_bytes, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end);
    // the register's text and the selection's, side by side, copied out of the text cell before the store writes it
    char *const cell = g_platform_guard->temporary_buf_alloc(retained_length + bytes + 2ULL, g_vim_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = at, .bytes_out = cell,
                     .length = retained_length + 1ULL);
    VerbaLinea out = {cell + retained_length, bytes + 1ULL, 0ULL};
    EMBED_CALL(cli_view_vim.span, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end, .out = &out);
    const unsigned long long chosen = mmgr_line_finish(&out);
    EMBED_CALL(cli_vim_commands_internal.store, CliVimCtx, .register_name = 0u, .text = cell + retained_length,
               .length = chosen, .lines = span->lines, .yanked = 0);
    (void)EMBED_CALL(cli_view_vim.edit, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end,
                     .text = cell, .length = retained_length, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_vim_owner);
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = span->start);
}

static void cli_vim_chosen_run(const CliVimCtx *args)
{
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    const CliVimCommand *const command = args->command;
    if (command->object_type != 0u)
    {
        CliVimSpan object;
        EMBED_CALL(cli_vim_motions_internal.object, CliVimCtx, .key = args->key, .from = view.visual_head,
                   .how = command->object_type, .character = command->object_of, .count = command->count,
                   .counted = command->counted, .span = &object);
        if (!object.found)
        {
            return;
        }
        Position back = object.start;
        const Position head = EMBED_CALL(cli_vim_motions_internal.backward, CliVimCtx, .key = args->key,
                                         .place = object.end, .place_out = &back)
                                  ? back
                                  : object.start;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, visual_anchor),
                                .src = &(Position){(object.start).line, (object.start).col},
                                .bytes = EMBED_SIZEOF(Position)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, visual_head),
                                .src = &(Position){head.line, head.col},
                                .bytes = EMBED_SIZEOF(Position)});
        EMBED_CALL(cli_vim_commands_internal.chosen_drawn, CliVimCtx, .at = args->at, .key = args->key);
        return;
    }
    if (command->name == 'o')
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, visual_anchor),
                                .src = &(Position){(view.visual_head).line, (view.visual_head).col},
                                .bytes = EMBED_SIZEOF(Position)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, visual_head),
                                .src = &(Position){(view.visual_anchor).line, (view.visual_anchor).col},
                                .bytes = EMBED_SIZEOF(Position)});
        EMBED_CALL(cli_vim_commands_internal.chosen_drawn, CliVimCtx, .at = args->at, .key = args->key);
        return;
    }
    CliVimSpan span;
    EMBED_CALL(cli_vim_commands_internal.visual_span, CliVimCtx, .at = args->at, .key = args->key, .span = &span);
    unsigned int name = command->name;
    name = (name == 'x') ? 'd' : name;
    name = (name == 's') ? 'c' : name;
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_NORMAL);
    if ((name == 'd') || (name == 'c') || (name == 'y') || (name == '>') || (name == '<'))
    {
        EMBED_CALL(cli_vim_commands_internal.apply, CliVimCtx, .at = args->at, .key = args->key, .name = name,
                   .span_read = &span, .register_name = command->register_name, .err_msg = args->err_msg);
    }
    else if (name == '~')
    {
        EMBED_CALL(cli_vim_commands_internal.case_turned, CliVimCtx, .key = args->key, .from = span.start,
                   .to = span.end, .err_msg = args->err_msg);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = span.start);
    }
    else if (name == 'J')
    {
        const unsigned long long lines = span.end.line - span.start.line + 1ULL;
        EMBED_CALL(cli_vim_commands_internal.join, CliVimCtx, .at = args->at, .key = args->key, .line = span.start.line,
                   .count = (lines > 2ULL) ? lines : 2ULL, .err_msg = args->err_msg);
    }
    else if ((name == 'p') || (name == 'P'))
    {
        EMBED_CALL(visual_pasted, CliVimCtx, .at = args->at, .key = args->key, .span_read = &span,
                   .register_name = command->register_name, .err_msg = args->err_msg);
    }
}

// Vim's operators and commands. That is the work of each on the text through the view's own steps, and
// the registers that it fills and reads. Also insert mode entered and left, the search prompt opened, and the searches.
// A text taken out of the view or written for an edit is in a cell of the command's own. The command takes it where it
// runs and gives it back before it ends

// where the register `register_name` is among the registers. The register " and none are at the unnamed one, and 0 at
// the last yank's. The registers a to z and A to Z are at their character's. CLI_VIM_REGISTERS stands for a character
// that is no register
EMBED_INLINE unsigned int commands_register_at(const CliVimCtx *args)
{
    const unsigned int name = args->register_name;
    if ((name == 0u) || (name == '"'))
    {
        return CLI_VIM_REGISTER_UNNAMED;
    }
    if (name == '0')
    {
        return CLI_VIM_REGISTER_YANKED;
    }
    // Explicit cast reads the byte as its code point
    if ((name < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)name}))
    {
        return CLI_VIM_REGISTER_CHARACTERS + (name - 'a');
    }
    // Explicit cast reads the byte as its code point
    if ((name < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)name}))
    {
        return CLI_VIM_REGISTER_CHARACTERS + (name - 'A');
    }
    return CLI_VIM_REGISTERS;
}

// the units the line `line` takes
EMBED_INLINE unsigned long long commands_length(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->line, .length_out = &length);
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    return length;
}

// the blanks that lead the line `line`, written into `bytes_out`, which has room for `count` bytes. How many
EMBED_INLINE unsigned long long commands_lead(const CliVimCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = args->line, .length_out = &length);
    unsigned long long lead = 0ULL;
    while ((units != EMBED_NULL) && (lead < length) && (lead < args->count) &&
           ((units[lead] == ' ') || (units[lead] == '\t')))
    {
        // a blank is a byte of the basic Latin
        args->bytes_out[lead] = (char)units[lead];
        lead += 1ULL;
    }
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    return lead;
}

// the span from `from` to `to` replaced by `length` bytes of `text`, one of the view's steps
EMBED_INLINE void commands_edit(const CliVimCtx *args)
{
    (void)EMBED_CALL(cli_view_vim.edit, CliViewVimCfg, .key = args->key, .from = args->from, .to = args->to,
                     .text = args->text, .length = args->length, .err_msg = args->err_msg);
}

// the cursor of the view `key`
EMBED_INLINE Position commands_cursor(const CliVimCtx *args)
{
    Position cursor = {0ULL, 0ULL};
    Position anchor = {0ULL, 0ULL};
    (void)EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->key, .cursor = &cursor, .anchor = &anchor);
    return cursor;
}

static void cli_vim_store(const CliVimCtx *args)
{
    CliVimState *const state = &s_cli_vim_state;
    const unsigned int name = args->register_name;
    const unsigned int at = EMBED_CALL(commands_register_at, CliVimCtx, .register_name = name);
    // a byte that is 0 or 1 is what whether a register takes lines carries
    const unsigned char lines = args->lines ? 1u : 0u;
    // Only a letter's register lies in the range of the letters, and the range is the bound of each access. A capital
    // letter adds to its register, and a small letter replaces it. A letter is below 0x80
    const int lettered = (at >= CLI_VIM_REGISTER_CHARACTERS) && (at < CLI_VIM_REGISTERS);
    // Explicit cast reads the byte as its code point
    const int added = lettered && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)name});
    if (lettered && !added)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = at, .text = args->text, .length = args->length);
        state->register_lines[at] = lines;
    }
    else if (added)
    {
        unsigned long long before = 0ULL;
        // the register's text copied out of the cell, the new text joined after it in a cell of the call's own
        char *const was = EMBED_CALL(cli_vim_internal.part_alloc, CliVimCtx, .part = at, .length_out = &before);
        const int joined_lines = args->lines || (state->register_lines[at] != 0u);
        const unsigned long long between = ((before != 0ULL) && joined_lines) ? 1ULL : 0ULL;
        char *const joined =
            (was != EMBED_NULL)
                ? g_platform_guard->temporary_buf_alloc(before + between + args->length + 1ULL, g_vim_owner)
                : EMBED_NULL;
        if (joined != EMBED_NULL)
        {
            VerbaLinea line = {joined, before + between + args->length + 1ULL, 0ULL};
            mmgr_line_put_n(&line, was, before);
            mmgr_line_put_n(&line, "\n", between);
            mmgr_line_put_n(&line, args->text, args->length);
            (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = at, .text = joined,
                             .length = mmgr_line_finish(&line));
            state->register_lines[at] = (before == 0ULL) ? lines : (joined_lines ? 1u : 0u);
        }
        g_platform_guard->buf_release(joined, g_vim_owner);
        g_platform_guard->buf_release(was, g_vim_owner);
    }
    (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = CLI_VIM_REGISTER_UNNAMED, .text = args->text,
                     .length = args->length);
    state->register_lines[CLI_VIM_REGISTER_UNNAMED] = lines;
    if (args->yanked)
    {
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = CLI_VIM_REGISTER_YANKED, .text = args->text,
                         .length = args->length);
        state->register_lines[CLI_VIM_REGISTER_YANKED] = lines;
    }
}

static void cli_vim_insert_at(const CliVimCtx *args)
{
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_INSERT);
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = args->place);
}

static void cli_vim_insert_left(const CliVimCtx *args)
{
    const Position head = EMBED_CALL(commands_cursor, CliVimCtx, .key = args->key);
    EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at, .mode = CLI_VIM_NORMAL);
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
               .place = (Position){head.line, (head.col > 0ULL) ? head.col - 1ULL : 0ULL});
    CliVimView view;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = (unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView),
                            .dst = &view,
                            .bytes = EMBED_SIZEOF(CliVimView)});
    if (!view.taking)
    {
        return;
    }
    // the change taken becomes the last, its keys and the input typed after them, each copied out of the cell first
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        unsigned long long length = 0ULL;
        char *const taken = EMBED_CALL(
            cli_vim_internal.part_alloc, CliVimCtx, .length_out = &length,
            .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at,
                               .part = (each == 0u) ? CLI_VIM_PART_TAKING_KEYS : CLI_VIM_PART_TAKING_INSERT));
        (void)EMBED_CALL(cli_vim_internal.part_put, CliVimCtx,
                         .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at,
                                            .part = (each == 0u) ? CLI_VIM_PART_LAST_KEYS : CLI_VIM_PART_LAST_INSERT),
                         .text = (taken != EMBED_NULL) ? taken : "", .length = length);
        g_platform_guard->buf_release(taken, g_vim_owner);
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, taking),
        .src = &(int){0},
        .bytes = EMBED_SIZEOF(int)});
}

static void cli_vim_apply(const CliVimCtx *args)
{
    const CliVimSpan *const span = args->span_read;
    const unsigned int name = args->name;
    const unsigned long long bytes =
        EMBED_CALL(cli_view_vim.span_bytes, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end);
    char *const text = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_vim_owner);
    if (text == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {text, bytes + 1ULL, 0ULL};
    EMBED_CALL(cli_view_vim.span, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end, .out = &out);
    const unsigned long long length = mmgr_line_finish(&out);
    if (name == 'y')
    {
        EMBED_CALL(cli_vim_commands_internal.store, CliVimCtx, .register_name = args->register_name, .text = text,
                   .length = length, .lines = span->lines, .yanked = 1);
        const Position head = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
                   .place = span->lines ? (Position){span->start.line, head.col} : span->start);
    }
    else if ((name == '>') || (name == '<'))
    {
        (void)EMBED_CALL(cli_view_vim.indent, CliViewVimCfg, .key = args->key, .from = span->start, .to = span->end,
                         .deeper = name == '>', .err_msg = args->err_msg);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
                   .place = (Position){span->start.line, EMBED_CALL(cli_vim_motions_internal.first_character, CliVimCtx,
                                                                    .key = args->key, .line = span->start.line)});
    }
    else if (name == 'd')
    {
        EMBED_CALL(cli_vim_commands_internal.store, CliVimCtx, .register_name = args->register_name, .text = text,
                   .length = length, .lines = span->lines, .yanked = 0);
        const unsigned long long lines = EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
        Position from = span->start;
        Position to = span->end;
        if (span->lines && (span->end.line + 1ULL < lines))
        {
            to = (Position){span->end.line + 1ULL, 0ULL};
        }
        else if (span->lines && (span->start.line > 0ULL))
        {
            from = (Position){span->start.line - 1ULL, EMBED_CALL(commands_length, CliVimCtx, .key = args->key,
                                                                  .line = span->start.line - 1ULL)};
        }
        EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = from, .to = to, .text = "", .length = 0ULL,
                   .err_msg = args->err_msg);
        const unsigned long long left = EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
        const unsigned long long line =
            (span->start.line < left) ? span->start.line : ((left > 0ULL) ? left - 1ULL : 0ULL);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
                   .place = span->lines ? (Position){line, EMBED_CALL(cli_vim_motions_internal.first_character,
                                                                      CliVimCtx, .key = args->key, .line = line)}
                                        : span->start);
    }
    else if (name == 'c')
    {
        EMBED_CALL(cli_vim_commands_internal.store, CliVimCtx, .register_name = args->register_name, .text = text,
                   .length = length, .lines = span->lines, .yanked = 0);
        const unsigned long long max =
            span->lines ? EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = span->start.line) : 0ULL;
        char *const lead = (max != 0ULL) ? g_platform_guard->temporary_buf_alloc(max, g_vim_owner) : EMBED_NULL;
        const unsigned long long blanks = (lead != EMBED_NULL)
                                              ? EMBED_CALL(commands_lead, CliVimCtx, .key = args->key,
                                                           .line = span->start.line, .bytes_out = lead, .count = max)
                                              : 0ULL;
        EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = span->start, .to = span->end,
                   .text = (lead != EMBED_NULL) ? lead : "", .length = blanks, .err_msg = args->err_msg);
        g_platform_guard->buf_release(lead, g_vim_owner);
        EMBED_CALL(cli_vim_commands_internal.insert_at, CliVimCtx, .at = args->at, .key = args->key,
                   .place = (Position){span->start.line, span->start.col + blanks});
    }
    g_platform_guard->buf_release(text, g_vim_owner);
}

static void cli_vim_operate(const CliVimCtx *args)
{
    const CliVimCommand *const command = args->command;
    const Position from = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
    const unsigned long long times = command->counted ? command->count : 1ULL;
    CliVimSpan span = {0, from, from, 0};
    if (command->lines)
    {
        const unsigned long long lines = EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
        const unsigned long long last_line = (lines > 0ULL) ? lines - 1ULL : 0ULL;
        const unsigned long long last =
            ((last_line - from.line) > (times - 1ULL)) ? from.line + times - 1ULL : last_line;
        span = (CliVimSpan){
            1, {from.line, 0ULL}, {last, EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = last)}, 1};
    }
    else if (command->object_type != 0u)
    {
        EMBED_CALL(cli_vim_motions_internal.object, CliVimCtx, .key = args->key, .from = from,
                   .how = command->object_type, .character = command->object_of, .count = command->count,
                   .counted = command->counted, .span = &span);
        if (!span.found)
        {
            return;
        }
    }
    else
    {
        unsigned int motion = command->motion;
        const int by_word = (motion == 'w') || (motion == 'W');
        if ((command->name == 'c') && by_word &&
            (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .big = motion == 'W',
                        .character = EMBED_CALL(cli_vim_motions_internal.character_at, CliVimCtx, .key = args->key,
                                                .place = from)) != 0u))
        {
            motion = (motion == 'w') ? 'e' : 'E';
        }
        CliVimFound found;
        EMBED_CALL(cli_vim_motions_internal.motion, CliVimCtx, .at = args->at, .key = args->key, .name = motion,
                   .character = command->character, .count = command->count, .counted = command->counted, .from = from,
                   .found = &found);
        if (!found.found)
        {
            return;
        }
        Position to = found.to;
        if (((motion == 'w') || (motion == 'W')) && (to.line > from.line))
        {
            to = (Position){from.line, EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = from.line)};
        }
        const int ahead = (from.line < to.line) || ((from.line == to.line) && (from.col <= to.col));
        Position start = ahead ? from : to;
        Position end = ahead ? to : from;
        if (found.inclusive)
        {
            const unsigned long long length =
                EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = end.line);
            end = found.has_end ? found.end : (Position){end.line, (end.col + 1ULL < length) ? end.col + 1ULL : length};
        }
        if (found.linewise)
        {
            start = (Position){start.line, 0ULL};
            end = (Position){end.line, EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = end.line)};
        }
        span = (CliVimSpan){1, start, end, found.linewise};
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, goal_set),
        .src = &(int){0},
        .bytes = EMBED_SIZEOF(int)});
    EMBED_CALL(cli_vim_commands_internal.apply, CliVimCtx, .at = args->at, .key = args->key, .name = command->name,
               .span_read = &span, .register_name = command->register_name, .err_msg = args->err_msg);
}

// the case of a unit turned. A small character of the basic Latin, Latin-1, Greek or Cyrillic becomes its capital, and
// a capital its small character. Any other unit stays as it is. The unit stays as many bytes of UTF-8 as it was
EMBED_INLINE unsigned short commands_case(const CliVimCtx *args)
{
    const unsigned int unit = args->character;
    // Explicit cast reads the byte as its code point
    const int small = ((unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)unit})) ||
                      ((unit >= 0xe0u) && (unit <= 0xfeu) && (unit != 0xf7u)) ||
                      ((unit >= 0x3b1u) && (unit <= 0x3c9u) && (unit != 0x3c2u)) ||
                      ((unit >= 0x430u) && (unit <= 0x44fu));
    // Explicit cast reads the byte as its code point
    const int capital = ((unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)unit})) ||
                        ((unit >= 0xc0u) && (unit <= 0xdeu) && (unit != 0xd7u)) ||
                        ((unit >= 0x391u) && (unit <= 0x3a9u)) || ((unit >= 0x410u) && (unit <= 0x42fu));
    unsigned int turned = unit;
    turned = small ? unit - 0x20u : turned;
    turned = capital ? unit + 0x20u : turned;
    turned = ((unit >= 0x450u) && (unit <= 0x45fu)) ? unit - 0x50u : turned;
    turned = ((unit >= 0x400u) && (unit <= 0x40fu)) ? unit + 0x50u : turned;
    // a unit stays a unit, turned within its plane's first page
    return (unsigned short)turned;
}

static void cli_vim_case_turned(const CliVimCtx *args)
{
    const unsigned long long bytes =
        EMBED_CALL(cli_view_vim.span_bytes, CliViewVimCfg, .key = args->key, .from = args->from, .to = args->to);
    // the turned text takes the bytes the span takes; its units, a unit at max a byte, after it
    char *const cell = g_platform_guard->temporary_buf_alloc(
        (bytes + 1ULL) + (bytes * EMBED_SIZEOF(unsigned short)) + 2ULL, g_vim_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    unsigned short *const units = (unsigned short *)(void *)(cell + ((bytes + 2ULL) & ~1ULL));
    VerbaLinea out = {cell, bytes + 1ULL, 0ULL};
    for (unsigned long long line = args->from.line; line <= args->to.line; line += 1ULL)
    {
        unsigned long long length = 0ULL;
        const unsigned short *const read =
            EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key, .line = line, .length_out = &length);
        const unsigned long long start = (line == args->from.line) ? args->from.col : 0ULL;
        const unsigned long long end = ((line == args->to.line) && (args->to.col < length)) ? args->to.col : length;
        for (unsigned long long at = start; (read != EMBED_NULL) && (at < end); at += 1ULL)
        {
            units[at - start] = EMBED_CALL(commands_case, CliVimCtx, .character = read[at]);
        }
        EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = read);
        if (end > start)
        {
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &out, .units = units,
                       .count = end - start);
        }
        if (line < args->to.line)
        {
            mmgr_line_ch(&out, '\n');
        }
    }
    const unsigned long long length = mmgr_line_finish(&out);
    EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = args->from, .to = args->to, .text = cell,
               .length = length, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_vim_owner);
}

static void cli_vim_join(const CliVimCtx *args)
{
    const unsigned long long lines = EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
    const unsigned long long last_line = (lines > 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long by = (args->count > 2ULL) ? args->count - 1ULL : 1ULL;
    const unsigned long long first = args->line;
    const unsigned long long last = ((last_line - first) > by) ? first + by : last_line;
    if (last <= first)
    {
        return;
    }
    // the bytes the joined text may take: each line after the first at three a unit, and a space before it
    unsigned long long max = 0ULL;
    for (unsigned long long line = first + 1ULL; line <= last; line += 1ULL)
    {
        max += (3ULL * EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = line)) + 1ULL;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(max + 1ULL, g_vim_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {cell, max + 1ULL, 0ULL};
    const unsigned long long col = EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = first);
    unsigned long long lead_last = 0ULL;
    for (unsigned long long line = first; line < last; line += 1ULL)
    {
        unsigned long long length = 0ULL;
        const unsigned short *const units =
            EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key, .line = line, .length_out = &length);
        const int ends_blank = (units != EMBED_NULL) && (length != 0ULL) &&
                               EMBED_CALL(text_table.white, TextCfg, .character = units[length - 1ULL]);
        EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
        const unsigned short *const next = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                      .line = line + 1ULL, .length_out = &length);
        unsigned long long lead = 0ULL;
        while ((next != EMBED_NULL) && (lead < length) &&
               EMBED_CALL(text_table.white, TextCfg, .character = next[lead]))
        {
            lead += 1ULL;
        }
        const int spaced = !((lead == length) || ((next != EMBED_NULL) && (next[lead] == ')')) || ends_blank);
        mmgr_line_put_n(&out, " ", spaced ? 1ULL : 0ULL);
        if ((line + 1ULL < last) && (next != EMBED_NULL) && (length > lead))
        {
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &out, .units = next + lead,
                       .count = length - lead);
        }
        EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = next);
        lead_last = lead;
    }
    const unsigned long long length = mmgr_line_finish(&out);
    EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = (Position){first, col},
               .to = (Position){last, lead_last}, .text = cell, .length = length, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_vim_owner);
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
               .place = (Position){first, col});
}

static void cli_vim_search(const CliVimCtx *args)
{
    const unsigned int search_part =
        EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_SEARCH);
    if (!EMBED_CALL(cli_vim_internal.part_put, CliVimCtx, .part = search_part, .text = args->text,
                    .length = args->length))
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_cli_vim_state.view,
        .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) + EMBED_OFFSETOF(CliVimView, searched),
        .src = &(int){1},
        .bytes = EMBED_SIZEOF(int)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                      EMBED_OFFSETOF(CliVimView, searched_back),
                            .src = &(int){args->back},
                            .bytes = EMBED_SIZEOF(int)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                            .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                      EMBED_OFFSETOF(CliVimView, searched_word),
                            .src = &(int){args->word_text},
                            .bytes = EMBED_SIZEOF(int)});
    Position to = {0ULL, 0ULL};
    if (EMBED_CALL(cli_view_vim.find, CliViewVimCfg, .key = args->key, .text = args->text, .length = args->length,
                   .from = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key),
                   .back = args->back, .word_text = args->word_text, .place = &to))
    {
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = to);
    }
}

// the register that the command names, put at the cursor `count` times, before it for P. Whole lines go on the line
// below or above, and characters after the cursor's character or before it
EMBED_INLINE void commands_paste(const CliVimCtx *args)
{
    const CliVimState *const state = &s_cli_vim_state;
    const CliVimCommand *const command = args->command;
    const unsigned int at = EMBED_CALL(commands_register_at, CliVimCtx, .register_name = command->register_name);
    if (at >= CLI_VIM_REGISTERS)
    {
        return;
    }
    CliVimPart part = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_vim_state.part,
                                                                 .offset = (unsigned long long)at * EMBED_SIZEOF(part),
                                                                 .dst = &part,
                                                                 .bytes = EMBED_SIZEOF(part)});
    const unsigned long long length = part.length;
    if (length == 0ULL)
    {
        return;
    }
    const int lines = state->register_lines[at] != 0u;
    const int before = args->back;
    const unsigned long long times = command->counted ? command->count : 1ULL;
    const unsigned long long bytes = (times * (length + 1ULL)) + 1ULL;
    // the register's text copied out of the cell, and the paste positioned after it in the same cell of the call's own
    char *const cell = g_platform_guard->temporary_buf_alloc(bytes + length + 2ULL, g_vim_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    char *const retained = cell + bytes + 1ULL;
    (void)EMBED_CALL(cli_vim_internal.part_copy, CliVimCtx, .part = at, .bytes_out = retained, .length = length + 1ULL);
    VerbaLinea out = {cell, bytes + 1ULL, 0ULL};
    mmgr_line_put_n(&out, "\n", (lines && !before) ? 1ULL : 0ULL);
    for (unsigned long long time = 0ULL; time < times; time += 1ULL)
    {
        mmgr_line_put_n(&out, "\n", (lines && (time > 0ULL)) ? 1ULL : 0ULL);
        mmgr_line_put_n(&out, retained, length);
    }
    mmgr_line_put_n(&out, "\n", (lines && before) ? 1ULL : 0ULL);
    const unsigned long long written = mmgr_line_finish(&out);
    const Position head = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
    const unsigned long long line_length = EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = head.line);
    if (lines)
    {
        const Position where = before ? (Position){head.line, 0ULL} : (Position){head.line, line_length};
        EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = where, .to = where, .text = cell,
                   .length = written, .err_msg = args->err_msg);
        const unsigned long long line = before ? head.line : head.line + 1ULL;
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
                   .place = (Position){line, EMBED_CALL(cli_vim_motions_internal.first_character, CliVimCtx,
                                                        .key = args->key, .line = line)});
    }
    else
    {
        const Position where = {head.line, (before || (line_length == 0ULL)) ? head.col : head.col + 1ULL};
        EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = where, .to = where, .text = cell,
                   .length = written, .err_msg = args->err_msg);
        // the view's cursor is after the text the edit put in
        const Position after = EMBED_CALL(commands_cursor, CliVimCtx, .key = args->key);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
                   .place = (Position){after.line, (after.col > 0ULL) ? after.col - 1ULL : 0ULL});
    }
    g_platform_guard->buf_release(cell, g_vim_owner);
}

// the word under the cursor or after it on its line, searched for as a whole word, back where `back`
EMBED_INLINE void commands_word_searched(const CliVimCtx *args)
{
    const Position head = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = head.line, .length_out = &length);
    if ((units == EMBED_NULL) || (length == 0ULL))
    {
        EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
        return;
    }
    const unsigned long long col = (head.col < length) ? head.col : length - 1ULL;
    unsigned long long start = col + 1ULL;
    while ((start > 0ULL) &&
           (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .character = units[start - 1ULL]) == 1u))
    {
        start -= 1ULL;
    }
    unsigned long long end = col + 1ULL;
    while ((end < length) && (EMBED_CALL(cli_vim_motions_internal.type, CliVimCtx, .character = units[end]) == 1u))
    {
        end += 1ULL;
    }
    const unsigned long long max = (3ULL * (end - start)) + 1ULL;
    char *const word_text = (start != end) ? g_platform_guard->temporary_buf_alloc(max, g_vim_owner) : EMBED_NULL;
    if (word_text == EMBED_NULL)
    {
        EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
        return;
    }
    VerbaLinea out = {word_text, max, 0ULL};
    EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &out, .units = units + start,
               .count = end - start);
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    const unsigned long long written = mmgr_line_finish(&out);
    EMBED_CALL(cli_vim_commands_internal.search, CliVimCtx, .at = args->at, .key = args->key, .text = word_text,
               .length = written, .back = args->back, .word_text = 1);
    g_platform_guard->buf_release(word_text, g_vim_owner);
}

// o and O: a line opened below the cursor's, or above it for O, with its blanks, and insert mode entered on it
EMBED_INLINE void commands_line_opened(const CliVimCtx *args)
{
    const Position head = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
    const unsigned long long length = EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = head.line);
    char *const cell = g_platform_guard->temporary_buf_alloc(length + 2ULL, g_vim_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    const int below = !args->back;
    const unsigned long long lead = EMBED_CALL(commands_lead, CliVimCtx, .key = args->key, .line = head.line,
                                               .bytes_out = cell + (below ? 1ULL : 0ULL), .count = length);
    cell[below ? 0ULL : lead] = '\n';
    const Position where = below ? (Position){head.line, length} : (Position){head.line, 0ULL};
    EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = where, .to = where, .text = cell,
               .length = lead + 1ULL, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_vim_owner);
    EMBED_CALL(cli_vim_commands_internal.insert_at, CliVimCtx, .at = args->at, .key = args->key,
               .place = (Position){below ? head.line + 1ULL : head.line, lead});
}

// x X D C s ~ r: the characters under and after the cursor, before it, to the line's end, changed, turned or replaced,
// `count` of them
EMBED_INLINE void commands_characters(const CliVimCtx *args)
{
    const CliVimCommand *const command = args->command;
    const Position head = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
    const unsigned long long times = command->counted ? command->count : 1ULL;
    const unsigned long long length = EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = head.line);
    const Position ahead = {head.line, (head.col + times < length) ? head.col + times : length};
    const unsigned int name = command->name;
    if (((name == 'x') || (name == 's')) && (length != 0ULL))
    {
        const CliVimSpan span = {1, head, ahead, 0};
        EMBED_CALL(cli_vim_commands_internal.apply, CliVimCtx, .at = args->at, .key = args->key,
                   .name = (name == 'x') ? 'd' : 'c', .span_read = &span, .register_name = command->register_name,
                   .err_msg = args->err_msg);
    }
    else if (name == 's')
    {
        EMBED_CALL(cli_vim_commands_internal.insert_at, CliVimCtx, .at = args->at, .key = args->key, .place = head);
    }
    else if ((name == 'X') && (head.col > 0ULL))
    {
        const CliVimSpan span = {1, {head.line, (head.col > times) ? head.col - times : 0ULL}, head, 0};
        EMBED_CALL(cli_vim_commands_internal.apply, CliVimCtx, .at = args->at, .key = args->key, .name = 'd',
                   .span_read = &span, .register_name = command->register_name, .err_msg = args->err_msg);
    }
    else if ((name == 'D') || (name == 'C'))
    {
        const unsigned long long lines = EMBED_CALL(cli_vim_motions_internal.lines, CliVimCtx, .key = args->key);
        const unsigned long long last_line = (lines > 0ULL) ? lines - 1ULL : 0ULL;
        const unsigned long long last =
            ((last_line - head.line) > (times - 1ULL)) ? head.line + times - 1ULL : last_line;
        const CliVimSpan span = {
            1, head, {last, EMBED_CALL(commands_length, CliVimCtx, .key = args->key, .line = last)}, 0};
        EMBED_CALL(cli_vim_commands_internal.apply, CliVimCtx, .at = args->at, .key = args->key,
                   .name = (name == 'D') ? 'd' : 'c', .span_read = &span, .register_name = command->register_name,
                   .err_msg = args->err_msg);
    }
    else if ((name == '~') && (length != 0ULL))
    {
        EMBED_CALL(cli_vim_commands_internal.case_turned, CliVimCtx, .key = args->key, .from = head, .to = ahead,
                   .err_msg = args->err_msg);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key, .place = ahead);
    }
    else if ((name == 'r') && (head.col + times <= length))
    {
        char bytes[4];
        const unsigned long long character_bytes = EMBED_CALL(cli_vim_internal.character_written, CliVimCtx,
                                                              .character = command->character, .bytes_out = bytes);
        char *const cell = g_platform_guard->temporary_buf_alloc((times * character_bytes) + 1ULL, g_vim_owner);
        if (cell == EMBED_NULL)
        {
            return;
        }
        VerbaLinea out = {cell, (times * character_bytes) + 1ULL, 0ULL};
        for (unsigned long long time = 0ULL; time < times; time += 1ULL)
        {
            mmgr_line_put_n(&out, bytes, character_bytes);
        }
        const unsigned long long written = mmgr_line_finish(&out);
        EMBED_CALL(commands_edit, CliVimCtx, .key = args->key, .from = head,
                   .to = (Position){head.line, head.col + times}, .text = cell, .length = written,
                   .err_msg = args->err_msg);
        g_platform_guard->buf_release(cell, g_vim_owner);
        EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
                   .place = (Position){head.line, head.col + times - 1ULL});
    }
}

// u and Ctrl+R: the view's last step undone, or its next redone, `count` times, the cursor put where the view left it
EMBED_INLINE void commands_stepped(const CliVimCtx *args)
{
    const CliVimCommand *const command = args->command;
    const unsigned long long times = command->counted ? command->count : 1ULL;
    for (unsigned long long time = 0ULL; time < times; time += 1ULL)
    {
        (void)EMBED_CALL(cli_view_vim.step, CliViewVimCfg, .key = args->key, .redo = command->name == CLI_VIM_REDO,
                         .err_msg = args->err_msg);
    }
    EMBED_CALL(cli_vim_motions_internal.put, CliVimCtx, .at = args->at, .key = args->key,
               .place = EMBED_CALL(commands_cursor, CliVimCtx, .key = args->key));
}

// i a I A: insert mode at the cursor, after its character, at the line's first character that is not blank, or at its
// end
EMBED_INLINE void commands_inserted(const CliVimCtx *args)
{
    const Position head = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
    unsigned long long length = 0ULL;
    const unsigned short *const units = EMBED_CALL(cli_vim_motions_internal.line, CliVimCtx, .key = args->key,
                                                   .line = head.line, .length_out = &length);
    unsigned long long first = 0ULL;
    while ((units != EMBED_NULL) && (first < length) &&
           EMBED_CALL(text_table.white, TextCfg, .character = units[first]))
    {
        first += 1ULL;
    }
    EMBED_CALL(cli_vim_motions_internal.line_end, CliVimCtx, .units = units);
    Position place = head;
    if (args->name == 'a')
    {
        place.col = (head.col + 1ULL < length) ? head.col + 1ULL : length;
    }
    else if (args->name == 'I')
    {
        place.col = first;
    }
    else if (args->name == 'A')
    {
        place.col = length;
    }
    EMBED_CALL(cli_vim_commands_internal.insert_at, CliVimCtx, .at = args->at, .key = args->key, .place = place);
}

static void cli_vim_command_run(const CliVimCtx *args)
{
    const CliVimCommand *const command = args->command;
    const unsigned int name = command->name;
    const unsigned long long times = command->counted ? command->count : 1ULL;
    if ((name == 'x') || (name == 'X') || (name == 'D') || (name == 'C') || (name == 's') || (name == '~') ||
        (name == 'r'))
    {
        EMBED_CALL(commands_characters, CliVimCtx, .at = args->at, .key = args->key, .command = command,
                   .err_msg = args->err_msg);
    }
    else if ((name == 'Y') || (name == 'S'))
    {
        const CliVimCommand lines = {
            CLI_VIM_PARSE_WHOLE, command->register_name, 1, times, (name == 'Y') ? 'y' : 'c', 0u, 0u, 0u, 0u, 1, 0};
        EMBED_CALL(cli_vim_commands_internal.operate, CliVimCtx, .at = args->at, .key = args->key, .command = &lines,
                   .err_msg = args->err_msg);
    }
    else if (name == 'J')
    {
        EMBED_CALL(cli_vim_commands_internal.join, CliVimCtx, .at = args->at, .key = args->key,
                   .line = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key).line,
                   .count = (times > 2ULL) ? times : 2ULL, .err_msg = args->err_msg);
    }
    else if ((name == 'p') || (name == 'P'))
    {
        EMBED_CALL(commands_paste, CliVimCtx, .at = args->at, .key = args->key, .command = command, .back = name == 'P',
                   .err_msg = args->err_msg);
    }
    else if ((name == 'u') || (name == CLI_VIM_REDO))
    {
        EMBED_CALL(commands_stepped, CliVimCtx, .at = args->at, .key = args->key, .command = command,
                   .err_msg = args->err_msg);
    }
    else if ((name == 'i') || (name == 'a') || (name == 'I') || (name == 'A'))
    {
        EMBED_CALL(commands_inserted, CliVimCtx, .at = args->at, .key = args->key, .name = name);
    }
    else if ((name == 'o') || (name == 'O'))
    {
        EMBED_CALL(commands_line_opened, CliVimCtx, .at = args->at, .key = args->key, .back = name == 'O',
                   .err_msg = args->err_msg);
    }
    else if ((name == 'v') || (name == 'V'))
    {
        const Position head = EMBED_CALL(cli_vim_motions_internal.head, CliVimCtx, .at = args->at, .key = args->key);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, visual_anchor),
                                .src = &(Position){head.line, head.col},
                                .bytes = EMBED_SIZEOF(Position)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, visual_head),
                                .src = &(Position){head.line, head.col},
                                .bytes = EMBED_SIZEOF(Position)});
        EMBED_CALL(cli_vim_internal.mode_set, CliVimCtx, .at = args->at,
                   .mode = (name == 'v') ? CLI_VIM_VISUAL : CLI_VIM_LINE);
        EMBED_CALL(cli_vim_commands_internal.chosen_drawn, CliVimCtx, .at = args->at, .key = args->key);
    }
    else if ((name == '/') || (name == '?'))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, prompt_open),
                                .src = &(int){1},
                                .bytes = EMBED_SIZEOF(int)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cli_vim_state.view,
                                .offset = ((unsigned long long)(args->at) * EMBED_SIZEOF(CliVimView)) +
                                          EMBED_OFFSETOF(CliVimView, prompt_back),
                                .src = &(int){name == '?'},
                                .bytes = EMBED_SIZEOF(int)});
        (void)EMBED_CALL(
            cli_vim_internal.part_put, CliVimCtx,
            .part = EMBED_CALL(cli_vim_internal.part_of, CliVimCtx, .at = args->at, .part = CLI_VIM_PART_PROMPT),
            .text = "", .length = 0ULL);
    }
    else if ((name == '*') || (name == '#'))
    {
        EMBED_CALL(commands_word_searched, CliVimCtx, .at = args->at, .key = args->key, .back = name == '#');
    }
}
