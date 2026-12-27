// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_export.c: the word `export` of r2d. `r2d export <skeleton> <folder> <export> [--clean]` exports a skeleton as the
// command line of Spine does (export.h). The export is `json`, `json+pack`, `binary` or `binary+pack`. Else it is the
// path of a settings file that Save of the Export dialog gives (export_settings.h).
//
// `r2d export <settings> [--clean]` takes the skeleton and the folder from `input` and `output` of the settings. In
// place of a skeleton, a folder exports each skeleton in it, in the order of their names. With Skeletons at the one
// that the settings name, that one alone goes out. The images of each skeleton of a folder go into a folder with its
// name.
//
//
// The word opens no window. A refusal goes to the standard error as a compiler gives a fault: the path, the line and
// the reason. The path is that of the settings for a refusal of the settings
#include "../../includes/program/command_line/command_line_base_calls.h"
#include "../../includes/reddo/reddo2d/export.h"
#include "../../includes/reddo/reddo2d/export_sink.h"
#include "r2d.h"

// the owner of the cells of the export, the owner of r2d
#define R2D_EXPORT_OWNER g_r2d_owner

// A word of an export: its text, its format, and 1 where it packs an atlas
typedef struct
{
    const char *word;
    unsigned int format;
    unsigned int pack;
} R2dExportWord;

static const R2dExportWord s_words[] = {
    {"json", REDDO2D_FORMAT_JSON, 0u},
    {"json+pack", REDDO2D_FORMAT_JSON, 1u},
    {"binary", REDDO2D_FORMAT_BINARY, 0u},
    {"binary+pack", REDDO2D_FORMAT_BINARY, 1u},
};
// the end of the name of a skeleton file, and the bytes of a name of a file at most
#define R2D_EXPORT_END ".skeleton"
#define R2D_EXPORT_NAME 256u
// the bytes of the warnings of an export at most
#define R2D_EXPORT_NOTES 1048576u
#define R2D_EXPORT_WORDS (EMBED_SIZEOF(s_words) / EMBED_SIZEOF(s_words[0]))

// 1 where the word `one` is `other`
static int export_word_is(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = PATH_MAX_LEN) != 0;
}

// The settings of the export `word` into `settings`: those of a word of the table, or those of the file at the path
// `word`. The answer is REDDO2D_READ, or a refusal of the file at the line in `line_out`
static unsigned int export_settings_read(const char *word, Reddo2dExportSettings *settings, unsigned int *line_out)
{
    for (unsigned int at = 0u; at < R2D_EXPORT_WORDS; at += 1u)
    {
        if (export_word_is(word, s_words[at].word))
        {
            EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = settings,
                       .format = s_words[at].format);
            settings->pack = s_words[at].pack;
            return REDDO2D_READ;
        }
    }
    char *text = EMBED_NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = EMBED_CALL(r2d_file_read, R2dFileCfg, .path = word, .text_out = &text, .got_out = &got);
    // the text is under 64 MiB, as the read checks, and fits an unsigned int
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_export_settings.read, Reddo2dExportSettingsCfg, .text = text,
                                                   .length = (unsigned int)got, .settings = settings,
                                                   .owner = R2D_EXPORT_OWNER, .line_out = line_out)
                                      : answer;
    if (text != EMBED_NULL)
    {
        g_platform_guard->buf_release(text, R2D_EXPORT_OWNER);
    }
    return answer;
}

// The refusal `answer` of the step `step` at the line `line` of the file at `path` said. The answer is 1
static int export_refused(const char *path, const Reddo2dSheet *sheet, unsigned int answer, unsigned int line,
                          unsigned int step)
{
    char said[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    VerbaLinea refusal = mmgr_line_over(said, EMBED_SIZEOF(said));
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = (Reddo2dSheet *)sheet, .path = path,
               .answer = answer, .line = line, .step = step, .text_out = &refusal);
    mmgr_line_ch(&refusal, '\n');
    (void)mmgr_line_finish(&refusal);
    EMBED_CALL(r2d_said, R2dCfg, .text = said);
    return 1;
}

// Each warning of the export on the text `notes` said for the file at `path`, a line each. A warning is a line
// `<line>: <text>` (export.h)
static void export_warned(const char *path, PlatformText *notes)
{
    const char *const bytes = platform_text_bytes(notes);
    const embed_word size = (bytes != EMBED_NULL) ? (embed_word)platform_text_size(notes) : 0u;
    embed_word at = 0u;
    while (at < size)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = bytes + at, .cap = size - at, .byte = '\n');
        // the end lies inside the text, at or after the start of the line
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - (bytes + at)) : (size - at);
        char said[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
        VerbaLinea line = mmgr_line_over(said, EMBED_SIZEOF(said));
        mmgr_line_put(&line, path);
        mmgr_line_ch(&line, ':');
        const embed_word digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = bytes + at, .cap = length, .other = "0123456789");
        (void)mmgr_line_put_n(&line, bytes + at, digits);
        mmgr_line_put(&line, ": warning");
        (void)mmgr_line_put_n(&line, bytes + at + digits, length - digits);
        mmgr_line_ch(&line, '\n');
        (void)mmgr_line_finish(&line);
        EMBED_CALL(r2d_said, R2dCfg, .text = said);
        at += length + 1u;
    }
}

// The skeleton at `path` exported by `settings` into `out` (export.h). The call makes its
// folder where that is not there. The
// answer is 0, or 1 for a refusal
static int export_written(const char *path, const char *out, const Reddo2dExportSettings *settings)
{
    // the skeletons of a folder export one after the other, and each export gives its cells back
    static Reddo2dSheet s_sheet;
    char *text = EMBED_NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = EMBED_CALL(r2d_file_read, R2dFileCfg, .path = path, .text_out = &text, .got_out = &got);
    char made[REDDO2D_ART_PATH];
    EMBED_CALL(r2d_path_foldered, R2dPathCfg, .path = out, .format = settings->format, .name_out = made);
    answer = ((answer == REDDO2D_READ) && !platform_folders_made(made, 0755u)) ? REDDO2D_UNWRITTEN : answer;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        folder[0u] = '.';
        folder[1u] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    char name[REDDO2D_CHAIN_BYTES];
    const int named = EMBED_CALL(r2d_path_stemmed, R2dPathCfg, .path = path, .name_out = name);
    PlatformText notes;
    platform_text_begun(&notes, R2D_EXPORT_NOTES, platform_owner_place(R2D_EXPORT_OWNER), PLATFORM_TIER_MOVABLE);
    // the text is under 64 MiB, as the read checks, and fits an unsigned int
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_export.ran, Reddo2dExportCfg, .text = text, .length = (unsigned int)got,
                              .folder = folder, .out = out, .settings_read = settings,
                              .project = named ? name : EMBED_NULL, .skin = REDDO2D_NONE, .sheet = &s_sheet,
                              .owner = R2D_EXPORT_OWNER, .line_out = &line, .step_out = &step, .notes_out = &notes)
                 : answer;
    export_warned(path, &notes);
    platform_text_ended(&notes);
    if (text != EMBED_NULL)
    {
        g_platform_guard->buf_release(text, R2D_EXPORT_OWNER);
    }
    return (answer == REDDO2D_READ) ? 0 : export_refused(path, &s_sheet, answer, line, step);
}

// 1 where the word `out` needs no slash after it. A data format takes its folder with none, and a path can have one at
// its end. An export of images can also give the path of its file, with the end of the format. `several` is 1 for a
// folder of skeletons
static int export_filed(const char *out, const Reddo2dExportSettings *settings, int several)
{
    const char *const end = EMBED_CALL(reddo2d_export_sink.extension, Reddo2dExportSinkCfg, .settings_read = settings);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = out, .cap = REDDO2D_ART_PATH);
    const embed_word ends = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = REDDO2D_SETTING_BYTES);
    const int slashed = (length != 0u) && ((out[length - 1u] == '/') || (out[length - 1u] == '\\'));
    const int file =
        !several && (length > ends) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = out + length - ends, .cap = ends, .other = end, .ci = 1);
    return (settings->format <= REDDO2D_FORMAT_BINARY) || slashed || file;
}

// A walk of a folder: the names of its skeletons at `names`, each with R2D_EXPORT_NAME bytes, EMBED_NULL for the pass
// that counts. Then come the room of the table and the count of the skeletons
typedef struct
{
    char (*names)[R2D_EXPORT_NAME];
    unsigned int room;
    unsigned int count;
} R2dExportWalk;

// one entry of the folder: a skeleton file counts, and its name goes into the table
static void export_heard(void *context, const char *name, int folder)
{
    R2dExportWalk *const walk = (R2dExportWalk *)context;
    const embed_word end = EMBED_SIZEOF(R2D_EXPORT_END) - 1u;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = R2D_EXPORT_NAME);
    const int skeleton = !folder && (length > end) && (length < R2D_EXPORT_NAME) &&
                         EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name + length - end, .cap = end,
                                    .other = R2D_EXPORT_END, .ci = 1);
    if (!skeleton || ((walk->names != EMBED_NULL) && (walk->count >= walk->room)))
    {
        return;
    }
    if (walk->names != EMBED_NULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = walk->names[walk->count], .val = 0u, .bytes = R2D_EXPORT_NAME);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->names[walk->count], .src = name, .bytes = length);
    }
    walk->count += 1u;
}

// the order of two names, each 0 after its end
static int export_order(const void *left, const void *right)
{
    // the difference of two bytes fits an int
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = R2D_EXPORT_NAME);
}

// The skeleton `name` of the folder `input` exported into `out`. The images of a skeleton go into a folder with its
// name, as two skeletons can have an animation of one name. The answer is 0, or 1 for a refusal
static int export_named(const char *input, const char *name, const char *out, const Reddo2dExportSettings *settings)
{
    static const Reddo2dSheet s_none;
    char path[PATH_MAX_LEN];
    char into[PATH_MAX_LEN];
    char stem[REDDO2D_CHAIN_BYTES];
    const int stemmed = EMBED_CALL(r2d_path_stemmed, R2dPathCfg, .path = name, .name_out = stem);
    const int single = (settings->skeleton_type == REDDO2D_EXPORT_SINGLE) && (settings->skeleton[0] != '\0');
    if (stemmed && single && !export_word_is(settings->skeleton, stem))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, input);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    int whole = stemmed && (mmgr_line_finish(&line) != 0u);
    line = mmgr_line_over(into, EMBED_SIZEOF(into));
    mmgr_line_put(&line, out);
    if (settings->format > REDDO2D_FORMAT_BINARY)
    {
        mmgr_line_put(&line, stem);
        mmgr_line_ch(&line, '/');
    }
    whole = (mmgr_line_finish(&line) != 0u) && whole;
    return whole ? export_written(path, into, settings)
                 : export_refused(name, &s_none, REDDO2D_TEXT_LONG, 0u, REDDO2D_SHEET_SKELETON);
}

// Each skeleton of the folder `input` exported into `out`. A refusal of one skeleton does not stop the next one. The
// answer is 0, or 1 for a refusal and for a folder with no skeleton
static int export_folder(const char *input, const char *out, const Reddo2dExportSettings *settings)
{
    static const Reddo2dSheet s_none;
    R2dExportWalk walk = {.names = EMBED_NULL};
    if (!platform_folder_listed(input, export_heard, &walk) || (walk.count == 0u))
    {
        return export_refused(input, &s_none, REDDO2D_UNREAD, 0u, REDDO2D_SHEET_SKELETON);
    }
    // the count widens before the product, and the second half is the room of the sort
    walk.room = walk.count;
    walk.names = g_platform_guard->temporary_buf_alloc((embed_word)walk.room * 2u * R2D_EXPORT_NAME, R2D_EXPORT_OWNER);
    if (walk.names == EMBED_NULL)
    {
        return export_refused(input, &s_none, REDDO2D_NO_CELL, 0u, REDDO2D_SHEET_SKELETON);
    }
    walk.count = 0u;
    int refused = !platform_folder_listed(input, export_heard, &walk);
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = walk.names, .bytes = R2D_EXPORT_NAME,
                     .scratch = walk.names + walk.room, .count = walk.count, .order = export_order);
    for (unsigned int at = 0u; at < walk.count; at += 1u)
    {
        refused = (export_named(input, walk.names[at], out, settings) != 0) || refused;
    }
    g_platform_guard->buf_release(walk.names, R2D_EXPORT_OWNER);
    return refused ? 1 : 0;
}

int r2d_exported(const R2dWordsCfg *args)
{
    const int cleans = (args->count > 3) && export_word_is(args->words[args->count - 1], "--clean");
    const int count = args->count - (cleans ? 1 : 0);
    if ((count != 5) && (count != 3))
    {
        EMBED_CALL(r2d_said, R2dCfg, .text = command_line_message("r2d.export-usage"));
        EMBED_CALL(r2d_said, R2dCfg, .text = "\n");
        return 2;
    }
    // a run of r2d exports by one settings file
    static Reddo2dExportSettings s_settings;
    static const Reddo2dSheet s_none;
    unsigned int line = 0u;
    const char *const word = args->words[count - 1];
    unsigned int answer = export_settings_read(word, &s_settings, &line);
    const int given = count == 5;
    const int whole = given || ((s_settings.input[0] != '\0') && (s_settings.output[0] != '\0'));
    // the word of an export alone, and a file with no `input` or no `output`, give no path
    answer = ((answer == REDDO2D_READ) && !whole) ? REDDO2D_NO_HEAD : answer;
    if (answer != REDDO2D_READ)
    {
        return export_refused(word, &s_none, answer, line, REDDO2D_SHEET_SKELETON);
    }
    s_settings.clean = cleans ? 1u : s_settings.clean;
    const char *const input = given ? args->words[2] : s_settings.input;
    const int several = platform_folder_is(input);
    char out[REDDO2D_ART_PATH];
    VerbaLinea path = mmgr_line_over(out, EMBED_SIZEOF(out));
    char folder[PATH_MAX_LEN];
    char output[REDDO2D_ART_PATH] = "";
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = input, .out = folder))
    {
        // a name alone is in the folder at hand
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = folder, .src = ".", .cap = EMBED_SIZEOF(folder));
    }
    // the output of the settings is a path from the folder of the skeleton
    const int beside = given || EMBED_CALL(r2d_path_whole, R2dPathCfg, .path = s_settings.output,
                                           .folder = several ? input : folder, .name_out = output);
    mmgr_line_put(&path, given ? args->words[3] : output);
    if (given && !export_filed(args->words[3], &s_settings, several))
    {
        mmgr_line_ch(&path, '/');
    }
    if (!beside || (mmgr_line_finish(&path) == 0u))
    {
        return export_refused(word, &s_none, REDDO2D_TEXT_LONG, 0u, REDDO2D_SHEET_SKELETON);
    }
    return several ? export_folder(input, out, &s_settings) : export_written(input, out, &s_settings);
}
