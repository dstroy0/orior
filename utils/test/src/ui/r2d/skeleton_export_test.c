// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_export_test.c: the check of the rows of the Export dialog, with no editor. Each check finds a row by its
// label, changes it, and reads the settings and the text of the row
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_export.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static Reddo2dExportSettings s_settings;

static void begun(unsigned int format)
{
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &s_settings, .format = format);
}

// the place in the table of the row `label` that the settings show, R2D_SKELETON_EXPORT_ROWS for none
static unsigned int row_of(const char *label)
{
    unsigned int rows[R2D_SKELETON_EXPORT_ROWS];
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg, .settings_read = &s_settings, .rows_out = rows);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const own = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = rows[at]);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = label, .cap = 64u))
        {
            return rows[at];
        }
    }
    return R2D_SKELETON_EXPORT_ROWS;
}

static int text_is(const char *label, const char *text)
{
    char own[64];
    EMBED_CALL(r2d_skeleton_export.text, R2dSkeletonExportCfg, .settings_read = &s_settings, .at = row_of(label),
               .text_out = own, .room = EMBED_SIZEOF(own));
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = text, .cap = EMBED_SIZEOF(own)) != 0;
}

static int typed(const char *label, const char *text)
{
    // a text of this check is a few bytes
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 64u);
    return EMBED_CALL(r2d_skeleton_export.typed, R2dSkeletonExportCfg, .settings = &s_settings, .at = row_of(label),
                      .text = text, .length = length);
}

static void pressed(const char *label)
{
    EMBED_CALL(r2d_skeleton_export.pressed, R2dSkeletonExportCfg, .settings = &s_settings, .at = row_of(label));
}

static void rows_checked(void)
{
    begun(REDDO2D_FORMAT_JSON);
    cli_check((row_of("Extension") != R2D_SKELETON_EXPORT_ROWS) &&
                  (row_of("Pretty print") != R2D_SKELETON_EXPORT_ROWS) &&
                  (row_of("Pack") != R2D_SKELETON_EXPORT_ROWS) && (row_of("FPS") == R2D_SKELETON_EXPORT_ROWS),
              "the JSON format shows its own rows");
    begun(REDDO2D_FORMAT_BINARY);
    cli_check((row_of("Pretty print") == R2D_SKELETON_EXPORT_ROWS) && text_is("Extension", ".skel"),
              "a binary has no Pretty print");
    begun(REDDO2D_FORMAT_MOV);
    cli_check(row_of("Quality") == R2D_SKELETON_EXPORT_ROWS, "a video of PNG frames has no Quality");
    pressed("Encoding");
    cli_check(text_is("Encoding", "JPEG") && text_is("Quality", "90"), "a video of JPEG frames has Quality");
    pressed("Export type");
    cli_check(text_is("Export type", "Current pose") && (row_of("FPS") == R2D_SKELETON_EXPORT_ROWS) &&
                  (row_of("Bones") != R2D_SKELETON_EXPORT_ROWS),
              "the current pose has no rows of an animation");
}

// the place in the table of the row `label` of the texture packer, R2D_SKELETON_EXPORT_ROWS for none
static unsigned int pack_row_of(const char *label)
{
    unsigned int rows[R2D_SKELETON_EXPORT_SHOWN];
    const unsigned int count = EMBED_CALL(r2d_skeleton_export.rows, R2dSkeletonExportCfg, .settings_read = &s_settings,
                                          .packer = 1, .rows_out = rows);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const own = EMBED_CALL(r2d_skeleton_export.label, R2dSkeletonExportCfg, .at = rows[at]);
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = label, .cap = NAME_MAX_LEN))
        {
            return rows[at];
        }
    }
    return R2D_SKELETON_EXPORT_ROWS;
}

// the text `text` typed into the row `label` of the texture packer, and 1 where the row then shows `after`
static int pack_typed(const char *label, const char *text, const char *after)
{
    const unsigned int at = pack_row_of(label);
    char shown[NAME_MAX_LEN];
    // a text of the check is a few bytes
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = NAME_MAX_LEN);
    (void)EMBED_CALL(r2d_skeleton_export.typed, R2dSkeletonExportCfg, .settings = &s_settings, .at = at, .text = text,
                     .length = length);
    EMBED_CALL(r2d_skeleton_export.text, R2dSkeletonExportCfg, .settings_read = &s_settings, .at = at,
               .text_out = shown, .room = EMBED_SIZEOF(shown));
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown, .other = after, .cap = NAME_MAX_LEN) != 0;
}

static void packer_checked(void)
{
    begun(REDDO2D_FORMAT_JSON);
    cli_check(row_of("Pack Settings") == R2D_SKELETON_EXPORT_ROWS, "with no Pack, the dialog has no Pack Settings");
    pressed("Pack");
    cli_check((row_of("Pack Settings") != R2D_SKELETON_EXPORT_ROWS) &&
                  (row_of("Pack source") != R2D_SKELETON_EXPORT_ROWS) &&
                  (row_of("Pack target") != R2D_SKELETON_EXPORT_ROWS),
              "with Pack, the dialog has the source, the target and Pack Settings");
    cli_check((pack_row_of("Rotation") != R2D_SKELETON_EXPORT_ROWS) &&
                  (pack_row_of("JPG quality") == R2D_SKELETON_EXPORT_ROWS) &&
                  (pack_row_of("Bleed") == R2D_SKELETON_EXPORT_ROWS),
              "the packer shows the rows that its other settings need");
    s_settings.packer.output_format = REDDO2D_PACK_JPG;
    s_settings.packer.premultiply = 0u;
    cli_check((pack_row_of("JPG quality") != R2D_SKELETON_EXPORT_ROWS) &&
                  (pack_row_of("Bleed") != R2D_SKELETON_EXPORT_ROWS),
              "a JPG has its quality, and straight colors have Bleed");
    cli_check(pack_typed("Max width", "99999", "16384") && pack_typed("Padding X", "4", "4") &&
                  (s_settings.packer.most[0] == 16384.0) && (s_settings.packer.padding[0] == 4.0),
              "a number of the packer stays in its range");
    cli_check(pack_typed("Max width", "2^9", "16384") && pack_typed("Max width", "(512+512)*2", "2048") &&
                  pack_typed("Max width", "value/2", "1024") && pack_typed("Max width", "+=24", "1048") &&
                  pack_typed("Max width", "-=24", "1024") && pack_typed("Max width", "*16", "16384"),
              "a number of the packer takes math in the order of its operations");
    cli_check(pack_typed("Scale", "1, 0.5 ,0.25", "1, 0.5, 0.25") && (s_settings.packer.scales_count == 3u) &&
                  pack_typed("Scale", "1, wide", "1, 0.5, 0.25") && pack_typed("Scale", "", "1, 0.5, 0.25") &&
                  pack_typed("Scale", "2", "2") && (s_settings.packer.scales_count == 1u),
              "a list of numbers takes each number, and a word changes nothing");
    cli_check(pack_typed("Suffix", ",-half", ", -half") && (s_settings.packer.suffixes_count == 2u) &&
                  (s_settings.packer.suffixes[0][0] == '\0') && pack_typed("Suffix", "", ""),
              "a list of texts can have an empty text");
}

static void values_checked(void)
{
    begun(REDDO2D_FORMAT_GIF);
    const int noned = row_of("None") != R2D_SKELETON_EXPORT_ROWS;
    pressed("Skins");
    pressed("None");
    cli_check(!noned && text_is("Skins", "All") && (s_settings.skin_none == 1u),
              "all skins can go out with the skeleton that has none");
    cli_check(text_is("Animations", "Current") && (row_of("Animation") == R2D_SKELETON_EXPORT_ROWS),
              "the current animation needs no name");
    pressed("Animations");
    cli_check(text_is("Animations", "All"), "a choice goes from its last word to its first word");
    pressed("Animations");
    cli_check(text_is("Animations", "Single") && typed("Animation", "walk") && text_is("Animation", "walk"),
              "a choice leaves out a word that the dialog does not have, and one animation has its name");

    const int was = s_settings.bones != 0u;
    pressed("Bones");
    cli_check((was == 0) && (s_settings.bones == 1u) &&
                  EMBED_CALL(r2d_skeleton_export.checked, R2dSkeletonExportCfg, .settings_read = &s_settings,
                             .at = row_of("Bones")),
              "a press turns a check");

    cli_check(typed("FPS", "29.97") && text_is("FPS", "29.97"), "a number keeps each digit");
    cli_check(typed("Colors", "900") && text_is("Colors", "256") && typed("Colors", "31.6") && text_is("Colors", "32"),
              "a number stays in its range, and a whole number rounds");
    cli_check(typed("Scale", "200") && typed("Scale", "/4") && text_is("Scale", "50"), "a number takes an act");
    cli_check(!typed("Scale", "wide") && text_is("Scale", "50"), "a word is no number");
    const int whole = row_of("Range end") == R2D_SKELETON_EXPORT_ROWS;
    pressed("Range");
    cli_check(whole && text_is("Range start", "0") && text_is("Range end", "-1") && typed("Range end", "-1"),
              "Range shows its two frames, and a range with no end is -1");
    pressed("Range");
    cli_check((row_of("Range start") == R2D_SKELETON_EXPORT_ROWS) && (s_settings.range[0] == -1.0),
              "a second press on Range takes each frame again");
    pressed("Crop");
    cli_check((s_settings.crop_size[0] == 100.0) && text_is("Crop X", "-50") && text_is("Crop height", "100"),
              "Crop starts as a square round the origin");
    pressed("Crop");
    cli_check((s_settings.crop_size[0] == 0.0) && (row_of("Crop X") == R2D_SKELETON_EXPORT_ROWS),
              "a second press takes Crop off");
    cli_check(text_is("Size", "Scale") && (row_of("Fit width") == R2D_SKELETON_EXPORT_ROWS),
              "the size of an export is a scale at first");
    pressed("Size");
    cli_check(text_is("Size", "Fit") && text_is("Fit width", "512") &&
                  (row_of("Enlarge") != R2D_SKELETON_EXPORT_ROWS) && (row_of("Scale") == R2D_SKELETON_EXPORT_ROWS),
              "a size to fit has its sides, Enlarge and Pad in place of the scale");
    pressed("Size");
    cli_check(text_is("Color dither", "50") && typed("Color dither", "+25") && (s_settings.color_dither == 0.75) &&
                  text_is("Color dither", "75") && typed("Color dither", "300") && (s_settings.color_dither == 1.0),
              "a dither shows in hundredths");
    cli_check(text_is("Quality", "8") && typed("Quality", "40") && text_is("Quality", "10"),
              "the quality of a GIF goes to 10");
    s_settings.msaa = 5.0;
    const int near = text_is("Multisample AA", "4");
    pressed("Multisample AA");
    cli_check(near && (s_settings.msaa == 8.0) && text_is("Multisample AA", "8"),
              "a choice of numbers shows the one below its setting, and a press takes the next one");
    pressed("Multisample AA");
    pressed("Multisample AA");
    cli_check((s_settings.msaa == 0.0) && text_is("Multisample AA", "None"),
              "the choice goes from its last number to its first one");
    cli_check(text_is("Alpha dither type", "Pattern") && text_is("Alpha dither option", "Normal"),
              "the alpha dither has a type and an option");
}

// the place of the row `label` on its slider, and -1 for a row with no slider
static float share_of(const char *label)
{
    return EMBED_CALL(r2d_skeleton_export.share, R2dSkeletonExportCfg, .settings_read = &s_settings,
                      .at = row_of(label));
}

static void slid(const char *label, float share)
{
    EMBED_CALL(r2d_skeleton_export.slid, R2dSkeletonExportCfg, .settings = &s_settings, .at = row_of(label),
               .share = share);
}

static void sliders_checked(void)
{
    begun(REDDO2D_FORMAT_GIF);
    slid("Scale", 1.0f);
    const int most = text_is("Scale", "200") && (share_of("Scale") == 1.0f);
    slid("Scale", 0.0f);
    cli_check(most && text_is("Scale", "1") && (share_of("Scale") == 0.0f),
              "a slider goes from the least number of its row to the most one of the slider");
    cli_check(typed("Scale", "300") && text_is("Scale", "300") && (share_of("Scale") == 1.0f),
              "a number past the slider stands at its end");
    slid("Color dither", 0.5f);
    cli_check((s_settings.color_dither == 0.5) && text_is("Color dither", "50"),
              "a slider puts the setting behind the number on show");
    slid("Pause after", 0.25f);
    cli_check(text_is("Pause after", "2.5"), "the slider of the seconds goes in tenths");
    pressed("Crop");
    cli_check((share_of("Crop X") < 0.0f) && (share_of("Export type") < 0.0f), "a number with no range has no slider");
    EMBED_CALL(r2d_skeleton_export.chose, R2dSkeletonExportCfg, .settings = &s_settings, .at = row_of("Animations"),
               .word = REDDO2D_EXPORT_SINGLE);
    cli_check(text_is("Animations", "Single") &&
                  (EMBED_CALL(r2d_skeleton_export.chosen, R2dSkeletonExportCfg, .settings_read = &s_settings,
                              .at = row_of("Animations")) == REDDO2D_EXPORT_SINGLE) &&
                  (EMBED_CALL(r2d_skeleton_export.word, R2dSkeletonExportCfg, .at = row_of("Animations"),
                              .word = REDDO2D_EXPORT_CURRENT) != EMBED_NULL),
              "a choice takes a word at once");
}

// 1 where the row `label` has the note `note`
static int note_is(const char *label, const char *note)
{
    char own[64];
    EMBED_CALL(r2d_skeleton_export.note, R2dSkeletonExportCfg, .settings_read = &s_settings, .at = row_of(label),
               .text_out = own, .room = EMBED_SIZEOF(own));
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = note, .cap = EMBED_SIZEOF(own)) != 0;
}

static void notes_checked(void)
{
    begun(REDDO2D_FORMAT_GIF);
    cli_check(note_is("Smoothing", "Bilinear 80%") && typed("Smoothing", "11") && note_is("Smoothing", "Bicubic") &&
                  typed("Smoothing", "0") && note_is("Smoothing", ""),
              "Smoothing has the name of its filter beside it");
    cli_check(typed("FPS", "20") && note_is("FPS", "0.05 seconds/frame") && note_is("Pause after", "seconds"),
              "FPS has the seconds of a frame beside it");
    cli_check(note_is("Quality", "High (default)") && note_is("Colors", "") && note_is("Bones", ""),
              "a setting with no note has an empty text");
    begun(REDDO2D_FORMAT_PNG);
    cli_check(note_is("Compression", "Medium (default)") && typed("Compression", "9") &&
                  note_is("Compression", "Maximum (slowest)"),
              "Compression has its note");
    begun(REDDO2D_FORMAT_PSD);
    cli_check(note_is("Encoding", "Fast, small (default)"), "a choice has its note");
    begun(REDDO2D_FORMAT_JPEG);
    cli_check(typed("Quality", "70") && note_is("Quality", "Medium"), "the quality of a JPEG has notes of its own");
}

static void colors_checked(void)
{
    begun(REDDO2D_FORMAT_GIF);
    const int clear = row_of("Background") == R2D_SKELETON_EXPORT_ROWS;
    pressed("Matte");
    const int matted = clear && text_is("Background", "ffffffff") && typed("Background", "102030") &&
                       (s_settings.background == 0xff102030u);
    pressed("Transparent");
    cli_check(matted && text_is("Background", "102030ff") && (row_of("Matte") == R2D_SKELETON_EXPORT_ROWS),
              "a transparent GIF has a color with Matte alone, and another GIF has its Background");
    begun(REDDO2D_FORMAT_PNG);
    cli_check((row_of("Background") == R2D_SKELETON_EXPORT_ROWS) &&
                  EMBED_CALL(r2d_skeleton_export.checked, R2dSkeletonExportCfg, .settings_read = &s_settings,
                             .at = row_of("Transparent")),
              "an export starts with no background");
    pressed("Transparent");
    cli_check((s_settings.has_background == 1u) && text_is("Background", "ffffffff"),
              "a background with no color is white");
    cli_check(typed("Background", "ff8000") && (s_settings.has_background == 1u) &&
                  (s_settings.background == 0xffff8000u) && text_is("Background", "ff8000ff"),
              "six digits are a color with no clear part");
    cli_check(typed("Background", "ff800040") && (s_settings.background == 0x40ff8000u) &&
                  text_is("Background", "ff800040"),
              "eight digits have the alpha last");
    cli_check(!typed("Background", "ff80") && (s_settings.background == 0x40ff8000u), "four digits are no color");
    cli_check(typed("Background", "") && (s_settings.has_background == 0u), "an empty text takes the background off");
}

static void formats_checked(void)
{
    const char *const gif = EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = REDDO2D_FORMAT_GIF);
    cli_check((gif != EMBED_NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = gif, .other = "GIF", .cap = 8u),
              "a format has its name");
    cli_check(EMBED_CALL(r2d_skeleton_export.format, R2dSkeletonExportCfg, .format = REDDO2D_FORMATS) == EMBED_NULL,
              "a number past the formats has no name");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    formats_checked();
    rows_checked();
    values_checked();
    packer_checked();
    sliders_checked();
    notes_checked();
    colors_checked();
    return cli_on_check();
}
