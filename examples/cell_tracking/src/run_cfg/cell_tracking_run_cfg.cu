// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/error_frame/error_note.h"
#include "run_cfg.h"

#include "../../../../includes/formats/cfg_json/cfg_json.h"
#include "../../../../src/cu/engine/engine.h"
#include "output.h"
#include "track.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

static const char CFG_SCHEME[] = "cell_tracking.cfg";

static const unsigned long long CFG_VERSION = 1ULL;

static const char *const CLIMB_NAMES[4] = {"off", "machine", "host", "check"};

static const char *const OUTPUT_NAMES[RUN_OUTPUTS] = {"edges", "coherence", "export", "object",
                                                      "vis",   "pool",      "nodes",  "submission"};

typedef struct
{
    const char *name;
    int TreeRules::*rule;
} CfgSwitch;

#define CFG_SWITCH_COUNT 26u

static const CfgSwitch CFG_SWITCHES[CFG_SWITCH_COUNT] = {
    {"pick", &TreeRules::pick},
    {"share", &TreeRules::share},
    {"agree", &TreeRules::agree},
    {"unbound", &TreeRules::unbound},
    {"cast", &TreeRules::cast},
    {"parallax", &TreeRules::parallax},
    {"arc", &TreeRules::arc},
    {"settle", &TreeRules::settle},
    {"focus", &TreeRules::focus},
    {"web", &TreeRules::web},
    {"damp", &TreeRules::damp},
    {"dish", &TreeRules::dish},
    {"vote", &TreeRules::vote},
    {"mutual", &TreeRules::mutual},
    {"tower", &TreeRules::tower},
    {"mass", &TreeRules::mass},
    {"forest", &TreeRules::forest},
    {"cohere", &TreeRules::cohere},
    {"accrue", &TreeRules::accrue},
    {"merge_split", &TreeRules::merge_split},
    {"merge_target", &TreeRules::merge_target},
    {"forward_only", &TreeRules::forward_only},
    {"retain_view", &TreeRules::retain_view},
    {"resolve", &TreeRules::resolve},
    {"sticky", &TreeRules::sticky},
    {"motion_check", &TreeRules::motion_check},
};

static void cfg_append(CfgText *text, const char *piece, size_t size)
{
    const size_t wanted = text->length + size + 1u;
    const size_t capacity = text->capacity + ((size_t)(wanted > text->capacity) * ((2u * wanted) - text->capacity));
    char *const grown =
        (char *)platform_cell_grown(text->bytes, text->capacity, capacity, platform_place_g_program_owner, 0);
    text->ok = text->ok && grown;
    text->bytes = grown ? grown : text->bytes;
    text->capacity = grown ? capacity : text->capacity;
    if (text->ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &text->bytes[text->length], .src = piece, .bytes = size);
        text->length += size;
        text->bytes[text->length] = '\0';
    }
}

static void cfg_append_text(CfgText *text, const char *piece)
{
    cfg_append(text, piece, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = piece, .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

static void cfg_append_quoted(CfgText *text, const char *piece)
{
    if (!piece)
    {
        cfg_append_text(text, "null");
        return;
    }
    cfg_append_text(text, "\"");
    // each run of plain bytes as it is, then a quote or a back slash after a back slash of its own
    for (const char *at = piece; *at != '\0';)
    {
        const size_t plain = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .other = "\"\\");
        cfg_append(text, at, plain);
        at += plain;
        if (*at != '\0')
        {
            cfg_append(text, "\\", 1u);
            cfg_append(text, at, 1u);
            at += 1u;
        }
    }
    cfg_append_text(text, "\"");
}

char *cfg_copy(const char *piece)
{
    const size_t size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = piece, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u;
    char *const copy = (char *)platform_cell_taken(size, platform_place_g_program_owner, 0);
    if (copy != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy, .src = piece, .bytes = size);
    }
    return copy;
}

// names an output at parse: its path is stored, and the rules take the export, object and vis directories. Nothing is
// made or opened. A run errored at parse changes no file. 0 when the path could not be stored
bool name_output(TreeRules *rules, RunInputs *inputs, unsigned int output, const char *path)
{
    platform_cell_released(inputs->outputs[output], platform_place_g_program_owner);
    inputs->outputs[output] = path ? cfg_copy(path) : NULL;
    const char *const output_name = inputs->outputs[output];
    rules->export_directory = (output == 2u) ? output_name : rules->export_directory;
    rules->object_directory = (output == 3u) ? output_name : rules->object_directory;
    rules->object = (output == 3u) ? !!output_name : rules->object;
    rules->vis_directory = (output == 4u) ? output_name : rules->vis_directory;
    return !path || output_name;
}

// the file a named output writes: its own path, or index.html in the vis directory. The export and the object are
// directories and write no file here. They give NULL, as does an index path longer than a path may be (reported)
static const char *output_file(const char *output_name, unsigned int output, char *index_path, size_t capacity)
{
    if ((output == 2u) || (output == 3u))
    {
        return NULL;
    }
    if (output != 4u)
    {
        return output_name;
    }
    VerbaLinea formed_line_1 = mmgr_line_over(index_path, capacity);
    mmgr_line_put(&formed_line_1, output_name);
    mmgr_line_put(&formed_line_1, "/index.html");
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    if ((written <= 0) || ((size_t)written >= capacity))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  ");
            mmgr_line_put(&engine_note.line, output_name);
            mmgr_line_put(&engine_note.line, "/index.html is longer than a path may be");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return NULL;
    }
    return index_path;
}

// probes a named output after the whole command line parsed and before anything is written: its directories are
// made, as open_output makes them, and its file is opened to append, which never truncates, and closed. A file that
// would not open to read before the probe, and is empty after it, is taken as made by the probe and removed (a removal
// that fails leaves it, empty). 0 when the directories or the file would not open. A file that opened to read, or
// contained anything, is unchanged
bool probe_output(const RunInputs *inputs, unsigned int output)
{
    const char *const output_name = inputs->outputs[output];
    if (!output_name)
    {
        return true;
    }
    if (!engine_directories_make(output_name, (output >= 2u) && (output <= 4u)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not make the directories of ");
            mmgr_line_put(&engine_note.line, output_name);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return false;
    }
    if ((output == 2u) || (output == 3u))
    {
        return true;
    }
    char index_path[ENGINE_PATH_CAPACITY];
    const char *const file = output_file(output_name, output, index_path, sizeof(index_path));
    if (!file)
    {
        return false;
    }
    PlatformFile *const measurement = platform_file_open(file, "rb");
    const bool existed = (measurement != NULL);
    if (measurement)
    {
        platform_file_close(measurement);
    }
    PlatformFile *const probe = platform_file_open(file, "ab");
    const bool empty =
        probe && (platform_file_seek(probe, 0L, PLATFORM_FILE_FROM_END) == 0) && (platform_file_tell(probe) == 0L);
    const bool closed = probe && (platform_file_close(probe) == 0);
    if (!existed && empty)
    {
        platform_file_removed(file);
    }
    if (!closed)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  the probe could not open ");
            mmgr_line_put(&engine_note.line, file);
            mmgr_line_put(&engine_note.line, " to write");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return false;
    }
    return true;
}

// opens a named output once every output has passed probe_output: its directories are made, and its file is opened
// and its header written. What an error can still leave is two things: when an open fails although its own probe
// passed, the outputs opened before it contain their headers; and directories made for the outputs before a failure
// stay
bool open_output(TreeRules *rules, const RunInputs *inputs, unsigned int output)
{
    const char *const output_name = inputs->outputs[output];
    PlatformFile **const files[RUN_OUTPUTS] = {&rules->edges,     &rules->coherence, NULL,          NULL,
                                               &rules->vis_index, &rules->pool,      &rules->nodes, &rules->submission};
    if (output_name && !engine_directories_make(output_name, (output >= 2u) && (output <= 4u)))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not make the directories of ");
            mmgr_line_put(&engine_note.line, output_name);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return false;
    }
    if (!output_name || !files[output])
    {
        return true;
    }
    char index_path[ENGINE_PATH_CAPACITY];
    const char *const name = output_file(output_name, output, index_path, sizeof(index_path));
    if (!name)
    {
        return false;
    }
    // the nodes and the submission open binary. Their lines end in LF and their bytes are the same on every platform
    PlatformFile *const file = platform_file_open(name, (output >= 6u) ? "wb" : "w");
    *files[output] = file;
    if (!file)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not open ");
            mmgr_line_put(&engine_note.line, name);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return false;
    }
    if (output == 0u)
    {
        mmgr_line_put(
            platform_file_line(file),
            "sample\ttime\tstatus\ttrue_z\ttrue_y\ttrue_x\tview_z\tview_y\tview_x\tcarried_z\tcarried_y\tcarried_"
            "x\tbody_voxels\tfollows\tretained\tnull_draws\tnull_at_least\tnull_best\tnull_retained\tarm_object\ttruth_"
            "onward\tlinked_onward\ttruth_leaf\tchosen_leaf\tbest_leaf\ttruth_shared\tchosen_shared\tbest_"
            "shared\ttruth_mutual\tone_object\tobject_links\tobject_links_truth\tunified_links\tunified_contains_"
            "truth\tmembers\ttruth_weight\tlinked_weight\ttruth_web\tlinked_web\n");
    }
    if (output == 5u)
    {
        mmgr_line_put(
            platform_file_line(file),
            "sample\ttime\tstatus\tobject\tcandidate\tis_truth\tis_linked\tmeeting\tstep\tmagnitude\tcandidate_"
            "voxels\tcandidate_leaves\tobject_voxels\tobject_leaves\n");
    }
    if (output == 6u)
    {
        mmgr_line_put(
            platform_file_line(file),
            "sample\ttime\tleaf\tz\ty\tx\tvoxels\tobject\tobject_members\tforward\tdeparture\tretained\tobject_"
            "link\tobject_links\tnull_draws\tnull_at_least\tnull_best\ttower_target\ttower_"
            "rounds\tbackward\tbody\tstate\tparent\ttouches\tsplit_from\n");
    }
    if (output == 7u)
    {
        platform_file_text_put(OUTPUT_SUBMISSION_HEADER, file);
    }
    if (output == 1u)
    {
        mmgr_line_put(
            platform_file_line(file),
            "sample\ttime\tstatus\tsize_A\tleaves_A\tsize_B\town_z\town_y\town_x\tview_z\tview_y\tview_x\ttrue_z\ttrue_"
            "y\ttrue_x\tagree_own\tagree_view\tagree_true\tland_B\tland_max\tland_sumsq\tland_objects\n");
    }
    if (output == 4u)
    {
        mmgr_line_put(platform_file_line(file),
                      "<!doctype html><meta charset=utf-8><title>What the engine "
                      "sees</title><style>body{background:#111;color:#ddd;font:14px "
                      "sans-serif;margin:16px}figure{margin:0 0 28px}img{image-rendering:pixelated;max-width:100");
        mmgr_line_ch(platform_file_line(file), '%');
        mmgr_line_put(
            platform_file_line(file),
            "}figcaption{max-width:1100px;margin-top:6px}b{color:#fff}</style><h1>Failing edges, as the engine stores "
            "them</h1><p>Left: frame t at the source node's z. Right: frame t+1 at the target node's z. Both crops are "
            "centerd on the source node. Positive voxels are tinted by object; object boundaries in the object's "
            "color. Green outline: the source cell (left) and the true target (right). Red outline: an object the tree "
            "linked the cell to. Yellow: linked and true. Green plus: answer key nodes. White plus: the cell's peak. "
            "Magenta plus: where the tree carried that peak. White cells: other answer key nodes on the slice.</p>\n");
    }
    return true;
}

static bool cfg_error(const char *path, const char *text, size_t at, const char *reason)
{
    size_t line = 1u;
    size_t column = 1u;
    for (size_t byte = 0u; byte < at; byte += 1u)
    {
        const bool newline = (text[byte] == '\n');
        line += (size_t)newline;
        column = newline ? 1u : (column + 1u);
    }
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_put(&engine_note.line, ":");
        mmgr_line_decimal(&engine_note.line, line, 1u);
        mmgr_line_put(&engine_note.line, ":");
        mmgr_line_decimal(&engine_note.line, column, 1u);
        mmgr_line_put(&engine_note.line, ": ");
        mmgr_line_put(&engine_note.line, reason);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    return false;
}

bool apply_cfg(const char *path, TreeRules *rules, RunInputs *inputs)
{
    PlatformFile *const file = platform_file_open(path, "rb");
    if (!file)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  could not open ");
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return false;
    }
    platform_file_seek(file, 0L, PLATFORM_FILE_FROM_END);
    const long size = platform_file_tell(file);
    platform_file_seek(file, 0L, PLATFORM_FILE_FROM_START);
    const size_t length = (size_t)((size > 0L) ? size : 0L);
    char *const text = (char *)platform_cell_taken(length + 1u, platform_place_g_program_owner, 0);
    const unsigned int capacity = (unsigned int)(length / 2u) + 4u;
    CfgJsonToken *const tokens =
        (CfgJsonToken *)platform_cell_taken((size_t)capacity * sizeof(CfgJsonToken), platform_place_g_program_owner, 0);
    bool ok = text && tokens && (platform_file_read_items(text, 1u, length, file) == length);
    platform_file_close(file);
    CfgJsonParse parse;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parse, .bytes = sizeof(parse), .val = 0);
    ok = ok && cfg_json_parse(text, length, tokens, capacity, &parse);
    if (text && tokens && parse.reason)
    {
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  ");
        mmgr_line_put(&engine_note.line, path);
        mmgr_line_put(&engine_note.line, ":");
        mmgr_line_decimal(&engine_note.line, parse.line, 1u);
        mmgr_line_put(&engine_note.line, ":");
        mmgr_line_decimal(&engine_note.line, parse.column, 1u);
        mmgr_line_put(&engine_note.line, ": ");
        mmgr_line_put(&engine_note.line, parse.reason);
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
    ok = ok && ((tokens[0].type == CFG_JSON_OBJECT) || cfg_error(path, text, 0u, "a .cfg is one object"));
    unsigned int key = 1u;
    unsigned long long number = 0ULL;
    char word[1024];
    for (unsigned int member = 0u; ok && (member < tokens[0].count); member += 1u)
    {
        const unsigned int value = key + 1u;
        const CfgJsonToken *const token = &tokens[value];
        if (cfg_json_names(text, &tokens[key], "scheme"))
        {
            ok = (cfg_json_string(text, token, word, sizeof(word)) &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = CFG_SCHEME, .ci = EMBED_FALSE))) ||
                 cfg_error(path, text, token->start, "scheme is not cell_tracking.cfg");
        }
        else if (cfg_json_names(text, &tokens[key], "version"))
        {
            ok = (cfg_json_unsigned(text, token, &number) && (number == CFG_VERSION)) ||
                 cfg_error(path, text, token->start, "this tracker reads .cfg version 1");
        }
        else if (cfg_json_names(text, &tokens[key], "floor") && (token->type == CFG_JSON_OBJECT))
        {
            unsigned int setting = value + 1u;
            for (unsigned int inner = 0u; ok && (inner < token->count); inner += 1u)
            {
                const CfgJsonToken *const value_token = &tokens[setting + 1u];
                const bool boolean = (value_token->type == CFG_JSON_TRUE) || (value_token->type == CFG_JSON_FALSE);
                ok = (cfg_json_names(text, &tokens[setting], "entropy") ||
                      cfg_error(path, text, tokens[setting].start, "floor takes entropy")) &&
                     (boolean || cfg_error(path, text, value_token->start,
                                           "entropy is true or false; the noise keys lie "
                                           "beside each sample in the set"));
                inputs->floor_entropy = ok ? (value_token->type == CFG_JSON_TRUE) : inputs->floor_entropy;
                setting = tokens[setting + 1u].next;
            }
        }
        else if (cfg_json_names(text, &tokens[key], "track") && (token->type == CFG_JSON_OBJECT))
        {
            unsigned int rule = value + 1u;
            for (unsigned int inner = 0u; ok && (inner < token->count); inner += 1u)
            {
                const CfgJsonToken *const setting = &tokens[rule + 1u];
                bool known = false;
                for (unsigned int at = 0u; at < CFG_SWITCH_COUNT; at += 1u)
                {
                    const bool named = cfg_json_names(text, &tokens[rule], CFG_SWITCHES[at].name);
                    const bool boolean = (setting->type == CFG_JSON_TRUE) || (setting->type == CFG_JSON_FALSE);
                    ok = ok &&
                         (!named || boolean || cfg_error(path, text, setting->start, "a rule takes true or false"));
                    rules->*CFG_SWITCHES[at].rule =
                        (named && boolean) ? (setting->type == CFG_JSON_TRUE) : rules->*CFG_SWITCHES[at].rule;
                    known = known || named;
                }
                if (cfg_json_names(text, &tokens[rule], "climb"))
                {
                    const bool read = cfg_json_string(text, setting, word, sizeof(word));
                    int mode = -1;
                    for (int at = 0; read && (at < 4); at += 1)
                    {
                        mode = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                           .other = CLIMB_NAMES[at], .ci = EMBED_FALSE))
                                   ? at
                                   : mode;
                    }
                    ok = (mode >= 0) || cfg_error(path, text, setting->start, "climb is off, machine, host or check");
                    rules->climb = (mode >= 0) ? mode : rules->climb;
                    known = true;
                }
                if (cfg_json_names(text, &tokens[rule], "null_draws"))
                {
                    ok = (cfg_json_unsigned(text, setting, &number) && (number < 4096ULL)) ||
                         cfg_error(path, text, setting->start, "null_draws is a count below 4096");
                    rules->null_draws = ok ? (unsigned int)number : rules->null_draws;
                    known = true;
                }
                if (cfg_json_names(text, &tokens[rule], "arms"))
                {
                    ok = (cfg_json_unsigned(text, setting, &number) && (number < 64ULL)) ||
                         cfg_error(path, text, setting->start, "arms is a count below 64");
                    rules->arms = ok ? (unsigned int)number : rules->arms;
                    known = true;
                }
                ok = ok && (known || cfg_error(path, text, tokens[rule].start, "track has no such rule"));
                rule = tokens[rule + 1u].next;
            }
        }
        else if (cfg_json_names(text, &tokens[key], "input") && (token->type == CFG_JSON_OBJECT))
        {
            const unsigned int source = cfg_json_member(text, tokens, value, "source");
            const unsigned int set = cfg_json_member(text, tokens, value, "set");
            const unsigned int axes = cfg_json_member(text, tokens, value, "axes");
            const unsigned int channel = cfg_json_member(text, tokens, value, "channel");
            const unsigned int samples = cfg_json_member(text, tokens, value, "samples");
            const unsigned int first = cfg_json_member(text, tokens, value, "first");
            const unsigned int species = cfg_json_member(text, tokens, value, "species");
            const unsigned int voxel = cfg_json_member(text, tokens, value, "voxel_pm");
            const unsigned int membrane = cfg_json_member(text, tokens, value, "membrane_pm");
            const unsigned int named = (unsigned int)!!source + (unsigned int)!!set + (unsigned int)!!axes +
                                       (unsigned int)!!channel + (unsigned int)!!samples + (unsigned int)!!first +
                                       (unsigned int)!!species + (unsigned int)!!voxel + (unsigned int)!!membrane;
            ok = (named == token->count) ||
                 cfg_error(path, text, token->start,
                           "input takes source, set, axes, channel, samples, first, species, voxel_pm "
                           "and membrane_pm");
            if (ok && channel)
            {
                ok = (cfg_json_unsigned(text, &tokens[channel], &number) && (number < (1ULL << 16u))) ||
                     cfg_error(path, text, tokens[channel].start,
                               "channel is the place on the source's c axis the lanes are read from");
                inputs->channel = ok ? (unsigned int)number : inputs->channel;
            }
            const unsigned int paths[3] = {source, set, axes};
            char **const fields[3] = {&inputs->source, &inputs->set, &inputs->axes};
            const char *const errors[3] = {"source is the dataset's directory, a path or null",
                                           "set is the directory the engine's .iapx live in, a path or null",
                                           "axes names the source's axes in order from t z y x c, or null"};
            for (unsigned int at = 0u; ok && (at < 3u); at += 1u)
            {
                if (paths[at] == 0u)
                {
                    continue;
                }
                const bool none = (tokens[paths[at]].type == CFG_JSON_NULL);
                ok = none || cfg_json_string(text, &tokens[paths[at]], word, sizeof(word)) ||
                     cfg_error(path, text, tokens[paths[at]].start, errors[at]);
                platform_cell_released(*fields[at], platform_place_g_program_owner);
                *fields[at] = (ok && !none) ? cfg_copy(word) : NULL;
            }
            if (ok && species)
            {
                ok = cfg_json_string(text, &tokens[species], word, sizeof(word)) ||
                     cfg_error(path, text, tokens[species].start, "species is a name");
                platform_cell_released(inputs->species, platform_place_g_program_owner);
                inputs->species = ok ? cfg_copy(word) : NULL;
            }
            if (ok && voxel)
            {
                ok = ((tokens[voxel].type == CFG_JSON_ARRAY) && (tokens[voxel].count == 3u)) ||
                     cfg_error(path, text, tokens[voxel].start, "voxel_pm is three integers, z y x, in picometers");
                for (unsigned int axis = 0u; ok && (axis < 3u); axis += 1u)
                {
                    ok = cfg_json_unsigned(text, &tokens[voxel + 1u + axis], &inputs->voxel_pm[axis]) ||
                         cfg_error(path, text, tokens[voxel + 1u + axis].start,
                                   "a voxel size is a whole number of picometers");
                }
            }
            if (ok && membrane)
            {
                ok = cfg_json_unsigned(text, &tokens[membrane], &inputs->membrane_pm) ||
                     cfg_error(path, text, tokens[membrane].start, "membrane_pm is a whole number of picometers");
            }
            if (ok && samples)
            {
                ok = (tokens[samples].type == CFG_JSON_ARRAY) ||
                     cfg_error(path, text, tokens[samples].start, "samples is a list");
                for (unsigned int at = 0u; at < inputs->count; at += 1u)
                {
                    platform_cell_released(inputs->samples[at], platform_place_g_program_owner);
                }
                platform_cell_released(inputs->samples, platform_place_g_program_owner);
                inputs->count = 0u;
                inputs->samples = (char **)platform_cell_cleared((size_t)tokens[samples].count + 1u, sizeof(char *),
                                                                 platform_place_g_program_owner, 0);
                for (unsigned int at = 0u; ok && (at < tokens[samples].count); at += 1u)
                {
                    const unsigned int element = samples + 1u + at;
                    ok = cfg_json_string(text, &tokens[element], word, sizeof(word)) ||
                         cfg_error(path, text, tokens[element].start, "a sample is a name");
                    inputs->samples[at] = ok ? cfg_copy(word) : NULL;
                    inputs->count += (unsigned int)ok;
                }
            }
            if (ok && first)
            {
                ok = (cfg_json_unsigned(text, &tokens[first], &number) && (number < (1ULL << 20u))) ||
                     cfg_error(path, text, tokens[first].start, "first is a count");
                inputs->first = (unsigned int)number;
            }
        }
        else if (cfg_json_names(text, &tokens[key], "output") && (token->type == CFG_JSON_OBJECT))
        {
            unsigned int output = value + 1u;
            for (unsigned int inner = 0u; ok && (inner < token->count); inner += 1u)
            {
                const CfgJsonToken *const setting = &tokens[output + 1u];
                int at = -1;
                for (int name = 0; name < (int)(sizeof(OUTPUT_NAMES) / sizeof(OUTPUT_NAMES[0])); name += 1)
                {
                    at = cfg_json_names(text, &tokens[output], OUTPUT_NAMES[name]) ? name : at;
                }
                const bool none = (setting->type == CFG_JSON_NULL);
                ok = ((at >= 0) || cfg_error(path, text, tokens[output].start, "output has no such output")) &&
                     (none || cfg_json_string(text, setting, word, sizeof(word)) ||
                      cfg_error(path, text, setting->start, "an output is a path or null")) &&
                     name_output(rules, inputs, (unsigned int)at, none ? NULL : word);
                output = tokens[output + 1u].next;
            }
        }
        else if (cfg_json_names(text, &tokens[key], "view") && (token->type == CFG_JSON_OBJECT))
        {
            platform_cell_released(inputs->view, platform_place_g_program_owner);
            inputs->view =
                (char *)platform_cell_taken(token->end - token->start + 1u, platform_place_g_program_owner, 0);
            ok = inputs->view;
            if (ok)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = inputs->view, .src = &text[token->start],
                           .bytes = token->end - token->start);
                inputs->view[token->end - token->start] = '\0';
            }
        }
        else
        {
            ok = cfg_error(path, text, tokens[key].start,
                           "a .cfg has scheme, version, floor, track, input, output and view, "
                           "and floor, track, input, output and view are objects");
        }
        key = tokens[value].next;
    }
    rules->climb += (int)((rules->climb == 0) && (rules->sticky || rules->null_draws)) * 1;
    platform_cell_released(text, platform_place_g_program_owner);
    platform_cell_released(tokens, platform_place_g_program_owner);
    return ok;
}

bool first_samples(RunInputs *inputs, bool from_source)
{
    const char *const directory = from_source ? inputs->source : inputs->set;
    char **names = NULL;
    const size_t count = (directory != NULL) ? (size_t)(from_source ? engine_source_samples(directory, &names)
                                                                    : engine_set_samples(directory, &names))
                                             : 0u;
    const size_t taken = (count < inputs->first) ? count : inputs->first;
    for (size_t at = taken; at < count; at += 1u)
    {
        platform_cell_released(names[at], platform_place_g_program_owner);
    }
    for (unsigned int at = 0u; at < inputs->count; at += 1u)
    {
        platform_cell_released(inputs->samples[at], platform_place_g_program_owner);
    }
    platform_cell_released(inputs->samples, platform_place_g_program_owner);
    inputs->samples = names;
    inputs->count = (unsigned int)taken;
    return taken != 0u;
}

bool write_cfg(const TreeRules *rules, const RunInputs *inputs, CfgText *out)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = sizeof(*out), .val = 0);
    out->ok = true;
    cfg_append_text(out,
                    "{\n  \"scheme\": \"cell_tracking.cfg\",\n  \"version\": 1,\n  \"floor\": {\n    \"entropy\": ");
    cfg_append_text(out, inputs->floor_entropy ? "true" : "false");
    cfg_append_text(out, "\n  },\n  \"track\": {\n");
    for (unsigned int at = 0u; at < CFG_SWITCH_COUNT; at += 1u)
    {
        char line[128];
        {
            VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
            mmgr_line_put(&buffer_line, "    \"");
            mmgr_line_put(&buffer_line, CFG_SWITCHES[at].name);
            mmgr_line_put(&buffer_line, "\": ");
            mmgr_line_put(&buffer_line, (rules->*CFG_SWITCHES[at].rule) ? "true" : "false");
            mmgr_line_put(&buffer_line, ",\n");
            (void)mmgr_line_finish(&buffer_line);
        }
        cfg_append_text(out, line);
    }
    char line[128];
    {
        VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
        mmgr_line_put(&buffer_line, "    \"climb\": \"");
        mmgr_line_put(&buffer_line, CLIMB_NAMES[(unsigned int)rules->climb & 3u]);
        mmgr_line_put(&buffer_line, "\",\n    \"null_draws\": ");
        mmgr_line_decimal(&buffer_line, rules->null_draws, 1u);
        mmgr_line_put(&buffer_line, "\n  },\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    cfg_append_text(out, line);
    cfg_append_text(out, "  \"input\": {\n    \"source\": ");
    cfg_append_quoted(out, inputs->source);
    cfg_append_text(out, ",\n    \"set\": ");
    cfg_append_quoted(out, inputs->set);
    cfg_append_text(out, ",\n    \"axes\": ");
    cfg_append_quoted(out, inputs->axes);
    {
        VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
        mmgr_line_put(&buffer_line, ",\n    \"channel\": ");
        mmgr_line_decimal(&buffer_line, inputs->channel, 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    cfg_append_text(out, line);
    cfg_append_text(out, ",\n    \"samples\": [");
    for (unsigned int at = 0u; at < inputs->count; at += 1u)
    {
        cfg_append_text(out, at ? ", " : "");
        cfg_append_quoted(out, inputs->samples[at]);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
        mmgr_line_put(&buffer_line, "],\n    \"first\": ");
        mmgr_line_decimal(&buffer_line, inputs->first, 1u);
        mmgr_line_put(&buffer_line, ",\n    \"species\": ");
        (void)mmgr_line_finish(&buffer_line);
    }
    cfg_append_text(out, line);
    cfg_append_quoted(out, inputs->species);
    {
        VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
        mmgr_line_put(&buffer_line, ",\n    \"voxel_pm\": [");
        mmgr_line_decimal(&buffer_line, inputs->voxel_pm[0], 1u);
        mmgr_line_put(&buffer_line, ", ");
        mmgr_line_decimal(&buffer_line, inputs->voxel_pm[1], 1u);
        mmgr_line_put(&buffer_line, ", ");
        mmgr_line_decimal(&buffer_line, inputs->voxel_pm[2], 1u);
        mmgr_line_put(&buffer_line, "],\n    \"membrane_pm\": ");
        mmgr_line_decimal(&buffer_line, inputs->membrane_pm, 1u);
        mmgr_line_put(&buffer_line, "\n  },\n  \"output\": {\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    cfg_append_text(out, line);
    for (unsigned int at = 0u; at < RUN_OUTPUTS; at += 1u)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(line, sizeof(line));
            mmgr_line_put(&buffer_line, "    \"");
            mmgr_line_put(&buffer_line, OUTPUT_NAMES[at]);
            mmgr_line_put(&buffer_line, "\": ");
            (void)mmgr_line_finish(&buffer_line);
        }
        cfg_append_text(out, line);
        cfg_append_quoted(out, inputs->outputs[at]);
        cfg_append_text(out, ((at + 1u) < RUN_OUTPUTS) ? ",\n" : "\n  },\n");
    }
    cfg_append_text(out, "  \"view\": ");
    cfg_append_text(out, inputs->view ? inputs->view : "{}");
    cfg_append_text(out, "\n}\n");
    return out->ok;
}
