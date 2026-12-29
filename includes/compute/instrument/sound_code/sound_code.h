// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_code.h: a recording as two fields of bits for each 10 ms, by four facts about how a person hears.
//
// A vowel is a row of harmonics under an envelope. Two recordings of one vowel have the same envelope, and the
// harmonics stand where the pitch of the speaker puts them. The code thus takes the spectrum and smooths the harmonics
// off it.
//
// A person hears some frequencies better than others, and each ear is different. The loss of a listener can come in as
// an audiogram. The loudness of a band is the cube root of its power.
//
// A sound from a small speaker and the same sound from a large one differ by a scale of the whole spectrum. The bands
// have even steps in the logarithm of the frequency, and that scale is a shift along them. The amounts of a Fourier
// transform along the bands do not change with a shift. The segment field has those amounts.
//
// Pitch has a sense of its own, as stress does. The prosody field has the loudness and the pitch against the middle of
// the speaker. It also has the change of the pitch, and how much of a voice is in the frame.
//
// Each bit is 1 where its number is above the median of the whole recording. The numbers of the segment field turn onto
// axes that do not vary together first, from the axis with the most variance down. The first bits of that field are
// thus the best code of their count
#ifndef SOUND_CODE_H
#define SOUND_CODE_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The bits of the two fields. The smooth envelope has SOUND_CODE_TERMS terms with its mean, and the bits of the segment
// field from that number on are 0
#define SOUND_CODE_SEGMENT 24u
#define SOUND_CODE_PROSODY 4u
#define SOUND_CODE_TERMS 20u
// the frequencies of an audiogram, from 250 Hz up by octaves
#define SOUND_CODE_TEST 6u
// the seconds from one frame to the next
#define SOUND_CODE_HOP 0.010

// The bits of each frame, one byte for each bit, the frames one after another. `segment` and `prosody` are one cell of
// the owner at `place`, which sound_code_released gives back
typedef struct
{
    unsigned char *segment;
    unsigned char *prosody;
    unsigned int frames;
    unsigned int place;
} SoundCode;

typedef enum
{
    SOUND_CODE_NO_ROOM = -1, // the pool cannot meet a cell, or the axes do not settle
    SOUND_CODE_SHORT = 0,    // the recording is shorter than one window
    SOUND_CODE_MADE = 1
} SoundCodeAnswer;

// The code of `count` samples at `rate` in a second. `loss` is the loss of a listener in decibels at each frequency of
// the audiogram, or EMBED_NULL for none
SoundCodeAnswer sound_code_made(const double *samples, unsigned int count, unsigned int rate, const double *loss,
                                unsigned int place, SoundCode *code);
void sound_code_released(SoundCode *code);

// The pool that sound_code_made takes for a recording, beside the samples
unsigned long long sound_code_bytes(unsigned int count, unsigned int rate);

// How a field uses its states: how many of them come, the entropy in bits, and the total variation from an even use
typedef struct
{
    unsigned int states;
    double entropy;
    double from_even;
} SoundCodeUse;

// The use of the first `width` bits of a field whose frames have `bits` bits. `room` has two places for each frame
void sound_code_use(const unsigned char *field, unsigned int frames, unsigned int bits, unsigned int width,
                    unsigned int *room, SoundCodeUse *use);

EMBED_END_DECLS
#endif
