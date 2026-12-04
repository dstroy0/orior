// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_commands.c: the Run menu's and the Variables menu's commands that act on the followed session. Each writes
// what it did, or why it did not, to the console.
//
// - Step Back and Run Backward act as the bar's steps do.
// - Stop on an Exception adds a filter of the adapter's to the set, or takes it out, and sends the set.
// - Stepping sets whether a step stays in the reader's own code, and the patterns of the files that it skips. They act
//   from the next start.
// - Show Memory writes the bytes at an address, and Stop When Memory Changes stops where they change.
// - Show Bytecode or Instructions writes the code of the chosen frame, or of a Python file's line with no session.
// - Retain Value keeps a variable's value, and Compare with Retained writes it beside the value now.
// - Stop When It Changes, Show Memory and Values Through the Run act on a variable by its name.
#include "../messages/messages.h"
#include "debug_internal.h"
#include "debug_pane_internal.h"

// the bytes of a scratch that an answer goes into, the bytes that a memory view reads, and the bytes of a row of it.
// Then the instructions that a view of code reads, and how many come before the frame's own. Then the bytes that a
// memory stop watches where the words name no count
#define COMMANDS_ANSWER (1ULL << 20u)
#define COMMANDS_MEMORY_BYTES 256ULL
#define COMMANDS_ROW_BYTES 16u
#define COMMANDS_INSTRUCTIONS 32LL
#define COMMANDS_INSTRUCTIONS_BEFORE 8LL
#define COMMANDS_WATCH_BYTES 8ULL
// the max values that Retain Value keeps, and the max patterns of the files that a step skips
#define COMMANDS_RETAINED 16u
#define COMMANDS_SKIPS 16u

#define COMMANDS_NONE "Nothing is being debugged."
#define COMMANDS_RUNNING "The program runs. Pause it first."

// A value kept: the variable's name and its value as the adapter wrote it
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    char value[CLI_DEBUG_ROW_TEXT];
} CommandsRetained;

// What the commands keep across sessions. The exceptions that a session stops on, and how many. Whether a step stays in
// the reader's own code, the patterns of the files that a step skips, and how many. The values kept, and how many
typedef struct
{
    char exception[CLI_DEBUG_FILTERS][CLI_NAME_MAX_LEN];
    unsigned int exceptions;
    int others_too;
    char skip[COMMANDS_SKIPS][CLI_NAME_MAX_LEN];
    unsigned int skips;
    CommandsRetained retained[COMMANDS_RETAINED];
    unsigned int retained_count;
} CommandsState;
static CommandsState s_commands;

typedef struct
{
    const char *root;
    const char *text;
    unsigned long long length;
    unsigned int type;
    const char *name;
    char *path;
    const char *const *words;
    unsigned int line;
    unsigned int at;
    VerbaLinea *out;
    char *value_out;
    unsigned long long capacity;
    long long *reference_out;
    const CliJson *json;
    unsigned int node;
    int on;
    CliDebugPaneEntry *entry_out;
} CommandsCtx;

// `text` with a line end after it written to the console as `type`
EMBED_INLINE void commands_said(const CommandsCtx *args)
{
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = args->text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_DEBUG_ROW_TEXT}),
               .type = args->type);
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = "\n", .length = 1ULL, .type = args->type);
}

// the command and its words written to the console as an input line, as the field's evaluations are
EMBED_INLINE void commands_asked(const CommandsCtx *args)
{
    char text[CLI_DEBUG_ROW_TEXT];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "> ");
    mmgr_line_put(&line, args->name);
    for (unsigned int at = 0u; at < args->at; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_INPUT);
}

// the refusal `text` written as an error line: 0
EMBED_INLINE int commands_refused(const CommandsCtx *args)
{
    EMBED_CALL(commands_said, CommandsCtx, .text = args->text, .type = CLI_DEBUG_LINE_STDERR);
    return 0;
}

// the error of a request, else `text`, written as an error line: 0
EMBED_INLINE int commands_failed(const CommandsCtx *args)
{
    const unsigned long long length = mmgr_line_finish(args->out);
    return EMBED_CALL(commands_refused, CommandsCtx, .text = (length != 0ULL) ? args->out->out : args->text);
}

// whether the pane follows a session that waits at a stop. Where it does not, the reason goes to the console
EMBED_INLINE int commands_paused(const CommandsCtx *args)
{
    (void)args;
    if (!g_cli_debug_pane.has_session)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .text = COMMANDS_NONE);
    }
    if (!g_cli_debug_pane.paused)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .text = COMMANDS_RUNNING);
    }
    return 1;
}

// the frame `at`'s entry into `entry_out`, and whether the pane holds one
EMBED_INLINE int commands_frame(const CommandsCtx *args)
{
    const CliDebugPaneStore *const frames = &g_cli_debug_pane.frames;
    if (args->at >= frames->count)
    {
        return 0;
    }
    return g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = frames->entry,
                                                                  .offset = CLI_DEBUG_PANE_ENTRY_AT(args->at),
                                                                  .dst = args->entry_out,
                                                                  .bytes = sizeof(CliDebugPaneEntry)});
}

// a number of `text`, decimal or with a 0x before it, into `reference_out`. 1, or 0 where the text is no number
EMBED_INLINE int commands_number(const CommandsCtx *args)
{
    const char *end = args->text;
    const unsigned long long value = cellul.to_ulong_in(&(TransfiguroCfg){.src = args->text, .end = &end, .base = 0u});
    // a count of bytes or a frame's place is far inside a long long
    *args->reference_out = (long long)value;
    return (end != args->text) && (*end == '\0');
}

// the answer of `length` bytes at `text` read as JSON into the tree `out` holds. Its root, CLI_JSON_NONE where it is no
// JSON
EMBED_INLINE unsigned int commands_answer_read(const CommandsCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                      .json = (CliJson *)args->json, .text = args->text, .size = args->length, .err_msg = &err_msg,
                      .owner = g_cli_debug_pane_owner);
}

// the string member `name` of `node` of `json` copied into `value_out` of `capacity` bytes. 1, or 0 where it has none
EMBED_INLINE int commands_member(const CommandsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = args->name),
                   .length_pointer = &length);
    if ((text == NULL) || (length >= args->capacity))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->value_out, .src = text, .bytes = length});
    args->value_out[length] = '\0';
    return 1;
}

// `name` evaluated in the chosen frame. Its value goes into `value_out`, and the address of its bytes into `path` where
// that is not NULL, empty where it has none. 1, or 0 with the refusal on the console
EMBED_INLINE int commands_evaluated(const CommandsCtx *args)
{
    CliDebugPaneEntry chosen = {0};
    const int framed = EMBED_CALL(commands_frame, CommandsCtx, .at = g_cli_debug_pane.frame_at, .entry_out = &chosen);
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = cli_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int evaluated = g_cli_debug_pane.requests->evaluate(&(CliDebugOutErrMsgCfg){.out = &out,
                                                                                      .err_msg = &err_msg,
                                                                                      .id = g_cli_debug_pane.session,
                                                                                      .frame = chosen.reference,
                                                                                      .expression = args->name,
                                                                                      .has_frame = framed,
                                                                                      .context_text = "hover"});
    CliJson json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : CLI_JSON_NONE;
    const int valued = (root != CLI_JSON_NONE) &&
                       EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = root, .name = "value",
                                  .value_out = args->value_out, .capacity = args->capacity);
    if (valued && (args->path != NULL) &&
        !EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = root, .name = "memory",
                    .value_out = args->path, .capacity = CLI_NAME_MAX_LEN))
    {
        args->path[0] = '\0';
    }
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
    if (!valued)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = cli_message("debug-pane-commands.adapter-cannot-evaluate-name"));
    }
    return 1;
}

// the `count` bytes at the address `text` written to the console, a row of COMMANDS_ROW_BYTES a line with its address
EMBED_INLINE int commands_memory(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = cli_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int read =
        g_cli_debug_pane.requests->memory(&(CliDebugOutErrMsgIdReferenceOffsetCfg){.out = &out,
                                                                                   .err_msg = &err_msg,
                                                                                   .id = g_cli_debug_pane.session,
                                                                                   .reference_text = args->text,
                                                                                   .offset = 0LL,
                                                                                   .count = COMMANDS_MEMORY_BYTES});
    CliJson json = {0};
    const unsigned int root =
        (read && mmgr_line_ok(&out))
            ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : CLI_JSON_NONE;
    long long base = 0LL;
    char address[CLI_NAME_MAX_LEN];
    const int addressed = (root != CLI_JSON_NONE) &&
                          EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = root, .name = "address",
                                     .value_out = address, .capacity = sizeof(address)) &&
                          EMBED_CALL(commands_number, CommandsCtx, .text = address, .reference_out = &base);
    const unsigned int bytes = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = root, .name = "bytes");
    unsigned int at = 0u;
    char text[CLI_DEBUG_ROW_TEXT];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    for (; (root != CLI_JSON_NONE) && (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                  .json_read = &json, .array = bytes, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        if ((at % COMMANDS_ROW_BYTES) == 0u)
        {
            line.at = 0ULL;
            mmgr_line_put(&line, "0x");
            // an address is the bits of the place in memory
            mmgr_line_hex(&line, (unsigned long long)base + at, 16u);
            mmgr_line_ch(&line, ' ');
        }
        unsigned long long value = 0ULL;
        (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                         .json = &json,
                         .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = bytes, .index = at),
                         .value_u64s = &value);
        mmgr_line_ch(&line, ' ');
        mmgr_line_hex(&line, value & 0xffULL, 2u);
        if ((at % COMMANDS_ROW_BYTES) == (COMMANDS_ROW_BYTES - 1u))
        {
            (void)mmgr_line_finish(&line);
            EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_RESULT);
        }
    }
    if ((at % COMMANDS_ROW_BYTES) != 0u)
    {
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_RESULT);
    }
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
    if (!addressed || (at == 0u))
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = cli_message("debug-pane-commands.adapter-reads-no-memory"));
    }
    return 1;
}

// each instruction of the array of the answer at `text`, `length` bytes, written as its address and its text. Where
// the answer holds the name of its function first, that goes first. 1, or 0 where the answer holds none
EMBED_INLINE int commands_code_written(const CommandsCtx *args)
{
    CliJson json = {0};
    const unsigned int root =
        EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = args->text, .length = args->length);
    unsigned int listed = root;
    char text[CLI_DEBUG_ROW_TEXT];
    // a Python function's bytecode is its name, then its instructions
    if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = &json,
                                      .array = root, .index = 0u),
                   .type = CFG_JSON_STRING))
    {
        unsigned long long length = 0ULL;
        const char *const name =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = &json, .array = root, .index = 0u),
                       .length_pointer = &length);
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put_n(&line, name, length);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_CONSOLE);
        listed = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = &json,
                            .array = root, .index = 1u);
    }
    unsigned int at = 0u;
    for (; (root != CLI_JSON_NONE) && (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                  .json_read = &json, .array = listed, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = listed, .index = at);
        char address[CLI_NAME_MAX_LEN];
        char instruction[CLI_NAME_MAX_LEN * 4u];
        if (!EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = one, .name = "address",
                        .value_out = address, .capacity = sizeof(address)))
        {
            address[0] = '\0';
        }
        if (!EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = one, .name = "text",
                        .value_out = instruction, .capacity = sizeof(instruction)))
        {
            instruction[0] = '\0';
        }
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put(&line, address);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, instruction);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_RESULT);
    }
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
    return at != 0u;
}

// The code of the frame `at` of the stopped thread. For a Python file, that is the bytecode of its line. Else it is the
// instructions about the place that it runs. 1, or 0 with the refusal on the console
EMBED_INLINE int commands_frame_code(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = cli_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the stack read again for the place each frame runs at, which the rows do not keep
    const int stacked =
        g_cli_debug_pane.has_thread &&
        g_cli_debug_pane.requests->stack(&(CliDebugOutErrMsgIdThreadCfg){.out = &out,
                                                                         .err_msg = &err_msg,
                                                                         .id = g_cli_debug_pane.session,
                                                                         .thread = g_cli_debug_pane.thread,
                                                                         .named = cli_debug_pane_path_written,
                                                                         .context = args->root}) &&
        mmgr_line_ok(&out);
    CliJson json = {0};
    const unsigned int root =
        stacked ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
                : CLI_JSON_NONE;
    const unsigned int frame = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = &json, .array = root, .index = args->at);
    char path[CLI_PATH_MAX_LEN];
    char place[CLI_NAME_MAX_LEN];
    long long line = 0LL;
    const int pathed =
        (frame != CLI_JSON_NONE) && EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = frame,
                                               .name = "path", .value_out = path, .capacity = sizeof(path));
    const int placed =
        (frame != CLI_JSON_NONE) && EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = frame, .name = "ip",
                                               .value_out = place, .capacity = sizeof(place));
    (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                     .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                        .object = frame, .name = "line"),
                     .value = &line);
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
    out.at = 0ULL;
    err_msg.at = 0ULL;
    const unsigned long long path_length =
        pathed ? cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}) : 0ULL;
    const int python = (path_length > 3ULL) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = path + path_length - 3ULL, .other = ".py", .cap = 4ULL});
    int answered = 0;
    if (python)
    {
        // a frame's line counts from 1, and the bytecode's from 0
        answered = g_cli_debug_pane.requests->bytecode(
            &(CliDebugRootOutCfg){.root = args->root,
                                  .out = &out,
                                  .err_msg = &err_msg,
                                  .path = path,
                                  .line = (line > 0LL) ? (unsigned int)(line - 1LL) : 0u});
    }
    else if (placed)
    {
        answered = g_cli_debug_pane.requests->instructions(
            &(CliDebugOutErrMsgIdReferenceCfg){.out = &out,
                                               .err_msg = &err_msg,
                                               .id = g_cli_debug_pane.session,
                                               .reference_text = place,
                                               .offset = -COMMANDS_INSTRUCTIONS_BEFORE,
                                               .count_i64 = COMMANDS_INSTRUCTIONS});
    }
    const int written = answered && mmgr_line_ok(&out) &&
                        EMBED_CALL(commands_code_written, CommandsCtx, .text = scratch, .length = out.at);
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
    if (!written)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = cli_message("debug-pane-commands.adapter-gives-no-code"));
    }
    return 1;
}

// the place of the variable `name` in the store of Variables, and the reference of the scope or variable that holds
// it into `reference_out`. CLI_DEBUG_PANE_NO_ENTRY where no variable shows by that name
EMBED_INLINE unsigned int commands_variable(const CommandsCtx *args)
{
    const CliDebugPaneStore *const store = &g_cli_debug_pane.variables;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN});
    long long holder = 0LL;
    for (unsigned int at = 0u; at < store->count; at += 1u)
    {
        CliDebugPaneEntry entry;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = store->entry, .offset = CLI_DEBUG_PANE_ENTRY_AT(at), .dst = &entry, .bytes = sizeof(entry)});
        // a row of depth 0 holds the variables at depth 1 under it, and so down: the last row above at each depth
        if (entry.type == CLI_DEBUG_ROW_SCOPE)
        {
            holder = entry.reference;
        }
        if ((entry.type != CLI_DEBUG_ROW_VARIABLE) || (entry.text_length != length))
        {
            continue;
        }
        char text[CLI_NAME_MAX_LEN];
        EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = (CliDebugPaneStore *)store,
                   .offset = entry.text, .length = entry.text_length, .text_out = text, .capacity = sizeof(text));
        if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = args->name, .cap = sizeof(text)}))
        {
            // the holder of a variable deeper than the first level is the nearest row above it one level up
            for (unsigned int up = at; (entry.depth > 1u) && (up > 0u); up -= 1u)
            {
                CliDebugPaneEntry above;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = store->entry,
                                                                             .offset = CLI_DEBUG_PANE_ENTRY_AT(up - 1u),
                                                                             .dst = &above,
                                                                             .bytes = sizeof(above)});
                if (above.depth + 1u == entry.depth)
                {
                    holder = above.reference;
                    break;
                }
            }
            *args->reference_out = holder;
            return at;
        }
    }
    return CLI_DEBUG_PANE_NO_ENTRY;
}

// the place of the value kept for `name`, COMMANDS_RETAINED where none is
EMBED_INLINE unsigned int commands_retained_at(const CommandsCtx *args)
{
    for (unsigned int at = 0u; at < s_commands.retained_count; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = s_commands.retained[at].name, .other = args->name, .cap = CLI_NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return COMMANDS_RETAINED;
}

// the set of exceptions written as a JSON array of their names
EMBED_INLINE void commands_exceptions_written(const CommandsCtx *args)
{
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; at < s_commands.exceptions; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)s_commands.exception[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_commands.exception[at], .cap = CLI_NAME_MAX_LEN}));
    }
    mmgr_line_ch(args->out, ']');
}

// Stop on an Exception: the filter `name` in the set where `on`, else out of it. The followed session gets the set
EMBED_INLINE int commands_exception(const CommandsCtx *args)
{
    unsigned int at = 0u;
    while (
        (at < s_commands.exceptions) &&
        !cellul.eq(&(CatenaFinitaCfg){.src = s_commands.exception[at], .other = args->name, .cap = CLI_NAME_MAX_LEN}))
    {
        at += 1u;
    }
    if (args->on && (at == s_commands.exceptions))
    {
        if ((at >= CLI_DEBUG_FILTERS) ||
            (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN}) >= CLI_NAME_MAX_LEN))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = cli_message("debug-pane-commands.set-exceptions-full"));
        }
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_commands.exception[at], .src = args->name, .cap = CLI_NAME_MAX_LEN});
        s_commands.exceptions = at + 1u;
    }
    else if (!args->on && (at < s_commands.exceptions))
    {
        s_commands.exceptions -= 1u;
        memor.move_down(&(MemoriaCfg){.dst = s_commands.exception[at],
                                      .src = s_commands.exception[at + 1u],
                                      .bytes = (unsigned long long)(s_commands.exceptions - at) * CLI_NAME_MAX_LEN});
    }
    char text[CLI_DEBUG_ROW_TEXT];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = (args->on) ? "debug-pane-commands.session-stops"
                                                      : "debug-pane-commands.session-does-not-stop",
                                     .out = &said,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    (void)mmgr_line_finish(&said);
    if (!g_cli_debug_pane.has_session)
    {
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_CONSOLE);
        return 1;
    }
    char listed[(CLI_DEBUG_FILTERS * (CLI_NAME_MAX_LEN + 3u)) + 2u];
    VerbaLinea list = {listed, sizeof(listed), 0ULL};
    EMBED_CALL(commands_exceptions_written, CommandsCtx, .out = &list);
    CliJson json = {0};
    const unsigned int root = mmgr_line_ok(&list) ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json,
                                                               .text = listed, .length = list.at)
                                                  : CLI_JSON_NONE;
    char answer[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int sent = (root != CLI_JSON_NONE) &&
                     g_cli_debug_pane.requests->exceptions(&(CliDebugJsonCfg){
                         .json = &json, .out = &out, .err_msg = &err_msg, .id = g_cli_debug_pane.session, .on = root});
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
    if (!sent)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = cli_message("debug-pane-commands.adapter-refused-set-exceptions"));
    }
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_CONSOLE);
    return 1;
}

// Stepping: `mine` or `all` first, then the patterns of the files that a step skips, which take the place of the last
// ones. With no words, the call writes how a step goes now
EMBED_INLINE int commands_stepping(const CommandsCtx *args)
{
    const char *const *const words = args->words;
    if (args->at != 0u)
    {
        const int mine = cellul.eq(&(CatenaFinitaCfg){.src = words[0], .other = "mine", .cap = 8ULL});
        if (!mine && !cellul.eq(&(CatenaFinitaCfg){.src = words[0], .other = "all", .cap = 8ULL}))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = cli_message("debug-pane-commands.stepping-takes-mine-all"));
        }
        if ((args->at - 1u) > COMMANDS_SKIPS)
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = cli_message("debug-pane-commands.stepping-skips-16-patterns"));
        }
        for (unsigned int at = 1u; at < args->at; at += 1u)
        {
            if (cellul.len(&(CatenaFinitaCfg){.src = words[at], .cap = CLI_NAME_MAX_LEN}) >= CLI_NAME_MAX_LEN)
            {
                return EMBED_CALL(commands_refused, CommandsCtx,
                                  .text = cli_message("debug-pane-commands.pattern-too-long"));
            }
        }
        s_commands.others_too = !mine;
        for (unsigned int at = 1u; at < args->at; at += 1u)
        {
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = s_commands.skip[at - 1u], .src = words[at], .cap = CLI_NAME_MAX_LEN});
        }
        s_commands.skips = args->at - 1u;
    }
    char text[CLI_DEBUG_ROW_TEXT];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    mmgr_line_put(&said, (s_commands.others_too) ? cli_message("debug-pane-commands.step-goes-into-all")
                                                 : cli_message("debug-pane-commands.step-stays-your-own"));
    if (s_commands.skips != 0u)
    {
        // the skipped patterns as one list, then the sentence that names them
        char skips[CLI_DEBUG_ROW_TEXT];
        VerbaLinea skips_line = {skips, sizeof(skips), 0ULL};
        for (unsigned int at = 0u; at < s_commands.skips; at += 1u)
        {
            mmgr_line_put(&skips_line, (at == 0u) ? "" : ", ");
            mmgr_line_put(&skips_line, s_commands.skip[at]);
        }
        (void)mmgr_line_finish(&skips_line);
        cli_message_put(&(CliMessageCfg){.id = "debug-pane-commands.step-skips",
                                         .out = &said,
                                         .names = (const char *const[]){"patterns"},
                                         .values = (const char *const[]){skips},
                                         .count = 1u});
    }
    mmgr_line_put(&said, cli_message("debug-pane-commands.next-start"));
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_CONSOLE);
    return 1;
}

// Retain Value and Compare with Retained. A value kept takes the place of the last one kept for the same name
EMBED_INLINE int commands_retain(const CommandsCtx *args)
{
    const char *const *const words = args->words;
    char value[CLI_DEBUG_ROW_TEXT];
    if ((cellul.len(&(CatenaFinitaCfg){.src = words[0], .cap = CLI_NAME_MAX_LEN}) >= CLI_NAME_MAX_LEN) ||
        !EMBED_CALL(commands_evaluated, CommandsCtx, .name = words[0], .value_out = value, .capacity = sizeof(value)))
    {
        return 0;
    }
    char text[CLI_DEBUG_ROW_TEXT * 2u];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    if (args->on)
    {
        unsigned int at = EMBED_CALL(commands_retained_at, CommandsCtx, .name = words[0]);
        if (at == COMMANDS_RETAINED)
        {
            if (s_commands.retained_count == COMMANDS_RETAINED)
            {
                // the oldest value kept goes for the new one
                s_commands.retained_count -= 1u;
                memor.move_down(&(MemoriaCfg){.dst = &s_commands.retained[0],
                                              .src = &s_commands.retained[1],
                                              .bytes = s_commands.retained_count * sizeof(CommandsRetained)});
            }
            at = s_commands.retained_count;
            s_commands.retained_count += 1u;
        }
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_commands.retained[at].name, .src = words[0], .cap = CLI_NAME_MAX_LEN});
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_commands.retained[at].value, .src = value, .cap = CLI_DEBUG_ROW_TEXT});
        mmgr_line_put(&said, "Retained ");
        mmgr_line_put(&said, words[0]);
        mmgr_line_put(&said, " = ");
        mmgr_line_put(&said, value);
        (void)mmgr_line_finish(&said);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_RESULT);
        return 1;
    }
    const char *const kept_name = (args->at > 1u) ? words[1] : words[0];
    const unsigned int kept = EMBED_CALL(commands_retained_at, CommandsCtx, .name = kept_name);
    if (kept == COMMANDS_RETAINED)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = cli_message("debug-pane-commands.no-value-name-retained"));
    }
    const int same = cellul.eq(
        &(CatenaFinitaCfg){.src = value, .other = s_commands.retained[kept].value, .cap = CLI_DEBUG_ROW_TEXT});
    cli_message_put(&(CliMessageCfg){.id = same ? "debug-pane-commands.value-same-as-retained"
                                                : "debug-pane-commands.value-and-retained",
                                     .out = &said,
                                     .names = (const char *const[]){"name", "value", "retained"},
                                     .values = (const char *const[]){words[0], value, s_commands.retained[kept].value},
                                     .count = 3u});
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_RESULT);
    return 1;
}

// Stop When It Changes: a stop where the variable `name` changes, by the scope or variable that holds it
EMBED_INLINE int commands_variable_watch(const CommandsCtx *args)
{
    long long holder = 0LL;
    if (EMBED_CALL(commands_variable, CommandsCtx, .name = args->name, .reference_out = &holder) ==
        CLI_DEBUG_PANE_NO_ENTRY)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = cli_message("debug-pane-commands.no-variable-name-shows"));
    }
    char answer[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!g_cli_debug_pane.requests->watch_data(&(CliDebugOutCfg){.out = &out,
                                                                 .err_msg = &err_msg,
                                                                 .id = g_cli_debug_pane.session,
                                                                 .reference = holder,
                                                                 .name = args->name,
                                                                 .has_reference = 1}))
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = cli_message("debug-pane-commands.adapter-cannot-watch"));
    }
    char text[CLI_DEBUG_ROW_TEXT];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "debug-pane-commands.program-stops-where-changes",
                                     .out = &said,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_CONSOLE);
    return 1;
}

// Values Through the Run: each value that `name` of the chosen frame took through a recorded run, with its step and
// line
EMBED_INLINE int commands_history(const CommandsCtx *args)
{
    CliDebugPaneEntry chosen = {0};
    (void)EMBED_CALL(commands_frame, CommandsCtx, .at = g_cli_debug_pane.frame_at, .entry_out = &chosen);
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = cli_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int answered =
        g_cli_debug_pane.requests->history(&(CliDebugOutErrMsgIdCfg){.out = &out,
                                                                     .err_msg = &err_msg,
                                                                     .id = g_cli_debug_pane.session,
                                                                     .named = cli_debug_pane_path_written,
                                                                     .context = args->root,
                                                                     .frame = chosen.reference,
                                                                     .name = args->name});
    CliJson json = {0};
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : CLI_JSON_NONE;
    unsigned int at = 0u;
    for (; (root != CLI_JSON_NONE) && (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                  .json_read = &json, .array = root, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = root, .index = at);
        long long step = 0LL;
        long long line = 0LL;
        (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                         .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = one, .name = "step"),
                         .value = &step);
        (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                         .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = one, .name = "line"),
                         .value = &line);
        char value[CLI_DEBUG_ROW_TEXT];
        if (!EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = one, .name = "value", .value_out = value,
                        .capacity = sizeof(value)))
        {
            value[0] = '\0';
        }
        char text[CLI_DEBUG_ROW_TEXT * 2u];
        VerbaLinea said = {text, sizeof(text), 0ULL};
        mmgr_line_put(&said, "step ");
        mmgr_line_decimal_signed(&said, step);
        mmgr_line_put(&said, ", line ");
        mmgr_line_decimal_signed(&said, line);
        mmgr_line_put(&said, ": ");
        mmgr_line_put(&said, value);
        (void)mmgr_line_finish(&said);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = CLI_DEBUG_LINE_RESULT);
    }
    g_platform_guard->persistent_buf_release(json.node, g_cli_debug_pane_owner);
    g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
    if (root == CLI_JSON_NONE)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = cli_message("debug-pane-commands.values-through-run-acts"));
    }
    if (at == 0u)
    {
        EMBED_CALL(commands_said, CommandsCtx, .text = cli_message("debug-pane-commands.run-gave-name-no"),
                   .type = CLI_DEBUG_LINE_CONSOLE);
    }
    return 1;
}

// the commands of the pane, each with the least words that it takes
typedef struct
{
    const char *name;
    unsigned int least;
} CommandsNamed;

static const CommandsNamed s_named[] = {
    {"step-back", 0u},        {"reverse-continue", 0u}, {"debug-exception", 1u}, {"stepping", 0u},
    {"show-memory", 1u},      {"watch-memory", 1u},     {"machine-code", 0u},    {"frame-code", 0u},
    {"variable-retain", 1u},  {"variable-compare", 1u}, {"variable-watch", 1u},  {"variable-memory", 1u},
    {"variable-history", 1u},
};

// the place of `name` among the pane's commands, the count where it is none of them
EMBED_INLINE unsigned int commands_named_at(const CommandsCtx *args)
{
    unsigned int at = 0u;
    while ((at < (sizeof(s_named) / sizeof(s_named[0]))) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_named[at].name, .other = args->name, .cap = 32ULL}))
    {
        at += 1u;
    }
    return at;
}

int cli_debug_pane_command_is(const CliDebugPaneCommandCfg *args)
{
    return EMBED_CALL(commands_named_at, CommandsCtx, .name = args->name) < (sizeof(s_named) / sizeof(s_named[0]));
}

unsigned int cli_debug_pane_command_least(const CliDebugPaneCommandCfg *args)
{
    const unsigned int at = EMBED_CALL(commands_named_at, CommandsCtx, .name = args->name);
    return (at < (sizeof(s_named) / sizeof(s_named[0]))) ? s_named[at].least : 0u;
}

int cli_debug_pane_command(const CliDebugPaneCommandCfg *args)
{
    const char *const name = args->name;
    const unsigned int at = EMBED_CALL(commands_named_at, CommandsCtx, .name = name);
    if (at >= (sizeof(s_named) / sizeof(s_named[0])))
    {
        return 0;
    }
    EMBED_CALL(commands_asked, CommandsCtx, .name = name, .at = args->count, .words = args->words);
    if (args->count < s_named[at].least)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = cli_message("debug-pane-commands.command-needs-word-act"));
    }
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    switch (at)
    {
    case 0u:
    case 1u: {
        const unsigned int step = (at == 0u) ? CLI_DEBUG_STEP_BACK : CLI_DEBUG_STEP_BACKWARD;
        if (!g_cli_debug_pane.enabled[step])
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = cli_message("debug-pane-commands.step-back-run-backward"));
        }
        return EMBED_CALL(cli_debug_pane_bar.run, CliDebugPaneBarCfg, .root = args->root, .at = step);
    }
    case 2u:
        return EMBED_CALL(commands_exception, CommandsCtx, .name = first,
                          .on = (args->count < 2u) ||
                                !cellul.eq(&(CatenaFinitaCfg){.src = args->words[1], .other = "off", .cap = 4ULL}));
    case 3u:
        return EMBED_CALL(commands_stepping, CommandsCtx, .at = args->count, .words = args->words);
    case 4u:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_memory, CommandsCtx, .text = first);
    case 5u: {
        long long bytes = (long long)COMMANDS_WATCH_BYTES;
        if ((args->count > 1u) &&
            (!EMBED_CALL(commands_number, CommandsCtx, .text = args->words[1], .reference_out = &bytes) ||
             (bytes <= 0LL)))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = cli_message("debug-pane-commands.count-bytes-no-number"));
        }
        if (!EMBED_CALL(commands_paused, CommandsCtx, .root = args->root))
        {
            return 0;
        }
        char answer[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea out = {answer, sizeof(answer), 0ULL};
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // the count is a count of bytes over 0
        if (!g_cli_debug_pane.requests->watch_data(&(CliDebugOutCfg){.out = &out,
                                                                     .err_msg = &err_msg,
                                                                     .id = g_cli_debug_pane.session,
                                                                     .name = first,
                                                                     .has_bytes = 1,
                                                                     .bytes = (unsigned long long)bytes}))
        {
            return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                              .text = cli_message("debug-pane-commands.adapter-cannot-watch"));
        }
        EMBED_CALL(commands_said, CommandsCtx, .text = cli_message("debug-pane-commands.program-stops-where-those"),
                   .type = CLI_DEBUG_LINE_CONSOLE);
        return 1;
    }
    case 6u:
    case 7u: {
        if (!g_cli_debug_pane.has_session && (args->path != NULL) && (at == 6u))
        {
            // with no session, the bytecode of the cursor's line of the Python file on display
            char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_cli_debug_pane_owner);
            if (scratch == NULL)
            {
                return EMBED_CALL(commands_refused, CommandsCtx,
                                  .text = cli_message("debug-pane-commands.pane-cannot-get-memory"));
            }
            VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
            char why[CLI_ERR_MSG_MAX_LEN];
            VerbaLinea err_msg = {why, sizeof(why), 0ULL};
            const int written =
                g_cli_debug_pane.requests->bytecode(&(CliDebugRootOutCfg){
                    .root = args->root, .out = &out, .err_msg = &err_msg, .path = args->path, .line = args->line}) &&
                mmgr_line_ok(&out) && EMBED_CALL(commands_code_written, CommandsCtx, .text = scratch, .length = out.at);
            g_platform_guard->persistent_buf_release(scratch, g_cli_debug_pane_owner);
            return written ? 1
                           : EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                                        .text = cli_message("debug-pane-commands.line-no-bytecode"));
        }
        long long frame = (long long)g_cli_debug_pane.frame_at;
        if ((first != NULL) && !EMBED_CALL(commands_number, CommandsCtx, .text = first, .reference_out = &frame))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = cli_message("debug-pane-commands.frame-no-number"));
        }
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               // a frame's place is far inside an unsigned int
               EMBED_CALL(commands_frame_code, CommandsCtx, .root = args->root, .at = (unsigned int)frame);
    }
    case 8u:
    case 9u:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_retain, CommandsCtx, .at = args->count, .words = args->words, .on = (at == 8u));
    case 10u:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_variable_watch, CommandsCtx, .name = first);
    case 11u: {
        if (!EMBED_CALL(commands_paused, CommandsCtx, .root = args->root))
        {
            return 0;
        }
        char value[CLI_DEBUG_ROW_TEXT];
        char address[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(commands_evaluated, CommandsCtx, .name = first, .value_out = value, .capacity = sizeof(value),
                        .path = address))
        {
            return 0;
        }
        if (address[0] == '\0')
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = cli_message("debug-pane-commands.adapter-gives-variable-no"));
        }
        return EMBED_CALL(commands_memory, CommandsCtx, .text = address);
    }
    default:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_history, CommandsCtx, .root = args->root, .name = first);
    }
}

void cli_debug_pane_options(const CliDebugPaneCommandCfg *args)
{
    mmgr_line_put(args->out, ",\"exceptions\":");
    EMBED_CALL(commands_exceptions_written, CommandsCtx, .out = args->out);
    mmgr_line_put(args->out, s_commands.others_too ? ",\"stepping\":{\"mine_only\":false,\"skip\":["
                                                   : ",\"stepping\":{\"mine_only\":true,\"skip\":[");
    for (unsigned int at = 0u; at < s_commands.skips; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)s_commands.skip[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_commands.skip[at], .cap = CLI_NAME_MAX_LEN}));
    }
    mmgr_line_put(args->out, "]}");
}

void cli_debug_pane_commands_reset(void)
{
    memor.set(&(MemoriaCfg){.dst = &s_commands, .val = 0, .bytes = sizeof(s_commands)});
}
