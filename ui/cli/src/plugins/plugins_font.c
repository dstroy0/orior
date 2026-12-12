// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_font.c: the broker of the font plugins. A font plugin is a folder that holds plugin.json of type "font". Its
// code is a program in the font format, font.pen where `main` names none. The broker checks the declaration, reads
// the program and sizes its sheet. A font that fails a check loads no part.
//
// The process owns the programs that pass. Each one takes its cell on the persistent tier. The reason is that the
// window's glyph cache reads the program at each draw while the process runs. A load gives back the programs of the
// load before it
#include "../../../../includes/font/font_input.h"
#include "../command_line/command_line.h"
#include "../command_line/pool.h"
#include "../comms/comms.h"
#include "../comms/entry.h"
#include "../messages/messages.h"
#include "../scripts/scripts.h"
#include "../text/json_tree.h"
#include "../text/text.h"
#include "plugins.h"

// The message of each answer of the font program that refuses it, at the place of its answer
static const char *const s_font_reasons[FONT_EDGE_ALONE + 1u] = {
    [FONT_NO_CELL] = "plugins-font.no-cell",
    [FONT_TOO_LARGE] = "plugins-font.too-large",
    [FONT_NOT_TEXT] = "plugins-font.not-text",
    [FONT_NO_HEAD] = "plugins-font.no-head",
    [FONT_UNKNOWN] = "plugins-font.unknown",
    [FONT_WORDS] = "plugins-font.words",
    [FONT_NUMBER] = "plugins-font.number",
    [FONT_RANGE] = "plugins-font.range",
    [FONT_TEXT_LONG] = "plugins-font.text-long",
    [FONT_TWICE] = "plugins-font.twice",
    [FONT_NAME_UNKNOWN] = "plugins-font.name-unknown",
    [FONT_LATER] = "plugins-font.later",
    [FONT_DEEP] = "plugins-font.deep",
    [FONT_STROKES_MANY] = "plugins-font.strokes-many",
    [FONT_ORDER] = "plugins-font.order",
    [FONT_LAYER_ONLY] = "plugins-font.layer-only",
    [FONT_BLOCK] = "plugins-font.block",
    [FONT_BUDGET] = "plugins-font.budget",
    [FONT_PIXELS] = "plugins-font.pixels",
    [FONT_EDGE_ALONE] = "plugins-font.edge-alone",
};

// The programs of the last load, their keys on the comms layer, and their count. Then the id of each, and the folder
// of a reader's font, empty for a font that comes with orior. The process owns them
static FontProgram s_fonts[CLI_PLUGINS_FONTS];
static char s_font_keys[CLI_PLUGINS_FONTS][CLI_COMMS_KEY];
static unsigned int s_fonts_loaded;
static char s_font_ids[CLI_PLUGINS_FONTS][CLI_NAME_MAX_LEN];
static char s_font_folders[CLI_PLUGINS_FONTS][CLI_PATH_MAX_LEN];

// The input that is on: 1 where one is, the place of its font, its state and its dictionary with the path of its file.
// The process owns them
static int s_input_on;
static unsigned int s_input_font;
static FontInputState s_input;
static FontInputSource s_input_source;
static char s_input_path[CLI_PATH_MAX_LEN];

// The bytes of the body of a macro of text entry: a text of the input escaped as JSON, at six bytes for each byte at
// most, a page of candidates, and the room of the object about them
#define PLUGINS_FONT_BODY ((6u * FONT_INPUT_TEXT) + (6u * FONT_INPUT_PAGE * CLI_ENTRY_CANDIDATE) + 64u)
// 1 where a loaded font gives a step with a part west
static int s_fonts_west;

// The font `id`, the answer `reason` of a refusal and its line `line`. Then the place of the font among the programs
// and the message of why it failed
typedef struct
{
    const char *id;
    unsigned int reason;
    unsigned int line;
    unsigned int place;
    VerbaLinea *err_msg;
    unsigned int input;
    const char *channel;
    const VerbaLinea *body;
    unsigned int answer;
} PluginsFontCtx;

// The refusal of the font `id` for the answer `reason` put on `err_msg`, with the line `line` where it is not 0
EMBED_INLINE void font_refused(const PluginsFontCtx *args)
{
    const int named = (args->reason <= FONT_EDGE_ALONE) && (s_font_reasons[args->reason] != NULL);
    const char *const reason = named ? s_font_reasons[args->reason] : "";
    const unsigned long long line = args->line;
    cli_message_put(&(CliMessageCfg){.id = (args->line != 0u) ? "plugins-font.refused" : "plugins-font.refused-whole",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"id", "reason"},
                                     .values = (const char *const[]){args->id, cli_message(reason)},
                                     .count = 2u,
                                     .number_names = (const char *const[]){"line"},
                                     .numbers = &line,
                                     .number_count = 1u});
}

int cli_plugins_font_read(const CliPluginsFontCfg *args)
{
    const unsigned int beyond = args->declared & ~(1u << CLI_SCRIPTS_READS);
    if (beyond != 0u)
    {
        unsigned int right = CLI_SCRIPTS_WRITES;
        while ((beyond & (1u << right)) == 0u)
        {
            right += 1u;
        }
        const char *const named = EMBED_CALL(cli_scripts_rights.right_name, CliScriptsRightsCfg, .right = right);
        cli_message_put(&(CliMessageCfg){.id = "plugins-font.right",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"id", "right"},
                                         .values = (const char *const[]){args->id, named},
                                         .count = 2u});
        return 0;
    }
    unsigned int line = 0u;
    const unsigned int read =
        EMBED_CALL(font_program.read, FontProgramCfg, .text = args->text, .size = args->size,
                   .owner = g_cli_plugins_owner, .program_out = args->program_out, .line_out = &line, .kept = 1);
    if (read != FONT_READ)
    {
        EMBED_CALL(font_refused, PluginsFontCtx, .id = args->id, .reason = read, .line = line,
                   .err_msg = args->err_msg);
        return 0;
    }
    const unsigned long long sheet =
        EMBED_CALL(font_bake_table.bytes, FontBakeCfg, .program = args->program_out, .pixels = FONT_PROGRAM_PIXELS_MAX);
    if (sheet > CLI_PLUGINS_FONT_SHEET_BYTES)
    {
        EMBED_CALL(font_program.release, FontProgramCfg, .program = args->program_out);
        EMBED_CALL(font_refused, PluginsFontCtx, .id = args->id, .reason = FONT_BUDGET, .err_msg = args->err_msg);
        return 0;
    }
    return 1;
}

unsigned int cli_plugins_font_width(const CliPluginsFontCfg *args)
{
    for (unsigned int at = 0u; at < s_fonts_loaded; at += 1u)
    {
        const FontCategory *const category = font_program_category(&s_fonts[at], args->code);
        // a category that no link of its chain gives a width takes the default
        if (category != NULL)
        {
            return (category->width != FONT_WIDTH_NONE) ? category->width : 1u;
        }
        if (font_program_coded(&s_fonts[at], args->code) != FONT_BASE)
        {
            return 1u;
        }
    }
    return 1u;
}

unsigned int cli_plugins_font_step(const CliPluginsFontCfg *args)
{
    for (unsigned int at = 0u; at < s_fonts_loaded; at += 1u)
    {
        const FontCategory *const category = font_program_category(&s_fonts[at], args->code);
        // a category that no link of its chain gives a step takes the step of its font
        if ((category != NULL) && (category->step != FONT_DIRECTION_NONE))
        {
            return category->step;
        }
        if ((category != NULL) || (font_program_coded(&s_fonts[at], args->code) != FONT_BASE))
        {
            return s_fonts[at].step;
        }
    }
    return FONT_DIRECTION_E;
}

int cli_plugins_font_west(const CliPluginsFontCfg *args)
{
    (void)args;
    return s_fonts_west;
}

// 1 where the font at `place` gives a step with a part west, in its head or in one of its categories
EMBED_INLINE int font_west_given(const PluginsFontCtx *args)
{
    const FontProgram *const program = &s_fonts[args->place];
    int west = EMBED_CALL(font_line.west, FontLineCfg, .direction = program->step);
    for (unsigned int at = 0u; (at < program->categories) && !west; at += 1u)
    {
        west = EMBED_CALL(font_line.west, FontLineCfg, .direction = program->category[at].step);
    }
    return west;
}

// The ids of the font plugins in the order of the plugins, the first CLI_PLUGINS_FONTS of them. An id comes once: the
// reader's plugin of an id takes the place of the one that comes with orior. Then the count of the fonts past the bound
typedef struct
{
    char id[CLI_PLUGINS_FONTS][CLI_NAME_MAX_LEN];
    char folder[CLI_PLUGINS_FONTS][CLI_PATH_MAX_LEN];
    unsigned int count;
    unsigned int past;
} PluginsFontIds;

// the folder `folder` of a reader's plugin kept at the place `at` of the ids, or emptied where it passes its bound
EMBED_INLINE void font_folder_kept(PluginsFontIds *ids, unsigned int at, const char *folder)
{
    VerbaLinea kept = {ids->folder[at], CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&kept, folder);
    if (mmgr_line_finish(&kept) == 0ULL)
    {
        ids->folder[at][0] = '\0';
    }
}

static void font_ids_each(const CliEachPluginCfg *args)
{
    PluginsFontIds *const ids = (PluginsFontIds *)args->context;
    const CliPlugin *const plugin = args->plugin;
    const char *const type =
        (plugin->json != NULL)
            ? EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = plugin->json,
                         .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                            .json_read = plugin->json, .object = plugin->root, .name = "type"),
                         .length_pointer = NULL)
            : NULL;
    if ((type == NULL) || !cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "font", .cap = CLI_NAME_MAX_LEN}))
    {
        return;
    }
    // the reader's plugin of an id comes after the one that comes with orior, and its folder takes the place
    for (unsigned int at = 0u; at < ids->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = ids->id[at], .other = plugin->id, .cap = CLI_NAME_MAX_LEN}))
        {
            if (plugin->folder != NULL)
            {
                font_folder_kept(ids, at, plugin->folder);
            }
            return;
        }
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = plugin->id, .cap = CLI_NAME_MAX_LEN});
    if ((ids->count == CLI_PLUGINS_FONTS) || (length >= CLI_NAME_MAX_LEN))
    {
        ids->past += 1u;
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = ids->id[ids->count], .src = plugin->id, .bytes = length + 1ULL});
    font_folder_kept(ids, ids->count, (plugin->folder != NULL) ? plugin->folder : "");
    ids->count += 1u;
}

// The font `id` loaded into the place `at` of the programs, with its key: 1, or 0 with why given. The call counts the
// code, takes one cell at that count, reads the code into it, and gives the cell back once the program reads
EMBED_INLINE int font_loaded(const PluginsFontCtx *args)
{
    unsigned long long bytes = 0ULL;
    if (!EMBED_CALL(cli_plugins_id.code_get, CliPluginsIdCfg, .id = args->id, .err_msg = args->err_msg,
                    .bytes_out = &bytes))
    {
        return 0;
    }
    if (bytes > FONT_PROGRAM_BYTES)
    {
        EMBED_CALL(font_refused, PluginsFontCtx, .id = args->id, .reason = FONT_TOO_LARGE, .err_msg = args->err_msg);
        return 0;
    }
    char *const code = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_cli_plugins_owner);
    if (code == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "plugins-font.not-enough-memory",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"id"},
                                         .values = (const char *const[]){args->id},
                                         .count = 1u});
        return 0;
    }
    VerbaLinea out = mmgr_line_over(code, bytes + 1ULL);
    const unsigned int declared = EMBED_CALL(cli_scripts_rights.declared, CliScriptsRightsCfg, .id = args->id);
    const int read =
        EMBED_CALL(cli_plugins_id.code_get, CliPluginsIdCfg, .id = args->id, .err_msg = args->err_msg, .out = &out) &&
        (mmgr_line_finish(&out) != 0ULL) &&
        EMBED_CALL(cli_plugins_font.read, CliPluginsFontCfg, .id = args->id, .text = code, .size = out.at,
                   .declared = declared, .program_out = &s_fonts[args->place], .err_msg = args->err_msg);
    g_platform_guard->buf_release(code, g_cli_plugins_owner);
    if (!read)
    {
        return 0;
    }
    char part[CLI_NAME_MAX_LEN + 8u];
    VerbaLinea named = {part, sizeof(part), 0ULL};
    mmgr_line_put(&named, "font/");
    mmgr_line_put(&named, args->id);
    // a font sends the macros of text entry alone, and listens on nothing
    static const char *const s_font_send[1] = {CLI_ENTRY_GRANT};
    const int keyed = (mmgr_line_finish(&named) != 0ULL) &&
                      EMBED_CALL(cli_comms_name.comms_register, CliCommsNameCfg, .name = part,
                                 .send_grant = s_font_send, .send_grants = 1u, .key_out = s_font_keys[args->place],
                                 .err_msg = args->err_msg);
    if (!keyed)
    {
        EMBED_CALL(font_program.release, FontProgramCfg, .program = &s_fonts[args->place]);
    }
    return keyed;
}

void cli_plugins_fonts_load(const CliPluginsFontCfg *args)
{
    for (unsigned int at = 0u; at < s_fonts_loaded; at += 1u)
    {
        EMBED_CALL(font_program.release, FontProgramCfg, .program = &s_fonts[at]);
        EMBED_CALL(cli_comms_process.leave, CliCommsProcessCfg, .key = s_font_keys[at]);
    }
    s_fonts_loaded = 0u;
    s_fonts_west = 0;
    s_input_on = 0;
    // the part that takes the fonts' macros of text entry opens before the first font that sends them
    char entry_why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea entry_err = {entry_why, sizeof(entry_why), 0ULL};
    if (!EMBED_CALL(cli_entry.open, CliEntryCfg, .err_msg = &entry_err) && (mmgr_line_finish(&entry_err) != 0ULL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = entry_why, .failed = 1});
    }
    PluginsFontIds *const ids =
        (PluginsFontIds *)g_platform_guard->temporary_buf_alloc(sizeof(PluginsFontIds), g_cli_plugins_owner);
    if (ids != NULL)
    {
        memor.set(&(MemoriaCfg){.dst = ids, .val = 0, .bytes = sizeof(PluginsFontIds)});
        EMBED_CALL(cli_plugins_each_table.each, CliPluginsEachCfg, .each = font_ids_each, .context = ids);
    }
    const unsigned int count = (ids != NULL) ? ids->count : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (EMBED_CALL(font_loaded, PluginsFontCtx, .id = ids->id[at], .place = s_fonts_loaded, .err_msg = &err_msg))
        {
            args->programs_out[s_fonts_loaded] = &s_fonts[s_fonts_loaded];
            memor.cpy(&(MemoriaCfg){.dst = s_font_ids[s_fonts_loaded], .src = ids->id[at], .bytes = CLI_NAME_MAX_LEN});
            memor.cpy(&(MemoriaCfg){
                .dst = s_font_folders[s_fonts_loaded], .src = ids->folder[at], .bytes = CLI_PATH_MAX_LEN});
            s_fonts_west = s_fonts_west || EMBED_CALL(font_west_given, PluginsFontCtx, .place = s_fonts_loaded);
            s_fonts_loaded += 1u;
        }
        else if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
    }
    if ((ids != NULL) && (ids->past != 0u))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        const unsigned long long past = ids->past;
        const unsigned long long bound = CLI_PLUGINS_FONTS;
        cli_message_put(&(CliMessageCfg){.id = "plugins-font.past-bound",
                                         .out = &err_msg,
                                         .number_names = (const char *const[]){"count", "bound"},
                                         .numbers = (const unsigned long long[]){past, bound},
                                         .number_count = 2u});
        if (mmgr_line_finish(&err_msg) != 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
    }
    g_platform_guard->buf_release(ids, g_cli_plugins_owner);
    *args->count_out = s_fonts_loaded;
}

// the plugin `id` that comes with orior, by a binary search of the bundled plugins in the order of their ids, or NULL
EMBED_INLINE const CliBundled *font_bundled(const PluginsFontCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = g_cli_bundled_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = g_cli_bundled[middle].id,
                                     .other_pointer = args->id);
        if (order == 0)
        {
            return &g_cli_bundled[middle];
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return NULL;
}

// The dictionary of the input `input` of the font at `place` made the source of the input that is on. A reader's font
// gives the file of its folder, and a font that comes with orior its bundled file. 1, or 0 with why given where the
// font has no such file
EMBED_INLINE int font_input_sourced(const PluginsFontCtx *args)
{
    const FontInput *const input = &s_fonts[args->place].input[args->input];
    s_input_source = (FontInputSource){NULL, NULL, 0ULL};
    if (input->dictionary[0] == '\0')
    {
        return 1;
    }
    int found = 0;
    if (s_font_folders[args->place][0] != '\0')
    {
        VerbaLinea path = {s_input_path, sizeof(s_input_path), 0ULL};
        mmgr_line_put(&path, s_font_folders[args->place]);
        mmgr_line_ch(&path, '/');
        mmgr_line_put(&path, input->dictionary);
        unsigned long long size = 0ULL;
        found = (mmgr_line_finish(&path) != 0ULL) &&
                cli_file_size(&(CliPathSizeCtx){.path = s_input_path, .size_pointer = &size});
        s_input_source.path = s_input_path;
    }
    else
    {
        const CliBundledFile *const file = cli_bundled_file(
            EMBED_CALL(font_bundled, PluginsFontCtx, .id = s_font_ids[args->place]), input->dictionary);
        found = file != NULL;
        s_input_source.bytes = found ? file->bytes : NULL;
        s_input_source.size = found ? file->size : 0ULL;
    }
    if (!found)
    {
        cli_message_put(&(CliMessageCfg){.id = "plugins-font.no-dictionary",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"id", "file"},
                                         .values = (const char *const[]){s_font_ids[args->place], input->dictionary},
                                         .count = 2u});
    }
    return found;
}

// The macro `channel` with its `body` sent with the key of the font whose input is on. A refusal posts a notice
EMBED_INLINE void font_macro_sent(const PluginsFontCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long delivered = 0ULL;
    const int sent = mmgr_line_ok(args->body) &&
                     EMBED_CALL(cli_comms_channel_err_msg.send, CliCommsChannelErrMsgCfg,
                                .key = s_font_keys[s_input_font], .channel = args->channel, .body = args->body->out,
                                .size = args->body->at, .delivered = &delivered, .err_msg = &err_msg);
    if (!sent && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
}

// The body {"text": ...} of the `length` bytes of `text` sent on `channel`
EMBED_INLINE void font_text_sent(const char *channel, const char *text, unsigned long long length)
{
    char body[PLUGINS_FONT_BODY];
    VerbaLinea out = {body, sizeof(body), 0ULL};
    mmgr_line_put(&out, "{\"text\":");
    cli_json_quote(&(CliJsonTreeTextLengthCfg){.text = text, .length = length, .out = &out});
    mmgr_line_ch(&out, '}');
    EMBED_CALL(font_macro_sent, PluginsFontCtx, .channel = channel, .body = &out);
}

// The changes of the answer `answer` sent as the macros of text entry: the commit first, then the composition, the
// list and the selection, or the cancel. A commit empties the composition of the part, and the keys that wait go again
EMBED_INLINE void font_input_sent(const PluginsFontCtx *args)
{
    const unsigned int answer = args->answer;
    if ((answer & FONT_INPUT_COMMITTED) != 0u)
    {
        font_text_sent("input/commit", s_input.commit, s_input.commit_length);
    }
    const int waits = ((answer & FONT_INPUT_COMMITTED) != 0u) && (s_input.compose_length != 0ULL);
    if (((answer & FONT_INPUT_COMPOSED) != 0u) || waits)
    {
        font_text_sent("input/compose", s_input.compose, s_input.compose_length);
    }
    char body[PLUGINS_FONT_BODY];
    if ((answer & FONT_INPUT_LISTED) != 0u)
    {
        VerbaLinea out = {body, sizeof(body), 0ULL};
        mmgr_line_put(&out, "{\"items\":[");
        const unsigned int items = EMBED_CALL(font_input.items, FontInputCfg, .state_read = &s_input);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            const char *text = NULL;
            unsigned long long length = 0ULL;
            EMBED_CALL(font_input.item, FontInputCfg, .state_read = &s_input, .at = at, .text_out = &text,
                       .length_out = &length);
            mmgr_line_put(&out, (at != 0u) ? "," : "");
            cli_json_quote(&(CliJsonTreeTextLengthCfg){.text = text, .length = length, .out = &out});
        }
        mmgr_line_put(&out, "]}");
        EMBED_CALL(font_macro_sent, PluginsFontCtx, .channel = "input/candidates", .body = &out);
    }
    // a new list selects its first candidate
    const int listed_first = ((answer & FONT_INPUT_LISTED) != 0u) && (s_input.selected == 0u);
    if (((answer & FONT_INPUT_SELECTED) != 0u) && !listed_first)
    {
        VerbaLinea out = {body, sizeof(body), 0ULL};
        mmgr_line_put(&out, "{\"selected\":");
        mmgr_line_decimal(&out, s_input.selected, 1u);
        mmgr_line_ch(&out, '}');
        EMBED_CALL(font_macro_sent, PluginsFontCtx, .channel = "input/select", .body = &out);
    }
    if ((answer & FONT_INPUT_CANCELLED) != 0u)
    {
        VerbaLinea out = {body, sizeof(body), 0ULL};
        mmgr_line_put(&out, "{}");
        EMBED_CALL(font_macro_sent, PluginsFontCtx, .channel = "input/cancel", .body = &out);
    }
}

int cli_plugins_font_input_choose(const CliPluginsFontCfg *args)
{
    // the composition of the input that was on goes before another input or none
    if (s_input_on)
    {
        EMBED_CALL(font_input_sent, PluginsFontCtx, .answer = FONT_INPUT_CANCELLED);
    }
    s_input_on = 0;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "off", .cap = FONT_PROGRAM_NAME}))
    {
        return 1;
    }
    // the first font in the order of the load that holds the input gives it
    for (unsigned int place = 0u; place < s_fonts_loaded; place += 1u)
    {
        for (unsigned int at = 0u; at < s_fonts[place].inputs; at += 1u)
        {
            if (!cellul.eq(&(CatenaFinitaCfg){
                    .src = s_fonts[place].input[at].name, .other = args->name, .cap = FONT_PROGRAM_NAME}))
            {
                continue;
            }
            if (!EMBED_CALL(font_input_sourced, PluginsFontCtx, .place = place, .input = at, .err_msg = args->err_msg))
            {
                return 0;
            }
            EMBED_CALL(font_input.begin, FontInputCfg, .state = &s_input, .program = &s_fonts[place], .input = at);
            s_input_font = place;
            s_input_on = 1;
            return 1;
        }
    }
    cli_message_put(&(CliMessageCfg){.id = "plugins-font.no-input",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    return 0;
}

void cli_plugins_font_inputs(const CliPluginsFontCfg *args)
{
    for (unsigned int place = 0u; place < s_fonts_loaded; place += 1u)
    {
        for (unsigned int at = 0u; at < s_fonts[place].inputs; at += 1u)
        {
            mmgr_line_ch(args->err_msg, ' ');
            mmgr_line_put(args->err_msg, s_fonts[place].input[at].name);
        }
    }
    const char *const on = s_input_on ? s_fonts[s_input_font].input[s_input.input].name : "off";
    VerbaLinea name = {args->name_out, FONT_PROGRAM_NAME, 0ULL};
    mmgr_line_put(&name, on);
    (void)mmgr_line_finish(&name);
}

unsigned int cli_plugins_font_input_key(const CliPluginsFontCfg *args)
{
    if (!s_input_on)
    {
        return 0u;
    }
    const unsigned int answer =
        EMBED_CALL(font_input.key, FontInputCfg, .state = &s_input, .kind = args->kind, .byte = args->byte,
                   .source = (s_input_source.path != NULL) || (s_input_source.bytes != NULL) ? &s_input_source : NULL);
    EMBED_CALL(font_input_sent, PluginsFontCtx, .answer = answer);
    return answer;
}
