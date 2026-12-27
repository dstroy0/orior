// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export.h: the export of a skeleton, as Export of Spine gives it. The data export writes the JSON or the binary of
// Spine (spine_write.h). With Pack, it also writes an atlas of the images that the attachments use, and its pages.
// The export of images writes the frames of the animations as GIF, PNG, APNG, JPEG, AVI or MOV. The settings are those
// of the Export dialog of Spine (export_settings.h, export_render.c, export_sink.c).
//
// The export changes nothing in the text of the skeleton. It makes the data in the pool first, and only then writes a
// file. Thus a refusal of the skeleton leaves no file (export.c, export_pack.c)
#ifndef REDDO2D_EXPORT_H
#define REDDO2D_EXPORT_H
#include "export_settings.h"
#include "sheet.h"

typedef struct Reddo2dExportCfg Reddo2dExportCfg;

// the most pixels of a side of the picture of a preview
#define REDDO2D_EXPORT_PREVIEW_SIDE 2048u

// A frame of an export on show. First are the place of the frame, the count of the frames, and the size of the frame.
// Then comes the box of the skeleton or of Crop in it, as left, top, width and height. `scale` is the pixels of a unit,
// and `place` is the left and the top of the box in the world. `bytes` is about the size of all files of the export,
// from the bytes of this frame. Last is the size of the picture
typedef struct
{
    unsigned int frame;
    unsigned int frames;
    unsigned int width;
    unsigned int height;
    unsigned int box[4];
    float scale;
    float place[2];
    unsigned long long bytes;
    unsigned int shown[2];
} Reddo2dExportPreview;

// the forms of the data export: the JSON of Spine, and its binary
#define REDDO2D_EXPORT_JSON 0u
#define REDDO2D_EXPORT_BINARY 1u

// The skeleton of the `length` bytes at `text` exported into the folder `out`, which is there. The file is
// `<skeleton>.json` for REDDO2D_EXPORT_JSON, and `<skeleton>.skel` for REDDO2D_EXPORT_BINARY. An `extension` that is
// not EMBED_NULL takes the place of that end. The art comes from the folder `folder`. Where `clean` is 1, Clean Up goes
// over the animations of the export first (dopesheet.h).
//
// Where `skeleton_read` is not EMBED_NULL, the export takes a copy of that skeleton, and no text. That holds for each
// export of a skeleton below too.
//
// With `pretty` at 1, each member of the JSON has its line. `data_format` is the format of the JSON. `essential` at 1
// leaves out the values that only the editor of Spine reads (spine_write.h).
//
// `version` is the version of Spine that reads the JSON, one of the places of the settings (export_settings.h). A
// binary is one of the newest version. An older version does not hold each thing of the skeleton, and such a thing
// stays out.
//
// Where `notes_out` is not EMBED_NULL, the export puts its warnings on it, one on each line as `<line>: <text>`. A
// warning names a thing that the version does not hold, or a mesh with an internal vertex outside of its hull.
//
// A region with no `width` or no `height` takes that of its image, as Spine needs both. A group of the art has the size
// of its covered pixels. Where `pack` is 1, the images of the attachments go on the pages `<skeleton>.png`,
// `<skeleton>2.png` and so on, with `<skeleton>.atlas` beside them. `packer_read` has the settings of the texture
// packer, and EMBED_NULL is those that Spine starts from (pack_settings.h). An image past the most size of a page is
// REDDO2D_TOO_LARGE at the line of its attachment.
//
// A `project` that is not EMBED_NULL is the name of the atlas in place of `<skeleton>`. With `pack_source` at
// REDDO2D_PACK_FOLDERS, each PNG file and each JPEG file of the folder of the art goes into the atlas. The `pack.json`
// files of that folder change the settings (folder_images.h). An SVG file is no folder, and its groups go in as for the
// attachments.
//
// With `pack_skins` at 1, each skin has an atlas of its own, `<skeleton>-<skin>.atlas` with its pages. A `/` in the
// name of a skin is a `-` there. It has the images that the attachments of the skin show. An image that the skin
// `default` shows is in `<skeleton>.atlas` alone, and a skin with no other image has no atlas. The image folders stay
// in one atlas.
//
// Spine has no inline shapes. With `pack` at 1, a region of them goes out as a region of an image, with one pixel for
// each unit. The name of the image is the skin, the `slot` and the name of the attachment. With no Pack, such a region
// is a refusal at its line.
//
// With `every` at 1, each animation, skin and attachment goes out. Else those with `Export` off stay out (exported.h).
//
// The cells come from `owner` on the temporary tier and the movable tier, and go back before the call returns. The
// answer is REDDO2D_READ, or a refusal of the read, of the art or of the writer of Spine. It is REDDO2D_UNWRITTEN for a
// file that does not write. Its line goes into `line_out` and its step into `step_out`. The caller gives the refusal
// its text through `sheet` (reddo2d_sheet.refusal_put)
unsigned int reddo2d_export_data(const Reddo2dExportCfg *args);
// The skeleton of the `length` bytes at `text` drawn by the settings `settings_read` into the files of `out`. An `out`
// that ends with a `/` is a folder, which is there. Else it is the path of a single file, or the begin of each path.
//
// One file takes the name of the skeleton in a folder. A file for each animation takes the name of its animation, and a
// file for each frame has the number of the frame after it. The name of the skin comes first where the export has more
// than one skin.
//
// An export of PNG files with Pack writes a texture atlas in their place. The atlas has the name that follows the
// folder of `out`, or that of the skeleton. The packer of the settings gives its form.
//
// All animations and all skins are those with `Export` on. An attachment with `Export` off does not show.
//
// The current animation is `animation`, and the current skins are `skin` with the `pins` pinned skins at `pins_read`.
// The current pose is `pose_read`, a pose of the world, and the setup pose where that is EMBED_NULL. The cells come
// from `owner` on the temporary tier and go back before the call returns.
//
// The answer is REDDO2D_READ, or a refusal of the read, of the art or of the paint, or one of these:
// - REDDO2D_UNKNOWN for a format that is not of images.
// - REDDO2D_NAME_UNKNOWN for a skin or an animation that the skeleton does not have.
// - REDDO2D_RANGE for a range with no frame, or a scale or an fps of 0.
// - REDDO2D_TABLE_FULL for more than 1048576 frames, and REDDO2D_TOO_LARGE for a side past REDDO2D_PNG_SIDE.
// - REDDO2D_UNWRITTEN for a file that does not write, and REDDO2D_NO_CELL.
unsigned int reddo2d_export_rendered(const Reddo2dExportCfg *args);
// The frame `frame` of an export of images, as the Preview of Spine shows it, with no file. The call does not read
// `out` or `notes_out`. The frame counts over all files of the export, and one past the last frame gives the last.
//
// The facts of the export go into `preview_out`. The pixels go onto `pixels_out`, which the caller begins, and each
// color carries its alpha. A side past REDDO2D_EXPORT_PREVIEW_SIDE shrinks there. The answers are those of
// reddo2d_export_rendered
unsigned int reddo2d_export_previewed(const Reddo2dExportCfg *args);
// The export that the format of `settings_read` asks for. A data format goes into the folder `out` through
// reddo2d_export_data, with the settings in place of the arguments. A format of images goes through
// reddo2d_export_rendered, which reads `out` as the output of Spine. The answer is that of the call
unsigned int reddo2d_export_ran(const Reddo2dExportCfg *args);

// The images of the folder `folder` packed into the folder `out`, which is there, as Texture Packer of Spine packs
// them. The atlas has the name `project`. `packer_read` has the settings, and a `pack.json` of a folder changes them
// (folder_images.h). The `projects` files at `projects_read` are skeletons. An image that a mesh of them shows keeps
// the box of the UVs of that mesh.
//
// The cells come from `owner` and go back before the call returns, and `sheet` holds each skeleton in turn. The answer
// is REDDO2D_READ, or a refusal of a folder, of a skeleton or of the pack. The path of its file goes into
// `refused_out`, of REDDO2D_ART_PATH bytes, its line into `line_out`, and its step into `step_out`
unsigned int reddo2d_export_folder(const Reddo2dExportCfg *args);

struct Reddo2dExportCfg
{
    const char *text;
    unsigned int length;
    const Reddo2dSkeleton *skeleton_read;
    const char *folder;
    const char *out;
    unsigned int form;
    unsigned int clean;
    unsigned int pack;
    const Reddo2dPackSettings *packer_read;
    unsigned int pack_source;
    int pack_skins;
    const char *project;
    const char *const *projects_read;
    unsigned int projects;
    char *refused_out;
    int pretty;
    unsigned int data_format;
    int essential;
    unsigned int version;
    unsigned int every;
    PlatformText *notes_out;
    const char *extension;
    Reddo2dSheet *sheet;
    const CellOwner *owner;
    unsigned int *line_out;
    unsigned int *step_out;
    const Reddo2dExportSettings *settings_read;
    unsigned int animation;
    unsigned int skin;
    const unsigned int *pins_read;
    unsigned int pins;
    const Reddo2dPose *pose_read;
    unsigned int frame;
    Reddo2dExportPreview *preview_out;
    PlatformText *pixels_out;
};

typedef struct
{
    unsigned int (*data)(const Reddo2dExportCfg *args);
    unsigned int (*rendered)(const Reddo2dExportCfg *args);
    unsigned int (*previewed)(const Reddo2dExportCfg *args);
    unsigned int (*ran)(const Reddo2dExportCfg *args);
    unsigned int (*folder)(const Reddo2dExportCfg *args);
} Reddo2dExportNs;
EMBED_TABLE_LAYOUT(Reddo2dExportNs, data, rendered, previewed, ran, folder);
EMBED_TABLE_STORAGE Reddo2dExportNs reddo2d_export EMBED_UNUSED = {
    .data = reddo2d_export_data,
    .rendered = reddo2d_export_rendered,
    .previewed = reddo2d_export_previewed,
    .ran = reddo2d_export_ran,
    .folder = reddo2d_export_folder,
};

#endif
