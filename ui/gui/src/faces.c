// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// faces.c: the window's faces as this system holds them, each face's file found once among its families
#include "faces.h"

#include "../../cli/src/command_line/cli_internal.h"
#include "../../cli/src/print/font_families.h"

// the families that the call looks for the reading face among, in the order of preference. The interface face comes
// from the sans fonts that the CLI finds, the same files that the LaTeX preview and its PDF measure and draw with
static const char *const s_serif[6][4] = {
    {"georgia.ttf", "georgiab.ttf", "georgiai.ttf", "georgiaz.ttf"},
    {"DejaVuSerif.ttf", "DejaVuSerif-Bold.ttf", "DejaVuSerif-Italic.ttf", "DejaVuSerif-BoldItalic.ttf"},
    {"NotoSerif-Regular.ttf", "NotoSerif-Bold.ttf", "NotoSerif-Italic.ttf", "NotoSerif-BoldItalic.ttf"},
    {"LiberationSerif-Regular.ttf", "LiberationSerif-Bold.ttf", "LiberationSerif-Italic.ttf",
     "LiberationSerif-BoldItalic.ttf"},
    {"Times New Roman.ttf", "", "", ""},
    {"times.ttf", "timesbd.ttf", "timesi.ttf", "timesbi.ttf"}};
// the families that the call looks for the symbol face among, in the order of preference. The system's own text falls
// back to that face for a character that its face lacks
static const char *const s_symbol[3][4] = {
    {"seguisym.ttf", "", "", ""}, {"DejaVuSans.ttf", "", "", ""}, {"NotoSansSymbols2-Regular.ttf", "", "", ""}};

// the math face's file, from the tree's top
#define GUI_MATH_FACE_PATH "ui/fonts/orior_math.ttf"

// each face's path, looked for once; a face the system has none of retains an empty path
static char s_path[GUI_FACES][CLI_PATH_MAX_LEN];
static int s_looked[GUI_FACES];

typedef struct
{
    unsigned int face;
} FacesCtx;

// the path of `face` found. The code faces are among the monospace fonts, and the interface face and its bold, italic
// and bold italic among the sans families. The reading face is among the serif families, and the symbol face among its
// own. The math face is in the tree
static const char *faces_path(const FacesCtx *args)
{
    if (args->face >= GUI_FACES)
    {
        return "";
    }
    if (!s_looked[args->face])
    {
        char paths[4][CLI_PATH_MAX_LEN];
        if (args->face <= GUI_FACE_CODE_BOLD_ITALIC)
        {
            EMBED_CALL(cli_font_families.monospace, CliFontFamiliesCfg, .paths = paths);
            for (unsigned int code = GUI_FACE_CODE; code <= GUI_FACE_CODE_BOLD_ITALIC; code += 1u)
            {
                memor.cpy(&(MemoriaCfg){.dst = s_path[code], .src = paths[code], .bytes = sizeof(paths[code])});
                s_looked[code] = 1;
            }
        }
        else if ((args->face == GUI_FACE_HEAD) || (args->face == GUI_FACE_HEAD_BOLD) ||
                 (args->face == GUI_FACE_HEAD_ITALIC) || (args->face == GUI_FACE_HEAD_BOLD_ITALIC))
        {
            // the family's regular, bold, italic and bold italic files, in the order of its row
            static const unsigned int s_styled[4] = {GUI_FACE_HEAD, GUI_FACE_HEAD_BOLD, GUI_FACE_HEAD_ITALIC,
                                                     GUI_FACE_HEAD_BOLD_ITALIC};
            EMBED_CALL(cli_font_families.sans, CliFontFamiliesCfg, .paths = paths);
            for (unsigned int style = 0u; style < 4u; style += 1u)
            {
                memor.cpy(
                    &(MemoriaCfg){.dst = s_path[s_styled[style]], .src = paths[style], .bytes = sizeof(paths[0])});
                s_looked[s_styled[style]] = 1;
            }
        }
        else if (args->face == GUI_FACE_TEXT)
        {
            EMBED_CALL(cli_font_families.find, CliFontFamiliesCfg, .families = s_serif,
                       .count = sizeof(s_serif) / sizeof(s_serif[0]), .paths = paths);
            memor.cpy(&(MemoriaCfg){.dst = s_path[GUI_FACE_TEXT], .src = paths[0], .bytes = sizeof(paths[0])});
            s_looked[GUI_FACE_TEXT] = 1;
        }
        else if (args->face == GUI_FACE_MATH)
        {
            // the math face is a file of the tree, the same on every system
            char tree[CLI_PATH_MAX_LEN];
            char why[CLI_ERR_MSG_MAX_LEN];
            VerbaLinea err_msg = {why, sizeof(why), 0ULL};
            s_path[GUI_FACE_MATH][0] = '\0';
            if (EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = tree))
            {
                EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = tree, .err_msg = &err_msg,
                           .relative = GUI_MATH_FACE_PATH, .joined = s_path[GUI_FACE_MATH]);
            }
            s_looked[GUI_FACE_MATH] = 1;
        }
        else
        {
            EMBED_CALL(cli_font_families.find, CliFontFamiliesCfg, .families = s_symbol,
                       .count = sizeof(s_symbol) / sizeof(s_symbol[0]), .paths = paths);
            memor.cpy(&(MemoriaCfg){.dst = s_path[GUI_FACE_SYMBOL], .src = paths[0], .bytes = sizeof(paths[0])});
            s_looked[GUI_FACE_SYMBOL] = 1;
        }
    }
    return s_path[args->face];
}

static int faces_size(unsigned int face, unsigned long long *size)
{
    const char *const path = EMBED_CALL(faces_path, FacesCtx, .face = face);
    return (path[0] != '\0') &&
           EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = path, .size_pointer = size);
}

static int faces_read(unsigned int face, unsigned char *at, unsigned long long size)
{
    unsigned long long got = 0ULL;
    return EMBED_CALL(cli_path_from_internal.file_read_at, CliPathFromCtx,
                      .path = EMBED_CALL(faces_path, FacesCtx, .face = face), .from = 0ULL, .bytes_bytes = at,
                      .count_u64 = size, .got = &got) &&
           (got == size);
}

const GuiGlyphsFaces g_gui_faces = {faces_size, faces_read};
