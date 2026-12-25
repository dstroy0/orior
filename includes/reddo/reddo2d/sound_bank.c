// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_bank.c: one walk over the events. An event with an audio path takes the sound of an event before it with the
// same path, else its file reads. The table of the sounds is short, and thus the search goes over all of it
#include "sound_bank.h"

#include "../../codecs/blake3/blake3.h"
#include "../../platform/platform.h"
#include "art.h"
#include "memoria_operor/memoria_operor.h"
#include "sound_file.h"

// the ends of the name of a sound file, in the order of Spine, and last the path as it is
static const char *const s_ends[] = {".wav", ".mp3", ".ogg", ""};
#define BANK_ENDS ((unsigned int)(sizeof(s_ends) / sizeof(s_ends[0])))

// the audio path of the event `event` in the text of `skeleton`, with its bytes in `length_out`
static const char *bank_path(const Reddo2dSkeleton *skeleton, unsigned int event, unsigned int *length_out)
{
    const unsigned int *const text = &skeleton->events[event].text[2u * REDDO2D_EVENT_AUDIO];
    *length_out = text[1];
    return skeleton->text + text[0];
}

// 1 where the path `path` starts at the root of a drive or of the file system
static int bank_rooted(const char *path)
{
    return (path[0] == '/') || (path[0] == '\\') || ((path[0] != '\0') && (path[1] == ':'));
}

unsigned int reddo2d_sound_bank_found(const Reddo2dSoundBankCfg *args)
{
    unsigned int answer = REDDO2D_UNREAD;
    for (unsigned int end = 0u; (answer == REDDO2D_UNREAD) && (end < BANK_ENDS); end += 1u)
    {
        VerbaLinea line = mmgr_line_over(args->path_out, REDDO2D_ART_PATH);
        if (!bank_rooted(args->audio))
        {
            mmgr_line_put(&line, args->folder);
            mmgr_line_ch(&line, '/');
        }
        if (args->audio[0] != '\0')
        {
            mmgr_line_put(&line, args->audio);
            mmgr_line_ch(&line, '/');
        }
        (void)mmgr_line_put_n(&line, args->name, args->name_length);
        mmgr_line_put(&line, s_ends[end]);
        const int whole = mmgr_line_finish(&line) != 0u;
        unsigned long long size = 0ULL;
        answer = !whole ? REDDO2D_TEXT_LONG : platform_file_size(args->path_out, &size) ? REDDO2D_READ : REDDO2D_UNREAD;
    }
    return answer;
}

// The place of a sound of `bank` with the audio path of the event `event`, or REDDO2D_NONE
static unsigned int bank_shared(const Reddo2dSoundBank *bank, const Reddo2dSkeleton *skeleton, unsigned int event)
{
    unsigned int length = 0u;
    const char *const path = bank_path(skeleton, event, &length);
    unsigned int shared = REDDO2D_NONE;
    for (unsigned int at = 0u; (shared == REDDO2D_NONE) && (at < bank->count); at += 1u)
    {
        unsigned int other_length = 0u;
        const char *const other = bank_path(skeleton, bank->from[at], &other_length);
        const int same = (other_length == length) &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = path, .other = other, .bytes = length) == 0);
        shared = same ? at : shared;
    }
    return shared;
}

unsigned int reddo2d_sound_bank_read(const Reddo2dSoundBankCfg *args)
{
    Reddo2dSoundBank *const bank = args->bank;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int answer = REDDO2D_READ;
    bank->count = 0u;
    for (unsigned int event = 0u; event < skeleton->count.events; event += 1u)
    {
        unsigned int length = 0u;
        const char *const name = bank_path(skeleton, event, &length);
        bank->event[event] = (length != 0u) ? bank_shared(bank, skeleton, event) : REDDO2D_NONE;
        if ((length == 0u) || (bank->event[event] != REDDO2D_NONE))
        {
            continue;
        }
        if (bank->count == REDDO2D_BANK_SOUNDS)
        {
            answer = REDDO2D_TABLE_FULL;
            continue;
        }
        char path[REDDO2D_ART_PATH];
        const unsigned int found =
            EMBED_CALL(reddo2d_sound_bank.found, Reddo2dSoundBankCfg, .folder = args->folder, .audio = skeleton->audio,
                       .name = name, .name_length = length, .path_out = path);
        const unsigned int at = bank->count;
        bank->sounds[at] = (AudioSound){0};
        bank->cells[at] = NULL;
        bank->from[at] = event;
        bank->answer[at] =
            (found == REDDO2D_READ)
                ? EMBED_CALL(reddo2d_sound_file.read, Reddo2dSoundFileCfg, .path = path, .rate = args->rate,
                             .sound_out = &bank->sounds[at], .cell_out = &bank->cells[at], .owner = args->owner)
                : found;
        bank->event[event] = at;
        bank->count += 1u;
    }
    return answer;
}

unsigned int reddo2d_sound_bank_digest(const Reddo2dSoundBankCfg *args)
{
    _Static_assert(REDDO2D_BANK_DIGEST == BLAKE3_BYTES, "the digest of a bank is one of BLAKE3");
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    PlatformText text;
    // each event puts a path and a time, and the text grows with the events
    platform_text_begun(&text, (unsigned long long)REDDO2D_EVENTS * (REDDO2D_ART_PATH + sizeof(unsigned long long)),
                        (unsigned int)args->owner->place, PLATFORM_TIER_MOVABLE);
    for (unsigned int event = 0u; event < skeleton->count.events; event += 1u)
    {
        unsigned int length = 0u;
        const char *const name = bank_path(skeleton, event, &length);
        if (length == 0u)
        {
            continue;
        }
        char path[REDDO2D_ART_PATH] = "";
        unsigned long long changed = 0ULL;
        if (EMBED_CALL(reddo2d_sound_bank.found, Reddo2dSoundBankCfg, .folder = args->folder, .audio = skeleton->audio,
                       .name = name, .name_length = length, .path_out = path) == REDDO2D_READ)
        {
            (void)platform_file_modified(path, &changed);
        }
        mmgr_line_put(&text.line, path);
        (void)mmgr_line_put_n(&text.line, (const char *)&changed, sizeof(changed));
    }
    const int whole = mmgr_line_ok(&text.line) != 0u;
    if (whole)
    {
        blake3(platform_text_bytes(&text), platform_text_size(&text), args->digest_out);
    }
    platform_text_ended(&text);
    return whole ? REDDO2D_READ : REDDO2D_NO_CELL;
}

void reddo2d_sound_bank_ended(const Reddo2dSoundBankCfg *args)
{
    Reddo2dSoundBank *const bank = args->bank;
    for (unsigned int at = 0u; at < bank->count; at += 1u)
    {
        if (bank->cells[at] != NULL)
        {
            g_platform_guard->buf_release(bank->cells[at], args->owner);
        }
        bank->cells[at] = NULL;
        bank->sounds[at] = (AudioSound){0};
    }
    bank->count = 0u;
}
