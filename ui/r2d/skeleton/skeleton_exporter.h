// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_exporter.h: the state of the Export dialog. It keeps the settings of each format, and runs one task at a
// time on a worker: an export, or a picker of the system. The window answers while the task runs. The window thread
// alone makes these calls (skeleton_exporter.c)
#ifndef R2D_SKELETON_EXPORTER_H
#define R2D_SKELETON_EXPORTER_H
#include "../../../includes/reddo/reddo2d/export.h"
#include "../../../includes/reddo/reddo2d/export_settings.h"

// the tasks of the worker, and none
#define R2D_SKELETON_EXPORTER_NONE 0u
#define R2D_SKELETON_EXPORTER_EXPORT 1u
#define R2D_SKELETON_EXPORTER_FOLDER 2u
#define R2D_SKELETON_EXPORTER_LOAD 3u
#define R2D_SKELETON_EXPORTER_SAVE 4u

// The dialog on show: the settings of its format, and the task that runs. Last is the refusal of the last task, empty
// for none
typedef struct
{
    const Reddo2dExportSettings *settings;
    unsigned int task;
    const char *refusal;
    const char *warnings;
    unsigned int warnings_count;
} R2dSkeletonExporterShown;

typedef struct R2dSkeletonExporterCfg R2dSkeletonExporterCfg;

// The skeleton at `path` as the one that the dialog exports. An output that has no folder takes the folder `export`
// beside the skeleton. `woken` runs on the worker at the end of a task, and wakes the window
void r2d_skeleton_exporter_begun(const R2dSkeletonExporterCfg *args);
// the dialog put into `shown_out`
void r2d_skeleton_exporter_shown(const R2dSkeletonExporterCfg *args);
// the format `at` on show. A format with no writer changes nothing
void r2d_skeleton_exporter_formatted(const R2dSkeletonExporterCfg *args);
// a press on the row `at` of the table of skeleton_export.h
void r2d_skeleton_exporter_pressed(const R2dSkeletonExporterCfg *args);
// The text of the row `at` for its field, or of the output folder for an `at` of R2D_SKELETON_EXPORT_ROWS. A row that
// takes no typed text gives NULL. The text lasts until the next call
const char *r2d_skeleton_exporter_text(const R2dSkeletonExporterCfg *args);
// the `length` bytes at `text` put into the row `at`, or into the output folder
void r2d_skeleton_exporter_typed(const R2dSkeletonExporterCfg *args);
// Defaults: the settings of the format on show put back, with their output folder kept. With an `at` of
// R2D_SKELETON_EXPORT_SHOWN, only the settings of its texture packer go back
void r2d_skeleton_exporter_defaulted(const R2dSkeletonExporterCfg *args);
// The picker of the system opened for the task `at`: the output folder, Load or Save. 1, or 0 while a task runs and
// where no worker starts
int r2d_skeleton_exporter_asked(const R2dSkeletonExporterCfg *args);
// The export of the format on show, or that of the last export where `again` is 1. The text comes from the view `key`.
// The current animation is `animation`, and the current skins are `skin` with the `pins` skins at `pins_read`.
//
// An export of images of the current pose draws `pose_read` from the `length` bytes at `text`, inside this call. A pose
// points into the read of its text, and thus it does not go to the worker. 1, or 0 while a task runs and where no
// worker starts
int r2d_skeleton_exporter_started(const R2dSkeletonExporterCfg *args);
// The end of a task taken: the folder that a person chose, the settings that Load reads, or the file that Save writes.
// 1 where a task ended, and the dialog then has its refusal
int r2d_skeleton_exporter_ticked(const R2dSkeletonExporterCfg *args);
// an export that runs waited for, before the program ends. No call waits for a picker
void r2d_skeleton_exporter_ended(const R2dSkeletonExporterCfg *args);

struct R2dSkeletonExporterCfg
{
    const char *key;
    const char *path;
    void (*woken)(void);
    unsigned int at;
    int again;
    const char *text;
    unsigned int length;
    unsigned int animation;
    unsigned int skin;
    const unsigned int *pins_read;
    unsigned int pins;
    const Reddo2dPose *pose_read;
    R2dSkeletonExporterShown *shown_out;
};

typedef struct
{
    void (*begun)(const R2dSkeletonExporterCfg *args);
    void (*shown)(const R2dSkeletonExporterCfg *args);
    void (*formatted)(const R2dSkeletonExporterCfg *args);
    void (*pressed)(const R2dSkeletonExporterCfg *args);
    const char *(*text)(const R2dSkeletonExporterCfg *args);
    void (*typed)(const R2dSkeletonExporterCfg *args);
    void (*defaulted)(const R2dSkeletonExporterCfg *args);
    int (*asked)(const R2dSkeletonExporterCfg *args);
    int (*started)(const R2dSkeletonExporterCfg *args);
    int (*ticked)(const R2dSkeletonExporterCfg *args);
    void (*ended)(const R2dSkeletonExporterCfg *args);
} R2dSkeletonExporterNs;
EMBED_TABLE_LAYOUT(R2dSkeletonExporterNs, begun, shown, formatted, pressed, text, typed, defaulted, asked, started,
                   ticked, ended);
EMBED_TABLE_STORAGE R2dSkeletonExporterNs r2d_skeleton_exporter EMBED_UNUSED = {
    .begun = r2d_skeleton_exporter_begun,
    .shown = r2d_skeleton_exporter_shown,
    .formatted = r2d_skeleton_exporter_formatted,
    .pressed = r2d_skeleton_exporter_pressed,
    .text = r2d_skeleton_exporter_text,
    .typed = r2d_skeleton_exporter_typed,
    .defaulted = r2d_skeleton_exporter_defaulted,
    .asked = r2d_skeleton_exporter_asked,
    .started = r2d_skeleton_exporter_started,
    .ticked = r2d_skeleton_exporter_ticked,
    .ended = r2d_skeleton_exporter_ended,
};

#endif
