// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_audio.c: the bank, the mixer and the device of the editor. The device reads the sounds on a thread of its
// own. Thus the device closes before the bank changes, and it opens again at the next sound.
//
// The list of the Audio pane is here too, with the peaks of each sound. The pane draws the wave of a sound from them
// (skeletonview_audio.c)
#include "skeleton_audio.h"

#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The sound of the editor: the bank with the digest of its files, and 1 after its read. Then the keys with their
// count, and the mixer with its device. Next are the volume in percent and 1 where all is silent. Last is the owner of
// the cells of the bank
typedef struct
{
    Reddo2dSoundBank bank;
    unsigned char digest[REDDO2D_BANK_DIGEST];
    int banked;
    R2dSkeletonAudioKey keys[R2D_SKELETON_AUDIO_KEYS];
    unsigned int count;
    AudioMixer mixer;
    AudioDevice device;
    unsigned int volume;
    unsigned int muted;
    const CellOwner *owner;
} SkeletonAudio;

static SkeletonAudio s_audio = {.volume = R2D_SKELETON_AUDIO_VOLUME_MOST};

// The list of the Audio pane. It holds a bit for each event with its visibility dot off. Next are the places of the
// keys on show, with their count. Then come the first one in the list, the chosen key, and the frames a second. `held`
// is 1 while a drag holds the slider. Last is the cell of the peaks of all sounds, and the first peak of each
typedef struct
{
    unsigned long long hidden[REDDO2D_EVENTS / 64u];
    unsigned int rows[R2D_SKELETON_AUDIO_KEYS];
    unsigned int row_count;
    unsigned int first;
    unsigned int chosen;
    double fps;
    int held;
    embed_u16 *peaks;
    unsigned int peak_first[REDDO2D_BANK_SOUNDS];
} SkeletonAudioList;

static SkeletonAudioList s_list = {.chosen = REDDO2D_NONE};

// The select box of the outputs. The default one is the first of `outputs`, with an empty id. Then come the count, the
// first one in the list, the id of the chosen one, and 1 while the list shows the outputs
typedef struct
{
    AudioOutput outputs[AUDIO_OUTPUTS + 1u];
    unsigned int count;
    unsigned int first;
    char id[AUDIO_OUTPUT_BYTES];
    int choosing;
} SkeletonAudioOutputs;

static SkeletonAudioOutputs s_outputs = {.outputs = {{"", "Default audio device"}}, .count = 1u};
_Static_assert((REDDO2D_EVENTS % 64u) == 0u, "skeleton_audio.c: the bits of the events fill whole words");

// the peaks of a sound of `frames` frames
static unsigned int audio_peaks_counted(unsigned int frames)
{
    return (frames + R2D_SKELETON_AUDIO_PEAK - 1u) / R2D_SKELETON_AUDIO_PEAK;
}

// The peaks of the sound `sound` into its place of the cell. A peak is the strongest sample of its frames, of the left
// and of the right
static void audio_peaks_put(unsigned int sound)
{
    const AudioSound *const read = &s_audio.bank.sounds[sound];
    embed_u16 *const peaks = &s_list.peaks[s_list.peak_first[sound]];
    const unsigned int count = audio_peaks_counted(read->count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int first = at * R2D_SKELETON_AUDIO_PEAK;
        const unsigned int room = read->count - first;
        const unsigned int samples =
            AUDIO_CHANNELS * ((room < R2D_SKELETON_AUDIO_PEAK) ? room : R2D_SKELETON_AUDIO_PEAK);
        const embed_i16 *const from = &read->frames[first * AUDIO_CHANNELS];
        int strongest = 0;
        for (unsigned int each = 0u; each < samples; each += 1u)
        {
            const int sample = from[each];
            const int high = (sample < 0) ? -sample : sample;
            strongest = (high > strongest) ? high : strongest;
        }
        // a sample is 32768 at most, which 16 bits hold
        peaks[at] = (embed_u16)strongest;
    }
}

// The peaks of all sounds of the bank, in one cell at their count. The cell lives as long as the sounds, whose cells
// have the same tier. With no cell the plot is empty
static void audio_peaks_read(void)
{
    embed_word count = 0u;
    for (unsigned int sound = 0u; sound < s_audio.bank.count; sound += 1u)
    {
        // the peaks of a sound are AUDIO_FRAMES_MOST / 64 at most, and those of 256 sounds fit 32 bits
        s_list.peak_first[sound] = (unsigned int)count;
        count += audio_peaks_counted(s_audio.bank.sounds[sound].count);
    }
    if (count == 0u)
    {
        return;
    }
    s_list.peaks = (embed_u16 *)g_platform_guard->persistent_buf_alloc(count * EMBED_SIZEOF(embed_u16), s_audio.owner);
    for (unsigned int sound = 0u; (s_list.peaks != EMBED_NULL) && (sound < s_audio.bank.count); sound += 1u)
    {
        audio_peaks_put(sound);
    }
}

// the keys on show put into the list, and a chosen key that leaves it chosen no more
static void audio_rows_put(void)
{
    unsigned int count = 0u;
    int stays = 0;
    for (unsigned int at = 0u; at < s_audio.count; at += 1u)
    {
        const unsigned int event = s_audio.keys[at].event;
        const int off = ((s_list.hidden[event / 64u] >> (event % 64u)) & 1ULL) != 0ULL;
        s_list.rows[count] = at;
        count += off ? 0u : 1u;
        stays |= !off && (at == s_list.chosen);
    }
    s_list.row_count = count;
    s_list.first = (s_list.first < count) ? s_list.first : 0u;
    s_list.chosen = stays ? s_list.chosen : REDDO2D_NONE;
}

// the volume and the silence of the editor put on the mixer
static void audio_loudness_put(void)
{
    // the volume is 100 at most, and the product fits 32 bits
    EMBED_CALL(audio.loudness, AudioCfg, .mixer = &s_audio.mixer,
               .gain = (embed_i32)((s_audio.volume * (unsigned int)AUDIO_GAIN_ONE) / R2D_SKELETON_AUDIO_VOLUME_MOST));
    EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_audio.mixer,
               .state = (s_audio.muted != 0u) ? AUDIO_MUTED : AUDIO_SOUNDING);
}

// the bank read again where the digest of its files is another one
static void audio_bank_read(const R2dSkeletonAudioCfg *args)
{
    unsigned char digest[REDDO2D_BANK_DIGEST];
    Reddo2dSoundBankCfg bank = {.bank = &s_audio.bank,
                                .skeleton_read = args->skeleton_read,
                                .folder = args->folder,
                                .digest_out = digest,
                                .owner = args->owner};
    const int known = reddo2d_sound_bank.digest(&bank) == REDDO2D_READ;
    if (known && s_audio.banked &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = digest, .other = s_audio.digest, .bytes = EMBED_SIZEOF(digest)) == 0))
    {
        return;
    }
    r2d_skeleton_audio_ended(args);
    s_audio.owner = args->owner;
    // past the bound of the bank, the sounds inside it play
    (void)reddo2d_sound_bank.read(&bank);
    audio_peaks_read();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_audio.digest, .src = digest, .bytes = EMBED_SIZEOF(digest));
    s_audio.banked = known;
}

// the number `value` from -1 to 1 as a gain of the mixer
static embed_i32 audio_gain(double value)
{
    const double kept = (value > 1.0) ? 1.0 : ((value < -1.0) ? -1.0 : value);
    // the product is inside 16 bits and a sign
    return (embed_i32)(kept * (double)AUDIO_GAIN_ONE);
}

void r2d_skeleton_audio_read(const R2dSkeletonAudioCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // the chosen key stays chosen where the text has it at the same place
    const int chosen = s_list.chosen < s_audio.count;
    const unsigned int event_before = chosen ? s_audio.keys[s_list.chosen].event : REDDO2D_NONE;
    const unsigned int place_before = chosen ? s_audio.keys[s_list.chosen].place : 0u;
    s_list.chosen = REDDO2D_NONE;
    s_list.fps = skeleton->fps;
    s_audio.count = 0u;
    audio_bank_read(args);
    if (args->animation >= skeleton->count.animations)
    {
        audio_rows_put();
        return;
    }
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    for (unsigned int at = 0u; (at < animation->keys) && (s_audio.count < R2D_SKELETON_AUDIO_KEYS); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
        const unsigned int event = REDDO2D_SKELETON_INDEX(key->target);
        const unsigned int sound = (key->timeline == REDDO2D_TIMELINE_EVENT) ? s_audio.bank.event[event] : REDDO2D_NONE;
        if (sound == REDDO2D_NONE)
        {
            continue;
        }
        R2dSkeletonAudioKey *const put = &s_audio.keys[s_audio.count];
        *put = (R2dSkeletonAudioKey){.event = event,
                                     .place = EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg,
                                                         .seconds = key->time, .fps = skeleton->fps),
                                     .sound = sound,
                                     .gain = audio_gain(key->value[REDDO2D_EVENT_VOLUME]),
                                     .balance = audio_gain(key->value[REDDO2D_EVENT_BALANCE])};
        (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = put->name, .src = skeleton->events[event].name,
                         .cap = REDDO2D_CHAIN_BYTES);
        const int same = (put->event == event_before) && (put->place == place_before);
        s_list.chosen = same ? s_audio.count : s_list.chosen;
        s_audio.count += 1u;
    }
    audio_rows_put();
}

unsigned int r2d_skeleton_audio_played(const R2dSkeletonAudioCfg *args)
{
    unsigned int started = 0u;
    for (unsigned int at = 0u; at < s_audio.count; at += 1u)
    {
        const R2dSkeletonAudioKey *const key = &s_audio.keys[at];
        const int met = (key->event == args->event) && (key->place >= args->place) &&
                        ((key->place - args->place) < args->parts) && (s_audio.bank.answer[key->sound] == REDDO2D_READ);
        if (!met)
        {
            continue;
        }
        if (s_audio.device.open == 0u)
        {
            EMBED_CALL(audio.mixer_begun, AudioCfg, .mixer = &s_audio.mixer, .sounds = s_audio.bank.sounds,
                       .sounds_count = s_audio.bank.count);
            audio_loudness_put();
            // a system with no device plays with no sound
            (void)EMBED_CALL(audio_device.opened, AudioDeviceCfg, .device = &s_audio.device, .mixer = &s_audio.mixer,
                             .id = s_outputs.id);
        }
        const unsigned int answer = EMBED_CALL(audio.played, AudioCfg, .mixer = &s_audio.mixer, .sound = key->sound,
                                               .gain = key->gain, .balance = key->balance);
        started += (answer == AUDIO_READ) ? 1u : 0u;
    }
    return started;
}

void r2d_skeleton_audio_stopped(const R2dSkeletonAudioCfg *args)
{
    (void)args;
    EMBED_CALL(audio_device.closed, AudioDeviceCfg, .device = &s_audio.device);
}

int r2d_skeleton_audio_sounding(const R2dSkeletonAudioCfg *args)
{
    (void)args;
    return s_audio.device.open != 0u;
}

void r2d_skeleton_audio_loudness(const R2dSkeletonAudioCfg *args)
{
    s_audio.volume = (args->volume < R2D_SKELETON_AUDIO_VOLUME_MOST) ? args->volume : R2D_SKELETON_AUDIO_VOLUME_MOST;
    s_audio.muted = args->muted;
    audio_loudness_put();
}

void r2d_skeleton_audio_ended(const R2dSkeletonAudioCfg *args)
{
    r2d_skeleton_audio_stopped(args);
    if (s_list.peaks != EMBED_NULL)
    {
        g_platform_guard->buf_release(s_list.peaks, s_audio.owner);
        s_list.peaks = EMBED_NULL;
    }
    EMBED_CALL(reddo2d_sound_bank.ended, Reddo2dSoundBankCfg, .bank = &s_audio.bank, .owner = s_audio.owner);
    s_audio.count = 0u;
    s_audio.banked = 0;
    s_list.row_count = 0u;
}

void r2d_skeleton_audio_hidden(const R2dSkeletonAudioCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_list.hidden, .src = args->hidden, .bytes = EMBED_SIZEOF(s_list.hidden));
    audio_rows_put();
}

void r2d_skeleton_audio_view(const R2dSkeletonAudioCfg *args)
{
    *args->shown_out = (R2dSkeletonAudioShown){.keys = s_audio.keys,
                                               .rows = s_list.rows,
                                               .row_count = s_list.row_count,
                                               .first = s_list.first,
                                               .chosen = s_list.chosen,
                                               .sounds = s_audio.bank.sounds,
                                               .fps = s_list.fps,
                                               .volume = s_audio.volume,
                                               .muted = s_audio.muted,
                                               .held = s_list.held,
                                               .outputs = s_outputs.outputs,
                                               .output_count = s_outputs.count,
                                               .output_first = s_outputs.first,
                                               .output = s_outputs.id,
                                               .choosing = s_outputs.choosing};
}

unsigned int r2d_skeleton_audio_picked(const R2dSkeletonAudioCfg *args)
{
    if (args->row >= s_list.row_count)
    {
        return REDDO2D_NONE;
    }
    const unsigned int key = s_list.rows[args->row];
    s_list.chosen = (key == s_list.chosen) ? REDDO2D_NONE : key;
    return key;
}

void r2d_skeleton_audio_choosing(const R2dSkeletonAudioCfg *args)
{
    (void)args;
    s_outputs.choosing = !s_outputs.choosing;
    s_outputs.first = 0u;
    if (s_outputs.choosing)
    {
        s_outputs.count = 1u + EMBED_CALL(audio_device.listed, AudioDeviceCfg, .outputs_out = &s_outputs.outputs[1]);
    }
}

void r2d_skeleton_audio_chosen(const R2dSkeletonAudioCfg *args)
{
    if (args->row >= s_outputs.count)
    {
        return;
    }
    s_outputs.choosing = 0;
    EMBED_CALL(r2d_skeleton_audio.named, R2dSkeletonAudioCfg, .output = s_outputs.outputs[args->row].id);
}

void r2d_skeleton_audio_named(const R2dSkeletonAudioCfg *args)
{
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_outputs.id, .src = args->output, .cap = AUDIO_OUTPUT_BYTES);
    r2d_skeleton_audio_stopped(args);
}

void r2d_skeleton_audio_scrolled(const R2dSkeletonAudioCfg *args)
{
    unsigned int *const first = s_outputs.choosing ? &s_outputs.first : &s_list.first;
    const unsigned int count = s_outputs.choosing ? s_outputs.count : s_list.row_count;
    // the rows are R2D_SKELETON_AUDIO_KEYS at most, and a turn of the wheel is a few rows
    const int most = (int)count - (int)R2D_SKELETON_AUDIO_ROWS;
    const int asked = (int)*first + args->rows;
    const int low = (asked < most) ? asked : most;
    *first = (low > 0) ? (unsigned int)low : 0u;
}

void r2d_skeleton_audio_slid(const R2dSkeletonAudioCfg *args)
{
    s_list.held = 1;
    EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = args->volume, .muted = s_audio.muted);
}

void r2d_skeleton_audio_released(const R2dSkeletonAudioCfg *args)
{
    (void)args;
    s_list.held = 0;
}

float r2d_skeleton_audio_peak(const R2dSkeletonAudioCfg *args)
{
    const unsigned int count = ((args->sound < s_audio.bank.count) && (s_list.peaks != EMBED_NULL))
                                   ? audio_peaks_counted(s_audio.bank.sounds[args->sound].count)
                                   : 0u;
    const unsigned int first = args->from / R2D_SKELETON_AUDIO_PEAK;
    const unsigned int past = (args->to / R2D_SKELETON_AUDIO_PEAK) + 1u;
    const unsigned int last = (past < count) ? past : count;
    unsigned int strongest = 0u;
    for (unsigned int at = first; at < last; at += 1u)
    {
        const unsigned int peak = s_list.peaks[s_list.peak_first[args->sound] + at];
        strongest = (peak > strongest) ? peak : strongest;
    }
    // a peak is 32768 at most, which a float holds
    return (float)strongest / 32768.0f;
}
