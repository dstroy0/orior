// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_audio_test.c: the check of the sound of the skeleton editor. The sound files of the check are silence. A
// play starts the sound of each key in its frame, a stop closes the device, and the end gives each cell back
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../includes/reddo/reddo2d/sheet.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_audio.h"
#include "../cli/cli_check.h"

// the samples of a sound of the check, and the bytes of a WAV file before its data
#define CHECK_SAMPLES 64u
#define CHECK_WAVE_HEAD 44u

static char s_root[PATH_MAX_LEN];
static Reddo2dSheet s_sheet;

void r2d_said(const R2dCfg *args)
{
    (void)args;
}

int r2d_refused(const R2dCfg *args)
{
    (void)args;
    return 1;
}

static const char s_text[] =
    "skeleton box\nsize 40 40\nfps 10\nbone root\nslot root.a attachment square\nskin default\n"
    "attachment root.a.square region\nrect 0 0 10 10 color ff0000ff\nend\nend\n"
    "event step audio step\nevent gone audio gone\nevent plain int 3\n"
    "animation move\ntime 0\nevent step volume 0.5\nevent gone\ntime 0.5\nevent step balance -1\nevent plain\n"
    "time 0.55\nevent step\ntime 1\nroot.translate(px 4 0)\nend\n"
    "animation still\ntime 0\nroot.translate(px 4 0)\nend\n";

// a WAV file `relative` of silence, one channel at 48000 samples a second
static void silence_written(const char *relative)
{
    static const unsigned char s_head[CHECK_WAVE_HEAD] = {
        'R', 'I', 'F',  'F',  164u, 0u, 0u, 0u,   'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16u, 0u,  0u,   0u, 1u, 0u,
        1u,  0u,  128u, 187u, 0u,   0u, 0u, 119u, 1u,  0u,  2u,  0u,  16u, 0u,  'd', 'a', 't', 'a', 128u, 0u, 0u, 0u};
    static unsigned char s_wave[CHECK_WAVE_HEAD + (2u * CHECK_SAMPLES)];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_wave, .src = s_head, .bytes = CHECK_WAVE_HEAD);
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
    cli_check(platform_file_written(path, s_wave, sizeof(s_wave)), relative);
}

// the sounds that the event `event` starts in the frame `frame`
static unsigned int played(unsigned int event, unsigned int frame)
{
    return EMBED_CALL(r2d_skeleton_audio.played, R2dSkeletonAudioCfg, .event = event,
                      .place = frame * REDDO2D_DOPESHEET_PARTS, .parts = REDDO2D_DOPESHEET_PARTS);
}

static void animation_read(unsigned int animation)
{
    EMBED_CALL(r2d_skeleton_audio.read, R2dSkeletonAudioCfg, .skeleton_read = &s_sheet.skeleton, .animation = animation,
               .folder = s_root, .owner = g_r2d_owner);
}

int program_main(int argument_count, char **argument_values)
{
    (void)argument_count;
    (void)argument_values;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("skeleton_audio", s_root);
    silence_written("step.wav");
    const size_t before = mmgr_owner_in_use(g_r2d_owner);
    unsigned int line = 0u;
    unsigned int step = 0u;
    const unsigned int read =
        EMBED_CALL(reddo2d_sheet.read, Reddo2dSheetCfg, .text = s_text, .length = sizeof(s_text) - 1u,
                   .sheet = &s_sheet, .owner = g_r2d_owner, .line_out = &line, .step_out = &step);
    cli_check(read == REDDO2D_READ, "the skeleton of the check reads");
    if (read == REDDO2D_READ)
    {
        // the volume 0 keeps the check silent in each case
        EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = 0u, .muted = 1u);
        animation_read(0u);
        cli_check((played(0u, 0u) == 1u) && (played(0u, 1u) == 0u), "a key starts its sound in its frame alone");
        cli_check(played(0u, 5u) == 2u, "a key between two frames starts its sound with the frame before it");
        cli_check((played(1u, 0u) == 0u) && (played(2u, 5u) == 0u),
                  "a file that is not there and an event with no path start nothing");
        const size_t banked = mmgr_owner_in_use(g_r2d_owner);
        animation_read(0u);
        cli_check((mmgr_owner_in_use(g_r2d_owner) == banked) && (played(0u, 0u) == 1u),
                  "a second read of the same files keeps the sounds");
        EMBED_CALL(r2d_skeleton_audio.stopped, R2dSkeletonAudioCfg, .event = 0u);
        cli_check(!EMBED_CALL(r2d_skeleton_audio.sounding, R2dSkeletonAudioCfg, .event = 0u),
                  "a stop closes the device");
        animation_read(1u);
        cli_check(played(0u, 0u) == 0u, "an animation with no key of an event starts nothing");
        EMBED_CALL(r2d_skeleton_audio.ended, R2dSkeletonAudioCfg, .event = 0u);
    }
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_r2d_owner);
    cli_check(mmgr_owner_in_use(g_r2d_owner) == before, "each cell of the sounds goes back");
    return cli_on_check();
}
