// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// navier_stokes_record.cu: a run's record (navier_stokes_record.h)
#include "../../../../includes/platform/platform.h"
#include "navier_stokes_record.h"

#include "verba_scribo/verba_linea.h"

PlatformFile *record_open(const char *cfg_path, const RunCfg *cfg, const char *member)
{
    char path[PLATFORM_PATH_BYTES];
    if (run_cfg_beside(cfg_path, cfg, member, path, EMBED_SIZEOF(path)) == 0)
    {
        return EMBED_NULL;
    }
    PlatformFile *const file = platform_file_open(path, "wb");
    if (file == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    platform_file_write_items(cfg->text, 1u, cfg->size, file);
    if ((cfg->size == 0u) || (cfg->text[cfg->size - 1u] != '\n'))
    {
        platform_file_char_put('\n', file);
    }
    return file;
}

// each limb of `value` in hex from the highest, after its sign and "0x"; "0" where the value is 0
static void record_limbs(VerbaLinea *line, const OriorExactInteger *value)
{
    // the limbs a value uses are far inside what an unsigned int counts
    const unsigned int used = (unsigned int)((sim_exact_bits(value) + 31ULL) / 32ULL);
    if (used == 0u)
    {
        mmgr_line_ch(line, '0');
        return;
    }
    mmgr_line_put(line, (value->sign < 0) ? "-0x" : "0x");
    for (unsigned int limb = used; limb > 0u; limb -= 1u)
    {
        mmgr_line_hex(line, value->limb[limb - 1u], 8u);
    }
}

void record_rational(VerbaLinea *line, SimRational value)
{
    long long numerator = 0LL;
    long long denominator = 0LL;
    if (!sim_rational_small(&value.numerator, &numerator) || !sim_rational_small(&value.denominator, &denominator))
    {
        mmgr_line_ch(line, '(');
        record_limbs(line, &value.numerator);
        mmgr_line_ch(line, '/');
        record_limbs(line, &value.denominator);
        mmgr_line_ch(line, ')');
    }
    else
    {
        mmgr_line_decimal_signed(line, numerator);
        if (denominator != 1LL)
        {
            mmgr_line_ch(line, '/');
            mmgr_line_decimal_signed(line, denominator);
        }
    }
}

// 1 where a line of the record passed its bound or its bytes could not be read
static int s_record_line_refused;

void record_line_begun(PlatformText *line)
{
    platform_text_begun(line, RECORD_LINE_MAX, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
}

void record_line_ended(PlatformFile *file, PlatformText *line)
{
    const char *const bytes = mmgr_line_ok(&line->line) ? platform_text_bytes(line) : EMBED_NULL;
    if (bytes != EMBED_NULL)
    {
        record_text(file, bytes);
    }
    s_record_line_refused |= (bytes == EMBED_NULL) ? 1 : 0;
    platform_text_ended(line);
}

void record_text(PlatformFile *file, const char *text)
{
    platform_file_text_put(text, file);
    platform_file_char_put('\n', file);
}

int record_close(PlatformFile *file)
{
    const int written = (platform_file_failed(file) == 0) && !s_record_line_refused;
    return (platform_file_close(file) == 0) && written;
}

int record_short(void)
{
    return g_sim_rational_wide != 0;
}
