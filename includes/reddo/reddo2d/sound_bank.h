// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_bank.h: the sounds of the events of a skeleton. An event with an audio path plays a file. As in Spine, the
// key `audio` of the skeleton names a folder, and the audio path of the event follows it.
// The path of an event can leave out the end of the name of the file. Two events with one path share one sound
// (sound_bank.c)
#ifndef REDDO2D_SOUND_BANK_H
#define REDDO2D_SOUND_BANK_H
#include "../../platform/platform_pool.h"
#include "../audio/audio.h"
#include "embed_dispatch_layout.h"
#include "skeleton.h"

typedef struct Reddo2dSoundBankCfg Reddo2dSoundBankCfg;

// the sounds of a skeleton at most, and the bytes of the digest of its files
#define REDDO2D_BANK_SOUNDS 256u
#define REDDO2D_BANK_DIGEST 32u

// The bank: the place of the sound of each event, REDDO2D_NONE for an event with no audio path. Then come the count of
// the sounds, the first event of each one, and the answer of its read, REDDO2D_READ where it plays. Last are the cells
// of the sounds and the sounds themselves, as the mixer takes them
typedef struct
{
    unsigned int event[REDDO2D_EVENTS];
    unsigned int count;
    unsigned int from[REDDO2D_BANK_SOUNDS];
    unsigned int answer[REDDO2D_BANK_SOUNDS];
    void *cells[REDDO2D_BANK_SOUNDS];
    AudioSound sounds[REDDO2D_BANK_SOUNDS];
} Reddo2dSoundBank;

// The sounds of the events of `skeleton_read` read into `bank` at `rate` samples a second, AUDIO_RATE for 0. The folder
// of the skeleton file is `folder`. A sound that does not read has its refusal in the bank, and the others play. The
// answer is REDDO2D_READ, or REDDO2D_TABLE_FULL past REDDO2D_BANK_SOUNDS, whose sounds past the bound do not play
unsigned int reddo2d_sound_bank_read(const Reddo2dSoundBankCfg *args);
// The digest of the sound files of the events of `skeleton_read` put into the REDDO2D_BANK_DIGEST bytes at
// `digest_out`. It holds the path of each file and the time of its last change, and thus it is another one where a file
// changes. The answer is REDDO2D_READ, or REDDO2D_NO_CELL with no digest
unsigned int reddo2d_sound_bank_digest(const Reddo2dSoundBankCfg *args);
// the cells of `bank` given back to `owner`. No device can play the sounds at that time
void reddo2d_sound_bank_ended(const Reddo2dSoundBankCfg *args);
// The path of the file that the audio path `name` of `name_length` bytes names, put into `path_out` of REDDO2D_ART_PATH
// bytes. The folder of the skeleton file is `folder`, and `audio` is the folder of its sounds. Spine tries the ends
// `.wav`, `.mp3` and `.ogg`, and then the path as it is. The answer is REDDO2D_READ, REDDO2D_UNREAD where no file is
// there, or REDDO2D_TEXT_LONG
unsigned int reddo2d_sound_bank_found(const Reddo2dSoundBankCfg *args);

struct Reddo2dSoundBankCfg
{
    Reddo2dSoundBank *bank;
    const Reddo2dSkeleton *skeleton_read;
    const char *folder;
    unsigned int rate;
    const char *audio;
    const char *name;
    unsigned int name_length;
    char *path_out;
    unsigned char *digest_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dSoundBankCfg *args);
    void (*ended)(const Reddo2dSoundBankCfg *args);
    unsigned int (*found)(const Reddo2dSoundBankCfg *args);
    unsigned int (*digest)(const Reddo2dSoundBankCfg *args);
} Reddo2dSoundBankNs;
EMBED_TABLE_LAYOUT(Reddo2dSoundBankNs, read, ended, found, digest);
EMBED_TABLE_STORAGE Reddo2dSoundBankNs reddo2d_sound_bank EMBED_UNUSED = {
    .read = reddo2d_sound_bank_read,
    .ended = reddo2d_sound_bank_ended,
    .found = reddo2d_sound_bank_found,
    .digest = reddo2d_sound_bank_digest,
};

#endif
