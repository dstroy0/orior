// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_zone.c: the local date and time of a moment, from the zone file of the system at /etc/localtime in the form
// TZif of RFC 8536. A moment before the last change of the file takes the offset of the change before it. A moment
// after it takes the rule of the footer of the file, in the form of the variable TZ of POSIX
#if !defined(_WIN32)

#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "posix_kernel.h"

// the bytes of the largest zone file that the platform reads
#define ZONE_FILE_BYTES 65536u

// the seconds of a day, and the days of the weeks and the months of the rule of the footer
#define ZONE_DAY_SECONDS 86400LL

// a number of 4 or 8 bytes in the order of the network, at `bytes`
static embed_i64 zone_number(const unsigned char *bytes, unsigned int width)
{
    embed_u64 value = 0ULL;
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        value = (value << 8u) | bytes[at];
    }
    // a number of 4 bytes takes its sign from its top bit
    if ((width == 4u) && ((value & 0x80000000ULL) != 0ULL))
    {
        value |= 0xFFFFFFFF00000000ULL;
    }
    // Explicit cast reads the bits as the signed number of the file
    return (embed_i64)value;
}

// the days from 1970-01-01 to the date, by the civil calendar of Gregory
static embed_i64 zone_days_of(embed_i64 year, unsigned int month, unsigned int day)
{
    const embed_i64 shifted = (month <= 2u) ? (year - 1LL) : year;
    const embed_i64 era = ((shifted >= 0LL) ? shifted : (shifted - 399LL)) / 400LL;
    const embed_i64 of_era = shifted - (era * 400LL);
    const embed_i64 of_year =
        ((153LL * (embed_i64)((month > 2u) ? (month - 3u) : (month + 9u))) + 2LL) / 5LL + (embed_i64)day - 1LL;
    const embed_i64 of_era_days = (of_era * 365LL) + (of_era / 4LL) - (of_era / 100LL) + of_year;
    return (era * 146097LL) + of_era_days - 719468LL;
}

// the date of the days from 1970-01-01, by the civil calendar of Gregory: the year, the month from 1 and the day from 1
static void zone_date_of(embed_i64 days, embed_i64 *year, unsigned int *month, unsigned int *day)
{
    const embed_i64 shifted = days + 719468LL;
    const embed_i64 era = ((shifted >= 0LL) ? shifted : (shifted - 146096LL)) / 146097LL;
    const embed_i64 of_era = shifted - (era * 146097LL);
    const embed_i64 year_of_era = (of_era - (of_era / 1460LL) + (of_era / 36524LL) - (of_era / 146096LL)) / 365LL;
    const embed_i64 of_year = of_era - ((365LL * year_of_era) + (year_of_era / 4LL) - (year_of_era / 100LL));
    const embed_i64 shifted_month = ((5LL * of_year) + 2LL) / 153LL;
    // Explicit casts narrow the day from 1 to 31 and the month from 1 to 12
    *day = (unsigned int)(of_year - (((153LL * shifted_month) + 2LL) / 5LL) + 1LL);
    *month = (unsigned int)((shifted_month < 10LL) ? (shifted_month + 3LL) : (shifted_month - 9LL));
    *year = (year_of_era + (era * 400LL)) + ((*month <= 2u) ? 1LL : 0LL);
}

// ---- the rule of the footer ----

// The rule of the footer: the offset of the standard time and that of the time of summer, east of Greenwich in seconds.
// Then the two changes of a year. Each is the month, the week and the day of the week, or the day of the year. Last
// is the second of the day of local time
typedef struct
{
    embed_i64 standard;
    embed_i64 summer;
    int has_summer;
    char kind[2];
    unsigned int month[2];
    unsigned int week[2];
    unsigned int weekday[2];
    unsigned int day[2];
    embed_i64 second[2];
} ZoneRule;

// the name of a zone in the rule: letters, or anything between "<" and ">", skipped
static const char *zone_name_skipped(const char *at)
{
    if (*at == '<')
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '>');
        return (end != EMBED_NULL) ? (end + 1) : at;
    }
    return at + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                           .other = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
}

// a time of the rule, [+-]h[:m[:s]], in seconds, the place after it in `*end`
static embed_i64 zone_time_read(const char *at, const char **end)
{
    embed_i64 sign = 1LL;
    if ((*at == '+') || (*at == '-'))
    {
        sign = (*at == '-') ? -1LL : 1LL;
        at += 1;
    }
    const char *next = at;
    embed_i64 seconds = 3600LL * (embed_i64)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = at, .end = &next);
    for (embed_i64 scale = 60LL; (*next == ':') && (scale >= 1LL); scale /= 60LL)
    {
        at = next + 1;
        seconds += scale * (embed_i64)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = at, .end = &next);
    }
    *end = next;
    return sign * seconds;
}

// one change of the rule, Mm.w.d, Jn or n, with its time after "/", or 2:00 where it names none
static const char *zone_change_read(const char *at, ZoneRule *rule, unsigned int which)
{
    const char *next = at;
    if (*at == 'M')
    {
        rule->kind[which] = 'M';
        // Explicit casts narrow the month, the week and the day of the week, each a few digits
        rule->month[which] = (unsigned int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = at + 1, .end = &next);
        rule->week[which] = (unsigned int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = next + 1, .end = &next);
        rule->weekday[which] = (unsigned int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = next + 1, .end = &next);
    }
    else
    {
        rule->kind[which] = (*at == 'J') ? 'J' : 'n';
        const char *const digits = (*at == 'J') ? (at + 1) : at;
        // Explicit cast narrows the day of the year, at max 365
        rule->day[which] = (unsigned int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = digits, .end = &next);
    }
    rule->second[which] = 7200LL;
    if (*next == '/')
    {
        rule->second[which] = zone_time_read(next + 1, &next);
    }
    return next;
}

// The rule of `footer`: 1, or 0 where it is none of the form of POSIX. The offsets of POSIX count west, and the rule
// keeps them east
static int zone_rule_read(const char *footer, ZoneRule *rule)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rule, .bytes = EMBED_SIZEOF(*rule), .val = 0);
    const char *at = zone_name_skipped(footer);
    if ((at == footer) || (*at == '\0'))
    {
        return 0;
    }
    rule->standard = -zone_time_read(at, &at);
    if (*at == '\0')
    {
        return 1;
    }
    const char *const named = at;
    at = zone_name_skipped(at);
    if (at == named)
    {
        return 0;
    }
    rule->has_summer = 1;
    rule->summer = rule->standard + 3600LL;
    if ((*at != ',') && (*at != '\0'))
    {
        rule->summer = -zone_time_read(at, &at);
    }
    if (*at != ',')
    {
        return 0;
    }
    at = zone_change_read(at + 1, rule, 0u);
    if (*at != ',')
    {
        return 0;
    }
    (void)zone_change_read(at + 1, rule, 1u);
    return 1;
}

// the second of local time from the start of `year` at which change `which` of the rule falls
static embed_i64 zone_change_second(const ZoneRule *rule, unsigned int which, embed_i64 year)
{
    const embed_i64 year_start = zone_days_of(year, 1u, 1u);
    embed_i64 day = 0LL;
    if (rule->kind[which] == 'M')
    {
        // the first day of the month, its day of the week from Thursday 1970-01-01, then the week of the rule
        const embed_i64 first = zone_days_of(year, rule->month[which], 1u);
        const embed_i64 first_weekday = ((first % 7LL) + 11LL) % 7LL;
        embed_i64 date = first + ((((embed_i64)rule->weekday[which] - first_weekday) % 7LL + 7LL) % 7LL);
        date += 7LL * ((embed_i64)rule->week[which] - 1LL);
        // the fifth week is the last such day of the month
        const unsigned int next_month = (rule->month[which] == 12u) ? 1u : (rule->month[which] + 1u);
        const embed_i64 next_year = (rule->month[which] == 12u) ? (year + 1LL) : year;
        const embed_i64 month_end = zone_days_of(next_year, next_month, 1u);
        while (date >= month_end)
        {
            date -= 7LL;
        }
        day = date - year_start;
    }
    else if (rule->kind[which] == 'J')
    {
        // Jn counts from 1 and leaves out the 29th of February
        const embed_i64 leap =
            ((((year % 4LL) == 0LL) && ((year % 100LL) != 0LL)) || ((year % 400LL) == 0LL)) ? 1LL : 0LL;
        day = (embed_i64)rule->day[which] - 1LL + (((embed_i64)rule->day[which] >= 60LL) ? leap : 0LL);
    }
    else
    {
        day = (embed_i64)rule->day[which];
    }
    return (day * ZONE_DAY_SECONDS) + rule->second[which];
}

// the offset east of Greenwich that the rule gives `seconds` since 1970
static embed_i64 zone_rule_offset(const ZoneRule *rule, embed_i64 seconds)
{
    if (!rule->has_summer)
    {
        return rule->standard;
    }
    embed_i64 year = 0LL;
    unsigned int month = 0u;
    unsigned int day = 0u;
    zone_date_of((seconds + rule->standard) / ZONE_DAY_SECONDS, &year, &month, &day);
    const embed_i64 year_start = zone_days_of(year, 1u, 1u) * ZONE_DAY_SECONDS;
    // the start of summer falls in standard time, and its end in summer time
    const embed_i64 begins = year_start + zone_change_second(rule, 0u, year) - rule->standard;
    const embed_i64 ends = year_start + zone_change_second(rule, 1u, year) - rule->summer;
    const int summer =
        (begins < ends) ? ((seconds >= begins) && (seconds < ends)) : ((seconds >= begins) || (seconds < ends));
    return summer ? rule->summer : rule->standard;
}

// ---- the file ----

// The offset east of Greenwich of `seconds` from the zone file in `bytes` of `count`: 1 with the offset, or 0 where the
// file is no zone file
static int zone_file_offset(const unsigned char *bytes, embed_word count, embed_i64 seconds, embed_i64 *offset)
{
    if ((count < 44u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = "TZif", .bytes = 4u) != 0))
    {
        return 0;
    }
    // the second block of version 2 and after holds the times in 8 bytes, past the first block of 4
    embed_word at = 0u;
    unsigned int width = 4u;
    for (unsigned int block = 0u; block < 2u; block += 1u)
    {
        // Explicit casts narrow the counts of the header, which the bytes of the file bound
        const embed_word utc_count = (embed_word)zone_number(bytes + at + 20u, 4u);
        const embed_word standard_count = (embed_word)zone_number(bytes + at + 24u, 4u);
        const embed_word leap_count = (embed_word)zone_number(bytes + at + 28u, 4u);
        const embed_word time_count = (embed_word)zone_number(bytes + at + 32u, 4u);
        const embed_word type_count = (embed_word)zone_number(bytes + at + 36u, 4u);
        const embed_word char_count = (embed_word)zone_number(bytes + at + 40u, 4u);
        const embed_word data = at + 44u;
        const embed_word types = data + (time_count * width);
        const embed_word infos = types + time_count;
        const embed_word end =
            infos + (type_count * 6u) + char_count + (leap_count * (width + 4u)) + standard_count + utc_count;
        if ((end > count) || (type_count == 0u))
        {
            return 0;
        }
        if ((block == 0u) && (bytes[at + 4u] >= '2'))
        {
            // the first block is the form of version 1, and the second follows it
            at = end;
            width = 8u;
            continue;
        }
        // the last change at or before the moment, or the first type before every change
        embed_word type = 0u;
        embed_word change = 0u;
        while ((change < time_count) && (zone_number(bytes + data + (change * width), width) <= seconds))
        {
            type = bytes[types + change];
            change += 1u;
        }
        // a moment past the last change takes the rule of the footer, where version 2 and after give one
        if ((change == time_count) && (width == 8u) && (end < count) && (bytes[end] == '\n'))
        {
            char footer[256];
            const embed_word footer_length =
                EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = (const char *)bytes + end + 1u,
                           .cap = count - end - 1u, .other = "\n");
            if (footer_length < EMBED_SIZEOF(footer))
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = footer, .src = bytes + end + 1u, .bytes = footer_length);
                footer[footer_length] = '\0';
                ZoneRule rule;
                if ((footer_length > 0u) && zone_rule_read(footer, &rule))
                {
                    *offset = zone_rule_offset(&rule, seconds);
                    return 1;
                }
            }
        }
        if (type >= type_count)
        {
            return 0;
        }
        *offset = zone_number(bytes + infos + (type * 6u), 4u);
        return 1;
    }
    return 0;
}

int kernel_local_time(embed_i64 seconds, unsigned int calendar[6])
{
    static unsigned char s_zone[ZONE_FILE_BYTES];
    embed_i64 offset = 0LL;
    const int descriptor = kernel_open("/etc/localtime", KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    if (descriptor >= 0)
    {
        embed_word held = 0u;
        kernel_ssize read = 1;
        while ((read > 0) && (held < EMBED_SIZEOF(s_zone)))
        {
            read = kernel_read(descriptor, s_zone + held, EMBED_SIZEOF(s_zone) - held);
            // Explicit cast takes the count of the bytes read, which the room bounds
            held += (read > 0) ? (embed_word)read : 0u;
        }
        (void)kernel_close(descriptor);
        // a file past the bound of the platform is no zone that it reads, and the time stays that of Greenwich
        if ((read == 0) && !zone_file_offset(s_zone, held, seconds, &offset))
        {
            offset = 0LL;
        }
    }
    const embed_i64 local = seconds + offset;
    const embed_i64 days = (local >= 0LL) ? (local / ZONE_DAY_SECONDS) : (((local + 1LL) / ZONE_DAY_SECONDS) - 1LL);
    const embed_i64 of_day = local - (days * ZONE_DAY_SECONDS);
    embed_i64 year = 0LL;
    unsigned int month = 0u;
    unsigned int day = 0u;
    zone_date_of(days, &year, &month, &day);
    // Explicit casts narrow the year of a moment of the clock and the hour, the minute and the second of the day
    calendar[0] = (unsigned int)year;
    calendar[1] = month;
    calendar[2] = day;
    calendar[3] = (unsigned int)(of_day / 3600LL);
    calendar[4] = (unsigned int)((of_day / 60LL) % 60LL);
    calendar[5] = (unsigned int)(of_day % 60LL);
    return 0;
}

#endif
