// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_sink.h: one file of an export of images. The export opens the file, puts each frame, and closes the file. The
// format of the settings picks the encoder. The file grows on the disk with each frame, and the pool holds one frame at
// a time (export_sink.c)
#ifndef REDDO2D_EXPORT_SINK_H
#define REDDO2D_EXPORT_SINK_H
#include "export_settings.h"

typedef struct Reddo2dExportSinkCfg Reddo2dExportSinkCfg;

// An open file. It holds its settings, its path and its size. Then come the frames that it takes, the frames that it
// has, and the times of those frames. A frame of a video counts once for each of its times. Then come the bytes of each
// frame of a video, and the bytes of the file. Last is the time of the next frame in the parts of a second of the
// format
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
    unsigned long long at;
    unsigned long long shown;
} Reddo2dExportSink;

// The room of one frame of `width` by `height` of the format of `settings_read`. It is 0 for a size or a setting that
// the format does not take
unsigned long long reddo2d_export_sink_room(const Reddo2dExportSinkCfg *args);
// The end of the name of a file of `settings_read`, such as `.gif`
const char *reddo2d_export_sink_extension(const Reddo2dExportSinkCfg *args);
// The file `path` begun as `sink` for `frames` frames of `width` by `height`. A video keeps the bytes of each frame at
// `sizes`, which has room for them. The answer is REDDO2D_READ, or a refusal
unsigned int reddo2d_export_sink_opened(const Reddo2dExportSinkCfg *args);
// The raster `raster` put as the next frame of `sink`. The colors of its pixels carry their alpha, and the call can
// change them. The frame stays for `times` frames, 1 at least. `out` has the `room` bytes of reddo2d_export_sink_room.
// The answer is REDDO2D_READ, REDDO2D_UNWRITTEN, or a refusal of the encoder
unsigned int reddo2d_export_sink_put(const Reddo2dExportSinkCfg *args);
// the file of `sink` closed after its last frame, with `out` as for the call above
unsigned int reddo2d_export_sink_closed(const Reddo2dExportSinkCfg *args);

struct Reddo2dExportSinkCfg
{
    Reddo2dExportSink *sink;
    const Reddo2dExportSettings *settings_read;
    const char *path;
    unsigned int width;
    unsigned int height;
    unsigned int frames;
    unsigned int *sizes;
    Raster *raster;
    unsigned int times;
    unsigned char *out;
    unsigned long long room;
    const CellOwner *owner;
};

typedef struct
{
    unsigned long long (*room)(const Reddo2dExportSinkCfg *args);
    const char *(*extension)(const Reddo2dExportSinkCfg *args);
    unsigned int (*opened)(const Reddo2dExportSinkCfg *args);
    unsigned int (*put)(const Reddo2dExportSinkCfg *args);
    unsigned int (*closed)(const Reddo2dExportSinkCfg *args);
} Reddo2dExportSinkNs;
EMBED_TABLE_LAYOUT(Reddo2dExportSinkNs, room, extension, opened, put, closed);
EMBED_TABLE_STORAGE Reddo2dExportSinkNs reddo2d_export_sink EMBED_UNUSED = {
    .room = reddo2d_export_sink_room,
    .extension = reddo2d_export_sink_extension,
    .opened = reddo2d_export_sink_opened,
    .put = reddo2d_export_sink_put,
    .closed = reddo2d_export_sink_closed,
};

#endif
