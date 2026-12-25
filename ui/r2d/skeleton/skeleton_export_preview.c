// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export_preview.c: the state machine of the preview panel of the Export dialog. It is idle, it draws a frame,
// or a draw ended and the window did not take its end yet. The worker writes its answer before the state, and the
// window reads the answer after the state.
//
// The pixels stay in two texts. One has the frame on show, and the draw puts the next frame into the other. Thus the
// panel keeps its frame while a draw runs. While a press holds Crop, no draw starts, and the box follows the pointer
// over the frame on show
#include "skeleton_export_preview.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/develop/editor/document.h"
#include "../r2d.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the owner of the cells of a draw, the owner of r2d
#define PREVIEW_OWNER g_r2d_owner

// the states of the draw
#define PREVIEW_IDLE 0u
#define PREVIEW_RUNS 1u
#define PREVIEW_ENDED 2u

// the bytes of the picture of a frame at most
#define PREVIEW_PIXELS ((unsigned long long)REDDO2D_EXPORT_PREVIEW_SIDE * REDDO2D_EXPORT_PREVIEW_SIDE * sizeof(Color))

// the least and the most of each side of the area of the frame, and its size at the start, at the scale 100
#define PREVIEW_LEAST 160
#define PREVIEW_MOST 2400
#define PREVIEW_ACROSS 360
#define PREVIEW_DOWN 300

// the frames past each side of the frame that the middle of the camera can go
#define PREVIEW_PAST 1.0f

// The facts that a draw comes from. The name is that of the active animation, and `poses` is 0 where the export does
// not draw the current pose
typedef struct
{
    unsigned long long puts;
    unsigned long long poses;
    unsigned int skin;
    unsigned int pins_count;
    unsigned int pins[REDDO2D_SKINS];
    unsigned int at;
    char name[REDDO2D_CHAIN_BYTES];
    Reddo2dExportSettings settings;
} PreviewFacts;

// The state. First is whether the panel is open. Then come the facts of the last draw, and those of the next one. The
// call of the draw follows: its settings, its view, its skeleton file with its folder, its animation and its skins.
//
// Then come the pixels, whether each text began, and the text on show. Next are the frame on show, that of the draw,
// and whether a frame shows. Then come the sheet of the draw, its answer, the worker and the state of the draw.
//
// Last are the refusal, the frame of the slider, the camera, the size of the area, and the hold. The hold has the
// place of the press, the size of a unit there, and the size or the box of Crop then
typedef struct
{
    unsigned int open;
    PreviewFacts drawn;
    PreviewFacts next;
    Reddo2dExportSettings run;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    unsigned int animation;
    unsigned int frame_at;
    void (*woken)(void);
    PlatformText pixels[2];
    unsigned int begun[2];
    unsigned int front;
    Reddo2dExportPreview shown;
    Reddo2dExportPreview made;
    unsigned int ready;
    Reddo2dSheet sheet;
    unsigned int answer;
    unsigned int line;
    unsigned int step;
    PlatformWorker worker;
    embed_atomic_word state;
    char refusal[R2D_SKELETON_EXPORT_PREVIEW_BYTES];
    unsigned int at;
    float camera[3];
    int size[2];
    unsigned int hold;
    float pressed[2];
    float scale;
    int held_size[2];
    double held_crop[4];
} SkeletonExportPreview;
static SkeletonExportPreview s_preview = {.size = {PREVIEW_ACROSS, PREVIEW_DOWN}};

static unsigned int preview_state(void)
{
    // a state is one of three small numbers
    return (unsigned int)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_preview.state);
}

static void preview_state_put(unsigned int state)
{
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_preview.state, .value = state);
}

void r2d_skeleton_export_preview_turned(const R2dSkeletonExportPreviewCfg *args)
{
    (void)args;
    s_preview.open ^= 1u;
}

void r2d_skeleton_export_preview_shown(const R2dSkeletonExportPreviewCfg *args)
{
    *args->shown_out = (R2dSkeletonExportPreviewShown){
        .open = s_preview.open,
        .runs = (preview_state() != PREVIEW_IDLE) ? 1u : 0u,
        .ready = s_preview.ready,
        .frame = s_preview.shown,
        .at = s_preview.at,
        .camera = {s_preview.camera[0], s_preview.camera[1], s_preview.camera[2]},
        .size = {s_preview.size[0], s_preview.size[1]},
        .hold = s_preview.hold,
        .refusal = s_preview.refusal,
    };
}

int r2d_skeleton_export_preview_due(const R2dSkeletonExportPreviewCfg *args)
{
    const unsigned int hold = s_preview.hold;
    const int corners = (hold >= R2D_SKELETON_EXPORT_PREVIEW_CORNER) && (hold < R2D_SKELETON_EXPORT_PREVIEW_ROWS);
    const int crops = (hold == R2D_SKELETON_EXPORT_PREVIEW_MOVES) || corners;
    // a data format has no image
    const int images = args->settings_read->format >= REDDO2D_FORMAT_GIF;
    if ((s_preview.open == 0u) || !images || crops || (preview_state() != PREVIEW_IDLE))
    {
        return 0;
    }
    PreviewFacts *const next = &s_preview.next;
    // each byte between the facts is 0, as the compare reads the whole record
    EMBED_CALL(memor.set, MemoriaCfg, .dst = next, .val = 0u, .bytes = sizeof(*next));
    next->puts = args->puts;
    next->poses = (args->settings_read->export_type == REDDO2D_EXPORT_POSE) ? args->poses : 0ULL;
    next->skin = args->skin;
    next->pins_count = (args->pins < REDDO2D_SKINS) ? args->pins : REDDO2D_SKINS;
    if (next->pins_count != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = next->pins, .src = args->pins_read,
                   .bytes = next->pins_count * sizeof(unsigned int));
    }
    next->at = s_preview.at;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = next->name, .src = args->name, .cap = sizeof(next->name));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &next->settings, .src = args->settings_read,
               .bytes = sizeof(next->settings));
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = next, .other = &s_preview.drawn, .bytes = sizeof(*next)) == 0)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_preview.drawn, .src = next, .bytes = sizeof(*next));
    return 1;
}

// The frame of the draw from the `length` bytes at `text`, with the current pose `pose` or NULL. Its pixels go into the
// text that is not on show, and its answer goes into the state
static void preview_drawn(const char *text, unsigned int length, const Reddo2dPose *pose)
{
    SkeletonExportPreview *const preview = &s_preview;
    const unsigned int back = preview->front ^ 1u;
    if (preview->begun[back] != 0u)
    {
        platform_text_ended(&preview->pixels[back]);
    }
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&preview->pixels[back], PREVIEW_PIXELS, platform_owner_place(PREVIEW_OWNER),
                        PLATFORM_TIER_MOVABLE);
    preview->begun[back] = 1u;
    preview->line = 0u;
    preview->step = REDDO2D_SHEET_SKELETON;
    preview->answer = EMBED_CALL(
        reddo2d_export.previewed, Reddo2dExportCfg, .text = text, .length = length, .folder = preview->folder,
        .settings_read = &preview->run, .animation = preview->animation, .skin = preview->drawn.skin,
        .pins_read = preview->drawn.pins, .pins = preview->drawn.pins_count, .pose_read = pose,
        .sheet = &preview->sheet, .owner = PREVIEW_OWNER, .line_out = &preview->line, .step_out = &preview->step,
        .frame = preview->frame_at, .preview_out = &preview->made, .pixels_out = &preview->pixels[back]);
}

// the text of the view drawn, inside the call that reads the text
static void preview_text_read(const EachTextLengthCfg *args)
{
    // the text of a skeleton is under 64 MiB, and fits an unsigned int
    preview_drawn(args->text, (unsigned int)args->length, NULL);
}

// The draw on the worker. The state goes last, and the window reads the answer after it
static void preview_worked(void *context)
{
    (void)context;
    s_preview.answer = REDDO2D_UNREAD;
    s_preview.line = 0u;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_preview.key, .each = preview_text_read);
    void (*const woken)(void) = s_preview.woken;
    preview_state_put(PREVIEW_ENDED);
    if (woken != NULL)
    {
        woken();
    }
}

// the frame of the draw that ended put on show, or its refusal
static void preview_taken(void)
{
    SkeletonExportPreview *const preview = &s_preview;
    preview->refusal[0] = '\0';
    if (preview->answer == REDDO2D_READ)
    {
        preview->front ^= 1u;
        preview->shown = preview->made;
        preview->ready = 1u;
        const unsigned int last = preview->shown.frames - 1u;
        preview->at = (preview->at < last) ? preview->at : last;
        // the slider can stand at a frame that the export has no more
        preview->drawn.at = (preview->drawn.at < last) ? preview->drawn.at : last;
        return;
    }
    preview->ready = 0u;
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = preview->path, .cap = PATH_MAX_LEN, .byte = '/');
    VerbaLinea said = mmgr_line_over(preview->refusal, sizeof(preview->refusal));
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &preview->sheet,
               .path = (slash != NULL) ? (slash + 1) : preview->path, .answer = preview->answer, .line = preview->line,
               .step = preview->step, .text_out = &said);
    (void)mmgr_line_finish(&said);
}

int r2d_skeleton_export_preview_started(const R2dSkeletonExportPreviewCfg *args)
{
    SkeletonExportPreview *const preview = &s_preview;
    if (preview_state() != PREVIEW_IDLE)
    {
        return 0;
    }
    preview->run = *args->settings_read;
    preview->animation = args->animation;
    preview->frame_at = preview->drawn.at;
    preview->woken = args->woken;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->key, .src = args->key, .cap = sizeof(preview->key));
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->path, .src = args->path, .cap = PATH_MAX_LEN);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = preview->folder, .src = args->folder, .cap = PATH_MAX_LEN);
    if ((args->pose_read != NULL) && (preview->run.export_type == REDDO2D_EXPORT_POSE))
    {
        preview_drawn(args->text, args->length, args->pose_read);
        preview_taken();
        return 1;
    }
    preview_state_put(PREVIEW_RUNS);
    if (platform_worker_started(&preview->worker, preview_worked, NULL))
    {
        return 1;
    }
    preview_state_put(PREVIEW_IDLE);
    return 0;
}

int r2d_skeleton_export_preview_ticked(const R2dSkeletonExportPreviewCfg *args)
{
    (void)args;
    if (preview_state() != PREVIEW_ENDED)
    {
        return 0;
    }
    platform_worker_joined(&s_preview.worker);
    preview_state_put(PREVIEW_IDLE);
    preview_taken();
    return 1;
}

void r2d_skeleton_export_preview_framed(const R2dSkeletonExportPreviewCfg *args)
{
    const unsigned int last = (s_preview.ready != 0u) ? (s_preview.shown.frames - 1u) : 0u;
    s_preview.at = (args->at < last) ? args->at : last;
}

void r2d_skeleton_export_preview_zoomed(const R2dSkeletonExportPreviewCfg *args)
{
    // a side of a frame is REDDO2D_PNG_SIDE at most, far inside a float
    const float width = (float)s_preview.shown.width;
    const float height = (float)s_preview.shown.height;
    s_preview.camera[0] = arith_max_f32(args->zoom, 0.0f);
    s_preview.camera[1] = arith_clamp_f32(args->x, -PREVIEW_PAST * width, (1.0f + PREVIEW_PAST) * width);
    s_preview.camera[2] = arith_clamp_f32(args->y, -PREVIEW_PAST * height, (1.0f + PREVIEW_PAST) * height);
}

void r2d_skeleton_export_preview_grabbed(const R2dSkeletonExportPreviewCfg *args)
{
    SkeletonExportPreview *const preview = &s_preview;
    const Reddo2dExportSettings *const settings = args->settings_read;
    preview->hold = args->at;
    preview->pressed[0] = args->x;
    preview->pressed[1] = args->y;
    preview->scale = arith_max_f32(args->scale, 1.0e-6f);
    preview->held_size[0] = preview->size[0];
    preview->held_size[1] = preview->size[1];
    preview->held_crop[0] = settings->crop_place[0];
    preview->held_crop[1] = settings->crop_place[1];
    preview->held_crop[2] = settings->crop_size[0];
    preview->held_crop[3] = settings->crop_size[1];
}

int r2d_skeleton_export_preview_moved(const R2dSkeletonExportPreviewCfg *args)
{
    SkeletonExportPreview *const preview = &s_preview;
    const float across = (args->x - preview->pressed[0]) / preview->scale;
    const float down = (args->y - preview->pressed[1]) / preview->scale;
    const unsigned int hold = preview->hold;
    if ((hold == R2D_SKELETON_EXPORT_PREVIEW_ACROSS) || (hold == R2D_SKELETON_EXPORT_PREVIEW_DOWN))
    {
        const unsigned int side = hold - R2D_SKELETON_EXPORT_PREVIEW_ACROSS;
        const float wanted = (float)preview->held_size[side] + ((side == 0u) ? across : down);
        // the ends of a side are a few thousand pixels, far inside an int
        preview->size[side] = (int)arith_round_f32(arith_clamp_f32(wanted, (float)PREVIEW_LEAST, (float)PREVIEW_MOST));
        return 0;
    }
    if (((hold != R2D_SKELETON_EXPORT_PREVIEW_MOVES) && (hold < R2D_SKELETON_EXPORT_PREVIEW_CORNER)) ||
        (hold >= R2D_SKELETON_EXPORT_PREVIEW_ROWS))
    {
        return 0;
    }
    // Crop goes in whole units. Its y goes up, and that of the screen goes down
    const double move[2] = {arith_round((double)across), arith_round(-(double)down)};
    double *const crop = args->crop_out;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = crop, .src = preview->held_crop, .bytes = sizeof(preview->held_crop));
    if (hold == R2D_SKELETON_EXPORT_PREVIEW_MOVES)
    {
        crop[0] += move[0];
        crop[1] += move[1];
        return 1;
    }
    const unsigned int corner = hold - R2D_SKELETON_EXPORT_PREVIEW_CORNER;
    // the left side and the low side move the place of the box, and the other two its size alone
    const int places[2] = {(corner & R2D_SKELETON_EXPORT_PREVIEW_RIGHT) == 0u,
                           (corner & R2D_SKELETON_EXPORT_PREVIEW_LOW) != 0u};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        // a box keeps one unit at least
        const double most = preview->held_crop[axis + 2u] - 1.0;
        const double kept =
            places[axis] ? ((move[axis] < most) ? move[axis] : most) : ((move[axis] > -most) ? move[axis] : -most);
        crop[axis] += places[axis] ? kept : 0.0;
        crop[axis + 2u] += places[axis] ? -kept : kept;
    }
    return 1;
}

void r2d_skeleton_export_preview_released(const R2dSkeletonExportPreviewCfg *args)
{
    (void)args;
    s_preview.hold = R2D_SKELETON_EXPORT_PREVIEW_FREE;
}

int r2d_skeleton_export_preview_row(const WindowImageRowCfg *args)
{
    const unsigned int *const sides = s_preview.shown.shown;
    if ((s_preview.ready == 0u) || (args->y >= sides[1]) || (args->x >= sides[0]) ||
        (args->width > (sides[0] - args->x)))
    {
        return 0;
    }
    // each factor widens before its product
    const unsigned long long from = (((unsigned long long)args->y * sides[0]) + args->x) * sizeof(Color);
    return platform_text_read(&s_preview.pixels[s_preview.front], from, args->out,
                              (unsigned long long)args->width * sizeof(Color));
}

void r2d_skeleton_export_preview_ended(const R2dSkeletonExportPreviewCfg *args)
{
    (void)args;
    if (preview_state() != PREVIEW_IDLE)
    {
        platform_worker_joined(&s_preview.worker);
        preview_state_put(PREVIEW_IDLE);
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (s_preview.begun[at] != 0u)
        {
            platform_text_ended(&s_preview.pixels[at]);
            s_preview.begun[at] = 0u;
        }
    }
    s_preview.ready = 0u;
}
