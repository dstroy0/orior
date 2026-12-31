// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// survey_files.c: the walk of a folder, one time for the count and one time for the names, and the columns of a report
#include "survey_files.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define SURVEY_CELL 64u

// What one walk of a folder hears. The first walk has no names, and it counts
typedef struct
{
    const char *suffix;
    SurveyName *names;
    unsigned int room;
    unsigned int count;
    int long_name;
} SurveyWalk;

static embed_word survey_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

int survey_same(const char *text, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR) == EMBED_TRUE;
}

int survey_starts(const char *text, const char *start)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = start,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR) == EMBED_TRUE;
}

static void survey_heard(void *context, const char *name, int folder)
{
    SurveyWalk *const walk = (SurveyWalk *)context;
    const embed_word length = survey_length(name);
    const embed_word end = survey_length(walk->suffix);
    if (folder || (length < end) || !survey_same(&name[length - end], walk->suffix))
    {
        return;
    }
    walk->long_name = walk->long_name || (length >= SURVEY_NAME);
    if ((walk->names != EMBED_NULL) && (walk->count < walk->room) && (length < SURVEY_NAME))
    {
        // the cell is zero from its start, and each name thus has zeros past its end
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->names[walk->count].name, .src = name, .bytes = length);
    }
    walk->count += 1u;
}

static int survey_order(const void *left, const void *right)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = SURVEY_NAME);
}

SurveyAnswer survey_listed(const char *folder, const char *suffix, SurveyFiles *files)
{
    SurveyWalk walk = {.suffix = suffix};
    *files = (SurveyFiles){0};
    if (!platform_folder_listed(folder, survey_heard, &walk))
    {
        return SURVEY_NO_FOLDER;
    }
    walk.room = walk.count;
    walk.count = 0u;
    // The names stay for the whole survey: the persistent tier. One more keeps a cell of no names from no bytes
    files->names = (SurveyName *)platform_cell_cleared((unsigned long long)walk.room + 1ULL, EMBED_SIZEOF(SurveyName),
                                                       SURVEY_PLACE, PLATFORM_TIER_PERSISTENT);
    SurveyName *const spare = (SurveyName *)platform_cell_taken(
        ((unsigned long long)walk.room + 1ULL) * EMBED_SIZEOF(SurveyName), SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    walk.names = files->names;
    const int ok = (files->names != EMBED_NULL) && (spare != EMBED_NULL) && !walk.long_name &&
                   platform_folder_listed(folder, survey_heard, &walk);
    if (ok)
    {
        files->count = (walk.count < walk.room) ? walk.count : walk.room;
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = files->names, .bytes = EMBED_SIZEOF(SurveyName),
                         .scratch = spare, .count = (embed_word)files->count, .order = survey_order);
    }
    platform_cell_released(spare, SURVEY_PLACE);
    if (!ok)
    {
        survey_released(files);
    }
    return ok ? SURVEY_LISTED : SURVEY_NO_ROOM;
}

void survey_released(SurveyFiles *files)
{
    platform_cell_released(files->names, SURVEY_PLACE);
    *files = (SurveyFiles){0};
}

int survey_path(const char *folder, const char *name, char path[SURVEY_PATH])
{
    VerbaLinea words = mmgr_line_over(path, SURVEY_PATH);
    mmgr_line_put(&words, folder);
    mmgr_line_ch(&words, '/');
    mmgr_line_put(&words, name);
    const int ok = mmgr_line_ok(&words);
    (void)mmgr_line_finish(&words);
    return ok;
}

const char *survey_option(int argc, char **argv, const char *option, const char *other)
{
    const char *found = other;
    for (int at = 1; (at + 1) < argc; at += 1)
    {
        found = survey_same(argv[at], option) ? argv[at + 1] : found;
    }
    return found;
}

void survey_text_put(VerbaLinea *line, const char *text, unsigned int most, unsigned int columns)
{
    char cell[SURVEY_NAME] = {0};
    const embed_word length = survey_length(text);
    const embed_word kept = (length < most) ? length : most;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell, .src = text, .bytes = (kept < SURVEY_NAME) ? kept : 0u);
    mmgr_line_put_columns(line, cell, columns);
}

void survey_count_put(VerbaLinea *line, unsigned long long count, unsigned int columns)
{
    char cell[SURVEY_CELL];
    VerbaLinea words = mmgr_line_over(cell, SURVEY_CELL);
    mmgr_line_decimal(&words, count, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

void survey_value_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns)
{
    char cell[SURVEY_CELL];
    VerbaLinea words = mmgr_line_over(cell, SURVEY_CELL);
    mmgr_line_fixed(&words, value, decimals, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

void survey_value_right_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns)
{
    char cell[SURVEY_CELL];
    VerbaLinea words = mmgr_line_over(cell, SURVEY_CELL);
    mmgr_line_fixed(&words, value, decimals, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    for (embed_word at = survey_length(cell); at < columns; at += 1u)
    {
        mmgr_line_ch(line, ' ');
    }
    mmgr_line_put(line, cell);
}

int survey_share_order(const SurveyShare *one, const SurveyShare *other)
{
    const unsigned long long whole = (one->letters != 0u) ? one->letters : 1ULL;
    const unsigned long long other_whole = (other->letters != 0u) ? other->letters : 1ULL;
    const unsigned long long left = one->own * other_whole;
    const unsigned long long right = other->own * whole;
    return (left < right) ? -1 : ((left > right) ? 1 : 0);
}

double survey_share_value(const SurveyShare *share)
{
    return (share->letters != 0u) ? ((double)share->own / (double)share->letters) : 0.0;
}
