// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter_specs.c: every kernel that the machine has, each name once, in Jupyter's order. That is the specs in the
// folders that Jupyter stores its data in. Then a kernel for each Python that impero finds that has no spec of its own
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/jupyter/jupyter_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"

#include "../../../../includes/text/text.h"

typedef struct
{
    void *context;
    const KernelSpec *spec;
} CliKernelEachCfg;
// what the call does with each listed spec: 1 to go on, 0 to stop
typedef int (*CliKernelEach)(const CliKernelEachCfg *args);
// the max kernels listed and entries of a kernels folder, and the longest name of an entry. Also the max nodes and
// bytes of a spec read
#define CLI_KERNEL_LISTING 256u
#define CLI_KERNEL_ENTRIES 1024u
#define CLI_KERNEL_ENTRY 256u
#define CLI_KERNEL_SPEC_NODES 4096u
#define CLI_KERNEL_SPEC_TEXT (1u << 18u)

// What a listing of the specs reads into: the folders and Pythons, and the names and first words of the listed specs.
// Also a kernels folder's entries, a spec read, and the spec made
typedef struct
{
    char folders[KERNEL_FOLDERS][PATH_MAX_LEN];
    char pythons[KERNEL_PYTHONS][PATH_MAX_LEN];
    char (*names)[CLI_KERNEL_ENTRY];
    char (*programs)[PATH_MAX_LEN];
    unsigned int list_entries;
    char entries[CLI_KERNEL_ENTRIES][CLI_KERNEL_ENTRY];
    unsigned int entry_count;
    JsonTreeJsonNode nodes[CLI_KERNEL_SPEC_NODES];
    CfgJsonToken tokens[CLI_KERNEL_SPEC_NODES];
    char text[CLI_KERNEL_SPEC_TEXT];
    Json json;
    KernelSpec spec;
} CliKernelListing;

const char *jupyter_kernel_text(const JupyterSpecCtx *args)
{
    return (args->at == KERNEL_NONE) ? "" : args->spec->text + args->at;
}

typedef struct
{
    KernelSpec *spec;
    const char *text;
    unsigned long long length;
    unsigned int object;
    const char *name;
    const char *fallback;
    unsigned int *at;
    unsigned int root;
    const char *folder;
    CliKernelEach each;
    void *context;
    const char *data;
    unsigned int pythons;
    int has_environment;
    CliKernelListing *listing;
} JupyterSpecsCtx;
// `length` bytes put in the spec's texts: their place, KERNEL_NONE where they do not fit
EMBED_INLINE unsigned int jupyter_append(const JupyterSpecsCtx *args)
{
    // Each caller measures its text up to its first NUL, and the JSON reader refuses a \u0000. No text here holds a
    // NUL, and the check keeps a spec's texts whole for a caller that would pass one
    if ((args->spec->used + args->length + 1ULL > KERNEL_TEXT) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (memor.chr(&(MemoriaCfg){.src = args->text, .val = '\0', .bytes = args->length}) != EMBED_NULL))
    {
        args->spec->full = 1;
        return KERNEL_NONE;
    }
    const unsigned int at = args->spec->used;
    memor.cpy(&(MemoriaCfg){.dst = args->spec->text + at, .src = args->text, .bytes = args->length});
    args->spec->text[at + args->length] = '\0';
    args->spec->used += (unsigned int)args->length + 1u;
    return at;
}

// an entry of a kernels folder recorded
static void jupyter_entry(const EachNameIsFolderCfg *args)
{
    // Explicit cast reads the context as the listing of the walk
    CliKernelListing *const listing = (CliKernelListing *)args->context;
    if ((listing->entry_count < CLI_KERNEL_ENTRIES) &&
        (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) < CLI_KERNEL_ENTRY))
    {
        memor.cpy(&(MemoriaCfg){.dst = listing->entries[listing->entry_count],
                                .src = args->name,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1u});
        listing->entry_count += 1u;
    }
}

static int jupyter_entry_order(const void *left, const void *right)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = (const char *)left,
                      .other_pointer = (const char *)right);
}

// a string member of a spec read into the spec: 1, or 0 where it is no string, or absent with no `fallback`
EMBED_INLINE int jupyter_member(const JupyterSpecsCtx *args)
{
    unsigned int object = args->object;
    const char *name = args->name;
    unsigned int *at = args->at;
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                           .json_read = &args->listing->json, .object = object, .name = name);
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = &args->listing->json, .node = member, .length_pointer = &length);
    if ((member == JSON_NONE) && (args->fallback != EMBED_NULL))
    {
        *at = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = args->spec,
                         .text = args->fallback,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = args->fallback, .cap = POOL_BYTES}));
        return *at != KERNEL_NONE;
    }
    if (text == EMBED_NULL)
    {
        return 0;
    }
    *at = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = args->spec, .text = text,
                     .length = length);
    return *at != KERNEL_NONE;
}

// the spec that a kernel.json specifies, its name `name` and its folder `folder`, read into the listing's spec. 1, or 0
// where it is not one, as serde reads a Spec
EMBED_INLINE int jupyter_spec_read(const JupyterSpecsCtx *args)
{
    const char *name = args->name;
    const char *folder = args->folder;
    KernelSpec *const spec = &args->listing->spec;
    memor.set(&(MemoriaCfg){.dst = spec, .val = 0, .bytes = EMBED_SIZEOF(*spec)});
    spec->name = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = name,
                            .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->listing->json,
                    .node = args->root, .type = CFG_JSON_OBJECT) ||
        !EMBED_CALL(jupyter_member, JupyterSpecsCtx, .listing = args->listing, .object = args->root,
                    .name = "display_name", .fallback = EMBED_NULL, .at = &spec->display_name, .spec = spec) ||
        !EMBED_CALL(jupyter_member, JupyterSpecsCtx, .listing = args->listing, .object = args->root, .name = "language",
                    .fallback = EMBED_NULL, .at = &spec->language, .spec = spec) ||
        !EMBED_CALL(jupyter_member, JupyterSpecsCtx, .listing = args->listing, .object = args->root,
                    .name = "interrupt_mode", .fallback = "", .at = &spec->interrupt_mode, .spec = spec) ||
        !EMBED_CALL(jupyter_member, JupyterSpecsCtx, .listing = args->listing, .object = args->root, .name = "folder",
                    .fallback = "", .at = &spec->folder, .spec = spec))
    {
        return 0;
    }
    const unsigned int argv = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                         .json_read = &args->listing->json, .object = args->root, .name = "argv");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->listing->json, .node = argv,
                    .type = CFG_JSON_ARRAY))
    {
        return 0;
    }
    for (unsigned int index = 0u;
         EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &args->listing->json,
                    .array = argv, .index = index) != JSON_NONE;
         index += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const word_text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->listing->json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                          .json_read = &args->listing->json, .array = argv, .index = index),
                       .length_pointer = &length);
        if ((word_text == EMBED_NULL) || (spec->argv_count == KERNEL_WORDS))
        {
            return 0;
        }
        spec->argv[spec->argv_count] = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing,
                                                  .spec = spec, .text = word_text, .length = length);
        spec->argv_count += 1u;
    }
    const unsigned int env = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                        .json_read = &args->listing->json, .object = args->root, .name = "env");
    if ((env != JSON_NONE) && !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                          .json_read = &args->listing->json, .node = env, .type = CFG_JSON_OBJECT))
    {
        return 0;
    }
    for (unsigned int member = (env != JSON_NONE) ? args->listing->json.node[env].first : JSON_NONE;
         member != JSON_NONE; member = args->listing->json.node[member].next)
    {
        unsigned long long length = 0ULL;
        const char *const value =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->listing->json,
                       .node = member, .length_pointer = &length);
        if ((value == EMBED_NULL) || (spec->env_count == KERNEL_SETTINGS))
        {
            return 0;
        }
        const char *const key = args->listing->json.text + args->listing->json.node[member].key;
        spec->env_name[spec->env_count] =
            EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = key,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}));
        spec->env_value[spec->env_count] = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing,
                                                      .spec = spec, .text = value, .length = length);
        spec->env_count += 1u;
    }
    const unsigned int install = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                            .json_read = &args->listing->json, .object = args->root, .name = "install");
    spec->install = KERNEL_NONE;
    if ((install != JSON_NONE) &&
        !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->listing->json,
                    .node = install, .type = CFG_JSON_NULL) &&
        !EMBED_CALL(jupyter_member, JupyterSpecsCtx, .listing = args->listing, .object = args->root, .name = "install",
                    .fallback = EMBED_NULL, .at = &spec->install, .spec = spec))
    {
        return 0;
    }
    spec->folder = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = folder,
                              .length = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}));
    return !spec->full;
}

// the spec listed: its name and first word recorded, and passed on: 1 to go on, 0 to stop
EMBED_INLINE int jupyter_list(const JupyterSpecsCtx *args)
{
    if (args->listing->list_entries < CLI_KERNEL_LISTING)
    {
        VerbaLinea name = {args->listing->names[args->listing->list_entries], CLI_KERNEL_ENTRY, 0ULL};
        mmgr_line_put(&name, EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = &args->listing->spec,
                                        .at = args->listing->spec.name));
        mmgr_line_finish(&name);
        VerbaLinea program = {args->listing->programs[args->listing->list_entries], PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&program, (args->listing->spec.argv_count > 0u)
                                    ? EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx,
                                                 .spec = &args->listing->spec, .at = args->listing->spec.argv[0])
                                    : "");
        mmgr_line_finish(&program);
        args->listing->list_entries += 1u;
    }
    return EMBED_CALL(args->each, CliKernelEachCfg, .context = args->context, .spec = &args->listing->spec);
}

// the specs of one folder of Jupyter's data, in the order of their folders' names, each passed on: 1 to go on, 0 to
// stop
EMBED_INLINE int jupyter_folder_specs(const JupyterSpecsCtx *args)
{
    char kernels[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->data, .relative = "kernels", .joined = kernels);
    args->listing->entry_count = 0u;
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = kernels,
                     .each = jupyter_entry, .context_bytess = args->listing);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = args->listing->entries, .count = args->listing->entry_count,
               .size = CLI_KERNEL_ENTRY, .order = jupyter_entry_order);
    for (unsigned int entry = 0u; entry < args->listing->entry_count; entry += 1u)
    {
        const char *const name = args->listing->entries[entry];
        int seen = 0;
        for (unsigned int one = 0u; (one < args->listing->list_entries) && !seen; one += 1u)
        {
            seen = (cellul.eq(&(CatenaFinitaCfg){.src = args->listing->names[one], .other = name, .cap = POOL_BYTES}));
        }
        char folder[PATH_MAX_LEN];
        char file[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = kernels, .relative = name, .joined = folder);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "kernel.json", .joined = file);
        unsigned long long size = 0ULL;
        const unsigned char *const bytes = seen ? EMBED_NULL
                                                : EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = file,
                                                             .size_pointer = &size, .owner = g_notebook_owner);
        if (bytes == EMBED_NULL)
        {
            continue;
        }
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &args->listing->json,
                   .node_json_node_pointer = args->listing->nodes, .nodes_max = CLI_KERNEL_SPEC_NODES,
                   .text_out = args->listing->text, .text_max = CLI_KERNEL_SPEC_TEXT);
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
        // the call reads a spec as a text, which is UTF-8 whole
        const unsigned int root =
            EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)bytes, .size = size)
                ? EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg,
                             .json = &args->listing->json, .text = (const char *)bytes, .size = size,
                             .tokens = args->listing->tokens, .tokens_max = CLI_KERNEL_SPEC_NODES, .err_msg = &unread)
                : JSON_NONE;
        const int read = (root != JSON_NONE) && EMBED_CALL(jupyter_spec_read, JupyterSpecsCtx, .listing = args->listing,
                                                           .root = root, .name = name, .folder = folder);
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_notebook_owner);
        if (read && !jupyter_list(args))
        {
            return 0;
        }
    }
    return 1;
}

// a kernel for each Python found that no spec listed runs, each passed on
EMBED_INLINE void jupyter_python_specs(const JupyterSpecsCtx *args)
{
    for (unsigned int index = 0u; index < args->pythons; index += 1u)
    {
        const char *const python = args->listing->pythons[index];
        KernelSpec *const spec = &args->listing->spec;
        memor.set(&(MemoriaCfg){.dst = spec, .val = 0, .bytes = EMBED_SIZEOF(*spec)});
        char name[32];
        VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
        if ((index == 0u) && args->has_environment)
        {
            mmgr_line_put(&name_line, "python3-tree");
        }
        else
        {
            mmgr_line_put(&name_line, "python3-");
            mmgr_line_decimal(&name_line, index + 1u, 1u);
        }
        mmgr_line_finish(&name_line);
        char displayed[PATH_MAX_LEN + 16u];
        VerbaLinea displayed_line = {displayed, EMBED_SIZEOF(displayed), 0ULL};
        mmgr_line_put(&displayed_line, "Python (");
        mmgr_line_put(&displayed_line, python);
        mmgr_line_put(&displayed_line, ")");
        mmgr_line_finish(&displayed_line);
        static const char *const words[4] = {"-m", "ipykernel_launcher", "-f", "{connection_file}"};
        spec->name = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = name,
                                .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
        spec->display_name =
            EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = displayed,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = displayed, .cap = POOL_BYTES}));
        spec->language = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec,
                                    .text = "python", .length = 6u);
        spec->argv[0] =
            EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = python,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = python, .cap = POOL_BYTES}));
        for (unsigned int word_text = 0u; word_text < 4u; word_text += 1u)
        {
            spec->argv[word_text + 1u] = EMBED_CALL(
                jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = words[word_text],
                .length = cellul.len(&(CatenaFinitaCfg){.src = words[word_text], .cap = POOL_BYTES}));
        }
        spec->argv_count = 5u;
        spec->interrupt_mode = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec,
                                          .text = "signal", .length = 6u);
        spec->folder = EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = "",
                                  .length = 0ULL);
        spec->install = KERNEL_NONE;
        if (!EMBED_CALL(jupyter_internal.kernel_has_ipykernel, JupyterJupyterCtx, .python = python))
        {
            char install[PATH_MAX_LEN + 48u];
            VerbaLinea line = {install, EMBED_SIZEOF(install), 0ULL};
            mmgr_line_ch(&line, '"');
            mmgr_line_put(&line, python);
            mmgr_line_put(&line, "\" -m pip install ipykernel");
            mmgr_line_finish(&line);
            spec->install =
                EMBED_CALL(jupyter_append, JupyterSpecsCtx, .listing = args->listing, .spec = spec, .text = install,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = install, .cap = POOL_BYTES}));
        }
        int runs = 0;
        for (unsigned int one = 0u; (one < args->listing->list_entries) && !runs; one += 1u)
        {
            runs = (cellul.eq(
                &(CatenaFinitaCfg){.src = args->listing->programs[one], .other = python, .cap = POOL_BYTES}));
        }
        if (!runs && !jupyter_list(args))
        {
            return;
        }
    }
}

// every spec the machine has, each passed to `each` in Jupyter's order, with the listing in a cell of the walk
EMBED_INLINE void jupyter_specs_each(const JupyterSpecsCtx *args)
{
    // one cell of the walk: the listing, then the names and the programs of the listed specs
    CliKernelListing *const listing = g_platform_guard->temporary_buf_alloc(
        EMBED_SIZEOF(CliKernelListing) + ((unsigned long long)CLI_KERNEL_LISTING * (CLI_KERNEL_ENTRY + PATH_MAX_LEN)),
        g_notebook_owner);
    if (listing == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = listing, .val = 0, .bytes = EMBED_SIZEOF(*listing)});
    // Explicit casts read the bytes after the listing as the names, then the programs
    listing->names = (char (*)[CLI_KERNEL_ENTRY])(void *)(listing + 1);
    listing->programs = (char (*)[PATH_MAX_LEN])(void *)(listing->names + CLI_KERNEL_LISTING);
    int has_environment = 0;
    const unsigned int pythons = EMBED_CALL(jupyter_pythons_internal.kernel_pythons, JupyterPythonsCtx,
                                            .pythons = listing->pythons, .has_environment = &has_environment);
    const unsigned int folders =
        EMBED_CALL(jupyter_pythons_python_count_internal.kernel_data_folders, JupyterPythonsPythonCountCtx,
                   .pythons_callback = (const char (*)[PATH_MAX_LEN])listing->pythons, .python_count = pythons,
                   .folders = listing->folders);
    int going = 1;
    unsigned int folder = 0u;
    while (going && (folder < folders))
    {
        going = EMBED_CALL(jupyter_folder_specs, JupyterSpecsCtx, .listing = listing, .data = listing->folders[folder],
                           .each = args->each, .context = args->context);
        folder += 1u;
    }
    if (going)
    {
        EMBED_CALL(jupyter_python_specs, JupyterSpecsCtx, .listing = listing, .pythons = pythons,
                   .has_environment = has_environment, .each = args->each, .context = args->context);
    }
    g_platform_guard->buf_release(listing, g_notebook_owner);
}

// a spec written as serde writes one, a comma before it where it is not the first
static int jupyter_spec_write(const CliKernelEachCfg *args)
{
    const KernelSpec *spec = args->spec;
    VerbaLinea *const out = (VerbaLinea *)args->context;
    const char last = (out->at > 0ULL) ? out->out[out->at - 1ULL] : '[';
    mmgr_line_put(out, (last == '[') ? "{\"name\":" : ",{\"name\":");
    const char *const texts[3] = {
        EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->name),
        EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->display_name),
        EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->language)};
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = texts[0],
               .length = cellul.len(&(CatenaFinitaCfg){.src = texts[0], .cap = POOL_BYTES}));
    mmgr_line_put(out, ",\"display_name\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = texts[1],
               .length = cellul.len(&(CatenaFinitaCfg){.src = texts[1], .cap = POOL_BYTES}));
    mmgr_line_put(out, ",\"language\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = texts[2],
               .length = cellul.len(&(CatenaFinitaCfg){.src = texts[2], .cap = POOL_BYTES}));
    mmgr_line_put(out, ",\"argv\":[");
    for (unsigned int word_text = 0u; word_text < spec->argv_count; word_text += 1u)
    {
        const char *const text =
            EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->argv[word_text]);
        mmgr_line_put(out, (word_text > 0u) ? "," : "");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = text,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
    }
    const char *const mode =
        EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->interrupt_mode);
    mmgr_line_put(out, "],\"interrupt_mode\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = mode,
               .length = cellul.len(&(CatenaFinitaCfg){.src = mode, .cap = POOL_BYTES}));
    mmgr_line_put(out, ",\"env\":{");
    unsigned int order[KERNEL_SETTINGS] = {0u};
    for (unsigned int at = 0u; at < spec->env_count; at += 1u)
    {
        // the names in their bytes' order, as a BTreeMap orders them
        unsigned int place = at;
        while ((place > 0u) &&
               (EMBED_CALL(text_size_one.order, TextSizeOneCfg,
                           .one = EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec,
                                             .at = spec->env_name[order[place - 1u]]),
                           .other_pointer = EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec,
                                                       .at = spec->env_name[at])) > 0))
        {
            order[place] = order[place - 1u];
            place -= 1u;
        }
        order[place] = at;
    }
    for (unsigned int at = 0u; at < spec->env_count; at += 1u)
    {
        const char *const name = EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec,
                                            .at = spec->env_name[order[at]]);
        const char *const value = EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec,
                                             .at = spec->env_value[order[at]]);
        mmgr_line_put(out, (at > 0u) ? "," : "");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
        mmgr_line_ch(out, ':');
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = value,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = POOL_BYTES}));
    }
    const char *const folder =
        EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->folder);
    mmgr_line_put(out, "},\"folder\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = folder,
               .length = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}));
    mmgr_line_put(out, ",\"install\":");
    if (spec->install == KERNEL_NONE)
    {
        mmgr_line_put(out, "null");
    }
    else
    {
        const char *const install =
            EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->install);
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = install,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = install, .cap = POOL_BYTES}));
    }
    mmgr_line_ch(out, '}');
    return 1;
}

void jupyter_specs_write(const JupyterOutCfg *args)
{
    mmgr_line_ch(args->out, '[');
    EMBED_CALL(jupyter_specs_each, JupyterSpecsCtx, .each = jupyter_spec_write, .context = args->out);
    mmgr_line_ch(args->out, ']');
}

// The spec sought by name, and where the call puts it
typedef struct
{
    const char *name;
    KernelSpec *spec;
    int found;
} CliKernelNeedle;

static int jupyter_spec_find(const CliKernelEachCfg *args)
{
    const KernelSpec *spec = args->spec;
    CliKernelNeedle *const needle = (CliKernelNeedle *)args->context;
    if (!cellul.eq(&(CatenaFinitaCfg){
            .src = EMBED_CALL(jupyter_spec_internal.kernel_text, JupyterSpecCtx, .spec = spec, .at = spec->name),
            .other = needle->name,
            .cap = POOL_BYTES}))
    {
        return 1;
    }
    memor.cpy(&(MemoriaCfg){.dst = needle->spec, .src = spec, .bytes = EMBED_SIZEOF(*spec)});
    needle->found = 1;
    return 0;
}

int jupyter_spec_by_name(const JupyterNameCfg *args)
{
    CliKernelNeedle needle = {args->name, args->spec, 0};
    EMBED_CALL(jupyter_specs_each, JupyterSpecsCtx, .each = jupyter_spec_find, .context = &needle);
    return needle.found;
}
