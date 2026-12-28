// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_report.h: the parts of a report that more than one language example writes
#ifndef LANGUAGE_REPORT_H
#define LANGUAGE_REPORT_H
#include "compute/instrument/language_family/language_family.h"
#include "platform/platform.h"

// `value` to `decimals` digits, with spaces after it up to `columns`
void language_report_number(VerbaLinea *line, double value, unsigned int decimals, unsigned int columns);

// the distance of each language from each other one, a line for each language under a line of the names
void language_report_distances(VerbaLinea *line, const LanguageFamilyCfg *family);

#endif
