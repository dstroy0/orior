// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_exporter.c: the state machine of the Export dialog, the Texture Packer, the Texture Unpacker and Import PSD.
// It is idle,
// it runs a task, or a task ended and the window did not take its end yet. A task is a job of the ring of
// includes/base/job_ring. The window reads the answer after the ticket of that job ends.
//
// The rows and the values of the settings are in skeleton_export.c, and the pack and the unpack in skeleton_packer.c
#include "skeleton_exporter.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/job_ring/job_ring.h"
#include "../../../includes/base/job_ring/job_workers.h"
#include "../../../includes/base/system_calls/system_calls.h"
#include "../../../includes/base/ticket_order/ticket_order.h"
#include "../../../includes/reddo/reddo2d/psd_layers.h"
#include "../r2d.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_export.h"
#include "skeleton_number.h"
#include "skeleton_packer.h"
#include "skeleton_text.h"
#include "verba_scribo/verba_linea.h"

// the owner of the cells of an export, the owner of r2d
#define EXPORTER_OWNER g_r2d_owner

// the states of the task
#define EXPORTER_IDLE 0u
#define EXPORTER_RUNS 1u
#define EXPORTER_ENDED 2u

// the places of the ring of the jobs, as a shift
#define EXPORTER_JOBS_SHIFT 2u

// the bytes of the warnings of an export, and the bytes and the lines of them on show at most
#define EXPORTER_NOTES 1048576u
#define EXPORTER_WARNING_BYTES 2048u
#define EXPORTER_WARNINGS 8u

// the ends of the paths of the settings files, and the bytes of such a file at most
static const char s_settings_end[] = ".json";
static const char s_settings_name[] = ".export.json";
#define EXPORTER_FILE_BYTES 1048576u

// a task: its dialog, whether a picker of the system runs it, the kind of the picker, and the text that the path goes
// to
typedef struct
{
    unsigned int dialog;
    unsigned int picks;
    unsigned int pick;
    unsigned int text;
} ExporterTask;

// the tasks in the order of R2D_SKELETON_EXPORTER_*. A task with no text has 0 there
static const ExporterTask s_tasks[R2D_SKELETON_EXPORTER_TASKS] = {
    [R2D_SKELETON_EXPORTER_FOLDER] = {R2D_SKELETON_EXPORTER_EXPORTS, 1u, PICK_FOLDER, R2D_SKELETON_EXPORTER_OUTPUT},
    [R2D_SKELETON_EXPORTER_LOAD] = {R2D_SKELETON_EXPORTER_EXPORTS, 1u, PICK_FILE, 0u},
    [R2D_SKELETON_EXPORTER_SAVE] = {R2D_SKELETON_EXPORTER_EXPORTS, 1u, PICK_SAVE, 0u},
    [R2D_SKELETON_EXPORTER_PACK] = {R2D_SKELETON_EXPORTER_PACKS, 0u, 0u, 0u},
    [R2D_SKELETON_EXPORTER_PACK_INPUT] = {R2D_SKELETON_EXPORTER_PACKS, 1u, PICK_FOLDER, R2D_SKELETON_EXPORTER_INPUT},
    [R2D_SKELETON_EXPORTER_PACK_OUTPUT] = {R2D_SKELETON_EXPORTER_PACKS, 1u, PICK_FOLDER, R2D_SKELETON_EXPORTER_PACKED},
    [R2D_SKELETON_EXPORTER_PACK_LOAD] = {R2D_SKELETON_EXPORTER_SETTINGS, 1u, PICK_FILE, 0u},
    [R2D_SKELETON_EXPORTER_PACK_SAVE] = {R2D_SKELETON_EXPORTER_SETTINGS, 1u, PICK_SAVE, 0u},
    [R2D_SKELETON_EXPORTER_UNPACK] = {R2D_SKELETON_EXPORTER_UNPACKS, 0u, 0u, 0u},
    [R2D_SKELETON_EXPORTER_UNPACK_ATLAS] = {R2D_SKELETON_EXPORTER_UNPACKS, 1u, PICK_FILE, R2D_SKELETON_EXPORTER_ATLAS},
    [R2D_SKELETON_EXPORTER_UNPACK_OUTPUT] = {R2D_SKELETON_EXPORTER_UNPACKS, 1u, PICK_FOLDER,
                                             R2D_SKELETON_EXPORTER_UNPACKED},
    [R2D_SKELETON_EXPORTER_MEDIA_FOLDER] = {R2D_SKELETON_EXPORTER_EXPORTS, 1u, PICK_FOLDER,
                                            R2D_SKELETON_EXPORTER_MEDIA},
    [R2D_SKELETON_EXPORTER_PSD] = {R2D_SKELETON_EXPORTER_PSDS, 0u, 0u, 0u},
    [R2D_SKELETON_EXPORTER_PSD_FILE] = {R2D_SKELETON_EXPORTER_PSDS, 1u, PICK_FILE, R2D_SKELETON_EXPORTER_PSD_PATH},
};

// The state. First come the settings of each format, the format on show, and the skeleton with its view and its folder.
// Then comes the task: its kind, its settings and its place in the text, and the path that a picker gives. Then come
// the sheet of its refusal, and whether the window waits for a task. The tickets of the task and of its wake follow.
//
// The refusal of the last task and the warnings of the last export follow, with the count of the lines of the warnings.
// Then come the text of the field, and whether an export ran.
//
// `packer` has the settings of the Texture Packer in its `packer`, and `packs` is 1 where Pack Settings shows them. The
// texts are those from R2D_SKELETON_EXPORTER_INPUT on. The worker reads the copies in `run_packer`, `run_texts` and
// `run_straight`, and `refused` is the path of its refusal. `psd` has the settings of Import PSD
typedef struct
{
    Reddo2dExportSettings settings[REDDO2D_FORMATS];
    Reddo2dExportSettings packer;
    unsigned int packs;
    char texts[R2D_SKELETON_EXPORTER_TEXTS][REDDO2D_ART_PATH];
    unsigned int straight;
    Reddo2dPsdSettings psd;
    Reddo2dPackSettings run_packer;
    char run_texts[R2D_SKELETON_EXPORTER_TEXTS][REDDO2D_ART_PATH];
    unsigned int run_straight;
    char refused[REDDO2D_ART_PATH];
    unsigned int format;
    unsigned int begun;
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    SkeletonTextCopy copy;
    void (*woken)(void);
    int (*opened)(const char *path, VerbaLinea *said);
    int (*imported)(const char *path, const Reddo2dPsdSettings *settings);
    unsigned int task;
    Reddo2dExportSettings run;
    unsigned int animation;
    unsigned int skin;
    unsigned int pins[REDDO2D_SKINS];
    unsigned int pins_count;
    char picked[PATH_MAX_LEN];
    int chosen;
    Reddo2dSheet sheet;
    unsigned int answer;
    unsigned int line;
    unsigned int step;
    unsigned int runs;
    embed_u32 ticket;
    embed_u32 ticket_woken;
    char refusal[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    char warnings[EXPORTER_WARNING_BYTES];
    unsigned int warnings_count;
    char text[REDDO2D_ART_PATH];
    unsigned int ran;
} SkeletonExporter;
static SkeletonExporter s_exporter;

// the job of a task on the worker, and the job that wakes the window after it
static void exporter_worked(void *context);
static void exporter_woken(void *context)
{
    (void)context;
    if (s_exporter.woken != EMBED_NULL)
    {
        s_exporter.woken();
    }
}
static RingJob s_exporter_work = {exporter_worked, EMBED_NULL};
static RingJob s_exporter_wakes = {exporter_woken, EMBED_NULL};

static int exporter_job_ran(void *job)
{
    // Explicit cast reads the job of the ring as the job that the window pushed
    const RingJob *const own = (const RingJob *)job;
    own->run(own->context);
    return 1;
}

// One worker, which runs the jobs in the order of their tickets. Thus a task ended before the wake of the window
static EmbedTicketRingSlot s_exporter_jobs[1u << EXPORTER_JOBS_SHIFT];
static JobWorkers s_exporter_workers = JOB_WORKERS_INIT(exporter_job_ran, s_exporter_jobs, EXPORTER_JOBS_SHIFT);

// the state of the task, from the ticket of its job
static unsigned int exporter_state(void)
{
    if (s_exporter.runs == 0u)
    {
        return EXPORTER_IDLE;
    }
    return ticket_order_done(&s_exporter_workers.jobs, s_exporter.ticket) ? EXPORTER_ENDED : EXPORTER_RUNS;
}

// the end of the task and of its wake waited for
static void exporter_waited(void)
{
    job_workers_waited(&s_exporter_workers, s_exporter.ticket);
    job_workers_waited(&s_exporter_workers, s_exporter.ticket_woken);
    s_exporter.runs = 0u;
    // the worker has no more use for the skeleton of the task
    skeleton_text_copy_ended(&s_exporter.copy);
}

// the settings that Pack Settings shows
static Reddo2dExportSettings *exporter_packer(void)
{
    return (s_exporter.packs != 0u) ? &s_exporter.packer : &s_exporter.settings[s_exporter.format];
}

// the settings of the row `at`, those of the packer for a row of Pack Settings
static Reddo2dExportSettings *exporter_record(unsigned int at)
{
    return (at >= R2D_SKELETON_EXPORT_SHOWN) ? exporter_packer() : &s_exporter.settings[s_exporter.format];
}

// the text `at` of the dialogs, R2D_SKELETON_EXPORTER_OUTPUT or past it, of REDDO2D_ART_PATH bytes
static char *exporter_text(unsigned int at)
{
    return (at == R2D_SKELETON_EXPORTER_OUTPUT) ? s_exporter.settings[s_exporter.format].output
                                                : s_exporter.texts[at - R2D_SKELETON_EXPORTER_INPUT];
}

// the copy that the worker has of the text `at`
static const char *exporter_run_text(unsigned int at)
{
    return s_exporter.run_texts[at - R2D_SKELETON_EXPORTER_INPUT];
}

// The output of `settings` as a path from the folder of the skeleton. Where it has none, it is the folder `export`
// beside the skeleton. That of images ends with a slash
static void exporter_output_put(Reddo2dExportSettings *settings)
{
    if (settings->output[0] == '\0')
    {
        const int images = settings->format > REDDO2D_FORMAT_BINARY;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = settings->output, .src = images ? "export/" : "export",
                   .cap = EMBED_SIZEOF(settings->output));
        return;
    }
    char path[REDDO2D_ART_PATH];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = settings->output, .cap = EMBED_SIZEOF(path));
    r2d_path_slashed(path);
    EMBED_CALL(r2d_path_related, R2dPathCfg, .path = path, .folder = s_exporter.folder, .name_out = settings->output);
}

// the output of the run of the task made a whole path. 1, or 0 where it does not fit
static int exporter_output_whole(void)
{
    char path[REDDO2D_ART_PATH];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = path, .src = s_exporter.run.output, .cap = EMBED_SIZEOF(path));
    return EMBED_CALL(r2d_path_whole, R2dPathCfg, .path = path, .folder = s_exporter.folder,
                      .name_out = s_exporter.run.output);
}

// the defaults of the format `format` in the state, with the output folder `output`
static void exporter_defaults_put(unsigned int format, const char *output)
{
    char kept[REDDO2D_ART_PATH];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = kept, .src = output, .cap = EMBED_SIZEOF(kept));
    Reddo2dExportSettings *const settings = &s_exporter.settings[format];
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = settings, .format = format);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = settings->output, .src = kept,
               .cap = EMBED_SIZEOF(settings->output));
    exporter_output_put(settings);
}

// the scale and the padding of Import PSD put into their texts
static void exporter_psd_put(void)
{
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = s_exporter.psd.scale, .places = 1000.0,
               .text_out = exporter_text(R2D_SKELETON_EXPORTER_PSD_SCALE));
    // a padding is REDDO2D_PSD_PAD_MOST at most, which a float holds
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = (float)s_exporter.psd.pad, .places = 1.0,
               .text_out = exporter_text(R2D_SKELETON_EXPORTER_PSD_PAD));
}

// The text of `args` as the scale or the padding of Import PSD, with math as in each number field. A text that does not
// read, and a number out of its range, leave the setting as it is
static void exporter_psd_typed(const R2dSkeletonExporterCfg *args)
{
    const int scales = args->at == R2D_SKELETON_EXPORTER_PSD_SCALE;
    Reddo2dPsdSettings *const psd = &s_exporter.psd;
    char act = '=';
    float operand = 0.0f;
    R2dSkeletonMath math;
    if (!EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                    .math_out = &math, .act_out = &act, .number_out = &operand))
    {
        return;
    }
    const float number = EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
                                    .number = scales ? psd->scale : (float)psd->pad, .operand = operand, .math = &math);
    const int fits = scales ? ((number >= REDDO2D_PSD_SCALE_LEAST) && (number <= REDDO2D_PSD_SCALE_MOST))
                            : ((number >= 0.0f) && (number <= REDDO2D_PSD_PAD_MOST));
    psd->scale = (fits && scales) ? number : psd->scale;
    // the padding is inside its range, and its rounded value fits an unsigned int
    psd->pad = (fits && !scales) ? (unsigned int)arith_round_f32(number) : psd->pad;
    exporter_psd_put();
}

void r2d_skeleton_exporter_begun(const R2dSkeletonExporterCfg *args)
{
    s_exporter.woken = args->woken;
    s_exporter.opened = args->opened;
    s_exporter.imported = args->imported;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_exporter.path, .src = args->path, .cap = PATH_MAX_LEN);
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = s_exporter.folder))
    {
        s_exporter.folder[0] = '.';
        s_exporter.folder[1] = '\0';
    }
    r2d_path_slashed(s_exporter.folder);
    for (unsigned int format = 0u; (s_exporter.begun == 0u) && (format < REDDO2D_FORMATS); format += 1u)
    {
        exporter_defaults_put(format, "");
    }
    if (s_exporter.begun == 0u)
    {
        EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &s_exporter.packer);
        EMBED_CALL(reddo2d_psd_import.begun, Reddo2dPsdImportCfg, .settings = &s_exporter.psd);
        exporter_psd_put();
    }
    s_exporter.begun = 1u;
    char *const name = exporter_text(R2D_SKELETON_EXPORTER_NAME);
    if (!EMBED_CALL(r2d_path_stemmed, R2dPathCfg, .path = args->path, .name_out = name))
    {
        name[0] = '\0';
    }
}

void r2d_skeleton_exporter_shown(const R2dSkeletonExporterCfg *args)
{
    *args->shown_out = (R2dSkeletonExporterShown){
        .settings = &s_exporter.settings[s_exporter.format],
        .packer = exporter_packer(),
        .packs = s_exporter.packs,
        .straight = s_exporter.straight,
        .psd = s_exporter.psd,
        .dialog = s_tasks[s_exporter.task].dialog,
        .task = (exporter_state() != EXPORTER_IDLE) ? s_exporter.task : R2D_SKELETON_EXPORTER_NONE,
        .refusal = s_exporter.refusal,
        // the worker writes the warnings, and they are on show once the task ended
        .warnings = s_exporter.warnings,
        .warnings_count = (exporter_state() == EXPORTER_IDLE) ? s_exporter.warnings_count : 0u};
    for (unsigned int at = 0u; at < R2D_SKELETON_EXPORTER_TEXTS; at += 1u)
    {
        args->shown_out->texts[at] = s_exporter.texts[at];
    }
    EMBED_CALL(r2d_skeleton_export_preview.shown, R2dSkeletonExportPreviewCfg, .shown_out = &args->shown_out->preview);
}

void r2d_skeleton_exporter_cropped(const R2dSkeletonExporterCfg *args)
{
    Reddo2dExportSettings *const settings = &s_exporter.settings[s_exporter.format];
    settings->crop_place[0] = args->crop_read[0];
    settings->crop_place[1] = args->crop_read[1];
    settings->crop_size[0] = args->crop_read[2];
    settings->crop_size[1] = args->crop_read[3];
}

void r2d_skeleton_exporter_formatted(const R2dSkeletonExporterCfg *args)
{
    const int named = EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = args->at) != EMBED_NULL;
    s_exporter.format = named ? args->at : s_exporter.format;
}

void r2d_skeleton_exporter_pressed(const R2dSkeletonExporterCfg *args)
{
    EMBED_CALL(r2d_skeleton_export.pressed, R2dSkeletonExportCfg, .settings = exporter_record(args->at),
               .at = args->at);
}

void r2d_skeleton_exporter_chose(const R2dSkeletonExporterCfg *args)
{
    EMBED_CALL(r2d_skeleton_export.chose, R2dSkeletonExportCfg, .settings = exporter_record(args->at), .at = args->at,
               .word = args->word);
}

void r2d_skeleton_exporter_slid(const R2dSkeletonExporterCfg *args)
{
    EMBED_CALL(r2d_skeleton_export.slid, R2dSkeletonExportCfg, .settings = exporter_record(args->at), .at = args->at,
               .share = args->share);
}

const char *r2d_skeleton_exporter_text(const R2dSkeletonExporterCfg *args)
{
    if (args->at >= R2D_SKELETON_EXPORTER_OUTPUT)
    {
        return (args->at < R2D_SKELETON_EXPORTER_FIELDS) ? exporter_text(args->at) : EMBED_NULL;
    }
    const unsigned int form = EMBED_CALL(r2d_skeleton_export.form, R2dSkeletonExportCfg, .at = args->at);
    if ((form == R2D_SKELETON_EXPORT_CHECK) || (form == R2D_SKELETON_EXPORT_CHOICE) ||
        (form == R2D_SKELETON_EXPORT_BUTTON) || (form == R2D_SKELETON_EXPORT_OUTPUT))
    {
        return EMBED_NULL;
    }
    EMBED_CALL(r2d_skeleton_export.text, R2dSkeletonExportCfg, .settings_read = exporter_record(args->at),
               .at = args->at, .text_out = s_exporter.text, .room = EMBED_SIZEOF(s_exporter.text));
    return s_exporter.text;
}

void r2d_skeleton_exporter_typed(const R2dSkeletonExporterCfg *args)
{
    if (args->at < R2D_SKELETON_EXPORTER_OUTPUT)
    {
        (void)EMBED_CALL(r2d_skeleton_export.typed, R2dSkeletonExportCfg, .settings = exporter_record(args->at),
                         .at = args->at, .text = args->text, .length = args->length);
        return;
    }
    if ((args->at == R2D_SKELETON_EXPORTER_PSD_SCALE) || (args->at == R2D_SKELETON_EXPORTER_PSD_PAD))
    {
        exporter_psd_typed(args);
    }
    else if ((args->at < R2D_SKELETON_EXPORTER_FIELDS) && (args->length < REDDO2D_ART_PATH))
    {
        char *const text = exporter_text(args->at);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = args->text, .bytes = args->length);
        text[args->length] = '\0';
        exporter_output_put(&s_exporter.settings[s_exporter.format]);
    }
}

// the defaults of the texture packer put into `packer`
static void exporter_packer_begun(Reddo2dPackSettings *packer)
{
    Reddo2dExportSettings defaults;
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &defaults);
    *packer = defaults.packer;
}

void r2d_skeleton_exporter_defaulted(const R2dSkeletonExporterCfg *args)
{
    if (args->at == R2D_SKELETON_EXPORT_SHOWN)
    {
        exporter_packer_begun(&exporter_packer()->packer);
        return;
    }
    exporter_defaults_put(s_exporter.format, s_exporter.settings[s_exporter.format].output);
}

void r2d_skeleton_exporter_packing(const R2dSkeletonExporterCfg *args)
{
    s_exporter.packs = (args->at != 0u) ? 1u : 0u;
}

void r2d_skeleton_exporter_checked(const R2dSkeletonExporterCfg *args)
{
    Reddo2dPsdSettings *const psd = &s_exporter.psd;
    // New project is on where the import does not go into the open skeleton
    unsigned int *const checks[5] = {&psd->trim, &psd->hidden, &psd->into, &psd->replace, &psd->clears};
    *checks[args->at % 5u] ^= 1u;
}

void r2d_skeleton_exporter_straightened(const R2dSkeletonExporterCfg *args)
{
    (void)args;
    s_exporter.straight ^= 1u;
}

// The first lines of the warnings `notes` kept for the dialog, EXPORTER_WARNINGS of them at most, each of them whole
static void exporter_warnings_kept(PlatformText *notes)
{
    const char *const bytes = platform_text_bytes(notes);
    const embed_word size = (bytes != EMBED_NULL) ? (embed_word)platform_text_size(notes) : 0u;
    embed_word kept = 0u;
    s_exporter.warnings_count = 0u;
    while ((kept < size) && (s_exporter.warnings_count < EXPORTER_WARNINGS))
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = bytes + kept, .cap = size - kept, .byte = '\n');
        // the end lies after the bytes that are kept
        const embed_word next = (end != EMBED_NULL) ? ((embed_word)(end - bytes) + 1u) : size;
        if (next >= EMBED_SIZEOF(s_exporter.warnings))
        {
            break;
        }
        kept = next;
        s_exporter.warnings_count += 1u;
    }
    if (kept != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_exporter.warnings, .src = bytes, .bytes = kept);
    }
    s_exporter.warnings[kept] = '\0';
}

// The export of the task over the skeleton `skeleton`, with the current pose `pose` or EMBED_NULL. Its answer goes into
// the state
static void exporter_exported(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose)
{
    SkeletonExporter *const exporter = &s_exporter;
    exporter->line = 0u;
    exporter->step = REDDO2D_SHEET_SKELETON;
    char made[REDDO2D_ART_PATH];
    EMBED_CALL(r2d_path_foldered, R2dPathCfg, .path = exporter->run.output, .format = exporter->run.format,
               .name_out = made);
    if (!platform_folders_made(made, 0755u))
    {
        exporter->answer = REDDO2D_UNWRITTEN;
        return;
    }
    char name[REDDO2D_CHAIN_BYTES];
    const int named = EMBED_CALL(r2d_path_stemmed, R2dPathCfg, .path = exporter->path, .name_out = name);
    PlatformText notes;
    platform_text_begun(&notes, EXPORTER_NOTES, platform_owner_place(EXPORTER_OWNER), PLATFORM_TIER_MOVABLE);
    exporter->answer =
        EMBED_CALL(reddo2d_export.ran, Reddo2dExportCfg, .skeleton_read = skeleton, .folder = exporter->folder,
                   .out = exporter->run.output, .settings_read = &exporter->run, .project = named ? name : EMBED_NULL,
                   .animation = exporter->animation, .skin = exporter->skin, .pins_read = exporter->pins,
                   .pins = exporter->pins_count, .pose_read = pose, .sheet = &exporter->sheet, .owner = EXPORTER_OWNER,
                   .line_out = &exporter->line, .step_out = &exporter->step, .notes_out = &notes);
    exporter_warnings_kept(&notes);
    platform_text_ended(&notes);
}

// The pack or the unpack of the task. Its answer goes into the state, with the path of a refusal
static void exporter_packed(void)
{
    SkeletonExporter *const exporter = &s_exporter;
    if (exporter->task == R2D_SKELETON_EXPORTER_UNPACK)
    {
        exporter->answer = EMBED_CALL(
            r2d_skeleton_packer.unpacked, R2dSkeletonPackerCfg, .path = exporter_run_text(R2D_SKELETON_EXPORTER_ATLAS),
            .out = exporter_run_text(R2D_SKELETON_EXPORTER_UNPACKED), .straight = exporter->run_straight,
            .refused_out = exporter->refused, .line_out = &exporter->line, .owner = EXPORTER_OWNER);
        return;
    }
    // Current project gives the meshes of the skeleton file, as the disk has it
    const char *const projects[1] = {exporter->path};
    exporter->answer = EMBED_CALL(
        r2d_skeleton_packer.packed, R2dSkeletonPackerCfg, .path = exporter_run_text(R2D_SKELETON_EXPORTER_INPUT),
        .out = exporter_run_text(R2D_SKELETON_EXPORTER_PACKED), .name = exporter_run_text(R2D_SKELETON_EXPORTER_NAME),
        .packer_read = &exporter->run_packer, .projects_read = projects,
        .projects = (exporter->run_packer.current_project != 0u) ? 1u : 0u, .sheet = &exporter->sheet,
        .refused_out = exporter->refused, .line_out = &exporter->line, .owner = EXPORTER_OWNER);
}

// the task on the worker
static void exporter_worked(void *context)
{
    (void)context;
    SkeletonExporter *const exporter = &s_exporter;
    if (exporter->task == R2D_SKELETON_EXPORTER_EXPORT)
    {
        exporter->answer = REDDO2D_UNREAD;
        exporter->warnings_count = 0u;
        exporter->line = 0u;
        exporter->step = REDDO2D_SHEET_SKELETON;
        exporter_exported(&exporter->copy.skeleton, EMBED_NULL);
    }
    else if (s_tasks[exporter->task].picks != 0u)
    {
        exporter->chosen =
            EMBED_CALL(path_capacity_internal.file_pick, PathCapacityCtx, .path_out = exporter->picked,
                       .capacity_bytes = EMBED_SIZEOF(exporter->picked), .type = s_tasks[exporter->task].pick);
    }
    else
    {
        exporter_packed();
    }
}

// the task `task` given to a worker. 1, or 0 where the system starts none
static int exporter_begun(unsigned int task)
{
    s_exporter.task = task;
    s_exporter.refusal[0] = '\0';
    if (job_workers_started(&s_exporter_workers, 1u) == 0u)
    {
        return 0;
    }
    s_exporter.ticket = job_workers_push(&s_exporter_workers, &s_exporter_work);
    s_exporter.ticket_woken = job_workers_push(&s_exporter_workers, &s_exporter_wakes);
    s_exporter.runs = 1u;
    return 1;
}

int r2d_skeleton_exporter_asked(const R2dSkeletonExporterCfg *args)
{
    if ((exporter_state() != EXPORTER_IDLE) || (args->at == R2D_SKELETON_EXPORTER_NONE) ||
        (args->at == R2D_SKELETON_EXPORTER_EXPORT) || (args->at >= R2D_SKELETON_EXPORTER_TASKS))
    {
        return 0;
    }
    if (args->at == R2D_SKELETON_EXPORTER_PSD)
    {
        const char *const path = exporter_text(R2D_SKELETON_EXPORTER_PSD_PATH);
        return (path[0] != '\0') && (s_exporter.imported != EMBED_NULL) && s_exporter.imported(path, &s_exporter.psd);
    }
    const int packs = args->at == R2D_SKELETON_EXPORTER_PACK;
    const int unpacks = args->at == R2D_SKELETON_EXPORTER_UNPACK;
    const int whole = packs ? ((exporter_text(R2D_SKELETON_EXPORTER_INPUT)[0] != '\0') &&
                               (exporter_text(R2D_SKELETON_EXPORTER_PACKED)[0] != '\0') &&
                               (exporter_text(R2D_SKELETON_EXPORTER_NAME)[0] != '\0'))
                            : ((exporter_text(R2D_SKELETON_EXPORTER_ATLAS)[0] != '\0') &&
                               (exporter_text(R2D_SKELETON_EXPORTER_UNPACKED)[0] != '\0'));
    if ((packs || unpacks) && !whole)
    {
        return 0;
    }
    s_exporter.run_packer = s_exporter.packer.packer;
    s_exporter.run_straight = s_exporter.straight;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_exporter.run_texts, .src = s_exporter.texts,
               .bytes = EMBED_SIZEOF(s_exporter.run_texts));
    return exporter_begun(args->at);
}

int r2d_skeleton_exporter_synced(const R2dSkeletonExporterCfg *args)
{
    char path[REDDO2D_ART_PATH];
    Reddo2dPsdSettings settings;
    EMBED_CALL(reddo2d_psd_import.kept, Reddo2dPsdImportCfg, .file_read = args->psd_read, .settings = &settings);
    return (exporter_state() == EXPORTER_IDLE) && (s_exporter.imported != EMBED_NULL) &&
           EMBED_CALL(r2d_path_whole, R2dPathCfg, .path = args->psd_read->path, .folder = s_exporter.folder,
                      .name_out = path) &&
           s_exporter.imported(path, &settings);
}

void r2d_skeleton_exporter_settled(const R2dSkeletonExporterCfg *args)
{
    EMBED_CALL(reddo2d_psd_import.kept, Reddo2dPsdImportCfg, .file_read = args->psd_read, .settings = &s_exporter.psd);
    (void)EMBED_CALL(r2d_path_whole, R2dPathCfg, .path = args->psd_read->path, .folder = s_exporter.folder,
                     .name_out = exporter_text(R2D_SKELETON_EXPORTER_PSD_PATH));
    exporter_psd_put();
}

// The refusal `answer` at the line `line` of the file at `path` as the refusal on show. The file has its name alone, as
// the pane is narrow
static void exporter_refused(const char *path, unsigned int answer, unsigned int line, unsigned int step)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN, .byte = '/');
    VerbaLinea said = mmgr_line_over(s_exporter.refusal, EMBED_SIZEOF(s_exporter.refusal));
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &s_exporter.sheet,
               .path = (slash != EMBED_NULL) ? (slash + 1) : path, .answer = answer, .line = line, .step = step,
               .text_out = &said);
    (void)mmgr_line_finish(&said);
}

// The answer of the export that ended, as the refusal on show or as none. With Open after export, the output folder of
// an export with no refusal opens
static void exporter_export_taken(void)
{
    if (s_exporter.answer != REDDO2D_READ)
    {
        exporter_refused(s_exporter.path, s_exporter.answer, s_exporter.line, s_exporter.step);
        return;
    }
    if ((s_exporter.run.opens != 0u) && (s_exporter.opened != EMBED_NULL))
    {
        VerbaLinea said = mmgr_line_over(s_exporter.refusal, EMBED_SIZEOF(s_exporter.refusal));
        char folder[REDDO2D_ART_PATH];
        EMBED_CALL(r2d_path_foldered, R2dPathCfg, .path = s_exporter.run.output, .format = s_exporter.run.format,
                   .name_out = folder);
        const int opened = s_exporter.opened(folder, &said);
        (void)mmgr_line_finish(&said);
        s_exporter.refusal[0] = opened ? '\0' : s_exporter.refusal[0];
    }
}

int r2d_skeleton_exporter_started(const R2dSkeletonExporterCfg *args)
{
    SkeletonExporter *const exporter = &s_exporter;
    if (args->preview)
    {
        return EMBED_CALL(r2d_skeleton_export_preview.started, R2dSkeletonExportPreviewCfg,
                          .settings_read = &exporter->settings[exporter->format], .skeleton_read = args->skeleton_read,
                          .path = exporter->path, .folder = exporter->folder, .animation = args->animation,
                          .pose_read = args->pose_read, .woken = exporter->woken);
    }
    if ((exporter_state() != EXPORTER_IDLE) || (args->again && (exporter->ran == 0u)))
    {
        return 0;
    }
    if (!args->again)
    {
        exporter->run = exporter->settings[exporter->format];
        if (!exporter_output_whole())
        {
            exporter_refused(exporter->path, REDDO2D_TEXT_LONG, 0u, REDDO2D_SHEET_SKELETON);
            return 0;
        }
    }
    exporter->ran = 1u;
    exporter->animation = args->animation;
    exporter->skin = args->skin;
    exporter->pins_count = (args->pins < REDDO2D_SKINS) ? args->pins : REDDO2D_SKINS;
    if (exporter->pins_count != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = exporter->pins, .src = args->pins_read,
                   .bytes = exporter->pins_count * EMBED_SIZEOF(unsigned int));
    }
    const int posed = (exporter->run.format >= REDDO2D_FORMAT_GIF) &&
                      (exporter->run.export_type == REDDO2D_EXPORT_POSE) && (args->pose_read != EMBED_NULL);
    if (!posed)
    {
        const int begins = skeleton_text_copy_made(args->skeleton_read, &exporter->copy) &&
                           exporter_begun(R2D_SKELETON_EXPORTER_EXPORT);
        if (!begins)
        {
            skeleton_text_copy_ended(&exporter->copy);
        }
        return begins;
    }
    exporter->refusal[0] = '\0';
    exporter->task = R2D_SKELETON_EXPORTER_EXPORT;
    exporter_exported(args->skeleton_read, args->pose_read);
    exporter_export_taken();
    return 1;
}

// the settings file at the path that a person chose, put on show with its format
static void exporter_loaded(void)
{
    // one read at a time, on the window thread
    static Reddo2dExportSettings s_loaded;
    char *text = EMBED_NULL;
    unsigned long long got = 0ULL;
    unsigned int line = 0u;
    unsigned int answer =
        EMBED_CALL(r2d_file_read, R2dFileCfg, .path = s_exporter.picked, .text_out = &text, .got_out = &got);
    // the text is under 64 MiB, as the read checks, and fits an unsigned int
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_export_settings.read, Reddo2dExportSettingsCfg, .text = text,
                                                   .length = (unsigned int)got, .settings = &s_loaded,
                                                   .owner = EXPORTER_OWNER, .line_out = &line)
                                      : answer;
    if (text != EMBED_NULL)
    {
        g_platform_guard->buf_release(text, EXPORTER_OWNER);
    }
    const int named = (answer == REDDO2D_READ) && (EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg,
                                                              .format = s_loaded.format) != EMBED_NULL);
    if (!named)
    {
        exporter_refused(s_exporter.picked, (answer == REDDO2D_READ) ? REDDO2D_UNKNOWN : answer, line,
                         REDDO2D_SHEET_SKELETON);
        return;
    }
    exporter_output_put(&s_loaded);
    s_exporter.settings[s_loaded.format] = s_loaded;
    s_exporter.format = s_loaded.format;
}

// the settings file at the path that a person chose read into the settings on show in Pack Settings
static void exporter_packer_loaded(void)
{
    Reddo2dPackSettings loaded;
    unsigned int line = 0u;
    exporter_packer_begun(&loaded);
    const unsigned int answer = EMBED_CALL(r2d_skeleton_packer.loaded, R2dSkeletonPackerCfg, .path = s_exporter.picked,
                                           .packer = &loaded, .line_out = &line, .owner = EXPORTER_OWNER);
    if (answer != REDDO2D_READ)
    {
        exporter_refused(s_exporter.picked, answer, line, REDDO2D_SHEET_SKELETON);
        return;
    }
    exporter_packer()->packer = loaded;
}

// The settings on show written to the path that a person chose, those of Pack Settings where `packs` is 1. A path with
// no `.json` at its end takes the end of a settings file of Spine
static void exporter_saved(int packs)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_exporter.picked);
    const embed_word end = EMBED_SIZEOF(s_settings_end) - 1u;
    const int ends =
        (line.at > end) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_exporter.picked + (line.at - end),
                                      .other = s_settings_end, .cap = EMBED_SIZEOF(s_settings_end));
    mmgr_line_put(&line, ends ? "" : (packs ? s_settings_end : s_settings_name));
    // the command line exports the skeleton again by the file alone
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_exporter.settings[s_exporter.format].input,
               .src = s_exporter.path, .cap = REDDO2D_ART_PATH);
    PlatformText text;
    platform_text_begun(&text, EXPORTER_FILE_BYTES, platform_owner_place(EXPORTER_OWNER), PLATFORM_TIER_MOVABLE);
    unsigned int answer = (mmgr_line_finish(&line) != 0ULL) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
    if (answer == REDDO2D_READ)
    {
        answer = packs ? EMBED_CALL(reddo2d_export_settings.packer_written, Reddo2dExportSettingsCfg,
                                    .packer = &exporter_packer()->packer, .text_out = &text)
                       : EMBED_CALL(reddo2d_export_settings.written, Reddo2dExportSettingsCfg,
                                    .settings_read = &s_exporter.settings[s_exporter.format], .text_out = &text);
    }
    const char *const bytes = (answer == REDDO2D_READ) ? platform_text_bytes(&text) : EMBED_NULL;
    if ((answer == REDDO2D_READ) &&
        ((bytes == EMBED_NULL) || !platform_file_written(path, bytes, platform_text_size(&text))))
    {
        answer = REDDO2D_UNWRITTEN;
    }
    platform_text_ended(&text);
    if (answer != REDDO2D_READ)
    {
        exporter_refused(path, answer, 0u, REDDO2D_SHEET_SKELETON);
    }
}

int r2d_skeleton_exporter_ticked(const R2dSkeletonExporterCfg *args)
{
    (void)args;
    if (exporter_state() != EXPORTER_ENDED)
    {
        return 0;
    }
    exporter_waited();
    const unsigned int task = s_exporter.task;
    if (task == R2D_SKELETON_EXPORTER_EXPORT)
    {
        exporter_export_taken();
        return 1;
    }
    if (s_tasks[task].picks == 0u)
    {
        if (s_exporter.answer != REDDO2D_READ)
        {
            exporter_refused(s_exporter.refused, s_exporter.answer, s_exporter.line, REDDO2D_SHEET_SKELETON);
        }
        return 1;
    }
    if (!s_exporter.chosen)
    {
        return 1;
    }
    r2d_path_slashed(s_exporter.picked);
    if (task == R2D_SKELETON_EXPORTER_LOAD)
    {
        exporter_loaded();
    }
    else if (task == R2D_SKELETON_EXPORTER_PACK_LOAD)
    {
        exporter_packer_loaded();
    }
    else if ((task == R2D_SKELETON_EXPORTER_SAVE) || (task == R2D_SKELETON_EXPORTER_PACK_SAVE))
    {
        exporter_saved(task == R2D_SKELETON_EXPORTER_PACK_SAVE);
    }
    else
    {
        const int images = (task == R2D_SKELETON_EXPORTER_FOLDER) && (s_exporter.format > REDDO2D_FORMAT_BINARY);
        VerbaLinea line = mmgr_line_over(exporter_text(s_tasks[task].text), REDDO2D_ART_PATH);
        mmgr_line_put(&line, s_exporter.picked);
        mmgr_line_put(&line, images ? "/" : "");
        (void)mmgr_line_finish(&line);
        exporter_output_put(&s_exporter.settings[s_exporter.format]);
    }
    return 1;
}

void r2d_skeleton_exporter_ended(const R2dSkeletonExporterCfg *args)
{
    (void)args;
    if ((exporter_state() != EXPORTER_IDLE) && (s_tasks[s_exporter.task].picks == 0u))
    {
        exporter_waited();
    }
    EMBED_CALL(r2d_skeleton_export_preview.ended, R2dSkeletonExportPreviewCfg, .at = 0u);
}
