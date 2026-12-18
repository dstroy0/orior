// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// replay_test.c: the check of the record of a play and its play again. A record of two steps goes to a file. It holds
// a key that goes down, a repeat that does not go, and a blur. Then it holds an axis of a pad and a key that comes up,
// and the digest of each step. The play again reads it, gives the inputs of each step in their order, and finds a
// digest that differs.
//
// Last, records each stop the read at a line. One is of another game, and one has a digest that does not read. One has
// a step that goes back, one has a word of no form, and one has a key with no state. A blur alone reads, and a blur
// with a word after it stops
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/replay.h"
#include "../../../ui/cli/cli_check.h"

static char s_root[CLI_PATH_MAX_LEN];
static Reddo2dGame s_game;
static Reddo2dReplay s_replay;
static unsigned char s_digests[2][REDDO2D_DIGEST_BYTES];

// the inputs that the play again gave: their count, and the type, the name and the value of the last
static unsigned int s_given;
static unsigned int s_type;
static char s_name[REDDO2D_CHAIN_BYTES];
static int s_value;

// an input of the play again kept
static void input_kept(void *context, const GuiInput *input)
{
    (void)context;
    s_given += 1u;
    s_type = input->type;
    s_value = input->value;
    VerbaLinea line = {s_name, sizeof(s_name), 0ULL};
    mmgr_line_put(&line, (input->name != NULL) ? input->name : "");
    (void)mmgr_line_finish(&line);
}

// the path `relative` of the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = {path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// the record at the file `relative` read: the answer, and its line into `line`
static unsigned int read_of(const char *relative, unsigned int *line)
{
    char path[CLI_PATH_MAX_LEN];
    path_of(relative, path);
    return EMBED_CALL(reddo2d_replay.read, Reddo2dReplayCfg, .replay = &s_replay, .game_read = &s_game, .path = path,
                      .owner = g_cli_view_owner, .line_out = line);
}

// the text `text` written to the file `relative`, then read as a record: the answer, and its line into `line`
static unsigned int text_read(const char *relative, const char *text, unsigned int *line)
{
    char path[CLI_PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, text,
                                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CLI_PATH_MAX_LEN));
    return read_of(relative, line);
}

// the inputs of the play again before the step `step` given
static unsigned int given_at(unsigned long long step)
{
    s_given = 0u;
    return EMBED_CALL(reddo2d_replay.given, Reddo2dReplayCfg, .replay = &s_replay, .step = step,
                      .input_put = input_kept);
}

static void record_checked(void)
{
    cli_check_folder("replay_tree", s_root);
    VerbaLinea name = {s_game.name, sizeof(s_game.name), 0ULL};
    mmgr_line_put(&name, "demo");
    (void)mmgr_line_finish(&name);
    for (unsigned int at = 0u; at < REDDO2D_DIGEST_BYTES; at += 1u)
    {
        s_digests[0][at] = (unsigned char)at;
        s_digests[1][at] = (unsigned char)(0xffu - at);
    }
    EMBED_CALL(reddo2d_replay.begun, Reddo2dReplayCfg, .replay = &s_replay, .game_read = &s_game,
               .owner = g_cli_view_owner);
    EMBED_CALL(reddo2d_replay.input_put, Reddo2dReplayCfg, .replay = &s_replay, .step = 0u,
               .input = GUI_KEY_PRESSED_INPUT("Left", 0u, 0u));
    EMBED_CALL(reddo2d_replay.input_put, Reddo2dReplayCfg, .replay = &s_replay, .step = 0u,
               .input = GUI_KEY_PRESSED_INPUT("Left", 0u, 1u));
    EMBED_CALL(reddo2d_replay.input_put, Reddo2dReplayCfg, .replay = &s_replay, .step = 0u,
               .input = &(GuiInput){.type = GUI_INPUT_BLUR});
    EMBED_CALL(reddo2d_replay.input_put, Reddo2dReplayCfg, .replay = &s_replay, .step = 0u,
               .input = &(GuiInput){.type = GUI_INPUT_PAD_AXIS, .pad = 1u, .control = 2u, .value = -12000});
    EMBED_CALL(reddo2d_replay.digest_put, Reddo2dReplayCfg, .replay = &s_replay, .step = 0u, .digest = s_digests[0]);
    EMBED_CALL(reddo2d_replay.input_put, Reddo2dReplayCfg, .replay = &s_replay, .step = 1u,
               .input = GUI_KEY_RELEASED_INPUT("Left", 0u));
    EMBED_CALL(reddo2d_replay.digest_put, Reddo2dReplayCfg, .replay = &s_replay, .step = 1u, .digest = s_digests[1]);
    char path[CLI_PATH_MAX_LEN];
    path_of("demo.replay", path);
    cli_check(EMBED_CALL(reddo2d_replay.written, Reddo2dReplayCfg, .replay = &s_replay, .path = path) == REDDO2D_READ,
              "the record goes to its file");
    unsigned int line = 0u;
    cli_check((read_of("demo.replay", &line) == REDDO2D_READ) && (s_replay.count == 6u) && (s_replay.last == 1u),
              "the play again reads each line of the record, and the repeat of a key is not among them");
    cli_check((given_at(0u) == 3u) && (s_type == GUI_INPUT_PAD_AXIS) && (s_value == -12000),
              "the play again gives the inputs of a step in their order");
    cli_check(EMBED_CALL(reddo2d_replay.checked, Reddo2dReplayCfg, .replay = &s_replay, .step = 0u,
                         .digest = s_digests[0]) == 1u,
              "the digest of a step that is the same is the digest of the record");
    cli_check((given_at(1u) == 1u) && (s_type == GUI_INPUT_KEY_RELEASED) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_name, .other = "Left", .bytes = 5u) == 0),
              "a key that comes up gives its name");
    cli_check(EMBED_CALL(reddo2d_replay.checked, Reddo2dReplayCfg, .replay = &s_replay, .step = 1u,
                         .digest = s_digests[0]) == 0u,
              "a digest that differs from the record is found at its step");
    cli_check((given_at(2u) == 0u) && (EMBED_CALL(reddo2d_replay.checked, Reddo2dReplayCfg, .replay = &s_replay,
                                                  .step = 2u, .digest = s_digests[0]) == 1u),
              "a step past the record gives no input and has no digest");
    EMBED_CALL(reddo2d_replay.ended, Reddo2dReplayCfg, .replay = &s_replay, .owner = g_cli_view_owner);
}

static void refusals_checked(void)
{
    unsigned int line = 0u;
    cli_check((text_read("other.replay", "replay other\n0 key Left pressed\n", &line) == REDDO2D_NO_HEAD) &&
                  (line == 1u),
              "a record of another game stops at its head");
    cli_check((text_read("digest.replay", "replay demo\n\n0 digest 00zz\n", &line) == REDDO2D_NUMBER) && (line == 3u),
              "a digest that does not read stops at its line");
    cli_check(
        (text_read("back.replay", "replay demo\n2 key Left pressed\n1 key Left released\n", &line) == REDDO2D_RANGE) &&
            (line == 3u),
        "a step before the step of the line before it stops at its line");
    cli_check((text_read("word.replay", "replay demo\n0 pad 0 wobble 1 2\n", &line) == REDDO2D_UNKNOWN) && (line == 2u),
              "a word of no form of the record stops at its line");
    cli_check((text_read("short.replay", "replay demo\n0 key Left\n", &line) == REDDO2D_UNKNOWN) && (line == 2u),
              "a key with no state stops at its line");
    cli_check((text_read("blur.replay", "replay demo\n0 blur\n", &line) == REDDO2D_READ) && (given_at(0u) == 1u) &&
                  (s_type == GUI_INPUT_BLUR),
              "a blur reads, and the play again gives it at its step");
    EMBED_CALL(reddo2d_replay.ended, Reddo2dReplayCfg, .replay = &s_replay, .owner = g_cli_view_owner);
    cli_check((text_read("blurred.replay", "replay demo\n0 blur now\n", &line) == REDDO2D_UNKNOWN) && (line == 2u),
              "a blur with a word after it stops at its line");
    cli_check((read_of("gone.replay", &line) == REDDO2D_UNREAD) && (s_replay.lines == NULL),
              "a record that is not there takes no cell");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    record_checked();
    refusals_checked();
    return cli_on_check();
}
