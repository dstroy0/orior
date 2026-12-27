// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scons_check.c: an SConstruct or SConscript checked. That is each SConscript that it reads that no file is at, with
// `#` naming the folder of the SConstruct it belongs to. Also each name that it imports that no SConstruct or
// SConscript of the tree exports, the first 400 of them read. Also the names that SCons gives a file, and what
// completes the word before the cursor.
//
// The call does not store more imports than CLI_SCONS_IMPORTS. It does not match the names exported past
// CLI_SCONS_EXPORTS of them, or CLI_SCONS_EXPORTS_TEXT of their bytes. Each call takes its capacities as cells of the
// cellblock, counted to the checks' own mark, and gives them back before it returns
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../editor/files.h"
#include "scons_internal.h"

#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the names that SCons gives an SConstruct and an SConscript
static const char *const s_globals[76] = {"Environment",
                                          "DefaultEnvironment",
                                          "Program",
                                          "Library",
                                          "StaticLibrary",
                                          "SharedLibrary",
                                          "LoadableModule",
                                          "Object",
                                          "StaticObject",
                                          "SharedObject",
                                          "Command",
                                          "Default",
                                          "Alias",
                                          "AlwaysBuild",
                                          "Depends",
                                          "Ignore",
                                          "Requires",
                                          "Install",
                                          "InstallAs",
                                          "Glob",
                                          "Split",
                                          "SConscript",
                                          "Import",
                                          "Export",
                                          "Return",
                                          "Help",
                                          "AddOption",
                                          "GetOption",
                                          "SetOption",
                                          "ARGUMENTS",
                                          "ARGLIST",
                                          "BUILD_TARGETS",
                                          "COMMAND_LINE_TARGETS",
                                          "DEFAULT_TARGETS",
                                          "Dir",
                                          "File",
                                          "Entry",
                                          "Clean",
                                          "NoClean",
                                          "Precious",
                                          "SideEffect",
                                          "Variables",
                                          "BoolVariable",
                                          "EnumVariable",
                                          "ListVariable",
                                          "PathVariable",
                                          "PackageVariable",
                                          "Builder",
                                          "Action",
                                          "Scanner",
                                          "Configure",
                                          "Exit",
                                          "EnsurePythonVersion",
                                          "EnsureSConsVersion",
                                          "Decider",
                                          "CacheDir",
                                          "VariantDir",
                                          "Repository",
                                          "SConsignFile",
                                          "Tool",
                                          "WhereIs",
                                          "Platform",
                                          "Execute",
                                          "Flatten",
                                          "Mkdir",
                                          "Copy",
                                          "Delete",
                                          "Move",
                                          "Touch",
                                          "Chmod",
                                          "Literal",
                                          "Value",
                                          "GetLaunchDir",
                                          "Progress",
                                          "FindFile",
                                          "Local"};

// the methods of an environment
static const char *const s_methods[52] = {"Append",        "AppendUnique",
                                          "AppendENVPath", "Prepend",
                                          "PrependUnique", "PrependENVPath",
                                          "Replace",       "Clone",
                                          "Dictionary",    "Detect",
                                          "Dump",          "Glob",
                                          "MergeFlags",    "ParseConfig",
                                          "ParseFlags",    "SetDefault",
                                          "subst",         "Tool",
                                          "WhereIs",       "Alias",
                                          "AlwaysBuild",   "Command",
                                          "Default",       "Depends",
                                          "Ignore",        "Install",
                                          "InstallAs",     "Program",
                                          "Library",       "StaticLibrary",
                                          "SharedLibrary", "LoadableModule",
                                          "Object",        "StaticObject",
                                          "SharedObject",  "SConscript",
                                          "Split",         "Dir",
                                          "File",          "Entry",
                                          "Clean",         "Precious",
                                          "SideEffect",    "VariantDir",
                                          "CacheDir",      "Decider",
                                          "Requires",      "NoClean",
                                          "Execute",       "Configure",
                                          "Help",          "get"};

// the construction variables that an environment usually contains
static const char *const s_variables[44] = {
    "CC",         "CXX",        "CFLAGS",     "CCFLAGS",     "CXXFLAGS",    "CPPFLAGS",     "CPPPATH",     "CPPDEFINES",
    "LIBS",       "LIBPATH",    "LINKFLAGS",  "LINK",        "AR",          "AS",           "ASFLAGS",     "RANLIB",
    "SHCC",       "SHCXX",      "SHCCFLAGS",  "SHCXXFLAGS",  "SHLINKFLAGS", "SHLIBPREFIX",  "SHLIBSUFFIX", "LIBPREFIX",
    "LIBSUFFIX",  "PROGPREFIX", "PROGSUFFIX", "OBJPREFIX",   "OBJSUFFIX",   "ENV",          "TOOLS",       "BUILDERS",
    "PLATFORM",   "FRAMEWORKS", "RPATH",      "TARGET_ARCH", "HOST_ARCH",   "MSVC_VERSION", "CCCOMSTR",    "CXXCOMSTR",
    "LINKCOMSTR", "ARCOMSTR",   "tools",      "toolpath"};

// the calls whose keyword arguments are construction variables
static const char *const s_setters[16] = {"Environment",   "Append",       "AppendUnique",  "Prepend",
                                          "PrependUnique", "Replace",      "Clone",         "SetDefault",
                                          "Program",       "Library",      "StaticLibrary", "SharedLibrary",
                                          "Object",        "StaticObject", "SharedObject",  "LoadableModule"};

// The max names a file imports, and the max names exported matched to them with the bytes they take. Then the max
// files the check reads for what they export, and the max bytes of one read
#define CLI_SCONS_IMPORTS 4096u
#define CLI_SCONS_EXPORTS 65536u
#define CLI_SCONS_EXPORTS_TEXT (1u << 22u)
#define CLI_SCONS_OTHERS 400u
#define CLI_SCONS_OTHER_TEXT (1u << 22u)

// What one check works with: the text, the lines, the findings, and the file's folder and its SConstruct's. Then the
// names that the file imports, in a cell with capacity for `imports_max`, and how many there are. The cell is
// EMBED_NULL while the check counts them. Then the names exported that the check matched to them, and the bytes that
// they take
typedef struct
{
    const char *text;
    const CliBuildLines *lines;
    CliBuildFindings *found;
    char folder[PATH_MAX_LEN];
    char top[PATH_MAX_LEN];
    struct CliSconsImport *import;
    unsigned int imports_max;
    unsigned int imports;
    unsigned int exports;
    unsigned int export_used;
} CliSconsCheck;

// A name the file imports: its span in the file, and whether an SConstruct or SConscript of the project exports it
typedef struct CliSconsImport
{
    unsigned long long from;
    unsigned long long to;
    int exported;
} CliSconsImport;

void cli_scons_cells_usage_write(const CliSconsCtx *args)
{
    pool_owner_usage_write(g_scons_work_states_owner, args->out);
}

typedef struct
{
    const char *text;
    unsigned long long size;
    const char *from;
    char *out;
    const char *root;
    const char *path;
    const CliBuildLines *lines;
    CliBuildFindings *found;
    unsigned long long end;
    unsigned long long at;
    Completions *items;
    SconsFile *file_out;
    const SconsFile *file;
    CliSconsCheck *check;
} SconsCheckCtx;
// `size` bytes of `text` read as a file of SCons into `file_out`, its class bytes a cell. Returns the cell, for the
// caller to give
// back. Returns EMBED_NULL, with no cell taken, where the text is past a read's max or the read fails. Also EMBED_NULL
// where the cellblock cannot meet the class bytes
EMBED_INLINE unsigned char *check_read(const SconsCheckCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned char *const class_of = (size <= CLI_SCONS_TEXT)
                                        ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_scons_work_states_owner)
                                        : EMBED_NULL;
    if ((class_of != EMBED_NULL) &&
        !EMBED_CALL(cli_scons_text_size_class_of_internal.read, CliSconsTextSizeClassOfCtx, .text = text, .size = size,
                    .class_of = class_of, .file_out = args->file_out))
    {
        g_platform_guard->buf_release(class_of, g_scons_work_states_owner);
        return EMBED_NULL;
    }
    return class_of;
}

// `from` copied into `out`, sized for PATH_MAX_LEN
EMBED_INLINE void check_copy(const SconsCheckCtx *args)
{
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->from);
    (void)mmgr_line_finish(&line);
}

// The folder of the SConstruct the file at `path` belongs to. It is the nearest folder above it in the tree that
// contains one, and the tree's top where none does
EMBED_INLINE void check_top_folder(const SconsCheckCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    char *out = args->out;
    static const char *const s_names[3] = {"SConstruct", "Sconstruct", "sconstruct"};
    char folder[PATH_MAX_LEN];
    char above[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
    {
        EMBED_CALL(check_copy, SconsCheckCtx, .from = root, .out = folder);
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES});
    for (;;)
    {
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            char file[PATH_MAX_LEN];
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = s_names[at], .joined = file);
            if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = file))
            {
                EMBED_CALL(check_copy, SconsCheckCtx, .from = folder, .out = out);
                return;
            }
        }
        const char after = folder[length];
        const int inside =
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = folder, .other_pointer = root, .size = length) &&
            ((after == '\0') || (after == '/') || (after == '\\'));
        if ((cellul.eq(&(CatenaFinitaCfg){.src = folder, .other = root, .cap = POOL_BYTES})) || !inside ||
            !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = folder, .out = above))
        {
            EMBED_CALL(check_copy, SconsCheckCtx, .from = root, .out = out);
            return;
        }
        EMBED_CALL(check_copy, SconsCheckCtx, .from = above, .out = folder);
    }
}

// an SConscript a call reads checked for a file there
static void check_script(const SconsScriptCfg *args)
{
    unsigned long long size = args->size;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    CliSconsCheck *const check = args->context;
    if (memor.chr(&(MemoriaCfg){.src = args->written, .val = '$', .bytes = (embed_word)size}) != EMBED_NULL)
    {
        return;
    }
    char name[PATH_MAX_LEN];
    VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
    const char *base = check->folder;
    if ((size > 0u) && (args->written[0] == '#'))
    {
        unsigned long long skip = 1u;
        skip = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->written, .at = skip,
                          .size = size, .set = "/");
        mmgr_line_put_n(&line, args->written + skip, size - skip);
        base = check->top;
    }
    else
    {
        mmgr_line_put_n(&line, args->written, size);
    }
    if (!mmgr_line_ok(&line))
    {
        return;
    }
    (void)mmgr_line_finish(&line);
    char place[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = base, .relative = name, .joined = place);
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = place) ||
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = place))
    {
        return;
    }
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
    mmgr_line_put(&msg, command_line_message("scons-check.no-file"));
    mmgr_line_put_n(&msg, args->written, size);
    mmgr_line_put(&msg, command_line_message("scons-check.sconscript-call-reads"));
    (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                     .lines = check->lines, .from = from, .to = to, .severity = CLI_BUILD_ERROR,
                     .code = "scons-script");
}

// a name the file imports stored, or only counted while the names have no cell
static void check_import(const SconsSpanCfg *args)
{
    // Explicit cast reads the context as the check that the import is of
    CliSconsCheck *const check = (CliSconsCheck *)args->context;
    if ((check->import == EMBED_NULL) && (check->imports < CLI_SCONS_IMPORTS))
    {
        check->imports += 1u;
    }
    else if ((check->import != EMBED_NULL) && (check->imports < check->imports_max))
    {
        check->import[check->imports] = (CliSconsImport){args->from, args->to, 0};
        check->imports += 1u;
    }
}

// A name exported matched against the names the file imports, and each it matches marked exported. The marks stop
// at the names a check allows
static void check_export(const EachNameSizeCfg *args)
{
    // Explicit cast reads the context as the check that matches the names
    CliSconsCheck *const check = (CliSconsCheck *)args->context;
    if ((check->exports >= CLI_SCONS_EXPORTS) || (args->size > CLI_SCONS_EXPORTS_TEXT - check->export_used))
    {
        return;
    }
    for (unsigned int at = 0u; at < check->imports; at += 1u)
    {
        CliSconsImport *const import = &check->import[at];
        import->exported =
            import->exported ||
            (((import->to - import->from) == args->size) &&
             (memor.cmp(&(MemoriaCfg){
                  .src = check->text + import->from, .other = args->name, .bytes = (embed_word)args->size}) == 0));
    }
    check->exports += 1u;
    // a name stored is no more than CLI_SCONS_EXPORTS_TEXT bytes, which an unsigned int counts
    check->export_used += (unsigned int)args->size;
}

// What the other SConstructs and SConscripts of the tree export, the file at `path` left out. The walk goes over the
// tree's files in order, and each file goes into cells that go back before the next
static void check_others_each(const FilesEachCfg *view)
{
    const SconsCheckCtx *const args = view->context;
    const Picked *const files = view->files;
    const char *root = args->root;
    const char *path = args->path;
    unsigned int read = 0u;
    for (unsigned int at = 0u; (at < files->count) && (read < CLI_SCONS_OTHERS); at += 1u)
    {
        char file_read[PATH_MAX_LEN];
        const char *const file =
            EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = files, .index = at, .path_out = file_read);
        if (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = file) != CLI_BUILD_SCONS)
        {
            continue;
        }
        read += 1u;
        char other[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = file, .joined = other);
        unsigned long long bytes = 0ULL;
        if ((cellul.eq(&(CatenaFinitaCfg){.src = other, .other = path, .cap = POOL_BYTES})) ||
            !EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = other, .size_pointer = &bytes) ||
            (bytes > CLI_SCONS_OTHER_TEXT))
        {
            continue;
        }
        unsigned char *const text = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_scons_work_states_owner);
        const unsigned long long size =
            (text != EMBED_NULL) ? qry_member_file_read(other, text, bytes) : QRY_MEMBER_UNREAD;
        SconsFile other_file = {EMBED_NULL, 0ULL, EMBED_NULL};
        unsigned char *const class_of =
            ((size != QRY_MEMBER_UNREAD) &&
             EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)text, .size = size))
                ? EMBED_CALL(check_read, SconsCheckCtx, .text = (const char *)text, .size = size,
                             .file_out = &other_file)
                : EMBED_NULL;
        if (class_of != EMBED_NULL)
        {
            EMBED_CALL(cli_scons_context_internal.export, CliSconsContextCtx, .named = check_export,
                       .context = args->check, .file = &other_file);
        }
        g_platform_guard->buf_release(class_of, g_scons_work_states_owner);
        g_platform_guard->buf_release(text, g_scons_work_states_owner);
    }
}

// the walk above over the tree's files, which the files module positions and gives back
EMBED_INLINE void check_others(const SconsCheckCtx *args)
{
    SconsCheckCtx others = *args;
    (void)EMBED_CALL(cli_files_root_paths.each, FilesRootPathsCfg, .root = args->root, .each = check_others_each,
                     .context = &others);
}

// the file's checks, read already: the SConscripts it reads, and the names it imports matched against those the tree
// exports
EMBED_INLINE void check_read_file(const SconsCheckCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    const CliBuildLines *lines = args->lines;
    CliBuildFindings *found = args->found;
    CliSconsCheck checked = {.text = text};
    CliSconsCheck *const check = &checked;
    check->lines = lines;
    check->found = found;
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = check->folder))
    {
        EMBED_CALL(check_copy, SconsCheckCtx, .from = args->root, .out = check->folder);
    }
    EMBED_CALL(check_top_folder, SconsCheckCtx, .root = args->root, .path = path, .out = check->top);
    EMBED_CALL(cli_scons_context_each_script_internal.read_scripts, CliSconsContextEachScriptCtx,
               .each_scons_script = check_script, .context = check, .file = args->file);
    check->import = EMBED_NULL;
    check->imports = 0u;
    EMBED_CALL(cli_scons_name_internal.import, CliSconsNameCtx, .each = check_import, .context = check,
               .file = args->file);
    check->imports_max = check->imports;
    check->import = (check->imports_max > 0u)
                        ? g_platform_guard->temporary_buf_alloc(check->imports_max * EMBED_SIZEOF(CliSconsImport),
                                                                g_scons_work_states_owner)
                        : EMBED_NULL;
    if (check->import == EMBED_NULL)
    {
        return;
    }
    check->imports = 0u;
    EMBED_CALL(cli_scons_name_internal.import, CliSconsNameCtx, .each = check_import, .context = check,
               .file = args->file);
    check->exports = 0u;
    check->export_used = 0u;
    EMBED_CALL(cli_scons_context_internal.export, CliSconsContextCtx, .named = check_export, .context = check,
               .file = args->file);
    EMBED_CALL(check_others, SconsCheckCtx, .root = args->root, .path = path, .check = check);
    for (unsigned int at = 0u; at < check->imports; at += 1u)
    {
        const char *const name = text + check->import[at].from;
        const unsigned long long name_size = check->import[at].to - check->import[at].from;
        if (((name_size == 1u) && (name[0] == '*')) || check->import[at].exported)
        {
            continue;
        }
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = found);
        mmgr_line_ch(&msg, '`');
        mmgr_line_put_n(&msg, name, name_size);
        mmgr_line_put(&msg, command_line_message("scons-check.imported-here-no-sconstruct"));
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = found, .message = &msg,
                         .lines = lines, .from = check->import[at].from, .to = check->import[at].to,
                         .severity = CLI_BUILD_WARNING, .code = "scons-import");
    }
    g_platform_guard->buf_release(check->import, g_scons_work_states_owner);
}

void cli_scons_check(const CliSconsTextCtx *args)
{
    SconsFile file = {EMBED_NULL, 0ULL, EMBED_NULL};
    unsigned char *const class_of =
        EMBED_CALL(check_read, SconsCheckCtx, .text = args->text, .size = args->size, .file_out = &file);
    if (class_of != EMBED_NULL)
    {
        EMBED_CALL(check_read_file, SconsCheckCtx, .root = args->root, .path = args->path, .text = args->text,
                   .lines = args->lines, .found = args->found, .file = &file);
    }
    g_platform_guard->buf_release(class_of, g_scons_work_states_owner);
}

// What a name SCons gives goes to: `each`, with `context`
typedef struct
{
    void (*each)(const EachNameSizeCfg *args);
    void *context;
} CliSconsInput;

// a name the file imports passed on
static void check_input_import(const SconsSpanCfg *args)
{
    const CliSconsInput *const supplied = args->context;
    EMBED_CALL(supplied->each, EachNameSizeCfg, .context = supplied->context, .name = args->file->text + args->from,
               .size = args->to - args->from);
}

void cli_scons_free(const CliSconsTextSizeContextCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    void (*each)(const EachNameSizeCfg *) = args->each_callback;
    void *context = args->context;
    for (unsigned int at = 0u; at < 76u; at += 1u)
    {
        EMBED_CALL(each, EachNameSizeCfg, .context = context, .name = s_globals[at],
                   .size = cellul.len(&(CatenaFinitaCfg){.src = s_globals[at], .cap = POOL_BYTES}));
    }
    SconsFile file = {EMBED_NULL, 0ULL, EMBED_NULL};
    unsigned char *const class_of =
        EMBED_CALL(check_read, SconsCheckCtx, .text = text, .size = size, .file_out = &file);
    if (class_of != EMBED_NULL)
    {
        CliSconsInput supplied = {each, context};
        EMBED_CALL(cli_scons_name_internal.import, CliSconsNameCtx, .each = check_input_import, .context = &supplied,
                   .file = &file);
    }
    g_platform_guard->buf_release(class_of, g_scons_work_states_owner);
}

// whether a character goes in an environment's name and its method
static int check_chain_character(const EachLetterCfg *args)
{
    return cli_each_character.build_word_character(args) || (args->character == '.');
}

// the `(` of the call whose arguments end at `end`, the class of each byte read: its byte, or `end` where the cursor
// is in no call's arguments
EMBED_INLINE unsigned long long check_call_open(const SconsCheckCtx *args)
{
    const char *const text = args->file->text;
    long long depth = 0;
    for (unsigned long long index = args->end; index > 0u;)
    {
        index -= 1u;
        if (args->file->class_of[index] != CLI_SCONS_CODE)
        {
            continue;
        }
        const char byte = text[index];
        if ((byte == ')') || (byte == ']') || (byte == '}'))
        {
            depth += 1;
        }
        else if (((byte == '(') || (byte == '[') || (byte == '{')) && (depth > 0))
        {
            depth -= 1;
        }
        else if (byte == '(')
        {
            return index;
        }
        else if ((byte == '[') || (byte == '{'))
        {
            return args->end;
        }
    }
    return args->end;
}

// what completes the word before byte `at` of the file `file`
EMBED_INLINE void check_complete(const SconsCheckCtx *args)
{
    const char *text = args->text;
    unsigned long long at = args->at;
    Completions *items = args->items;
    const unsigned long long token = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg, .text = text,
                                                .at = at, .of = check_chain_character);
    unsigned long long line_start = token;
    line_start =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = text, .at = line_start, .set = "\n");
    const unsigned char last = (at > 0u) ? args->file->class_of[at - 1u] : CLI_SCONS_CODE;
    if (last == CLI_SCONS_STRING)
    {
        unsigned long long opened = token;
        opened = (line_start + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                          .text = text + line_start, .at = opened - line_start, .set = "\"'"));
        opened = line_start + EMBED_CALL(text_size_byte.trimmed_end, TextSizeByteCfg, .text = text + line_start,
                                         .size = opened - line_start);
        if ((opened > line_start) && (text[opened - 1u] == '['))
        {
            EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items, .words = s_variables,
                       .count = 44u, .type = "property",
                       .detail = command_line_message("scons-check.construction-variable"));
        }
        return;
    }
    if (last == CLI_SCONS_COMMENT)
    {
        return;
    }
    if (memor.chr(&(MemoriaCfg){.src = text + token, .val = '.', .bytes = (embed_word)(at - token)}) != EMBED_NULL)
    {
        EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items, .words = s_methods,
                   .count = 52u, .type = "function", .detail = "environment");
        return;
    }
    const unsigned long long open = EMBED_CALL(check_call_open, SconsCheckCtx, .end = token, .file = args->file);
    if (open < token)
    {
        const unsigned long long name_end =
            EMBED_CALL(text_size_byte.trimmed_end, TextSizeByteCfg, .text = text, .size = open);
        const unsigned long long name = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg,
                                                   .text = text, .at = name_end, .of = cli_build_word_character);
        unsigned long long since = token;
        since = (open + 1u +
                 EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = text + open + 1u,
                            .at = since - open + 1u, .set = ","));
        const int blank = (EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text + since,
                                      .size = token - since) == token - since);
        for (unsigned int one = 0u; blank && (one < 16u); one += 1u)
        {
            if ((cellul.len(&(CatenaFinitaCfg){.src = s_setters[one], .cap = POOL_BYTES}) == name_end - name) &&
                (memor.cmp(&(MemoriaCfg){
                     .src = s_setters[one], .other = text + name, .bytes = (embed_word)(name_end - name)}) == 0))
            {
                EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items,
                           .words = s_variables, .count = 44u, .type = "property",
                           .detail = command_line_message("scons-check.construction-variable"));
            }
        }
    }
    for (unsigned int one = 0u; one < 76u; one += 1u)
    {
        const char *const global = s_globals[one];
        int upper = 1;
        upper =
            EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = global, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = global, .cap = POOL_BYTES}), .classes = TEXT_UPPER,
                       .set = "_") == cellul.len(&(CatenaFinitaCfg){.src = global, .cap = POOL_BYTES});
        (void)EMBED_CALL(edits_items.completion_append, EditsItemsCfg, .items = items, .label = global,
                         .label_size = cellul.len(&(CatenaFinitaCfg){.src = global, .cap = POOL_BYTES}),
                         .type = upper ? "constant" : "function", .detail = "SCons", .detail_size = 5u,
                         .insert = global,
                         .insert_size = cellul.len(&(CatenaFinitaCfg){.src = global, .cap = POOL_BYTES}), .snippet = 0);
    }
}

void cli_scons_complete(const CliSconsTextSizeCtx *args)
{
    SconsFile file = {EMBED_NULL, 0ULL, EMBED_NULL};
    unsigned char *const class_of =
        EMBED_CALL(check_read, SconsCheckCtx, .text = args->text, .size = args->at, .file_out = &file);
    if (class_of != EMBED_NULL)
    {
        EMBED_CALL(check_complete, SconsCheckCtx, .text = args->text, .at = args->at, .items = args->items,
                   .file = &file);
    }
    g_platform_guard->buf_release(class_of, g_scons_work_states_owner);
}
