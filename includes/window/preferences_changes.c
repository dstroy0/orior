// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preferences_changes.c: what a key or a press changed in Preferences, taken and saved in orior's folder
#include "preferences_view_internal.h"

// a percent saved in orior's folder as the setting `key`
EMBED_INLINE void preferences_percent_save(const WindowPreferencesViewCfg *args)
{
    char text[8];
    VerbaLinea value = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_decimal(&value, args->percent, 1u);
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = args->key, .value = text);
}

// the zoom row `at` set to the step `step`: the step saved, the row's value said, and the window arranged again where
// the zoom moved
EMBED_INLINE void preferences_zoom_set(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    WindowPreferenceRow *const row = &values->row[args->at];
    const int zoomed = args->step != values->zoom_step;
    values->zoom_step = args->step;
    const unsigned int percent =
        EMBED_CALL(window_preferences_step.preference_zoom_percent, WindowPreferencesStepCfg, .step = args->step);
    EMBED_CALL(preferences_percent_save, WindowPreferencesViewCfg, .key = WINDOW_PREFERENCES_ZOOM_KEY,
               .percent = percent);
    EMBED_CALL(window_preferences_view_percent_text, WindowPreferencesViewCfg, .value_out = row->value,
               .percent = percent);
    EMBED_CALL(view->program->layout, WindowPreferencesViewCfg, .view = view, .on = zoomed);
}

// The zoom moved a step in where `by` is 1, a step out where it is -1, and back to its default where it is 0. The steps
// stop at their ends. Preferences' zoom row shows the new zoom where Preferences has the row
void window_preferences_view_zoom_stepped(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    const unsigned int step = (args->by == 0)
                                  ? WINDOW_PREFERENCE_ZOOM_DEFAULT_STEP
                                  : EMBED_CALL(window_preferences_step.preference_zoom_move, WindowPreferencesStepCfg,
                                               .step = values->zoom_step, .by = args->by, .round = 0);
    for (unsigned int at = 0u; at < values->rows; at += 1u)
    {
        if (values->row[at].type == WINDOW_PREFERENCE_TYPE_ZOOM)
        {
            EMBED_CALL(preferences_zoom_set, WindowPreferencesViewCfg, .view = view, .at = at, .step = step);
            return;
        }
    }
    const int zoomed = step != values->zoom_step;
    values->zoom_step = step;
    EMBED_CALL(preferences_percent_save, WindowPreferencesViewCfg, .key = WINDOW_PREFERENCES_ZOOM_KEY,
               .percent =
                   EMBED_CALL(window_preferences_step.preference_zoom_percent, WindowPreferencesStepCfg, .step = step));
    EMBED_CALL(view->program->layout, WindowPreferencesViewCfg, .view = view, .on = zoomed);
}

// The percent row `at` set to `percent`: the percent saved and the row's value said. The bar's and the editor's
// opacity also move what the window draws
EMBED_INLINE void preferences_percent_set(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    WindowPreferenceRow *const row = &values->row[args->at];
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->key, .key = WINDOW_PREFERENCES_BAR_KEY))
    {
        values->bar_percent = args->percent;
    }
    else if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->key,
                        .key = WINDOW_PREFERENCES_EDITOR_KEY))
    {
        values->editor_percent = args->percent;
    }
    EMBED_CALL(preferences_percent_save, WindowPreferencesViewCfg, .key = row->key, .percent = args->percent);
    EMBED_CALL(window_preferences_view_percent_text, WindowPreferencesViewCfg, .value_out = row->value,
               .percent = args->percent);
    EMBED_CALL(view->program->layout, WindowPreferencesViewCfg, .view = view, .on = 0);
}

// The range row `at` set to the number `percent`: the number saved, the row's value said, and the program told
EMBED_INLINE void preferences_range_set(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceRow *const row = &view->values.row[args->at];
    VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
    mmgr_line_decimal(&value, args->percent, 1u);
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = row->key, .value = row->value);
    EMBED_CALL(view->program->applied, WindowPreferencesViewCfg, .view = view, .key = row->key, .value = row->value);
}

// A slider dragged: the zoom's or the percent's value at the share of its track the pointer is at, in thousandths.
// The value goes to the nearest step of the zoom, to the nearest whole percent, and to the nearest number of a range
EMBED_INLINE void preferences_slid(const WindowPreferencesViewCfg *args)
{
    const WindowPreferenceValues *const values = &args->view->values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    const WindowPreferenceRow *const row = &values->row[args->change->at];
    const unsigned int share = (args->change->share > 1000u) ? 1000u : args->change->share;
    if (row->type == WINDOW_PREFERENCE_TYPE_ZOOM)
    {
        const unsigned int step = ((share * (WINDOW_PREFERENCE_ZOOM_STEPS - 1u)) + 500u) / 1000u;
        if (step != values->zoom_step)
        {
            EMBED_CALL(preferences_zoom_set, WindowPreferencesViewCfg, .view = args->view, .at = args->change->at,
                       .step = step);
        }
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_PERCENT)
    {
        const unsigned int percent = ((share * WINDOW_PREFERENCE_OPACITY_MAX) + 500u) / 1000u;
        unsigned int located = 0u;
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = row->value,
                   .percent_out = &located);
        if (percent != located)
        {
            EMBED_CALL(preferences_percent_set, WindowPreferencesViewCfg, .view = args->view, .at = args->change->at,
                       .percent = percent);
        }
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_RANGE)
    {
        const unsigned int number = row->least + (((share * (row->most - row->least)) + 500u) / 1000u);
        unsigned int located = 0u;
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = row->value,
                   .percent_out = &located);
        if (number != located)
        {
            EMBED_CALL(preferences_range_set, WindowPreferencesViewCfg, .view = args->view, .at = args->change->at,
                       .percent = number);
        }
    }
}

// The answer `at` among the choices of the row of a right `row`, put into the plugin's store. The id is between
// WINDOW_PREFERENCES_RIGHTS_KEY and the key's last `.`, and the right's name follows it. 1, or 0 with a notice of why
EMBED_INLINE int preferences_right_set(const WindowPreferencesViewCfg *args)
{
    if (args->view->program->rights == EMBED_NULL)
    {
        return 0;
    }
    const char *const key = args->view->values.row[args->row].key;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = WINDOW_PREFERENCES_TEXT});
    const char *const dot = cellul.chr_last(&(CatenaFinitaCfg){.src = key, .cap = size, .byte = '.'});
    const unsigned long long from = EMBED_SIZEOF(WINDOW_PREFERENCES_RIGHTS_KEY) - 1u;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the id ends at the key's last dot, after one byte of it at the least
    const unsigned long long end = (dot != EMBED_NULL) ? (unsigned long long)(dot - key) : 0ULL;
    char id[WINDOW_PREFERENCES_TEXT];
    VerbaLinea plugin = {id, EMBED_SIZEOF(id), 0ULL};
    mmgr_line_put_n(&plugin, key + from, (end > from) ? (end - from) : 0ULL);
    (void)mmgr_line_finish(&plugin);
    unsigned int right = 0u;
    while ((right < PREFERENCE_RIGHTS) && (end > from) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = key + end + 1u,
                                         .other = EMBED_CALL(args->view->program->rights->right_name,
                                                             PreferenceRightsCfg, .id = id, .right = right),
                                         .cap = WINDOW_PREFERENCES_TEXT}))
    {
        right += 1u;
    }
    const int set = EMBED_CALL(args->view->program->rights->answer_set, PreferenceRightsCfg, .id = id,
                               .right = (end > from) ? right : PREFERENCE_RIGHTS,
                               .answer = preferences_answers[args->at], .err_msg = &err_msg);
    if (!set)
    {
        notice_post(&(NoticesCfg){.text = (mmgr_line_finish(&err_msg) != 0ULL)
                                              ? why
                                              : command_line_message("window-notice.cannot-save-setting"),
                                  .failed = 1});
    }
    return set;
}

// The choice row `at` moved `by` among the choices that its note holds, round past an end where `round` is on. A row of
// a right puts its answer into the plugin's store, and its value stays where the store refuses it. The window saves any
// other choice in orior's folder, and the program takes it
EMBED_INLINE void preferences_choice_step(const WindowPreferencesViewCfg *args)
{
    WindowPreferenceRow *const row = &args->view->values.row[args->change->at];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = row->note, .cap = EMBED_SIZEOF(row->note)});
    unsigned long long start[WINDOW_PREFERENCES_CHOICES];
    unsigned long long length[WINDOW_PREFERENCES_CHOICES];
    unsigned int count = 0u;
    unsigned int located = 0u;
    unsigned long long at = 0ULL;
    while ((at < size) && (count < WINDOW_PREFERENCES_CHOICES))
    {
        const char *const bar = cellul.chr(&(CatenaFinitaCfg){.src = row->note + at, .cap = size - at, .byte = '|'});
        const unsigned long long stop = (bar != EMBED_NULL) ? (unsigned long long)(bar - row->note) : size;
        char choice[WINDOW_PREFERENCES_TEXT];
        VerbaLinea said = {choice, EMBED_SIZEOF(choice), 0ULL};
        mmgr_line_put_n(&said, row->note + at, stop - at);
        (void)mmgr_line_finish(&said);
        located = cellul.eq(&(CatenaFinitaCfg){.src = choice, .other = row->value, .cap = WINDOW_PREFERENCES_TEXT})
                      ? count
                      : located;
        start[count] = at;
        length[count] = stop - at;
        count += 1u;
        at = stop + 1ULL;
    }
    if (count == 0u)
    {
        return;
    }
    // a count of choices is far inside what an int represents
    const int moved = (int)located + args->change->by;
    const int last = (int)count - 1;
    const int wrapped = (moved < 0) ? last : ((moved > last) ? 0 : moved);
    const int clamped = (moved < 0) ? 0 : ((moved > last) ? last : moved);
    // the place is not negative past the tests above
    const unsigned int chosen = (unsigned int)(args->change->round ? wrapped : clamped);
    if (cellul.starts(&(CatenaFinitaCfg){
            .src = row->key, .other = WINDOW_PREFERENCES_RIGHTS_KEY, .cap = WINDOW_PREFERENCES_TEXT}) &&
        ((chosen >= 3u) || !EMBED_CALL(preferences_right_set, WindowPreferencesViewCfg, .view = args->view,
                                       .row = args->change->at, .at = chosen)))
    {
        return;
    }
    VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
    mmgr_line_put_n(&value, row->note + start[chosen], length[chosen]);
    (void)mmgr_line_finish(&value);
    if (!cellul.starts(&(CatenaFinitaCfg){
            .src = row->key, .other = WINDOW_PREFERENCES_RIGHTS_KEY, .cap = WINDOW_PREFERENCES_TEXT}))
    {
        EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = row->key,
                   .value = row->value);
        EMBED_CALL(args->view->program->applied, WindowPreferencesViewCfg, .view = args->view, .key = row->key,
                   .value = row->value);
    }
}

// a row of Settings moved: the window takes what the row is at and saves it in orior's folder, by the row's type
EMBED_INLINE void preferences_step(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    WindowPreferenceRow *const row = &values->row[args->change->at];
    if (row->type == WINDOW_PREFERENCE_TYPE_ZOOM)
    {
        EMBED_CALL(preferences_zoom_set, WindowPreferencesViewCfg, .view = view, .at = args->change->at,
                   .step = EMBED_CALL(window_preferences_step.preference_zoom_move, WindowPreferencesStepCfg,
                                      .step = values->zoom_step, .by = args->change->by, .round = args->change->round));
    }
    else if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->key,
                        .key = WINDOW_PREFERENCES_REDUCE_KEY))
    {
        // chosen, it asks for the opposite of what the window now does
        view->chrome->motion_saved = !view->chrome->motion_still;
        EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = WINDOW_PREFERENCES_REDUCE_KEY,
                   .value = view->chrome->motion_saved ? "true" : "false");
        VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
        mmgr_line_put(&value, view->chrome->motion_saved ? "on" : "off");
        (void)mmgr_line_finish(&value);
        EMBED_CALL(view->program->layout, WindowPreferencesViewCfg, .view = view, .on = 0);
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_SWITCH)
    {
        // A switch turned over, and saved as the CLI saves it. Where the window reads its key, it goes into what the
        // window draws with
        const int on = !EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->value, .key = "on");
        EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = row->key,
                   .value = on ? "true" : "false");
        VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
        mmgr_line_put(&value, on ? "on" : "off");
        (void)mmgr_line_finish(&value);
        EMBED_CALL(view->program->applied, WindowPreferencesViewCfg, .view = view, .key = row->key,
                   .value = on ? "true" : "false");
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_PERCENT)
    {
        unsigned int located = 0u;
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = row->value,
                   .percent_out = &located);
        EMBED_CALL(preferences_percent_set, WindowPreferencesViewCfg, .view = view, .at = args->change->at,
                   .percent =
                       EMBED_CALL(window_preferences_percent.preference_opacity_move, WindowPreferencesPercentCfg,
                                  .percent = located, .by = args->change->by, .round = args->change->round));
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_RANGE)
    {
        unsigned int located = row->least;
        EMBED_CALL(window_preferences_view_percent_read, WindowPreferencesViewCfg, .value = row->value,
                   .percent_out = &located);
        // a step stops at each end of the range
        const unsigned int up = (located < row->most) ? (located + 1u) : row->most;
        const unsigned int down = (located > row->least) ? (located - 1u) : row->least;
        EMBED_CALL(preferences_range_set, WindowPreferencesViewCfg, .view = view, .at = args->change->at,
                   .percent = (args->change->by < 0) ? down : up);
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_COUNT)
    {
        // a count moved one at a time, never below 0
        unsigned long long end = 0ULL;
        const unsigned long long size =
            cellul.len(&(CatenaFinitaCfg){.src = row->value, .cap = EMBED_SIZEOF(row->value)});
        unsigned long long count =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = row->value, .at = 0ULL, .size = size, .end = &end);
        count = (args->change->by < 0) ? ((count == 0ULL) ? 0ULL : count - 1ULL) : count + 1ULL;
        VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
        mmgr_line_decimal(&value, count, 1u);
        (void)mmgr_line_finish(&value);
        EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = row->key,
                   .value = row->value);
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_CHOICE)
    {
        EMBED_CALL(preferences_choice_step, WindowPreferencesViewCfg, .view = view, .change = args->change);
    }
    else if (row->type == WINDOW_PREFERENCE_TYPE_TEXT)
    {
        // a row of text takes typed keys in place, from the value it holds
        WindowPreferences *const preferences = &view->preferences;
        const unsigned long long size =
            cellul.len(&(CatenaFinitaCfg){.src = row->value, .cap = EMBED_SIZEOF(preferences->entered) - 1u});
        memor.cpy(&(MemoriaCfg){.dst = preferences->entered, .src = row->value, .bytes = size});
        // a value's bytes are fewer than its field holds, far inside what an unsigned int counts
        preferences->entered_length = (unsigned int)size;
        preferences->entering = 1;
    }
}

// the text typed for the row `at` taken as its value, saved in orior's folder, and given to the program
EMBED_INLINE void preferences_typed(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferenceValues *const values = &view->values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    WindowPreferenceRow *const row = &values->row[args->change->at];
    VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
    mmgr_line_put_n(&value, view->preferences.entered, view->preferences.entered_length);
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = row->key, .value = row->value);
    EMBED_CALL(view->program->applied, WindowPreferencesViewCfg, .view = view, .key = row->key, .value = row->value);
}

// The row `at` taken out of the rows, and the rows after it moved up a place. The section that had it holds one row
// fewer, and each section after it starts a row sooner
EMBED_INLINE void preferences_row_remove(const WindowPreferencesViewCfg *args)
{
    WindowPreferenceValues *const values = &args->view->values;
    WindowPreferences *const preferences = &args->view->preferences;
    if (args->at >= values->rows)
    {
        return;
    }
    const unsigned int section = values->row[args->at].section;
    for (unsigned int row = args->at; row + 1u < values->rows; row += 1u)
    {
        values->row[row] = values->row[row + 1u];
        preferences->type[row] = preferences->type[row + 1u];
    }
    values->rows -= 1u;
    preferences->section_rows[section] -= (preferences->section_rows[section] != 0u) ? 1u : 0u;
    for (unsigned int after = section + 1u; after < WINDOW_PREFERENCES_SECTIONS; after += 1u)
    {
        preferences->section_first[after] -= (preferences->section_first[after] != 0u) ? 1u : 0u;
    }
    preferences->first = preferences->section_first[preferences->section];
    preferences->rows = preferences->section_rows[preferences->section];
    const unsigned int last_row = (preferences->rows != 0u) ? preferences->rows - 1u : 0u;
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : last_row;
}

// A button pressed: its row's command run, with the row's note as its word where the note holds one. A type of notice
// displayed again leaves Notices
EMBED_INLINE void preferences_acted(const WindowPreferencesViewCfg *args)
{
    const WindowPreferenceValues *const values = &args->view->values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    const WindowPreferenceRow *const row = &values->row[args->change->at];
    const char *const words[1] = {row->note};
    const unsigned int count = (row->note[0] != '\0') ? 1u : 0u;
    if (!EMBED_CALL(args->view->program->run, WindowPreferencesViewCfg, .view = args->view, .name = row->key,
                    .words = words, .count = count))
    {
        char said[WINDOW_PREFERENCES_TEXT * 2u];
        VerbaLinea line = {said, EMBED_SIZEOF(said), 0ULL};
        command_line_message_put(&(MessageCfg){.id = "window-preferences.window-no-part-yet",
                                               .out = &line,
                                               .names = (const char *const[]){"label"},
                                               .values = (const char *const[]){row->label},
                                               .count = 1u});
        (void)mmgr_line_finish(&line);
        notice_post(&(NoticesCfg){.text = said, .failed = 1});
        return;
    }
    if (EMBED_CALL(preferences_is, WindowPreferencesViewCfg, .name = row->key, .key = "notice-show-again"))
    {
        EMBED_CALL(preferences_row_remove, WindowPreferencesViewCfg, .view = args->view, .at = args->change->at);
    }
}

// A row's keys set, as `keyed` is 1, to the keys pressed, or taken off as it is 0. The row's key is `keys.` and the
// command. The settings keep the keys under it, and they go over the command's keys at once
EMBED_INLINE void preferences_keyed(const WindowPreferencesViewCfg *args)
{
    WindowPreferenceValues *const values = &args->view->values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    WindowPreferenceRow *const row = &values->row[args->change->at];
    VerbaLinea value = {row->value, EMBED_SIZEOF(row->value), 0ULL};
    if (args->on)
    {
        mmgr_line_put_n(&value, args->view->preferences.entered, args->view->preferences.entered_length);
    }
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = row->key, .value = row->value);
    commands_keys_own(
        &(MenusCfg){.command = row->key + EMBED_SIZEOF(WINDOW_PREFERENCES_KEYS_KEY) - 1u, .keys = row->value});
}

// The palette `at` of Preferences' list chosen. The window's palette shows its own colors from the first. A plugin's
// palette shows the window's colors with that plugin's tokens, from the first token
void window_preferences_view_palette_choose(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    WindowPreferences *const preferences = &view->preferences;
    if (args->change->at == 0u)
    {
        preferences->color_first = 0u;
        return;
    }
    PaletteOwn *const choice = &view->palette_choice_own;
    choice->colors = view->palette_own->colors;
    choice->colors.token = choice->token;
    EMBED_CALL(window_palette_own.tokens_clear, PaletteOwnCfg, .own = choice);
    // a program with no palettes of plugins lists its own alone, and thus no other is there to choose
    if (view->program->palettes != EMBED_NULL)
    {
        (void)EMBED_CALL(view->program->palettes->colors, PluginsIdEachCfg,
                         .id = preferences->palette_name[args->change->at], .each = window_preferences_view_token_each,
                         .context = choice);
    }
    preferences->color_first = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &choice->colors) -
                               choice->colors.token_count;
}

// A token of the chosen plugin's palette made the color typed. It changes in the palette Preferences shows, and in the
// plugin's plugin.json under the reader's plugins folder. It also changes in the window's own tokens where the
// displayed file is of that plugin
EMBED_INLINE void preferences_plugin_color_set(const WindowPreferencesViewCfg *args)
{
    WindowPreferencesView *const view = args->view;
    PaletteOwn *const choice = &view->palette_choice_own;
    const WindowPreferences *const preferences = &view->preferences;
    if (args->change->at < preferences->color_first)
    {
        return;
    }
    const unsigned int token = args->change->at - preferences->color_first;
    if (token >= choice->colors.token_count)
    {
        return;
    }
    const char *const id = preferences->palette_name[preferences->palette_chosen];
    const char *const name = choice->token[token].name;
    char value[WINDOW_PREFERENCES_TEXT];
    EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = choice, .at = args->change->at,
               .color = args->change->color);
    EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .color = args->change->color, .text = value,
               .size = EMBED_SIZEOF(value), .alpha_always = 1);
    if (view->program->palettes != EMBED_NULL)
    {
        (void)EMBED_CALL(view->program->palettes->set, PluginsIdNameValueCfg, .id = id, .name = name, .value = value);
    }
    if (view->program->tokened != EMBED_NULL)
    {
        EMBED_CALL(view->program->tokened, WindowPreferencesViewCfg, .view = view, .key = id, .name = name,
                   .color = args->change->color);
    }
    view->pending = 1;
}

// A color of the palette of the window made the color typed. The theme of the program takes it, or else the palette and
// the settings do
static void preferences_colored(const WindowPreferencesViewCfg *args)
{
    const WindowPreferencesProgram *const program = args->view->program;
    if ((program->colored != EMBED_NULL) && (program->colored(args) != 0))
    {
        return;
    }
    char name[WINDOW_PREFERENCES_TEXT];
    char key[WINDOW_PREFERENCES_TEXT + 16u];
    char value[WINDOW_PREFERENCES_TEXT];
    EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = &args->view->palette_own->colors,
               .at = args->change->at, .name = name, .size = EMBED_SIZEOF(name));
    VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&line, WINDOW_PREFERENCES_COLOR_KEY);
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .color = args->change->color, .text = value,
               .size = EMBED_SIZEOF(value));
    EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = args->view->palette_own, .at = args->change->at,
               .color = args->change->color);
    EMBED_CALL(window_preferences_view_setting_save, WindowPreferencesViewCfg, .key = key, .value = value);
    EMBED_CALL(args->view->program->layout, WindowPreferencesViewCfg, .view = args->view, .on = 1);
}

// what a key or a press changed in Preferences taken and saved in orior's folder
void window_preferences_view_change(const WindowPreferencesViewCfg *args)
{
    args->view->pending = 1;
    if (args->change->type == WINDOW_PREFERENCE_SLID)
    {
        EMBED_CALL(preferences_slid, WindowPreferencesViewCfg, .view = args->view, .change = args->change);
    }
    else if (args->change->type == WINDOW_PREFERENCE_ACTED)
    {
        EMBED_CALL(preferences_acted, WindowPreferencesViewCfg, .view = args->view, .change = args->change);
    }
    else if ((args->change->type == WINDOW_PREFERENCE_KEYED) || (args->change->type == WINDOW_PREFERENCE_UNKEYED))
    {
        EMBED_CALL(preferences_keyed, WindowPreferencesViewCfg, .view = args->view, .change = args->change,
                   .on = args->change->type == WINDOW_PREFERENCE_KEYED);
    }
    else if (args->change->type == WINDOW_PREFERENCE_CLOSED)
    {
        // Preferences closed itself: it stays closed, and a toggle would open it again
        args->view->preferences.displayed = 0;
        args->view->preferences.entering = 0;
    }
    else if (args->change->type == WINDOW_PREFERENCE_STEPPED)
    {
        preferences_step(args);
    }
    else if (args->change->type == WINDOW_PREFERENCE_TYPED)
    {
        preferences_typed(args);
    }
    else if (args->change->type == WINDOW_PREFERENCE_PALETTE)
    {
        window_preferences_view_palette_choose(args);
    }
    else if ((args->change->type == WINDOW_PREFERENCE_COLORED) && (args->view->preferences.palette_chosen != 0u))
    {
        preferences_plugin_color_set(args);
    }
    else if (args->change->type == WINDOW_PREFERENCE_COLORED)
    {
        preferences_colored(args);
    }
}
