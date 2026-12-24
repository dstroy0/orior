// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_families.c: the font files of a family found in the system's font folders, and the monospace fonts impero draws
// with
#include "font_families.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line_base.h"

typedef struct
{
    const char *one;
    const char *other;
    char (*folders)[PATH_MAX_LEN];
    unsigned int count;
    const char *name;
    char *found;
    unsigned int *count_pointer;
    const char *base;
    const char *under;
} FamiliesCtx;

// Each file found under a folder, to a depth, whose name is `name` in ASCII's either case
typedef struct
{
    const char *name;
    char *found;
    const char *folder;
    unsigned int depth;
} CliFontWalk;

EMBED_INLINE int cli_same_name(const FamiliesCtx *args)
{
    const char *other = args->other;
    return cellul.eq(&(CatenaFinitaCfg){.src = args->one, .other = other, .cap = POOL_BYTES, .ci = 1});
}

static void cli_walk_each(const EachNameIsFolderCfg *args)
{
    void *context = args->context;
    CliFontWalk *const walk = (CliFontWalk *)context;
    if (walk->found[0] != '\0')
    {
        return;
    }
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, walk->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return;
    }
    if (args->is_folder && (walk->depth > 1u))
    {
        CliFontWalk inner = {walk->name, walk->found, path, walk->depth - 1u};
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path, .each = cli_walk_each,
                   .context_bytess = &inner);
    }
    else if (!args->is_folder && EMBED_CALL(cli_same_name, FamiliesCtx, .one = args->name, .other = walk->name))
    {
        memor.cpy(&(MemoriaCfg){.dst = walk->found,
                                .src = path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
    }
}

// The font file `name` found in the folders: in one of them. Where the system nests its fonts, the search goes under
// one to a depth of four. A Linux distribution puts each font in a folder of its own under the fonts folder
EMBED_INLINE int cli_find(const FamiliesCtx *args)
{
    args->found[0] = '\0';
    if (args->name[0] == '\0')
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        VerbaLinea line = {args->found, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, args->folders[at]);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, args->name);
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->found))
        {
            return 1;
        }
        args->found[0] = '\0';
        if (system_facts()->fonts_nested)
        {
            CliFontWalk walk = {args->name, args->found, args->folders[at], 4u};
            EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folders[at],
                       .each = cli_walk_each, .context_bytess = &walk);
            if (args->found[0] != '\0')
            {
                return 1;
            }
        }
    }
    return 0;
}

// a folder put after the folders looked in, `under` after `base`
EMBED_INLINE void cli_folder(const FamiliesCtx *args)
{
    unsigned int *count = args->count_pointer;
    VerbaLinea line = {args->folders[*count], PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->base);
    mmgr_line_put(&line, args->under);
    *count += (mmgr_line_finish(&line) != 0ULL) ? 1u : 0u;
}

// the folders that the system saves its fonts in, into `folders`, which has room for four. The call returns their count
EMBED_INLINE unsigned int cli_font_folders(const FamiliesCtx *args)
{
    unsigned int count = 0u;
    char named[PATH_MAX_LEN];
    for (unsigned int at = 0u; (at < system_facts()->font_folder_count) && (count < 4u); at += 1u)
    {
        // a folder under a variable's folder, where the system sets the variable, or a folder named whole
        const SystemFolder *const folder = &system_facts()->font_folders[at];
        if (folder->variable == NULL)
        {
            EMBED_CALL(cli_folder, FamiliesCtx, .folders = args->folders, .count_pointer = &count, .base = folder->path,
                       .under = "");
        }
        else if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = folder->variable,
                            .value_out = named, .capacity = sizeof(named)))
        {
            EMBED_CALL(cli_folder, FamiliesCtx, .folders = args->folders, .count_pointer = &count, .base = named,
                       .under = folder->path);
        }
    }
    return count;
}

void cli_font_find(const CliFontFamiliesCfg *args)
{
    unsigned int count = args->count;
    char folders[4][PATH_MAX_LEN];
    const unsigned int folder_count = EMBED_CALL(cli_font_folders, FamiliesCtx, .folders = folders);
    for (unsigned int face = 0u; face < 4u; face += 1u)
    {
        args->paths[face][0] = '\0';
    }
    for (unsigned int family = 0u; family < count; family += 1u)
    {
        if (EMBED_CALL(cli_find, FamiliesCtx, .folders = folders, .count = folder_count,
                       .name = args->families[family][0], .found = args->paths[0]))
        {
            for (unsigned int face = 1u; face < 4u; face += 1u)
            {
                EMBED_CALL(cli_find, FamiliesCtx, .folders = folders, .count = folder_count,
                           .name = args->families[family][face], .found = args->paths[face]);
            }
            return;
        }
    }
}

void cli_font_monospace(const CliFontFamiliesCfg *args)
{
    static const char *const s_families[8][4] = {
        {"IBMPlexMono-Regular.ttf", "IBMPlexMono-Bold.ttf", "IBMPlexMono-Italic.ttf", "IBMPlexMono-BoldItalic.ttf"},
        {"consola.ttf", "consolab.ttf", "consolai.ttf", "consolaz.ttf"},
        {"CascadiaMono.ttf", "", "", ""},
        {"DejaVuSansMono.ttf", "DejaVuSansMono-Bold.ttf", "DejaVuSansMono-Oblique.ttf",
         "DejaVuSansMono-BoldOblique.ttf"},
        {"LiberationMono-Regular.ttf", "LiberationMono-Bold.ttf", "LiberationMono-Italic.ttf",
         "LiberationMono-BoldItalic.ttf"},
        {"Menlo.ttc", "", "", ""},
        {"cour.ttf", "courbd.ttf", "couri.ttf", "courbi.ttf"},
        {"Courier New.ttf", "Courier New Bold.ttf", "Courier New Italic.ttf", "Courier New Bold Italic.ttf"}};
    EMBED_CALL(cli_font_families.find, CliFontFamiliesCfg, .families = s_families, .count = 8u, .paths = args->paths);
}

void cli_font_symbol(const CliFontFamiliesCfg *args)
{
    static const char *const s_families[3][4] = {
        {"seguisym.ttf", "", "", ""}, {"DejaVuSans.ttf", "", "", ""}, {"NotoSansSymbols2-Regular.ttf", "", "", ""}};
    EMBED_CALL(cli_font_families.find, CliFontFamiliesCfg, .families = s_families, .count = 3u, .paths = args->paths);
}

void cli_font_sans(const CliFontFamiliesCfg *args)
{
    static const char *const s_families[6][4] = {
        {"segoeui.ttf", "segoeuib.ttf", "segoeuii.ttf", "segoeuiz.ttf"},
        {"DejaVuSans.ttf", "DejaVuSans-Bold.ttf", "DejaVuSans-Oblique.ttf", "DejaVuSans-BoldOblique.ttf"},
        {"NotoSans-Regular.ttf", "NotoSans-Bold.ttf", "NotoSans-Italic.ttf", "NotoSans-BoldItalic.ttf"},
        {"LiberationSans-Regular.ttf", "LiberationSans-Bold.ttf", "LiberationSans-Italic.ttf",
         "LiberationSans-BoldItalic.ttf"},
        {"Helvetica.ttc", "", "", ""},
        {"arial.ttf", "arialbd.ttf", "ariali.ttf", "arialbi.ttf"}};
    EMBED_CALL(cli_font_families.find, CliFontFamiliesCfg, .families = s_families, .count = 6u, .paths = args->paths);
}
