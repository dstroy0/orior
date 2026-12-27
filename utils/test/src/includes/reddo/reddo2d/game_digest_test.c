// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_digest_test.c: the check that the example games play the same steps in each build. One runner plays the demo and
// then the lights example with no window, each with its keys. A hash goes over the digest of the world after each step,
// and it must be the hash that the table holds for the game. The runner also draws some of the steps, each game in the
// cells that the game before it gave back.
//
// A change that must move a world also changes the hash. The line of the hash gives the number for the table
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../../../includes/reddo/reddo2d/runner.h"
#include "../../../ui/cli/cli_check.h"

// the steps from one draw of the check to the next
#define DIGEST_DRAWN 80u

// the start and the factor of a FNV-1a hash of 64 bits
#define DIGEST_START 0xcbf29ce484222325ULL
#define DIGEST_FACTOR 0x100000001b3ULL

// A key of a play: the step that it goes down or up at, its name, and 1 where it goes down
typedef struct
{
    unsigned int step;
    const char *name;
    unsigned int down;
} DigestKey;

// A play: the name and the path of the game from the folder that the check runs in, build/reddo2d_test. Then its keys
// with their count, its steps, the scale of its view, and the hash of its digests
typedef struct
{
    const char *name;
    const char *path;
    const DigestKey *keys;
    unsigned int count;
    unsigned int steps;
    unsigned int scale;
    unsigned long long hash;
} DigestPlay;

static Reddo2dRunner s_runner;

// the keys of the play of the demo window (harness_reddo2d.py)
static const DigestKey s_demo[] = {
    {10u, "D", 1u},     {60u, "D", 0u},     {70u, "F", 1u},  {71u, "F", 0u},  {90u, "U", 1u},  {100u, "H", 1u},
    {101u, "H", 0u},    {130u, "U", 0u},    {140u, "G", 1u}, {141u, "G", 0u}, {180u, "R", 1u}, {181u, "R", 0u},
    {230u, "W", 1u},    {238u, "H", 1u},    {239u, "H", 0u}, {246u, "W", 0u}, {300u, "T", 1u}, {301u, "T", 0u},
    {330u, "Left", 1u}, {360u, "Left", 0u}, {362u, "K", 1u}, {363u, "K", 0u}, {420u, "S", 1u}, {425u, "G", 1u},
    {426u, "G", 0u},    {460u, "S", 0u},    {520u, "E", 1u}, {521u, "E", 0u}, {600u, "J", 1u}, {601u, "J", 0u},
};

// the keys of the play of the lights example (harness_reddo2d.py)
static const DigestKey s_lights[] = {{20u, "A", 1u}, {40u, "A", 0u}, {50u, "D", 1u}, {51u, "D", 0u}};

static const DigestPlay s_plays[] = {
    {"demo", "../../examples/reddo2d/demo.game", s_demo, EMBED_SIZEOF(s_demo) / EMBED_SIZEOF(s_demo[0]), 640u, 2u,
     5325773730990988012ULL},
    {"lights", "../../examples/reddo2d/lights.game", s_lights, EMBED_SIZEOF(s_lights) / EMBED_SIZEOF(s_lights[0]), 400u,
     1u, 11350100629646309345ULL},
};

// `hash` with the digest of the world of the runner after its step
static unsigned long long digest_folded(unsigned long long hash)
{
    unsigned char digest[REDDO2D_DIGEST_BYTES];
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_runner.world, .digest_out = digest);
    for (unsigned int at = 0u; at < REDDO2D_DIGEST_BYTES; at += 1u)
    {
        hash = (hash ^ digest[at]) * DIGEST_FACTOR;
    }
    return hash;
}

// the line of the hash of the play `play`
static void digest_said(const DigestPlay *play, unsigned long long hash)
{
    char text[128];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "  the hash of ");
    mmgr_line_put(&line, play->name);
    mmgr_line_put(&line, " is ");
    mmgr_line_decimal(&line, hash, 1u);
    mmgr_line_ch(&line, '\n');
    const embed_word length = mmgr_line_finish(&line);
    (void)platform_line_out_put(text, (unsigned long long)length);
}

// the game of `play` played with its keys, its steps hashed, and some of them drawn
static void play_checked(const DigestPlay *play)
{
    const char *refused = "";
    unsigned int at_line = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_runner, .path = play->path,
                   .owner = g_view_owner, .width = 320u * play->scale, .height = 180u * play->scale, .width_max = 3440u,
                   .height_max = 1440u, .path_out = &refused, .line_out = &at_line);
    cli_check(answer == REDDO2D_READ, play->name);
    if (answer != REDDO2D_READ)
    {
        cli_check(0, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
        return;
    }
    EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_runner);
    unsigned int next = 0u;
    unsigned long long hash = DIGEST_START;
    for (unsigned int step = 0u; step < play->steps; step += 1u)
    {
        for (; (next < play->count) && (play->keys[next].step == step); next += 1u)
        {
            EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_runner.world, .name = play->keys[next].name,
                       .down = play->keys[next].down);
        }
        (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
        hash = digest_folded(hash);
        if ((step % DIGEST_DRAWN) == 0u)
        {
            CompositorRect box = {0, 0, 0, 0};
            CompositorRect made = {0, 0, 0, 0};
            // a side of the view is below 32768 pixels
            EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner,
                       .clip = {0, 0, (int)s_runner.view.width, (int)s_runner.view.height}, .box_out = &box,
                       .made_out = &made);
        }
    }
    digest_said(play, hash);
    cli_check(hash == play->hash, "each step of the game has the digest of the table");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_plays) / EMBED_SIZEOF(s_plays[0])); at += 1u)
    {
        play_checked(&s_plays[at]);
    }
    return cli_on_check();
}
