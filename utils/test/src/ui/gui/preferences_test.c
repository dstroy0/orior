// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_test.c: Preferences's check. It checks the zoom's steps, the opacities' ends, and each row as a sentence.
// The keys and presses mark and move what they name. The part draws one section at a time, and the brightness of each
// thing tells them apart. Last come the colors' grid, a value typed as hex that the grid takes, and one that is no
// color, which the grid refuses
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/preferences.h"
#include "../cli/cli_check.h"

// the bytes of `text`
static unsigned long long text_length(const char *text)
{
    return cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
}

// whether two texts are the same
static int same_text(const char *one, const char *other)
{
    const unsigned long long length = text_length(one);
    return (length == text_length(other)) &&
           (memor.cmp(&(MemoriaCfg){.src = one, .other = other, .bytes = length}) == 0);
}

// whether the first `length` bytes of `bytes` are `text`'s
static int same_n(const char *bytes, const char *text, unsigned long long length)
{
    return (text_length(text) == length) &&
           (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = length}) == 0);
}

// whether a pixel of `rect` differs from `background_fill`
static int painted(const Raster *raster, Rect rect, Color background_fill)
{
    for (int row = rect.y; row < rect.y + rect.height; row += 1)
    {
        for (int column = rect.x; column < rect.x + rect.width; column += 1)
        {
            // the place lies on the raster in every check here
            if (raster->pixels[((unsigned int)row * raster->width) + (unsigned int)column] != background_fill)
            {
                return 1;
            }
        }
    }
    return 0;
}

// the brightest of the pixels of `rect`: the greatest sum of a pixel's channels
static unsigned int brightest(const Raster *raster, Rect rect)
{
    unsigned int max = 0u;
    for (int row = rect.y; row < rect.y + rect.height; row += 1)
    {
        for (int column = rect.x; column < rect.x + rect.width; column += 1)
        {
            // the place lies on the raster in every check here
            const Color pixel = raster->pixels[((unsigned int)row * raster->width) + (unsigned int)column];
            const unsigned int sum = RED_OF(pixel) + GREEN_OF(pixel) + BLUE_OF(pixel);
            max = (sum > max) ? sum : max;
        }
    }
    return max;
}

// the rows of the check's table, Settings' four and then Fonts' one
#define ROW_ZOOM 0u
#define ROW_BAR 1u
#define ROW_EDITOR 2u
#define ROW_REDUCE 3u
#define ROW_UNSET 4u
#define ROW_SETTINGS 4u

// copy `text` into the row's field `field` of WINDOW_PREFERENCES_TEXT bytes
static void field_set(char *field, const char *text)
{
    const unsigned long long length = text_length(text);
    memor.cpy(&(MemoriaCfg){.dst = field, .src = text, .bytes = length + 1ULL});
}

// add one row to `values`
static void row_add(WindowPreferenceValues *values, const char *label, const char *key, unsigned int type,
                    const char *value)
{
    WindowPreferenceRow *const row = &values->row[values->rows];
    field_set(row->label, label);
    field_set(row->key, key);
    row->type = type;
    field_set(row->value, value);
    values->rows += 1u;
}

// the check's table: the zoom, two opacities, less motion at `reduced`, and a row of text with no value
static void values_set(WindowPreferenceValues *values, const char *reduced)
{
    values->zoom_step = WINDOW_PREFERENCE_ZOOM_DEFAULT_STEP;
    values->bar_percent = 30u;
    values->editor_percent = 80u;
    values->reduced = (reduced[1] == 'n');
    values->rows = 0u;
    row_add(values, "Zoom", "zoom", WINDOW_PREFERENCE_TYPE_ZOOM, "100%");
    row_add(values, "Bar opacity", "opacity.bar", WINDOW_PREFERENCE_TYPE_PERCENT, "30%");
    row_add(values, "Editor opacity", "opacity.editor", WINDOW_PREFERENCE_TYPE_PERCENT, "80%");
    row_add(values, "Reduce Motion", "reduce-motion", WINDOW_PREFERENCE_TYPE_SWITCH, reduced);
    row_add(values, "Code font", "fonts.code", WINDOW_PREFERENCE_TYPE_TEXT, "");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    cli_check(EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why),
              "the glyphs are read");
    static PaletteOwn own;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &own, .scheme = SCHEME_DARK);
    const Palette *const palette = &own.colors;

    // the zoom's steps and the opacities' ends
    cli_check(EMBED_CALL(window_preferences_step.preference_zoom_percent, WindowPreferencesStepCfg,
                         .step = WINDOW_PREFERENCE_ZOOM_DEFAULT_STEP) == 100u,
              "the whole zoom is a step");
    unsigned int step = 0u;
    cli_check(EMBED_CALL(window_preferences.preference_zoom_step, WindowPreferencesCfg, .percent = 125u,
                         .step_pointer = &step) &&
                  (EMBED_CALL(window_preferences_step.preference_zoom_percent, WindowPreferencesStepCfg,
                              .step = step) == 125u),
              "a percent that is a step names its step");
    cli_check(!EMBED_CALL(window_preferences.preference_zoom_step, WindowPreferencesCfg, .percent = 130u,
                          .step_pointer = &step),
              "a percent that is no step names none");
    cli_check(EMBED_CALL(window_preferences_step.preference_zoom_move, WindowPreferencesStepCfg, .step = 0u, .by = -1,
                         .round = 0) == 0u,
              "the zoom stops at its least");
    cli_check(EMBED_CALL(window_preferences_step.preference_zoom_move, WindowPreferencesStepCfg,
                         .step = WINDOW_PREFERENCE_ZOOM_STEPS - 1u, .by = 1,
                         .round = 0) == WINDOW_PREFERENCE_ZOOM_STEPS - 1u,
              "and at its max");
    cli_check(EMBED_CALL(window_preferences_step.preference_zoom_move, WindowPreferencesStepCfg,
                         .step = WINDOW_PREFERENCE_ZOOM_STEPS - 1u, .by = 1, .round = 1) == 0u,
              "or runs round where asked");
    cli_check(EMBED_CALL(window_preferences_percent.preference_opacity_move, WindowPreferencesPercentCfg,
                         .percent = 30u, .by = 1, .round = 0) == 40u,
              "an opacity moves a step");
    cli_check(EMBED_CALL(window_preferences_percent.preference_opacity_move, WindowPreferencesPercentCfg,
                         .percent = 100u, .by = 1, .round = 0) == 100u,
              "and stops at its max");
    cli_check(EMBED_CALL(window_preferences_percent.preference_opacity_move, WindowPreferencesPercentCfg,
                         .percent = 100u, .by = 1, .round = 1) == 0u,
              "or runs round where asked");
    cli_check(EMBED_CALL(window_preferences_percent.preference_opacity_move, WindowPreferencesPercentCfg, .percent = 0u,
                         .by = -1, .round = 0) == 0u,
              "and stops at none");

    // each row a sentence, the page's own label and its value
    static WindowPreferenceValues values;
    values_set(&values, "off");
    char output[WINDOW_PREFERENCES_TEXT];
    char value[WINDOW_PREFERENCES_TEXT];
    EMBED_CALL(window_preferences_values.preference_sentence, WindowPreferencesValuesCfg, .values = &values,
               .row = ROW_ZOOM, .output = output, .value = value, .size = EMBED_SIZEOF(output));
    cli_check(same_text(output, "Zoom is ") && same_text(value, "100%"), "the zoom reads as a sentence");
    EMBED_CALL(window_preferences_values.preference_sentence, WindowPreferencesValuesCfg, .values = &values,
               .row = ROW_BAR, .output = output, .value = value, .size = EMBED_SIZEOF(output));
    cli_check(same_text(output, "Bar opacity is ") && same_text(value, "30%"), "the bar's opacity reads as a sentence");
    EMBED_CALL(window_preferences_values.preference_sentence, WindowPreferencesValuesCfg, .values = &values,
               .row = ROW_EDITOR, .output = output, .value = value, .size = EMBED_SIZEOF(output));
    cli_check(same_text(output, "Editor opacity is ") && same_text(value, "80%"),
              "the editor's opacity reads as a sentence");
    EMBED_CALL(window_preferences_values.preference_sentence, WindowPreferencesValuesCfg, .values = &values,
               .row = ROW_REDUCE, .output = output, .value = value, .size = EMBED_SIZEOF(output));
    cli_check(same_text(output, "Reduce Motion is ") && same_text(value, "off"), "less motion reads as a sentence");
    EMBED_CALL(window_preferences_values.preference_sentence, WindowPreferencesValuesCfg, .values = &values,
               .row = ROW_UNSET, .output = output, .value = value, .size = EMBED_SIZEOF(output));
    cli_check(same_text(output, "Code font is ") && same_text(value, "not set"),
              "a row with no value says it is not set");

    // the keys over Settings
    static WindowPreferences preferences;
    EMBED_CALL(window_preferences_size.init, WindowPreferencesSizeCfg, .preferences = &preferences);
    cli_check(!preferences.displayed && (preferences.section == WINDOW_PREFERENCES_SETTINGS),
              "it starts closed at its first section");
    // Settings holds the first four rows and Fonts the fifth. The other sections hold none
    for (unsigned int section = 0u; section < WINDOW_PREFERENCES_SECTIONS; section += 1u)
    {
        preferences.section_first[section] = values.rows;
        preferences.section_rows[section] = 0u;
    }
    preferences.section_first[WINDOW_PREFERENCES_SETTINGS] = ROW_ZOOM;
    preferences.section_rows[WINDOW_PREFERENCES_SETTINGS] = ROW_SETTINGS;
    preferences.section_first[WINDOW_PREFERENCES_FONTS] = ROW_UNSET;
    preferences.section_rows[WINDOW_PREFERENCES_FONTS] = 1u;
    // the part reads each row's type, as the window gives it
    for (unsigned int row_at = 0u; row_at < values.rows; row_at += 1u)
    {
        preferences.type[row_at] = values.row[row_at].type;
    }
    preferences.rows = ROW_SETTINGS;
    preferences.displayed = 1;
    // its own window: what it covers is the client whole, at the size that shows every color in two columns, and at a
    // scale. The check reads the glyph cache. The width is then also at least the width of the tabs' row
    unsigned int requested_width = 0u;
    unsigned int requested_height = 0u;
    EMBED_CALL(window_preferences_scale.want, WindowPreferencesScaleCfg, .palette = palette, .scale = 100,
               .width_pointer = &requested_width, .height_pointer = &requested_height);
    // the edge all round, the tabs' row and half an edge under it, and the colors' rows in two columns under the row of
    // contrasts
    const unsigned int color_rows =
        ((EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette) + 1u) / 2u) + 1u;
    const unsigned int wanted_width = (2u * WINDOW_PREFERENCES_EDGE) + WINDOW_PREFERENCES_LIST_WIDTH +
                                      WINDOW_PREFERENCES_FIELD_INSET + (2u * WINDOW_PREFERENCES_CELL_WIDTH);
    const unsigned int wanted_height = (2u * WINDOW_PREFERENCES_EDGE) + WINDOW_PREFERENCES_ROW +
                                       (WINDOW_PREFERENCES_EDGE / 2u) + (color_rows * WINDOW_PREFERENCES_CELL);
    cli_check((requested_width >= wanted_width) && (requested_height == wanted_height),
              "the size it asks for shows every color in two columns");
    EMBED_CALL(window_preferences_width.resize, WindowPreferencesWidthCfg, .preferences = &preferences,
               .width = requested_width, .height = requested_height, .scale = 100);
    cli_check(EMBED_CALL(window_preferences_palette_values.cells_across, WindowPreferencesPaletteValuesCfg,
                         .preferences_read = &preferences) == 2u,
              "at that size the grid has two columns");
    cli_check(!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                          .rect = EMBED_CALL(
                              window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                              .preferences_read = &preferences,
                              .at = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette) - 1u)),
              "and the last color in view");
    EMBED_CALL(window_preferences_scale.want, WindowPreferencesScaleCfg, .palette = palette, .scale = 200,
               .width_pointer = &requested_width, .height_pointer = &requested_height);
    cli_check((requested_width >= 2u * wanted_width) && (requested_height == 2u * wanted_height),
              "the size follows the scale");
    EMBED_CALL(window_preferences_scale.want, WindowPreferencesScaleCfg, .palette = palette, .scale = 100,
               .width_pointer = &requested_width, .height_pointer = &requested_height);
    EMBED_CALL(window_preferences_width.resize, WindowPreferencesWidthCfg, .preferences = &preferences,
               .width = requested_width, .height = requested_height, .scale = 100);
    const Rect last_tab = EMBED_CALL(window_preferences_palette_values.section_rect, WindowPreferencesPaletteValuesCfg,
                                     .preferences_read = &preferences, .at = WINDOW_PREFERENCES_SECTIONS - 1u);
    const Rect tabs_close =
        EMBED_CALL(window_preferences_row.close_rect, WindowPreferencesRowCfg, .preferences_read = &preferences);
    cli_check((requested_width >= wanted_width) && (last_tab.x + last_tab.width <= tabs_close.x),
              "with the glyphs, the width holds every tab before the close mark");
    EMBED_CALL(window_preferences_width.resize, WindowPreferencesWidthCfg, .preferences = &preferences, .width = 1200u,
               .height = 800u, .scale = 100);
    const Rect whole = EMBED_CALL(window_preferences_palette_values.rect, WindowPreferencesPaletteValuesCfg,
                                  .preferences_read = &preferences);
    cli_check((whole.x == 0) && (whole.y == 0) && (whole.width == 1200) && (whole.height == 800),
              "it covers its window's client");
    WindowPreferenceChange change;
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Down", .change = &change);
    cli_check((preferences.marked == ROW_BAR) && (change.type == WINDOW_PREFERENCE_NOTHING), "Down marks the next row");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Right", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_STEPPED) && (change.at == ROW_BAR) && (change.by == 1),
              "Right moves its value on");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Left", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_STEPPED) && (change.by == -1), "Left moves it back");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Up", .change = &change);
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Up", .change = &change);
    cli_check(preferences.marked == ROW_ZOOM, "Up stops at the first row");
    for (unsigned int down = 0u; down < ROW_SETTINGS + 2u; down += 1u)
    {
        EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
                   .palette = palette, .name = "Down", .change = &change);
    }
    cli_check(preferences.marked == ROW_SETTINGS - 1u, "Down stops at the last");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Q", .change = &change);
    cli_check(change.type == WINDOW_PREFERENCE_NOTHING, "a key that is none of its own changes nothing");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Escape", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_CLOSED) && !preferences.displayed, "Escape closes it");
    preferences.displayed = 1;

    // a press moves a switch on and round, a press on a slider takes the value where it lands, and a press shows a
    // section
    const Rect row = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                .preferences_read = &preferences, .row = ROW_REDUCE);
    cli_check(EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = row.x + 5, .y = row.y + 5,
                         .change = &change) &&
                  (change.type == WINDOW_PREFERENCE_STEPPED) && (change.at == ROW_REDUCE) && (change.by == 1) &&
                  (preferences.marked == ROW_REDUCE),
              "a press on a row marks it and moves it a step");
    const Rect slider = EMBED_CALL(window_preferences_row.control_rect, WindowPreferencesRowCfg,
                                   .preferences_read = &preferences, .row = ROW_EDITOR);
    cli_check(EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = slider.x,
                         .y = slider.y + (slider.height / 2), .change = &change) &&
                  (change.type == WINDOW_PREFERENCE_SLID) && (change.at == ROW_EDITOR) && (change.share == 0u) &&
                  preferences.sliding && (preferences.marked == ROW_EDITOR),
              "a press at a slider's left end takes none and holds the slider");
    cli_check(EMBED_CALL(window_preferences_palette_change.slide, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = slider.x + slider.width, .y = slider.y,
                         .change = &change) &&
                  (change.type == WINDOW_PREFERENCE_SLID) && (change.share == 1000u),
              "a drag to its right end takes the whole");
    cli_check(EMBED_CALL(window_preferences_palette_change.release, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = 0, .y = 0, .change = &change) &&
                  !preferences.sliding,
              "the release lets the slider go");
    cli_check(!EMBED_CALL(window_preferences_palette_change.slide, WindowPreferencesPaletteChangeCfg,
                          .preferences = &preferences, .palette = palette, .x = slider.x, .y = slider.y,
                          .change = &change),
              "and a move after it slides nothing");
    cli_check(EMBED_CALL(window_preferences_palette_change.move, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette,
                         .x = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                         .preferences_read = &preferences, .row = ROW_ZOOM)
                                  .x +
                              5,
                         .y = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                         .preferences_read = &preferences, .row = ROW_ZOOM)
                                  .y +
                              5) &&
                  (preferences.marked == ROW_ZOOM),
              "the pointer on a row marks it");
    cli_check(!EMBED_CALL(window_preferences_palette_change.move, WindowPreferencesPaletteChangeCfg,
                          .preferences = &preferences, .palette = palette,
                          .x = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                          .preferences_read = &preferences, .row = ROW_ZOOM)
                                   .x +
                               6,
                          .y = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                          .preferences_read = &preferences, .row = ROW_ZOOM)
                                   .y +
                               5),
              "and moving on it changes nothing");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Down", .change = &change);
    cli_check(!EMBED_CALL(window_preferences_palette_change.move, WindowPreferencesPaletteChangeCfg,
                          .preferences = &preferences, .palette = palette,
                          .x = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                          .preferences_read = &preferences, .row = ROW_ZOOM)
                                   .x +
                               6,
                          .y = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                          .preferences_read = &preferences, .row = ROW_ZOOM)
                                   .y +
                               5) &&
                  (preferences.marked == ROW_BAR),
              "a move with no change of place retains the mark the keys moved");
    preferences.marked = ROW_ZOOM;
    cli_check(!EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                          .preferences = &preferences, .palette = palette, .x = 1, .y = 700, .change = &change) &&
                  (change.type == WINDOW_PREFERENCE_NOTHING),
              "a press on its ground changes nothing");
    // the close mark at its head's right end
    const Rect close_mark =
        EMBED_CALL(window_preferences_row.close_rect, WindowPreferencesRowCfg, .preferences_read = &preferences);
    cli_check((close_mark.x + close_mark.width == 1200 - WINDOW_PREFERENCES_EDGE) &&
                  (close_mark.y == WINDOW_PREFERENCES_EDGE) &&
                  !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = close_mark),
              "the close mark is at the right end of the tabs' row");
    cli_check(EMBED_CALL(window_preferences_palette_change.move, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = close_mark.x + 4,
                         .y = close_mark.y + 4) &&
                  preferences.close_pointed,
              "the pointer on the close mark marks it");
    cli_check(EMBED_CALL(window_preferences_palette_change.move, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = 1, .y = 700) &&
                  !preferences.close_pointed,
              "and moving off it lets it go");
    cli_check(EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = close_mark.x + 4, .y = close_mark.y + 4,
                         .change = &change) &&
                  (change.type == WINDOW_PREFERENCE_CLOSED) && !preferences.displayed,
              "a press on the close mark closes it");
    preferences.displayed = 1;

    // one section drawn at a time, how bright each thing tells them apart
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1200u, .height = 800u),
              "a raster to draw on");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1200, 800},
               .color = palette->background_fill);
    static WindowPreferenceValues displayed_values;
    values_set(&displayed_values, "on");
    EMBED_CALL(window_preferences_palette_values.draw, WindowPreferencesPaletteValuesCfg,
               .preferences_read = &preferences, .raster = &raster, .palette = palette, .values = &displayed_values);
    // the lattice shows clear in the margin, and the sheet floats in from it in the glass's ink
    const Color margin_pixel = raster.pixels[(400u * raster.width) + 2u];
    const Color sheet_pixel = raster.pixels[(780u * raster.width) + 600u];
    cli_check((margin_pixel != sheet_pixel) && (margin_pixel != palette->surface),
              "the sheet floats on the lattice in from the window's sides");
    const unsigned int section_on =
        brightest(&raster, EMBED_CALL(window_preferences_palette_values.section_rect, WindowPreferencesPaletteValuesCfg,
                                      .preferences_read = &preferences, .at = WINDOW_PREFERENCES_SETTINGS));
    const unsigned int section_off =
        brightest(&raster, EMBED_CALL(window_preferences_palette_values.section_rect, WindowPreferencesPaletteValuesCfg,
                                      .preferences_read = &preferences, .at = WINDOW_PREFERENCES_COLORS));
    cli_check(section_on > section_off, "the section displayed is brighter than the quiet list");
    cli_check(
        section_off >
            brightest(&raster, (Rect){EMBED_CALL(window_preferences_palette_values.rect,
                                                 WindowPreferencesPaletteValuesCfg, .preferences_read = &preferences)
                                              .x +
                                          2,
                                      EMBED_CALL(window_preferences_palette_values.rect,
                                                 WindowPreferencesPaletteValuesCfg, .preferences_read = &preferences)
                                              .y +
                                          2,
                                      4, 4}),
        "and the list brighter than the ground");
    const unsigned int marked_row =
        brightest(&raster, EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                      .preferences_read = &preferences, .row = ROW_ZOOM));
    const unsigned int other_row =
        brightest(&raster, EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                      .preferences_read = &preferences, .row = ROW_BAR));
    cli_check(marked_row > other_row, "the row marked is brighter than the others");
    cli_check(other_row > 0u, "and every row is drawn");
    // no ground or line under a row: the row's far end is as the ground was
    const Rect far = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                .preferences_read = &preferences, .row = ROW_ZOOM);
    cli_check(brightest(&raster, (Rect){far.x + far.width - 6, far.y, 4, far.height}) <=
                  brightest(&raster, (Rect){700, 760, 300, 30}),
              "a row positions no ground or line about itself");

    // the colors' grid
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageDown", .change = &change);
    cli_check((preferences.section == WINDOW_PREFERENCES_SHORTCUTS) && (preferences.rows == 0u),
              "PageDown shows the next section");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Enter", .change = &change);
    cli_check(change.type == WINDOW_PREFERENCE_NOTHING, "a key over a section with no rows changes nothing");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageDown", .change = &change);
    cli_check((preferences.section == WINDOW_PREFERENCES_FONTS) && (preferences.marked == 0u) &&
                  (preferences.first == ROW_UNSET) && (preferences.rows == 1u),
              "and the next, its first thing marked");
    // a row of text: Enter asks for it, and Enter takes what the reader types in place
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Enter", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_STEPPED) && (change.at == ROW_UNSET),
              "a row's change names the row among every section's rows");
    preferences.entering = 1;
    preferences.entered_length = 0u;
    cli_check(EMBED_CALL(window_preferences_size.type, WindowPreferencesSizeCfg, .preferences = &preferences,
                         .text = "Mono \xC3\xA9\x01", .size = 8u) &&
                  (preferences.entered_length == 7u),
              "a row's text takes every byte but a control byte");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Backspace", .change = &change);
    cli_check(preferences.entered_length == 5u, "Backspace takes the last character off whole");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Enter", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_TYPED) && (change.at == ROW_UNSET) && !preferences.entering &&
                  same_n(preferences.entered, "Mono ", 5u),
              "Enter takes the text typed for its row");
    for (unsigned int section = WINDOW_PREFERENCES_FONTS; section < WINDOW_PREFERENCES_COLORS; section += 1u)
    {
        EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
                   .palette = palette, .name = "PageDown", .change = &change);
    }
    cli_check((preferences.section == WINDOW_PREFERENCES_COLORS) && (preferences.marked == 0u),
              "and the sections after it in turn, to Colors");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageDown", .change = &change);
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageDown", .change = &change);
    cli_check(preferences.section == WINDOW_PREFERENCES_PLUGINS, "then Plugins, where it stops at the last");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageUp", .change = &change);
    cli_check(preferences.section == WINDOW_PREFERENCES_COLORS, "and PageUp shows Colors again");
    const unsigned int across = EMBED_CALL(window_preferences_palette_values.cells_across,
                                           WindowPreferencesPaletteValuesCfg, .preferences_read = &preferences);
    cli_check(across >= 2u, "the grid is in columns");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Right", .change = &change);
    cli_check(preferences.marked == 1u, "Right marks the color beside");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Down", .change = &change);
    cli_check(preferences.marked == 1u + across, "Down marks the color below");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Up", .change = &change);
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Left", .change = &change);
    cli_check(preferences.marked == 0u, "Up and Left go back");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1200, 800},
               .color = palette->background_fill);
    EMBED_CALL(window_preferences_palette_values.draw, WindowPreferencesPaletteValuesCfg,
               .preferences_read = &preferences, .raster = &raster, .palette = palette, .values = &displayed_values);
    const Rect first_cell = EMBED_CALL(window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                                       .preferences_read = &preferences, .at = 0u);
    cli_check(!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = first_cell),
              "the first color has its cell");
    // the swatch of the window's ground shows on the widget's; the widget's own would not
    const Rect second_cell = EMBED_CALL(window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                                        .preferences_read = &preferences, .at = 1u);
    const Color swatch = raster.pixels[((unsigned int)(first_cell.y + (first_cell.height / 2)) * raster.width) +
                                       (unsigned int)(first_cell.x + 7)];
    cli_check(swatch == palette->background_fill, "a color's swatch is in its color");

    // The contrast marks: over the grid, a row says which colors are under the least. Each such color's cell ends in
    // its ratio. What a section shows starts at its first row, half an edge under the tabs
    const Rect colors_row = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                       .preferences_read = &preferences, .row = 0u);
    const Rect tab = EMBED_CALL(window_preferences_palette_values.section_rect, WindowPreferencesPaletteValuesCfg,
                                .preferences_read = &preferences, .at = WINDOW_PREFERENCES_COLORS);
    cli_check(colors_row.y == tab.y + tab.height + (WINDOW_PREFERENCES_EDGE / 2),
              "what a section shows is under the tabs");
    cli_check(first_cell.y == colors_row.y + EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                        .pixels = WINDOW_PREFERENCES_CELL, .scale = 100),
              "the grid is a row under the row of contrasts");
    const Rect contrasts = {
        first_cell.x, colors_row.y, (first_cell.width * 2),
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = WINDOW_PREFERENCES_CELL, .scale = 100)};
    cli_check(painted(&raster, contrasts, palette->surface), "the row over the grid says the colors under the least");
    const int mark_left = EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                     .pixels = WINDOW_PREFERENCES_SWATCH + 8 + WINDOW_PREFERENCES_NAME_WIDTH + 5 +
                                               WINDOW_PREFERENCES_VALUE_WIDTH,
                                     .scale = 100);
    unsigned int low_at = 0u;
    unsigned int low_tenths = 0u;
    char low_under[WINDOW_PREFERENCES_TEXT];
    while ((low_at < EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette)) &&
           !EMBED_CALL(palette_at_size.name_low, PaletteAtSizeCfg, .palette = palette, .at = low_at,
                       .tenths = &low_tenths, .under = low_under, .size = EMBED_SIZEOF(low_under)))
    {
        low_at += 1u;
    }
    const Rect low_cell = EMBED_CALL(window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                                     .preferences_read = &preferences, .at = low_at);
    cli_check(!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = low_cell) &&
                  painted(&raster,
                          (Rect){low_cell.x + mark_left, low_cell.y, low_cell.width - mark_left, low_cell.height},
                          palette->surface),
              "a color under the least ends in its ratio");
    cli_check(brightest(&raster, (Rect){second_cell.x + mark_left, second_cell.y, second_cell.width - mark_left,
                                        second_cell.height}) <= brightest(&raster, (Rect){700, 760, 300, 30}),
              "a color over it does not");
    static PaletteOwn bright;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &bright, .scheme = SCHEME_DARK);
    bright.colors.number = bright.colors.text;
    for (unsigned int token = 0u; token < bright.colors.token_count; token += 1u)
    {
        bright.token[token].color = bright.colors.text;
    }
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1200, 800},
               .color = palette->background_fill);
    EMBED_CALL(window_preferences_palette_values.draw, WindowPreferencesPaletteValuesCfg,
               .preferences_read = &preferences, .raster = &raster, .palette = &bright.colors,
               .values = &displayed_values);
    cli_check(brightest(&raster, contrasts) <= brightest(&raster, (Rect){700, 760, 300, 30}),
              "with none under the least the row says nothing");

    // a value that the reader types
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Enter", .change = &change);
    cli_check(preferences.entering && (preferences.entered_length == 0u), "Enter begins typing a value");
    cli_check(EMBED_CALL(window_preferences_size.type, WindowPreferencesSizeCfg, .preferences = &preferences,
                         .text = "#12a", .size = 4ULL) &&
                  (preferences.entered_length == 4u),
              "the hex typed is taken");
    cli_check(EMBED_CALL(window_preferences_size.type, WindowPreferencesSizeCfg, .preferences = &preferences,
                         .text = "z", .size = 1ULL) &&
                  (preferences.entered_length == 4u),
              "what is no hex is passed over");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Backspace", .change = &change);
    cli_check(preferences.entered_length == 3u, "Backspace takes the last off");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Enter", .change = &change);
    cli_check(preferences.entering && (change.type == WINDOW_PREFERENCE_NOTHING),
              "what is no color is not taken and the typing goes on");
    (void)EMBED_CALL(window_preferences_size.type, WindowPreferencesSizeCfg, .preferences = &preferences,
                     .text = "a4c5e6", .size = 6ULL);
    cli_check(preferences.entered_length == 7u + 2u, "typing goes on after it");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Escape", .change = &change);
    cli_check(!preferences.entering && preferences.displayed && (change.type == WINDOW_PREFERENCE_NOTHING),
              "Escape leaves the typing, Preferences staying");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Enter", .change = &change);
    (void)EMBED_CALL(window_preferences_size.type, WindowPreferencesSizeCfg, .preferences = &preferences,
                     .text = "#a1b2c3", .size = 7ULL);
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Enter", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_COLORED) && (change.at == 0u) &&
                  (change.color == FORMATS_RGB(0xa1u, 0xb2u, 0xc3u)) && !preferences.entering,
              "a color typed is taken");
    const Rect pressed_cell = EMBED_CALL(window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                                         .preferences_read = &preferences, .at = 3u);
    cli_check(EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = pressed_cell.x + 5,
                         .y = pressed_cell.y + 5, .change = &change) &&
                  (preferences.marked == 3u) && preferences.entering,
              "a press on a cell marks it and begins typing");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Escape", .change = &change);

    // the grid scrolled by the wheel, and by the keys, which keep the mark in view
    const unsigned int count = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette);
    EMBED_CALL(window_preferences_width.resize, WindowPreferencesWidthCfg, .preferences = &preferences, .width = 960u,
               .height = 400u, .scale = 100);
    preferences.marked = 0u;
    cli_check(EMBED_CALL(window_preferences_palette.wheel, WindowPreferencesPaletteCfg, .preferences = &preferences,
                         .palette = palette, .rows = 2) &&
                  (preferences.top == 2u),
              "the wheel moves the grid");
    cli_check(
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                   .rect = EMBED_CALL(window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                                      .preferences_read = &preferences, .at = 0u)),
        "a color above the view has no cell");
    cli_check(EMBED_CALL(window_preferences_palette.wheel, WindowPreferencesPaletteCfg, .preferences = &preferences,
                         .palette = palette, .rows = -9) &&
                  (preferences.top == 0u),
              "the wheel stops at the top");
    cli_check(!EMBED_CALL(window_preferences_palette.wheel, WindowPreferencesPaletteCfg, .preferences = &preferences,
                          .palette = palette, .rows = -9),
              "and moves nothing past it");
    for (unsigned int down = 0u; down < count; down += 1u)
    {
        EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
                   .palette = palette, .name = "Down", .change = &change);
    }
    cli_check(preferences.marked < count, "the mark stays among the colors");
    cli_check(
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                    .rect = EMBED_CALL(window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                                       .preferences_read = &preferences, .at = preferences.marked)),
        "and in view");
    preferences.top = 0u;
    cli_check(EMBED_CALL(window_preferences_palette.wheel, WindowPreferencesPaletteCfg, .preferences = &preferences,
                         .palette = palette, .rows = 900) &&
                  !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                              .rect = EMBED_CALL(window_preferences_palette_values.cell_rect,
                                                 WindowPreferencesPaletteValuesCfg, .preferences_read = &preferences,
                                                 .at = count - 1u)),
              "the wheel stops with the last color in view");
    preferences.top = 0u;
    EMBED_CALL(window_preferences_width.resize, WindowPreferencesWidthCfg, .preferences = &preferences, .width = 1200u,
               .height = 800u, .scale = 100);

    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageUp", .change = &change);
    cli_check((preferences.section == WINDOW_PREFERENCES_THEME) && (preferences.marked == 0u) &&
                  (preferences.top == 0u),
              "PageUp shows the section before");
    const Rect colors_name =
        EMBED_CALL(window_preferences_palette_values.section_rect, WindowPreferencesPaletteValuesCfg,
                   .preferences_read = &preferences, .at = WINDOW_PREFERENCES_COLORS);
    cli_check(EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = colors_name.x + 3,
                         .y = colors_name.y + 3, .change = &change, .time_ms = 7000ULL) &&
                  (preferences.section == WINDOW_PREFERENCES_COLORS),
              "a press on a section's name shows it");
    cli_check(EMBED_CALL(window_preferences_beads.read, WindowPreferencesPaletteValuesCfg)->pressed ==
                  WINDOW_PREFERENCES_COLORS,
              "and sinks its tab's bead");
    (void)EMBED_CALL(window_preferences_palette_change.release, WindowPreferencesPaletteChangeCfg,
                     .preferences = &preferences, .palette = palette, .x = colors_name.x + 3, .y = colors_name.y + 3,
                     .change = &change, .time_ms = 7100ULL);
    cli_check(
        (EMBED_CALL(window_preferences_beads.read, WindowPreferencesPaletteValuesCfg)->pressed == BEAD_TOOLS_MAX) &&
            (EMBED_CALL(window_preferences_beads.read, WindowPreferencesPaletteValuesCfg)
                 ->press[WINDOW_PREFERENCES_COLORS]
                 .to == FIXED_ONE),
        "the press let go springs the bead back");

    // the palettes' list at the grid's left: Window and each language plugin named, a row a palette. The one chosen
    // gives the grid its colors, a plugin's tokens alone from the first the window passes in
    static PaletteOwn plugin;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &plugin, .scheme = SCHEME_DARK);
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &plugin, .name = "keyword",
               .color = FORMATS_RGB(1u, 2u, 3u));
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &plugin, .name = "type",
               .color = FORMATS_RGB(4u, 5u, 6u));
    cli_check(
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                   .rect = EMBED_CALL(window_preferences_palette_values.list_rect, WindowPreferencesPaletteValuesCfg,
                                      .preferences_read = &preferences, .at = 0u)),
        "with no palette listed the list has no rows");
    EMBED_CALL(window_preferences_size.palettes_clear, WindowPreferencesSizeCfg, .preferences = &preferences);
    EMBED_CALL(window_preferences_size.palette_add, WindowPreferencesSizeCfg, .preferences = &preferences,
               .text = "Window");
    EMBED_CALL(window_preferences_size.palette_add, WindowPreferencesSizeCfg, .preferences = &preferences, .text = "c");
    cli_check((preferences.palettes == 2u) && (preferences.palette_chosen == 0u) &&
                  same_text(preferences.palette_name[1], "c"),
              "two palettes listed, Window chosen first");
    const Rect window_row = EMBED_CALL(window_preferences_palette_values.list_rect, WindowPreferencesPaletteValuesCfg,
                                       .preferences_read = &preferences, .at = 0u);
    const Rect c_row = EMBED_CALL(window_preferences_palette_values.list_rect, WindowPreferencesPaletteValuesCfg,
                                  .preferences_read = &preferences, .at = 1u);
    const Rect listed_cell = EMBED_CALL(window_preferences_palette_values.cell_rect, WindowPreferencesPaletteValuesCfg,
                                        .preferences_read = &preferences, .at = 0u);
    cli_check(!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = window_row) &&
                  (c_row.y == window_row.y + window_row.height) && (c_row.x == window_row.x),
              "the list is a row a palette");
    cli_check((listed_cell.x >= window_row.x + window_row.width) && (listed_cell.y == window_row.y),
              "the grid is at the list's right, from the list's top");
    cli_check(EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = c_row.x + 3, .y = c_row.y + 3,
                         .change = &change) &&
                  (change.type == WINDOW_PREFERENCE_PALETTE) && (change.at == 1u) &&
                  (preferences.palette_chosen == 1u) && (preferences.marked == 0u),
              "a press on a palette's row chooses it for the window to load");
    preferences.color_first = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &plugin.colors) - 2u;
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = &plugin.colors, .name = "Right", .change = &change);
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = &plugin.colors, .name = "Right", .change = &change);
    cli_check(preferences.marked == 1u, "the mark stays among the plugin's two tokens");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1200, 800},
               .color = palette->background_fill);
    EMBED_CALL(window_preferences_palette_values.draw, WindowPreferencesPaletteValuesCfg,
               .preferences_read = &preferences, .raster = &raster, .palette = &plugin.colors,
               .values = &displayed_values);
    cli_check(raster.pixels[((unsigned int)(listed_cell.y + (listed_cell.height / 2)) * raster.width) +
                            (unsigned int)(listed_cell.x + 7)] == FORMATS_RGB(1u, 2u, 3u),
              "the first cell shows the plugin's first token");
    cli_check(painted(&raster, c_row, palette->background_fill) &&
                  (brightest(&raster, c_row) > brightest(&raster, window_row)),
              "the chosen palette's row is out in the list");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = &plugin.colors, .name = "Enter", .change = &change);
    (void)EMBED_CALL(window_preferences_size.type, WindowPreferencesSizeCfg, .preferences = &preferences,
                     .text = "#0a0b0c", .size = 7ULL);
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = &plugin.colors, .name = "Enter", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_COLORED) && (change.at == preferences.color_first + 1u),
              "a token's color typed names the token among the palette's colors");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = &plugin.colors, .name = "Tab", .change = &change);
    cli_check((change.type == WINDOW_PREFERENCE_PALETTE) && (change.at == 0u) && (preferences.palette_chosen == 0u),
              "Tab chooses the palette after, round to the first");
    preferences.color_first = 0u;

    // Plugins: two plugins in its list. The first plugin has the section's first row, and the second has the two rows
    // after it
    EMBED_CALL(window_preferences_size.plugins_clear, WindowPreferencesSizeCfg, .preferences = &preferences);
    EMBED_CALL(window_preferences_size.plugin_add, WindowPreferencesSizeCfg, .preferences = &preferences,
               .text = "lint");
    EMBED_CALL(window_preferences_size.plugin_add, WindowPreferencesSizeCfg, .preferences = &preferences,
               .text = "sonar");
    preferences.plugin_rows[0] = 1u;
    preferences.plugin_first[1] = 1u;
    preferences.plugin_rows[1] = 2u;
    preferences.section_first[WINDOW_PREFERENCES_PLUGINS] = ROW_ZOOM;
    preferences.section_rows[WINDOW_PREFERENCES_PLUGINS] = 3u;
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageDown", .change = &change);
    cli_check((preferences.section == WINDOW_PREFERENCES_PLUGINS) && (preferences.plugin_chosen == 0u) &&
                  (preferences.first == ROW_ZOOM) && (preferences.rows == 1u),
              "Plugins shows the rows of its first plugin");
    const Rect lint_row = EMBED_CALL(window_preferences_palette_values.plugin_rect, WindowPreferencesPaletteValuesCfg,
                                     .preferences_read = &preferences, .at = 0u);
    const Rect sonar_row = EMBED_CALL(window_preferences_palette_values.plugin_rect, WindowPreferencesPaletteValuesCfg,
                                      .preferences_read = &preferences, .at = 1u);
    const Rect right_row = EMBED_CALL(window_preferences_row.row_rect, WindowPreferencesRowCfg,
                                      .preferences_read = &preferences, .row = 0u);
    cli_check(!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = lint_row) &&
                  (sonar_row.y == lint_row.y + lint_row.height) && (sonar_row.x == lint_row.x),
              "the plugins' list is a row a plugin");
    cli_check((right_row.x >= lint_row.x + lint_row.width) && (right_row.y == lint_row.y),
              "the plugin's rows are at the list's right, from the list's top");
    cli_check(EMBED_CALL(window_preferences_palette_change.press, WindowPreferencesPaletteChangeCfg,
                         .preferences = &preferences, .palette = palette, .x = sonar_row.x + 3, .y = sonar_row.y + 3,
                         .change = &change) &&
                  (preferences.plugin_chosen == 1u) && (preferences.first == ROW_ZOOM + 1u) &&
                  (preferences.rows == 2u) && (preferences.marked == 0u),
              "a press on a plugin's row shows its rows");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 1200, 800},
               .color = palette->background_fill);
    EMBED_CALL(window_preferences_palette_values.draw, WindowPreferencesPaletteValuesCfg,
               .preferences_read = &preferences, .raster = &raster, .palette = palette, .values = &displayed_values);
    cli_check(brightest(&raster, sonar_row) > brightest(&raster, lint_row),
              "the chosen plugin's row is out in the list");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "Tab", .change = &change);
    cli_check((preferences.plugin_chosen == 0u) && (preferences.first == ROW_ZOOM) && (preferences.rows == 1u),
              "Tab chooses the plugin after, round to the first");
    EMBED_CALL(window_preferences_palette_name.key, WindowPreferencesPaletteNameCfg, .preferences = &preferences,
               .palette = palette, .name = "PageUp", .change = &change);
    cli_check(
        EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                   .rect = EMBED_CALL(window_preferences_palette_values.plugin_rect, WindowPreferencesPaletteValuesCfg,
                                      .preferences_read = &preferences, .at = 0u)),
        "the plugins' list shows in Plugins alone");

    raster.pixels = EMBED_NULL;
    raster.width = 0u;
    raster.height = 0u;
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
