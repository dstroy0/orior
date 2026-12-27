// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_families.c: the font files of a family found in the system's font folders, and the monospace fonts the program
// draws with
#include "font_families.h"
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../program/command_line/command_line_base.h"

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
} FontWalk;

EMBED_INLINE int font_same_name(const FamiliesCtx *args)
{
    const char *other = args->other;
    return cellul.eq(&(CatenaFinitaCfg){.src = args->one, .other = other, .cap = POOL_BYTES, .ci = 1});
}

static void font_walk_each(const EachNameIsFolderCfg *args)
{
    void *context = args->context;
    FontWalk *const walk = (FontWalk *)context;
    if (walk->found[0] != '\0')
    {
        return;
    }
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, walk->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return;
    }
    if (args->is_folder && (walk->depth > 1u))
    {
        FontWalk inner = {walk->name, walk->found, path, walk->depth - 1u};
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path, .each = font_walk_each,
                   .context_bytess = &inner);
    }
    else if (!args->is_folder && EMBED_CALL(font_same_name, FamiliesCtx, .one = args->name, .other = walk->name))
    {
        memor.cpy(&(MemoriaCfg){.dst = walk->found,
                                .src = path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
    }
}

// The font file `name` found in the folders: in one of them. Where the system nests its fonts, the search goes under
// one to a depth of four. A Linux distribution puts each font in a folder of its own under the fonts folder
EMBED_INLINE int font_find_family(const FamiliesCtx *args)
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
            FontWalk walk = {args->name, args->found, args->folders[at], 4u};
            EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folders[at],
                       .each = font_walk_each, .context_bytess = &walk);
            if (args->found[0] != '\0')
            {
                return 1;
            }
        }
    }
    return 0;
}

// a folder put after the folders looked in, `under` after `base`
EMBED_INLINE void font_folder_add(const FamiliesCtx *args)
{
    unsigned int *count = args->count_pointer;
    VerbaLinea line = {args->folders[*count], PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->base);
    mmgr_line_put(&line, args->under);
    *count += (mmgr_line_finish(&line) != 0ULL) ? 1u : 0u;
}

// the folders that the system saves its fonts in, into `folders`, which has room for four. The call returns their count
EMBED_INLINE unsigned int font_folders_read(const FamiliesCtx *args)
{
    unsigned int count = 0u;
    char named[PATH_MAX_LEN];
    for (unsigned int at = 0u; (at < system_facts()->font_folder_count) && (count < 4u); at += 1u)
    {
        // a folder under a variable's folder, where the system sets the variable, or a folder named whole
        const SystemFolder *const folder = &system_facts()->font_folders[at];
        if (folder->variable == EMBED_NULL)
        {
            EMBED_CALL(font_folder_add, FamiliesCtx, .folders = args->folders, .count_pointer = &count,
                       .base = folder->path, .under = "");
        }
        else if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = folder->variable,
                            .value_out = named, .capacity = EMBED_SIZEOF(named)))
        {
            EMBED_CALL(font_folder_add, FamiliesCtx, .folders = args->folders, .count_pointer = &count, .base = named,
                       .under = folder->path);
        }
    }
    return count;
}

void font_find(const FontFamiliesCfg *args)
{
    unsigned int count = args->count;
    char folders[4][PATH_MAX_LEN];
    const unsigned int folder_count = EMBED_CALL(font_folders_read, FamiliesCtx, .folders = folders);
    for (unsigned int face = 0u; face < 4u; face += 1u)
    {
        args->paths[face][0] = '\0';
    }
    for (unsigned int family = 0u; family < count; family += 1u)
    {
        if (EMBED_CALL(font_find_family, FamiliesCtx, .folders = folders, .count = folder_count,
                       .name = args->families[family][0], .found = args->paths[0]))
        {
            for (unsigned int face = 1u; face < 4u; face += 1u)
            {
                EMBED_CALL(font_find_family, FamiliesCtx, .folders = folders, .count = folder_count,
                           .name = args->families[family][face], .found = args->paths[face]);
            }
            return;
        }
    }
}

void font_monospace(const FontFamiliesCfg *args)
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
    EMBED_CALL(font_families.find, FontFamiliesCfg, .families = s_families, .count = 8u, .paths = args->paths);
}

void font_symbol(const FontFamiliesCfg *args)
{
    static const char *const s_families[3][4] = {
        {"seguisym.ttf", "", "", ""}, {"DejaVuSans.ttf", "", "", ""}, {"NotoSansSymbols2-Regular.ttf", "", "", ""}};
    EMBED_CALL(font_families.find, FontFamiliesCfg, .families = s_families, .count = 3u, .paths = args->paths);
}

void font_sans(const FontFamiliesCfg *args)
{
    static const char *const s_families[6][4] = {
        {"segoeui.ttf", "segoeuib.ttf", "segoeuii.ttf", "segoeuiz.ttf"},
        {"DejaVuSans.ttf", "DejaVuSans-Bold.ttf", "DejaVuSans-Oblique.ttf", "DejaVuSans-BoldOblique.ttf"},
        {"NotoSans-Regular.ttf", "NotoSans-Bold.ttf", "NotoSans-Italic.ttf", "NotoSans-BoldItalic.ttf"},
        {"LiberationSans-Regular.ttf", "LiberationSans-Bold.ttf", "LiberationSans-Italic.ttf",
         "LiberationSans-BoldItalic.ttf"},
        {"Helvetica.ttc", "", "", ""},
        {"arial.ttf", "arialbd.ttf", "ariali.ttf", "arialbi.ttf"}};
    EMBED_CALL(font_families.find, FontFamiliesCfg, .families = s_families, .count = 6u, .paths = args->paths);
}
