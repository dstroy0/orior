// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// unicode_form.h: the two canonical forms of a text. Form D has each mark apart from its letter. Form C
// has one code point for a letter with its marks, where Unicode has one.
//
// Two marks on one letter come in the order of their classes. Thus two texts that show the same letters have
// the same code points in either form. The tables hold Unicode 16.0.0
#ifndef UNICODE_FORM_H
#define UNICODE_FORM_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the most code points that one decomposes to
#define UNICODE_FORM_PARTS 4u

// The canonical decomposition of one code point into `parts`, and the count of its code points. A code point with no
// decomposition gives itself
unsigned int unicode_form_parts(unsigned int point, unsigned int parts[UNICODE_FORM_PARTS]);

// A text in form D into `form`, and the count of its code points. With EMBED_NULL for `form` it only counts
unsigned int unicode_form_decomposed(const unsigned int *symbols, unsigned int count, unsigned int *form);

// A text in form D put in form C, in place. The count of the code points that stay
unsigned int unicode_form_composed(unsigned int *symbols, unsigned int count);

EMBED_END_DECLS
#endif
