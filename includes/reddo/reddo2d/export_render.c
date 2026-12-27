// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_render.c: the export of images and of video. One walk goes over each skin, each animation and each frame of
// the settings, and poses the skeleton there. The first pass of the walk finds the box of each file, from the corners
// of the images of each pose. The second pass draws each pose into its file (export_sink.c). Both passes step the
// physics the same way, and so they give the same poses.
//
// A preview has a second pass that draws one frame, gives its pixels to the caller, and ends there.
//
// With Pack, the frames of an export of PNG files go into a texture atlas, and no frame has a file (export_frames.c).
//
// A file of frames has the box of all its frames, and an image of one frame has the box of that frame. With Maximum
// bounds, each file has the box of all of them. With Crop, each file has the box of the settings
#include "../../base/arith/arith.h"
#include "../../graphics/compositor/compositor.h"
#include "../../graphics/raster/raster_resampled.h"
#include "../../graphics/raster/raster_smooth.h"
#include "../../graphics/raster/raster_straight.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export.h"
#include "export_frames.h"
#include "export_overlay.h"
#include "export_sink.h"
#include "exported.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"

// a count of frames that gives the samples of one frame as a quotient
#define RENDER_SECOND 65536u

// the most frames of one export, and the most frames of the pause after an animation
#define RENDER_FRAMES (1u << 20u)
// The part of a frame, and the part of a pixel, that a count forgives. A duration is a decimal, and a corner of an
// image goes through the turns of its bones
#define RENDER_FORGIVEN 0.0001

// the passes of the walk
#define RENDER_BOUNDS 0u
#define RENDER_DRAW 1u
#define RENDER_PREVIEW 2u
// The parts of a picture: its background, its images, and the bones with the other attachments
#define RENDER_GROUND 1u
#define RENDER_IMAGES 2u
#define RENDER_OVERLAY 4u
#define RENDER_EACH (RENDER_GROUND | RENDER_IMAGES | RENDER_OVERLAY)

// A file of the export. It holds its box in the units of the world as left, top, right and bottom, and 1 where the box
// is there. Then come its frames, the frames with those of the pauses, and the skin, the animation and the frame that
// its name takes. Then come its size in pixels, the size of the poses in it, and the view of the pose bake
typedef struct
{
    float box[4];
    unsigned int boxed;
    unsigned int frames;
    unsigned int times;
    unsigned int skin;
    unsigned int animation;
    unsigned int index;
    unsigned int width;
    unsigned int height;
    unsigned int left;
    unsigned int top;
    Reddo2dBakeView view;
} RenderFile;

// The frames of one animation: the count of its frames, and the first and the last that the range keeps
typedef struct
{
    unsigned int count;
    unsigned int first;
    unsigned int last;
} RenderRun;

// The sound of a render: the sounds of the skeleton, the track that mixes them, and the room of the sound of one frame
typedef struct
{
    Reddo2dSoundBank bank;
    Reddo2dSoundtrack track;
    EMBED_ALIGN(8) unsigned char room[REDDO2D_EXPORT_SOUND_BYTES];
} RenderSound;

// A render. It holds its call, its skeleton and the pass of the walk. Then come the skins and the animations that it
// walks. Then come the poses, the physics and the track of the walk.
//
// The files follow with their count, and the file
// and the frame of the walk. Then come the outlines of a pose with their places, and the images of the attachments.
// Next are the open file, the raster of a frame, and the room of the encoder. Then come the bytes of the frames of a
// video and of their sound, and the sound itself, EMBED_NULL for none. Next are the frames that wait for the pack. Last
// are the frames that the pass of a preview went by
typedef struct
{
    const Reddo2dExportCfg *args;
    const Reddo2dExportSettings *settings;
    const Reddo2dSkeleton *skeleton;
    unsigned int pass;
    unsigned int skins[REDDO2D_SKINS + 1u];
    unsigned int skins_count;
    unsigned int walked[REDDO2D_ANIMATIONS];
    unsigned int animations;
    Reddo2dPose setup;
    Reddo2dPose pose;
    Reddo2dPhysics physics;
    Reddo2dTrackEntry track;
    RenderFile *files;
    unsigned int files_count;
    unsigned int frames;
    unsigned int times;
    Reddo2dBakeOutline *outlines;
    unsigned int outlines_count;
    float *places;
    Reddo2dBakeImage *images;
    Reddo2dExportSink sink;
    unsigned int open;
    Raster raster;
    unsigned char *room;
    unsigned long long room_bytes;
    unsigned int *sizes;
    unsigned int *sounds;
    RenderSound *sound;
    ExportFrames packed;
    unsigned int passed;
} ExportRender;

// 1 where each frame of the export has a file of its own
static int render_apart(const Reddo2dExportSettings *settings)
{
    return (settings->format == REDDO2D_FORMAT_PNG) || (settings->format == REDDO2D_FORMAT_JPEG) ||
           (settings->output_type == REDDO2D_OUTPUT_FRAMES);
}

// 1 where the frames of the export go into a texture atlas
static int render_packs(const Reddo2dExportSettings *settings)
{
    return (settings->format == REDDO2D_FORMAT_PNG) && (settings->pack != 0u);
}

// 1 where the export has one pose: the current pose, or one frame
static int render_alone(const Reddo2dExportSettings *settings)
{
    const int apart = (settings->format == REDDO2D_FORMAT_PNG) || (settings->format == REDDO2D_FORMAT_JPEG);
    return (settings->export_type == REDDO2D_EXPORT_POSE) ||
           (!apart && (settings->output_type == REDDO2D_OUTPUT_FRAME));
}

// 1 where a layer of a PSD is one attachment of the current pose, as in Spine. Else it is one frame
static int render_layered(const Reddo2dExportSettings *settings)
{
    return (settings->format == REDDO2D_FORMAT_PSD) && (settings->export_type == REDDO2D_EXPORT_POSE) &&
           (settings->output_type != REDDO2D_OUTPUT_FRAME);
}

// the most plays of an animation that the settings ask for, 1 at least
static double render_plays(const Reddo2dExportSettings *settings)
{
    return (settings->repeat < 1.0) ? 1.0 : arith_floor(settings->repeat);
}

// The frames of the animation `animation`. The frame at the end of the animation goes out with `last_frame`, and an
// animation has one frame at least
static RenderRun render_run(const ExportRender *render, unsigned int animation)
{
    const Reddo2dExportSettings *const settings = render->settings;
    const double seconds = render->skeleton->animations[animation].duration * render_plays(settings);
    const double steps = arith_floor((seconds * settings->fps) + RENDER_FORGIVEN);
    const double most = (double)RENDER_FRAMES;
    // the count is inside the bound of the frames
    const unsigned int whole = (unsigned int)((steps > most) ? most : steps);
    const unsigned int frames = whole + ((settings->last_frame != 0u) ? 1u : 0u);
    RenderRun run = {.count = (frames == 0u) ? 1u : frames};
    run.last = run.count - 1u;
    // a range starts and ends at a frame, and -1 is none
    if (settings->range[0] >= 0.0)
    {
        const double from = arith_floor(settings->range[0]);
        run.first = (from > (double)run.last) ? run.count : (unsigned int)from;
    }
    if ((settings->range[1] >= 0.0) && (settings->range[1] < (double)run.last))
    {
        run.last = (unsigned int)settings->range[1];
    }
    return run;
}

// the frames that the last frame of an animation stays past its own time, for `Pause after`
static unsigned int render_pause(const Reddo2dExportSettings *settings)
{
    const double frames = arith_round(settings->pause * settings->fps);
    const double most = (double)RENDER_FRAMES;
    return (render_apart(settings) || !(frames > 0.0)) ? 0u : (unsigned int)((frames > most) ? most : frames);
}

// The place of the skin or the animation `name` among `count` records of `bytes` bytes at `records`, whose names come
// first. REDDO2D_NONE is no such record
static unsigned int render_named(const void *records, embed_word bytes, unsigned int count, const char *name)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const other = (const char *)records + ((embed_word)at * bytes);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = other, .cap = REDDO2D_CHAIN_BYTES))
        {
            return at;
        }
    }
    return REDDO2D_NONE;
}

// The skins and the animations of the settings found. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN for a name of
// the settings that the skeleton does not have
static unsigned int render_found(ExportRender *render)
{
    const Reddo2dExportSettings *const settings = render->settings;
    const Reddo2dSkeleton *const skeleton = render->skeleton;
    _Static_assert(EMBED_OFFSETOF(Reddo2dSkin, name) == 0u, "export_render.c: the name of a skin must come first");
    _Static_assert(EMBED_OFFSETOF(Reddo2dAnimation, name) == 0u,
                   "export_render.c: the name of an animation must come first");
    unsigned int answer = REDDO2D_READ;
    if (settings->skin_type == REDDO2D_EXPORT_CURRENT)
    {
        render->skins[0] = render->args->skin;
        render->skins_count = 1u;
    }
    else if (settings->skin_type == REDDO2D_EXPORT_SINGLE)
    {
        render->skins[0] =
            render_named(skeleton->skins, EMBED_SIZEOF(Reddo2dSkin), skeleton->count.skins, settings->skin);
        render->skins_count = 1u;
        answer = (render->skins[0] == REDDO2D_NONE) ? REDDO2D_NAME_UNKNOWN : answer;
    }
    else
    {
        // a skeleton with no other skin has the default one
        for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
        {
            const int base = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->skins[at].name, .other = "default",
                                        .cap = REDDO2D_CHAIN_BYTES);
            render->skins[render->skins_count] = at;
            render->skins_count += (base || (skeleton->skins[at].exported == 0u)) ? 0u : 1u;
        }
        const int none = (settings->skin_none != 0u) || (render->skins_count == 0u);
        render->skins[render->skins_count] = none ? REDDO2D_NONE : render->skins[render->skins_count];
        render->skins_count += none ? 1u : 0u;
    }
    render->animations = render_alone(settings) ? 1u : 0u;
    for (unsigned int at = 0u; !render_alone(settings) && (at < skeleton->count.animations); at += 1u)
    {
        render->walked[render->animations] = at;
        render->animations += (skeleton->animations[at].exported != 0u) ? 1u : 0u;
    }
    if (!render_alone(settings) && (settings->animation_type >= REDDO2D_EXPORT_SINGLE))
    {
        const int single = settings->animation_type == REDDO2D_EXPORT_SINGLE;
        const unsigned int named = single ? render_named(skeleton->animations, EMBED_SIZEOF(Reddo2dAnimation),
                                                         skeleton->count.animations, settings->animation)
                                          : render->args->animation;
        answer = (named >= skeleton->count.animations) ? REDDO2D_NAME_UNKNOWN : answer;
        render->walked[0] = named;
        render->animations = 1u;
    }
    // a skeleton with no animation has no frame
    return ((answer == REDDO2D_READ) && (render->animations == 0u)) ? REDDO2D_NAME_UNKNOWN : answer;
}

// The files and the frames of the export counted. The answer is REDDO2D_READ, or REDDO2D_TABLE_FULL past the bound of
// the frames
static unsigned int render_counted(ExportRender *render)
{
    const Reddo2dExportSettings *const settings = render->settings;
    unsigned long long frames = render->skins_count;
    unsigned long long pauses = 0ULL;
    if (!render_alone(settings))
    {
        frames = 0ULL;
        for (unsigned int at = 0u; at < render->animations; at += 1u)
        {
            const RenderRun run = render_run(render, render->walked[at]);
            const unsigned int kept = (run.first <= run.last) ? ((run.last - run.first) + 1u) : 0u;
            frames += (unsigned long long)kept * render->skins_count;
            pauses += (kept != 0u) ? ((unsigned long long)render_pause(settings) * render->skins_count) : 0ULL;
        }
    }
    const int whole = settings->output_type != REDDO2D_OUTPUT_ANIMATIONS;
    const unsigned long long runs = (unsigned long long)render->skins_count * render->animations;
    if ((frames + pauses) > RENDER_FRAMES)
    {
        return REDDO2D_TABLE_FULL;
    }
    // each count is inside the bound of the frames
    render->frames = (unsigned int)frames;
    render->times = (unsigned int)(frames + pauses);
    render->files_count =
        (unsigned int)((render_apart(settings) || render_alone(settings)) ? frames : (whole ? 1ULL : runs));
    return (frames == 0ULL) ? REDDO2D_RANGE : REDDO2D_READ;
}

// the `count` places at `place`, x and y of each, put into the box of `file`
static void render_places_boxed(RenderFile *file, const float *place, unsigned int count)
{
    for (unsigned int vertex = 0u; vertex < count; vertex += 1u)
    {
        const float x = place[2u * vertex];
        const float y = place[(2u * vertex) + 1u];
        const int first = file->boxed == 0u;
        file->box[0] = first ? x : arith_min_f32(file->box[0], x);
        file->box[1] = first ? y : arith_min_f32(file->box[1], y);
        file->box[2] = first ? x : arith_max_f32(file->box[2], x);
        file->box[3] = first ? y : arith_max_f32(file->box[3], y);
        file->boxed = 1u;
    }
}

// The corners of what the pose of `render` draws put into the box of `file`. The settings ask for its images, its bones
// and its other attachments, each on its own
static void render_boxed(ExportRender *render, RenderFile *file)
{
    const Reddo2dExportSettings *const settings = render->settings;
    EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = render->skeleton, .pose_read = &render->pose,
               .images_read = render->images, .images = render->skeleton->count.attachments,
               .outlines_out = render->outlines, .places_out = render->places);
    for (unsigned int at = 0u; at < render->outlines_count; at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &render->outlines[at];
        const int image = (outline->attachment != REDDO2D_NONE) &&
                          ((outline->type == REDDO2D_ATTACHMENT_REGION) || (outline->type == REDDO2D_ATTACHMENT_MESH));
        const int other = EMBED_CALL(reddo2d_export_overlay.other, Reddo2dExportOverlayCfg, .outline_read = outline);
        const int drawn = (image && (settings->images != 0u)) || (other && (settings->others != 0u));
        render_places_boxed(file, &render->places[2u * outline->first], drawn ? outline->count : 0u);
    }
    for (unsigned int bone = 0u; (settings->bones != 0u) && (bone < render->skeleton->count.bones); bone += 1u)
    {
        float corners[8];
        const int shown = EMBED_CALL(reddo2d_export_overlay.corners, Reddo2dExportOverlayCfg,
                                     .pose_read = &render->pose, .bone = bone, .corners_out = corners);
        render_places_boxed(file, corners, shown ? 4u : 0u);
    }
}

// The name of a skin or an animation on `line`, each byte that a file name does not take as a `-`
static void render_name_put(VerbaLinea *line, const char *name)
{
    static const char s_refused[] = "/\\:*?\"<>|";
    const char *from = name;
    embed_word left = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    while (left != 0u)
    {
        const embed_word run =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = from, .cap = left, .other = s_refused);
        mmgr_line_put_n(line, from, run);
        mmgr_line_put(line, (run < left) ? "-" : "");
        const embed_word passed = run + ((run < left) ? 1u : 0u);
        from += passed;
        left -= passed;
    }
}

// The name of the frame of `file` on `line`: its skin where the export has more than one, then its animation. The
// number of the frame goes last where `numbered` is 1
static void render_frame_put(const ExportRender *render, const RenderFile *file, int numbered, VerbaLinea *line)
{
    if (render->skins_count > 1u)
    {
        render_name_put(line, (file->skin == REDDO2D_NONE) ? "none" : render->skeleton->skins[file->skin].name);
        mmgr_line_ch(line, '-');
    }
    const int alone = render_alone(render->settings);
    render_name_put(line, alone ? render->skeleton->name : render->skeleton->animations[file->animation].name);
    if (numbered && !alone)
    {
        unsigned int digits = 1u;
        for (unsigned int rest = render_run(render, file->animation).count - 1u; rest >= 10u; rest /= 10u)
        {
            digits += 1u;
        }
        mmgr_line_ch(line, '_');
        mmgr_line_decimal(line, file->index, digits);
    }
}

// The path of `file` into `path`. An `out` that ends with a `/` is a folder, and else it begins each name. One file has
// the name of the skeleton there. More files have the name of the animation, after that of the skin where the export
// has more than one skin. A file of one frame has the number of the frame last. 1, or 0 where the path does not fit
static int render_path(const ExportRender *render, const RenderFile *file, char *path)
{
    const char *const out = render->args->out;
    const char *const end =
        EMBED_CALL(reddo2d_export_sink.extension, Reddo2dExportSinkCfg, .settings_read = render->settings);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = out, .cap = REDDO2D_ART_PATH);
    const int folder = (length != 0u) && (out[length - 1u] == '/');
    const embed_word end_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = REDDO2D_SETTING_BYTES);
    const int ended = (length > end_length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = out + (length - end_length),
                                                           .other = end, .bytes = end_length) == 0);
    VerbaLinea line = mmgr_line_over(path, REDDO2D_ART_PATH);
    mmgr_line_put(&line, out);
    if (render->files_count == 1u)
    {
        mmgr_line_put(&line, folder ? render->skeleton->name : "");
        mmgr_line_put(&line, ended ? "" : end);
        return mmgr_line_finish(&line) != 0u;
    }
    render_frame_put(render, file, render_apart(render->settings), &line);
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) != 0u;
}

// The sizes of the files from their boxes. The answer is REDDO2D_READ, or REDDO2D_TOO_LARGE for a side past the most of
// the encoders
static unsigned int render_sized(ExportRender *render, Reddo2dBakeView *most)
{
    const Reddo2dExportSettings *const settings = render->settings;
    const int cropped = (settings->crop_size[0] > 0.0) && (settings->crop_size[1] > 0.0);
    const int fitted = (settings->fit[0] > 0.0) || (settings->fit[1] > 0.0);
    RenderFile every = {.boxed = 0u};
    for (unsigned int at = 0u; at < render->files_count; at += 1u)
    {
        const RenderFile *const file = &render->files[at];
        for (unsigned int side = 0u; (side < 4u) && (file->boxed != 0u); side += 1u)
        {
            const float low = arith_min_f32(every.box[side], file->box[side]);
            const float high = arith_max_f32(every.box[side], file->box[side]);
            every.box[side] = (every.boxed == 0u) ? file->box[side] : ((side < 2u) ? low : high);
        }
        every.boxed |= file->boxed;
    }
    for (unsigned int at = 0u; at < render->files_count; at += 1u)
    {
        RenderFile *const file = &render->files[at];
        if (cropped)
        {
            // The y of Spine goes up, and the place of a crop is its left and its foot. Each is far inside a float
            file->box[0] = (float)settings->crop_place[0];
            file->box[1] = (float)-(settings->crop_place[1] + settings->crop_size[1]);
            file->box[2] = (float)(settings->crop_place[0] + settings->crop_size[0]);
            file->box[3] = (float)-settings->crop_place[1];
        }
        else if (settings->max_bounds != 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->box, .src = every.box, .bytes = EMBED_SIZEOF(file->box));
        }
        // each side of a float widens whole
        const double box[4] = {(double)file->box[0], (double)file->box[1], (double)file->box[2], (double)file->box[3]};
        const double sides[2] = {((box[2] - box[0]) > 1.0) ? (box[2] - box[0]) : 1.0,
                                 ((box[3] - box[1]) > 1.0) ? (box[3] - box[1]) : 1.0};
        double scale = settings->scale / 100.0;
        if (fitted)
        {
            const double across = (settings->fit[0] > 0.0) ? (settings->fit[0] / sides[0]) : ARITH_F64_MAX;
            const double down = (settings->fit[1] > 0.0) ? (settings->fit[1] / sides[1]) : ARITH_F64_MAX;
            scale = (across < down) ? across : down;
            scale = ((scale > 1.0) && (settings->enlarge == 0u)) ? 1.0 : scale;
        }
        // A box on whole pixels keeps the pixels of an image sharp. A fit has its own size, and keeps to that instead
        const double left = fitted ? (box[0] * scale) : arith_floor((box[0] * scale) + RENDER_FORGIVEN);
        const double top = fitted ? (box[1] * scale) : arith_floor((box[1] * scale) + RENDER_FORGIVEN);
        const double wide = arith_ceil(((fitted ? (box[0] + sides[0]) : box[2]) * scale) - left - RENDER_FORGIVEN);
        const double tall = arith_ceil(((fitted ? (box[1] + sides[1]) : box[3]) * scale) - top - RENDER_FORGIVEN);
        const double padded[2] = {((settings->pad != 0u) && (settings->fit[0] > wide)) ? settings->fit[0] : wide,
                                  ((settings->pad != 0u) && (settings->fit[1] > tall)) ? settings->fit[1] : tall};
        if (!(scale > 0.0) || (padded[0] > (double)REDDO2D_PNG_SIDE) || (padded[1] > (double)REDDO2D_PNG_SIDE))
        {
            return (scale > 0.0) ? REDDO2D_TOO_LARGE : REDDO2D_RANGE;
        }
        // each side is from 1 to the most of the encoders, and fits an unsigned int
        file->width = (padded[0] < 1.0) ? 1u : (unsigned int)padded[0];
        file->height = (padded[1] < 1.0) ? 1u : (unsigned int)padded[1];
        file->view = (Reddo2dBakeView){.width = (wide < 1.0) ? 1u : (unsigned int)wide,
                                       .height = (tall < 1.0) ? 1u : (unsigned int)tall,
                                       .scale = (float)scale,
                                       .x = (float)-left,
                                       .y = (float)-top};
        file->left = (file->width - file->view.width) / 2u;
        file->top = (file->height - file->view.height) / 2u;
        most->width = (file->view.width > most->width) ? file->view.width : most->width;
        most->height = (file->view.height > most->height) ? file->view.height : most->height;
        render->raster.width = (file->width > render->raster.width) ? file->width : render->raster.width;
        render->raster.height = (file->height > render->raster.height) ? file->height : render->raster.height;
    }
    most->scale = 1.0f;
    return REDDO2D_READ;
}

// the open file of the render closed, where one is open
static unsigned int render_closed(ExportRender *render)
{
    if (render->open == REDDO2D_NONE)
    {
        return REDDO2D_READ;
    }
    render->open = REDDO2D_NONE;
    return EMBED_CALL(reddo2d_export_sink.closed, Reddo2dExportSinkCfg, .sink = &render->sink, .out = render->room,
                      .room = render->room_bytes, .owner = render->args->owner);
}

// The file `at` open for `frames` frames, or for as many layers whose names have `names` bytes at most. The file that
// was open before it closes
static unsigned int render_opened(ExportRender *render, unsigned int at, unsigned int frames, unsigned int names)
{
    const RenderFile *const file = &render->files[at];
    if (render->open == at)
    {
        return REDDO2D_READ;
    }
    char path[REDDO2D_ART_PATH];
    unsigned int answer = render_closed(render);
    answer = ((answer == REDDO2D_READ) && !render_path(render, file, path)) ? REDDO2D_TEXT_LONG : answer;
    RenderSound *const sound = render->sound;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_export_sink.opened, Reddo2dExportSinkCfg, .sink = &render->sink,
                              .settings_read = render->settings, .path = path, .width = file->width,
                              .height = file->height, .frames = frames, .sizes = render->sizes, .names = names,
                              .sounds = render->sounds, .track = (sound != EMBED_NULL) ? &sound->track : EMBED_NULL,
                              .sound_room = (sound != EMBED_NULL) ? sound->room : EMBED_NULL)
                 : answer;
    render->open = (answer == REDDO2D_READ) ? at : render->open;
    return answer;
}

// The parts `parts` of the pose of the render drawn into `raster` at the size of `file`, by the bits RENDER_*. The
// background goes under them but for a GIF, whose encoder takes the ground itself
static unsigned int render_painted(ExportRender *render, const RenderFile *file, unsigned int parts, Raster *raster)
{
    const Reddo2dExportCfg *const args = render->args;
    const Reddo2dExportSettings *const settings = render->settings;
    Reddo2dPoseBake *const bake = &args->sheet->pose_bake;
    const int images = ((parts & RENDER_IMAGES) != 0u) && (settings->images != 0u);
    unsigned int answer =
        images ? EMBED_CALL(reddo2d_bake.posed, Reddo2dBakeCfg, .pose_bake = bake, .view_read = &file->view,
                            .pose_read = &render->pose, .refused_out = args->line_out)
               : REDDO2D_READ;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    *raster = (Raster){.width = file->width, .height = file->height, .pixels = render->raster.pixels};
    const int grounded =
        ((parts & RENDER_GROUND) != 0u) && (settings->has_background != 0u) && (settings->format != REDDO2D_FORMAT_GIF);
    const Color ground = grounded ? raster_premultiplied(settings->background) : 0u;
    // both sides of a raster widen to a size
    const embed_word pixels = (embed_word)raster->width * raster->height;
    for (embed_word place = 0u; place < pixels; place += 1u)
    {
        raster->pixels[place] = ground;
    }
    // the box of the pixels with cover, inside the view of the file
    const unsigned int *const box = bake->box;
    const unsigned int right = ((box[0] + box[2]) < file->view.width) ? (box[0] + box[2]) : file->view.width;
    const unsigned int foot = ((box[1] + box[3]) < file->view.height) ? (box[1] + box[3]) : file->view.height;
    for (unsigned int row = box[1]; images && (row < foot) && (box[0] < right); row += 1u)
    {
        Color *const target = raster->pixels + ((embed_word)(file->top + row) * raster->width) + file->left + box[0];
        const Color *const source = bake->frame.pixels + ((embed_word)row * bake->frame.width) + box[0];
        EMBED_CALL(compositor_blend.over, CompositorOverCfg, .target = target, .source = source,
                   .count = right - box[0]);
    }
    if (((parts & RENDER_OVERLAY) != 0u) && ((settings->bones != 0u) || (settings->others != 0u)))
    {
        Reddo2dBakeView view = file->view;
        // the room beside an image is inside the most of a side, which a float holds whole
        view.x += (float)file->left;
        view.y += (float)file->top;
        if (settings->others != 0u)
        {
            EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = render->skeleton,
                       .pose_read = &render->pose, .images_read = render->images,
                       .images = render->skeleton->count.attachments, .outlines_out = render->outlines,
                       .places_out = render->places);
        }
        answer = EMBED_CALL(reddo2d_export_overlay.drawn, Reddo2dExportOverlayCfg, .pose_read = &render->pose,
                            .bones = settings->bones, .others = settings->others, .outlines_read = render->outlines,
                            .outlines = render->outlines_count, .places_read = render->places, .view_read = &view,
                            .raster = raster, .owner = args->owner);
    }
    return answer;
}

// the most bytes of the name of a frame, for the layers of a PSD
static unsigned int render_names_most(const ExportRender *render)
{
    embed_word most = 0u;
    for (unsigned int skin = 0u; skin < render->skins_count; skin += 1u)
    {
        for (unsigned int at = 0u; at < render->animations; at += 1u)
        {
            char name[REDDO2D_ART_PATH];
            VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
            const RenderFile file = {.skin = render->skins[skin], .animation = render->walked[at]};
            render_frame_put(render, &file, 1, &line);
            const embed_word length = mmgr_line_finish(&line);
            most = (length > most) ? length : most;
        }
    }
    // a name is under REDDO2D_ART_PATH bytes
    return (unsigned int)most;
}

// The pose of the render drawn as the next frame of the file `at`, for `times` frames. `named` has its name. In a PSD
// the first frame alone shows, as in its merged image
static unsigned int render_frame_drawn(ExportRender *render, const RenderFile *named, unsigned int at,
                                       unsigned int times)
{
    const int psd = render->settings->format == REDDO2D_FORMAT_PSD;
    char name[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
    render_frame_put(render, named, 1, &line);
    (void)mmgr_line_finish(&line);
    Raster raster;
    if (render_packs(render->settings))
    {
        const unsigned int painted = render_painted(render, &render->files[at], RENDER_EACH, &raster);
        return (painted == REDDO2D_READ)
                   ? EMBED_CALL(reddo2d_export_frames.put, ExportFramesCfg, .frames = &render->packed,
                                .raster = &raster, .name = name, .indexed = render->settings->packer.use_indexes,
                                .out = render->room, .bytes = render->room_bytes)
                   : painted;
    }
    unsigned int answer = render_opened(render, at, render->files[at].frames, psd ? render_names_most(render) : 0u);
    answer = (answer == REDDO2D_READ) ? render_painted(render, &render->files[at], RENDER_EACH, &raster) : answer;
    return (answer == REDDO2D_READ)
               ? EMBED_CALL(reddo2d_export_sink.put, Reddo2dExportSinkCfg, .sink = &render->sink, .raster = &raster,
                            .times = times, .name = name, .hidden = (render->sink.put != 0u) ? 1u : 0u,
                            .out = render->room, .room = render->room_bytes, .owner = render->args->owner)
               : answer;
}

// The parts `parts` of the pose put as the layer `name` of the open PSD, or as its merged image where `merged` is 1
static unsigned int render_layer_put(ExportRender *render, unsigned int at, unsigned int parts, const char *name,
                                     unsigned int blend, unsigned int merged)
{
    Raster raster;
    const unsigned int answer = render_painted(render, &render->files[at], parts, &raster);
    return (answer == REDDO2D_READ)
               ? EMBED_CALL(reddo2d_export_sink.put, Reddo2dExportSinkCfg, .sink = &render->sink, .raster = &raster,
                            .name = name, .blend = blend, .merged = merged, .out = render->room,
                            .room = render->room_bytes, .owner = render->args->owner)
               : answer;
}

// 1 where the `slot` at `slot` of the pose shows an image
static int render_slot_shown(const ExportRender *render, unsigned int slot)
{
    const unsigned int at = render->pose.slots[slot].attachment;
    const unsigned int type =
        (at != REDDO2D_NONE) ? render->skeleton->attachments[at].type : REDDO2D_ATTACHMENT_PLACEHOLDER;
    return (type == REDDO2D_ATTACHMENT_REGION) || (type == REDDO2D_ATTACHMENT_MESH) ||
           (type == REDDO2D_ATTACHMENT_LINKEDMESH);
}

// The pose of the render drawn as the layers of the PSD `at`. The background goes first, then each attachment in the
// draw order. The bones and the other attachments are the last layer. The clips stay in each layer. The blend mode of a
// `slot` goes to its layer, and so the attachment draws with none. The pose comes back as it was
static unsigned int render_layers_drawn(ExportRender *render, unsigned int at)
{
    const Reddo2dExportSettings *const settings = render->settings;
    Reddo2dSkeleton *const skeleton = &render->args->sheet->skeleton;
    unsigned int shown[REDDO2D_SLOTS];
    const unsigned int slots = (settings->images != 0u) ? skeleton->count.slots : 0u;
    const unsigned int ground = (settings->has_background != 0u) ? 1u : 0u;
    const unsigned int over = ((settings->bones != 0u) || (settings->others != 0u)) ? 1u : 0u;
    unsigned int layers = ground + over;
    // the names of the layers that are not an attachment have 10 bytes at most
    embed_word names = 10u;
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = skeleton->slots[slot].name, .cap = REDDO2D_CHAIN_BYTES);
        names = (length > names) ? length : names;
        shown[slot] = render_slot_shown(render, slot) ? render->pose.slots[slot].attachment : REDDO2D_NONE;
        layers += (shown[slot] != REDDO2D_NONE) ? 1u : 0u;
    }
    // a pose that shows nothing is one empty layer
    const int empty = layers == 0u;
    // a chain is under REDDO2D_CHAIN_BYTES bytes
    unsigned int answer = render_opened(render, at, empty ? 1u : layers, (unsigned int)names);
    answer =
        (answer == REDDO2D_READ) ? render_layer_put(render, at, RENDER_EACH, "", REDDO2D_BLEND_NORMAL, 1u) : answer;
    answer = ((answer == REDDO2D_READ) && ((ground != 0u) || empty))
                 ? render_layer_put(render, at, RENDER_GROUND, "background", REDDO2D_BLEND_NORMAL, 0u)
                 : answer;
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        unsigned int *const attachment = &render->pose.slots[slot].attachment;
        *attachment = (shown[slot] != REDDO2D_NONE) ? REDDO2D_NONE : *attachment;
    }
    for (unsigned int place = 0u; (answer == REDDO2D_READ) && (place < slots); place += 1u)
    {
        const unsigned int slot = render->pose.order[place];
        if (shown[slot] == REDDO2D_NONE)
        {
            continue;
        }
        double *const blend = &skeleton->slots[slot].value[REDDO2D_SLOT_BLEND];
        const double mode = *blend;
        *blend = (double)REDDO2D_BLEND_NORMAL;
        render->pose.slots[slot].attachment = shown[slot];
        // the blend code of a `slot` is a whole number from 0 to 3
        answer = render_layer_put(render, at, RENDER_IMAGES, skeleton->slots[slot].name, (unsigned int)mode, 0u);
        render->pose.slots[slot].attachment = REDDO2D_NONE;
        *blend = mode;
    }
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        unsigned int *const attachment = &render->pose.slots[slot].attachment;
        *attachment = (shown[slot] != REDDO2D_NONE) ? shown[slot] : *attachment;
    }
    return ((answer == REDDO2D_READ) && (over != 0u))
               ? render_layer_put(render, at, RENDER_OVERLAY, "bones", REDDO2D_BLEND_NORMAL, 0u)
               : answer;
}

// The raster `raster` put onto the text of a preview, with its longer side at REDDO2D_EXPORT_PREVIEW_SIDE at most
static unsigned int render_picture_put(const ExportRender *render, const Raster *raster)
{
    const Reddo2dExportCfg *const args = render->args;
    unsigned int *const sides = args->preview_out->shown;
    const unsigned int longest = (raster->width > raster->height) ? raster->width : raster->height;
    const unsigned int most = (longest < REDDO2D_EXPORT_PREVIEW_SIDE) ? longest : REDDO2D_EXPORT_PREVIEW_SIDE;
    // each side is under 2^15 pixels, and a product of two fits an unsigned int
    const unsigned int across = (raster->width * most) / longest;
    const unsigned int down = (raster->height * most) / longest;
    Raster picture = {.width = (across != 0u) ? across : 1u, .height = (down != 0u) ? down : 1u};
    sides[0] = picture.width;
    sides[1] = picture.height;
    const embed_word bytes = (embed_word)picture.width * picture.height * EMBED_SIZEOF(Color);
    unsigned int answer = REDDO2D_READ;
    if (most == longest)
    {
        (void)mmgr_line_put_n(&args->pixels_out->line, (const char *)(const void *)raster->pixels, bytes);
    }
    else
    {
        picture.pixels = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
        if (picture.pixels == EMBED_NULL)
        {
            return REDDO2D_NO_CELL;
        }
        answer = (EMBED_CALL(raster_resample.put, RasterResampledCfg, .target = &picture, .source = raster,
                             .way = RASTER_RESAMPLED_AUTO) != 0u)
                     ? REDDO2D_READ
                     : REDDO2D_RANGE;
        (void)mmgr_line_put_n(&args->pixels_out->line, (const char *)(const void *)picture.pixels, bytes);
        g_platform_guard->buf_release(picture.pixels, args->owner);
    }
    return ((answer == REDDO2D_READ) && !mmgr_line_ok(&args->pixels_out->line)) ? REDDO2D_NO_CELL : answer;
}

// The pose of the render drawn as the frame of a preview, at the size of the file `at`. REDDO2D_STOPPED ends the walk
static unsigned int render_previewed(ExportRender *render, unsigned int at)
{
    const RenderFile *const file = &render->files[at];
    Reddo2dExportPreview *const preview = render->args->preview_out;
    const unsigned int format = render->settings->format;
    Raster raster;
    unsigned long long size = 0ULL;
    unsigned int answer = render_painted(render, file, RENDER_EACH, &raster);
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_export_sink.measured, Reddo2dExportSinkCfg, .settings_read = render->settings,
                              .raster = &raster, .out = render->room, .room = render->room_bytes, .size_out = &size,
                              .owner = render->args->owner)
                 : answer;
    // a video has a frame for each of its times, and a PSD has its merged image too
    const int video = (format == REDDO2D_FORMAT_AVI) || (format == REDDO2D_FORMAT_MOV);
    const unsigned int times = video ? render->times : (render->frames + ((format == REDDO2D_FORMAT_PSD) ? 1u : 0u));
    *preview = (Reddo2dExportPreview){
        .frame = render->passed,
        .frames = render->frames,
        .width = file->width,
        .height = file->height,
        .box = {file->left, file->top, file->view.width, file->view.height},
        .scale = file->view.scale,
        .place = {-file->view.x / file->view.scale, -file->view.y / file->view.scale},
        // a frame is under 2^31 bytes, and the times are 2^20 at most
        .bytes = size * times,
    };
    answer = (answer == REDDO2D_READ) ? render_picture_put(render, &raster) : answer;
    return (answer == REDDO2D_READ) ? REDDO2D_STOPPED : answer;
}

// The pose of the render at the frame `index` of the animation `animation` in the skin `skin`, for the file `at`. The
// first pass boxes it, and the second one draws it. The pass of a preview goes on to its frame. The pose stays for
// `times` frames
static unsigned int render_visited(ExportRender *render, const RenderFile *named, unsigned int at, unsigned int times)
{
    // an attachment with `Export` off does not show
    for (unsigned int slot = 0u; slot < render->skeleton->count.slots; slot += 1u)
    {
        unsigned int *const shown = &render->pose.slots[slot].attachment;
        const int kept = (*shown == REDDO2D_NONE) || EMBED_CALL(reddo2d_exported.attachment, Reddo2dExportedCfg,
                                                                .skeleton_read = render->skeleton, .at = *shown);
        *shown = kept ? *shown : REDDO2D_NONE;
    }
    if (render->pass == RENDER_PREVIEW)
    {
        const unsigned int last = render->frames - 1u;
        const unsigned int wanted = (render->args->frame < last) ? render->args->frame : last;
        const int here = render->passed == wanted;
        render->passed += here ? 0u : 1u;
        return here ? render_previewed(render, at) : REDDO2D_READ;
    }
    if (render->pass == RENDER_DRAW)
    {
        return render_layered(render->settings) ? render_layers_drawn(render, at)
                                                : render_frame_drawn(render, named, at, times);
    }
    RenderFile *const file = &render->files[at];
    if (file->frames == 0u)
    {
        file->skin = named->skin;
        file->animation = named->animation;
        file->index = named->index;
    }
    file->frames += 1u;
    file->times += times;
    render_boxed(render, file);
    return REDDO2D_READ;
}

// The animation `animation` put next on the track of the sound. A file for each animation starts in silence, and in one
// file the sounds go on into the next animation. The track passes the time before the first frame of the range `first`
static void render_sound_animated(ExportRender *render, unsigned int animation, unsigned int first)
{
    RenderSound *const sound = render->sound;
    if ((sound == EMBED_NULL) || (render->pass != RENDER_DRAW))
    {
        return;
    }
    if (render->settings->output_type == REDDO2D_OUTPUT_ANIMATIONS)
    {
        EMBED_CALL(reddo2d_soundtrack.begun, Reddo2dSoundtrackCfg, .track = &sound->track,
                   .skeleton_read = render->skeleton, .bank_read = &sound->bank);
    }
    // the samples of a second of the video, which has a whole count of frames in a second
    const Reddo2dExportSinkCfg second = {.settings_read = render->settings, .count = RENDER_SECOND};
    const double frame = (double)reddo2d_export_sink.samples(&second) / (double)RENDER_SECOND;
    EMBED_CALL(reddo2d_soundtrack.animated, Reddo2dSoundtrackCfg, .track = &sound->track, .animation = animation,
               .plays = render_plays(render->settings), .second = frame * render->settings->fps);
    const Reddo2dExportSinkCfg passed = {.settings_read = render->settings, .count = first};
    unsigned long long left = reddo2d_export_sink.samples(&passed);
    while (left != 0ULL)
    {
        // the lesser of the two fits the room
        const unsigned int count = (left < REDDO2D_EXPORT_SOUND_RATE) ? (unsigned int)left : REDDO2D_EXPORT_SOUND_RATE;
        EMBED_CALL(reddo2d_soundtrack.mixed, Reddo2dSoundtrackCfg, .track = &sound->track,
                   .out = (embed_i16 *)(void *)sound->room, .count = count);
        left -= count;
    }
}

// The frames of the animation of `named` in its skin, each at its file. The files go on from `*file`. The physics goes
// from the start of the play to each frame, through the plays of `Warm Up` first. Thus the FPS of the export does not
// change it
static unsigned int render_animation_walked(ExportRender *render, RenderFile *named, unsigned int *file)
{
    const Reddo2dExportSettings *const settings = render->settings;
    const RenderRun run = render_run(render, named->animation);
    const double duration = render->skeleton->animations[named->animation].duration;
    const double warm = (settings->warm_up > 0.0) ? (arith_floor(settings->warm_up) * duration) : 0.0;
    const double end = warm + (duration * render_plays(settings));
    Reddo2dPoseCfg step = {
        .track = &render->track, .pose = &render->pose, .pose_read = &render->setup, .physics = &render->physics};
    EMBED_CALL(reddo2d_track.begun, Reddo2dPoseCfg, .skeleton_read = render->skeleton, .track = &render->track,
               .animation = named->animation, .physics = &render->physics, .loop = 1u);

    render_sound_animated(render, named->animation, run.first);
    unsigned int answer = REDDO2D_READ;
    const int apart = render_apart(settings);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at <= run.last); at += 1u)
    {
        // The last frame of the last play is the end of the animation, and not its start again. The physics goes up to
        // that end in the loop
        const double before = end - (RENDER_FORGIVEN / settings->fps);
        const double time = warm + ((double)at / settings->fps);
        step.time = (time < before) ? time : before;
        (void)reddo2d_track.forwarded(&step);
        if (time >= before)
        {
            render->track.loop = 0u;
            step.time = time;
            (void)reddo2d_track.forwarded(&step);
        }
        if (at >= run.first)
        {
            named->index = at;
            answer = render_visited(render, named, *file, 1u + ((at == run.last) ? render_pause(settings) : 0u));
            *file += apart ? 1u : 0u;
        }
    }
    *file += (!apart && (settings->output_type == REDDO2D_OUTPUT_ANIMATIONS)) ? 1u : 0u;
    return answer;
}

// One pass over the skins, the animations and the frames of the export
static unsigned int render_walked(ExportRender *render, unsigned int pass)
{
    const Reddo2dExportCfg *const args = render->args;
    render->pass = pass;
    unsigned int file = 0u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int skin = 0u; (answer == REDDO2D_READ) && (skin < render->skins_count); skin += 1u)
    {
        const int pinned = render->settings->skin_type == REDDO2D_EXPORT_CURRENT;
        RenderFile named = {.skin = render->skins[skin]};
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = render->skeleton, .pose = &render->setup,
                   .skin = named.skin, .pins_read = pinned ? args->pins_read : EMBED_NULL,
                   .pins = pinned ? args->pins : 0u);
        if (render_alone(render->settings))
        {
            const int given = (args->pose_read != EMBED_NULL) && pinned;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &render->pose, .src = given ? args->pose_read : &render->setup,
                       .bytes = EMBED_SIZEOF(Reddo2dPose));
            if (!given)
            {
                EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &render->pose);
            }
            answer = render_visited(render, &named, file, 1u);
            file += 1u;
        }
        else
        {
            for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < render->animations); at += 1u)
            {
                named.animation = render->walked[at];
                answer = render_animation_walked(render, &named, &file);
            }
        }
    }
    return (answer == REDDO2D_READ) ? render_closed(render) : answer;
}

// The samples of a pixel that the settings ask for: the nearest of 2, 4, 8 and 16 that is not above it, or none
static unsigned int render_samples(const Reddo2dExportSettings *settings)
{
    unsigned int samples = 0u;
    for (unsigned int step = 2u; step <= 16u; step *= 2u)
    {
        samples = (settings->msaa >= (double)step) ? step : samples;
    }
    return samples;
}

// The pose bake of the sheet begun at the view `view`, with the image of each attachment for the boxes
static unsigned int render_bake_begun(const ExportRender *render, const Reddo2dBakeView *view)
{
    const Reddo2dExportCfg *const args = render->args;
    const Reddo2dArt *const art = &args->sheet->art;
    EMBED_CALL(reddo2d_bake.pose_ended, Reddo2dBakeCfg, .pose_bake = &args->sheet->pose_bake, .owner = args->owner);
    // Smoothing goes from 0 to 11
    const double most = (double)(RASTER_SMOOTH_CUBIC - RASTER_SMOOTH_NEAREST);
    const double given = render->settings->smoothing;
    const unsigned int step = (unsigned int)((given > 0.0) ? ((given < most) ? given : most) : 0.0);
    return EMBED_CALL(reddo2d_bake.pose_begun, Reddo2dBakeCfg, .skeleton_read = render->skeleton,
                      .art_read = (art->kind == REDDO2D_ART_SVG) ? &art->svg.document : EMBED_NULL,
                      .parts_read = art->parts, .parts_count = art->parts_count, .rasters = art->raster_list,
                      .skin = REDDO2D_NONE, .owner = args->owner, .refused_out = args->line_out,
                      .pose_bake = &args->sheet->pose_bake, .view_read = view, .images_out = render->images,
                      .smoothing = RASTER_SMOOTHED(step), .samples = render_samples(render->settings));
}

// The tables of the first pass in one cell. They are the files, the bytes of the frames and of their sound, the
// outlines, their places and the images. EMBED_NULL where the pool has no cell
static void *render_tables_laid(ExportRender *render)
{
    const unsigned int vertices = EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg,
                                             .skeleton_read = render->skeleton, .count_out = &render->outlines_count);
    // each count is inside its bound, and the bytes of each table fit a size
    const embed_word images = (embed_word)render->skeleton->count.attachments * EMBED_SIZEOF(Reddo2dBakeImage);
    const embed_word files = (embed_word)render->files_count * EMBED_SIZEOF(RenderFile);
    const embed_word outlines = (embed_word)render->outlines_count * EMBED_SIZEOF(Reddo2dBakeOutline);
    const embed_word sizes = (embed_word)render->times * EMBED_SIZEOF(unsigned int);
    const embed_word places = (embed_word)vertices * 2u * EMBED_SIZEOF(float);
    const embed_word whole = images + files + outlines + (2u * sizes) + places + 8u;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(whole, render->args->owner);
    if (cell == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // each record of the tables is of 4 byte numbers and of bytes, and thus lies at a multiple of 4
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = whole);
    render->images = (Reddo2dBakeImage *)(void *)cell;
    render->files = (RenderFile *)(void *)(cell + images);
    render->outlines = (Reddo2dBakeOutline *)(void *)(cell + images + files);
    render->sizes = (unsigned int *)(void *)(cell + images + files + outlines);
    render->sounds = render->sizes + render->times;
    render->places = (float *)(void *)(cell + images + files + outlines + (2u * sizes));
    return cell;
}

// The frames of the second pass packed. The atlas goes into the folder of `out`. Its name is what follows the folder,
// or that of the skeleton where nothing follows. The answer is that of the pack, or REDDO2D_TEXT_LONG
static unsigned int render_packed(ExportRender *render)
{
    const char *const out = render->args->out;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = out, .cap = REDDO2D_ART_PATH);
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = out, .cap = length, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = out, .cap = length, .byte = '\\');
    // each mark lies inside the path
    const embed_word ends[2] = {(slash != EMBED_NULL) ? (embed_word)(slash + 1 - out) : 0u,
                                (back != EMBED_NULL) ? (embed_word)(back + 1 - out) : 0u};
    const embed_word begun = (ends[0] > ends[1]) ? ends[0] : ends[1];
    const embed_word png = EMBED_SIZEOF(".png") - 1u;
    const int ended = (length > (begun + png)) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = out + length - png,
                                                              .other = ".png", .bytes = png) == 0);
    char folder[REDDO2D_ART_PATH];
    char name[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(folder, EMBED_SIZEOF(folder));
    (void)mmgr_line_put_n(&line, (begun != 0u) ? out : ".", (begun != 0u) ? begun : 1u);
    int whole = mmgr_line_finish(&line) != 0u;
    line = mmgr_line_over(name, EMBED_SIZEOF(name));
    (void)mmgr_line_put_n(&line, out + begun, length - begun - (ended ? png : 0u));
    mmgr_line_put(&line, (begun == length) ? render->skeleton->name : "");
    whole = (mmgr_line_finish(&line) != 0u) && whole;
    return whole ? EMBED_CALL(reddo2d_export_frames.packed, ExportFramesCfg, .frames = &render->packed,
                              .packer_read = &render->settings->packer, .folder = folder, .name = name)
                 : REDDO2D_TEXT_LONG;
}

// the sounds of the render given back, where it has some
static void render_sound_ended(ExportRender *render)
{
    if (render->sound == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(reddo2d_sound_bank.ended, Reddo2dSoundBankCfg, .bank = &render->sound->bank,
               .owner = render->args->owner);
    g_platform_guard->buf_release(render->sound, render->args->owner);
    render->sound = EMBED_NULL;
}

// The two passes of the render, with the cells of the second one, which is `pass`
static unsigned int render_ran(ExportRender *render, unsigned int pass)
{
    const Reddo2dExportCfg *const args = render->args;
    Reddo2dBakeView view = {.width = 1u, .height = 1u, .scale = 1.0f};
    unsigned int answer = render_bake_begun(render, &view);
    answer = (answer == REDDO2D_READ) ? render_walked(render, RENDER_BOUNDS) : answer;
    answer = (answer == REDDO2D_READ) ? render_sized(render, &view) : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    render->room_bytes = EMBED_CALL(reddo2d_export_sink.room, Reddo2dExportSinkCfg, .settings_read = render->settings,
                                    .width = render->raster.width, .height = render->raster.height);
    // both sides widen before the product, and the bytes of the raster of the largest file fit a size
    const embed_word raster = (embed_word)render->raster.width * render->raster.height * EMBED_SIZEOF(Color);
    unsigned char *const cell =
        (render->room_bytes != 0ULL)
            ? g_platform_guard->temporary_buf_alloc(raster + (embed_word)render->room_bytes, args->owner)
            : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        return (render->room_bytes != 0ULL) ? REDDO2D_NO_CELL : REDDO2D_RANGE;
    }
    render->raster.pixels = (Color *)(void *)cell;
    render->room = cell + raster;
    const int packs = (pass == RENDER_DRAW) && render_packs(render->settings);
    answer = packs ? EMBED_CALL(reddo2d_export_frames.begun, ExportFramesCfg, .frames = &render->packed,
                                .count = render->frames, .owner = args->owner)
                   : REDDO2D_READ;
    answer = (answer == REDDO2D_READ) ? render_bake_begun(render, &view) : answer;
    answer = (answer == REDDO2D_READ) ? render_walked(render, pass) : answer;
    answer = (answer == REDDO2D_STOPPED) ? REDDO2D_READ : answer;
    g_platform_guard->buf_release(cell, args->owner);
    if (packs)
    {
        answer = (answer == REDDO2D_READ) ? render_packed(render) : answer;
        EMBED_CALL(reddo2d_export_frames.ended, ExportFramesCfg, .frames = &render->packed);
    }
    return answer;
}

// The sounds of a video with `Include audio` read into a cell of their own, where a key of its animations starts one. A
// sound that does not read refuses at the line of its event
static unsigned int render_sound_begun(ExportRender *render, unsigned int pass)
{
    const Reddo2dExportCfg *const args = render->args;
    const Reddo2dExportSettings *const settings = render->settings;
    const int video = (settings->format == REDDO2D_FORMAT_AVI) || (settings->format == REDDO2D_FORMAT_MOV);
    if ((pass != RENDER_DRAW) || !video || (settings->audio == 0u) || render_alone(settings))
    {
        return REDDO2D_READ;
    }
    RenderSound *const sound = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(RenderSound), args->owner);
    if (sound == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    render->sound = sound;
    unsigned int answer = EMBED_CALL(reddo2d_sound_bank.read, Reddo2dSoundBankCfg, .bank = &sound->bank,
                                     .skeleton_read = render->skeleton, .folder = args->folder,
                                     .rate = REDDO2D_EXPORT_SOUND_RATE, .owner = args->owner);
    unsigned int keys = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < render->animations); at += 1u)
    {
        unsigned int count = 0u;
        answer = EMBED_CALL(reddo2d_soundtrack.counted, Reddo2dSoundtrackCfg, .skeleton_read = render->skeleton,
                            .bank_read = &sound->bank, .animation = render->walked[at], .count_out = &count,
                            .line_out = args->line_out);
        keys += count;
    }
    if ((answer == REDDO2D_READ) && (keys != 0u))
    {
        EMBED_CALL(reddo2d_soundtrack.begun, Reddo2dSoundtrackCfg, .track = &sound->track,
                   .skeleton_read = render->skeleton, .bank_read = &sound->bank);
        return REDDO2D_READ;
    }
    render_sound_ended(render);
    return answer;
}

// The skeleton of the call read and rendered, with `pass` as its second pass
static unsigned int render_called(const Reddo2dExportCfg *args, unsigned int pass)
{
    Reddo2dSheet *const sheet = args->sheet;
    const Reddo2dExportSettings *const settings = args->settings_read;
    unsigned int answer = EMBED_CALL(reddo2d_sheet.read, Reddo2dSheetCfg, .text = args->text, .length = args->length,
                                     .skeleton_read = args->skeleton_read, .sheet = sheet, .owner = args->owner,
                                     .line_out = args->line_out, .step_out = args->step_out);
    if (answer == REDDO2D_READ)
    {
        *args->step_out = REDDO2D_SHEET_ART;
        answer = EMBED_CALL(reddo2d_art.read, Reddo2dArtCfg, .folder = args->folder, .images = sheet->skeleton.images,
                            .art = &sheet->art, .owner = args->owner, .line_out = args->line_out);
    }
    *args->step_out = (answer == REDDO2D_READ) ? REDDO2D_SHEET_BAKE : *args->step_out;
    const int data = settings->format < REDDO2D_FORMAT_GIF;
    answer = ((answer == REDDO2D_READ) && data) ? REDDO2D_UNKNOWN : answer;
    answer = ((answer == REDDO2D_READ) && !(settings->fps > 0.0)) ? REDDO2D_RANGE : answer;
    ExportRender *const render = (answer == REDDO2D_READ)
                                     ? g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(ExportRender), args->owner)
                                     : EMBED_NULL;
    if (render != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = render, .val = 0u, .bytes = EMBED_SIZEOF(ExportRender));
        render->args = args;
        render->settings = settings;
        render->skeleton = &sheet->skeleton;
        render->open = REDDO2D_NONE;
        answer = render_found(render);
        answer = (answer == REDDO2D_READ) ? render_counted(render) : answer;
        answer = (answer == REDDO2D_READ) ? render_sound_begun(render, pass) : answer;
        void *const tables = (answer == REDDO2D_READ) ? render_tables_laid(render) : EMBED_NULL;
        if (tables != EMBED_NULL)
        {
            answer = render_ran(render, pass);
            EMBED_CALL(reddo2d_bake.pose_ended, Reddo2dBakeCfg, .pose_bake = &sheet->pose_bake, .owner = args->owner);
            g_platform_guard->buf_release(tables, args->owner);
        }
        else
        {
            answer = (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
        }
        render_sound_ended(render);
        g_platform_guard->buf_release(render, args->owner);
    }
    else
    {
        answer = (answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer;
    }
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = sheet, .owner = args->owner);
    return answer;
}

unsigned int reddo2d_export_rendered(const Reddo2dExportCfg *args)
{
    return render_called(args, RENDER_DRAW);
}

unsigned int reddo2d_export_previewed(const Reddo2dExportCfg *args)
{
    return render_called(args, RENDER_PREVIEW);
}
