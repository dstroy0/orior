// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// survey_files.h: the files of a folder in the order of their names, for a survey that goes over all of them. A survey
// of a folder that is not there is an error, as a count of zero would look like an answer
#ifndef SURVEY_FILES_H
#define SURVEY_FILES_H
#include "platform/platform.h"

#define SURVEY_PLACE platform_place_g_program_owner
// the room for a name with its terminator, and for a path
#define SURVEY_NAME 256u
#define SURVEY_PATH 1024u

typedef struct
{
    char name[SURVEY_NAME];
} SurveyName;

// The names are a cell of the program, which survey_released gives back
typedef struct
{
    SurveyName *names;
    unsigned int count;
} SurveyFiles;

typedef enum
{
    SURVEY_NO_ROOM = -1, // the pool cannot meet the cell, or a name passes its room
    SURVEY_NO_FOLDER = 0,
    SURVEY_LISTED = 1
} SurveyAnswer;

// the files of `folder` whose names end in `suffix`
SurveyAnswer survey_listed(const char *folder, const char *suffix, SurveyFiles *files);
void survey_released(SurveyFiles *files);

// `folder`, a slash and `name` into `path`. 1, or 0 where they pass its room
int survey_path(const char *folder, const char *name, char path[SURVEY_PATH]);

// the word after `option` on the command line, or `other` where there is none
const char *survey_option(int argc, char **argv, const char *option, const char *other);

// 1 where two texts are equal, and where the first one starts with the second one
int survey_same(const char *text, const char *other);
int survey_starts(const char *text, const char *start);

// a text cut to `most` bytes, and a number, each with spaces after it up to `columns`
void survey_text_put(VerbaLinea *line, const char *text, unsigned int most, unsigned int columns);
void survey_count_put(VerbaLinea *line, unsigned long long count, unsigned int columns);
// The letters of a text, and those of them that are in its own script
typedef struct
{
    unsigned int own;
    unsigned int letters;
} SurveyShare;

// -1, 0 or 1, as the first share is below the second, equal to it or above it. Both sides are whole. A text with no
// letter has the share 0
int survey_share_order(const SurveyShare *one, const SurveyShare *other);

// the share as a value to print
double survey_share_value(const SurveyShare *share);

void survey_value_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns);
// a number with spaces before it up to `columns`
void survey_value_right_put(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns);

#endif
