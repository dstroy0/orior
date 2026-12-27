// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_test.c: the check of the export to Spine by the rulesets of Spine 4.2 and 4.3. A skeleton goes out as a
// JSON, and the import gives its text back. That text goes out again, and the two files of JSON are the same bytes. So
// are the two texts of the import.
//
// The skeleton of the check has each kind of record. Its JSON holds the signs, the names and the curves of Spine. Each
// sample of Spine under build/spine_samples makes the same two trips. The second text has as many lines as the first
// import, but for an empty `audio`. A sample that is not there has no check. The files of each go into
// build/reddo2d_test/spine_write.
//
// A thing that Spine 4.2 does not hold is a refusal at its line, with no text
#include "spine_write_check.h"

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
    "\"\":{\"gravity\":[{\"value\":-3}],\"reset\":[{\"time\":",
    "{\"slot\":\"mask\",\"offset\":0}",
    "\"events\":[{\"name\":\"step\",\"float\":0.5}]"};

// The parts of the JSON of the skeleton of version 4.3
static const char *const s_late_parts[] = {
    "\"spine\":\"4.3\"",
    "\"constraints\":[{\"type\":\"transform\",\"name\":\"cross\",\"bones\":[\"b\"],\"source\":\"c\"",
    "\"rotate\":{\"offset\":-10,\"to\":{\"y\":{\"offset\":-5,\"max\":20,\"scale\":0.5}}}",
    "\"x\":{\"to\":{\"scaleX\":{\"offset\":1,\"max\":3,\"scale\":0.01},\"rotate\":{\"max\":-90,\"scale\":-2}}}",
    "\"localSource\":true,\"mixScaleX\":0,\"properties\":{\"rotate\":{\"to\":{\"rotate\":{}}},\"x\":{\"to\":{\"x\":{}}}"
    ","
    "\"y\":{\"to\":{\"y\":{}}},\"shearY\":{\"to\":{\"shearY\":{}}}}",
    "\"localSource\":true,\"localTarget\":true,\"mixX\":0.5,\"mixY\":0.25",
    "\"scaleY\":\"volume\"",
    "\"scaleY\":\"uniform\"",
    "{\"type\":\"slider\",\"name\":\"turn\",\"bone\":\"c\",\"property\":\"rotate\",\"from\":-5,\"to\":0.25,\"scale\":0."
    "01,"
    "\"max\":2,\"local\":true,\"animation\":\"move\"}",
    "{\"type\":\"slider\",\"name\":\"glide\",\"additive\":true,\"loop\":true,\"mix\":0.5,\"time\":0.25,\"animation\":"
    "\"move\"}",
    "\"slider\":[\"rise\"]",
    "\"source\":\"sheet\",\"slot\":\"body\"",
    "\"convex\":true,\"inverse\":true",
    "\"sequence\":{\"count\":3,\"start\":2,\"digits\":2,\"setup\":1}",
    "\"slider\":{\"turn\":{\"mix\":[{\"value\":0.5}]},\"glide\":{\"time\":[{\"value\":0.5,\"curve\":[0.1,0.5,0.4,1]},{"
    "\"time\":0.5}]}}",
    "\"drawOrderFolder\":[{\"slots\":[\"hair/x\",\"hair/"
    "y\",\"mask\"],\"keys\":[{\"offsets\":[{\"slot\":\"mask\",\"offset\":-2}]}]},"
    "{\"slots\":[\"hair/x\",\"hair/y\"],\"keys\":[{\"offsets\":[{\"slot\":\"hair/"
    "y\",\"offset\":-1}]},{\"time\":0.5}]}]"};

// the format of the exports of the check, and whether they leave out the nonessential values
static unsigned int s_data_format;
static int s_essential;

// The skeleton of the `size` bytes at `text` exported onto `json`. The answer is the first refusal of the read and the
// export, with its line into `line`
static unsigned int exported(const char *text, unsigned int size, PlatformText *json, unsigned int *line)
{
    Reddo2dSkeleton skeleton;
    void *cell = EMBED_NULL;
    unsigned int answer = skeleton_read_back(text, size, &skeleton, &cell, line);
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_spine_write.written, Reddo2dSpineWriteCfg, .skeleton_read = &skeleton,
                              .rules_read = &s_rules, .text_out = json, .owner = g_view_owner, .line_out = line,
                              .data_format = s_data_format, .essential = s_essential)
                 : answer;
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
    }
    return answer;
}

// A skeleton whose names and values need their quotes in some formats and not in others
static const char s_quoted[] =
    "skeleton q\nfps 24\nimages ./images/\nbone root color ff0000ff\nbone root.a-b\n"
    "slot root.c attachment d\nskin default\nattachment root.c.d mesh hull 3 width 4 height 5\n"
    "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nedges 0 1\nvertices 0 0 1 0 1 1\nend\nend\n"
    "event true string \"x, y\"\n";

// A format of the JSON with the setting of the nonessential values: what it holds, and what it does not hold
typedef struct
{
    unsigned int data_format;
    int essential;
    const char *held[5];
    const char *left_out[4];
    const char *what;
} CheckFormat;

static void formats_checked(void)
{
    static const CheckFormat s_formats[] = {
        {REDDO2D_DATA_JSON,
         0,
         {"{\"skeleton\":{\"spine\":\"4.2\"", "\"images\":\"./images/\"", "\"color\":\"ff0000ff\"", "\"edges\":[",
          "\"width\":4"},
         {EMBED_NULL},
         "the standard JSON has each name and each text in quotes"},
        {REDDO2D_DATA_JSON,
         1,
         {"{\"skeleton\":{\"spine\":\"4.2\"", "\"hull\":3"},
         {"\"images\"", "\"fps\"", "\"color\"", "\"edges\""},
         "the nonessential values stay out"},
        {REDDO2D_DATA_JAVASCRIPT,
         0,
         {"{skeleton:{spine:\"4.2\"", "images:\"./images/\"", "{name:\"a-b\",parent:\"root\"", "true:{string:\"x, y\"}",
          "color:\"ff0000ff\""},
         {"\"name\""},
         "JavaScript has quotes round the texts alone"},
        {REDDO2D_DATA_MINIMAL,
         0,
         {"{skeleton:{spine:4.2", "images:./images/", "{name:a-b,parent:root", "true:{string:\"x, y\"}",
          "color:ff0000ff"},
         {"\"name\"", "\"root\""},
         "Minimal has quotes round the texts that need them"}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_formats) / EMBED_SIZEOF(s_formats[0])); at += 1u)
    {
        const CheckFormat *const format = &s_formats[at];
        PlatformText json;
        platform_text_begun(&json, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        s_data_format = format->data_format;
        s_essential = format->essential;
        unsigned int line = 0u;
        const unsigned int answer = exported(s_quoted, EMBED_SIZEOF(s_quoted) - 1u, &json, &line);
        s_data_format = REDDO2D_DATA_JSON;
        s_essential = 0;
        const char *const bytes = platform_text_bytes(&json);
        const embed_word size = (embed_word)platform_text_size(&json);
        int whole = (answer == REDDO2D_READ) && (size != 0u);
        for (unsigned int part = 0u; whole && (part < 9u); part += 1u)
        {
            const char *const text = (part < 5u) ? format->held[part] : format->left_out[part - 5u];
            const embed_word length =
                (text != EMBED_NULL) ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 512u) : 0u;
            const int has = (text != EMBED_NULL) && EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = bytes, .cap = size,
                                                               .other = text, .other_len = length);
            whole = (text == EMBED_NULL) || (has == (part < 5u));
        }
        cli_check(whole, format->what);
        platform_text_ended(&json);
    }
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

// The skeleton of the check exported in the format `data_format` and imported again onto `text`. 1 where both read
static int form_tripped(unsigned int data_format, PlatformText *text)
{
    PlatformText json;
    platform_text_begun(&json, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    unsigned int line = 0u;
    s_data_format = data_format;
    unsigned int answer = exported(s_skeleton, EMBED_SIZEOF(s_skeleton) - 1u, &json, &line);
    s_data_format = REDDO2D_DATA_JSON;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = platform_text_bytes(&json),
                              .length = (unsigned int)platform_text_size(&json), .name = "form", .text_out = text,
                              .owner = g_view_owner, .line_out = &line)
                 : answer;
    platform_text_ended(&json);
    return answer == REDDO2D_READ;
}

// the import reads the JavaScript form and the Minimal form as it reads the JSON
static void forms_checked(void)
{
    PlatformText texts[3];
    int same = 1;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        platform_text_begun(&texts[at], CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        const int read = form_tripped(at, &texts[at]);
        const unsigned long long size = platform_text_size(&texts[at]);
        same = same && read && (size != 0ULL) && (size == platform_text_size(&texts[0])) &&
               (EMBED_CALL(memor.cmp, MemoriaCfg, .src = platform_text_bytes(&texts[at]),
                           .other = platform_text_bytes(&texts[0]), .bytes = (embed_word)size) == 0);
    }
    cli_check(same, "the import reads JavaScript and Minimal as it reads JSON");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        platform_text_ended(&texts[at]);
    }
}

// the lines of the text `text`, each line end found by a jump to it
static unsigned int lines_counted(PlatformText *text)
{
    const char *const bytes = platform_text_bytes(text);
    const embed_word size = (embed_word)platform_text_size(text);
    unsigned int lines = 0u;
    embed_word at = 0u;
    while (at < size)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = bytes + at, .cap = size - at, .byte = '\n');
        lines += 1u;
        // the line end lies inside the text
        at = (end != EMBED_NULL) ? ((embed_word)(end - bytes) + 1u) : size;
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
    VerbaLinea shown = mmgr_line_over(message, EMBED_SIZEOF(message));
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
    const int silent =
        EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = platform_text_bytes(from),
                   .cap = (embed_word)platform_text_size(from), .other = "\naudio \"\"\n", .other_len = 10u);
    const unsigned int kept = lines_counted(from) - (silent ? 1u : 0u);
    cli_check(!sampled || (whole && (lines_counted(&texts[0]) == kept)), "no line of the import is lost");
    platform_text_ended(&again);
    platform_text_ended(&texts[1]);
    platform_text_ended(&texts[0]);
}

// The skeleton `skeleton` of the name `name` exported, with the `count` parts `parts` that its JSON has
static void whole_checked(const char *skeleton, const char *name, const char *const *parts, unsigned int count)
{
    PlatformText from;
    PlatformText json;
    platform_text_begun(&from, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&json, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    mmgr_line_put(&from.line, skeleton);
    trips_checked(&from, name, &json, 0);
    const char *const bytes = platform_text_bytes(&json);
    const embed_word size = (embed_word)platform_text_size(&json);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = parts[at], .cap = 512u);
        cli_check((size != 0u) && EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = bytes, .cap = size, .other = parts[at],
                                             .other_len = length),
                  parts[at]);
    }
    platform_text_ended(&json);
    platform_text_ended(&from);
}

// the trips of each of the `count` samples `samples` that is there
static void samples_checked(const CheckSample *samples, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CheckSample *const sample = &samples[at];
        char path[PATH_MAX_LEN];
        VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&line, "../spine_samples/");
        mmgr_line_put(&line, sample->folder);
        mmgr_line_put(&line, "/");
        mmgr_line_put(&line, sample->json);
        (void)mmgr_line_finish(&line);
        unsigned long long size = 0ULL;
        if (!platform_file_read(path, s_file, EMBED_SIZEOF(s_file) - 1u, &size))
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
        const unsigned int answer =
            EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = s_file, .length = (unsigned int)size,
                       .name = sample->name, .text_out = &from, .owner = g_view_owner, .line_out = &refused);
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
         REDDO2D_UNKNOWN, 5u, "a region that draws shapes is a refusal at its line"}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_refusals) / EMBED_SIZEOF(s_refusals[0])); at += 1u)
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

// A path that the check exports: its text and the list of its lengths in the JSON
typedef struct
{
    const char *text;
    const char *lengths;
    const char *what;
} CheckPath;

// A path of constant speed with no `lengths` in its text takes them from the setup pose. The bones have a scale of 2, a
// place across, and a second bone for the weights
static void paths_checked(void)
{
    static const CheckPath s_paths[] = {
        {"skeleton a\nbone root scaleX 2 scaleY 2\nslot root.a\nskin default\nattachment root.a.b path\n"
         "vertices -1 0 0 0 1 0 2 0 3 0 4 0 5 0 6 0 7 0\nend\nend\n",
         "\"lengths\":[6,12,12]", "an open path takes the length to the end of each curve, and then the whole length"},
        {"skeleton a\nbone root\nslot root.a\nskin default\nattachment root.a.b path closed true\n"
         "vertices 1 0 0 0 1 0 2 0 3 0 2 0\nend\nend\n",
         "\"lengths\":[3,6]", "a closed path takes the length of the curve back to its start too"},
        {"skeleton a\nbone root\nbone root.far x 30\nslot root.a\nskin default\nattachment root.a.b path\n"
         "vertices 1 root -1 0 1 1 root 0 0 1 1 root 10 0 1\nvertices 1 root.far -10 0 1 1 root.far 0 0 1 1 root.far 9 "
         "0 "
         "1\nend\nend\n",
         "\"lengths\":[30,30]", "a path with weights takes its lengths from the places of its bones"}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_paths) / EMBED_SIZEOF(s_paths[0])); at += 1u)
    {
        const CheckPath *const path = &s_paths[at];
        PlatformText json;
        platform_text_begun(&json, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
        unsigned int line = 0u;
        // a text of the check is a few hundred bytes at most
        const unsigned int length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path->text, .cap = 4096u);
        const unsigned int answer = exported(path->text, length, &json, &line);
        cli_check((answer == REDDO2D_READ) && EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = platform_text_bytes(&json),
                                                         .cap = platform_text_size(&json), .other = path->lengths,
                                                         .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg,
                                                                                 .src = path->lengths, .cap = 64u)),
                  path->what);
        platform_text_ended(&json);
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("spine_write", s_root);
    rules_begun(CHECK_SPINE);
    whole_checked(s_skeleton, "whole", s_parts, EMBED_SIZEOF(s_parts) / EMBED_SIZEOF(s_parts[0]));
    formats_checked();
    forms_checked();
    samples_checked(s_samples, EMBED_SIZEOF(s_samples) / EMBED_SIZEOF(s_samples[0]));
    refusals_checked();
    paths_checked();
    rules_begun(CHECK_SPINE_LATE);
    whole_checked(s_skeleton, "whole43", EMBED_NULL, 0u);
    whole_checked(s_late, "late", s_late_parts, EMBED_SIZEOF(s_late_parts) / EMBED_SIZEOF(s_late_parts[0]));
    samples_checked(s_late_samples, EMBED_SIZEOF(s_late_samples) / EMBED_SIZEOF(s_late_samples[0]));
    return cli_on_check();
}
