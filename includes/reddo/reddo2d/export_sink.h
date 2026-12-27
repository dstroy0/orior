// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_sink.h: one file of an export of images. The export opens the file, puts each frame, and closes the file. The
// format of the settings picks the encoder. The file grows on the disk with each frame, and the pool holds one frame at
// a time (export_sink.c)
#ifndef REDDO2D_EXPORT_SINK_H
#define REDDO2D_EXPORT_SINK_H
#include "export_settings.h"
#include "soundtrack.h"

typedef struct Reddo2dExportSinkCfg Reddo2dExportSinkCfg;

// The samples in a second of the sound of a video, as in Spine. Then the room of the sound of one frame. It has the
// bytes of a chunk, and a second of samples of 16 bits in two channels
#define REDDO2D_EXPORT_SOUND_RATE 44100u
#define REDDO2D_EXPORT_SOUND_BYTES (16u + (REDDO2D_EXPORT_SOUND_RATE * 4u))

// An open file. It holds its settings, its path and its size. Then come the frames that it takes, the frames that it
// has, and the times of those frames. A frame of a video counts once for each of its times.
//
// Then come the bytes of each frame of a video, and those of its sound with the track and the room of the sound. Next
// are the bytes of the file.
// Then comes the time of the next frame in the parts of a second of the format.
//
// The last ones are for a PSD. First is the most bytes of the name of a layer. Then come the bytes of the channels of
// all layers, and the bytes of the merged image. That image waits at the start of `out` from its put to the close
typedef struct
{
    const Reddo2dExportSettings *settings;
    char path[REDDO2D_ART_PATH];
    unsigned int width;
    unsigned int height;
    unsigned int frames;
    unsigned int put;
    unsigned int passed;
    unsigned int *sizes;
    unsigned int *sounds;
    Reddo2dSoundtrack *track;
    unsigned char *sound_room;
    unsigned long long at;
    unsigned long long shown;
    unsigned int names;
    unsigned long long channels;
    unsigned long long merged;
} Reddo2dExportSink;

// The room of one frame of `width` by `height` of the format of `settings_read`. It is 0 for a size or a setting that
// the format does not take
unsigned long long reddo2d_export_sink_room(const Reddo2dExportSinkCfg *args);
// The end of the name of a file of `settings_read`, such as `.gif`
const char *reddo2d_export_sink_extension(const Reddo2dExportSinkCfg *args);
// The file `path` begun as `sink` for `frames` frames of `width` by `height`. A video keeps the bytes of each frame at
// `sizes`, which has room for them. A PSD takes each frame as a layer, whose name has `names` bytes at most. The answer
// is REDDO2D_READ, or a refusal.
//
// A video with sound takes the samples of each frame from `track`, whose room is the REDDO2D_EXPORT_SOUND_BYTES bytes
// at `sound_room`. It keeps the bytes of the sound of each frame at `sounds`. `track` is EMBED_NULL for a file with
// none.
unsigned int reddo2d_export_sink_opened(const Reddo2dExportSinkCfg *args);
// The raster `raster` put as the next frame of `sink`. The colors of its pixels carry their alpha, and the call can
// change them. The frame stays for `times` frames, 1 at least. `out` has the `room` bytes of reddo2d_export_sink_room.
// The answer is REDDO2D_READ, REDDO2D_UNWRITTEN, or a refusal of the encoder.
//
// For a PSD, `name` is the name of the layer, and `blend` is the REDDO2D_BLEND_* of its `slot`. The layer shows where
// `hidden` is 0. A raster with `merged` is the merged image and no layer, and it goes first. Without one, the first
// layer is the merged image too. Each call and the close take the same `out`
unsigned int reddo2d_export_sink_put(const Reddo2dExportSinkCfg *args);
// the file of `sink` closed after its last frame, with `out` as for the call above
unsigned int reddo2d_export_sink_closed(const Reddo2dExportSinkCfg *args);
// The raster `raster` as a frame of the settings `settings_read`, with no file. The bytes that it takes in a file go
// into `size_out`. Its pixels take the colors that a reader of the file shows, and they carry their alpha. `out` is as
// for the put, and the answer is that of the put
unsigned int reddo2d_export_sink_measured(const Reddo2dExportSinkCfg *args);

// the samples of the sound of `settings_read` that pass in the time of `count` frames of a video from its start
unsigned long long reddo2d_export_sink_samples(const Reddo2dExportSinkCfg *args);

struct Reddo2dExportSinkCfg
{
    Reddo2dExportSink *sink;
    const Reddo2dExportSettings *settings_read;
    const char *path;
    unsigned int width;
    unsigned int height;
    unsigned int frames;
    unsigned int *sizes;
    unsigned int *sounds;
    Reddo2dSoundtrack *track;
    unsigned char *sound_room;
    unsigned int count;
    Raster *raster;
    unsigned int times;
    unsigned int names;
    const char *name;
    unsigned int blend;
    unsigned int hidden;
    unsigned int merged;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned long long (*room)(const Reddo2dExportSinkCfg *args);
    const char *(*extension)(const Reddo2dExportSinkCfg *args);
    unsigned int (*opened)(const Reddo2dExportSinkCfg *args);
    unsigned int (*put)(const Reddo2dExportSinkCfg *args);
    unsigned int (*closed)(const Reddo2dExportSinkCfg *args);
    unsigned int (*measured)(const Reddo2dExportSinkCfg *args);
    unsigned long long (*samples)(const Reddo2dExportSinkCfg *args);
} Reddo2dExportSinkNs;
EMBED_TABLE_LAYOUT(Reddo2dExportSinkNs, room, extension, opened, put, closed, measured, samples);
EMBED_TABLE_STORAGE Reddo2dExportSinkNs reddo2d_export_sink EMBED_UNUSED = {
    .room = reddo2d_export_sink_room,
    .extension = reddo2d_export_sink_extension,
    .opened = reddo2d_export_sink_opened,
    .put = reddo2d_export_sink_put,
    .closed = reddo2d_export_sink_closed,
    .measured = reddo2d_export_sink_measured,
    .samples = reddo2d_export_sink_samples,
};

#endif
