// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_test.c: the check of the export to Spine by the ruleset of Spine 4.2. A skeleton goes out as a JSON, and
// the import gives its text back. That text goes out again, and the two files of JSON are the same bytes. So are the
// two texts of the import.
//
// The skeleton of the check has each kind of record. Its JSON holds the signs, the names and the curves of Spine. Each
// sample of Spine under build/spine_samples makes the same two trips. The second text has as many lines as the first
// import, but for an empty `audio`. A sample that is not there has no check. The files of each go into
// build/reddo2d_test/spine_write.
//
// A thing that Spine 4.2 does not hold is a refusal at its line, with no text
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/spine.h"
#include "../../../../../../includes/reddo/reddo2d/spine_write.h"
#include "../../../ui/cli/cli_check.h"

// the ruleset of Spine 4.2, from the folder that the checks run in
#define CHECK_SPINE "../../includes/reddo/reddo2d/rulesets/spine4_2.rrs"

// the most bytes of the ruleset, of the cell of its tables, of a file, and of a text of an import
#define CHECK_RULES_BYTES 32768u
#define CHECK_CELL_BYTES 131072u
#define CHECK_FILE (4u << 20u)
#define CHECK_TEXT (64ULL << 20u)

static char s_rules_text[CHECK_RULES_BYTES];
static double s_rules_cell[CHECK_CELL_BYTES / sizeof(double)];
static Reddo2dRules s_rules;
static char s_file[CHECK_FILE];
static char s_root[PATH_MAX_LEN];

// A sample of Spine: its folder under build/spine_samples, its JSON, and the name of its skeleton
typedef struct
{
    const char *folder;
    const char *json;
    const char *name;
} CheckSample;

static const CheckSample s_samples[] = {{"3.5/spineboy", "spineboy.json", "spineboy35"},
                                        {"3.8/spineboy", "spineboy-pro.json", "spineboy38"},
                                        {"4.2/spineboy", "spineboy-pro.json", "spineboy42"},
                                        {"raptor", "raptor-pro.json", "raptor"},
                                        {"owl", "owl-pro.json", "owl"},
                                        {"mix-and-match", "mix-and-match-pro.json", "mix-and-match"},
                                        {"stretchyman", "stretchyman-pro.json", "stretchyman"}};

// A skeleton with each kind of record. Two bones and two `slot` records have the link `hand`. One `time` gives a curve
// that its keys share, and one key gives a curve of its own
static const char s_skeleton[] = "skeleton whole\n"
                                 "x -10\n"
                                 "y -25\n"
                                 "size 20 30\n"
                                 "fps 24\n"
                                 "images ./images/\n"
                                 "bone root\n"
                                 "bone root.left x 2 y 3 rotation 10 shearY 4 length 8\n"
                                 "bone root.left.hand x 5\n"
                                 "bone root.right x -2 inherit noScale color ff0000ff\n"
                                 "bone root.right.hand x 5 scaleX 2\n"
                                 "bone root.aim y 6\n"
                                 "slot root.left.hand.glove color ff000080 attachment glove\n"
                                 "slot root.right.hand.glove dark 102030 blend additive\n"
                                 "slot root.track\n"
                                 "slot root.mask\n"
                                 "ik reach order 0 bones root.left root.left.hand target root.aim bendPositive false\n"
                                 "transform copy order 1 bones root.right target root.aim rotation 5 y 2 mixRotate 0.5"
                                 " mixX 0.25 mixY 0.25\n"
                                 "path slide order 2 bones root.aim target root.track rotation 3 mixX 0.5 mixY 0.75\n"
                                 "physics sway order 3 bone root.right.hand rotate 1 inertia 0.5 damping 0.85\n"
                                 "event step int 3 string \"a b\"\n"
                                 "skin default\n"
                                 "attachment root.left.hand.glove.glove region path hero.glove x 1 y 2 rotation 30"
                                 " width 8 height 4\n"
                                 "attachment root.right.hand.glove.net mesh width 4 height 4 hull 3\n"
                                 "uvs 0 0 1 0 1 1\n"
                                 "triangles 0 1 2\n"
                                 "edges 0 1 1 2\n"
                                 "vertices 1 root.right.hand 0 1 1\n"
                                 "vertices 2 root.right 4 2 0.5 root.right.hand 4 3 0.5\n"
                                 "vertices 1 root.right.hand 4 4 1\n"
                                 "end\n"
                                 "attachment root.track.line path closed true\n"
                                 "lengths 10 20\n"
                                 "vertices 0 0 1 1 2 2 3 3 4 4 5 5\n"
                                 "end\n"
                                 "attachment root.mask.cut clipping end root.track\n"
                                 "vertices 0 0 4 0 4 4\n"
                                 "end\n"
                                 "attachment root.mask.spot point x 1 y 2 rotation 5\n"
                                 "end\n"
                                 "skin red bones root.aim ik reach\n"
                                 "attachment root.right.hand.glove.net linkedmesh parent net timelines false\n"
                                 "end\n"
                                 "animation move\n"
                                 "time 0 curve bezier 0.25 0 0.75 1\n"
                                 "root.left.translate(px 0 0)\n"
                                 "root.right.rotate(deg 0) curve bezier 0.1 0 0.4 20\n"
                                 "root.left.hand.glove.attachment(glove)\n"
                                 "root.left.hand.glove.rgba(ff0000ff)\n"
                                 "root.left.hand.glove.draworder(1)\n"
                                 "root.right.hand.glove.deform(net offset 1)\n"
                                 "vertices 2 3\n"
                                 "reach.mix(1 0 false false false)\n"
                                 "slide.position(0.5)\n"
                                 "sway.wind(2)\n"
                                 "event step float 0.5\n"
                                 "time 0.5\n"
                                 "root.left.translate(px 10 20)\n"
                                 "root.right.rotate(deg 40)\n"
                                 "root.left.hand.glove.attachment\n"
                                 "root.left.hand.glove.rgba(00ff00ff)\n"
                                 "root.right.hand.glove.deform(net)\n"
                                 "reach.mix(0.5 2 true false false)\n"
                                 "sway.reset\n"
                                 "end\n";

// The parts of the JSON of that skeleton
static const char *const s_parts[] = {
    "\"spine\":\"4.2\",\"x\":-10,\"y\":-5,\"width\":20,\"height\":30",
    "{\"name\":\"left\",\"parent\":\"root\",\"x\":2,\"y\":-3,\"rotation\":-10,\"shearY\":-4,\"length\":8}",
    "{\"name\":\"left-hand\",\"parent\":\"left\"",
    "{\"name\":\"right-hand\",\"parent\":\"right\"",
    "\"inherit\":\"noScale\"",
    "\"dark\":\"102030\",\"blend\":\"additive\"",
    "\"path\":\"hero/glove\"",
    "\"edges\":[0,2,2,4]",
    "\"vertices\":[1,4,0,-1,1,2,3,4,-2,0.5,4,4,-3,0.5,1,4,4,-4,1]",
    "\"string\":\"a b\"",
    "\"translate\":[{\"curve\":[0.125,0,0.375,10,0.125,0,0.375,-20]},{\"time\":0.5,\"x\":10,\"y\":-20}]",
    "\"rotate\":[{\"curve\":[0.1,0,0.4,-20]},{\"time\":0.5,\"value\":-40}]",
    "\"drawOrder\":[{\"offsets\":[{\"slot\":",
    "\"events\":[{\"name\":\"step\",\"float\":0.5}]"};

// the path of the file of the name `name`, the mark `mark` and the end `end` in the folder of the check into `path`
static void path_marked(const char *name, const char *mark, const char *end, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, mark);
    mmgr_line_put(&line, end);
    (void)mmgr_line_finish(&line);
}

// The `size` bytes at `text` read as a skeleton into `skeleton`, through a cell that goes back into `cell`. The answer
// is the answer of the read, with the line of a refusal into `line`
static unsigned int skeleton_read_back(const char *text, unsigned int size, Reddo2dSkeleton *skeleton, void **cell,
                                       unsigned int *line)
{
    Reddo2dSkeletonCounts counts;
    *line = 0u;
    *cell = NULL;
    const unsigned int counted =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = size, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    // the counts are inside their bounds, as the count checks, and their bytes fit a size
    *cell = g_platform_guard->temporary_buf_alloc(
        (size_t)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), g_view_owner);
    if (*cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = *cell, .skeleton = skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = size, .skeleton = skeleton,
                      .owner = g_view_owner, .line_out = line);
}

// The skeleton of the `size` bytes at `text` exported onto `json`. The answer is the first refusal of the read and the
// export, with its line into `line`
static unsigned int exported(const char *text, unsigned int size, PlatformText *json, unsigned int *line)
{
    Reddo2dSkeleton skeleton;
    void *cell = NULL;
    unsigned int answer = skeleton_read_back(text, size, &skeleton, &cell, line);
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_spine_write.written, Reddo2dSpineWriteCfg, .skeleton_read = &skeleton,
                              .rules_read = &s_rules, .text_out = json, .owner = g_view_owner, .line_out = line)
                 : answer;
    if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
    }
    return answer;
}

// The step of the two trips that refused, 0 for none, with its answer and its line
typedef struct
{
    unsigned int step;
    unsigned int answer;
    unsigned int line;
} CheckTrip;

// The text `from` exported onto `json`, and that JSON imported onto `text` as the skeleton `name`. `step` is the step
// of the export, and the import is the step after it. Each file goes into the folder of the check with the mark `mark`
static CheckTrip tripped(PlatformText *from, PlatformText *json, PlatformText *text, const char *name,
                         unsigned int step, const char *mark)
{
    CheckTrip trip = {0u, REDDO2D_READ, 0u};
    // a text of the check is far below 4 GiB
    trip.answer = exported(platform_text_bytes(from), (unsigned int)platform_text_size(from), json, &trip.line);
    trip.step = (trip.answer != REDDO2D_READ) ? step : 0u;
    char path[PATH_MAX_LEN];
    path_marked(name, mark, ".json", path);
    if (trip.answer == REDDO2D_READ)
    {
        (void)platform_file_written(path, platform_text_bytes(json), platform_text_size(json));
        trip.answer = EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = platform_text_bytes(json),
                                 .length = (unsigned int)platform_text_size(json), .name = name, .text_out = text,
                                 .owner = g_view_owner, .line_out = &trip.line);
        trip.step = (trip.answer != REDDO2D_READ) ? (step + 1u) : 0u;
    }
    if (trip.answer == REDDO2D_READ)
    {
        path_marked(name, mark, ".skeleton", path);
        (void)platform_file_written(path, platform_text_bytes(text), platform_text_size(text));
    }
    return trip;
}

// whether two texts hold the same bytes
static int texts_same(PlatformText *one, PlatformText *other)
{
    const unsigned long long size = platform_text_size(one);
    return (size == platform_text_size(other)) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = platform_text_bytes(one), .other = platform_text_bytes(other),
                       .bytes = (size_t)size) == 0);
}

// the lines of the text `text`, each line end found by a jump to it
static unsigned int lines_counted(PlatformText *text)
{
    const char *const bytes = platform_text_bytes(text);
    const size_t size = (size_t)platform_text_size(text);
    unsigned int lines = 0u;
    size_t at = 0u;
    while (at < size)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = bytes + at, .cap = size - at, .byte = '\n');
        lines += 1u;
        // the line end lies inside the text
        at = (end != NULL) ? ((size_t)(end - bytes) + 1u) : size;
    }
    return lines;
}

// The two trips of the text `from` as the skeleton `name`, with their checks. The first JSON stays on `json`.
// `sampled` is 1 for a sample, whose text keeps each of its lines
static void trips_checked(PlatformText *from, const char *name, PlatformText *json, int sampled)
{
    PlatformText texts[2];
    PlatformText again;
    platform_text_begun(&texts[0], CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&texts[1], CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&again, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    CheckTrip trip = tripped(from, json, &texts[0], name, 1u, "");
    trip = (trip.step == 0u) ? tripped(&texts[0], &again, &texts[1], name, 3u, "-again") : trip;
    const int whole = trip.step == 0u;
    char message[256];
    VerbaLinea shown = mmgr_line_over(message, sizeof(message));
    mmgr_line_put(&shown, name);
    mmgr_line_put(&shown, " goes out and comes back twice: step ");
    mmgr_line_decimal(&shown, trip.step, 1u);
    mmgr_line_put(&shown, " gives ");
    mmgr_line_decimal(&shown, trip.answer, 1u);
    mmgr_line_put(&shown, " at line ");
    mmgr_line_decimal(&shown, trip.line, 1u);
    mmgr_line_put(&shown, ", and the lines are ");
    mmgr_line_decimal(&shown, lines_counted(from), 1u);
    mmgr_line_put(&shown, ", ");
    mmgr_line_decimal(&shown, whole ? lines_counted(&texts[0]) : 0u, 1u);
    mmgr_line_put(&shown, " and ");
    mmgr_line_decimal(&shown, whole ? lines_counted(&texts[1]) : 0u, 1u);
    (void)mmgr_line_finish(&shown);
    cli_check(whole, message);
    cli_check(whole && texts_same(json, &again), "the two files of JSON are the same bytes");
    cli_check(whole && texts_same(&texts[0], &texts[1]), "the two texts of the import are the same bytes");
    // the export leaves out an empty `audio`, which is one line
    const int silent = EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = platform_text_bytes(from),
                                  .cap = (size_t)platform_text_size(from), .other = "\naudio \"\"\n", .other_len = 10u);
    const unsigned int kept = lines_counted(from) - (silent ? 1u : 0u);
    cli_check(!sampled || (whole && (lines_counted(&texts[0]) == kept)), "no line of the import is lost");
    platform_text_ended(&again);
    platform_text_ended(&texts[1]);
    platform_text_ended(&texts[0]);
}

static void rules_begun(void)
{
    unsigned long long size = 0ULL;
    unsigned int line = 0u;
    const int read = platform_file_read(CHECK_SPINE, s_rules_text, sizeof(s_rules_text), &size);
    // the read takes CHECK_RULES_BYTES bytes at most, which an unsigned int holds
    const unsigned int length = (unsigned int)size;
    unsigned int answer = read ? EMBED_CALL(reddo2d_rules.counted, Reddo2dRulesCfg, .text = s_rules_text,
                                            .length = length, .rules = &s_rules)
                               : REDDO2D_UNREAD;
    const int fits = (answer == REDDO2D_READ) &&
                     (EMBED_CALL(reddo2d_rules.bytes, Reddo2dRulesCfg, .rules_read = &s_rules) <= sizeof(s_rules_cell));
    if (fits)
    {
        EMBED_CALL(reddo2d_rules.laid, Reddo2dRulesCfg, .rules = &s_rules, .cell = s_rules_cell);
        answer = EMBED_CALL(reddo2d_rules.read, Reddo2dRulesCfg, .text = s_rules_text, .length = length,
                            .rules = &s_rules, .line_out = &line);
    }
    cli_check(fits && (answer == REDDO2D_READ), "the ruleset of Spine 4.2 reads");
}

static void whole_checked(void)
{
    PlatformText from;
    PlatformText json;
    platform_text_begun(&from, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&json, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    mmgr_line_put(&from.line, s_skeleton);
    trips_checked(&from, "whole", &json, 0);
    const char *const bytes = platform_text_bytes(&json);
    const size_t size = (size_t)platform_text_size(&json);
    for (unsigned int at = 0u; at < (sizeof(s_parts) / sizeof(s_parts[0])); at += 1u)
    {
        const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_parts[at], .cap = 512u);
        cli_check((size != 0u) && EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = bytes, .cap = size,
                                             .other = s_parts[at], .other_len = length),
                  s_parts[at]);
    }
    platform_text_ended(&json);
    platform_text_ended(&from);
}

static void samples_checked(void)
{
    for (unsigned int at = 0u; at < (sizeof(s_samples) / sizeof(s_samples[0])); at += 1u)
    {
        const CheckSample *const sample = &s_samples[at];
        char path[PATH_MAX_LEN];
        VerbaLinea line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&line, "../spine_samples/");
        mmgr_line_put(&line, sample->folder);
        mmgr_line_put(&line, "/");
        mmgr_line_put(&line, sample->json);
        (void)mmgr_line_finish(&line);
        unsigned long long size = 0ULL;
        if (!platform_file_read(path, s_file, sizeof(s_file) - 1u, &size))
        {
            continue;
        }
        s_file[size] = '\0';
        PlatformText from;
        PlatformText json;
        platform_text_begun(&from, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        platform_text_begun(&json, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        unsigned int refused = 0u;
        // a file of the check is below CHECK_FILE bytes
        const unsigned int answer = EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = s_file,
                                               .length = (unsigned int)size, .name = sample->name, .text_out = &from,
                                               .owner = g_view_owner, .line_out = &refused);
        cli_check(answer == REDDO2D_READ, sample->name);
        if (answer == REDDO2D_READ)
        {
            path_marked(sample->name, "-first", ".skeleton", path);
            (void)platform_file_written(path, platform_text_bytes(&from), platform_text_size(&from));
            trips_checked(&from, sample->name, &json, 1);
        }
        platform_text_ended(&json);
        platform_text_ended(&from);
    }
}

// A text with a refusal: the text, the answer, the line, and what it is
typedef struct
{
    const char *text;
    unsigned int answer;
    unsigned int line;
    const char *what;
} CheckRefusal;

static void refusals_checked(void)
{
    static const CheckRefusal s_refusals[] = {
        {"skeleton a\nbone root\nslot root.a\nskin default\nattachment root.a.b region\ndot 0 0 color ff0000ff stroke "
         "2\nend\nend\n",
         REDDO2D_UNKNOWN, 5u, "a region that draws shapes is a refusal at its line"},
        {"skeleton a\nbone root\nslot root.a\nskin default\nattachment root.a.b path\nvertices 0 0 1 1 2 2 3 3 4 4 5 "
         "5\nend\nend\n",
         REDDO2D_WORD_COUNT, 5u, "a path with no lengths is a refusal at its line"}};
    for (unsigned int at = 0u; at < (sizeof(s_refusals) / sizeof(s_refusals[0])); at += 1u)
    {
        const CheckRefusal *const refusal = &s_refusals[at];
        PlatformText json;
        platform_text_begun(&json, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        unsigned int line = 0u;
        // a text of the check is a few hundred bytes at most
        const unsigned int length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = refusal->text, .cap = 4096u);
        const unsigned int answer = exported(refusal->text, length, &json, &line);
        cli_check((answer == refusal->answer) && (line == refusal->line) && (platform_text_size(&json) == 0ULL),
                  refusal->what);
        platform_text_ended(&json);
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("spine_write", s_root);
    rules_begun();
    whole_checked();
    samples_checked();
    refusals_checked();
    return cli_on_check();
}
