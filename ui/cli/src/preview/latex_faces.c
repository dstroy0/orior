// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_faces.c: the LaTeX preview's font files, as the plugin of the text names them, each read whole once.
// cli_raster.c gives the shape of the read. The file's bytes go in a cell of its size and the slack. The ranges of its
// cmap go in a cell of their own. A file past FONT_BYTES goes unread.
//
// The stamp of the plugin's fonts gives the shape of the choice, as the stamp of a grammar gives it in
// plugins_grammar.c. Each layout stamps the rows of the fonts and the folder of the plugin. A stamp that changed finds
// the paths again and lets go of the files read
#include "latex_faces.h"
#include "../../../../includes/command_line/command_line_base_calls.h"
#include "latex_internal.h"

#include "preview.h"

#include "../print/font_families.h"

// One file: whether the call looked for its path, the path, and its bytes and their count. Then the ranges of its
// cmap, and the font read from them. Then the character of each glyph, 0 for a glyph that the cmap does not reach.
// `has` is 1 where the read succeeded
typedef struct
{
    int looked;
    char path[PATH_MAX_LEN];
    const unsigned char *data;
    unsigned long long size;
    unsigned int (*ranges)[3];
    Font font;
    unsigned int *characters;
    int has;
    int read;
} LatexFile;

static LatexFile s_files[LATEX_FILES];

// The kinds of face, each the table of the plugin's fonts that names its families. Their order is that of the files:
// the sans, the monospace, the serif and the math face
static const char *const s_kinds[4] = {"fonts.sans", "fonts.mono", "fonts.serif", "fonts.math"};

// The choice: the stamp of the rows and the folder of its plugin, whether a layout made it, and how many times it
// changed
static unsigned long long s_stamp;
static int s_chosen;
static unsigned int s_changes;

// One walk of the rows of a kind. It holds the folder of the plugin, the first file of the kind and its count of
// styles. Then whether the walk found a family of the kind, and the stamp of the rows so far
typedef struct
{
    const char *folder;
    unsigned int first;
    unsigned int styles;
    int found;
    unsigned long long stamp;
} FacesWalk;

// the stamp of `stamp` carried over `count` bytes of `text`, as plugins_grammar.c stamps a grammar
static unsigned long long faces_stamped(unsigned long long stamp, const char *text, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        stamp = (stamp ^ (unsigned char)text[at]) * 0x100000001b3ULL;
    }
    return stamp;
}

// each name of the row carried into the stamp of the walk, a zero after each
static void faces_row_stamped(const LatexRow *row, void *context)
{
    FacesWalk *const walk = (FacesWalk *)context;
    for (unsigned int at = 0u; at < LATEX_ROW_TEXTS; at += 1u)
    {
        walk->stamp = faces_stamped(walk->stamp, row->text[at], row->length[at]);
        walk->stamp = faces_stamped(walk->stamp, "", 1ULL);
    }
}

// 1 where `path` names a file
static int faces_file_is(const char *path)
{
    unsigned long long size = 0ULL;
    return (path[0] != '\0') &&
           EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &size);
}

// `name` after `folder` and a slash into `path_out` of PATH_MAX_LEN: 1 where the file is there
static int faces_under(const char *folder, const char *name, char *path_out)
{
    path_out[0] = '\0';
    if ((folder == NULL) || (folder[0] == '\0'))
    {
        return 0;
    }
    VerbaLinea line = {path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    if ((mmgr_line_finish(&line) == 0ULL) || !faces_file_is(path_out))
    {
        path_out[0] = '\0';
        return 0;
    }
    return 1;
}

// The path of the file that `length` bytes of `text` name into `path_out` of PATH_MAX_LEN: 1, or 0 and empty where
// no file is there. A name with a slash is a path: whole where it starts at a root or a drive. Else it is from the
// folder of the plugin, then from the tree's top. Any other name is a file in the folder of the plugin, or in the
// system's font folders
static int faces_named(const char *folder, const char *text, unsigned int length, char *path_out)
{
    path_out[0] = '\0';
    char name[PATH_MAX_LEN];
    if ((length == 0u) || (length >= sizeof(name)))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = name, .src = text, .bytes = length});
    name[length] = '\0';
    // a name of fewer than PATH_MAX_LEN bytes. Its span is thus inside a word
    const unsigned int slash =
        (unsigned int)cellul.span_not(&(CatenaFinitaCfg){.src = name, .cap = length, .other = "/\\"});
    if (slash >= length)
    {
        if (faces_under(folder, name, path_out))
        {
            return 1;
        }
        const char *const family[1][4] = {{name, "", "", ""}};
        char paths[4][PATH_MAX_LEN];
        EMBED_CALL(cli_font_families.find, CliFontFamiliesCfg, .families = family, .count = 1u, .paths = paths);
        memor.cpy(&(MemoriaCfg){.dst = path_out, .src = paths[0], .bytes = PATH_MAX_LEN});
        return path_out[0] != '\0';
    }
    if ((slash == 0u) || ((length > 1u) && (name[1] == ':')))
    {
        memor.cpy(&(MemoriaCfg){.dst = path_out, .src = name, .bytes = length + 1u});
    }
    else if (!faces_under(folder, name, path_out))
    {
        char tree[PATH_MAX_LEN];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = tree))
        {
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = tree, .err_msg = &err_msg, .relative = name,
                       .joined = path_out);
        }
    }
    if (!faces_file_is(path_out))
    {
        path_out[0] = '\0';
        return 0;
    }
    return 1;
}

// The row's family taken for the kind of the walk, where no family before it was. Its regular file must be there. A
// style whose file is not there keeps an empty path
static void faces_row_found(const LatexRow *row, void *context)
{
    FacesWalk *const walk = (FacesWalk *)context;
    if (walk->found || !faces_named(walk->folder, row->text[0], row->length[0], s_files[walk->first].path))
    {
        return;
    }
    walk->found = 1;
    for (unsigned int style = 1u; style < walk->styles; style += 1u)
    {
        (void)faces_named(walk->folder, row->text[style], row->length[style], s_files[walk->first + style].path);
    }
}

// The paths of each kind found, first among the plugin's families. A kind that the plugin names none of takes the
// system's own. Those are the sans and the monospace that the window finds, and the math face of the tree. A serif
// that no family gives falls back to the sans when a caller asks for the file. A family of `named` comes first. The
// symbol face is the system's, and no plugin names it
static void faces_paths_found(const char *folder, const LatexFaceNames *named)
{
    char symbol[4][PATH_MAX_LEN];
    EMBED_CALL(cli_font_families.symbol, CliFontFamiliesCfg, .paths = symbol);
    memor.cpy(&(MemoriaCfg){.dst = s_files[LATEX_FILE_SYMBOL].path, .src = symbol[0], .bytes = sizeof(symbol[0])});
    s_files[LATEX_FILE_SYMBOL].looked = 1;
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        FacesWalk walk = {folder, kind * 4u, (kind == 3u) ? 1u : 4u, 0, 0ULL};
        for (unsigned int style = 0u; style < walk.styles; style += 1u)
        {
            s_files[walk.first + style].path[0] = '\0';
            s_files[walk.first + style].looked = 1;
        }
        for (unsigned int style = 0u; (named != NULL) && (kind < LATEX_FACE_KINDS) && (style < 4u); style += 1u)
        {
            const char *const name = named->name[kind][style];
            const unsigned int length =
                (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_FACE_NAME});
            const int there = ((style == 0u) || walk.found) &&
                              faces_named(folder, name, length, s_files[walk.first + style].path);
            walk.found = walk.found || there;
        }
        (void)latex_rows_read(&(LatexRowsCfg){.table = s_kinds[kind], .each = faces_row_found, .context = &walk});
        if (walk.found || (kind == 2u))
        {
            continue;
        }
        char paths[4][PATH_MAX_LEN];
        if (kind == 3u)
        {
            (void)faces_named(NULL, LATEX_MATH_FACE_PATH, sizeof(LATEX_MATH_FACE_PATH) - 1u, paths[0]);
        }
        else if (kind == 0u)
        {
            EMBED_CALL(cli_font_families.sans, CliFontFamiliesCfg, .paths = paths);
        }
        else
        {
            EMBED_CALL(cli_font_families.monospace, CliFontFamiliesCfg, .paths = paths);
        }
        for (unsigned int style = 0u; style < walk.styles; style += 1u)
        {
            memor.cpy(
                &(MemoriaCfg){.dst = s_files[walk.first + style].path, .src = paths[style], .bytes = sizeof(paths[0])});
        }
    }
}

// the paths of the files found, where no layout chose them yet: the system's own
static void faces_paths(unsigned int file)
{
    if (!s_files[file].looked)
    {
        faces_paths_found(NULL, NULL);
    }
}

// each file read let go, its path and its read forgotten
static void faces_released(void)
{
    for (unsigned int file = 0u; file < LATEX_FILES; file += 1u)
    {
        LatexFile *const one = &s_files[file];
        g_platform_guard->buf_release(one->characters, g_preview_owner);
        g_platform_guard->buf_release(one->ranges, g_preview_owner);
        g_platform_guard->buf_release((void *)one->data, g_preview_owner);
        *one = (LatexFile){0};
    }
}

void latex_faces_chosen(const LatexFaceNames *named)
{
    char folder[PATH_MAX_LEN];
    (void)latex_plugin_folder(folder);
    FacesWalk walk = {folder, 0u, 0u, 0, 0xcbf29ce484222325ULL};
    walk.stamp =
        faces_stamped(walk.stamp, folder, cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = sizeof(folder)}));
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        walk.stamp = faces_stamped(walk.stamp, s_kinds[kind],
                                   1ULL + cellul.len(&(CatenaFinitaCfg){.src = s_kinds[kind], .cap = LATEX_NAME}));
        (void)latex_rows_read(&(LatexRowsCfg){.table = s_kinds[kind], .each = faces_row_stamped, .context = &walk});
    }
    for (unsigned int kind = 0u; kind < LATEX_FACE_KINDS; kind += 1u)
    {
        for (unsigned int style = 0u; style < 4u; style += 1u)
        {
            const char *const name = named->name[kind][style];
            walk.stamp = faces_stamped(
                walk.stamp, name,
                1ULL + cellul.len(&(CatenaFinitaCfg){.src = name, .cap = LATEX_FACE_NAME - 1u}));
        }
    }
    if (s_chosen && (walk.stamp == s_stamp))
    {
        return;
    }
    faces_released();
    faces_paths_found(folder, named);
    s_stamp = walk.stamp;
    s_chosen = 1;
    s_changes += 1u;
}

void latex_faces_of(const char *plugin)
{
    static const LatexFaceNames s_none;
    // the plugin of the last text comes back after the choice
    const char *const before = g_cli_latex.plugin;
    g_cli_latex.plugin = plugin;
    latex_faces_chosen(&s_none);
    g_cli_latex.plugin = before;
}

unsigned int latex_faces_changes(void)
{
    return s_changes;
}

const char *latex_file_path(unsigned int file)
{
    if (file >= LATEX_FILES)
    {
        return "";
    }
    faces_paths(file);
    return s_files[file].path;
}

// The character of each glyph of the file `one`, from the ranges of its cmap, in a cell taken at its count of
// glyphs. A glyph that two characters reach keeps the first. The program keeps it with the file. A ligature and an old
// style figure come back from GSUB as glyphs, and the layout places characters
static void faces_characters(LatexFile *one)
{
    const Font *const font = &one->font;
    if (!one->has || (font->glyphs == 0u))
    {
        return;
    }
    unsigned int *const characters =
        g_platform_guard->persistent_buf_alloc(font->glyphs * sizeof(unsigned int), g_preview_owner);
    if (characters == NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = characters, .val = 0, .bytes = font->glyphs * sizeof(unsigned int)});
    for (unsigned int range = 0u; range < font->ranges; range += 1u)
    {
        const unsigned int first = font->range[range][0];
        const unsigned int last = font->range[range][1];
        for (unsigned int code = first; (code <= last) && (code >= first); code += 1u)
        {
            const unsigned int glyph = (font->range[range][2] + (code - first)) & 0xffffu;
            if ((glyph < font->glyphs) && (characters[glyph] == 0u))
            {
                characters[glyph] = code;
            }
        }
    }
    one->characters = characters;
}

// The file `file` read whole, where the call did not read it before. The program keeps it on the persistent tier: each
// layout and each PDF of the program reads from it, and no call holds its lifetime
static void faces_read(unsigned int file)
{
    LatexFile *const one = &s_files[file];
    if (one->read)
    {
        return;
    }
    one->read = 1;
    faces_paths(file);
    unsigned long long size = 0ULL;
    unsigned char *data =
        ((one->path[0] != '\0') &&
         EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = one->path, .size_pointer = &size) &&
         (size <= FONT_BYTES))
            ? g_platform_guard->persistent_buf_alloc(size + FILE_SLACK, g_preview_owner)
            : NULL;
    if ((data == NULL) || !EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = one->path, .from = 0ULL,
                                      .bytes_bytes = data, .count_u64 = size, .got = &size))
    {
        g_platform_guard->buf_release(data, g_preview_owner);
        return;
    }
    memor.set(&(MemoriaCfg){.dst = data + size, .val = 0, .bytes = FILE_SLACK});
    unsigned int (*const ranges)[3] =
        g_platform_guard->persistent_buf_alloc(FONT_RANGES * sizeof(unsigned int[3]), g_preview_owner);
    if (ranges == NULL)
    {
        g_platform_guard->buf_release(data, g_preview_owner);
        return;
    }
    one->data = data;
    one->size = size;
    one->ranges = ranges;
    one->has =
        EMBED_CALL(font_data.read, FontDataCfg, .font_out = &one->font, .data = data, .size = size, .ranges = ranges);
    faces_characters(one);
}

// 1 where the file `file` holds a font
static int faces_has(unsigned int file)
{
    if (file >= LATEX_FILES)
    {
        return 0;
    }
    faces_read(file);
    return s_files[file].has;
}

unsigned int latex_file_of(unsigned int face, unsigned int flags)
{
    if (face == CLI_PREVIEW_FACE_MATH)
    {
        return faces_has(LATEX_FILE_MATH) ? LATEX_FILE_MATH : LATEX_FILES;
    }
    if (face == CLI_PREVIEW_FACE_SYMBOL)
    {
        return faces_has(LATEX_FILE_SYMBOL) ? LATEX_FILE_SYMBOL : LATEX_FILES;
    }
    const unsigned int first = (face == CLI_PREVIEW_FACE_CODE)    ? LATEX_FILE_CODE
                               : (face == CLI_PREVIEW_FACE_SERIF) ? LATEX_FILE_SERIF
                                                                  : LATEX_FILE_SANS;
    const unsigned int style =
        (((flags & CLI_PREVIEW_BOLD) != 0u) ? 1u : 0u) + (((flags & CLI_PREVIEW_ITALIC) != 0u) ? 2u : 0u);
    if (faces_has(first + style))
    {
        return first + style;
    }
    // the window's faces fall back so: bold italic to bold, and every style to the regular
    if ((style == 3u) && faces_has(first + 1u))
    {
        return first + 1u;
    }
    if (faces_has(first))
    {
        return first;
    }
    // where the system holds no serif, the window draws the serif's runs in the sans, and the layout measures them so
    return (face == CLI_PREVIEW_FACE_SERIF) ? latex_file_of(CLI_PREVIEW_FACE_SANS, flags) : LATEX_FILES;
}

const Font *latex_file_font(unsigned int file)
{
    return faces_has(file) ? &s_files[file].font : NULL;
}

const unsigned char *latex_file_bytes(unsigned int file, unsigned long long *size_out)
{
    *size_out = faces_has(file) ? s_files[file].size : 0ULL;
    return faces_has(file) ? s_files[file].data : NULL;
}

int latex_file_advance(unsigned int file, unsigned int code, unsigned int size, int *advance_out)
{
    const Font *const font = latex_file_font(file);
    if (font == NULL)
    {
        return 0;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    if ((glyph == 0u) && (code != 0u))
    {
        return 0;
    }
    // an advance in font units is below 65536, and a size is a few hundred, far inside a long long
    const float advance = EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = font, .glyph = glyph);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    const long long thousandths = ((long long)advance * 1000LL * (long long)size) + (units / 2LL);
    // the advance of one glyph is far inside an int
    *advance_out = (int)(thousandths / units);
    return 1;
}

int latex_file_kern(unsigned int file, unsigned int left, unsigned int right, unsigned int size)
{
    const Font *const font = latex_file_font(file);
    if ((font == NULL) || (font->kern.count == 0u))
    {
        return 0;
    }
    const unsigned int first = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = left);
    const unsigned int second = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = right);
    if ((first == 0u) || (second == 0u))
    {
        return 0;
    }
    const int kern = EMBED_CALL(font_pair.kern, FontPairCfg, .font = font, .left = first, .right = second);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    // a kern in font units is a 16 bit number, and a size is a few hundred, far inside a long long
    const long long thousandths = (long long)kern * 1000LL * (long long)size;
    const long long half = (thousandths < 0LL) ? -(units / 2LL) : (units / 2LL);
    // the kern of one pair is far inside an int
    return (int)((thousandths + half) / units);
}

unsigned int latex_file_ligature(unsigned int file, const unsigned int *codes, unsigned int count)
{
    const Font *const font = latex_file_font(file);
    if ((font == NULL) || (font->ligature.count == 0u) || (s_files[file].characters == NULL) ||
        (count > LATEX_LIGATURE_LONGEST))
    {
        return 0u;
    }
    unsigned int glyphs[LATEX_LIGATURE_LONGEST];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        glyphs[at] = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = codes[at]);
        if (glyphs[at] == 0u)
        {
            return 0u;
        }
    }
    const unsigned int joined =
        EMBED_CALL(font_join.ligature, FontLigatureCfg, .font = font, .glyphs = glyphs, .count = count);
    return ((joined != 0u) && (joined < font->glyphs)) ? s_files[file].characters[joined] : 0u;
}

unsigned int latex_file_ligature_parts(unsigned int file, unsigned int code, unsigned int *codes_out)
{
    const Font *const font = latex_file_font(file);
    if ((font == NULL) || (font->ligature.count == 0u) || (s_files[file].characters == NULL))
    {
        return 0u;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    unsigned int parts[LATEX_LIGATURE_LONGEST];
    const unsigned int count = (glyph != 0u) ? EMBED_CALL(font_join.parts, FontPartsCfg, .font = font, .glyph = glyph,
                                                          .parts_out = parts, .capacity = LATEX_LIGATURE_LONGEST)
                                             : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        codes_out[at] = (parts[at] < font->glyphs) ? s_files[file].characters[parts[at]] : 0u;
        if (codes_out[at] == 0u)
        {
            return 0u;
        }
    }
    return count;
}

// The character of the glyph `changed` that a feature gives for the glyph `glyph` of the character `code` in the file
// `file`. Where the feature changes nothing, or where no character reaches the glyph, `code` stays
static unsigned int file_changed(unsigned int file, unsigned int code, unsigned int glyph, unsigned int changed)
{
    const unsigned int shown = (changed < latex_file_font(file)->glyphs) ? s_files[file].characters[changed] : 0u;
    return ((glyph != 0u) && (changed != glyph) && (shown != 0u)) ? shown : code;
}

unsigned int latex_file_oldstyle(unsigned int file, unsigned int code)
{
    const Font *const font = latex_file_font(file);
    if ((font == NULL) || (font->oldstyle.count == 0u) || (s_files[file].characters == NULL))
    {
        return code;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    return file_changed(file, code, glyph,
                        EMBED_CALL(font_figure.oldstyle, FontGlyphCfg, .font = font, .glyph = glyph));
}

unsigned int latex_file_smallcap(unsigned int file, unsigned int code)
{
    const Font *const font = latex_file_font(file);
    if ((font == NULL) || (font->smallcaps.count == 0u) || (s_files[file].characters == NULL))
    {
        return code;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    return file_changed(file, code, glyph,
                        EMBED_CALL(font_figure.smallcap, FontGlyphCfg, .font = font, .glyph = glyph));
}

unsigned int latex_file_plain(unsigned int file, unsigned int code)
{
    // the features change characters below U+0250, the end of the Latin letters, into characters of private use
    if ((code < 0xe000u) || (code > 0xf8ffu))
    {
        return code;
    }
    for (unsigned int plain = 0x21u; plain < 0x250u; plain += 1u)
    {
        if ((latex_file_oldstyle(file, plain) == code) || (latex_file_smallcap(file, plain) == code))
        {
            return plain;
        }
    }
    return code;
}

void latex_file_ink(unsigned int file, unsigned int code, unsigned int size, int *top_out, int *foot_out)
{
    *top_out = 0;
    *foot_out = 0;
    const Font *const font = latex_file_font(file);
    if (font == NULL)
    {
        return;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (!EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = font, .glyph = glyph, .from = &from,
                    .to = &to) ||
        (to <= from + 10ULL))
    {
        return;
    }
    // a glyph's header holds its contours, then its least x and y, then its most x and y
    const int least_y = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = from + 4ULL);
    const int most_y = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = from + 8ULL);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    // a coordinate in font units is a 16 bit number, and a size is a few hundred, far inside a long long
    *top_out = (int)(((long long)most_y * 1000LL * (long long)size) / units);
    *foot_out = (int)(((long long)least_y * 1000LL * (long long)size) / units);
}
