// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_lost_test.c: the check of the export to an older version of Spine. A thing that the version does not hold stays
// out of the JSON and gives one warning at its line. A value at its default gives none.
//
// A version before 4.0 has one curve for each key, as parts of the step. A curve that such a version holds goes out,
// and one that it does not hold gives a warning. The import reads the JSON of each version.
//
// A sample of Spine goes out in its own version with no warning. The text of its import makes the same trip again, and
// the two texts are the same. Its keys turn the shorter way round, as its runtime turns them.
//
// A mesh with an internal vertex outside of its hull gives a warning in each version
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/export.h"
#include "../../../../../../includes/reddo/reddo2d/spine.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of a file of the check, and of a text of an import at most
#define CHECK_FILE (4u << 20u)
#define CHECK_TEXT (64ULL << 20u)

static char s_root[PATH_MAX_LEN];
static char s_file[CHECK_FILE];
static char s_notes[4096];
static Reddo2dSheet s_sheet;
static unsigned int s_line;
static unsigned int s_step;

// the places of the versions in the settings
#define CHECK_41 2u
#define CHECK_40 3u
#define CHECK_38 4u
#define CHECK_37 5u
#define CHECK_35 7u

// A skeleton with things that older versions do not hold: a softness, physics, two mixes of a transform, and a skin
// with a bone. It has a key of the red, green and blue of a `slot` too. The curve of `arm` has one shape for its two
// values, and that of `leg` has two shapes. The turn of `hand` is more than 180 degrees
static const char s_text[] = "skeleton rig\nsize 40 40\nfps 10\nbone root\nbone root.arm x 4 visible true\n"
                             "bone root.leg x 8\nbone root.hand x 9 length 4\nbone root.aim x 12 skin true\n"
                             "slot root.arm.a color ff0000ff\n"
                             "ik reach order 0 bones root.arm target root.aim softness 5\n"
                             "transform copy order 1 bones root.leg target root.aim mixX 0.5 mixY 0.25\n"
                             "physics sway order 2 bone root.hand rotate 1\n"
                             "skin default\nend\nskin red bones root.aim\nend\n"
                             "animation move\ntime 0\n"
                             "root.arm.translate(px 0 0) curve bezier 0.25 0 0.75 10 0.25 0 0.75 20\n"
                             "root.leg.translate(px 0 0) curve bezier 0.25 0 0.75 10 0.5 0 0.75 20\n"
                             "root.hand.rotate(deg 0)\nroot.arm.a.rgb(00ff00)\n"
                             "time 1\nroot.arm.translate(px 10 20)\nroot.leg.translate(px 10 20)\n"
                             "root.hand.rotate(deg 270)\nroot.arm.a.rgb(0000ff)\nend\n";

// a mesh whose last vertex lies outside of its hull
static const char s_mesh[] = "skeleton net\nsize 40 40\nfps 10\nbone root\nslot root.a\nskin default\n"
                             "attachment root.a.b mesh width 4 height 4 hull 3\nuvs 0 0 1 0 1 1 0.1 0.9\n"
                             "triangles 0 1 2 0 2 3\nvertices 0 0 1 0 1 1 0.1 0.9\nend\nend\n";

// the path of `relative` in the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// The `length` bytes at `text` exported as a JSON in the version `version` into the folder `out` of the check. The
// warnings go into s_notes, and the answer is that of the export
static unsigned int exported(const char *text, embed_word length, unsigned int version, const char *out)
{
    static const Reddo2dExportSettings s_none;
    Reddo2dExportSettings settings = s_none;
    char folder[PATH_MAX_LEN];
    path_of(out, folder);
    (void)platform_folder_made(folder);
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &settings,
               .format = REDDO2D_FORMAT_JSON);
    settings.version = version;
    PlatformText notes;
    platform_text_begun(&notes, EMBED_SIZEOF(s_notes) - 1u, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    // the text of a sample is far below 4 GiB
    const unsigned int answer =
        EMBED_CALL(reddo2d_export.ran, Reddo2dExportCfg, .text = text, .length = (unsigned int)length, .folder = s_root,
                   .out = folder, .settings_read = &settings, .notes_out = &notes, .sheet = &s_sheet,
                   .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
    const unsigned long long size = platform_text_size(&notes);
    const int whole = platform_text_read(&notes, 0ULL, s_notes, size);
    s_notes[whole ? size : 0ULL] = '\0';
    platform_text_ended(&notes);
    return answer;
}

// the check of the answer `answer` of the export of `what`, with the line and the step of a refusal
static void answer_checked(unsigned int answer, const char *what)
{
    char message[256];
    VerbaLinea line = mmgr_line_over(message, EMBED_SIZEOF(message));
    mmgr_line_put(&line, what);
    mmgr_line_put(&line, " goes out with the answer ");
    mmgr_line_decimal(&line, answer, 1u);
    mmgr_line_put(&line, " at line ");
    mmgr_line_decimal(&line, s_line, 1u);
    mmgr_line_put(&line, " and step ");
    mmgr_line_decimal(&line, s_step, 1u);
    (void)mmgr_line_finish(&line);
    cli_check(answer == REDDO2D_READ, message);
}

// the file `relative` of the check read into s_file, and its bytes, 0 for one that is not there
static unsigned long long file_read(const char *relative)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    unsigned long long size = 0ULL;
    const int whole = platform_file_read(path, s_file, EMBED_SIZEOF(s_file) - 1u, &size);
    s_file[whole ? size : 0ULL] = '\0';
    return whole ? size : 0ULL;
}

// 1 where the terminated `text` of at most `room` bytes holds `part`
static int text_has(const char *text, embed_word room, const char *part)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text, .cap = room, .other = part,
                      .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = room)) != EMBED_NULL;
}

// The JSON of the last read imported onto `text` as the skeleton `name`. The answer is that of the import
static unsigned int imported(unsigned long long size, const char *name, PlatformText *text)
{
    unsigned int line = 0u;
    return EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = s_file, .length = (unsigned int)size,
                      .name = name, .text_out = text, .owner = g_view_owner, .line_out = &line);
}

// A version: its place, its folder, what its JSON has, and its warnings
typedef struct
{
    unsigned int version;
    const char *out;
    const char *held[4];
    const char *notes;
} CheckVersion;

#define CHECK_NOTE(line_, word_) line_ ": a thing that the version does not hold: " word_ "\n"

static void versions_checked(void)
{
    static const CheckVersion s_versions[] = {
        {0u, "new", {"\"spine\":\"4.3\"", "\"type\":\"physics\"", "\"softness\":5", "\"rgb\":["}, ""},
        {CHECK_41,
         "41",
         {"\"spine\":\"4.1\"", "\"softness\":5", "\"rgb\":[", "\"mixY\":0.25"},
         CHECK_NOTE("12", "physics")},
        {CHECK_40,
         "40",
         {"\"spine\":\"4.0\"", "\"softness\":5", "\"rgb\":[", "\"mixY\":0.25"},
         CHECK_NOTE("12", "physics")},
        {CHECK_38,
         "38",
         {"\"spine\":\"3.8\"", "\"curve\":0.25,\"c3\":0.75}", "\"translateMix\":0.5", "\"angle\":-270"},
         CHECK_NOTE("11", "translateMix") CHECK_NOTE("12", "physics") CHECK_NOTE("20", "curve")
             CHECK_NOTE("21", "rotate") CHECK_NOTE("22", "rgb")},
        {CHECK_37,
         "37",
         {"\"spine\":\"3.7\"", "\"curve\":[0.25,0,0.75,1]", "\"skins\":{\"default\":{}", "{\"time\":0,\"angle\":0}"},
         CHECK_NOTE("8", "skin") CHECK_NOTE("10", "softness") CHECK_NOTE("11", "translateMix")
             CHECK_NOTE("12", "physics") CHECK_NOTE("15", "bones") CHECK_NOTE("20", "curve") CHECK_NOTE("21", "rotate")
                 CHECK_NOTE("22", "rgb")},
        {CHECK_35,
         "35",
         {"\"spine\":\"3.5\"", "\"curve\":[0.25,0,0.75,1]", "\"skins\":{\"default\":{}", "{\"time\":0,\"angle\":0}"},
         CHECK_NOTE("8", "skin") CHECK_NOTE("10", "softness") CHECK_NOTE("11", "translateMix")
             CHECK_NOTE("12", "physics") CHECK_NOTE("15", "bones") CHECK_NOTE("20", "curve") CHECK_NOTE("21", "rotate")
                 CHECK_NOTE("22", "rgb")}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_versions) / EMBED_SIZEOF(s_versions[0])); at += 1u)
    {
        const CheckVersion *const version = &s_versions[at];
        answer_checked(exported(s_text, EMBED_SIZEOF(s_text) - 1u, version->version, version->out), version->out);
        const int noted = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_notes, .other = version->notes,
                                     .cap = EMBED_SIZEOF(s_notes));
        cli_check(noted, noted ? "each thing that the version does not hold gives its warning" : s_notes);
        char relative[64];
        VerbaLinea line = mmgr_line_over(relative, EMBED_SIZEOF(relative));
        mmgr_line_put(&line, version->out);
        mmgr_line_put(&line, "/rig.json");
        (void)mmgr_line_finish(&line);
        const unsigned long long size = file_read(relative);
        for (unsigned int part = 0u; part < 4u; part += 1u)
        {
            cli_check(text_has(s_file, EMBED_SIZEOF(s_file), version->held[part]), version->held[part]);
        }
        PlatformText text;
        platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        cli_check((size != 0ULL) && (imported(size, "rig", &text) == REDDO2D_READ),
                  "the import reads the JSON of the version");
        platform_text_ended(&text);
    }
}

// a slider, its key and its place in a skin stay out of an export in an older version, with one warning
static void slider_checked(void)
{
    static const char s_slid[] = "skeleton slid\nsize 8 8\nbone root\n"
                                 "slider glide animation turn skin true\n"
                                 "skin red slider glide\nend\n"
                                 "animation turn\ntime 0\nroot.rotate(deg 5)\nend\n"
                                 "animation drive\ntime 0\nglide.time(0.5)\nend\n";
    cli_check((exported(s_slid, EMBED_SIZEOF(s_slid) - 1u, 0u, "slid") == REDDO2D_READ) && (s_notes[0] == '\0'),
              "the newest version holds a slider at its line");
    answer_checked(exported(s_slid, EMBED_SIZEOF(s_slid) - 1u, CHECK_41, "slid"), "slid");
    const int noted = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_notes, .other = CHECK_NOTE("4", "slider"),
                                 .cap = EMBED_SIZEOF(s_notes));
    cli_check(noted, noted ? "a slider gives its warning" : s_notes);
    const unsigned long long size = file_read("slid/slid.json");
    cli_check((size != 0ULL) && text_has(s_file, EMBED_SIZEOF(s_file), "\"turn\"") &&
                  !text_has(s_file, EMBED_SIZEOF(s_file), "glide"),
              "the file has the animations, and nothing of the slider");
}

// the maps, the clamp and the localTarget of a transform stay out of an export in an older version, with a warning each
static void maps_checked(void)
{
    static const char s_mapped[] = "skeleton mapped\nsize 8 8\nbone root\nbone root.lead\nbone root.follow\n"
                                   "transform dial bones root.follow target root.lead local true localTarget false "
                                   "clamp true rotate.x \"0 0 9 1\"\n";
    cli_check((exported(s_mapped, EMBED_SIZEOF(s_mapped) - 1u, 0u, "mapped") == REDDO2D_READ) && (s_notes[0] == '\0'),
              "the newest version holds a map at its line");
    answer_checked(exported(s_mapped, EMBED_SIZEOF(s_mapped) - 1u, CHECK_41, "mapped"), "mapped");
    cli_check(text_has(s_notes, EMBED_SIZEOF(s_notes), CHECK_NOTE("6", "properties")), "a map gives its warning");
    cli_check(text_has(s_notes, EMBED_SIZEOF(s_notes), CHECK_NOTE("6", "clamp")), "the clamp gives its warning");
    cli_check(text_has(s_notes, EMBED_SIZEOF(s_notes), CHECK_NOTE("6", "localTarget")),
              "localTarget gives its warning");
}

// `scaleY uniform` of an ik goes out as `uniform` in a version before 4.3, and the volume gives a warning
static void scaled_checked(void)
{
#define CHECK_SCALED(keys_)                                                                                            \
    "skeleton scaled\nsize 8 8\nbone root\nbone root.arm length 4\nbone root.goal x 9\n"                               \
    "ik reach bones root.arm target root.goal stretch true " keys_ "\n"
    static const char s_uniform[] = CHECK_SCALED("scaleY uniform");
    static const char s_volume[] = CHECK_SCALED("scaleY volume");
    answer_checked(exported(s_uniform, EMBED_SIZEOF(s_uniform) - 1u, CHECK_41, "scaled"), "scaled");
    (void)file_read("scaled/scaled.json");
    cli_check((s_notes[0] == '\0') && text_has(s_file, EMBED_SIZEOF(s_file), "\"uniform\":true"),
              "a uniform scale goes out as `uniform`");
    answer_checked(exported(s_volume, EMBED_SIZEOF(s_volume) - 1u, CHECK_41, "scaled"), "scaled");
    (void)file_read("scaled/scaled.json");
    cli_check(text_has(s_notes, EMBED_SIZEOF(s_notes), CHECK_NOTE("6", "scaleY")) &&
                  !text_has(s_file, EMBED_SIZEOF(s_file), "\"uniform\""),
              "the volume gives its warning");
}

// a linked mesh whose mesh is in another `slot` stays out of an export in an older version, with a warning
static void across_checked(void)
{
    static const char s_across[] = "skeleton across\nsize 8 8\nbone root\nslot root.a\nslot root.b\nskin default\n"
                                   "attachment root.a.m mesh path face width 8 height 4\nuvs 0 0 1 0 1 1\n"
                                   "triangles 0 1 2\nvertices 0 0 4 0 4 4\nend\n"
                                   "attachment root.b.n linkedmesh parent m slot root.a path face width 8 height 4\n"
                                   "end\n";
    cli_check((exported(s_across, EMBED_SIZEOF(s_across) - 1u, 0u, "across") == REDDO2D_READ) && (s_notes[0] == '\0'),
              "the newest version holds a linked mesh whose mesh is in another `slot`");
    answer_checked(exported(s_across, EMBED_SIZEOF(s_across) - 1u, CHECK_41, "across"), "across");
    const unsigned long long size = file_read("across/across.json");
    cli_check(text_has(s_notes, EMBED_SIZEOF(s_notes), CHECK_NOTE("12", "slot")) && (size != 0ULL) &&
                  text_has(s_file, EMBED_SIZEOF(s_file), "\"type\":\"mesh\"") &&
                  !text_has(s_file, EMBED_SIZEOF(s_file), "linkedmesh"),
              "an older version leaves it out with a warning");
}

// a key of a folder of the draw order stays out of an export in an older version, with a warning
static void folder_checked(void)
{
    static const char s_hair[] =
        "skeleton folder\nsize 8 8\nbone root\nslot root.a\nslot root.b\nanimation go\ntime 0\n"
        "root.a.draworder(1)\ndraworder root.b root.a\nend\n";
    cli_check((exported(s_hair, EMBED_SIZEOF(s_hair) - 1u, 0u, "folder") == REDDO2D_READ) && (s_notes[0] == '\0'),
              "the newest version holds a key of a folder of the draw order");
    answer_checked(exported(s_hair, EMBED_SIZEOF(s_hair) - 1u, CHECK_41, "folder"), "folder");
    const unsigned long long size = file_read("folder/folder.json");
    cli_check(text_has(s_notes, EMBED_SIZEOF(s_notes), CHECK_NOTE("9", "folder")) && (size != 0ULL) &&
                  text_has(s_file, EMBED_SIZEOF(s_file), "drawOrder") &&
                  !text_has(s_file, EMBED_SIZEOF(s_file), "drawOrderFolder"),
              "an older version leaves it out with a warning, and the draw order stays");
}

// A sample of an older version of Spine: its path under build/spine_samples, the place of its version and its name.
// `near` is 1 where a curve moves a value by less than a hundredth. A float does not hold each part of such a step, and
// the last digit of a handle can then differ from trip to trip
typedef struct
{
    const char *path;
    unsigned int version;
    const char *name;
    unsigned int near;
} CheckSample;

// the text `text` written as the file of the sample `name` with the mark `mark`
static void sample_kept(const char *name, const char *mark, PlatformText *text)
{
    char relative[64];
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(relative, EMBED_SIZEOF(relative));
    mmgr_line_put(&line, "samples/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, mark);
    mmgr_line_put(&line, ".skeleton");
    (void)mmgr_line_finish(&line);
    path_of(relative, path);
    (void)platform_file_written(path, platform_text_bytes(text), platform_text_size(text));
}

static void samples_checked(void)
{
    static const CheckSample s_samples[] = {
        {"../spine_samples/3.5/spineboy/spineboy.json", CHECK_35, "spineboy35", 1u},
        {"../spine_samples/3.8/spineboy/spineboy-pro.json", CHECK_38, "spineboy38", 0u}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_samples) / EMBED_SIZEOF(s_samples[0])); at += 1u)
    {
        const CheckSample *const sample = &s_samples[at];
        unsigned long long size = 0ULL;
        if (!platform_file_read(sample->path, s_file, EMBED_SIZEOF(s_file) - 1u, &size))
        {
            continue;
        }
        s_file[size] = '\0';
        PlatformText texts[2];
        platform_text_begun(&texts[0], CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        platform_text_begun(&texts[1], CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        cli_check(imported(size, sample->name, &texts[0]) == REDDO2D_READ, sample->path);
        const char *const first = platform_text_bytes(&texts[0]);
        const embed_word length = (embed_word)platform_text_size(&texts[0]);
        cli_check((first != EMBED_NULL) && (exported(first, length, sample->version, "samples") == REDDO2D_READ),
                  "a sample goes out in its own version");
        cli_check(s_notes[0] == '\0', (s_notes[0] == '\0') ? "with no warning" : s_notes);
        char relative[64];
        VerbaLinea line = mmgr_line_over(relative, EMBED_SIZEOF(relative));
        mmgr_line_put(&line, "samples/");
        mmgr_line_put(&line, sample->name);
        mmgr_line_put(&line, ".json");
        (void)mmgr_line_finish(&line);
        const unsigned long long again = file_read(relative);
        cli_check((again != 0ULL) && (imported(again, sample->name, &texts[1]) == REDDO2D_READ),
                  "the import reads that JSON");
        const char *const second = platform_text_bytes(&texts[1]);
        sample_kept(sample->name, "-first", &texts[0]);
        sample_kept(sample->name, "-second", &texts[1]);
        const unsigned int answer =
            exported(second, (embed_word)platform_text_size(&texts[1]), sample->version, "samples");
        PlatformText last;
        platform_text_begun(&last, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        cli_check((answer == REDDO2D_READ) && (imported(file_read(relative), sample->name, &last) == REDDO2D_READ),
                  "the text of that import makes the trip too");
        const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = platform_text_bytes(&last), .other = second,
                                    .bytes = (embed_word)platform_text_size(&last)) == 0;
        cli_check((platform_text_size(&last) == platform_text_size(&texts[1])) && (same || (sample->near != 0u)),
                  "the texts of the two trips are the same");
        sample_kept(sample->name, "-last", &last);
        platform_text_ended(&last);
        platform_text_ended(&texts[1]);
        platform_text_ended(&texts[0]);
    }
}

// two turns of a file of version 3.8, and the angles that reddo2d turns by
static void turns_checked(void)
{
    static const char s_turns[] =
        "{\"skeleton\":{\"spine\":\"3.8.99\",\"width\":4,\"height\":4},\"bones\":[{\"name\":\"root\"}],\"animations\":"
        "{\"spin\":{\"bones\":{\"root\":{\"rotate\":[{\"angle\":10},{\"time\":1,\"angle\":350,\"curve\":0.25,\"c3\":0."
        "75},"
        "{\"time\":2,\"angle\":20},{\"time\":3,\"angle\":-170}]}}}}}";
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_turns, .bytes = EMBED_SIZEOF(s_turns));
    PlatformText text;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    const unsigned int answer = imported(EMBED_SIZEOF(s_turns) - 1u, "turns", &text);
    const char *const bytes = platform_text_bytes(&text);
    const embed_word size = (embed_word)platform_text_size(&text);
    cli_check(
        (answer == REDDO2D_READ) && (bytes != EMBED_NULL) && text_has(bytes, size, "time 0\nroot.rotate(-10)\n") &&
            text_has(bytes, size, "time 1\nroot.rotate(10) curve bezier 1.25 10 1.75 -20\n") &&
            text_has(bytes, size, "time 2\nroot.rotate(-20)\n") && text_has(bytes, size, "time 3\nroot.rotate(-190)\n"),
        (bytes != EMBED_NULL) ? bytes : "the keys turn the shorter way round");
    platform_text_ended(&text);
}

static void meshes_checked(void)
{
    static const char s_note[] = "7: a mesh with an internal vertex outside the hull: b\n";
    cli_check((exported(s_mesh, EMBED_SIZEOF(s_mesh) - 1u, 0u, "net") == REDDO2D_READ) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_notes, .other = s_note, .cap = EMBED_SIZEOF(s_notes)),
              "a mesh with an internal vertex outside of its hull gives a warning");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("spine_lost", s_root);
    versions_checked();
    slider_checked();
    maps_checked();
    scaled_checked();
    across_checked();
    folder_checked();
    meshes_checked();
    turns_checked();
    samples_checked();
    return cli_on_check();
}
