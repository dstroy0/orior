// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_rows.c: the rows of a list of files (file_rows.h). The mark of a file is that of its name or its type. A type
// with no mark shows its first two characters in the quieter color
#include "file_rows.h"
#include "../program/command_line/command_line_base.h"
#include "../text/text.h"
#include "glyphs.h"
#include "icons.h"

// A mark. It holds the type or the name that it is for, and its text. Then it holds the number of its mark color of the
// palette, 0 for the quieter color
typedef struct
{
    const char *type;
    const char *text;
    unsigned int color;
} FileMark;

// the marks by a file's type
static const FileMark s_marks[] = {
    {"js", "JS", 3u},
    {"mjs", "JS", 3u},
    {"cjs", "JS", 3u},
    {"jsx", "JS", 3u},
    {"ts", "TS", 4u},
    {"tsx", "TS", 4u},
    {"mts", "TS", 4u},
    {"cts", "TS", 4u},
    {"json", "{}", 3u},
    {"jsonc", "{}", 3u},
    {"cfg", "{}", 3u},
    {"rs", "rs", 1u},
    {"py", "py", 4u},
    {"pyi", "py", 5u},
    {"ipynb", "nb", 3u},
    {"sh", "$", 2u},
    {"bash", "$", 2u},
    {"zsh", "$", 2u},
    {"fish", "$", 2u},
    {"ps1", "PS", 4u},
    {"psm1", "PS", 4u},
    {"bat", "$", 7u},
    {"cmd", "$", 7u},
    {"c", "C", 4u},
    {"h", "h", 5u},
    {"cu", "cu", 2u},
    {"cuh", "cu", 5u},
    {"cpp", "C", 4u},
    {"cc", "C", 4u},
    {"cxx", "C", 4u},
    {"hpp", "h", 5u},
    {"hh", "h", 5u},
    {"cs", "C#", 6u},
    {"fs", "F#", 4u},
    {"go", "go", 4u},
    {"java", "jv", 1u},
    {"kt", "kt", 6u},
    {"kts", "kt", 6u},
    {"scala", "sc", 1u},
    {"swift", "sw", 1u},
    {"rb", "rb", 1u},
    {"php", "ph", 6u},
    {"lua", "lu", 4u},
    {"r", "R", 4u},
    {"jl", "jl", 6u},
    {"hs", "hs", 6u},
    {"ml", "ml", 3u},
    {"ex", "ex", 6u},
    {"exs", "ex", 6u},
    {"erl", "er", 1u},
    {"dart", "dt", 4u},
    {"zig", "zg", 3u},
    {"nim", "nm", 3u},
    {"lean", "L", 4u},
    {"m", "m", 3u},
    {"mojo", "mo", 1u},
    {"v", "v", 2u},
    {"sv", "sv", 2u},
    {"vhd", "vh", 2u},
    {"vhdl", "vh", 2u},
    {"asm", "as", 8u},
    {"s", "as", 8u},
    {"sql", "sq", 5u},
    {"qry", "q", 2u},
    {"graphql", "gq", 6u},
    {"proto", "pb", 4u},
    {"md", "M", 4u},
    {"mdx", "M", 4u},
    {"rst", "rs", 7u},
    {"txt", "tx", 8u},
    {"log", "lg", 8u},
    {"html", "<>", 1u},
    {"htm", "<>", 1u},
    {"svg", "<>", 3u},
    {"xml", "<>", 1u},
    {"vue", "<>", 2u},
    {"svelte", "<>", 1u},
    {"css", "#", 4u},
    {"scss", "#", 6u},
    {"less", "#", 4u},
    {"tex", "T", 2u},
    {"sty", "T", 2u},
    {"cls", "T", 2u},
    {"bib", "T", 6u},
    {"toml", "\xe2\x89\xa1", 7u},
    {"ini", "\xe2\x89\xa1", 7u},
    {"env", "\xe2\x89\xa1", 7u},
    {"yml", "\xe2\x89\xa1", 5u},
    {"yaml", "\xe2\x89\xa1", 5u},
    {"tsv", "\xe2\x8a\x9e", 2u},
    {"csv", "\xe2\x8a\x9e", 2u},
    {"parquet", "\xe2\x8a\x9e", 5u},
    {"lock", "\xe2\x89\xa1", 8u},
    {"png", "\xe2\x96\xa3", 5u},
    {"jpg", "\xe2\x96\xa3", 5u},
    {"jpeg", "\xe2\x96\xa3", 5u},
    {"gif", "\xe2\x96\xa3", 5u},
    {"webp", "\xe2\x96\xa3", 5u},
    {"bmp", "\xe2\x96\xa3", 5u},
    {"ico", "\xe2\x96\xa3", 5u},
    {"pdf", "\xe2\x96\xa4", 1u},
    {"wav", "au", 6u},
    {"mp3", "au", 6u},
    {"flac", "au", 6u},
    {"ogg", "au", 6u},
    {"mp4", "av", 6u},
    {"mkv", "av", 6u},
    {"webm", "av", 6u},
    {"zip", "zp", 7u},
    {"tar", "zp", 7u},
    {"gz", "zp", 7u},
    {"tgz", "zp", 7u},
    {"xz", "zp", 7u},
    {"bz2", "zp", 7u},
    {"7z", "zp", 7u},
    {"rar", "zp", 7u},
    {"bin", "01", 8u},
    {"exe", "01", 8u},
    {"dll", "01", 8u},
    {"so", "01", 8u},
    {"dylib", "01", 8u},
    {"o", "01", 8u},
    {"a", "01", 8u},
    {"obj", "01", 8u},
    {"wasm", "01", 3u},
};

// the marks by a file's whole name, lower case
static const FileMark s_named[] = {
    {".gitignore", "\xe2\x97\x86", 1u},
    {".gitattributes", "\xe2\x97\x86", 1u},
    {".gitmodules", "\xe2\x97\x86", 1u},
    {".clang-format", "\xe2\x89\xa1", 7u},
    {".editorconfig", "\xe2\x89\xa1", 7u},
    {"makefile", "mk", 7u},
    {"gnumakefile", "mk", 7u},
    {"cmakelists.txt", "cm", 2u},
    {"dockerfile", "dk", 4u},
    {"containerfile", "dk", 4u},
    {"license", "Li", 8u},
    {"licence", "Li", 8u},
    {"copying", "Li", 8u},
    {"readme", "M", 4u},
    {"changelog", "M", 4u},
    {"justfile", "mk", 7u},
    {"procfile", "\xe2\x89\xa1", 7u},
};

// the call that gives a mark before the marks of the types, EMBED_NULL for none (file_rows.h)
static unsigned int (*s_marks_from)(const FileMarkCfg *args);

void window_file_rows_marks_from(unsigned int (*marks)(const FileMarkCfg *args))
{
    s_marks_from = marks;
}

// the text `name` of a mark, `length` bytes, put into `text`
EMBED_INLINE void file_mark_text_put(const FileMarkCfg *args)
{
    VerbaLinea line = mmgr_line_over(args->text, FILE_MARK_MAX);
    mmgr_line_put_n(&line, args->name, args->length);
    (void)mmgr_line_finish(&line);
}

unsigned int window_file_rows_mark(const FileMarkCfg *args)
{
    const unsigned int given = (s_marks_from != EMBED_NULL) ? s_marks_from(args) : FILE_MARK_NONE;
    if (given != FILE_MARK_NONE)
    {
        return given;
    }
    char lower[FILE_MARK_MAX];
    const unsigned long long saved = (args->length < FILE_MARK_MAX - 1ULL) ? args->length : FILE_MARK_MAX - 1ULL;
    memor.cpy(&(MemoriaCfg){.dst = lower, .src = args->name, .bytes = saved});
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .size = saved, .text_out = lower);
    lower[saved] = '\0';
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0]); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = s_named[at].type, .cap = FILE_MARK_MAX}))
        {
            EMBED_CALL(file_mark_text_put, FileMarkCfg, .text = args->text, .name = s_named[at].text,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = s_named[at].text, .cap = FILE_MARK_MAX}));
            return s_named[at].color;
        }
    }
    // the type is what follows the last dot after the first character, and a name of dots alone has none
    const unsigned long long past_dot = (saved > 1ULL) ? EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                                                                    .text = lower + 1, .at = saved - 1ULL, .set = ".")
                                                       : 0ULL;
    const char *const type = (past_dot != 0ULL) ? (lower + 1ULL + past_dot) : "";
    for (unsigned int at = 0u; (type[0] != '\0') && (at < EMBED_SIZEOF(s_marks) / EMBED_SIZEOF(s_marks[0])); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = s_marks[at].type, .cap = FILE_MARK_MAX}))
        {
            EMBED_CALL(file_mark_text_put, FileMarkCfg, .text = args->text, .name = s_marks[at].text,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = s_marks[at].text, .cap = FILE_MARK_MAX}));
            return s_marks[at].color;
        }
    }
    // the quieter mark has the first two characters of the type, or of the name past its dots
    const char *from = (type[0] != '\0') ? type : lower;
    from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = FILE_MARK_MAX}), .set = ".");
    const unsigned long long left = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = FILE_MARK_MAX});
    EMBED_CALL(file_mark_text_put, FileMarkCfg, .text = args->text, .name = from,
               .length = (left < 2ULL) ? left : 2ULL);
    return 0u;
}

// the `pixels` of the page at the scale of the row
EMBED_INLINE int file_row_scaled(const FileRowsCfg *args, int pixels)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = pixels, .scale = args->scale);
}

// a text of the row in `face` at `size` pixels of the page from `x`, in the middle of the height of the row
typedef struct
{
    const FileRowsCfg *row;
    unsigned int face;
    unsigned int size;
    float x;
    const char *text;
    unsigned long long length;
    Color color;
} FileRowText;

EMBED_INLINE float file_row_text_draw(const FileRowText *args)
{
    const FileRowsCfg *const row = args->row;
    // a size in pixels is not negative
    const unsigned int size = (unsigned int)file_row_scaled(row, (int)args->size);
    return EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = row->raster, .face = args->face,
                      .size = size, .x_f32 = args->x,
                      .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = args->face, .size = size,
                                      .top = row->rect.y, .pixel_height = row->rect.height),
                      .text = args->text, .length = args->length, .color = FRAME_FADED(args->color, row->share),
                      .clip = row->clip);
}

float window_file_rows_file(const FileRowsCfg *args)
{
    char text[FILE_MARK_MAX];
    Color own = 0u;
    const unsigned int mark = EMBED_CALL(window_file_rows.mark, FileMarkCfg, .name = args->name, .length = args->length,
                                         .text = text, .palette = args->palette, .color_out = &own);
    const Color quiet = args->palette->text_3;
    const Color listed = ((mark != 0u) && (mark <= WINDOW_MARKS)) ? args->palette->mark[mark - 1u] : quiet;
    const unsigned long long mark_length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = FILE_MARK_MAX});
    const int icon = file_row_scaled(args, FILE_ROW_ICON);
    // a size in pixels is not negative
    const unsigned int mark_size = (unsigned int)file_row_scaled(args, (int)FILE_ROW_MARK_SIZE);
    const float mark_width = EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_CODE_BOLD,
                                        .size = mark_size, .text = text, .length = mark_length);
    (void)EMBED_CALL(file_row_text_draw, FileRowText, .row = args, .face = FACE_CODE_BOLD, .size = FILE_ROW_MARK_SIZE,
                     .x = (float)args->x + (((float)icon - mark_width) / 2.0f), .text = text, .length = mark_length,
                     .color = (mark == FILE_MARK_OWN) ? own : listed);
    const float after =
        EMBED_CALL(file_row_text_draw, FileRowText, .row = args, .face = FACE_HEAD, .size = TREE_ROW_TEXT,
                   .x = (float)(args->x + icon + file_row_scaled(args, FILE_ROW_ICON_GAP)), .text = args->name,
                   .length = args->length, .color = args->color);
    if (args->folder_length == 0ULL)
    {
        return after;
    }
    return EMBED_CALL(file_row_text_draw, FileRowText, .row = args, .face = FACE_HEAD, .size = FILE_ROW_WHERE_SIZE,
                      .x = after + (float)file_row_scaled(args, FILE_ROW_WHERE_GAP), .text = args->folder,
                      .length = args->folder_length, .color = quiet);
}

// the icon of a folder in its box at `x` of the row
EMBED_INLINE void file_row_folder_draw(const FileRowsCfg *args)
{
    const int icon = file_row_scaled(args, FILE_ROW_ICON);
    const int side = file_row_scaled(args, FILE_ROW_ICON - 2);
    // a side in pixels is not negative
    const RasterMask *const mask_bits =
        EMBED_CALL(window_icons.icon, IconsCfg, .name = "folder", .size = (unsigned int)side,
                   .stroke = ICON_STROKE * (float)side / ICON_UNITS);
    if (mask_bits != EMBED_NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = args->raster, .mask_bits = mask_bits,
                   .x = args->x + ((icon - side) / 2), .y = args->rect.y + ((args->rect.height - side) / 2),
                   .color = FRAME_FADED(args->palette->link, args->share), .clip = args->clip);
    }
}

void window_file_rows_row(const FileRowsCfg *args)
{
    FileRowsCfg row = *args;
    const int twisty = file_row_scaled(args, TREE_ROW_TWISTY);
    const int guided = EMBED_CALL(window_tree_rows.guides, TreeRowsCfg, .raster = args->raster,
                                  .palette = args->palette, .rect = args->rect, .clip = args->clip,
                                  .depth = args->depth, .scale = args->scale, .share = args->share);
    row.x = guided + twisty;
    if (!args->dir)
    {
        (void)window_file_rows.file(&row);
        return;
    }
    const int arrow = file_row_scaled(args, TREE_ROW_ARROW);
    EMBED_CALL(window_tree_rows.arrow, TreeRowsCfg, .raster = args->raster, .x = guided + ((twisty - arrow) / 2),
               .y = args->rect.y + ((args->rect.height - arrow) / 2), .side = arrow, .open = args->open,
               .color = FRAME_FADED(args->palette->text_2, args->share), .clip = args->clip);
    file_row_folder_draw(&row);
    (void)EMBED_CALL(
        file_row_text_draw, FileRowText, .row = args, .face = FACE_HEAD, .size = TREE_ROW_TEXT,
        .x = (float)(row.x + file_row_scaled(args, FILE_ROW_ICON) + file_row_scaled(args, FILE_ROW_ICON_GAP)),
        .text = args->name, .length = args->length, .color = args->color);
}
