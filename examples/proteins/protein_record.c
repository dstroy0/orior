// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_record.c: the two numbers of a record, each by its key
#include "protein_record.h"
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"

#define RECORD_RATE "\"percent_ramachandran_outliers\":"
#define RECORD_RESOLUTION "\"resolution_combined\":"
// what can be before a number: white space, and the start of a list
#define RECORD_BEFORE " \t\r\n["
#define RECORD_NUMBER "+-.0123456789"

// The number after the first `key`. 1, or 0 where the key is not there or has no number
static int record_number(const ProteinText *record, const char *key, embed_word key_bytes, double *number)
{
    const char *const found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = record->text,
                                         .cap = (embed_word)record->size, .other = key, .other_cap = key_bytes + 1u);
    if (found == EMBED_NULL)
    {
        return 0;
    }
    const char *at = &found[key_bytes];
    // Explicit cast of the rest of the record. The text has zeros after its end
    const embed_word left = (embed_word)(record->size - (unsigned long long)(at - record->text));
    at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = left, .other = RECORD_BEFORE,
                     .other_cap = EMBED_SIZEOF(RECORD_BEFORE));
    if (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = 1u, .other = RECORD_NUMBER,
                   .other_cap = EMBED_SIZEOF(RECORD_NUMBER)) == 0u)
    {
        return 0;
    }
    *number = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = at, .end = EMBED_NULL);
    return 1;
}

int protein_record_read(const char *code, ProteinRecord *record)
{
    char path[PROTEIN_PATH];
    ProteinText text;
    VerbaLinea words = mmgr_line_over(path, PROTEIN_PATH);
    *record = (ProteinRecord){0};
    mmgr_line_put(&words, PROTEIN_RULES "/entry_");
    mmgr_line_put(&words, code);
    mmgr_line_put(&words, ".json");
    (void)mmgr_line_finish(&words);
    if (!protein_text_read(path, &text))
    {
        return 0;
    }
    record->has_rate = record_number(&text, RECORD_RATE, EMBED_SIZEOF(RECORD_RATE) - 1u, &record->rate);
    record->has_resolution =
        record_number(&text, RECORD_RESOLUTION, EMBED_SIZEOF(RECORD_RESOLUTION) - 1u, &record->resolution);
    protein_text_released(&text);
    return 1;
}

double protein_band(const ProteinRecord *record)
{
    return record->has_resolution ? (arith_round_even(record->resolution * 2.0) / 2.0) : PROTEIN_BAND_NONE;
}

void protein_band_put(VerbaLinea *line, double band, unsigned int columns)
{
    char cell[PROTEIN_CELL];
    VerbaLinea words = mmgr_line_over(cell, PROTEIN_CELL);
    if (band < 0.0)
    {
        mmgr_line_put(&words, "unknown");
    }
    else
    {
        mmgr_line_fixed(&words, band, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(&words, " A");
    }
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

int protein_band_order(double left, double right)
{
    if ((left < 0.0) || (right < 0.0))
    {
        return ((left < 0.0) ? 1 : 0) - ((right < 0.0) ? 1 : 0);
    }
    return (left < right) ? -1 : ((left > right) ? 1 : 0);
}
