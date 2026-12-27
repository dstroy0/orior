// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/platform/platform.h"
#include "run_log.h"

#include "track.h"

#include "cellularum_laboro/cellularum_laboro.h"

static const char *s_log_path = EMBED_NULL;

void log_path_set(const char *path)
{
    s_log_path = path;
}

static char s_log_default[4096];

static const char *log_path(void)
{
    if (s_log_path != EMBED_NULL)
    {
        return s_log_path;
    }
    char directory[EMBED_SIZEOF(s_log_default)];
    const int found = engine_program_directory(directory, EMBED_SIZEOF(directory));
    VerbaLinea formed_line_1;
    VerbaLinea formed_line_2;
    const int written =
        found ? (formed_line_1 = mmgr_line_over(s_log_default, EMBED_SIZEOF(s_log_default)),
                 mmgr_line_put(&formed_line_1, directory), mmgr_line_put(&formed_line_1, "/logs/track_driver.log"),
                 (void)mmgr_line_finish(&formed_line_1), (int)formed_line_1.at)
              : (formed_line_2 = mmgr_line_over(s_log_default, EMBED_SIZEOF(s_log_default)),
                 mmgr_line_put(&formed_line_2, "logs/track_driver.log"), (void)mmgr_line_finish(&formed_line_2),
                 (int)formed_line_2.at);
    return ((written > 0) && ((embed_word)written < EMBED_SIZEOF(s_log_default))) ? s_log_default
                                                                                  : "logs/track_driver.log";
}

static char s_rules_line[256] = {0};

static void rules_line(const TreeRules *rules, char *line, embed_word capacity)
{
    const struct
    {
        const char *name;
        int on;
    } every[] = {
        {"pick", rules->pick},
        {"share", rules->share},
        {"agree", rules->agree},
        {"unbound", rules->unbound},
        {"cast", rules->cast},
        {"parallax", rules->parallax},
        {"arc", rules->arc},
        {"settle", rules->settle},
        {"focus", rules->focus},
        {"web", rules->web},
        {"damp", rules->damp},
        {"dish", rules->dish},
        {"vote", rules->vote},
        {"mutual", rules->mutual},
        {"tower", rules->tower},
        {"mass", rules->mass},
        {"forest", rules->forest},
        {"cohere", rules->cohere},
        {"accrue", rules->accrue},
        {"merge-split", rules->merge_split},
        {"merge-target", rules->merge_target},
        {"forward-only", rules->forward_only},
        {"retain-view", rules->retain_view},
        {"resolve", rules->resolve},
        {"sticky", rules->sticky},
        {"motion-check", rules->motion_check},
        {"climb", rules->climb},
    };
    line[0] = '\0';
    for (unsigned int index = 0u; index < (unsigned int)(EMBED_SIZEOF(every) / EMBED_SIZEOF(every[0])); index += 1u)
    {
        const embed_word at = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        const int fits =
            (every[index].on != 0) &&
            ((at +
              EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = every[index].name, .cap = PLATFORM_TEXT_TO_TERMINATOR) +
              2u) < capacity);
        if (fits != 0)
        {
            VerbaLinea buffer_line = mmgr_line_over(&line[at], capacity - at);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put(&buffer_line, every[index].name);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
}

PlatformFile *log_open(void)
{
    const char *const path = log_path();
    PlatformFile *const log = engine_directories_make(path, 0) ? platform_file_open(path, "a") : EMBED_NULL;
    const int sought = (log != EMBED_NULL) ? platform_file_seek(log, 0L, PLATFORM_FILE_FROM_END) : -1;
    if ((sought == 0) && (platform_file_tell(log) <= 0L))
    {
        mmgr_line_put(platform_file_line(log),
                      "when\ttype\trules\tsample\tframes\tobjects\tleaves\tlargest\trejoined\tedges\tcorrect\tbranched"
                      "\twrong\tno_link\tmissed\tread_ms\tbodies_ms\tstore_ms\tties_ms\tmotion_ms\tlanding_ms\toverlap_"
                      "ms\tclimb_ms\tengines_ms\ttree_ms\tweb_queried\tweb_moved\tweb_capped\tweb_members\tdamp_"
                      "leaves\tdamp_landings\tdamp_deviations\n");
    }
    return log;
}

void log_when(char *when, embed_word capacity)
{
    PlatformCalendar now;
    when[0] = '\0';
    if (platform_calendar_read(&now))
    {
        // the local date and time as year-month-dayThour:minute:second, each field of two digits but the year
        VerbaLinea line = mmgr_line_over(when, capacity);
        mmgr_line_decimal(&line, now.year, 4u);
        mmgr_line_ch(&line, '-');
        mmgr_line_decimal(&line, now.month, 2u);
        mmgr_line_ch(&line, '-');
        mmgr_line_decimal(&line, now.day, 2u);
        mmgr_line_ch(&line, 'T');
        mmgr_line_decimal(&line, now.hour, 2u);
        mmgr_line_ch(&line, ':');
        mmgr_line_decimal(&line, now.minute, 2u);
        mmgr_line_ch(&line, ':');
        mmgr_line_decimal(&line, now.second, 2u);
        (void)mmgr_line_finish(&line);
    }
}

const char *log_rules_set(const TreeRules *rules)
{
    rules_line(rules, s_rules_line, EMBED_SIZEOF(s_rules_line));
    return s_rules_line;
}

const char *log_rules(void)
{
    return (s_rules_line[0] != '\0') ? &s_rules_line[1] : "none";
}
